// Kitsmith's checks: the modelled drums read as written, sit level, die away and never repeat themselves; every kit loads
// and plays; the dice, the locks, undo, saving. Also: --trim (rewrites Source/DrumTrims.inc), --render <dir> [names...].
#include "../Source/Kitsmith.h"
#include "../Source/KitDrums.h"
#include "../Source/KitDice.h"
#include "../Source/KitSamples.h"
#include "../Source/KitUi.h"
#include <chrono>
#include <iostream>

using namespace ts;
using K = KitsmithProcessor;
static int bad = 0, good = 0;
static void check (bool ok, const juce::String& what) { if (ok) ++good; else ++bad; std::cout << (ok ? "ok:   " : "FAIL: ") << what << std::endl; }

struct Take { std::vector<float> l, r; float peak = 0, loud = -200, tail = -200; bool finite = true; double cpu = 0; };
struct Note { double at; int note; float vel; };
static Take play (K& k, std::vector<Note> notes, double secs)
{
    juce::ScopedNoDenormals quick; Take t; const int block = 256, blocks = (int) (secs * 48000 / block);
    const auto t0 = std::chrono::steady_clock::now();
    juce::AudioBuffer<float> buf (juce::jmax (2, k.getTotalNumOutputChannels()), block);
    for (int b = 0; b < blocks; ++b)
    {
        juce::MidiBuffer m; for (auto& n : notes) { const int s = (int) (n.at * 48000); if (s / block == b) { m.addEvent (juce::MidiMessage::noteOn (10, n.note, n.vel), s % block); } if ((s + 4800) / block == b) m.addEvent (juce::MidiMessage::noteOff (10, n.note), (s + 4800) % block); }
        k.processBlock (buf, m);
        t.l.insert (t.l.end(), buf.getReadPointer (0), buf.getReadPointer (0) + block); t.r.insert (t.r.end(), buf.getReadPointer (1), buf.getReadPointer (1) + block);
    }
    t.cpu = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / secs * 100;
    const int win = 2880; double sum = 0, best = 0;
    for (size_t i = 0; i < t.l.size(); ++i)
    {
        if (! std::isfinite (t.l[i]) || ! std::isfinite (t.r[i])) t.finite = false;
        t.peak = juce::jmax (t.peak, std::abs (t.l[i]), std::abs (t.r[i])); sum += 0.5 * (t.l[i] * t.l[i] + t.r[i] * t.r[i]);
        if ((int) i >= win) sum -= 0.5 * (t.l[i - (size_t) win] * t.l[i - (size_t) win] + t.r[i - (size_t) win] * t.r[i - (size_t) win]);
        best = juce::jmax (best, sum / win);
    }
    double e = 0; for (size_t i = t.l.size() - 4800; i < t.l.size(); ++i) e += t.l[i] * t.l[i];
    t.loud = (float) (10 * std::log10 (best + 1e-20)); t.tail = (float) (10 * std::log10 (e / 4800 + 1e-20)); return t;
}
static void wav (const Take& t, const juce::File& f)
{
    f.deleteFile(); juce::AudioBuffer<float> b (2, (int) t.l.size()); b.copyFrom (0, 0, t.l.data(), b.getNumSamples()); b.copyFrom (1, 0, t.r.data(), b.getNumSamples());
    juce::WavAudioFormat w; std::unique_ptr<juce::OutputStream> os = f.createOutputStream();
    if (auto wr = w.createWriterFor (os, juce::AudioFormatWriterOptions().withSampleRate (48000).withNumChannels (2).withBitsPerSample (24))) wr->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}
static double centre (const Take& t, double from, double to) { double a = 0, b = 0; float z = 0; for (int i = (int) (from * 48000); i < (int) (to * 48000); ++i) { const float x = t.l[(size_t) i]; a += std::abs (x - z); b += std::abs (x); z = x; } return b > 0 ? a / b * 48000 / 6.283 : 0; }
static double unlike (const Take& t, double a, double b, double len) { double d = 0, e = 1e-12; const int x = (int) (a * 48000), y = (int) (b * 48000); for (int i = 0; i < (int) (len * 48000); ++i) { const float p = t.l[(size_t) (x + i)], q = t.l[(size_t) (y + i)]; d += (p - q) * (p - q); e += p * p + q * q; } return d / e; }

static void alone (K& k, int drum, int pad) { k.loadMasterChain ("Clean"); *k.punish = 0; *k.twist = 0; *k.volume = 0; k.putDrum (pad, drum); k.getPad (pad).setValue (K::pVol, k.getPad (pad).value (K::pVol) - kit::drumLevel (kit::drums()[(size_t) drum].group)); k.getPad (pad).setValue (K::pPan, 0); }
static std::vector<Note> groove() { std::vector<Note> v; for (int s = 0; s < 32; ++s) { const double t = 0.05 + s * 0.125; const int q = s % 16; if (q == 0 || q == 6 || q == 10) v.push_back ({ t, 36, 0.9f }); if (q == 4 || q == 12) v.push_back ({ t, 38, 0.9f }); v.push_back ({ t, q == 14 ? 46 : 42, q % 4 == 0 ? 0.8f : 0.5f }); if (s >= 28) v.push_back ({ t, 48 - (s - 28) % 3 * 3 - (s == 30 ? 1 : 0), 0.85f }); if (s == 0 || s == 16) v.push_back ({ t, 49, 0.9f }); } return v; }

