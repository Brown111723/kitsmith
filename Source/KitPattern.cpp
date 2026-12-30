#include "KitPattern.h"
#include <set>

namespace ts::kit
{
const juce::StringArray& Pattern::rates() { static const juce::StringArray r { "1/8", "1/8T", "1/16", "1/16T", "1/32" }; return r; }
double Pattern::stepBeats() const { static const double b[] { 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 }; return b[juce::jlimit (0, 4, rate)]; }
double Pattern::beatOf (const Hit& h) const { return ((double) h.step + h.shift + (h.step % 2 == 1 ? swing * 0.01 * 2.0 / 3.0 : 0.0)) * stepBeats(); }
const Pattern::Hit* Pattern::at (int pad, int step) const { for (auto& h : hits) if (h.pad == pad && h.step == step) return &h; return nullptr; }
void Pattern::put (int pad, int step, float vel)
{
    for (size_t i = 0; i < hits.size(); ++i) if (hits[i].pad == pad && hits[i].step == step) { if (vel <= 0.0f) hits.erase (hits.begin() + (juce::int64) i); else hits[i].vel = juce::jmin (1.0f, vel); return; }
    if (vel > 0.0f && hits.size() < 1000) hits.push_back ({ pad, step, juce::jmin (1.0f, vel), 0 });
}
juce::String Pattern::text() const
{
    juce::String s; s << "steps=" << steps << ";rate=" << rate << ";swing=" << juce::roundToInt (swing) << ";tempo=" << juce::String (tempo, 2) << ";song=" << (withSong ? 1 : 0) << ";lock=" << (locked ? 1 : 0) << ";name=" << name.replaceCharacters (";=", "  ") << ";hits=";
    for (auto& h : hits) s << h.pad << ":" << h.step << ":" << juce::roundToInt (h.vel * 100) << ":" << juce::roundToInt (h.shift * 100) << " ";
    return s.trimEnd();
}
Pattern Pattern::read (const juce::String& s)
{
    Pattern p;
    for (auto& part : juce::StringArray::fromTokens (s, ";", ""))
    {
        const auto k = part.upToFirstOccurrenceOf ("=", false, false), v = part.fromFirstOccurrenceOf ("=", false, false);
        if (k == "steps") p.steps = juce::jlimit (1, maxSteps, v.getIntValue()); else if (k == "rate") p.rate = juce::jlimit (0, 4, v.getIntValue()); else if (k == "swing") p.swing = juce::jlimit (0.0f, 75.0f, v.getFloatValue());
        else if (k == "tempo") p.tempo = juce::jlimit (30.0f, 300.0f, v.getFloatValue()); else if (k == "song") p.withSong = v == "1"; else if (k == "lock") p.locked = v == "1"; else if (k == "name") p.name = v;
        else if (k == "hits") for (auto& t : juce::StringArray::fromTokens (v, " ", "")) { const auto w = juce::StringArray::fromTokens (t, ":", ""); if (w.size() < 4 || p.hits.size() >= 1000) continue; p.hits.push_back ({ juce::jlimit (0, 15, w[0].getIntValue()), juce::jlimit (0, maxSteps - 1, w[1].getIntValue()), juce::jlimit (0.01f, 1.0f, (float) w[2].getIntValue() * 0.01f), juce::jlimit (-0.5f, 0.5f, (float) w[3].getIntValue() * 0.01f) }); }
    }
    return p;
}
juce::MidiFile Pattern::midi (const std::array<int, 16>& notes) const
{
    constexpr int ppq = 960; juce::MidiMessageSequence s; s.addEvent (juce::MidiMessage::textMetaEvent (3, name.isEmpty() ? juce::String ("Kitsmith") : name), 0);
    s.addEvent (juce::MidiMessage::tempoMetaEvent (juce::roundToInt (60000000.0 / tempo)), 0); s.addEvent (juce::MidiMessage::timeSignatureMetaEvent (4, 4), 0);
    for (auto& h : hits)
    {
        if (h.step >= steps) continue;
        const double at = juce::jmax (0.0, beatOf (h) * ppq), len = stepBeats() * ppq * 0.85;
        s.addEvent (juce::MidiMessage::noteOn (10, notes[(size_t) h.pad], (juce::uint8) juce::jlimit (1, 127, juce::roundToInt (h.vel * 127))), std::round (at)); s.addEvent (juce::MidiMessage::noteOff (10, notes[(size_t) h.pad]), std::round (juce::jmin (beats() * ppq, at + len)));
    }
    s.updateMatchedPairs(); s.addEvent (juce::MidiMessage::endOfTrack(), beats() * ppq);
    juce::MidiFile f; f.setTicksPerQuarterNote (ppq); f.addTrack (s); return f;
}

//==============================================================================
// X hard, x plain, o quiet, * mostly there, ? now and then (quiet)
const std::vector<Beat>& beats()
{
    static const std::vector<Beat> b {
        { "Half time crush", "Industrial Trailer Heavy Doom Metal Aggressive Huge", 32, 2, 90, 0, { { "0", "X..?..x...X...?.X.....x..x....?*" }, { "1", "........X...............X.....?." }, { "4", "x.o.x.o.x.o.x.o.x.o.x.o.x.o.x.oo" }, { "10", "*..............................." }, { "15", "....?.........*.......?......?.." } } },
        { "Machine sixteenths", "Industrial Mechanical Metallic Tight Driving", 16, 2, 120, 0, { { "0", "X...X..x....X..?" }, { "1", "....X.......X..." }, { "4", "xoooxoooxoooxooo" }, { "15", "..x..x..x..x..x." }, { "13", "*.............?." } } },
        { "Tribal toms", "Tribal Ritual Organic Epic Cinematic", 32, 2, 100, 0, { { "0", "X.....x.X.......X.....x.X..x...." }, { "9", "..x.x...o.x.x.....x.x...o.xxx.x." }, { "8", "....o.x.....o.......o.x.....o..x" }, { "7", ".......x.......x.......x...x.x.." }, { "3", "............*..............*...." } } },
        { "War march", "Epic Orchestral Trailer Cinematic Triumphant", 32, 2, 84, 0, { { "0", "X.......X.......X.......X...x..." }, { "9", "X..xx.x.X..xx.x.X..xx.x.X.xxxxxx" }, { "1", "....o.oo....o.oo....o.oo..o.oooo" }, { "10", "*..............................." } } },
        { "Trap halves", "Trap Synthetic Deep Tense", 32, 2, 140, 0, { { "0", "X......x..X.......x...X..x......" }, { "1", "........X...............X......." }, { "3", "........x...............x......?" }, { "4", "x.x.x.x.x.xxx.x.x.x.x.x.xxx.xxxx" }, { "6", "..............?...............*." } } },
        { "Breakbeat", "Electronic Chaotic Driving Dirty Lo-fi", 32, 2, 128, 12, { { "0", "X.x.......x..x..X.x......x....x." }, { "1", "....X..o.o..X..o....X..o.o..X.oo" }, { "4", "x.x.x.x.x.x.x.x.x.x.x.x.x.x.x..." }, { "6", "..............................x." } } },
        { "Four on the floor", "Electronic Pop Driving Uplifting", 16, 2, 126, 0, { { "0", "X...X...X...X..." }, { "3", "....X.......X..." }, { "6", "..x...x...x...x." }, { "4", "o.ooo.ooo.ooo.oo" }, { "15", "...?..*....?..*." } } },
        { "Blast", "Metal Extreme Chaotic", 16, 2, 190, 0, { { "0", "XxXxXxXxXxXxXxXx" }, { "1", "X.X.X.X.X.X.X.X." }, { "11", "x.x.x.x.x.x.x.x." }, { "10", "*..............." } } },
        { "D-beat", "Metal Punk Aggressive Rock", 16, 2, 170, 0, { { "0", "X..x..x.X..x..x." }, { "1", "....X.......X..." }, { "13", "x...x...x...x..." } } },
        { "Doom crawl", "Doom Ominous Dark Deep Heavy", 32, 2, 66, 0, { { "0", "X.....x.....X...X.......x.X....?" }, { "1", "........X...............X......." }, { "11", "X...x...X...x...X...x...X...x..." }, { "9", "..............................xx" } } },
        { "Industrial stomp", "Industrial Dirty Distorted Mechanical", 32, 2, 105, 0, { { "0", "X..x..X...X.....X..x..X...X..x.." }, { "1", "....X.......X.......X.......X..o" }, { "13", "..*.......*.......*.......*....." }, { "12", ".x...x.x.x...x.x.x...x.x.x...x.x" }, { "15", "?...............?..............*" } } },
        { "Ostinato", "Cinematic Driving Tense Game Score", 32, 2, 110, 0, { { "7", "X..x..x.X..x..x.X..x..x.X..x..x." }, { "8", ".oo.oo.o.oo.oo.o.oo.oo.o.oo.oo.o" }, { "0", "X...............X.........x....." }, { "9", "........x...............x...x.x." } } },
        { "Broken seven", "Tense Chaotic Industrial Electronic", 28, 2, 112, 0, { { "0", "X..x..X....x..X..x..X......x" }, { "1", "....X.....X.......X.....X..o" }, { "4", "x.x.x.xx.x.x.xx.x.x.xx.x.x.x" }, { "14", "*..........................." } } },
        { "Straight rock", "Rock Pop Punk Punchy", 32, 2, 118, 0, { { "0", "X.....x.X.......X.....x.X.x....." }, { "1", "....X..?....X..?....X..?....X..." }, { "4", "X.x.X.x.X.x.X.x.X.x.X.x.X.x.X..." }, { "6", "..............................x." }, { "10", "*..............................." } } },
        { "Gallop", "Metal Epic Triumphant Tribal", 24, 3, 130, 0, { { "0", "X.xX.xX.xX.xX.xX.xX.xX.x" }, { "1", "......X...........X....." }, { "11", "X..x..X..x..X..x..X..x.." }, { "9", "?.................?..xxx" } } },
        { "Space between", "Dark Melancholic Ambient Ominous Soft Minimal", 32, 2, 78, 0, { { "0", "X..................x............" }, { "2", "........x................o......" }, { "11", "....o.......o.......o.......o..." }, { "14", "?......................*........" }, { "9", "............................?.o." } } },
        { "Runaway", "Electronic Aggressive Chaotic Driving", 32, 2, 172, 0, { { "0", "X.........x.....X.....x...x....." }, { "1", "....X..o.o..X..o....X..o.o..X..o" }, { "4", "x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.x." }, { "12", "...............?..x............." } } },
        { "Locked groove", "Metal Mechanical Tight Punchy Heavy", 32, 2, 100, 0, { { "0", "X.xX..x.X..xX...X.xX..x.X..xx.x." }, { "1", "........X...............X......." }, { "13", "X...x...X...x...X...x...X...x..." }, { "4", "..o...o...o...o...o...o...o...o." } } },
        { "Dust", "Lo-fi Vintage Soft Melancholic Indie", 32, 2, 84, 22, { { "0", "X......xx.......X......x..x....." }, { "1", "....X.......X..?....X.......X.o." }, { "4", "x.xox.x.x.xox.x.x.xox.x.x.xox.xo" } } },
        { "Anvil line", "Industrial Metallic Trailer Epic", 32, 2, 96, 0, { { "0", "X.....X...x.....X.....X...x.x..." }, { "13", "....X.......X.......X.......X.X." }, { "12", "x.o.o.x.o.o.x.o.x.o.o.x.o.o.x.o." }, { "9", "........x.x.............x.x.xxx." }, { "10", "*..............................." } } } };
    return b;
}

static void human (Pattern& p, juce::Random& r) { for (auto& h : p.hits) { h.vel = juce::jlimit (0.12f, 1.0f, h.vel + 0.05f * (r.nextFloat() * 2 - 1)); h.shift = juce::jlimit (-0.1f, 0.1f, 0.035f * (r.nextFloat() + r.nextFloat() - 1)); } }

Pattern play (const Beat& b, juce::Random& r)
{
    Pattern p; p.name = b.name; p.rate = b.rate; p.tempo = b.tempo; p.swing = b.swing; const int once = b.steps, times = once <= 16 ? 2 : 1; p.steps = once * times;
    for (int t = 0; t < times; ++t)
        for (auto& [pad, row] : b.rows)
        {
            const int i = juce::String (pad).getIntValue(); const juce::String s (row);
            for (int k = 0; k < juce::jmin (once, s.length()); ++k)
            {
                const auto c = s[k]; float v = c == 'X' ? 0.95f : c == 'x' ? 0.72f : c == 'o' ? 0.42f : c == '*' && r.nextFloat() < 0.75f ? 0.85f : c == '?' && r.nextFloat() < 0.4f ? 0.45f : 0.0f;
                // (a crash at the start of the second time round is one too many)
                if (t > 0 && k == 0 && (i == 10 || i == 14)) v = 0;
                if (v > 0) p.hits.push_back ({ i, t * once + k, v, 0 });
            }
        }
    // the last two beats: now and then a fill
    if (r.nextFloat() < 0.45f)
    {
        const int from = p.steps - (r.nextBool() ? 4 : 8); static const int run[] { 7, 7, 8, 8, 9, 9, 1, 0 }; const bool snare = r.nextFloat() < 0.4f;
        p.hits.erase (std::remove_if (p.hits.begin(), p.hits.end(), [from] (const Pattern::Hit& h) { return h.step >= from && (h.pad == 1 || h.pad == 4 || h.pad == 6); }), p.hits.end());
        for (int k = from; k < p.steps; ++k) if (r.nextFloat() < 0.75f) p.put (snare ? 1 : run[juce::jmin (7, (k - from) * 8 / (p.steps - from))], k, 0.5f + 0.45f * (float) (k - from) / (float) (p.steps - from));
    }
    human (p, r); return p;
}

Pattern roll (const Pattern& was, juce::Random& r, float amount, const juce::StringArray& words)
{
    if (was.locked) return was;
    if (amount < 0.42f && ! was.isEmpty())
    {
        auto p = was; std::set<int> used; for (auto& h : p.hits) used.insert (h.pad);
        for (auto& h : p.hits) h.vel = juce::jlimit (0.12f, 1.0f, h.vel + (0.08f + 0.5f * amount) * (r.nextFloat() - 0.5f));
        // a few quiet ones come and go; what is hard and on the beat stays
        p.hits.erase (std::remove_if (p.hits.begin(), p.hits.end(), [&] (const Pattern::Hit& h) { return h.vel < 0.6f && r.nextFloat() < 0.6f * amount; }), p.hits.end());
        for (int pad : used) for (int s = 0; s < p.steps; ++s) if (s % 4 != 0 && r.nextFloat() < 0.07f * amount && p.at (pad, s) == nullptr) p.put (pad, s, 0.25f + 0.3f * r.nextFloat());
        return p;
    }
    // one that goes with the words
    const auto& all = beats(); int best = 0; float most = -1;
    for (int i = 0; i < (int) all.size(); ++i) { float v = r.nextFloat() * (0.8f + amount); const auto w = juce::StringArray::fromTokens (all[(size_t) i].words, " ", ""); for (auto& x : words) if (w.contains (x, true)) v += 1.2f; if (was.name == all[(size_t) i].name) v -= 1.5f; if (v > most) { most = v; best = i; } }
    auto p = play (all[(size_t) best], r);
    // further right, less of what was written down
    if (amount > 0.7f)
    {
        const auto& other = all[(size_t) r.nextInt ((int) all.size())]; if (other.rate == p.rate) { auto q = play (other, r); const int from = 7 + r.nextInt (9); p.hits.erase (std::remove_if (p.hits.begin(), p.hits.end(), [from] (const Pattern::Hit& h) { return h.pad >= from; }), p.hits.end()); for (auto& h : q.hits) if (h.pad >= from && h.step < p.steps) p.hits.push_back (h); }
        for (auto& h : p.hits) if (h.step % 4 != 0 && r.nextFloat() < 0.25f * (amount - 0.6f)) { const int to = h.step + (r.nextBool() ? 1 : -1); if (to < p.steps && p.at (h.pad, to) == nullptr) h.step = to; }
    }
    if (! was.isEmpty()) p.tempo = was.tempo;
    p.withSong = was.withSong; return p;
}
} // namespace ts::kit
