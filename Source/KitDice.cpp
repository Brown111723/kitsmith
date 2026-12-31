#include "KitDice.h"
#include "Kitsmith.h"
#include "KitDrums.h"
#include "KitSamples.h"
#include "Engine/Backstage.h"

namespace ts
{
namespace kit
{
using L = rig::LayerBlock;

float loudnessOf (const juce::String& source, float tune)
{
    const juce::ScopedNoDenormals quick;
    Live v (source); v.prepare (24000.0);
    rig::RigBuses buses; buses.prepare (Live::maxChunk);
    juce::Random r (1); v.strike ({ 0.8f, tune, 1, 0, 0, 1, false }, r);
    const float slow = juce::jmin (2.6f, v.block.getBase (L::pAAtk) * 0.0011f);
    const int n = (int) ((0.5f + slow) * 24000.0f) / 120; std::vector<double> e;
    for (int k = 0; k < n; ++k) { float a[120] {}, b[120] {}; v.render (a, b, 120, buses, 120.0); double s = 0; for (int i = 0; i < 120; ++i) s += 0.5 * (a[i] * a[i] + b[i] * b[i]); e.push_back (s / 120); }
    double best = 0, sum = 0; for (size_t i = 0; i < e.size(); ++i) { sum += e[i]; if (i >= 12) sum -= e[i - 12]; best = juce::jmax (best, sum / 12); }
    return (float) (10 * std::log10 (best + 1.0e-12));
}

static void nudge (rig::Block& b, int i, juce::Random& r, float by)
{
    const auto& s = b.getSpecs()[(size_t) i];
    if (s.isChoice() || s.toggle || s.noRand) return;
    const float p = s.toProportion (b.getBase (i));
    if (p <= 0.001f && r.nextFloat() < 0.8f) return;
    b.set (i, s.fromProportion (juce::jlimit (0.0f, 1.0f, p + by * (r.nextFloat() + r.nextFloat() - 1.0f))));
}

static void settle (Live& v, float was)
{
    const float now = loudnessOf (v.write());
    v.block.set (L::pVLevel, juce::jlimit (-40.0f, 6.0f, v.block.getBase (L::pVLevel) + juce::jlimit (-18.0f, 14.0f, juce::jmax (-46.0f, was) - now)));
}

juce::String nudgeLive (const juce::String& source, juce::Random& r, float by)
{
    Live v (source); const float was = loudnessOf (source); auto& b = v.block;
    static const int shape[] { L::pPos, L::pBendW, L::pFold, L::pHarm, L::pNoise, L::pDet, L::pSpread, L::pMorph, L::pSize, L::pMat, L::pStiff, L::pRing, L::pBody, L::pForce, L::pRough, L::pChaos, L::pPlace, L::pEarL, L::pEarR };
    for (int i : shape) nudge (b, i, r, by * (i == L::pSize ? 0.5f : 1.0f));
    for (int i : { (int) L::pADec, (int) L::pPunch, (int) L::pWidth }) nudge (b, i, r, by * 0.6f);
    for (int i : { (int) L::pFCut, (int) L::pFRes, (int) L::pFDrive, (int) L::pFEnv }) nudge (b, i, r, by * 0.7f);
    auto lean = [&] (std::atomic<float>& x, float lo, float hi) { x = juce::jlimit (lo, hi, x.load() * std::exp2 (by * 2.0f * (r.nextFloat() + r.nextFloat() - 1.0f))); };
    if (std::abs (v.drop.load()) > 0.1f) { lean (v.drop, -36.0f, 48.0f); lean (v.dropTime, 5.0f, 4000.0f); }
    if (v.hits.load() > 1.5f) { lean (v.gap, 4.0f, 90.0f); if (r.nextFloat() < by) v.hits = juce::jlimit (2.0f, 8.0f, v.hits.load() + (r.nextBool() ? 1.0f : -1.0f)); }
    settle (v, was);
    return v.write();
}

juce::String swapLive (const juce::String& source, juce::Random& r, int pad, bool invent)
{
    Live v (source); const float was = loudnessOf (source); auto& b = v.block;
    if (invent)
    {
        // the same envelope, filter and place in the kit, on the wrong object
        const auto& o = rig::shelf::objects(); const float ring = b.isModel() ? b.getBase (L::pRing) : 1.0f, tune = b.getBase (L::pTune);
        rig::shelf::applyObject (b, o[(size_t) r.nextInt ((int) o.size())].name);
        if (b.getChoice (L::pExciter) != rig::ModelVoice::Hammer && b.getChoice (L::pExciter) != rig::ModelVoice::Pick) b.set (L::pExciter, (float) (r.nextBool() ? rig::ModelVoice::Hammer : rig::ModelVoice::Pick));
        b.set (L::pRing, ring); b.set (L::pTune, tune); b.set (L::pModBy, 0);
        settle (v, was);
        return v.write();
    }
    const auto from = drumsForPad (pad); if (from.empty()) return source;
    juce::String best; float off = 1.0e9f;
    for (int k = 0; k < 6; ++k)
    {
        const auto& d = drums()[(size_t) from[(size_t) r.nextInt ((int) from.size())]];
        const auto text = "live:" + juce::String (d.layers[(size_t) r.nextInt ((int) d.layers.size())]);
        Live o (text); auto lg = [] (float x) { return std::log2 (juce::jmax (1.0f, x)); };
        const float x = std::abs (o.block.getBase (L::pTune) - b.getBase (L::pTune)) / 6.0f + std::abs (lg (o.block.getBase (L::pADec)) - lg (b.getBase (L::pADec))) / 2.0f + (o.block.isModel() == b.isModel() ? 0.0f : 0.6f) + r.nextFloat();
        if (x < off && text != source) { off = x; best = text; }
    }
    if (best.isEmpty()) return source;
    Live o (best); o.block.set (L::pPan, b.getBase (L::pPan)); settle (o, was);
    return o.write();
}
} // namespace kit

//==============================================================================
std::vector<int> KitsmithProcessor::dicePool() const
{
    const auto& lib = kit::kitLibrary(); std::vector<int> out;
    if (diceFollowsBrowser && ! browserFilter.isEmpty())
    {
        out = kit::filterKits (browserFilter);
        if (! out.empty()) return out;
        // nothing has all of it: the ones with the most of it, the category before the words
        int most = 1;
        for (int i = 0; i < (int) lib.size(); ++i)
        {
            int n = browserFilter.category.isNotEmpty() && browserFilter.category == lib[(size_t) i].category ? 100 : 0;
            const auto t = lib[(size_t) i].allTags(); for (auto& x : browserFilter.tags) if (t.contains (x)) ++n;
            if (n > most) { most = n; out.clear(); }
            if (n == most) out.push_back (i);
        }
        if (! out.empty()) return out;
    }
    if (diceStyle == Modelled) for (int i = 0; i < (int) lib.size(); ++i) if (lib[(size_t) i].style == "Modelled") out.push_back (i);
    return out;
}

void KitsmithProcessor::varyPad (int pad, juce::Random& r, float amount)
{
    // everything here stays itself: only its settings move
    juce::ReferenceCountedObjectPtr<PadData> d = new PadData (*padData[(size_t) pad]);
    if (! sectionLock[(size_t) pad][SecLayers])
        for (auto& l : d->layers)
        {
            if (l.locked || ! l.ok()) continue;
            auto n = kit::makeLayer (kit::nudgeSource (l.current(), r, 0.04f + 0.3f * amount));
            if (! n.ok()) continue;
            n.gainDb = l.gainDb; n.pan = l.pan; n.tune = l.tune; n.velLo = l.velLo; n.velHi = l.velHi; n.start = l.start; n.reverse = l.reverse; n.muted = l.muted; n.solo = l.solo;
            l = n;
        }
    swapPad (pad, d);
    auto either = [&] (float by) { return by * (r.nextFloat() + r.nextFloat() - 1.0f); };
    if (! sectionLock[(size_t) pad][SecSound])
    {
        auto& p = pads[(size_t) pad];
        p.setValue (pTune, p.value (pTune) + either (1.5f * amount)); p.setValue (pDecay, juce::jlimit (15.0f, 100.0f, p.value (pDecay) + either (40.0f * amount)));
        for (int q : { (int) pLow, (int) pMid, (int) pHigh }) if (std::abs (p.value (q)) > 0.1f) p.setValue (q, p.value (q) + either (6.0f * amount));
        if (p.value (pFilter) > 0.5f) p.setValue (pCutoff, p.value (pCutoff) * std::exp2 (either (2.0f * amount)));
        if (p.value (pDrive) > 0.01f) p.setValue (pDrive, juce::jmax (0.0f, p.value (pDrive) + either (0.4f * amount)));
    }
    if (! sectionLock[(size_t) pad][SecPadFx]) for (int k = 0; k < numPadFx; ++k) varyFx (padFxSet[(size_t) pad][(size_t) k], r, amount);
}

void KitsmithProcessor::varyFx (kit::FxSettings& f, juce::Random& r, float amount)
{
    if (f.locked || f.type.load() == kit::Fx::Off) return;
    const auto& ks = kit::Fx::knobs ((kit::Fx::Type) f.type.load());
    for (int i = 0; i < kit::Fx::numKnobs; ++i)
    {
        const auto& s = ks[(size_t) i];
        if (! s.choices.isEmpty() || juce::String (s.name) == "Output" || juce::String (s.name) == "Feedback") continue;
        juce::NormalisableRange<float> nr (s.min, s.max); if (s.skewCentre > 0) nr.setSkewForCentre (s.skewCentre);
        const float p = nr.convertTo0to1 (juce::jlimit (s.min, s.max, f.knob[(size_t) i].load()));
        f.knob[(size_t) i] = nr.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, p + (0.05f + 0.3f * amount) * (r.nextFloat() + r.nextFloat() - 1.0f)));
    }
}

