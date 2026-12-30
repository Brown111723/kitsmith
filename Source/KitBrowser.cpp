#include "KitBrowser.h"
#include "Kitsmith.h"
#include "KitDrums.h"
#include "KitDice.h"

namespace ts::kit
{
namespace
{
/** Every kit's tags: g genre, m mood, c character, x intensity. (A kit not listed gets its category's.) */
const char* const kitTags[] {
    // classic (synthesised)
    "Studio|g=Rock,Pop;m=Driving;c=Clean,Tight;x=Moderate",
    "808|g=Electronic,Trap;m=Driving;c=Synthetic,Deep;x=Moderate",
    "Rock|g=Rock;m=Driving;c=Punchy,Roomy;x=Strong",
    "Lo-fi|g=Lo-fi,Electronic;m=Melancholic;c=Dirty,Vintage;x=Soft",
    "Electro|g=Electronic;m=Mechanical,Driving;c=Synthetic,Tight;x=Moderate",
    // designed (recorded ensembles)
    "Leviathan|g=Cinematic,Trailer;m=Epic,Ominous;c=Huge,Deep,Organic;x=Heavy",
    "Ironworks|g=Industrial,Cinematic;m=Mechanical,Aggressive;c=Metallic,Crushed,Dirty;x=Heavy",
    "Warpath|g=Cinematic,Game Score;m=Driving,Epic;c=Punchy,Organic,Roomy;x=Strong",
    "Colossus|g=Orchestral,Cinematic,Trailer;m=Epic,Triumphant;c=Huge,Deep,Wide;x=Strong",
    "Grinder|g=Industrial,Metal;m=Aggressive;c=Punchy,Distorted,Tight;x=Extreme",
    "Black Ritual|g=Tribal,Cinematic;m=Ritual,Dark;c=Organic,Roomy;x=Moderate",
    "Rust Engine|g=Industrial,Lo-fi;m=Mechanical,Ominous;c=Metallic,Crushed,Dirty;x=Strong",
    "Titanfall|g=Trailer,Cinematic,Game Score;m=Epic,Aggressive;c=Huge,Deep,Punchy;x=Heavy",
    "Steel Legion|g=Cinematic,Game Score;m=Driving,Tense;c=Metallic,Punchy;x=Strong",
    "Dread March|g=Cinematic,Game Score;m=Ominous,Dark;c=Vintage,Roomy;x=Moderate",
    "Shockwave|g=Trap,Trailer;m=Aggressive,Tense;c=Deep,Punchy,Crushed;x=Heavy",
    "Bunker Nine|g=Lo-fi,Industrial;m=Dark,Tense;c=Dirty,Crushed,Tight;x=Moderate",
    "Monument|g=Cinematic,Trailer;m=Epic,Ominous;c=Huge,Deep,Wide;x=Strong",
    "Kinetic|g=Game Score,Cinematic;m=Driving,Tense;c=Tight,Punchy;x=Strong",
    "Subterra|g=Trailer,Trap;m=Ominous,Dark;c=Deep,Punchy;x=Heavy",
    "Riot Gear|g=Industrial,Game Score;m=Aggressive,Chaotic;c=Crushed,Punchy,Dirty;x=Extreme",
    "Glass Cathedral|g=Cinematic,Orchestral;m=Epic,Melancholic;c=Metallic,Huge,Wide;x=Moderate",
    "Afterburner|g=Game Score,Cinematic;m=Driving,Aggressive;c=Tight,Distorted,Punchy;x=Heavy",
    // acoustic (the real kit, mixed)
    "Garage Rock|g=Rock,Punk;m=Driving;c=Organic,Roomy;x=Moderate",
    "Arena Rock|g=Rock;m=Triumphant,Driving;c=Huge,Punchy,Roomy;x=Strong",
    "Seventies|g=Rock;m=Melancholic;c=Vintage,Organic;x=Moderate",
    "Grunge Room|g=Rock,Indie;m=Aggressive,Melancholic;c=Roomy,Dirty,Crushed;x=Strong",
    "Gated Eighties|g=Rock,Pop;m=Triumphant;c=Huge,Punchy,Vintage;x=Strong",
    "Surf Spring|g=Rock,Indie;m=Uplifting;c=Roomy,Vintage;x=Moderate",
    "Modern Metalcore|g=Metal;m=Aggressive;c=Punchy,Tight,Metallic;x=Heavy",
    "Djent Machine|g=Metal;m=Mechanical,Aggressive;c=Tight,Punchy,Clean;x=Heavy",
    "Blast Beat|g=Metal;m=Aggressive,Chaotic;c=Tight,Punchy;x=Extreme",
    "Nu Metal|g=Metal,Industrial;m=Aggressive;c=Dirty,Punchy;x=Heavy",
    "Emo Metalcore|g=Metal,Punk;m=Melancholic,Aggressive;c=Roomy,Punchy;x=Heavy",
    "Thrash|g=Metal;m=Aggressive,Driving;c=Tight,Metallic;x=Heavy",
    "Doom Sludge|g=Doom,Metal;m=Ominous,Dark;c=Deep,Dirty,Huge;x=Heavy",
    "Pop Punk|g=Punk,Pop;m=Uplifting,Driving;c=Punchy,Tight;x=Strong",
    "Pop Rock|g=Pop,Rock;m=Uplifting;c=Clean,Tight;x=Moderate",
    "Bedroom Pop|g=Pop,Lo-fi,Indie;m=Melancholic;c=Vintage,Dirty;x=Soft",
    "Dream Pop|g=Indie,Pop;m=Melancholic;c=Roomy,Wide;x=Soft",
    "Post Punk|g=Indie,Punk;m=Dark,Driving;c=Tight,Roomy;x=Moderate",
    "Indie Dry|g=Indie;m=Melancholic;c=Organic,Tight;x=Soft",
    "Industrial Rock|g=Industrial,Rock;m=Aggressive,Mechanical;c=Distorted,Crushed,Dirty;x=Heavy",
    // brutal (Damage / Damage 2 / Oblivion style)
    "Wreckage|g=Industrial,Cinematic,Game Score;m=Aggressive,Chaotic;c=Punchy,Distorted,Crushed;x=Extreme",
    "Black Iron|g=Doom,Metal,Game Score;m=Ominous,Aggressive;c=Deep,Distorted,Metallic;x=Extreme",
    "Scorched Earth|g=Trailer,Cinematic;m=Epic,Aggressive;c=Huge,Distorted,Organic;x=Heavy",
    "Sub Riot|g=Trap,Trailer,Game Score;m=Aggressive,Tense;c=Deep,Punchy,Synthetic;x=Heavy",
    "Ashfall|g=Tribal,Cinematic;m=Ritual,Dark;c=Organic,Roomy,Huge;x=Strong",
    "Meatgrinder|g=Industrial,Metal;m=Aggressive,Chaotic;c=Distorted,Dirty,Crushed;x=Extreme",
    "Hellfront|g=Trailer,Game Score,Cinematic;m=Epic,Driving,Aggressive;c=Huge,Punchy,Distorted;x=Extreme",
    "Neon Wound|g=Trap,Electronic,Lo-fi;m=Tense,Chaotic;c=Crushed,Synthetic,Deep;x=Heavy",
    "Graveyard Shift|g=Industrial,Lo-fi;m=Dark,Ominous;c=Dirty,Crushed,Roomy;x=Heavy",
    "Leviathan Rising|g=Trailer,Cinematic,Orchestral;m=Epic,Ominous;c=Huge,Deep,Wide;x=Heavy",
    "Furnace Heart|g=Industrial,Game Score;m=Mechanical,Aggressive;c=Metallic,Punchy,Distorted;x=Heavy",
    "Desert Throne|g=Cinematic,Tribal;m=Epic,Ritual,Ominous;c=Huge,Deep,Organic;x=Strong",
    "Rip and Tear|g=Doom,Metal,Game Score;m=Aggressive,Chaotic;c=Distorted,Punchy,Metallic;x=Extreme",
    "Wasteland|g=Industrial,Lo-fi,Game Score;m=Dark,Chaotic;c=Crushed,Metallic,Dirty;x=Heavy",
    "Iron Legion|g=Trailer,Game Score;m=Driving,Epic;c=Punchy,Tight,Organic;x=Strong",
    "Signal Decay|g=Trap,Electronic,Industrial;m=Tense,Mechanical;c=Crushed,Synthetic;x=Strong",
    "Abyssal|g=Doom,Cinematic;m=Ominous,Dark;c=Deep,Distorted,Huge;x=Heavy",
    "Bloodline|g=Tribal,Game Score;m=Ritual,Aggressive;c=Organic,Punchy,Distorted;x=Heavy",
    "Steel Rain|g=Metal,Doom;m=Aggressive;c=Metallic,Crushed,Punchy;x=Extreme",
    "Collapse Theory|g=Trailer,Cinematic,Industrial;m=Chaotic,Tense;c=Huge,Distorted,Crushed;x=Extreme",
    "Pulse Reactor|g=Industrial,Electronic,Game Score;m=Mechanical,Driving;c=Tight,Punchy,Synthetic;x=Strong",
    "Cinder Dome|g=Trailer,Cinematic,Tribal;m=Epic,Triumphant;c=Huge,Punchy,Organic;x=Heavy",
    "Night Terror|g=Cinematic,Trap,Game Score;m=Tense,Ominous;c=Deep,Crushed,Metallic;x=Heavy",
    "Killing Floor|g=Industrial,Metal;m=Aggressive,Mechanical;c=Distorted,Crushed,Punchy;x=Extreme",
    "Junkyard Riot|g=Industrial,Game Score;m=Aggressive,Chaotic;c=Metallic,Distorted,Dirty;x=Extreme",
    "Scrap Cathedral|g=Trailer,Industrial,Cinematic;m=Epic,Ominous;c=Huge,Metallic,Roomy;x=Heavy",
    "Rust Belt|g=Industrial;m=Mechanical,Dark;c=Metallic,Dirty,Distorted;x=Heavy",
    "Assembly Line|g=Industrial,Electronic;m=Mechanical,Driving;c=Tight,Metallic,Synthetic;x=Strong",
    "Ossuary|g=Tribal,Cinematic;m=Ritual,Ominous;c=Organic,Roomy;x=Moderate",
    "Bonefire|g=Tribal,Game Score;m=Ritual,Aggressive;c=Organic,Punchy,Distorted;x=Heavy",
    "Mech Warfare|g=Game Score,Trailer,Industrial;m=Aggressive,Mechanical;c=Huge,Metallic,Distorted;x=Extreme",
    "Breach|g=Game Score,Industrial;m=Aggressive,Tense;c=Punchy,Distorted,Metallic;x=Extreme",
    "Grimdark|g=Trailer,Doom,Cinematic;m=Ominous,Epic,Dark;c=Huge,Deep,Distorted;x=Extreme",
    "Pit Fighter|g=Metal,Doom;m=Aggressive;c=Punchy,Distorted,Tight;x=Extreme",
    "Necrotic|g=Doom,Metal;m=Ominous,Dark;c=Deep,Distorted,Crushed;x=Heavy",
    "Hailstorm|g=Metal;m=Aggressive,Driving;c=Tight,Metallic,Crushed;x=Extreme",
    "Ghost Protocol|g=Trap,Game Score,Electronic;m=Tense;c=Tight,Synthetic,Deep;x=Strong",
    "Dread Drill|g=Trap;m=Dark,Ominous;c=Deep,Punchy;x=Heavy",
    "Cyber Riot|g=Trap,Electronic,Industrial;m=Chaotic,Aggressive;c=Crushed,Synthetic,Metallic;x=Heavy",
    "Iron Throne|g=Trailer,Cinematic,Orchestral;m=Epic,Triumphant;c=Huge,Organic,Roomy;x=Heavy",
    "Spice Caravan|g=Tribal,Cinematic;m=Ritual,Epic;c=Huge,Organic,Deep;x=Moderate",
    "Kraken|g=Doom,Cinematic;m=Ominous,Dark;c=Deep,Huge,Metallic;x=Heavy",
    "Interrogation|g=Industrial,Cinematic;m=Tense,Dark;c=Organic,Punchy,Tight;x=Strong",
    "Blackout|g=Industrial,Lo-fi;m=Dark,Chaotic;c=Crushed,Metallic,Dirty;x=Heavy",
    "Siege Engine|g=Trailer,Cinematic,Game Score;m=Epic,Driving;c=Huge,Organic,Deep;x=Heavy",
    "Overclocked|g=Industrial,Electronic;m=Mechanical,Chaotic;c=Distorted,Crushed,Tight;x=Extreme",
    "Last Stand|g=Trailer,Game Score;m=Epic,Triumphant,Driving;c=Punchy,Organic,Huge;x=Heavy",
    "Torture Chamber|g=Industrial,Cinematic;m=Dark,Ominous;c=Distorted,Organic,Metallic;x=Extreme",
    "Void Walker|g=Cinematic,Trap;m=Ominous,Tense;c=Huge,Deep,Wide;x=Strong",
    "Gear Grinder|g=Industrial;m=Mechanical,Aggressive;c=Metallic,Tight,Distorted;x=Extreme",
    "Tomb Raiders|g=Tribal,Cinematic,Game Score;m=Ritual,Tense;c=Organic,Roomy;x=Moderate",
    "Shrapnel|g=Game Score,Trailer;m=Chaotic,Aggressive;c=Metallic,Distorted,Huge;x=Extreme",
    // hybrid (modelled)
    "Foundry|g=Industrial,Cinematic;m=Mechanical;c=Metallic,Roomy;x=Strong",
    "Siege|g=Trailer,Cinematic;m=Epic,Driving;c=Huge,Organic;x=Heavy",
    "War Taiko|g=Tribal,Cinematic;m=Epic,Ritual;c=Huge,Organic,Clean;x=Strong",
    "Rust Ensemble|g=Industrial,Cinematic;m=Chaotic,Mechanical;c=Metallic,Dirty;x=Strong",
    "Titan|g=Trailer;m=Epic,Ominous;c=Deep,Huge;x=Heavy",
    "Pulse Engine|g=Game Score,Electronic;m=Driving,Mechanical;c=Tight,Synthetic;x=Moderate",
    "Ritual|g=Tribal;m=Ritual,Dark;c=Organic;x=Moderate",
    "Dystopia|g=Industrial,Electronic;m=Dark,Mechanical;c=Crushed,Synthetic;x=Strong",
    "Hammerfall|g=Industrial,Cinematic;m=Aggressive;c=Metallic;x=Strong",
    "Cinder|g=Lo-fi,Industrial;m=Aggressive;c=Distorted,Dirty,Tight;x=Heavy",
    "Collapse|g=Trailer,Cinematic;m=Tense;c=Wide,Huge;x=Moderate",
    "Ironclad|g=Cinematic,Game Score;m=Driving;c=Metallic,Tight,Punchy;x=Strong",
    "Monolith|g=Trailer,Cinematic;m=Ominous;c=Huge,Deep;x=Strong",
    "Scrapyard|g=Industrial;m=Chaotic,Mechanical;c=Metallic,Dirty;x=Strong",
    "Thunderhead|g=Trailer,Cinematic;m=Epic,Aggressive;c=Huge,Metallic;x=Heavy",
    "Neon Riot|g=Trap,Electronic;m=Driving;c=Synthetic,Deep;x=Strong",
    "Braam Factory|g=Trailer,Cinematic;m=Epic,Ominous;c=Huge,Deep,Distorted;x=Heavy",
    "808 Underworld|g=Trap,Electronic;m=Dark;c=Deep,Synthetic;x=Strong",
    "Gong Temple|g=Cinematic,Tribal,Orchestral;m=Ritual,Epic;c=Metallic,Huge;x=Moderate",
    "Gated Arena|g=Rock,Cinematic,Pop;m=Triumphant;c=Huge,Punchy,Vintage;x=Strong",
    "Wobble Pit|g=Electronic,Trap;m=Chaotic;c=Deep,Synthetic,Dirty;x=Heavy",
    "Knuckle|g=Cinematic,Game Score;m=Tense;c=Tight,Organic,Punchy;x=Moderate" };

juce::StringArray tokens (const juce::String& s) { juce::StringArray a; a.addTokens (s, ",", ""); a.trim(); a.removeEmptyStrings(); return a; }

KitInfo infoFor (const juce::String& name, const juce::String& category, const juce::String& description, const juce::String& style)
{
    KitInfo k;
    k.name = name; k.category = category; k.description = description; k.style = style;
    for (auto* line : kitTags)
    {
        const juce::String l (line);
        if (l.upToFirstOccurrenceOf ("|", false, false) != name) continue;
        for (auto& g : juce::StringArray::fromTokens (l.fromFirstOccurrenceOf ("|", false, false), ";", ""))
        {
            const auto key = g.upToFirstOccurrenceOf ("=", false, false), vals = g.fromFirstOccurrenceOf ("=", false, false);
            if (key == "g") k.genre = tokens (vals);
            else if (key == "m") k.mood = tokens (vals);
            else if (key == "c") k.character = tokens (vals);
            else if (key == "x") k.intensity = vals.trim();
        }
        return k;
    }
    k.genre = { category };
    k.intensity = "Moderate";
    return k;
}

juce::File favouritesFile()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Kitsmith").getChildFile ("Favourites.txt");
}
}

