#include "Kitsmith.h"
#include "KitSamples.h"
#include "Engine/Backstage.h"

namespace ts
{
using F = kit::Fx;
namespace
{
/** What each of the browser's words asks of the pads' effects. */
struct Wish { const char* word; std::vector<F::Type> from; int pads; const char* says; };
const std::vector<Wish>& wishes()
{
    static const std::vector<Wish> w {
        { "Distorted", { F::Drive, F::Punish, F::Crush }, 3, "Drive, Punish or Crush on three pads." },
        { "Dirty", { F::Drive, F::Crush, F::Tape }, 3, "Drive, Crush or Tape on three pads." },
        { "Aggressive", { F::Punish, F::Drive, F::Transient }, 3, "Punish, Drive or a harder attack on three." },
        { "Industrial", { F::Crush, F::Resonator, F::Punish }, 3, "Crush, Punish and ringing metal." },
        { "Metallic", { F::Resonator }, 3, "Three pads rung through metal." },
        { "Punchy", { F::Transient, F::Punish }, 4, "Harder attacks: Transient and Punish." },
        { "Tight", { F::Transient }, 3, "Shorter tails on three pads." },
        { "Huge", { F::Reverb, F::Punish }, 4, "Rooms and Punish on four pads." },
        { "Roomy", { F::Reverb }, 4, "Rooms on four pads." },
        { "Cinematic", { F::Reverb, F::Tape }, 3, "Rooms and tape on three pads." },
        { "Trailer", { F::Reverb, F::Punish }, 3, "A big room or Punish on three pads." },
        { "Epic", { F::Reverb, F::Punish }, 3, "Rooms and Punish." },
        { "Tribal", { F::Reverb, F::Tape }, 3, "Rooms and tape on three pads." },
        { "Doom", { F::Drive, F::Reverb }, 3, "Drive and dark rooms." },
        { "Trap", { F::Reverb, F::Delay, F::Width }, 2, "A room on the clap, an echo or width up top." },
        { "Electronic", { F::Filter, F::Delay }, 2, "Filters and a delay on two pads." },
        { "Mechanical", { F::Crush, F::Resonator, F::Delay }, 3, "Crush, metal and short echoes." },
        { "Driving", { F::Delay, F::Transient }, 2, "An echo in time with the song." },
        { "Chaotic", { F::Crush, F::Delay, F::Resonator, F::Filter }, 4, "Crush, echoes, metal and filters." },
        { "Lo-fi", { F::Tape, F::Crush }, 5, "Tape and Crush on five pads." },
        { "Vintage", { F::Tape }, 4, "Tape on four pads." },
        { "Dark", { F::Tape, F::Reverb, F::Filter }, 3, "Tape, dark rooms and filters." },
        { "Tense", { F::Delay, F::Filter, F::Resonator }, 3, "Echoes, filters and metal." },
        { "Synthetic", { F::Filter, F::Chorus }, 2, "Filters and chorus on two pads." },
        { "Deep", { F::Punish, F::Reverb }, 2, "Punish low down, a room above it." },
        { "Melancholic", { F::Reverb, F::Delay, F::Tape }, 3, "Rooms, echoes and tape." } };
    return w;
}
bool lowPad (int i) { return i == 0 || i == 9; }
bool roomy (F::Type t) { return t == F::Reverb || t == F::Delay || t == F::Chorus || t == F::Width; }

/** How much louder a hit comes out than it went in, in dB. */
float gainOf (const kit::FxSettings& set, bool low)
{
    const juce::ScopedNoDenormals quick; kit::FxUnit u; u.prepare (48000.0); u.prepareFor ((F::Type) set.type.load()); u.reset(); u.hit();
    juce::Random r (3); double a = 0, b = 0; float lp = 0;
    for (int k = 0; k < 40; ++k)
    {
        float L[256], R[256]; for (int i = 0; i < 256; ++i) { const float t = (float) (k * 256 + i) / 48000.0f, e = std::exp (-t * 14.0f) * 0.6f, n = r.nextFloat() * 2 - 1; lp += 0.3f * (n - lp); L[i] = R[i] = e * (low ? std::sin (6.2832f * 70.0f * t) : 0.5f * std::sin (6.2832f * 210.0f * t) + 0.6f * lp); a += L[i] * L[i]; }
        u.process (set, L, R, 256, 120.0); for (int i = 0; i < 256; ++i) b += 0.5 * (L[i] * L[i] + R[i] * R[i]);
    }
    return (float) (10.0 * std::log10 ((b + 1.0e-9) / (a + 1.0e-9)));
}
}

std::vector<std::pair<juce::String, juce::String>> KitsmithProcessor::dressPlan() const
{
    std::vector<std::pair<juce::String, juce::String>> v; if (! diceFollowsBrowser) return v;
    for (auto& w : wishes()) if (browserFilter.tags.contains (w.word)) v.push_back ({ w.word, w.says }); return v;
}

void KitsmithProcessor::putFx (int pad, F::Type t, juce::Random& r)
{
    int slot = -1; for (int k = 0; k < numPadFx; ++k) if (const auto& s = padFxSet[(size_t) pad][(size_t) k]; slot < 0 && ! s.locked && s.type.load() == F::Off) slot = k;
    if (slot < 0) return; auto& s = padFxSet[(size_t) pad][(size_t) slot]; const bool low = lowPad (pad), top = pad >= 4 && pad <= 6; auto some = [&r] (float lo, float hi) { return lo + (hi - lo) * r.nextFloat(); };
    for (int tries = 0; tries < 5; ++tries)
    {
        s.set (t, true); s.on = true; auto k = [&s] (int i, float v) { s.knob[(size_t) i] = v; };
        switch (t)
        {
            case F::Drive: k (0, some (30, 120)); k (1, some (35, low ? 55.0f : 65.0f)); k (2, (float) r.nextInt (top ? 2 : 7)); s.mix = some (0.35f, 0.9f); break;
            case F::Crush: k (0, some (5, 11)); k (1, std::exp (some (std::log (5000.0f), std::log (22000.0f)))); k (2, some (10, 90)); s.mix = some (0.3f, 0.75f); break;
            case F::Filter: k (0, std::exp (some (std::log (low ? 250.0f : 700.0f), std::log (low ? 1800.0f : 6000.0f)))); k (1, some (15, 60)); k (2, low || r.nextFloat() < 0.6f ? 0.0f : 1.0f); k (3, some (25, 85)); s.mix = some (0.6f, 1.0f); break;
            case F::Transient: k (0, some (25, 75)); k (1, some (-60, 10)); k (2, some (0, 35)); s.mix = 1.0f; break;
            case F::Punish: k (0, some (35, 80)); k (1, some (30, 110)); k (2, some (35, 65)); s.mix = some (0.4f, 0.85f); break;
            case F::Resonator: k (0, std::exp (some (std::log (90.0f), std::log (700.0f)))); k (1, some (55, 88)); k (2, some (20, 70)); k (3, some (25, 65)); s.mix = some (0.2f, 0.5f); break;
            case F::Tape: k (0, some (30, 80)); k (1, some (5, 30)); k (2, some (20, 65)); s.mix = 1.0f; break;
            case F::Delay: { static const float in[] { 2, 3, 4, 4, 5, 5 }; k (0, in[r.nextInt (6)]); k (1, some (15, 50)); k (2, some (25, 60)); k (3, some (40, 90)); s.mix = some (0.12f, 0.3f); break; }
            case F::Reverb: k (0, some (35, 90)); k (1, some (0.6f, 3.2f)); k (2, some (35, 70)); k (3, some (0, 35)); s.mix = some (0.12f, 0.34f); break;
            case F::Chorus: k (0, some (0.2f, 1.5f)); k (1, some (25, 65)); s.mix = some (0.25f, 0.6f); break;
            case F::Width: k (0, some (120, 180)); s.mix = 1.0f; break;
            default: break;
        }
        // (as loud after as before; one that swallows the hit is thrown again)
        const float g = gainOf (s, low); if (g < -14 || g > 20) continue;
        auto& p = pads[(size_t) pad]; if (! sectionLock[(size_t) pad][SecSound]) p.setValue (pVol, juce::jlimit (-30.0f, 9.0f, p.value (pVol) - g)); prepareSlot (pad, slot); return;
    }
    s.set (F::Off); prepareSlot (pad, slot);
}

void KitsmithProcessor::dress (juce::Random& r, int only)
{
    auto free = [&] (int i) { return ! locked[(size_t) i] && ! sectionLock[(size_t) i][SecPadFx] && ! padData[(size_t) i]->layers.empty(); };
    auto has = [&] (int i, const std::vector<F::Type>& any) { for (auto& s : padFxSet[(size_t) i]) if (s.on && std::find (any.begin(), any.end(), (F::Type) s.type.load()) != any.end()) return true; return false; };
    auto count = [&] (int i) { int n = 0; for (auto& s : padFxSet[(size_t) i]) n += s.type.load() != F::Off; return n; };
    std::vector<int> open; for (int i = 0; i < numPads; ++i) if ((only < 0 || only == i) && free (i)) open.push_back (i);
    if (diceFollowsBrowser) for (auto& w : wishes())
    {
        if (! browserFilter.tags.contains (w.word)) continue;
        int left = only >= 0 ? 1 : w.pads; for (int i : open) if (has (i, w.from)) --left;
        // the pads heard most, more often than not, first
        auto order = open; std::vector<float> key ((size_t) numPads); for (int i : order) key[(size_t) i] = r.nextFloat() + (i < 5 || (i >= 7 && i <= 9) ? 0.5f : 0.0f) - 0.4f * (float) count (i); std::sort (order.begin(), order.end(), [&] (int a, int b) { return key[(size_t) a] > key[(size_t) b]; });
        for (int i : order)
        {
            if (left <= 0) break; if (count (i) >= numPadFx || has (i, w.from)) continue;
            std::vector<F::Type> can; for (auto t : w.from) if (! (lowPad (i) && roomy (t))) can.push_back (t); if (can.empty()) continue;
            putFx (i, can[(size_t) r.nextInt ((int) can.size())], r); --left;
        }
    }
    // the pads with nothing: now and then something small of their own
    static const std::vector<F::Type> any { F::Transient, F::Drive, F::Punish, F::Reverb, F::Tape, F::Crush, F::Delay, F::Resonator };
    for (int i : open) if (count (i) == 0 && r.nextFloat() < 0.22f) { const auto t = any[(size_t) r.nextInt ((int) any.size())]; if (! (lowPad (i) && roomy (t))) putFx (i, t, r); }
}

void KitsmithProcessor::takeSamples (juce::Random& r, float amount, int only)
{
    if (rig::SoundFolder::get().count() == 0) return;
    const bool asked = diceFollowsBrowser && browserFilter.tags.contains ("Your samples"); if (! asked && diceFollowsBrowser && browserFilter.tags.contains ("Modelled")) return;
    const float often = asked ? (only >= 0 ? 0.85f : 0.6f) : 0.12f * amount; juce::StringArray used; int got = 0;
    for (int go = 0; go < (asked && only < 0 ? 2 : 1); ++go)
        for (int i = 0; i < numPads; ++i)
        {
            if ((only >= 0 && i != only) || locked[(size_t) i] || sectionLock[(size_t) i][SecLayers] || (go > 0 && got >= 4)) continue; if (r.nextFloat() >= often) continue;
            auto ls = getLayers (i); if (ls.empty()) continue; int at = -1; for (int k = 0; k < (int) ls.size(); ++k) { if (kit::cutPath (ls[(size_t) k].source).isNotEmpty()) { at = -2; break; } if (at < 0 && ! ls[(size_t) k].locked) at = k; } if (at < 0) continue;
            const auto f = kit::findFor (i, r, used); if (f.source.isEmpty()) continue; auto l = kit::makeLayer (f.source); if (! l.ok()) continue; used.add (f.source); ++got;
            // instead of what is there, or on top of it (as loud as the pad's others are together)
            bool keep = false; for (auto& x : ls) keep = keep || x.locked; const bool over = keep || r.nextFloat() < 0.4f; l.gainDb = f.gainDb + (over ? -2.0f : 0.0f);
            juce::ReferenceCountedObjectPtr<PadData> d = new PadData (*padData[(size_t) i]); if (over) { d->layers.resize (juce::jmin (d->layers.size(), (size_t) 3)); d->layers.push_back (l); } else { d->layers = { l }; d->mode = Stack; pads[(size_t) i].name = kit::shortName (kit::cutPath (l.source)); } if (d->mode == Bands) d->mode = Stack;
            swapPad (i, d);
        }
}

//==============================================================================
rig::judge::Traits KitsmithProcessor::hear() const { rig::judge::Traits t; loudness (&t); if (t.ok) t.v[rig::judge::Traits::Loud] += volume->get(); return t; }

namespace
{
float gritOf (const kit::FxSettings& s)
{
    if (! s.on.load()) return 0; auto k = [&s] (int i) { return s.knob[(size_t) i].load(); }; const float mix = s.mix.load();
    switch ((F::Type) s.type.load()) { case F::Drive: return mix * juce::jlimit (0.0f, 1.0f, k (0) / 100.0f); case F::Punish: return mix * juce::jlimit (0.0f, 1.0f, k (0) * 0.01f * (0.35f + k (1) / 150.0f)); case F::Crush: return mix * juce::jlimit (0.1f, 1.0f, (12.0f - k (0)) / 7.0f); default: return 0; }
}
}
float KitsmithProcessor::gritAllowed() const { float a = 0.9f; if (diceFollowsBrowser) for (auto& t : browserFilter.tags) a = juce::jmax (a, t == "Distorted" ? 1.7f : t == "Dirty" || t == "Industrial" || t == "Aggressive" || t == "Chaotic" || t == "Lo-fi" ? 1.3f : 0.9f); return a; }
float KitsmithProcessor::grit() const
{
    // the drums heard most count for most; what is over the whole kit is over all of them
    float g = 0; for (int i = 0; i < numPads; ++i) { float p = 0; for (auto& s : padFxSet[(size_t) i]) p += gritOf (s); g += juce::jmin (1.2f, p) * (i < 5 ? 0.6f : 0.25f); }
    for (auto& s : masterFxSet) g += 1.6f * gritOf (s); return g + 0.012f * juce::jmax (0.0f, punish->get() - 20.0f);
}
void KitsmithProcessor::easeOff()
{
    // dirt over the whole kit takes the punch out of all of it at once: a little drive at most, and crushing only if it is asked for
    if (! masterLocked) for (int s = 0; s < numMasterFx; ++s)
    {
        auto& f = masterFxSet[(size_t) s]; if (f.locked || ! f.on.load()) continue; const auto t = (F::Type) f.type.load(); auto word = [this] (const char* w) { return diceFollowsBrowser && browserFilter.tags.contains (w); };
        if (t == F::Crush) { if (! word ("Lo-fi")) { f.set (F::Off); prepareSlot (-1, s); } else f.mix = juce::jmin (0.2f, f.mix.load()); }
        else if (t == F::Drive) f.mix = juce::jmin (word ("Distorted") ? 0.3f : 0.18f, f.mix.load());
        else if (t == F::Punish) f.mix = juce::jmin (0.4f, f.mix.load());
    }
    const float have = grit(), most = gritAllowed(); if (have <= most) return; const float by = most / have;
    for (int i = 0; i < numPads; ++i) if (! locked[(size_t) i] && ! sectionLock[(size_t) i][SecPadFx]) for (auto& s : padFxSet[(size_t) i]) if (! s.locked && gritOf (s) > 0) s.mix = s.mix.load() * by;
    if (! masterLocked) { for (auto& s : masterFxSet) if (! s.locked && gritOf (s) > 0) s.mix = s.mix.load() * by; }
}

std::unique_ptr<rig::judge::Contest> KitsmithProcessor::contest (float amount, int howMany, double seconds)
{
    auto here = std::make_shared<juce::String> (toXml().toString (juce::XmlElement::TextFormat().singleLine())); const auto seed = juce::Random::getSystemRandom().nextInt64();
    kit::kitLibrary(); kit::kitFavourites(); kit::Library::entries();        // (made before the threads want them)
    return std::make_unique<rig::judge::Contest> ([here, amount, seed]
    {
        auto q = std::make_shared<KitsmithProcessor>(); q->prepareToPlay (48000.0, 512); auto was = std::shared_ptr<juce::XmlElement> (juce::parseXML (*here));
        return [q, was, amount, seed] (int index, rig::judge::Entry& e)
        {
            if (was == nullptr) return false;
            q->fromXml (*was); q->ownDice = std::make_unique<juce::Random> (seed + index * 7919); q->undoStack.clear(); q->holdUndo = true; q->rollKit (amount, &e.traits); e.against = juce::jmin (30.0f, 14.0f * juce::jmax (0.0f, q->grit() - q->gritAllowed()));
            e.name = q->kitName; e.state = juce::ValueTree ("KIT"); e.state.setProperty ("xml", q->toXml().toString (juce::XmlElement::TextFormat().singleLine()), nullptr); return true;
        };
    }, rig::judge::Job::Beat, howMany, seconds);
}
void KitsmithProcessor::put (const rig::judge::Entry& e)
{
    if (const auto x = juce::parseXML (e.state["xml"].toString())) { checkpoint(); const auto pat = pattern; fromXml (*x); setPattern (pat); edited(); }
}

//==============================================================================
void KitsmithProcessor::rollPattern (float amount)
{
    checkpoint(); juce::StringArray words = browserFilter.tags; if (! diceFollowsBrowser) words.clear();
    if (diceFollowsBrowser && browserFilter.category.isNotEmpty()) words.addTokens (browserFilter.category, " &", "");
    if (words.isEmpty()) if (const int i = kit::findKitInfo (kitName); i >= 0) words = kit::kitLibrary()[(size_t) i].allTags();
    // locked pads keep what they play
    auto next = kit::roll (pattern, dice(), amount, words); bool any = false; for (int i = 0; i < numPads; ++i) any = any || locked[(size_t) i];
    if (any && next.rate == pattern.rate && next.steps == pattern.steps) { next.hits.erase (std::remove_if (next.hits.begin(), next.hits.end(), [&] (auto& h) { return locked[(size_t) h.pad]; }), next.hits.end()); for (auto& h : pattern.hits) if (locked[(size_t) h.pad]) next.hits.push_back (h); }
    setPattern (next); edited();
}
juce::MidiFile KitsmithProcessor::patternMidiFile() const { std::array<int, 16> n {}; for (int i = 0; i < numPads; ++i) n[(size_t) i] = pads[(size_t) i].note; auto p = pattern; p.tempo = (float) currentTempo(); if (p.name.isEmpty()) p.name = kitName; return p.midi (n); }

bool KitsmithProcessor::cutLoop (const juce::String& path, LoopPart part, juce::String& error)
{
    const auto cut = kit::cutUp (path, error); if (cut.pieces == 0) return false;
    checkpoint(); const juce::ScopedValueSetter<bool> one (holdUndo, true);
    if (part != OnlyRhythm)
    {
        for (int i = 0; i < numPads; ++i)
        {
            if (locked[(size_t) i]) continue; const auto& c = cut.pads[(size_t) i]; auto l = c.used ? kit::makeLayer (c.source) : kit::Layer(); if (c.used && ! l.ok()) { error = "Couldn't read it"; continue; }
            kit::DesignedKit::Pad p; p.label = c.used ? c.name : juce::String ("Empty"); p.level = true; if (c.used) p.layers.push_back ({ c.source, c.gainDb }); applyDesignedPad (i, p);
            pads[(size_t) i].setValue (pPan, 0); pads[(size_t) i].setValue (pVelSens, 1.0f);
        }
        // it should sound as it did: nothing over it to begin with
        loadMasterChain ("Clean"); *punish = 0; *twist = 0; *human = 0; *volume = 0; kitName = juce::File (path).getFileNameWithoutExtension();
    }
    if (part != OnlySounds) { auto p = cut.pattern; p.withSong = pattern.withSong; p.locked = pattern.locked; setPattern (p); }
    if (part != OnlyRhythm) if (const float l = loudness(); l > -60.0f) *volume = juce::jlimit (-24.0f, 6.0f, -18.0f - l);
    edited(); return true;
}
} // namespace ts