/** The rhythm, played by itself for a while. */
static Take pattern (K& k, double secs) { k.playPattern (true); const auto t = play (k, {}, secs); k.playPattern (false); return t; }
static void round16()
{
    // a range on a pad's effect: saved in its text, and only what is inside it goes through
    kit::FxSettings f, g; f.set (kit::Fx::Clipper); f.rangeOn = true; f.rangeLo = 400; f.rangeHi = 3000; f.rangePart = 2; g.fromString (f.toString()); check (g.rangeOn.load() && std::abs (g.rangeLo.load() - 400) < 1 && g.rangePart.load() == 2 && g.describe().contains ("400-3000 Hz only, what rings only"), "an effect's range is kept: " + g.describe()); g.set (kit::Fx::Drive); check (! g.rangeOn.load() && g.rangePart.load() == 0, "and another effect starts on everything");
    auto through = [] (float hz) { kit::FxSettings s; s.set (kit::Fx::EQ); s.rangeOn = true; s.rangeLo = 400; s.rangeHi = 3000; s.mix = 0; kit::FxUnit u; u.prepare (48000); u.prepareFor (kit::Fx::EQ); double a = 0, b = 0; float l[512], r[512]; s.mix = 1; for (int q = 0; q < 4; ++q) s.knob[(size_t) q] = juce::String (kit::Fx::knobs (kit::Fx::EQ)[(size_t) q].name) == "Mid" ? -12.0f : kit::Fx::knobs (kit::Fx::EQ)[(size_t) q].def;
        for (int k = 0; k < 90; ++k) { for (int i = 0; i < 512; ++i) l[i] = r[i] = 0.4f * std::sin (6.2831853f * hz * (float) (k * 512 + i) / 48000.0f); if (k > 40) for (float v : l) a += v * v; u.process (s, l, r, 512, 120); if (k > 40) for (float v : l) b += v * v; } return 10 * std::log10 (b / a); };
    const double in = through (800), below = through (80), above = through (9000); check (in < -3 && std::abs (below) < 0.3 && std::abs (above) < 0.3, "only what is inside it goes in (80 Hz " + juce::String (below, 1) + ", 800 Hz " + juce::String (in, 1) + ", 9 kHz " + juce::String (above, 1) + " dB)");
}
static void round15()
{
    {
        // the words and the effects they ask for
        const auto& lib = kit::kitLibrary(); juce::StringArray empty; for (auto& [g, tags] : kit::kitTagGroups()) for (auto& t : tags) { kit::KitFilter f; f.tags.add (t); if (kit::filterKits (f).size() < 3) empty.add (t); } check (empty.isEmpty(), "every word in the browser finds kits " + empty.joinIntoString (", ")); juce::ignoreUnused (lib);
        auto count = [] (K& k) { int n = 0; for (int i = 0; i < 16; ++i) for (int q = 0; q < K::numPadFx; ++q) n += k.padFx (i, q).type.load() != 0; return n; }; int few = 0, broken = 0; juce::StringArray said;
        for (const char* t : { "Distorted", "Industrial", "Metallic", "Huge", "Lo-fi", "Trap" }) { K k; k.prepareToPlay (48000, 256); k.browserFilter.tags = { t }; k.setSectionLocked (3, K::SecPadFx, true); const auto was = k.padFx (3, 0).toString(); k.rollKit (0.7f); const int n = count (k); said.add (juce::String (t) + " " + juce::String (n)); if (n < 2 || k.dressPlan().empty() || k.padFx (3, 0).toString() != was) ++few; const auto y = play (k, groove(), 3.0); if (! y.finite || y.peak > 2 || y.loud < -28) ++broken; }
        check (few == 0 && broken == 0, "the dice put the effects on that the words ask for (" + said.joinIntoString (", ") + ")");
    }
    {
        // the rhythm: kept, played in time, taken out as MIDI
        K k; k.prepareToPlay (48000, 256); juce::Random r (2); int bad = 0; for (auto& b : kit::beats()) { for (auto& [pad, row] : b.rows) if ((int) juce::String (row).length() != b.steps) { ++bad; std::cout << "      " << b.name << " row " << pad << " has " << juce::String (row).length() << std::endl; } const auto p = kit::play (b, r); if (p.hits.size() < 5 || p.beats() < 4) ++bad; } check (bad == 0, juce::String ((int) kit::beats().size()) + " ready-made rhythms read as written");
        kit::Pattern p; p.steps = 16; p.tempo = 120; for (int s = 0; s < 16; s += 4) p.put (0, s, 1.0f); p.put (1, 6, 0.6f); p.hits.back().shift = 0.25f; k.setPattern (p); const auto q = kit::Pattern::read (p.text()); check (q.hits.size() == p.hits.size() && q.steps == 16 && std::abs (q.hits.back().shift - 0.25f) < 0.01f && q.text() == p.text(), "a rhythm is kept as it is");
        alone (k, kit::findDrum ("Fist"), 0); *k.human = 0; for (int f = 0; f < 3; ++f) k.setFxType (0, f, kit::Fx::Off); k.setMuted (1, true); const auto t = pattern (k, 4.0); std::vector<int> on; int quiet = 0; for (int i = 0; i < (int) t.l.size(); ++i) { if (std::abs (t.l[(size_t) i]) > 0.02f) { if (on.empty() || i - on.back() > 12000) on.push_back (i); } juce::ignoreUnused (quiet); }
        bool time = on.size() >= 7; for (size_t i = 1; i < on.size(); ++i) time = time && std::abs ((on[i] - on[i - 1]) - 24000) < 500; check (time, "it plays in time, round and round (" + juce::String ((int) on.size()) + " beats in four seconds)");
        const auto m = k.patternMidiFile(); int notes = 0; for (int i = 0; i < m.getNumTracks(); ++i) for (auto* e : *m.getTrack (i)) notes += e->message.isNoteOn(); check (notes == 5, "and comes out as MIDI"); K z; juce::MemoryBlock mb; k.getStateInformation (mb); z.setStateInformation (mb.getData(), (int) mb.getSize()); check (z.getPattern().text() == k.getPattern().text(), "with the project too");
        // (nothing rings on when it is stopped, and the host's own notes still play)
        play (k, {}, 4.0); check (play (k, {}, 0.5).loud < -80 && play (k, { { 0.02, 36, 0.9f } }, 1.0).loud > -40, "stopped, it is quiet, and keys still play"); k.setLocked (0, true); for (int j = 0; j < 4; ++j) k.rollPattern (0.3f + 0.2f * (float) j); int kicks = 0; for (auto& h : k.getPattern().hits) kicks += h.pad == 0; std::cout << "      rolled: " << k.getPattern().name << ", " << k.getPattern().hits.size() << " hits, " << kicks << " on the locked pad" << std::endl; k.undo(); check (! k.getPattern().isEmpty(), "the rhythm dice");
    }
    {
        // a loop made here: kick, hat, snare, hat, twice; cut up it is three drums and it sounds as it did
        const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("kitsmith-test"); dir.createDirectory(); const auto f = dir.getChildFile ("test loop 120 bpm.wav"); f.deleteFile(); juce::AudioBuffer<float> a (2, 96000 * 2); a.clear(); juce::Random r (9); float lp = 0;
        for (int b = 0; b < 16; ++b) for (int i = 0; i < 11000; ++i) { const float t = (float) i / 48000, n = r.nextFloat() * 2 - 1; lp += 0.35f * (n - lp); const int w = b % 4; const float x = w == 0 ? 0.8f * std::sin (6.2832f * (55 * t + 6 * (1 - std::exp (-t * 40)))) * std::exp (-t * 12) : w == 2 ? 0.7f * lp * std::exp (-t * 18) + 0.25f * std::sin (6.2832f * 190 * t) * std::exp (-t * 22) : 0.28f * (n - lp) * std::exp (-t * 55); const int at = b * 12000 + i; if (at < a.getNumSamples()) for (int c = 0; c < 2; ++c) a.addSample (c, at, x); }
        { juce::WavAudioFormat w; std::unique_ptr<juce::OutputStream> os = f.createOutputStream(); if (auto wr = w.createWriterFor (os, juce::AudioFormatWriterOptions().withSampleRate (48000).withNumChannels (2).withBitsPerSample (24))) wr->writeFromAudioSampleBuffer (a, 0, a.getNumSamples()); }
        K k; k.prepareToPlay (48000, 256); juce::String err; const bool cut = k.cutLoop (f.getFullPathName(), K::Both, err); int used = 0; for (int i = 0; i < 16; ++i) used += ! k.getLayers (i).empty(); const auto& p = k.getPattern(); std::cout << "      " << used << " drums (" << k.getPad (0).name << ", " << k.getPad (1).name << ", " << k.getPad (4).name << "), " << p.hits.size() << " hits in " << p.steps << " steps at " << p.tempo << " " << err << std::endl;
        check (cut && used >= 3 && used <= 5 && ! k.getLayers (0).empty() && ! k.getLayers (1).empty() && ! k.getLayers (4).empty() && p.hits.size() == 16 && p.steps == 32 && std::abs (p.tempo - 120) < 0.5f, "a loop is cut into its drums, kick on the kick, snare on the snare, hat on the hat");
        // it lines up with the loop it came from
        k.reset(); const auto t = pattern (k, 4.0); double ab = 0, aa = 0, bb = 0; for (int i = 0; i < 180000; i += 960) { double x = 0, y = 0; for (int q = i; q < i + 960; ++q) { x += std::pow (a.getSample (0, q), 2); y += std::pow (t.l[(size_t) q], 2); } x = std::sqrt (x); y = std::sqrt (y); ab += x * y; aa += x * x; bb += y * y; } const double like = ab / std::sqrt (aa * bb + 1e-12); check (like > 0.9, "and the pattern puts it back together (" + juce::String (like, 3) + ")");
        k.undo(); check (k.kitName == "Room Tone Zero" && k.getPattern().isEmpty(), "in one step to undo"); const auto kick = k.describePad (0); k.cutLoop (f.getFullPathName(), K::OnlyRhythm, err); check (k.describePad (0) == kick && k.getPattern().hits.size() == 16, "or only its rhythm");
        k.cutLoop (f.getFullPathName(), K::Both, err); juce::MemoryBlock m; k.getStateInformation (m); K z; z.prepareToPlay (48000, 256); z.setStateInformation (m.getData(), (int) m.getSize()); check (z.getLayers (0).size() == 1 && z.getLayers (0)[0].ok() && z.getLayers (0)[0].source.startsWith ("cut:"), "and the pieces come back with the project"); f.deleteFile();
    }
    {
        // many made to one side, the best three offered
        K k; k.prepareToPlay (48000, 256); k.setLocked (0, true); const auto p0 = k.getLayers (0)[0].current(); const auto was = k.kitName; const int members = (int) rig::kin::all().size(); rig::judge::Contest::threads() = 3; const double t0 = juce::Time::getMillisecondCounterHiRes(); auto c = k.contest (0.7f, 12, 600); int most = 0; while (! c->finished()) { most = juce::jmax (most, (int) rig::kin::all().size()); juce::Thread::sleep (5); } const auto best = c->best (3); rig::judge::Contest::threads() = 0;
        std::cout << "      " << c->made() << " kits in " << juce::String ((juce::Time::getMillisecondCounterHiRes() - t0) * 0.001, 1) << " s:"; for (auto& e : best) std::cout << " " << juce::String (e.score, 0) << " " << e.name << ";"; std::cout << " " << ui::BestOf::describe (best).joinIntoString (" / ") << std::endl; check (best.size() == 3 && k.kitName == was && most == members, "the dice make many to one side, out of sight");
        bool fine = true; for (auto& e : best) { k.put (e); const auto t = play (k, groove(), 3.0); fine = fine && t.finite && t.peak < 2 && t.loud > -28 && k.getLayers (0)[0].current() == p0; } k.undo(); k.undo(); k.undo(); check (fine && k.kitName == was, "each of the best three plays, what is locked stays, and undo goes back");
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init; const juce::StringArray args (argv + 1, argc - 1); const auto& ds = kit::drums();
    rig::SoundFolder::home() = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("kit-sounds.json"); rig::judge::Taste::home() = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("taste-test.txt");
    if (args.contains ("--loops"))
    {
        // --loops <folder> <out>: each loop there cut up, and played back by the pattern
        const int a = args.indexOf ("--loops"); auto& f = rig::SoundFolder::get(); f.choose (juce::File (args[a + 1])); f.wait (600000); const juce::File out (args[a + 2]); out.createDirectory();
        for (auto& e : f.all()) { if (e.facts.kind != rig::RecordingFacts::Loop && e.facts.kind != rig::RecordingFacts::Pulse) continue; K k; k.prepareToPlay (48000, 256); juce::String err; if (! k.cutLoop (e.path, K::Both, err)) { std::cout << "no: " << e.name << ": " << err << std::endl; continue; } juce::StringArray n; for (int i = 0; i < 16; ++i) if (! k.getLayers (i).empty()) n.add (k.getPad (i).name); const auto& p = k.getPattern(); const auto src = kit::loadSample (e.path); const auto t = pattern (k, juce::jmin (12.0, p.beats() * 60 / p.tempo));
            double ab = 0, aa = 0, bb = 0; const int w = 960; const auto facts = kit::piecesOf (e.path)->facts; for (int at = 0; at + w < (int) t.l.size(); at += w) { double x = 0, y = 0; for (int i = 0; i < w; ++i) { const int q = (int) (((at + i) / 48000.0 + facts.begin) * src->rate); if (q < src->audio.getNumSamples()) x += std::pow (src->audio.getSample (0, q), 2); y += std::pow (t.l[(size_t) (at + i)], 2); } x = std::sqrt (x); y = std::sqrt (y); ab += x * y; aa += x * x; bb += y * y; }
            std::cout << juce::String (ab / std::sqrt (aa * bb + 1e-12), 2) << " " << n.size() << " drums, " << p.hits.size() << " hits/" << p.steps << " " << kit::Pattern::rates()[p.rate] << " " << p.tempo << "  " << e.name << ": " << n.joinIntoString (", ") << (t.finite && t.peak < 2 && t.loud > -30 ? "" : "  BROKEN " + juce::String (t.loud, 0) + " " + juce::String (t.peak, 1)) << std::endl; wav (t, out.getChildFile (e.name + ".wav")); }
        return 0;
    }
    if (args.contains ("--briefs"))
    {
        // --briefs <folder> <list> <out>: a line each, "number|words, words|a ready-made rhythm"
        const int a = args.indexOf ("--briefs"); auto& f = rig::SoundFolder::get(); f.choose (juce::File (args[a + 1])); f.wait (600000); const juce::File out (args[a + 3]); out.createDirectory(); juce::StringArray lines; juce::File (args[a + 2]).readLines (lines); rig::judge::Contest::threads() = 2;
        for (auto& line : lines)
        {
            const auto w = juce::StringArray::fromTokens (line, "|", ""); if (w.size() < 3) continue; K k; k.prepareToPlay (48000, 256); k.browserFilter.tags = juce::StringArray::fromTokens (w[1], ",", ""); k.browserFilter.tags.trim();
            auto c = k.contest (0.7f, 16, 600); while (! c->finished()) juce::Thread::sleep (10); const auto best = c->best (1); if (best.empty()) continue; const auto& e = best[0]; k.put (e); juce::Random r (w[0].hashCode()); for (auto& b : kit::beats()) if (w[2] == b.name) k.setPattern (kit::play (b, r));
            const auto t = pattern (k, 7.5); wav (t, out.getChildFile (w[0] + ".wav")); out.getChildFile (w[0] + ".xml").replaceWithText (e.state["xml"].toString()); std::cout << w[0] << "|" << juce::String (e.score, 0) << "|" << e.traits.text() << "|off " << juce::String (e.against, 0) << "|" << k.getPattern().name << (t.finite && t.peak < 2 && t.loud > -34 ? "" : "  BROKEN") << std::endl;
        }
        return 0;
    }
    if (args.contains ("--best"))
    {
        // --best <folder or -> <out> <how many> [words...]
        const int a = args.indexOf ("--best"); if (args[a + 1] != "-") { auto& f = rig::SoundFolder::get(); f.choose (juce::File (args[a + 1])); f.wait (600000); } const juce::File out (args[a + 2]); out.createDirectory();
        for (int q = 0; q < args[a + 3].getIntValue(); ++q) { K k; k.prepareToPlay (48000, 256); for (int i = a + 4; i < args.size(); ++i) k.browserFilter.tags.add (args[i]); const double t0 = juce::Time::getMillisecondCounterHiRes(); auto c = k.contest (0.7f, 40, 600); while (! c->finished()) juce::Thread::sleep (10); auto every = c->best (100); std::vector<float> sc; for (auto& e : every) sc.push_back (e.score); std::sort (sc.begin(), sc.end()); std::cout << every.size() << " in " << juce::String ((juce::Time::getMillisecondCounterHiRes() - t0) * 0.001, 1) << " s, scores " << (int) sc.front() << " / " << (int) sc[sc.size() / 2] << " / " << (int) sc.back() << std::endl;
            const auto best = c->best (3); const auto w = ui::BestOf::describe (best); int n = 0; for (auto& e : best) { k.put (e); k.rollPattern (0.6f); const auto t = pattern (k, 8.0); juce::StringArray fx, own; for (int i = 0; i < 16; ++i) { for (int z = 0; z < 3; ++z) if (k.padFx (i, z).type.load() != 0) fx.add (kit::Fx::typeNames()[k.padFx (i, z).type.load()]); for (auto& l : k.getLayers (i)) if (kit::cutPath (l.source).isNotEmpty()) own.add (k.getPad (i).name + "=" + l.name()); } std::cout << "  " << w[n++] << " " << juce::String (e.score, 0) << " (" << e.traits.text() << ") " << e.name << ", " << k.getPattern().name << ", fx: " << fx.joinIntoString (" ") << " | own: " << own.joinIntoString (", ") << (t.finite && t.peak < 2 && t.loud > -30 ? "" : "  BROKEN") << std::endl; wav (t, out.getChildFile (juce::String (q + 1) + "-" + juce::String (n) + ".wav")); } }
        return 0;
    }
    if (args.contains ("--new")) { round15(); round16(); std::cout << good << " passed, " << bad << " failed" << std::endl; return bad; }
    if (args.contains ("--trim"))
    {
        juce::String inc ("// from KitsmithTests --trim: each drum as loud as the others\nstatic const DrumTrim drumTrims[] = {\n");
        for (int i = 0; i < (int) ds.size(); ++i)
        {
            K k; k.prepareToPlay (48000, 256); const juce::String g (ds[(size_t) i].group); alone (k, i, 0); *k.human = 35;
            const auto t = play (k, { { 0.02, 36, 0.9f } }, 4.0); float sum = 0, most = 0; for (int h = 0; h < 10; ++h) { const auto x = play (k, { { 0.02, 36, 0.9f } }, 2.6); sum += x.loud; most = juce::jmax (most, x.peak); } const float was = k.getLayers (0)[0].gainDb + k.getPad (0).value (K::pVol), pk = juce::Decibels::gainToDecibels (most), lo = sum / 10;
            const float next = juce::jlimit (-36.0f, 23.0f, was + juce::jmin (-15.0f - lo, -0.5f - pk));
            inc << "    { \"" << ds[(size_t) i].name << "\", " << juce::String (next, 1) << "f },\n";
            double len = 0; for (int s = (int) t.l.size() - 1; s > 0 && len <= 0; --s) if (std::abs (t.l[(size_t) s]) > t.peak * 0.01f) len = s / 48000.0;
            std::cout << juce::String (ds[(size_t) i].name).paddedRight (' ', 24) << g.paddedRight (' ', 18) << " loud " << juce::String (lo, 1) << " peak " << juce::String (pk, 1) << " trim " << juce::String (next, 1) << " length " << juce::String (len, 2) << " s  centre " << juce::roundToInt (centre (t, 0.02, 0.1)) << " Hz  cpu " << juce::String (t.cpu, 1) << "%" << std::endl;
        }
        inc << "};\n// the kits' volumes\nstatic const DrumTrim kitTrims[] = {\n";
        for (auto& m : kit::modelledKits()) { K k; k.prepareToPlay (48000, 256); k.loadFactoryKit (m.name); const float l = k.loudness(); inc << "    { \"" << m.name << "\", " << juce::String (juce::jlimit (-24.0f, 6.0f, -18.0f - l), 1) << "f },\n"; std::cout << juce::String (m.name).paddedRight (' ', 28) << juce::String (l, 1) << std::endl; }
        juce::File (KITSMITH_SOURCE_DIR).getChildFile ("Source/DrumTrims.inc").replaceWithText (inc + "};\n"); return 0;
    }
    if (args.contains ("--render"))
    {
        const auto dir = juce::File::getCurrentWorkingDirectory().getChildFile (args[args.indexOf ("--render") + 1]); dir.createDirectory();
        for (auto& m : kit::modelledKits()) { if (args.size() > 2 && ! args.contains (m.name)) continue; K k; k.prepareToPlay (48000, 256); k.loadFactoryKit (m.name); wav (play (k, groove(), 6.0), dir.getChildFile (juce::String (m.name) + ".wav")); }
        return 0;
    }
    {
        juce::StringArray pr, off, hang, same, silent; std::map<juce::String, std::vector<double>> cen;
        for (int i = 0; i < (int) ds.size(); ++i)
        {
            const juce::String n (ds[(size_t) i].name), g (ds[(size_t) i].group); for (auto* l : ds[(size_t) i].layers) { juce::StringArray p; kit::Live v (l, &p); if (! p.isEmpty()) pr.add (n + ": " + p.joinIntoString (", ")); }
            K k; k.prepareToPlay (48000, 256); alone (k, i, 0);
            const auto t = play (k, { { 0.02, 36, 0.9f }, { 4.02, 36, 0.9f }, { 8.02, 36, 0.9f } }, 26.0);
            if (t.loud < -30) silent.add (n + " " + juce::String (t.loud, 0)); else if (std::abs (t.loud + 15) > 4.5f && t.peak < 0.6f) off.add (n + " " + juce::String (t.loud, 0));
            if (! t.finite || t.peak > 1.5f) off.add (n + " peak " + juce::String (t.peak, 2)); if (t.tail > -60) hang.add (n + " " + juce::String (t.tail, 0));
            if (unlike (t, 0.02, 4.02, 0.25) < 0.0005) same.add (n); cen[g].push_back (centre (t, 0.02, 0.1));
        }
        check (pr.isEmpty(), juce::String ((int) ds.size()) + " modelled drums read as written " + pr.joinIntoString ("; "));
        check (silent.isEmpty() && off.isEmpty(), "they sit level with each other " + silent.joinIntoString (", ") + " " + off.joinIntoString (", ")); check (hang.isEmpty(), "each dies away " + hang.joinIntoString (", "));
        check (same.isEmpty(), "no two hits are the same " + same.joinIntoString (", "));
        auto med = [&] (const char* g) { auto v = cen[g]; std::sort (v.begin(), v.end()); return v[v.size() / 2]; };
        std::cout << "      brightness: kicks " << (int) med ("Kicks") << ", skins " << (int) med ("Skins") << ", snares " << (int) med ("Snares") << ", hats " << (int) med ("Hats") << std::endl;
        check (med ("Kicks") < med ("Snares") && med ("Skins") < med ("Snares") && med ("Snares") < med ("Hats"), "kicks are lower than snares, snares than hats");
    }
    {
        juce::StringArray wrong; double worst = 0; juce::String who; int n = 0, live = 0; juce::StringArray ls;
        for (auto& m : kit::modelledKits())
        {
            K k; k.prepareToPlay (48000, 256); k.loadFactoryKit (m.name); if (k.kitName != m.name) wrong.add (m.name);
            for (int i = 0; i < K::numPads; ++i) { if (k.getLayers (i).empty()) wrong.add (juce::String (m.name) + " pad " + juce::String (i + 1)); for (auto& l : k.getLayers (i)) { ++n; live += l.live != nullptr; } }
            const auto t = play (k, groove(), 5.0); if (! t.finite || t.peak > 1.5f || t.loud < -24) wrong.add (juce::String (m.name) + " peak " + juce::String (t.peak, 2) + " loud " + juce::String (t.loud, 0)); if (t.cpu > worst) { worst = t.cpu; who = m.name; } ls.add (juce::String (juce::roundToInt (t.loud)));
        }
        std::cout << "      heaviest: " << who << ", " << juce::String (worst, 1) << "% of one core through a busy groove; loud " << ls.joinIntoString (" ") << std::endl;
        check (wrong.isEmpty() && live == n, juce::String ((int) kit::modelledKits().size()) + " modelled kits load and play, nothing in them recorded " + wrong.joinIntoString (", ")); check (worst < 60, "and none is too heavy");
    }
    {
        // Human is how far a hit strays; harder is louder
        K k; k.prepareToPlay (48000, 256); alone (k, kit::findDrum ("Fist"), 0); *k.human = 0; for (int q = 0; q < 3; ++q) k.setFxType (0, q, kit::Fx::Off);
        for (int l = 0; l < (int) k.getLayers (0).size(); ++l) k.liveLayer (0, l)->block.set (rig::LayerBlock::pDrift, 0);
        auto apart = [&] (float h) { *k.human = h; std::vector<Note> n; for (int q = 0; q < 9; ++q) n.push_back ({ 0.02 + q * 1.5, 36, 0.9f }); const auto t = play (k, n, 14.0); double d = 0; for (int q = 0; q < 8; ++q) d += unlike (t, 0.02 + q * 1.5, 1.52 + q * 1.5, 0.3) / 8; return d; };
        const double still = apart (0), loose = apart (80); std::cout << "      two hits apart by " << still << " with Human off, " << loose << " at 80" << std::endl; check (loose > 1.4 * still, "Human is how unlike each other the hits are");
        const auto soft = play (k, { { 0.02, 36, 0.2f } }, 2.0), hard = play (k, { { 0.02, 36, 1.0f } }, 2.0); check (hard.loud > soft.loud + 6, "harder is louder (" + juce::String (hard.loud - soft.loud, 0) + " dB)");
    }
    {
        // the open hat stops when it is shut
        K k; k.prepareToPlay (48000, 256); k.loadFactoryKit ("Room Tone Zero"); k.loadMasterChain ("Clean");
        const auto open = play (k, { { 0.02, 46, 0.9f } }, 1.0), shut = play (k, { { 0.02, 46, 0.9f }, { 0.2, 42, 0.05f } }, 1.0); auto e = [] (const Take& t) { double s = 0; for (int i = 14400; i < 24000; ++i) s += t.l[(size_t) i] * t.l[(size_t) i]; return s; };
        check (e (shut) < 0.2 * e (open), "a shut hat chokes the open one"); const auto two = k.describePad (6);
        juce::MemoryBlock m; k.getStateInformation (m); K q; q.prepareToPlay (48000, 256); q.setStateInformation (m.getData(), (int) m.getSize()); bool same = q.kitName == k.kitName && q.describePad (6) == two;
        for (int i = 0; i < 16; ++i) { const auto x = k.getLayers (i), y = q.getLayers (i); same = same && x.size() == y.size(); for (size_t j = 0; same && j < x.size(); ++j) same = x[j].current() == y[j].current() && std::abs (x[j].gainDb - y[j].gainDb) < 0.01f; } check (same, "a project comes back as it was");
    }
    {
        juce::StringArray wrong; const auto& lib = kit::kitLibrary(); juce::Random rng (4); int tried = 0;
        for (int i = 0; i < (int) lib.size(); i += 5) if (lib[(size_t) i].style != "Modelled") { K k; k.prepareToPlay (48000, 256); if (! k.loadLibraryKit (i) || k.kitName != lib[(size_t) i].name) wrong.add (lib[(size_t) i].name); const auto t = play (k, groove(), 2.0); ++tried; if (! t.finite || t.loud < -30) wrong.add (lib[(size_t) i].name + " " + juce::String (t.loud, 0)); }
        check (wrong.isEmpty(), "the recorded, hybrid and synthesised kits still load and play (" + juce::String (tried) + " of them) " + wrong.joinIntoString (", "));
    }
    {
        // the dice
        K k; k.prepareToPlay (48000, 256); auto text = [&] { juce::StringArray s; for (int i = 0; i < 16; ++i) for (auto& l : k.getLayers (i)) s.add (l.current()); return s; };
        auto kinds = [&] { juce::StringArray s; for (int i = 0; i < 16; ++i) for (auto& l : k.getLayers (i)) s.add (l.name() + (l.live != nullptr && l.live->block.isModel() ? "m" + juce::String (l.live->block.getChoice (rig::LayerBlock::pKind)) : juce::String())); return s; };
        int broken = 0, quiet = 0, waves = 0; double ms = 0, slow = 0; juce::StringArray louds;
        for (int j = 0; j < 14; ++j)
        {
            k.loadFactoryKit (kit::modelledKits()[(size_t) (j % kit::modelledKits().size())].name); const auto was = kinds(); const auto w = text(); const float a = j < 4 ? 0.1f + 0.05f * (float) j : 0.45f + 0.06f * (float) (j - 4);
            const double t0 = juce::Time::getMillisecondCounterHiRes(); k.rollKit (a); ms = juce::Time::getMillisecondCounterHiRes() - t0; slow = juce::jmax (slow, ms);
            if (j < 4) { const auto now = kinds(); if (now.size() != was.size() || text() == w) ++waves; int diff = 0; for (int i = 0; i < juce::jmin (now.size(), was.size()); ++i) if (now[i].endsWithChar ('m') != was[i].endsWithChar ('m') || (now[i].containsChar ('m') && now[i].getLastCharacter() != was[i].getLastCharacter())) ++diff; if (diff > 0) ++waves; }
            const auto t = play (k, groove(), 3.0); if (! t.finite || t.peak > 2.0f) ++broken; if (t.loud < -28) ++quiet; louds.add (juce::String (juce::roundToInt (t.loud)));
        }
        std::cout << "      rolls: loud " << louds.joinIntoString (" ") << ", slowest " << juce::roundToInt (slow) << " ms" << std::endl; check (broken == 0 && quiet == 0 && waves == 0, "the kit dice, from a nudge to anything: none breaks, and a nudge leaves every part itself (" + juce::String (broken) + ", " + juce::String (quiet) + ", " + juce::String (waves) + ")");
        k.loadFactoryKit ("Doom Mass"); k.setLocked (0, true); k.setSectionLocked (1, K::SecLayers, true); k.setLayerFlags (2, 0, true, false, false); k.setSectionLocked (0, K::SecMaster, true); const auto p0 = k.describePad (0) + k.getLayers (0)[0].current(), p1 = k.getLayers (1)[0].current(), p2 = k.getLayers (2)[0].current(), m0 = k.masterFx (0).toString();
        bool kept = true; for (int j = 0; j < 4; ++j) { k.rollKit (j == 0 ? 0.2f : 0.9f); kept = kept && k.describePad (0) + k.getLayers (0)[0].current() == p0 && k.getLayers (1)[0].current() == p1 && k.getLayers (2)[0].current() == p2 && k.masterFx (0).toString() == m0; } check (kept, "what is locked stays");
        K u; u.prepareToPlay (48000, 256); auto snap = [&] { juce::MemoryBlock b; u.getStateInformation (b); return b.toBase64Encoding(); }; const auto s0 = snap(); u.rollPad (3, 0.9f); const auto s1 = snap(); u.rollFx (0, -1, 0.9f); u.undo(); const bool one = snap() == s1; u.undo(); const bool none = snap() == s0; u.redo(); check (one && none && snap() == s1 && s0 != s1, "undo and redo");
        // following the browser
        K f; f.prepareToPlay (48000, 256); f.browserFilter.category = "Ritual & Tribal"; f.browserFilter.tags = { "Organic" }; int donors = 0, all = 0; const auto pool = f.dicePool(); bool right = ! pool.empty(); for (int i : pool) right = right && kit::kitLibrary()[(size_t) i].category == "Ritual & Tribal"; f.rollKit (0.7f); for (int i = 0; i < 16; ++i) for (auto& l : f.getLayers (i)) { ++all; donors += l.ok(); }
        f.browserFilter.tags = { "Organic", "Synthetic", "Uplifting" }; const auto near = f.dicePool(); bool still = ! near.empty(); for (int i : near) still = still && kit::kitLibrary()[(size_t) i].category == "Ritual & Tribal"; check (right && still && donors == all, "the dice follow the browser, and go by what comes nearest when nothing has everything (" + juce::String ((int) pool.size()) + ", " + juce::String ((int) near.size()) + ")");
    }
    {
        // the family: a kit made of another sound, and what a kit tells the others
        struct Pad : rig::kin::Member { juce::String kinName() const override { return "Dark pad: Drone"; } juce::ValueTree kinSound() override { rig::LayerBlock a, b; rig::shelf::read (a, "object=Bowed girder;tune=-12;env=Slow tide"); rig::shelf::read (b, "wave=Dark/Low Horn Table;env=Slow tide;fdrive=40;dirt=Fuzz"); return rig::kin::describe ({ &a, &b }); } } other;
        K k; k.prepareToPlay (48000, 256); k.setLocked (0, true); const auto kick = k.getLayers (0)[0].current(); auto* m = rig::kin::find (other.kinId); const juce::Time t0 = juce::Time::getCurrentTime(); const bool made = m != nullptr && k.matchTo (m->kinSound(), m->kinName(), 0.3f); const auto ms = (juce::Time::getCurrentTime() - t0).inMilliseconds();
        int cuts = 0; for (int i = 0; i < 16; ++i) for (auto& l : k.getLayers (i)) cuts += l.live != nullptr && l.live->block.waveRef().startsWith ("cut:"); const auto t = play (k, groove(), 3.0); const bool named = k.kitName == "Kit from Drone", held = k.getLayers (0)[0].current() == kick; k.undo();
        check (made && cuts > 3 && t.finite && t.loud > -28 && t.peak < 2 && named && held && k.kitName == "Room Tone Zero", "Match makes a kit out of a pad, in one step to undo (" + juce::String (cuts) + " layers, " + juce::String (ms) + " ms)");
        k.browserFilter.category = "Trailer Ensemble"; check (k.matchTo (other.kinSound(), other.kinName(), 0.8f) && play (k, groove(), 2.0).loud > -28, "and a kind of kit chosen in the browser"); const auto s = k.kinSound(); juce::String err; rig::LayerBlock b; check (b.loadWave (rig::kin::cut (s, k.kinName()), err) && b.wave()->frames == 24 && ! rig::kin::partsOf (s, "layer").empty(), "a kit can be matched too");
        K rec; rec.loadFactoryKit ("Wreckage"); check (rig::kin::cut (rec.kinSound(), rec.kinName()).startsWith ("cut:"), "even a recorded one");
    }
    round15(); round16();
    std::cout << good << " passed, " << bad << " failed" << std::endl; return bad == 0 ? 0 : 1;
}
