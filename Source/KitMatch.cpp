#include "Kitsmith.h"
#include "KitDice.h"
#include "Engine/Kin.h"

namespace ts
{
using L = rig::LayerBlock;

juce::ValueTree KitsmithProcessor::kinSound()
{
    // what the drums are made of, and the kit as a wave: eight of them, one after the other
    static const int pads8[] { 0, 1, 9, 4, 10, 11, 8, 15 };
    constexpr double rate = 24000.0; constexpr int each = 18000;
    std::vector<L*> layers; std::vector<float> l ((size_t) each * 8, 0.0f), r = l; bool any = false;
    const juce::ScopedNoDenormals quick;
    for (int k = 0; k < 8; ++k)
    {
        const int i = pads8[k]; if (isMuted (i)) continue;
        for (auto& y : padData[(size_t) i]->layers)
        {
            if (y.muted || ! y.ok()) continue;
            const float g = juce::Decibels::decibelsToGain (y.gainDb + pads[(size_t) i].value (pVol)); any = true;
            if (y.live != nullptr)
            {
                if (layers.size() < 10) layers.push_back (&y.live->block);
                kit::Live v (y.live->write()); v.prepare (rate); rig::RigBuses b; b.prepare (kit::Live::maxChunk); juce::Random q (1); v.strike ({ 0.85f, pads[(size_t) i].value (pTune), 1, 0, 0, 1, false }, q);
                for (int at = 0; at + 120 <= each; at += 120) { float a[120] {}, c[120] {}; v.render (a, c, 120, b, 120.0); for (int n = 0; n < 120; ++n) { l[(size_t) (k * each + at + n)] += a[n] * g; r[(size_t) (k * each + at + n)] += c[n] * g; } }
            }
            else
            {
                const auto& s = y.sample->audio; const double step = y.sample->rate / rate * std::exp2 ((pads[(size_t) i].value (pTune) + y.tune) / 12.0); const float* x = s.getReadPointer (0); const float* z = s.getNumChannels() > 1 ? s.getReadPointer (1) : x;
                for (int n = 0; n < each; ++n) { const int p = (int) (n * step); if (p >= s.getNumSamples()) break; l[(size_t) (k * each + n)] += x[p] * g; r[(size_t) (k * each + n)] += z[p] * g; }
            }
        }
    }
    if (! any) return {};
    auto v = rig::kin::describe (layers);
    const auto m = rig::kin::moments (l, r, rate, 65.406, 24, 128);
    if (! m.empty()) v.setProperty ("cut", L::cutRef ("From " + rig::kin::plainName (kitName), m), nullptr);
    v.setProperty ("bands", rig::kin::bandsText (rig::kin::bandsOf (l, r, rate)), nullptr);
    return v;
}

bool KitsmithProcessor::matchTo (const juce::ValueTree& sound, const juce::String& name, float amount)
{
    amount = juce::jlimit (0.0f, 1.0f, amount);
    const auto wave = rig::kin::cut (sound, name);
    if (! sound.isValid() || wave.isEmpty()) return false;
    checkpoint(); const juce::ScopedValueSetter<bool> one (holdUndo, true);
    auto& rng = juce::Random::getSystemRandom();
    auto somewhere = [&rng] (float lo, float hi) { return lo + (hi - lo) * rng.nextFloat(); };
    // the kind of kit the browser is showing, or the one that is here
    if (! browserFilter.isEmpty()) { const juce::ScopedValueSetter<bool> follow (diceFollowsBrowser, true); rollKit (0.5f + 0.25f * amount); }
    // its materials and dirts
    std::vector<std::unique_ptr<L>> models; std::vector<float> dirts;
    for (auto& t : rig::kin::partsOf (sound, "layer")) { auto b = std::make_unique<L>(); b->fromState (t); if (b->getBase (L::pFDrive) > 1.0f) dirts.push_back (b->getBase (L::pDirt)); if (b->isModel()) models.push_back (std::move (b)); }
    for (auto& d : juce::StringArray::fromTokens (sound["dirts"].toString(), " ", "")) dirts.push_back (d.getFloatValue());   // (a guitar rig's)
    const float near = 1.0f - 0.5f * amount; int changed = 0;
    for (int i = 0; i < numPads; ++i)
    {
        if (locked[(size_t) i] || sectionLock[(size_t) i][SecLayers]) continue;
        auto ls = getLayers (i); bool touched = false;
        for (auto& y : ls)
        {
            if (y.live == nullptr || y.locked) continue;
            const auto was = y.live->write(); kit::Live v (was); auto& b = v.block; juce::String err;
            // what is only there to be low, or to be noise, stays so
            const bool sub = ! b.isModel() && b.getBase (L::pTune) <= -9.0f && b.waveRef().startsWith ("Basic"), noise = ! b.isModel() && b.getBase (L::pNoise) > 45.0f;
            if (sub || noise || rng.nextFloat() > 1.0f - 0.55f * amount) { if (! dirts.empty() && b.getBase (L::pFDrive) > 1.0f && rng.nextFloat() < near) { b.set (L::pDirt, dirts[(size_t) rng.nextInt ((int) dirts.size())]); y = same (y, v.write()); touched = true; } continue; }
            const float loud = kit::loudnessOf (was);
            if (b.isModel() && ! models.empty() && rng.nextFloat() < 0.65f)
            {
                const auto& m = *models[(size_t) rng.nextInt ((int) models.size())];
                for (int q : { (int) L::pMat, (int) L::pRough, (int) L::pStiff, (int) L::pChaos, (int) L::pMorph }) b.set (q, b.getBase (q) + (m.getBase (q) - b.getBase (q)) * near * (q == L::pMorph ? 0.5f : 1.0f));
            }
            else
            {
                const bool model = b.isModel(); b.set (L::pSource, 0.0f); if (! b.loadWave (wave, err)) continue;
                b.set (L::pPos, somewhere (0, 90)); b.set (L::pPathB, somewhere (-20, 30)); b.set (L::pPathC, somewhere (-20, 40)); b.set (L::pPathD, somewhere (-20, 40)); b.set (L::pPathTime, somewhere (0.15f, 1.2f));
                if (model) { b.set (L::pUni, (float) (1 + rng.nextInt (3))); b.set (L::pDet, somewhere (6, 20)); b.set (L::pNoise, somewhere (0, 18)); b.set (L::pASus, 0); b.set (L::pModBy, 0); }
                // (a wave rings for as long as its envelope says: no longer than the thing it replaces)
                if (model) b.set (L::pADec, juce::jmin (b.getBase (L::pADec), b.getBase (L::pRing) * 450.0f + 60.0f));
            }
            if (! dirts.empty() && b.getBase (L::pFDrive) > 1.0f && rng.nextFloat() < near) b.set (L::pDirt, dirts[(size_t) rng.nextInt ((int) dirts.size())]);
            b.set (L::pVLevel, juce::jlimit (-40.0f, 6.0f, b.getBase (L::pVLevel) + juce::jlimit (-18.0f, 14.0f, juce::jmax (-46.0f, loud) - kit::loudnessOf (v.write()))));
            y = same (y, v.write()); touched = true; ++changed;
        }
        if (! touched) continue;
        juce::ReferenceCountedObjectPtr<PadData> d = new PadData (*padData[(size_t) i]); d->layers = ls; swapPad (i, d);
    }
    if (changed == 0) return false;
    if (const float q = loudness(); q > -60.0f) *volume = juce::jlimit (-24.0f, 6.0f, -18.0f - q);
    kitName = "Kit from " + rig::kin::plainName (name);
    edited();
    return true;
}

kit::Layer KitsmithProcessor::same (const kit::Layer& l, const juce::String& source)
{
    auto n = kit::makeLayer (source); n.gainDb = l.gainDb; n.pan = l.pan; n.tune = l.tune; n.velLo = l.velLo; n.velHi = l.velHi; n.start = l.start; n.reverse = l.reverse; n.locked = l.locked; n.muted = l.muted; n.solo = l.solo; return n;
}
} // namespace ts