/** A pad's new layers, taken further: some made of something else. */
static void takeFurther (kit::DesignedKit::Pad& p, int pad, juce::Random& r, float amount)
{
    for (auto& l : p.layers)
        if (kit::Live::isLive (l.source))
        {
            const auto was = l.source;
            if (r.nextFloat() < juce::jmax (0.0f, amount - 0.8f)) l.source = kit::swapLive (l.source, r, pad, true);
            else if (r.nextFloat() < 0.7f * (amount - 0.35f)) l.source = kit::swapLive (l.source, r, pad, false);
            if (l.source != was && &l == &p.layers.front()) p.label = kit::Live (l.source).name();      // (it isn't that any more)
        }
}

kit::DesignedKit::Pad KitsmithProcessor::breedOne (const std::vector<int>& pool, int pad, juce::Random& r, float amount) const
{
    const float by = 0.03f + 0.17f * amount;
    // now and then a drum straight off the shelf, if modelled ones are wanted and it has something of what was asked for
    const auto& lib = kit::kitLibrary(); int modelled = 0; for (int i : pool) modelled += lib[(size_t) i].style == "Modelled";
    kit::DesignedKit::Pad p;
    if (r.nextFloat() < 0.45f * amount * (float) modelled / (float) juce::jmax (1, (int) pool.size()))
    {
        auto from = kit::drumsForPad (pad); std::vector<int> fits;
        for (int i : from) { bool has = browserFilter.tags.isEmpty() || ! diceFollowsBrowser; for (auto& t : browserFilter.tags) has = has || juce::StringArray::fromTokens (kit::drums()[(size_t) i].tags, ",", "").contains (t, true); if (has) fits.push_back (i); }
        if (! fits.empty()) p = kit::drumPad (fits[(size_t) r.nextInt ((int) fits.size())], padTune (pad), pad);
        for (auto& l : p.layers) l.source = kit::nudgeSource (l.source, r, by);
    }
    if (p.layers.empty()) p = kit::breedPad (pool, pad, r, by);
    takeFurther (p, pad, r, amount);
    return p;
}