const std::vector<KitInfo>& kitLibrary()
{
    static const std::vector<KitInfo> lib = []
    {
        std::vector<KitInfo> v;
        juce::StringArray acoustic, brutal;
        for (auto& a : acousticKits()) acoustic.add (a.name);
        for (auto& b : brutalKits()) brutal.add (b.name);
        for (auto& m : modelledKits())
        {
            auto k = infoFor (m.name, m.category, m.blurb, "Modelled");
            for (auto& g : juce::StringArray::fromTokens (m.tags, ";", "")) { const auto t = tokens (g.substring (2)); if (g.startsWith ("g=")) k.genre = t; if (g.startsWith ("m=")) k.mood = t; if (g.startsWith ("c=")) k.character = t; if (g.startsWith ("x=")) k.intensity = t[0]; }
            v.push_back (k);
        }
        for (auto& d : designedKits())
            v.push_back (infoFor (d.name, d.category, d.blurb, acoustic.contains (d.name) ? "Acoustic" : brutal.contains (d.name) ? "Brutal" : "Designed"));
        for (auto& h : hybridKits()) v.push_back (infoFor (h.name, kitCategory (h.name), h.blurb, "Hybrid"));
        static const char* classicBlurbs[] { "A clean, tight studio kit, synthesised", "The drum machine: booming kick, snappy snare, ticking hats",
                                             "A roomy rock kit, synthesised", "Dusty, soft and crunchy", "Electro: tight, synthetic, punchy" };
        auto names = classicKits();
        for (int i = 0; i < names.size(); ++i) v.push_back (infoFor (names[i], "Electronic & Synth", classicBlurbs[juce::jmin (i, 4)], "Classic"));
        // order: brutal, then by category order
        const auto cats = libraryCategories();
        std::stable_sort (v.begin(), v.end(), [&cats] (const KitInfo& a, const KitInfo& b)
        {
            const int ca = cats.indexOf (a.category), cb = cats.indexOf (b.category);
            return (ca < 0 ? 99 : ca) < (cb < 0 ? 99 : cb);
        });
        return v;
    }();
    return lib;
}

