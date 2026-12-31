#include "KitSamples.h"
#include <juce_dsp/juce_dsp.h>

namespace ts::kit
{
juce::String cutPath (const juce::String& s) { if (s.startsWith ("cut:")) return s.fromFirstOccurrenceOf ("|", false, false); return juce::File::isAbsolutePath (s) ? s : juce::String(); }

juce::String shortName (const juce::String& p) { auto n = juce::File (p).getFileNameWithoutExtension(); if (n.contains (" - ")) { const auto t = n.fromLastOccurrenceOf (" - ", false, false).trim(); if (t.length() > 3 && ! t.containsIgnoreCase ("bpm")) n = t; } return n.replaceCharacter ('_', ' ').substring (0, 26).trim(); }

static Slice listen (const Sample& s, int from, int to, bool alone)
{
    Slice c; c.from = from; c.to = to; c.rate = s.rate; const int n = to - from; const auto& a = s.audio; const float* l = a.getReadPointer (0); const float* r = a.getNumChannels() > 1 ? a.getReadPointer (1) : l;
    const int win = juce::jmax (1, (int) (0.02 * s.rate)); std::vector<double> e; for (int at = 0; at < n; at += win) { double p = 0; const int m = juce::jmin (win, n - at); for (int i = 0; i < m; ++i) { const float x = l[from + at + i], y = r[from + at + i]; c.peak = juce::jmax (c.peak, std::abs (x), std::abs (y)); p += 0.5 * (x * x + y * y); } e.push_back (p / m); }
    double best = 0; size_t top = 0; for (size_t i = 0; i < e.size(); ++i) { double p = e[i]; int k = 1; for (size_t j = i + 1; j < juce::jmin (e.size(), i + 3); ++j) { p += e[j]; ++k; } p /= k; if (p > best) { best = p; top = i; } }
    c.loud = (float) (10 * std::log10 (best + 1.0e-10)); size_t end = top; for (size_t i = top; i < e.size(); ++i) if (e[i] > best * 0.001) end = i; c.seconds = (float) ((double) (end + 1) * win / s.rate);
    // the spectrum of its first sixth of a second or so
    constexpr int order = 13, N = 1 << order; juce::dsp::FFT fft (order); std::vector<float> b ((size_t) N * 2, 0.0f); const int len = juce::jmin (N, n);
    for (int i = 0; i < len; ++i) b[(size_t) i] = 0.5f * (l[from + i] + r[from + i]) * (0.5f + 0.5f * std::cos (3.14159265f * (float) i / (float) len));
    fft.performFrequencyOnlyForwardTransform (b.data(), true); double all = 1.0e-20, w = 0, lo = 0, hi = 0;
    for (int i = 1; i < N / 2; ++i) { const double f = i * s.rate / N, p = (double) b[(size_t) i] * b[(size_t) i]; all += p; w += p * std::log2 (f); if (f < 190) lo += p; if (f > 5000) hi += p; }
    c.middle = (float) std::exp2 (w / all); c.low = (float) (lo / all); c.high = (float) (hi / all);
    const auto m = c.middle; c.piece = c.low > 0.45f && m < 260 ? Piece::Kick : m > 4200 ? (c.seconds > 0.9f ? Piece::Crash : c.seconds > 0.28f ? Piece::HatOpen : Piece::HatClosed) : m < 330 ? Piece::Tom : m > 700 && c.high > 0.03f ? Piece::Snare : Piece::Perc;
    if (alone) if (const auto named = classify (juce::File (cutPath (s.source))); named != Piece::Unknown) c.piece = named;
    return c;
}

/** Low drums with no click to them are easily missed under a hiss: where the bottom of a loop jumps, there is one. */
static void addLowHits (const juce::AudioBuffer<float>& a, double rate, std::vector<int>& slices)
{
    const int n = a.getNumSamples(), hop = (int) (0.005 * rate); const float k = 1.0f - std::exp (-6.2832f * 130.0f / (float) rate); float z1 = 0, z2 = 0; std::vector<float> e; const float* l = a.getReadPointer (0); const float* r = a.getReadPointer (1);
    for (int at = 0; at + hop <= n; at += hop) { float p = 0; for (int i = 0; i < hop; ++i) { z1 += k * (0.5f * (l[at + i] + r[at + i]) - z1); z2 += k * (z1 - z2); p += z2 * z2; } e.push_back (10.0f * std::log10 (p / (float) hop + 1.0e-9f)); }
    float top = -90; for (float v : e) top = juce::jmax (top, v);
    for (int i = 10; i + 6 < (int) e.size(); ++i)
    {
        // (over a wave or two of it, not within one)
        float before = -90, after = 200; for (int q = i - 9; q < i - 1; ++q) before = juce::jmax (before, e[(size_t) q]); float peak = -90; for (int q = i + 1; q < i + 6; ++q) peak = juce::jmax (peak, e[(size_t) q]); after = peak;
        if (after < top - 14 || after < before + 9 || e[(size_t) i] < before + 2) continue;
        const int at = juce::jmax (0, (i - 1) * hop); bool near = false; for (int s : slices) near = near || std::abs (s - at) < (int) (0.045 * rate); if (! near) slices.push_back (at); i += 12;
    }
    std::sort (slices.begin(), slices.end());
}

std::shared_ptr<const Pieces> piecesOf (const juce::String& path)
{
    static std::map<juce::String, std::shared_ptr<const Pieces>> kept; static juce::CriticalSection lock;
    { const juce::ScopedLock sl (lock); if (const auto it = kept.find (path); it != kept.end()) return it->second; }
    const auto s = loadSample (path); if (s == nullptr || s->audio.getNumSamples() < 64) return nullptr;
    auto p = std::make_shared<Pieces>(); const int n = s->audio.getNumSamples(); p->rate = s->rate;
    juce::AudioBuffer<float> two (2, n); for (int c = 0; c < 2; ++c) two.copyFrom (c, 0, s->audio, juce::jmin (c, s->audio.getNumChannels() - 1), 0, n);
    p->facts = rig::Recording::listen (two, s->rate, juce::File (path).getFileNameWithoutExtension());
    using F = rig::RecordingFacts; auto& f = p->facts; if (f.bpm > 0) addLowHits (two, s->rate, f.slices); const bool whole = f.kind == F::Hit || f.slices.size() < 3 || (f.bpm <= 0 && f.kind != F::Loop);
    if (whole) p->slices.push_back (listen (*s, 0, n, true));
    else
    {
        // (what rings on after its last bar isn't cut off: the last piece keeps it)
        const int stop = f.loop > 0 ? juce::jmin (n, (int) ((f.begin + f.loop) * s->rate)) : n;
        for (size_t i = 0; i < f.slices.size(); ++i)
        {
            const int from = f.slices[i]; if (from >= stop - (int) (0.02 * s->rate)) break;
            const int next = i + 1 < f.slices.size() && f.slices[i + 1] < stop ? f.slices[i + 1] : juce::jmin (n, stop + (int) (1.5 * s->rate)); if (next - from < (int) (0.03 * s->rate)) continue;
            auto c = listen (*s, from, next, false); if (c.loud > -55) p->slices.push_back (c);
        }
    }
    const juce::ScopedLock sl (lock); if (kept.size() > 600) kept.clear(); kept[path] = p; return p;
}

float suits (const Slice& s, int pad)
{
    // what a pad's place asks for: the middle of the spectrum (Hz), how long (s), and the pieces that are it
    struct Want { float hz, secs; std::initializer_list<Piece> is; };
    static const Want w[16] { { 90, 0.35f, { Piece::Kick } }, { 1500, 0.3f, { Piece::Snare, Piece::Clap } }, { 1600, 0.12f, { Piece::Stick, Piece::Perc } }, { 1900, 0.25f, { Piece::Clap, Piece::Snare } }, { 7500, 0.1f, { Piece::HatClosed, Piece::Shaker } }, { 6000, 0.12f, { Piece::HatPedal, Piece::HatClosed } }, { 7000, 0.45f, { Piece::HatOpen } },
        { 330, 0.4f, { Piece::Tom } }, { 220, 0.45f, { Piece::Tom } }, { 140, 0.6f, { Piece::Tom, Piece::Kick } }, { 5000, 1.6f, { Piece::Crash, Piece::China } }, { 5000, 0.9f, { Piece::Ride, Piece::Tamb } }, { 3000, 0.7f, { Piece::Bell, Piece::Perc } }, { 3500, 1.0f, { Piece::China, Piece::Crash } }, { 5500, 0.8f, { Piece::Splash, Piece::Crash } }, { 1200, 0.25f, { Piece::Cowbell, Piece::Perc } } };
    const auto& q = w[juce::jlimit (0, 15, pad)]; float v = 3.0f - 0.9f * std::abs (std::log2 (juce::jmax (30.0f, s.middle) / q.hz)) - 0.35f * std::abs (std::log2 (juce::jmax (0.02f, s.seconds) / q.secs));
    float is = 0; int k = 0; for (auto p : q.is) { if (s.piece == p) is = k == 0 ? 1.6f : 0.9f; ++k; }
    if (pad == 0 && s.low < 0.3f) v -= 1.5f; if ((pad == 4 || pad == 5 || pad == 6) && s.low > 0.25f) v -= 2.0f;
    return v + is;
}
float levelFor (const Slice& s) { return juce::jlimit (-24.0f, 18.0f, juce::jmin (-15.0f - s.loud, -1.0f - juce::Decibels::gainToDecibels (s.peak, -80.0f))); }

Found findFor (int pad, juce::Random& r, const juce::StringArray& no)
{
    using F = rig::RecordingFacts; const auto all = rig::SoundFolder::get().all(); if (all.empty()) return {};
    Found best; float most = 0.8f;       // (nothing that wouldn't do)
    for (int k = 0; k < 5; ++k)
    {
        const auto& e = all[(size_t) r.nextInt ((int) all.size())];
        // (a held note is no drum, unless it is wanted as a wash)
        const bool wash = pad == 10 || pad == 13 || pad == 14; if ((e.facts.kind == F::Tone || e.facts.kind == F::Noise) && ! (wash && r.nextFloat() < 0.4f)) continue;
        const auto p = piecesOf (e.path); if (p == nullptr) continue;
        for (auto& s : p->slices) { const auto src = p->slices.size() == 1 && s.from == 0 ? e.path : s.source (e.path); if (no.contains (src) || s.loud < -30.0f) continue; const float v = suits (s, pad) + 1.3f * r.nextFloat(); if (v > most) { most = v; best = { src, e.name, levelFor (s) }; } }
    }
    return best;
}

//==============================================================================
Cut cutUp (const juce::String& path, juce::String& error)
{
    Cut out; const auto p = piecesOf (path); if (p == nullptr) { error = "Couldn't read " + juce::File (path).getFileName(); return out; }
    const auto& f = p->facts; const auto& all = p->slices; if (all.size() < 2) { error = "There is only one hit in that: put it on a pad"; return out; }
    // pieces that are the same drum again share a pad: joined nearest first, until no two are alike and there are no more than sixteen
    struct Group { std::vector<int> in; int lead = 0; }; std::vector<Group> gs; for (int i = 0; i < (int) all.size(); ++i) gs.push_back ({ { i }, i });
    auto unlike = [&all] (const Slice& a, const Slice& b) { return std::abs (std::log2 (a.middle / b.middle)) / 0.7f + 2.2f * std::abs (a.low - b.low) + 2.0f * std::abs (a.high - b.high) + 0.35f * std::abs (std::log2 (juce::jmax (0.03f, a.seconds) / juce::jmax (0.03f, b.seconds))) + std::abs (a.loud - b.loud) / 14.0f; };
    while (gs.size() > 1)
    {
        float near = 1.0e9f; size_t x = 0, y = 0; for (size_t i = 0; i < gs.size(); ++i) for (size_t j = i + 1; j < gs.size(); ++j) if (const float d = unlike (all[(size_t) gs[i].lead], all[(size_t) gs[j].lead]); d < near) { near = d; x = i; y = j; }
        if (near > 0.75f && gs.size() <= 16) break;
        gs[x].in.insert (gs[x].in.end(), gs[y].in.begin(), gs[y].in.end());
        // the one that is played for all of them: long and loud, so none is cut short
        int best = gs[x].lead; for (int i : { gs[x].lead, gs[y].lead }) if (all[(size_t) i].loud + 4.0f * std::log2 (juce::jmax (0.03f, all[(size_t) i].seconds)) > all[(size_t) best].loud + 4.0f * std::log2 (juce::jmax (0.03f, all[(size_t) best].seconds))) best = i; gs[x].lead = best;
        gs.erase (gs.begin() + (juce::int64) y);
    }
    // the likeliest first: every pad takes what suits it best
    std::vector<int> where (gs.size(), -1); std::array<bool, 16> full {};
    static const float first[16] { 0.9f, 0.8f, 0, 0.2f, 0.7f, -0.6f, 0.3f, 0.2f, 0.2f, 0.3f, 0, 0, -0.2f, -0.2f, -0.2f, 0 };
    for (size_t k = 0; k < gs.size(); ++k)
    {
        float most = -1.0e9f; int g = -1, pad = -1;
        for (size_t i = 0; i < gs.size(); ++i) if (where[i] < 0) for (int q = 0; q < 16; ++q) if (! full[(size_t) q]) if (const float v = suits (all[(size_t) gs[i].lead], q) + first[q] + 0.12f * (float) juce::jmin (8, (int) gs[i].in.size()); v > most) { most = v; g = (int) i; pad = q; }
        if (g < 0) break; where[(size_t) g] = pad; full[(size_t) pad] = true;
    }
    // the steps: sixteenths, or thirty-seconds if two hits would share one
    auto& pat = out.pattern; const double bpm = f.bpm > 0 ? f.bpm : 120.0; pat.tempo = (float) bpm; pat.name = juce::File (path).getFileNameWithoutExtension();
    const double beatsLong = f.beats > 0 ? f.beats : juce::jmax (4.0, std::ceil ((all.back().from / p->rate) * bpm / 60.0 / 4.0) * 4.0);
    auto lay = [&] (int rate) { pat.rate = rate; pat.hits.clear(); const double sb = pat.stepBeats(); pat.steps = juce::jlimit (4, Pattern::maxSteps, juce::roundToInt (beatsLong / sb)); int lost = 0;
        for (size_t g = 0; g < gs.size(); ++g) for (int i : gs[g].in)
        {
            const auto& s = all[(size_t) i]; const double at = (s.from / p->rate - f.begin) * bpm / 60.0 / sb; int step = (int) std::lround (at); float shift = (float) (at - step); if (step < 0) { step = 0; shift = 0; } if (step >= pat.steps) { if (step == pat.steps && at < pat.steps - 0.02) { step = pat.steps - 1; shift = 0.49f; } else { ++lost; continue; } }
            const float v = std::pow (juce::Decibels::decibelsToGain (juce::jmin (0.0f, s.loud - all[(size_t) gs[g].lead].loud)), 0.625f);
            if (pat.at (where[g], step) != nullptr) { ++lost; continue; } pat.hits.push_back ({ where[g], step, juce::jlimit (0.08f, 1.0f, v), std::abs (shift) < 0.02f ? 0.0f : juce::jlimit (-0.5f, 0.5f, shift) });
        } return lost; };
    if (lay (2) > 0 && beatsLong <= 16) lay (4);
    // (each louder one plays at full and the pads' levels put them back in proportion)
    std::map<juce::String, int> times; for (size_t g = 0; g < gs.size(); ++g) { const auto& s = all[(size_t) gs[g].lead]; auto& pd = out.pads[(size_t) where[g]]; pd.used = true; pd.source = s.source (path); pd.gainDb = 0; 
        // (in a loop full of low hits only one is the kick)
        const int at = where[g]; pd.name = s.piece == Piece::Kick ? juce::String (at == 0 ? "Kick" : "Low") : s.piece == Piece::Perc ? juce::String (s.middle < 700 ? "Mid" : "High") : s.piece == Piece::HatClosed ? juce::String ("Hat") : s.piece == Piece::HatOpen ? juce::String ("Open hat") : pieceName (s.piece); if (int& t = times[pd.name]; ++t > 1) pd.name << " " << t; }
    out.pieces = (int) gs.size(); return out;
}
} // namespace ts::kit