float KitsmithProcessor::loudness (rig::judge::Traits* heard) const
{
    // kick, snare, hats, a low tom and a crash, played to one side
    const juce::ScopedNoDenormals quick;
    const juce::ScopedValueSetter<bool> hidden (rig::backstage, true);
    KitsmithProcessor k; k.prepareToPlay (48000.0, 512); k.fromXml (toXml()); *k.volume = 0.0f; k.pattern.withSong = false;
    juce::AudioBuffer<float> buf (juce::jmax (2, k.getTotalNumOutputChannels()), 512); std::vector<double> e;
    static const int hits[] { 36, 42, 38, 42, 36, 41, 38, 49 }; std::vector<float> all[2];
    for (int b = 0; b < 200; ++b)
    {
        juce::MidiBuffer m; if (b % 24 == 0 && b / 24 < 8) m.addEvent (juce::MidiMessage::noteOn (10, hits[b / 24], 0.9f), 0);
        k.processBlock (buf, m); double s = 0; for (int pr = 0; pr < buf.getNumChannels(); ++pr) for (int i = 0; i < 512; ++i) s += 0.5 * buf.getSample (pr, i) * buf.getSample (pr, i);
        e.push_back (s / 512);
        if (heard != nullptr) for (int c = 0; c < 2; ++c) for (int i = 0; i < 512; ++i) { float x = 0; for (int q = c; q < buf.getNumChannels(); q += 2) x += buf.getSample (q, i); all[c].push_back (x); }
    }
    if (heard != nullptr) *heard = rig::judge::Traits::of (all[0].data(), all[1].data(), (int) all[0].size(), 48000.0);
    // the loudest three tenths of a second
    double best = 0, sum = 0; for (size_t i = 0; i < e.size(); ++i) { sum += e[i]; if (i >= 28) sum -= e[i - 28]; best = juce::jmax (best, sum / 28); }
    return (float) (10.0 * std::log10 (best + 1.0e-12));
}