int findKitInfo (const juce::String& name)
{
    const auto& lib = kitLibrary();
    for (int i = 0; i < (int) lib.size(); ++i) if (lib[(size_t) i].name == name) return i;
    return -1;
}

juce::StringArray libraryCategories()
{
    return { "Brutal Hybrid", "Trailer Ensemble", "Hybrid Trap", "Doom & Metal", "Industrial", "Ritual & Tribal", "Cinematic", "Hybrid",
             "Metal", "Rock", "Pop & Punk", "Indie", "Electronic & Synth" };
}

namespace
{
/** The words the browser shows, in groups, and the kits' own tags that mean much the same (a search still finds those). */
struct Word { const char* name; const char* also; };
struct Group { const char* name; std::vector<Word> words; };
const std::vector<Group>& sorted()
{
    static const std::vector<Group> g {
        { "Genre", { { "Industrial", "" }, { "Cinematic", "Orchestral" }, { "Trailer", "" }, { "Doom", "" }, { "Metal", "" }, { "Rock", "Punk Indie" }, { "Pop", "" }, { "Trap", "" }, { "Electronic", "" }, { "Tribal", "" }, { "Lo-fi", "" }, { "Game Score", "" } } },
        { "Feel", { { "Dark", "Ominous" }, { "Aggressive", "Chaotic" }, { "Tense", "" }, { "Epic", "Triumphant" }, { "Ritual", "" }, { "Mechanical", "" }, { "Driving", "" }, { "Chaotic", "" }, { "Melancholic", "" }, { "Uplifting", "Triumphant" } } },
        { "Texture", { { "Distorted", "Crushed" }, { "Dirty", "Vintage" }, { "Metallic", "" }, { "Organic", "" }, { "Synthetic", "" }, { "Deep", "" }, { "Huge", "Wide" }, { "Roomy", "" }, { "Punchy", "" }, { "Tight", "" }, { "Clean", "" }, { "Vintage", "" } } },
        { "How hard", { { "Soft", "" }, { "Moderate", "" }, { "Strong", "" }, { "Heavy", "" }, { "Extreme", "" } } },
        { "Made of", { { "Modelled", "" }, { "Recorded", "Acoustic Designed Brutal" }, { "Synthesised", "Hybrid Classic" }, { yourSamples, "" } } } };
    return g;
}
}

