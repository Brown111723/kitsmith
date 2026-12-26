#include "KitDesign.h"
#include "Kitsmith.h"

namespace ts::kit
{
/*  The acoustic kits. One real kit underneath (the Salamander Drumkit: an 18" kick and a second kick, two birch
    snares on and off, a 12" rack and 14" floor tom, a Stagg hat, Paiste and Stagg crashes, chinas, splash and two
    rides, recorded through the overheads), built in with three or four dynamics and up to four hits each. Every
    drum plays its velocity layers with round robins (no machine-gun repeats), and each kit is a different tuning,
    processing and mix of it: the way a rock, metal, punk or indie record treats a kit.

    The direction came from what's described of IOF Drummer's and Bedroom Drummer's kits (an acrylic 22x18 kick,
    a bronze snare, four toms, a low China and FX splash for metalcore and pop punk; old acrylic kicks, brass
    snares, dry or aged and dreamy for bedroom pop and post punk) and from how Heavyocity layers and processes
    acoustic drums - not from their samples, which aren't used. */

namespace
{
using FT = Fx::Type;
using L = DesignedKit::Layer;
DesignedKit::FxDef fx (FT t, float k0, float k1, float k2, float k3, float mix = 1.0f)
{
    DesignedKit::FxDef f; f.type = t; f.k[0] = k0; f.k[1] = k1; f.k[2] = k2; f.k[3] = k3; f.mix = mix; return f;
}

/** The dynamics an articulation was recorded at, loudest first, and how many hits each. */
struct Art { const char* name; std::vector<const char*> dyn; int hits; };
const Art kickA { "Kick A", { "FF", "F", "P" }, 3 }, kickB { "Kick B", { "FF", "F", "P" }, 3 };
const Art snareA { "Snare A", { "FF", "F", "MP", "Ghost" }, 3 }, snareB { "Snare B", { "FF", "F", "MP", "Ghost" }, 3 };
const Art snareAOff { "Snare A Off", { "F", "P" }, 2 }, snareBOff { "Snare B Off", { "F", "P" }, 2 };
const Art stick { "Cross Stick", { "F" }, 3 };
const Art tomHi { "Tom High", { "FF", "F", "P" }, 3 }, tomLo { "Tom Floor", { "FF", "MP", "PP" }, 3 };
const Art hatClosed { "Hat Closed", { "F", "P" }, 4 }, hatPedal { "Hat Pedal", { "MP" }, 3 }, hatHalf { "Hat Half", { "F", "P" }, 2 },
          hatOpen { "Hat Open", { "FF", "F", "P" }, 2 };
const Art crash18 { "Crash 18", { "FF", "P" }, 2 }, crash20 { "Crash 20 Thin", { "FF", "P" }, 2 }, crash16 { "Crash 16", { "FF" }, 2 },
          china20 { "China 20", { "FF" }, 3 }, china18 { "China 18", { "FF" }, 2 }, splash { "Splash 8", { "F", "P" }, 2 },
          ride20 { "Ride 20", { "FF", "MP" }, 3 }, rideDark { "Ride 20 Dark", { "FF", "MP", "PP" }, 2 }, bell { "Ride Bell", { "F" }, 3 },
          bellDark { "Ride Bell Dark", { "F" }, 2 }, rideCrash { "Ride Crash", { "FF" }, 2 }, cowbell { "Cowbell", { "FF", "MP", "P" }, 2 };

/** An articulation as velocity layers with round robins: each dynamic gets a slice of the velocity range
    (the loudest the top), each hit in it a layer. Ghost notes take only the softest touches. */
std::vector<L> layers (const Art& a, float tune = 0.0f, float gainDb = 0.0f, bool onlyTop = false)
{
    std::vector<L> out;
    const int n = onlyTop ? 1 : (int) a.dyn.size();
    // the split points, loudest first: 4 dynamics 104/78/40, 3: 100/60, 2: 80
    std::vector<int> lo;
    if (n == 1) lo = { 1 };
    else if (n == 2) lo = { 80, 1 };
    else if (n == 3) lo = { 100, 60, 1 };
    else lo = { 104, 72, 34, 1 };
    for (int d = 0; d < n; ++d)
    {
        const int hi = d == 0 ? 127 : lo[(size_t) d - 1] - 1;
        for (int h = 1; h <= a.hits; ++h)
        {
            L l;
            l.source = juce::String ("perc:") + a.name + " " + a.dyn[(size_t) d] + " " + juce::String (h);
            l.velLo = lo[(size_t) d]; l.velHi = hi; l.tune = tune; l.gainDb = gainDb;
            out.push_back (l);
        }
    }
    return out;
}

/** How a kit is treated: which drums, how they're tuned, and how hard each is processed. */
struct Mix
{
    const Art* kick = &kickA;
    const Art* snare = &snareA;
    const Art* crash = &crash18;
    const Art* crash2 = &crash20;
    const Art* ride = &ride20;
    const Art* rideBell = &bell;
    const Art* china = &china20;
    float kickTune = 0, snareTune = 0, tomTune = 0, cymTune = 0;
    bool snareOff = false;      // snares off (a dry, tom-like snare)
    bool triggered = false;     // metal: the kick plays its loudest hit every time, with a beater click on top
    float click = 0.3f;         // kick: how much beater (0 .. 1)
    float lowEnd = 3.0f;        // kick: low shelf (dB)
    float scoop = -3.0f;        // kick: the boxy mids cut (dB)
    float crack = 2.0f;         // snare: high shelf (dB)
    float body = 1.0f;          // snare: its low-mid body (dB)
    float squash = 0.4f;        // compression on the drums (0 gentle .. 1 slammed)
    float drive = 0.0f;         // grit on the kick and snare
    float verb = 0.15f;         // snare and toms' room (0 dry .. 1 huge)
    float verbSize = 50.0f;     // its size
    float verbTime = 1.4f;      // and length (s)
    float gate = 0.0f;          // the snare's room cut short (0 off .. 1 tight: the eighties)
    float hatTone = 0.0f;       // hats: dark .. bright (dB)
    float cymTone = 0.0f;       // cymbals: dark .. bright (dB)
    float age = 0.0f;           // an old record: tape, less top, a little wobble (0 .. 1)
    float decay = 100.0f;       // the toms' and kick's length (%)
};

DesignedKit::Pad pad (const char* label, std::vector<L> ls, std::vector<DesignedKit::FxDef> f = {}, int mode = 1, float vol = 0.0f, float tune = 0.0f, float decay = 100.0f)
{
    DesignedKit::Pad p;
    p.label = label; p.layers = std::move (ls); p.fx = std::move (f); p.mode = mode; p.volDb = vol; p.tune = tune; p.decayPct = decay;
    return p;
}

DesignedKit acoustic (const char* name, const char* category, const char* blurb, const Mix& m, const char* chain, float punish = 0, float twist = 0, float volume = -3)
{
    DesignedKit k;
    k.name = name; k.category = category; k.blurb = blurb; k.masterChain = chain; k.punish = punish; k.twist = twist; k.volumeDb = volume;
    const float sq = m.squash;
    auto comp = [&] (float extra = 0.0f) { const float s2 = juce::jlimit (0.0f, 1.0f, sq + extra); return fx (FT::Comp, -12.0f - 18.0f * s2, 2.0f + 6.0f * s2, 8.0f - 6.0f * s2, 90.0f + 120.0f * (1.0f - s2)); };
    auto room = [&] (float amt) { return fx (FT::Reverb, m.verbSize, m.verbTime, 45.0f + 30.0f * m.age, 10.0f, juce::jlimit (0.0f, 0.6f, amt)); };

    // 0 kick: the beater and the shell, the low end lifted and the box cut; metal kicks triggered with a click
    {
        std::vector<L> ls;
        if (m.triggered)
        {
            ls = layers (*m.kick, m.kickTune, 0.0f, true);
            Synth click;
            click.piece = Piece::Kick; click.tone = 1.0f; click.body = 0.15f; click.snap = 1.0f; click.decay = 0.05f; click.dirt = 0.1f; click.pitch = 0.9f; click.seed = 7;
            // the click plays alongside whichever hit comes round (round robin among the hits, the click stacked)
            for (auto& l : ls) l.gainDb = 0.0f;
            ls.push_back ({ click.toSource(), -14.0f + 10.0f * m.click, 0, 0, 1, 127 });
        }
        else ls = layers (*m.kick, m.kickTune);
        std::vector<DesignedKit::FxDef> f { fx (FT::EQ, m.lowEnd, m.scoop, 380, 2.0f + 6.0f * m.click),
                                            fx (FT::Transient, 20.0f + 50.0f * m.click, -10.0f - 20.0f * m.squash, m.triggered ? 20.0f : 0.0f, 0) };
        f.push_back (m.drive > 0.05f ? fx (FT::Drive, 20.0f + 50.0f * m.drive, 50, 1, -3, 0.5f) : comp (0.1f));
        auto p = pad ("Kick", ls, f, m.triggered ? 0 : 1, 0.0f, 0.0f, m.decay);
        if (m.triggered)
        {
            // stacked: the click on every hit, under it one of the loudest hits (each takes a third of the velocity range)
            const int n = (int) p.layers.size() - 1;
            for (int i = 0; i < n; ++i) { p.layers[(size_t) i].velLo = 1 + i * 127 / n; p.layers[(size_t) i].velHi = (i + 1) * 127 / n; }
        }
        k.pads[0] = p;
    }
    // 1 snare: compressed, its crack and body shaped, a room (gated for the eighties), driven if the kit is dirty
    {
        std::vector<DesignedKit::FxDef> f { fx (FT::EQ, m.body - 1.0f, m.body, 220, m.crack), comp() };
        if (m.gate > 0.05f) f.push_back (fx (FT::Reverb, 85.0f, 0.4f + 0.6f * (1.0f - m.gate), 30.0f, 0.0f, 0.45f));
        else if (m.drive > 0.3f) f.push_back (fx (FT::Drive, 25.0f + 45.0f * m.drive, 60, 0, -3, 0.45f));
        else f.push_back (room (m.verb));
        k.pads[1] = pad ("Snare", layers (m.snareOff ? (m.snare == &snareA ? snareAOff : snareBOff) : *m.snare, m.snareTune), f);
    }
    // 2 cross stick, 3 the other snare (or snares off): a second voice for builds and ghost-note parts
    k.pads[2] = pad ("Cross Stick", layers (stick, m.snareTune), { fx (FT::EQ, 0, 1, 900, m.crack * 0.5f), room (m.verb * 0.7f) });
    {
        const Art& alt = m.snareOff ? *m.snare : (m.snare == &snareA ? snareB : snareA);
        k.pads[3] = pad (m.snareOff ? "Snare On" : "Snare 2", layers (alt, m.snareTune + 1.0f), { fx (FT::EQ, 0, m.body, 250, m.crack), comp(), room (m.verb) });
    }
    // 4-6 hats
    {
        std::vector<DesignedKit::FxDef> f { fx (FT::EQ, -6, 0, 900, m.hatTone) };
        if (m.age > 0.2f) f.push_back (fx (FT::Tape, 30.0f * m.age, 25.0f * m.age, 60.0f * m.age, 0));
        k.pads[4] = pad ("Hat Closed", layers (hatClosed, m.cymTune), f);
        k.pads[5] = pad ("Hat Pedal", layers (hatPedal, m.cymTune), f);
        // the open hat: its loudest hits open, the softer ones half open
        auto open = layers (hatOpen, m.cymTune);
        for (auto& l : open) if (l.velLo < 60) l.velLo = 60;
        auto half = layers (hatHalf, m.cymTune, -1.0f);
        for (auto& l : half) { l.velHi = 59; l.velLo = l.velLo >= 80 ? 30 : 1; }
        open.insert (open.end(), half.begin(), half.end());
        k.pads[6] = pad ("Hat Open", open, f);
    }
    // 7-9 toms: the rack tom tuned up and down for two, the floor tom; punchy, their ring kept or cut
    {
        std::vector<DesignedKit::FxDef> f { fx (FT::EQ, 2, -3, 500, 2), fx (FT::Transient, 30.0f + 20.0f * m.squash, -15, 0, 0), room (m.verb * 1.2f) };
        k.pads[7] = pad ("Tom 1", layers (tomHi, m.tomTune + 2.5f), f, 1, 0.0f, 0.0f, m.decay);
        k.pads[8] = pad ("Tom 2", layers (tomHi, m.tomTune - 2.0f), f, 1, 0.0f, 0.0f, m.decay);
        k.pads[9] = pad ("Floor Tom", layers (tomLo, m.tomTune), f, 1, 0.0f, 0.0f, m.decay);
    }
    // 10-15 cymbals
    {
        std::vector<DesignedKit::FxDef> f { fx (FT::EQ, -8, -1, 600, m.cymTone) };
        if (m.age > 0.2f) f.push_back (fx (FT::Tape, 30.0f * m.age, 25.0f * m.age, 60.0f * m.age, 0));
        auto crash = layers (*m.crash, m.cymTune);
        auto c2 = layers (*m.crash2, m.cymTune);
        k.pads[10] = pad ("Crash", crash, f);
        k.pads[11] = pad ("Ride", layers (*m.ride, m.cymTune), f);
        k.pads[12] = pad ("Ride Bell", layers (*m.rideBell, m.cymTune), f);
        k.pads[13] = pad ("China", layers (*m.china, m.cymTune), f);
        k.pads[14] = pad ("Crash 2", c2, f);
        k.pads[15] = pad ("Splash", layers (splash, m.cymTune), f);
    }
    return k;
}
} // namespace

const std::vector<DesignedKit>& acousticKits()
{
    static const std::vector<DesignedKit> kits = []
    {
        std::vector<DesignedKit> v;
        // ---- Rock ----
        {
            Mix m; m.squash = 0.35f; m.verb = 0.18f; m.crack = 1.5f; m.lowEnd = 2.0f;
            v.push_back (acoustic ("Garage Rock", "Rock", "A real kit in a small room: raw, a little loose, nothing hidden", m, "Rock Room"));
        }
        {
            Mix m; m.snare = &snareB; m.kick = &kickB; m.squash = 0.55f; m.verb = 0.32f; m.verbSize = 80; m.verbTime = 2.2f; m.crack = 3.0f; m.lowEnd = 4.0f; m.click = 0.45f;
            m.crash = &crash20; m.crash2 = &crash16;
            v.push_back (acoustic ("Arena Rock", "Rock", "Big and polished: a fat snare in a big room, a kick with weight and click", m, "Arena", 10));
        }
        {
            Mix m; m.kick = &kickB; m.ride = &rideDark; m.rideBell = &bellDark; m.squash = 0.3f; m.verb = 0.22f; m.crack = -1.0f; m.body = 2.5f; m.age = 0.45f; m.hatTone = -3.0f;
            m.cymTone = -3.0f; m.snareTune = -1.0f; m.tomTune = -1.0f;
            v.push_back (acoustic ("Seventies", "Rock", "Warm, deadened and taped: a fat low snare, a dark ride", m, "Tape Warmth"));
        }
        {
            Mix m; m.squash = 0.8f; m.verb = 0.3f; m.verbSize = 70; m.crack = 2.5f; m.drive = 0.25f; m.lowEnd = 3.0f; m.cymTone = -1.0f;
            v.push_back (acoustic ("Grunge Room", "Rock", "Slammed room mics and a crushed bus: loud, washy, a bit ugly", m, "Grunge Crush", 25));
        }
        {
            Mix m; m.kick = &kickB; m.gate = 0.75f; m.squash = 0.6f; m.crack = 3.5f; m.lowEnd = 3.0f; m.click = 0.4f; m.crash = &crash16;
            v.push_back (acoustic ("Gated Eighties", "Rock", "The snare in a huge room shut off short: arena eighties", m, "Arena"));
        }
        {
            Mix m; m.snareOff = false; m.squash = 0.25f; m.verb = 0.45f; m.verbSize = 55; m.verbTime = 2.6f; m.crack = 2.0f; m.hatTone = 2.0f; m.cymTone = 1.0f; m.snareTune = 2.0f;
            v.push_back (acoustic ("Surf Spring", "Rock", "A bright high snare dripping in reverb, splashy cymbals", m, "Clean"));
        }
        // ---- Metal ----
        {
            Mix m; m.triggered = true; m.click = 0.85f; m.kickTune = 1.0f; m.snare = &snareB; m.squash = 0.75f; m.crack = 4.0f; m.body = 2.0f; m.verb = 0.16f;
            m.lowEnd = 5.0f; m.scoop = -7.0f; m.china = &china18; m.crash = &crash16; m.crash2 = &crash18; m.cymTone = 2.0f; m.decay = 80;
            v.push_back (acoustic ("Modern Metalcore", "Metal", "Triggered clicky kick, a cracking bronze-like snare, tight toms, a trashy China", m, "Metal Bus", 25));
        }
        {
            Mix m; m.triggered = true; m.click = 1.0f; m.kickTune = 2.0f; m.squash = 0.9f; m.crack = 4.5f; m.verb = 0.06f; m.lowEnd = 4.0f; m.scoop = -9.0f; m.decay = 60;
            m.snareTune = 1.5f; m.tomTune = 1.0f; m.china = &china18; m.crash = &crash16;
            v.push_back (acoustic ("Djent Machine", "Metal", "Dry, gridded and surgical: all click and crack, no room", m, "Metal Bus", 15));
        }
        {
            Mix m; m.triggered = true; m.click = 0.95f; m.kickTune = 3.0f; m.squash = 0.7f; m.crack = 3.0f; m.verb = 0.18f; m.lowEnd = 2.0f; m.scoop = -6.0f; m.snareTune = 2.5f;
            m.tomTune = 2.0f; m.cymTone = 1.0f; m.decay = 70;
            v.push_back (acoustic ("Blast Beat", "Metal", "Built for speed: a high tight kick that stays clear at 250 bpm, a ringy high snare", m, "Metal Bus", 20));
        }
        {
            Mix m; m.kick = &kickB; m.squash = 0.55f; m.crack = 1.0f; m.body = 4.0f; m.verb = 0.25f; m.verbSize = 75; m.drive = 0.35f; m.lowEnd = 2.0f; m.scoop = -2.0f;
            m.snareTune = 1.0f; m.china = &china18;
            v.push_back (acoustic ("Nu Metal", "Metal", "Boxy, clanky and driven: the snare all mids, the kick a fist", m, "Metal Bus", 20, 5));
        }
        {
            Mix m; m.triggered = true; m.click = 0.6f; m.snare = &snareB; m.squash = 0.6f; m.crack = 3.0f; m.verb = 0.28f; m.verbSize = 70; m.verbTime = 1.8f; m.lowEnd = 4.0f;
            m.scoop = -5.0f; m.crash = &crash20; m.cymTone = 1.0f;
            v.push_back (acoustic ("Emo Metalcore", "Metal", "Bigger and roomier: a huge snare, washy crashes, a softer click", m, "Arena", 15));
        }
        {
            Mix m; m.kick = &kickA; m.kickTune = 1.0f; m.squash = 0.5f; m.crack = 3.5f; m.verb = 0.3f; m.verbSize = 60; m.snareTune = 3.0f; m.click = 0.6f; m.hatTone = 2.0f;
            m.china = &china20;
            v.push_back (acoustic ("Thrash", "Metal", "Eighties thrash: a high ringing snare, a pointy kick, bright and fast", m, "Rock Room", 10));
        }
        {
            Mix m; m.kick = &kickB; m.kickTune = -4.0f; m.snareTune = -4.0f; m.tomTune = -5.0f; m.cymTune = -2.0f; m.squash = 0.75f; m.drive = 0.6f; m.verb = 0.4f;
            m.verbSize = 90; m.verbTime = 3.5f; m.crack = 0.0f; m.body = 4.0f; m.lowEnd = 6.0f; m.ride = &rideDark; m.rideBell = &bellDark; m.cymTone = -3.0f;
            v.push_back (acoustic ("Doom Sludge", "Metal", "Tuned way down and dragged through mud: slow, heavy, cavernous", m, "Doom Weight", 40, 10));
        }
        // ---- Pop & punk ----
        {
            Mix m; m.snare = &snareB; m.squash = 0.6f; m.crack = 4.0f; m.verb = 0.12f; m.snareTune = 2.0f; m.click = 0.55f; m.lowEnd = 3.0f; m.hatTone = 2.5f; m.cymTone = 2.0f;
            m.crash = &crash16;
            v.push_back (acoustic ("Pop Punk", "Pop & Punk", "Fast and bright: a cracking high snare, a punchy kick, splashy crashes", m, "Pop Punk"));
        }
        {
            Mix m; m.kick = &kickB; m.squash = 0.5f; m.crack = 2.0f; m.verb = 0.2f; m.lowEnd = 3.5f; m.click = 0.35f; m.hatTone = 1.0f;
            v.push_back (acoustic ("Pop Rock", "Pop & Punk", "Clean, tight and radio-ready", m, "Analog Chain"));
        }
        {
            Mix m; m.snareOff = true; m.kick = &kickB; m.squash = 0.45f; m.verb = 0.05f; m.crack = -2.0f; m.body = 3.0f; m.age = 0.6f; m.hatTone = -4.0f; m.cymTone = -5.0f;
            m.ride = &rideDark; m.rideBell = &bellDark; m.decay = 55;
            v.push_back (acoustic ("Bedroom Pop", "Pop & Punk", "Dry, dead and aged: snares off, towels on the toms, a dull old record", m, "Lo-fi Bunker"));
        }
        // ---- Indie & alternative ----
        {
            Mix m; m.squash = 0.4f; m.verb = 0.5f; m.verbSize = 85; m.verbTime = 3.0f; m.crack = 1.0f; m.age = 0.35f; m.hatTone = -1.0f; m.ride = &rideDark;
            v.push_back (acoustic ("Dream Pop", "Indie", "Soft and washed out: a snare drifting in a long dark reverb", m, "Dream Tape"));
        }
        {
            Mix m; m.kick = &kickA; m.squash = 0.55f; m.verb = 0.35f; m.verbSize = 50; m.verbTime = 1.6f; m.crack = 3.0f; m.snareTune = 1.0f; m.hatTone = 3.0f; m.gate = 0.4f;
            v.push_back (acoustic ("Post Punk", "Indie", "Cold and driving: a bright short room, a clipped snare", m, "Rock Room"));
        }
        {
            Mix m; m.snareOff = true; m.squash = 0.3f; m.verb = 0.15f; m.crack = 0.0f; m.body = 2.0f; m.age = 0.25f; m.ride = &rideDark; m.rideBell = &bellDark;
            v.push_back (acoustic ("Indie Dry", "Indie", "Close, dry and woody: snares off, felt on the kick", m, "Tape Warmth"));
        }
        // ---- Industrial ----
        {
            Mix m; m.kick = &kickB; m.squash = 0.85f; m.drive = 0.8f; m.verb = 0.2f; m.crack = 3.0f; m.lowEnd = 4.0f; m.click = 0.7f; m.hatTone = 3.0f; m.china = &china18;
            v.push_back (acoustic ("Industrial Rock", "Industrial", "A real kit through broken gear: distorted kick and snare, crushed bus", m, "Industrial Crush", 45, 15));
        }
        return v;
    }();
    return kits;
}

} // namespace ts::kit
