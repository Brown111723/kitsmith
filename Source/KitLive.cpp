#include "KitLive.h"
#include "Engine/PatchKit.h"
#include "Engine/Synth.h"

namespace ts::kit
{
using L = rig::LayerBlock;

void Live::read (const juce::String& text, juce::StringArray* problems)
{
    juce::StringArray rest;
    drop = 0; dropTime = 60; hits = 1; gap = 12;
    for (auto& [id, v] : rig::patchkit::list (text.startsWith ("live:") ? text.substring (5) : text, ";"))
    {
        const float x = v.getFloatValue();
        if (id == "drop") drop = juce::jlimit (-36.0f, 48.0f, x);
        else if (id == "droptime") dropTime = juce::jlimit (3.0f, 4000.0f, x);
        else if (id == "hits") hits = juce::jlimit (1.0f, 8.0f, x);
        else if (id == "gap") gap = juce::jlimit (3.0f, 120.0f, x);
        else rest.add (id + "=" + v);
    }
    rig::shelf::read (block, rest.joinIntoString (";"), problems);
}

juce::String Live::write() const
{
    juce::String s = "live:" + rig::shelf::write (block);
    if (std::abs (drop.load()) > 0.01f) s << ";drop=" << juce::String (drop.load(), 2) << ";droptime=" << juce::String (dropTime.load(), 1);
    if (hits.load() > 1.5f) s << ";hits=" << juce::roundToInt (hits.load()) << ";gap=" << juce::String (gap.load(), 1);
    return s;
}

juce::String Live::name() const
{
    if (block.isModel()) return rig::shelf::objectName (block);
    auto n = block.waveName(); if (n.endsWith (" Table")) n = n.dropLastCharacters (6);
    return n;
}

void Live::prepare (double sampleRate)
{
    sr = sampleRate;
    block.prepare (sr, maxChunk);
    buf.setSize (2, maxChunk);
    events.ensureSize (256);
    active = false; holdLeft = moreHits = nextHit = quiet = 0; fade = 1; fadeStep = 0;
}

void Live::lean (int p, float v) noexcept { const auto& s = block.getSpecs()[(size_t) p]; block.modulate (p, s.toProportion (juce::jlimit (s.min, s.max, v)) - s.toProportion (block.getBase (p))); }

void Live::strike (const Hit& h, juce::Random& rng) noexcept
{
    auto either = [&] (float by) { return by * (rng.nextFloat() + rng.nextFloat() - 1.0f); };
    vel = juce::jlimit (0.02f, 1.0f, h.velocity);
    tuneNow = h.tune + either (0.5f * h.human);
    level = std::pow (10.0f, either (3.0f * h.human) / 20.0f);
    // the hand is never in quite the same place
    lean (L::pPlace, block.getBase (L::pPlace) + either (18.0f * h.human));
    lean (L::pForce, block.getBase (L::pForce) + either (22.0f * h.human));
    lean (L::pPos, block.getBase (L::pPos) + either (16.0f * h.human));
    lean (L::pAVel, block.getBase (L::pAVel) * h.sensitivity);
    lean (L::pADec, block.getBase (L::pADec) * h.length);
    lean (L::pRing, block.getBase (L::pRing) * juce::jmin (h.length, 2.0f));
    lean (L::pAAtk, block.getBase (L::pAAtk) + h.attack);
    // (a gated pad stops with the key, however long it would ring by itself)
    lean (L::pARel, h.held && h.release > 0.0f ? juce::jmin (h.release, block.getBase (L::pARel)) : block.getBase (L::pARel));
    // held as long as it takes to be itself; then the release
    const float body = block.getBase (L::pAAtk) + h.attack + block.getBase (L::pADec) * h.length;
    holdLeft = h.held ? std::numeric_limits<int>::max() : juce::jmax (1, (int) ((block.getBase (L::pASus) > 0.5f ? body : body * 4.0f + 200.0f) * 0.001 * sr));
    moreHits = juce::roundToInt (hits.load()) - 1; nextHit = 0;
    fade = 1; fadeStep = 0; quiet = 0; sinceHit = 0;
    active = true;
}

void Live::render (float* l, float* r, int n, rig::RigBuses& buses, double bpm) noexcept
{
    if (! active || n <= 0) return;
    events.clear();
    if (nextHit >= 0 && nextHit < n)
    {
        // (hits before the last are lighter; each stops the one before it dead, like hands)
        const int total = juce::roundToInt (hits.load());
        const float v = moreHits > 0 ? vel * (0.55f + 0.3f * (float) (total - moreHits) / (float) juce::jmax (1, total)) : vel;
        events.addEvent (juce::MidiMessage::noteOn (1, note, juce::jmax (0.02f, v)), nextHit);
        if (moreHits > 0) { --moreHits; nextHit += (int) (gap.load() * (0.8f + 0.4f * (float) ((moreHits * 7) % 5) * 0.25f) * 0.001 * sr); }
        else nextHit = -1;
    }
    if (nextHit >= 0) nextHit -= n;
    if (nextHit < 0 && moreHits > 0) nextHit = 0;
    if (holdLeft > 0 && holdLeft != std::numeric_limits<int>::max()) { if (holdLeft <= n) { events.addEvent (juce::MidiMessage::noteOff (1, note), juce::jmin (n - 1, holdLeft)); holdLeft = 0; } else holdLeft -= n; }

    // the fall in pitch
    float st = tuneNow;
    if (const float d = drop.load(); std::abs (d) > 0.01f) st += d * std::exp (-sinceHit * 1000.0f / juce::jmax (1.0f, dropTime.load()) * 3.0f);
    lean (L::pTune, block.getBase (L::pTune) + st);
    sinceHit += (float) (n / sr);

    auto* const wasEvents = rig::RigMidi::events; auto* const wasBuses = rig::RigBuses::current;
    const auto wasOffset = rig::RigIo::offset; const auto wasBpm = rig::RigIo::bpm, wasPpq = rig::RigIo::ppq;
    rig::RigIo::offset = 0; rig::RigIo::bpm = bpm; rig::RigIo::ppq = -1.0; rig::RigMidi::events = &events; rig::RigBuses::current = &buses;
    float* ch[2] { buf.getWritePointer (0), buf.getWritePointer (1) };
    juce::AudioBuffer<float> b (ch, 2, n); b.clear();
    block.process (b, n);
    rig::RigMidi::events = wasEvents; rig::RigBuses::current = wasBuses;
    rig::RigIo::offset = wasOffset; rig::RigIo::bpm = wasBpm; rig::RigIo::ppq = wasPpq;

    float peak = 0;
    for (int i = 0; i < n; ++i)
    {
        if (fadeStep > 0.0f) fade = juce::jmax (0.0f, fade - fadeStep);
        const float g = level * fade; peak = juce::jmax (peak, std::abs (ch[0][i]), std::abs (ch[1][i]));
        l[i] += ch[0][i] * g; r[i] += ch[1][i] * g;
    }
    bool notes = nextHit >= 0; for (auto& s : block.sounding) notes = notes || s.load (std::memory_order_relaxed) != 0;
    // done when no voice is left, or it has rung below hearing (a slow start is let come)
    quiet = peak < 3.0e-5f ? quiet + n : 0;
    if (! notes || quiet > (int) (sr * juce::jmax (0.5, 0.002 * block.getBase (L::pAAtk))) || (fade <= 0.0f && quiet > 0)) active = notes && quiet == 0;
}
} // namespace ts::kit