const std::vector<std::pair<juce::String, juce::StringArray>>& kitTagGroups()
{
    static const std::vector<std::pair<juce::String, juce::StringArray>> all = [] { std::vector<std::pair<juce::String, juce::StringArray>> v; for (auto& g : sorted()) { juce::StringArray t; for (auto& w : g.words) t.add (w.name); v.push_back ({ g.name, t }); } return v; }();
    return all;
}

juce::StringArray KitInfo::allTags() const
{
    juce::StringArray t; t.addArray (genre); t.addArray (mood); t.addArray (character); t.add (intensity); t.add (style); const auto own = t;
    for (auto& g : sorted()) for (auto& w : g.words) for (auto& a : juce::StringArray::fromTokens (w.also, " ", "")) if (a.isNotEmpty() && own.contains (a)) t.addIfNotAlreadyThere (w.name);
    return t;
}
juce::String KitInfo::tagLine() const
{
    juce::StringArray s; const auto mine = allTags(); for (auto& g : sorted()) if (juce::String (g.name) != "Made of" && juce::String (g.name) != "How hard") for (auto& w : g.words) if (mine.contains (w.name) && s.size() < 5) s.add (w.name);
    return s.joinIntoString (", ").toLowerCase();
}

juce::String KitFilter::describe() const
{
    juce::StringArray w;
    if (category.isNotEmpty()) w.add (category);
    if (favourites) w.add ("Favourites");
    w.addArray (tags);
    if (search.isNotEmpty()) w.add ("\"" + search + "\"");
    return w.joinIntoString (", ");
}