void KitsmithProcessor::rollPad (int pad, float amount)
{
    if (! juce::isPositiveAndBelow (pad, numPads)) return;
    checkpoint();
    auto& r = dice();
    if (amount < 0.42f) { varyPad (pad, r, amount); return; }
    const auto pool = dicePool();
    if (pool.empty()) { diceNudge = 0.03f + 0.17f * amount; dicePiece (pad); return; }
    const auto before = getLayers (pad); const auto keep = keepSections (pad);
    applyDesignedPad (pad, breedOne (pool, pad, r, amount));
    putBack (pad, keep); if (! sectionLock[(size_t) pad][SecLayers]) keepLockedLayers (pad, before);
    takeSamples (r, amount, pad); dress (r, pad);
    edited();
}

void KitsmithProcessor::rollLayer (int pad, int layer, float amount)
{
    checkpoint();
    auto layers = getLayers (pad);
    if (! juce::isPositiveAndBelow (layer, (int) layers.size()) || layers[(size_t) layer].locked) return;
    auto& r = dice(); auto& l = layers[(size_t) layer];
    if (l.live == nullptr && amount >= 0.42f)
    {
        // one of the user's own is changed for another of them
        const auto path = kit::cutPath (l.source); const auto f = path.isEmpty() ? kit::Found() : kit::findFor (pad, r, { l.source });
        if (f.source.isEmpty()) { diceLayer (pad, layer); return; }
        l = same (l, f.source); l.gainDb = f.gainDb; juce::ReferenceCountedObjectPtr<PadData> d = new PadData (*padData[(size_t) pad]); d->layers[(size_t) layer] = l; swapPad (pad, d); return;
    }
    auto src = l.current();
    if (l.live != nullptr && amount >= 0.42f) src = kit::swapLive (src, r, pad, r.nextFloat() < (amount - 0.42f) * 0.9f);
    auto n = kit::makeLayer (kit::nudgeSource (src, r, 0.04f + 0.3f * amount));
    if (! n.ok()) return;
    n.gainDb = l.gainDb; n.pan = l.pan; n.tune = l.tune; n.velLo = l.velLo; n.velHi = l.velHi; n.muted = l.muted; n.solo = l.solo;
    juce::ReferenceCountedObjectPtr<PadData> d = new PadData (*padData[(size_t) pad]);
    d->layers[(size_t) layer] = n;
    swapPad (pad, d);
}

void KitsmithProcessor::rollFx (int pad, int slot, float amount)
{
    checkpoint();
    auto& r = dice();
    if (amount >= 0.42f) { diceFx (pad, slot, 1.0f); return; }
    bool any = false;
    for (int k = 0; k < (pad < 0 ? numMasterFx : numPadFx); ++k) if (slot < 0 || k == slot) { auto& f = pad < 0 ? masterFx (k) : padFx (pad, k); any = any || f.type.load() != kit::Fx::Off; varyFx (f, r, amount); }
    if (! any) { diceFx (pad, slot < 0 ? 0 : slot, 1.0f); auto& f = pad < 0 ? masterFx (juce::jmax (0, slot)) : padFx (pad, juce::jmax (0, slot)); f.mix = f.mix.load() * 0.5f; }
    edited();
}