std::vector<int> filterKits (const KitFilter& f)
{
    std::vector<int> out;
    const auto& lib = kitLibrary();
    for (int i = 0; i < (int) lib.size(); ++i)
    {
        const auto& k = lib[(size_t) i];
        if (f.category.isNotEmpty() && k.category != f.category) continue;
        if (f.favourites && ! kitFavourites().contains (k.name)) continue;
        const auto tags = k.allTags();
        bool all = true;
        for (auto& t : f.tags) all = all && (t == yourSamples || tags.contains (t));
        if (! all) continue;
        if (f.search.isNotEmpty())
        {
            bool hit = k.name.containsIgnoreCase (f.search) || k.description.containsIgnoreCase (f.search) || k.category.containsIgnoreCase (f.search);
            for (auto& t : tags) hit = hit || t.containsIgnoreCase (f.search);
            if (! hit) continue;
        }
        out.push_back (i);
    }
    return out;
}

juce::StringArray& kitFavourites()
{
    static juce::StringArray fav = [] { juce::StringArray a; a.addLines (favouritesFile().loadFileAsString()); a.removeEmptyStrings(); return a; }();
    return fav;
}

void saveKitFavourites()
{
    favouritesFile().getParentDirectory().createDirectory();
    favouritesFile().replaceWithText (kitFavourites().joinIntoString ("\n"));
}

void toggleKitFavourite (const juce::String& name)
{
    auto& f = kitFavourites();
    if (f.contains (name)) f.removeString (name); else f.add (name);
    saveKitFavourites();
}

//==============================================================================
DesignedKit kitSnapshot (const juce::String& name)
{
    for (auto& m : modelledKits()) if (name == m.name) return modelledKit (m);
    for (auto& d : designedKits()) if (d.name == name) return d;
    for (auto& h : hybridKits())
        if (h.name == name)
        {
            DesignedKit k;
            k.name = h.name; k.blurb = h.blurb; k.category = kitCategory (h.name);
            for (int i = 0; i < 16; ++i)
            {
                const auto& ps = h.pads[(size_t) i];
                auto& p = k.pads[(size_t) i];
                p.label = ps.label;
                for (auto& src : ps.sources()) p.layers.push_back ({ src });
                if (! ps.bands.empty()) { p.mode = 3; p.xLo = ps.xLo; p.xHi = ps.xHi; }
            }
            const auto& c = h.pads[0].sound;
            k.masterChain = c.grit > 0.6f ? "Industrial Crush" : c.size > 0.8f ? "Trailer Glue" : c.grit > 0.4f ? "Punish Bus" : "Analog Chain";
            k.punish = juce::jlimit (0.0f, 60.0f, 15.0f + c.grit * 40.0f);
            DesignedKit::FxDef t; t.type = Fx::Transient; t.k[0] = 40; t.mix = 1.0f;
            k.pads[0].fx.push_back (t);
            return k;
        }
    return classicSnapshot (name);
}