void KitsmithProcessor::rollKit (float amount, rig::judge::Traits* heard)
{
    checkpoint();
    auto& r = dice();
    if (amount < 0.42f)
    {
        for (int i = 0; i < numPads; ++i) if (! locked[(size_t) i]) varyPad (i, r, amount);
        if (! masterLocked) for (auto& f : masterFxSet) varyFx (f, r, amount * 0.7f);
        edited(); if (heard != nullptr) *heard = hear(); return;
    }
    const auto pool = dicePool();
    if (pool.empty()) { diceNudge = 0.03f + 0.17f * amount; diceKit(); dress (r); easeOff(); if (heard != nullptr) *heard = hear(); return; }
    const auto& lib = kit::kitLibrary();
    const auto base = kit::kitSnapshot (lib[(size_t) pool[(size_t) r.nextInt ((int) pool.size())]].name);
    kit::DesignedKit k = base;
    std::array<std::vector<kit::Layer>, numPads> before; std::array<Sections, numPads> keep;
    for (int i = 0; i < numPads; ++i)
    {
        before[(size_t) i] = getLayers (i); keep[(size_t) i] = keepSections (i);
        if (locked[(size_t) i]) continue;
        // mostly the kit it is shaped like; further right, more from the others
        if (r.nextFloat() < 0.15f + 0.7f * (amount - 0.4f)) k.pads[(size_t) i] = breedOne (pool, i, r, amount);
        else { k.pads[(size_t) i] = kit::nudgedPad (base.pads[(size_t) i], r, 0.03f + 0.17f * amount); takeFurther (k.pads[(size_t) i], i, r, amount * 0.8f); }
    }
    // the hats are one pair of hats
    if (const int h = kit::findDrum (k.pads[4].label); h >= 0) for (int i : { 5, 6 }) if (! locked[(size_t) i]) k.pads[(size_t) i] = kit::nudgedPad (kit::drumPad (h, 0, i), r, 0.03f + 0.1f * amount);
    if (r.nextFloat() < 0.5f * amount) k.masterChain = kit::kitSnapshot (lib[(size_t) pool[(size_t) r.nextInt ((int) pool.size())]].name).masterChain;
    juce::StringArray master; for (auto& m : masterFxSet) master.add (m.toString());
    applyDesignedKit (k, true);
    for (int i = 0; i < numPads; ++i) if (! locked[(size_t) i]) { putBack (i, keep[(size_t) i]); if (! sectionLock[(size_t) i][SecLayers]) keepLockedLayers (i, before[(size_t) i]); }
    for (int s = 0; s < numMasterFx; ++s) if (masterLocked || juce::StringArray::fromTokens (master[s], "|", "")[3] == "1") { masterFxSet[(size_t) s].fromString (master[s]); prepareSlot (-1, s); }
        else varyFx (masterFxSet[(size_t) s], r, amount * 0.4f);
    takeSamples (r, amount); dress (r); easeOff();
    if (const float l = loudness (heard); l > -60.0f) { *volume = juce::jlimit (-24.0f, 6.0f, -18.0f - l); if (heard != nullptr) heard->v[rig::judge::Traits::Loud] += volume->get(); }
    auto called = browserFilter; called.tags.removeString (kit::yourSamples); called.search.clear();
    kitName = "New " + (called.isEmpty() || ! diceFollowsBrowser ? juce::String ("kit") : called.describe().toLowerCase() + " kit");
    edited();
}

KitsmithProcessor::Sections KitsmithProcessor::keepSections (int i) const
{
    Sections k; k.data = padData[(size_t) i]; k.name = pads[(size_t) i].name;
    for (int p = 0; p < numPadParams; ++p) k.params[(size_t) p] = pads[(size_t) i].value (p);
    for (int s = 0; s < numPadFx; ++s) k.fx.add (padFxSet[(size_t) i][(size_t) s].toString());
    return k;
}
void KitsmithProcessor::putBack (int i, const Sections& k)
{
    if (sectionLock[(size_t) i][SecLayers]) { swapPad (i, new PadData (*k.data)); pads[(size_t) i].name = k.name; }
    if (sectionLock[(size_t) i][SecSound]) for (int p = 0; p < numPadParams; ++p) if (p != pOut) pads[(size_t) i].setValue (p, k.params[(size_t) p]);
    if (sectionLock[(size_t) i][SecPadFx]) for (int s = 0; s < numPadFx; ++s) { padFxSet[(size_t) i][(size_t) s].fromString (k.fx[s]); prepareSlot (i, s); }
}
float KitsmithProcessor::padTune (int pad) const { static const float t[16] { 0, 0, 0, 0, 0, 0, 0, 5, 0, -5, 0, 0, 0, 0, 0, 0 }; return t[(size_t) juce::jlimit (0, 15, pad)]; }
void KitsmithProcessor::putDrum (int pad, int drum)
{
    checkpoint();
    if (! juce::isPositiveAndBelow (pad, numPads)) return;
    applyDesignedPad (pad, kit::drumPad (drum, padTune (pad), pad));
    edited();
}
} // namespace ts