namespace
{
float jitter (juce::Random& r, float v, float amount, float lo = 0.0f, float hi = 1.0f) { return juce::jlimit (lo, hi, v + (r.nextFloat() * 2.0f - 1.0f) * amount); }

}
/** A source, a little different: its characters nudged, a new seed (another take of the same idea). */
juce::String nudgeSource (const juce::String& src, juce::Random& r, float n)
{
    if (n <= 0.0f) return src;
    if (Live::isLive (src)) return nudgeLive (src, r, n);
    Designed d;
    if (Designed::fromSource (src, d))
    {
        d.punch = jitter (r, d.punch, n); d.grit = jitter (r, d.grit, n); d.tone = jitter (r, d.tone, n); d.room = jitter (r, d.room, n);
        d.players = jitter (r, d.players, n); d.tune = jitter (r, d.tune, n * 8.0f, -12.0f, 12.0f);
        d.base = nudgeSource (d.base, r, n * 0.5f);
        d.seed = r.nextInt (90000) + 1;
        return d.toSource();
    }
    Hybrid h;
    if (Hybrid::fromSource (src, h))
    {
        h.tone = jitter (r, h.tone, n); h.body = jitter (r, h.body, n); h.size = jitter (r, h.size, n); h.grit = jitter (r, h.grit, n);
        h.decay = jitter (r, h.decay, n); h.pitch = jitter (r, h.pitch, n * 0.6f);
        h.seed = r.nextInt (90000) + 1;
        return h.toSource();
    }
    Synth s;
    if (Synth::fromSource (src, s))
    {
        s.tone = jitter (r, s.tone, n); s.body = jitter (r, s.body, n); s.snap = jitter (r, s.snap, n); s.decay = jitter (r, s.decay, n); s.dirt = jitter (r, s.dirt, n);
        s.seed = r.nextInt (90000) + 1;
        return s.toSource();
    }
    return src;   // a recording or a file: as it is
}

DesignedKit::Pad nudgedPad (DesignedKit::Pad p, juce::Random& r, float n);
namespace
{

DesignedKit::Pad nudgePad (DesignedKit::Pad p, juce::Random& r, float n)
{
    for (auto& l : p.layers) { l.source = nudgeSource (l.source, r, n); l.gainDb = jitter (r, l.gainDb, n * 4.0f, -24.0f, 6.0f); }
    for (auto& f : p.fx)
    {
        const auto& ks = Fx::knobs (f.type);
        for (int k = 0; k < Fx::numKnobs; ++k)
            if (ks[(size_t) k].choices.isEmpty()) f.k[k] = jitter (r, f.k[k], n * 0.6f * (ks[(size_t) k].max - ks[(size_t) k].min), ks[(size_t) k].min, ks[(size_t) k].max);
    }
    return p;
}
}

DesignedKit::Pad nudgedPad (DesignedKit::Pad p, juce::Random& r, float n) { return nudgePad (std::move (p), r, n); }

DesignedKit::Pad breedPad (const std::vector<int>& pool, int pad, juce::Random& r, float nudge)
{
    if (pool.empty()) return {};
    const auto donor = kitSnapshot (kitLibrary()[(size_t) pool[(size_t) r.nextInt ((int) pool.size())]].name);
    return nudgePad (donor.pads[(size_t) juce::jlimit (0, 15, pad)], r, nudge);
}

DesignedKit breedKit (const std::vector<int>& pool, juce::Random& r, float nudge)
{
    if (pool.empty()) return {};
    const auto& lib = kitLibrary();
    const auto base = kitSnapshot (lib[(size_t) pool[(size_t) r.nextInt ((int) pool.size())]].name);
    auto k = base;
    juce::StringArray others;
    for (int i = 0; i < 16; ++i)
    {
        if (pool.size() > 1 && r.nextFloat() < 0.3f)
        {
            const auto& otherName = lib[(size_t) pool[(size_t) r.nextInt ((int) pool.size())]].name;
            const auto other = kitSnapshot (otherName);
            k.pads[(size_t) i] = nudgePad (other.pads[(size_t) i], r, nudge);
            if (otherName != base.name) others.addIfNotAlreadyThere (otherName);
        }
        else k.pads[(size_t) i] = nudgePad (base.pads[(size_t) i], r, nudge);
    }
    if (pool.size() > 1 && r.nextFloat() < 0.3f) k.masterChain = kitSnapshot (lib[(size_t) pool[(size_t) r.nextInt ((int) pool.size())]].name).masterChain;
    k.punish = jitter (r, base.punish, 10.0f, 0.0f, 80.0f);
    k.twist = jitter (r, base.twist, 6.0f, 0.0f, 60.0f);
    k.name = base.name + "-ish" + (others.isEmpty() ? juce::String() : " x " + others[0]);
    k.blurb = "Bred from " + base.name + (others.isEmpty() ? juce::String() : " and " + others.joinIntoString (", "));
    return k;
}
} // namespace ts::kit
