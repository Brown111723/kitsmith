#include "Kitsmith.h"
#include "KitSamples.h"
#include "Engine/Backstage.h"
#include "KitDrums.h"
#include "Engine/Synth.h"   // Rigsmith's banks (bank: sources)
#include "KitDesign.h"
#include <map>
#include <set>

namespace ts
{
namespace kit
{
juce::String pieceName (Piece p)
{
    static const char* names[] = { "Kick", "Snare", "Side Stick", "Clap", "Hi-hat Closed", "Hi-hat Pedal", "Hi-hat Open", "Tom", "Crash", "Ride",
                                   "Ride Bell", "China", "Splash", "Cowbell", "Tambourine", "Shaker", "Percussion", "Sample" };
    return names[(int) p];
}

static juce::String pieceKey (Piece p)
{
    static const char* keys[] = { "kick", "snare", "stick", "clap", "hatc", "hatp", "hato", "tom", "crash", "ride", "bell", "china", "splash",
                                  "cowbell", "tamb", "shaker", "perc", "sample" };
    return keys[(int) p];
}

static Piece pieceFromKey (const juce::String& k)
{
    for (int i = 0; i <= (int) Piece::Unknown; ++i) if (pieceKey ((Piece) i) == k) return (Piece) i;
    return Piece::Unknown;
}

static Piece classifyText (const juce::String& raw)
{
    const auto s = raw.toLowerCase();
    juce::String spaced;
    for (auto ch : s) spaced << (juce::CharacterFunctions::isLetter (ch) ? juce::String::charToString (ch) : juce::String (" "));
    juce::StringArray tok;
    tok.addTokens (spaced, " ", "");
    auto has = [&] (const char* w) { return s.contains (w); };
    auto word = [&] (const char* w) { return tok.contains (w); };
    const bool hat = has ("hihat") || has ("hi-hat") || has ("hi hat") || word ("hat") || word ("hats") || word ("hh") || word ("chh") || word ("ohh")
                     || word ("ch") || word ("oh") || word ("hhc") || word ("hho");
    if (hat)
    {
        if (has ("open") || word ("oh") || word ("ohh") || word ("hho")) return Piece::HatOpen;
        if (has ("pedal") || has ("foot")) return Piece::HatPedal;
        return Piece::HatClosed;
    }
    if (has ("cowbell")) return Piece::Cowbell;
    if (has ("tamb")) return Piece::Tamb;
    if (has ("shaker") || word ("shk") || has ("maraca") || has ("cabasa")) return Piece::Shaker;
    if (has ("china")) return Piece::China;
    if (has ("splash")) return Piece::Splash;
    if (has ("crash")) return Piece::Crash;
    if (has ("ride")) return has ("bell") ? Piece::Bell : Piece::Ride;
    if (has ("clap") || word ("clp") || word ("cp")) return Piece::Clap;
    if (has ("rimshot") || has ("sidestick") || has ("side stick") || has ("cross stick") || has ("xstick") || word ("rim") || word ("stick")) return Piece::Stick;
    if (has ("snare") || word ("snr") || word ("sd") || word ("sn")) return Piece::Snare;
    if (has ("kick") || has ("bassdrum") || has ("bass drum") || word ("bd") || word ("kik") || word ("kck")) return Piece::Kick;
    if (has ("tom")) return Piece::Tom;
    if (has ("perc") || has ("conga") || has ("bongo") || has ("clave") || has ("wood") || has ("triangle") || has ("timbale") || has ("agogo")) return Piece::Perc;
    return Piece::Unknown;
}

Piece classify (const juce::File& f)
{
    auto p = classifyText (f.getFileNameWithoutExtension());
    if (p == Piece::Unknown) p = classifyText (f.getParentDirectory().getFileName());
    if (p == Piece::Unknown) p = classifyText (f.getParentDirectory().getParentDirectory().getFileName());
    return p;
}

//==============================================================================
juce::String Synth::toSource() const
{
    return "synth:" + pieceKey (piece) + ":" + juce::String (tone, 3) + "," + juce::String (body, 3) + "," + juce::String (snap, 3) + ","
           + juce::String (decay, 3) + "," + juce::String (dirt, 3) + "," + juce::String (pitch, 3) + "," + juce::String (seed);
}

bool Synth::fromSource (const juce::String& s, Synth& out)
{
    if (! s.startsWith ("synth:")) return false;
    auto parts = juce::StringArray::fromTokens (s.fromFirstOccurrenceOf ("synth:", false, false), ":", "");
    if (parts.size() < 2) return false;
    out.piece = pieceFromKey (parts[0]);
    auto v = juce::StringArray::fromTokens (parts[1], ",", "");
    auto f = [&] (int i, float d) { return i < v.size() ? juce::jlimit (0.0f, 1.0f, v[i].getFloatValue()) : d; };
    out.tone = f (0, 0.5f); out.body = f (1, 0.5f); out.snap = f (2, 0.5f); out.decay = f (3, 0.5f); out.dirt = f (4, 0.2f); out.pitch = f (5, 0.5f);
    out.seed = v.size() > 6 ? v[6].getIntValue() : 1;
    return true;
}

juce::String Synth::describe() const
{
    juce::StringArray w;
    if (dirt > 0.6f) w.add ("Gritty");
    if (piece == Piece::Kick) w.add (tone < 0.33f ? "deep" : tone > 0.66f ? "tight" : "round");
    else w.add (tone < 0.33f ? "dark" : tone > 0.66f ? "bright" : "warm");
    w.add (decay < 0.3f ? "short" : decay > 0.7f ? "long" : "");
    if (snap > 0.75f) w.add ("snappy");
    w.removeEmptyStrings();
    auto s = w.joinIntoString (" ") + " " + pieceName (piece).toLowerCase();
    return s.substring (0, 1).toUpperCase() + s.substring (1) + " (synth)";
}

void Synth::render (double sr, juce::AudioBuffer<float>& out) const
{
    const float twoPi = juce::MathConstants<float>::twoPi;
    juce::uint32 rs = (juce::uint32) (seed * 2654435761u + 12345u) | 1u;
    auto noise = [&] { rs = rs * 1664525u + 1013904223u; return (float) (int) rs * (1.0f / 2147483648.0f); };
    const float dtf = (float) (1.0 / sr);
    float st[8] {};
    auto lp = [&] (float x, int k, float fc) { const float a = 1.0f - std::exp (-twoPi * juce::jmin (fc, (float) sr * 0.45f) * dtf); st[k] += a * (x - st[k]); return st[k]; };
    auto hp = [&] (float x, int k, float fc) { return x - lp (x, k, fc); };
    float ph[8] {};
    auto osc = [&] (int k, float f) { ph[k] += f * dtf; ph[k] -= std::floor (ph[k]); return std::sin (twoPi * ph[k]); };
    auto sq = [&] (int k, float f) { ph[k] += f * dtf; ph[k] -= std::floor (ph[k]); return ph[k] < 0.5f ? 1.0f : -1.0f; };
    auto metal = [&] (float base)
    {
        static const float ratio[6] { 1.0f, 1.342f, 1.2312f, 1.6532f, 1.9523f, 2.1523f };
        float m = 0;
        for (int k = 0; k < 6; ++k) m += sq (k, base * ratio[k]);
        return m / 6.0f;
    };
    const float sat = 1.0f + 7.0f * dirt * dirt;
    auto drive = [&] (float x) { return std::tanh (x * sat) / std::tanh (sat * 0.8f); };

    float len = 0.5f;
    switch (piece)
    {
        case Piece::Kick:      len = 0.35f + 1.5f * decay * decay; break;
        case Piece::Snare:     len = 0.25f + 0.6f * decay; break;
        case Piece::Stick:     len = 0.12f + 0.15f * decay; break;
        case Piece::Clap:      len = 0.3f + 0.7f * decay; break;
        case Piece::HatClosed: len = 0.12f + 0.25f * decay; break;
        case Piece::HatPedal:  len = 0.1f + 0.12f * decay; break;
        case Piece::HatOpen:   len = 0.6f + 1.6f * decay; break;
        case Piece::Tom:       len = 0.5f + 1.2f * decay; break;
        case Piece::Crash:     len = 2.5f + 4.0f * decay; break;
        case Piece::China:     len = 1.8f + 2.5f * decay; break;
        case Piece::Splash:    len = 0.9f + 1.4f * decay; break;
        case Piece::Ride:      len = 2.5f + 4.0f * decay; break;
        case Piece::Bell:      len = 1.8f + 3.0f * decay; break;
        case Piece::Cowbell:   len = 0.3f + 0.7f * decay; break;
        case Piece::Tamb: case Piece::Shaker: len = 0.2f + 0.4f * decay; break;
        default:               len = 0.3f + 0.5f * decay; break;
    }
    const int n = (int) (len * sr);
    out.setSize (1, n);
    auto* d = out.getWritePointer (0);
    for (int i = 0; i < n; ++i)
    {
        const float t = (float) i * dtf;
        float y = 0;
        switch (piece)
        {
            case Piece::Kick:
            {
                const float f0 = 38.0f + 32.0f * tone;
                const float f = f0 + (70.0f + 280.0f * snap) * std::exp (-t / (0.012f + 0.035f * (1.0f - snap)));
                const float bodyEnv = std::exp (-t / (0.1f + 0.75f * decay * decay));
                const float click = hp (noise(), 0, 2500.0f) * std::exp (-t / 0.003f) * (0.15f + 0.6f * snap);
                const float sub = osc (1, f0 * 0.5f) * std::exp (-t / (0.2f + 0.6f * decay)) * 0.35f * body;
                y = drive ((osc (0, f) * bodyEnv + sub) * (0.7f + 0.5f * body) + click);
                break;
            }
            case Piece::Snare:
            {
                const float tonal = (osc (0, 150.0f + 90.0f * tone) + 0.6f * osc (1, 280.0f + 170.0f * tone)) * std::exp (-t / (0.05f + 0.12f * body));
                const float wires = hp (noise(), 0, 900.0f + 2600.0f * tone) * std::exp (-t / (0.06f + 0.3f * decay));
                const float crack = hp (noise(), 1, 4000.0f) * std::exp (-t / 0.004f) * snap;
                y = drive (tonal * (0.3f + 0.6f * body) + wires * (0.45f + 0.5f * snap) + crack * 0.6f);
                break;
            }
            case Piece::Stick:
                y = drive ((osc (0, 380.0f + 500.0f * tone) * 0.6f + hp (noise(), 0, 3000.0f) * (0.2f + 0.4f * snap)) * std::exp (-t / (0.012f + 0.035f * decay)));
                break;
            case Piece::Clap:
            {
                const float gap = 0.007f + 0.009f * (1.0f - snap);
                float env = 0;
                for (int k = 0; k < 3; ++k) if (t >= gap * (float) k) env = juce::jmax (env, std::exp (-(t - gap * (float) k) / 0.007f));
                if (t > gap * 3.0f) env = juce::jmax (env, std::exp (-(t - gap * 3.0f) / (0.05f + 0.25f * decay)) * 0.65f);
                y = drive (lp (hp (noise(), 0, 600.0f + 1400.0f * tone), 1, 2200.0f + 5000.0f * tone) * env * 2.0f);
                break;
            }
            case Piece::HatClosed: case Piece::HatPedal: case Piece::HatOpen:
            {
                const float dec = piece == Piece::HatOpen ? 0.12f + 0.55f * decay : piece == Piece::HatPedal ? 0.012f + 0.03f * decay : 0.018f + 0.06f * decay;
                const float src = metal (320.0f + 260.0f * tone) * (0.25f + 0.75f * body) + noise() * (1.0f - 0.7f * body);
                const float chick = piece == Piece::HatPedal ? hp (noise(), 2, 1500.0f) * std::exp (-t / 0.004f) * 0.5f : 0.0f;
                y = drive (hp (hp (src, 0, 5200.0f + 4200.0f * tone), 1, 6000.0f) * std::exp (-t / dec) * (0.8f + 0.5f * snap) + chick);
                break;
            }
            case Piece::Tom:
            {
                const float base = 70.0f + 150.0f * pitch + 20.0f * tone;
                const float f = base * (1.0f + (0.25f + 0.5f * snap) * std::exp (-t / 0.045f));
                y = drive (osc (0, f) * std::exp (-t / (0.14f + 0.5f * decay)) * (0.7f + 0.4f * body) + hp (noise(), 0, 2000.0f) * std::exp (-t / 0.009f) * (0.15f + 0.35f * snap));
                break;
            }
            case Piece::Crash: case Piece::China: case Piece::Splash:
            {
                const float dec = piece == Piece::Splash ? 0.2f + 0.45f * decay : piece == Piece::China ? 0.5f + 0.9f * decay : 0.7f + 1.5f * decay;
                const float base = piece == Piece::China ? 290.0f + 150.0f * tone : 420.0f + 320.0f * tone;
                float src = noise() * (0.75f - 0.4f * body) + metal (base) * (0.3f + 0.6f * body);
                if (piece == Piece::China) src = std::tanh (src * 3.0f);
                y = drive (hp (src, 0, piece == Piece::China ? 2200.0f : 3600.0f + 2500.0f * tone) * (std::exp (-t / dec) + 0.5f * snap * std::exp (-t / 0.03f)) * 0.7f);
                break;
            }
            case Piece::Ride:
            {
                const float wash = hp (noise() * 0.5f + metal (510.0f + 200.0f * tone) * 0.5f, 0, 5500.0f + 2500.0f * tone);
                y = drive (wash * (std::exp (-t / 0.018f) * (0.5f + 0.5f * snap) + std::exp (-t / (0.9f + 2.0f * decay)) * 0.4f)
                           + osc (6, 800.0f + 500.0f * tone) * std::exp (-t / 0.25f) * 0.12f * body);
                break;
            }
            case Piece::Bell:
                y = drive ((osc (0, 660.0f + 300.0f * tone) + 0.7f * osc (1, (660.0f + 300.0f * tone) * 1.508f) + 0.35f * osc (2, (660.0f + 300.0f * tone) * 2.76f))
                           * std::exp (-t / (0.5f + 1.2f * decay)) * 0.45f + hp (noise(), 0, 6000.0f) * std::exp (-t / 0.01f) * 0.2f * snap);
                break;
            case Piece::Cowbell:
            {
                const float m = 0.85f + 0.3f * tone;
                y = drive (hp (lp ((sq (0, 540.0f * m) + sq (1, 800.0f * m)) * 0.5f, 1, 3500.0f), 0, 400.0f) * (std::exp (-t / 0.012f) * 0.5f + std::exp (-t / (0.06f + 0.3f * decay)) * 0.6f));
                break;
            }
            case Piece::Tamb: case Piece::Shaker:
            {
                float env = 0;
                const int hits = piece == Piece::Tamb ? 4 : 2;
                for (int k = 0; k < hits; ++k) { const float t0 = 0.012f * (float) k; if (t >= t0) env = juce::jmax (env, std::exp (-(t - t0) / (0.02f + 0.07f * decay))); }
                y = drive (hp (noise() * (1.0f - 0.5f * body) + metal (1900.0f + 900.0f * tone) * 0.5f * body, 0, 5000.0f + 3000.0f * tone) * env * 0.8f);
                break;
            }
            default:
                y = drive (osc (0, 200.0f + 600.0f * tone) * std::exp (-t / (0.05f + 0.2f * decay)) + hp (noise(), 0, 3000.0f) * std::exp (-t / 0.004f) * 0.3f * snap);
                break;
        }
        d[i] = y;
    }
    const int fade = juce::jmin (n, (int) (sr * 0.01));
    for (int i = 0; i < fade; ++i) d[n - 1 - i] *= (float) i / (float) fade;
    const float peak = out.getMagnitude (0, 0, n);
    if (peak > 1.0e-6f) out.applyGain (0.9f / peak);
}

//==============================================================================
static void makeThumb (Sample& s)
{
    const int n = s.audio.getNumSamples(), cols = 120;
    s.thumb.assign ((size_t) cols, 0.0f);
    if (n == 0) return;
    for (int c = 0; c < cols; ++c)
    {
        const int a = (int) ((juce::int64) c * n / cols), b = juce::jmax (a + 1, (int) ((juce::int64) (c + 1) * n / cols));
        s.thumb[(size_t) c] = s.audio.getMagnitude (a, juce::jmin (b, n) - a);
    }
}

Layer makeLayer (const juce::String& source)
{
    Layer l; l.source = source;
    if (Live::isLive (source)) l.live = std::make_shared<Live> (source); else l.sample = loadSample (source);
    return l;
}

Sample::Ptr loadSample (const juce::String& source)
{
    if (Live::isLive (source)) return nullptr;
    static std::map<juce::String, Sample::Ptr> cache;
    static juce::CriticalSection cacheLock;
    const bool isSynth = source.startsWith ("synth:") || source.startsWith ("hybrid:") || source.startsWith ("perc:") || source.startsWith ("designed:") || source.startsWith ("bank:");
    const bool isCut = source.startsWith ("cut:");
    const auto key = isSynth ? source : source + "|" + juce::String (juce::File (cutPath (source)).getLastModificationTime().toMilliseconds());
    {
        const juce::ScopedLock sl (cacheLock);
        if (auto it = cache.find (key); it != cache.end()) return it->second;
    }
    // rendered or read outside the lock, so several pads build at once
    Sample::Ptr s = new Sample();
    s->source = source;
    if (source.startsWith ("perc:"))
    {
        if (! loadPerc (source.substring (5), s->audio, s->rate)) return nullptr;
        s->name = source.substring (5);
    }
    else if (source.startsWith ("bank:"))
    {
        // Rigsmith's banks: the designed metals, clangs, impacts, foley, drones and FX, and the recorded instruments
        const auto* e = rig::keys::findBank (source.substring (5));
        if (e == nullptr || ! e->sample || ! rig::keys::readBankAudio (*e, s->audio, s->rate)) return nullptr;
        s->name = e->name;
    }
    else if (source.startsWith ("designed:"))
    {
        Designed d;
        if (! Designed::fromSource (source, d)) return nullptr;
        d.render (48000.0, s->audio);
        s->rate = 48000.0;
        s->name = d.describe();
    }
    else if (source.startsWith ("hybrid:"))
    {
        Hybrid h;
        if (! Hybrid::fromSource (source, h)) return nullptr;
        h.render (48000.0, s->audio);
        s->rate = 48000.0;
        s->name = h.describe();
    }
    else if (isSynth)
    {
        Synth sy;
        if (! Synth::fromSource (source, sy)) return nullptr;
        sy.render (48000.0, s->audio);
        s->rate = 48000.0;
        s->name = sy.describe();
    }
    else if (isCut)
    {
        // a piece of a recording (KitSamples.h), with its ends smoothed
        const auto path = cutPath (source); const auto whole = loadSample (path); if (whole == nullptr) return nullptr;
        const auto span = source.substring (4).upToFirstOccurrenceOf ("|", false, false); const int n = whole->audio.getNumSamples(), from = juce::jlimit (0, juce::jmax (0, n - 2), span.getIntValue()), to = juce::jlimit (from + 2, juce::jmax (from + 2, n), span.fromFirstOccurrenceOf ("-", false, false).getIntValue()), len = juce::jmin (to, n) - from;
        s->audio.setSize (whole->audio.getNumChannels(), len); s->rate = whole->rate; const int in = juce::jmin (len / 4, (int) (0.0008 * s->rate)), out = juce::jmin (len / 3, (int) (0.006 * s->rate));
        for (int c = 0; c < s->audio.getNumChannels(); ++c) { s->audio.copyFrom (c, 0, whole->audio, c, from, len); s->audio.applyGainRamp (c, 0, in, 0.0f, 1.0f); s->audio.applyGainRamp (c, len - out, out, 1.0f, 0.0f); }
        s->name = whole->name + ", " + juce::String (from / s->rate, 1) + " s";
    }
    else
    {
        juce::File f (source);
        if (! f.existsAsFile()) { const auto moved = rig::SoundFolder::get().whereIs (source.replaceCharacter ('\\', '/').fromLastOccurrenceOf ("/", false, false)); if (moved.isNotEmpty()) f = juce::File (moved); }
        if (! f.existsAsFile()) return nullptr;
        juce::AudioFormatManager afm;
        afm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> r (afm.createReaderFor (f));
        if (r == nullptr || r->lengthInSamples <= 0) return nullptr;
        const int n = (int) juce::jmin (r->lengthInSamples, (juce::int64) (r->sampleRate * 60.0));
        s->audio.setSize (juce::jlimit (1, 2, (int) r->numChannels), n);
        r->read (&s->audio, 0, n, 0, true, true);
        s->rate = r->sampleRate;
        s->name = f.getFileNameWithoutExtension();
    }
    makeThumb (*s);
    const juce::ScopedLock sl (cacheLock);
    if (auto it = cache.find (key); it != cache.end()) return it->second;   // another thread got there first
    if (cache.size() > 400) cache.clear();
    cache[key] = s;
    return s;
}

juce::StringArray& Library::folders() { static juce::StringArray f; return f; }

juce::File Library::defaultFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Tracksmith").getChildFile ("Samples");
}

const std::vector<Library::Entry>& Library::entries (bool rescan)
{
    static std::vector<Entry> list;
    static juce::String scannedFor;
    static juce::uint32 scannedAt = 0;
    auto dirs = folders();
    dirs.addIfNotAlreadyThere (defaultFolder().getFullPathName());
    const auto key = dirs.joinIntoString ("|");
    const auto now = juce::Time::getMillisecondCounter();
    if (! rescan && key == scannedFor && scannedAt != 0 && now - scannedAt < 60000) return list;
    list.clear();
    for (auto& d : dirs)
    {
        const juce::File dir (d);
        if (! dir.isDirectory()) continue;
        for (const auto& e : juce::RangedDirectoryIterator (dir, true, "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3", juce::File::findFiles))
        {
            const auto f = e.getFile();
            if (f.getSize() > 40 * 1024 * 1024) continue;   // loops and stems aren't drum hits
            list.push_back ({ f, classify (f), f.getParentDirectory().getFullPathName() });
            if (list.size() >= 20000) break;
        }
    }
    scannedFor = key;
    scannedAt = now == 0 ? 1 : now;
    return list;
}

juce::StringArray classicKits() { return { "Studio", "808", "Rock", "Lo-fi", "Electro" }; }
juce::StringArray designedKitNames()
{
    juce::StringArray k;
    for (auto& d : designedKits()) k.add (d.name);
    return k;
}
juce::StringArray factoryKits()
{
    juce::StringArray k; for (auto& m : modelledKits()) k.add (m.name);
    k.addArray (classicKits());
    k.addArray (designedKitNames());
    for (auto& h : hybridKits()) k.add (h.name);
    return k;
}
juce::StringArray kitCategories() { return { "Brutal Hybrid", "Trailer Ensemble", "Hybrid Trap", "Doom & Metal", "Ritual & Tribal", "Rock", "Metal", "Pop & Punk", "Indie",
                                             "Industrial", "Cinematic", "Hybrid", "Electronic & Synth" }; }
juce::String kitCategory (const juce::String& name)
{
    for (auto& d : designedKits()) if (d.name == name) return d.category;
    if (isHybridKit (name))
    {
        for (auto* w : { "Foundry", "Rust", "Ironclad", "Scrapyard", "Pulse Engine", "Dystopia", "Collapse" }) if (name == w || name.startsWith (w)) return "Industrial";
        for (auto* w : { "808 Underworld", "Neon Riot", "Wobble Pit" }) if (name == w) return "Electronic & Synth";
        return "Hybrid";
    }
    return "Electronic & Synth";
}

bool isHybridKit (const juce::String& name)
{
    for (auto& h : hybridKits()) if (h.name == name) return true;
    return false;
}

/** A kit's character: tone, body, snap, decay, dirt. */
static std::array<float, 5> kitCharacter (const juce::String& name)
{
    if (name == "808")     return { 0.25f, 0.80f, 0.30f, 0.80f, 0.10f };
    if (name == "Rock")    return { 0.55f, 0.65f, 0.75f, 0.45f, 0.38f };
    if (name == "Lo-fi")   return { 0.32f, 0.55f, 0.40f, 0.35f, 0.72f };
    if (name == "Electro") return { 0.72f, 0.40f, 0.90f, 0.25f, 0.22f };
    return { 0.5f, 0.5f, 0.55f, 0.45f, 0.15f };
}

static Synth synthFor (const std::array<float, 5>& c, Piece piece, float tomPitch, int seed, juce::Random* jitter = nullptr, float amount = 0.0f)
{
    Synth s;
    s.piece = piece;
    auto j = [&] (float v) { return jitter != nullptr ? juce::jlimit (0.0f, 1.0f, v + (jitter->nextFloat() * 2.0f - 1.0f) * amount) : v; };
    s.tone = j (c[0]); s.body = j (c[1]); s.snap = j (c[2]); s.decay = j (c[3]); s.dirt = j (c[4]);
    if (piece != Piece::Kick && piece != Piece::Snare && piece != Piece::Tom) s.dirt *= 0.5f;   // cymbals stay clean-ish
    s.pitch = tomPitch;
    s.seed = seed;
    return s;
}
} // namespace kit

//==============================================================================
static const std::array<const char*, 47> gmNames {
    "Acoustic Kick", "Kick", "Side Stick", "Snare", "Clap", "Snare 2", "Floor Tom", "Hi-hat Closed", "Floor Tom 2",
    "Hi-hat Pedal", "Tom 2", "Hi-hat Open", "Tom 1 Low", "Tom 1", "Crash", "High Tom", "Ride", "China", "Ride Bell",
    "Tambourine", "Splash", "Cowbell", "Crash 2", "Vibraslap", "Ride 2", "Bongo Hi", "Bongo Lo", "Conga Mute",
    "Conga Hi", "Conga Lo", "Timbale Hi", "Timbale Lo", "Agogo Hi", "Agogo Lo", "Cabasa", "Maracas", "Whistle Short",
    "Whistle Long", "Guiro Short", "Guiro Long", "Claves", "Wood Block Hi", "Wood Block Lo", "Cuica Mute",
    "Cuica Open", "Triangle Mute", "Triangle Open" };

juce::String gmDrumName (int note)
{
    if (note >= 35 && note <= 81) return gmNames[(size_t) (note - 35)];
    return juce::MidiMessage::getMidiNoteName (note, true, true, 3);
}

int gmDrumNote (const juce::String& piece)
{
    const auto p = piece.toLowerCase().removeCharacters (" -_");
    static const std::vector<std::pair<const char*, int>> words {
        { "kick", 36 }, { "bassdrum", 36 }, { "bd", 36 }, { "snare", 38 }, { "sd", 38 }, { "rim", 37 }, { "sidestick", 37 },
        { "crossstick", 37 }, { "clap", 39 }, { "closedhat", 42 }, { "hihatclosed", 42 }, { "hatclosed", 42 }, { "hihat", 42 },
        { "hat", 42 }, { "hh", 42 }, { "pedal", 44 }, { "openhat", 46 }, { "hihatopen", 46 }, { "hatopen", 46 },
        { "floortom", 41 }, { "lowtom", 45 }, { "midtom", 47 }, { "hightom", 48 }, { "tom1", 48 }, { "tom2", 45 },
        { "tom3", 43 }, { "tom", 47 }, { "crash", 49 }, { "ridebell", 53 }, { "bell", 53 }, { "ride", 51 },
        { "china", 52 }, { "splash", 55 }, { "tambourine", 54 }, { "cowbell", 56 }, { "shaker", 70 } };
    for (auto& [w, n] : words) if (p == w) return n;
    if (p.contains ("open") && p.contains ("hat")) return 46;
    if (p.contains ("pedal") && p.contains ("hat")) return 44;
    for (auto& [w, n] : words) if (p.contains (w)) return n;
    for (int n = 35; n <= 81; ++n) if (gmDrumName (n).toLowerCase().removeCharacters (" -_") == p) return n;
    return p.getIntValue() > 0 ? p.getIntValue() : -1;
}

//==============================================================================
namespace
{
struct PadDef { int note; const char* name; kit::Piece piece; float tomPitch; int outGroup; int choke; float pan; };
// outGroup: the mixer output a pad goes to when the kit is split (1 Kick, 2 Snare, 3 Hats, 4 Toms, 5 Cymbals, 6 Perc)
const std::array<PadDef, KitsmithProcessor::numPads> padDefs { {
    { 36, "Kick", kit::Piece::Kick, 0.5f, 1, 0, 0.0f },            { 38, "Snare", kit::Piece::Snare, 0.5f, 2, 0, 0.0f },
    { 37, "Side Stick", kit::Piece::Stick, 0.5f, 2, 0, 0.0f },     { 39, "Clap", kit::Piece::Clap, 0.5f, 2, 0, 0.0f },
    { 42, "Hi-hat Closed", kit::Piece::HatClosed, 0.5f, 3, 1, 0.3f }, { 44, "Hi-hat Pedal", kit::Piece::HatPedal, 0.5f, 3, 1, 0.3f },
    { 46, "Hi-hat Open", kit::Piece::HatOpen, 0.5f, 3, 1, 0.3f },  { 48, "Tom 1", kit::Piece::Tom, 0.8f, 4, 0, -0.25f },
    { 45, "Tom 2", kit::Piece::Tom, 0.5f, 4, 0, 0.1f },            { 41, "Floor Tom", kit::Piece::Tom, 0.2f, 4, 0, 0.3f },
    { 49, "Crash", kit::Piece::Crash, 0.5f, 5, 0, -0.35f },        { 51, "Ride", kit::Piece::Ride, 0.5f, 5, 0, 0.35f },
    { 53, "Ride Bell", kit::Piece::Bell, 0.5f, 5, 0, 0.35f },      { 52, "China", kit::Piece::China, 0.5f, 5, 0, 0.4f },
    { 55, "Splash", kit::Piece::Splash, 0.5f, 5, 0, -0.2f },       { 56, "Cowbell", kit::Piece::Cowbell, 0.5f, 6, 0, 0.15f } } };

struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    void shelf (double sr, double hz, float gainDb, bool high)
    {
        const double A = std::pow (10.0, gainDb / 40.0), w = juce::MathConstants<double>::twoPi * hz / sr, cs = std::cos (w), sn = std::sin (w);
        const double al = sn / 2.0 * std::sqrt (2.0), sq = 2.0 * std::sqrt (A) * al, s = high ? -1.0 : 1.0;
        const double a0 = (A + 1) + s * (A - 1) * cs + sq;
        b0 = (float) (A * ((A + 1) - s * (A - 1) * cs + sq) / a0);
        b1 = (float) (s * 2 * A * ((A - 1) - s * (A + 1) * cs) / a0);
        b2 = (float) (A * ((A + 1) - s * (A - 1) * cs - sq) / a0);
        a1 = (float) (-s * 2 * ((A - 1) + s * (A + 1) * cs) / a0);
        a2 = (float) (((A + 1) + s * (A - 1) * cs - sq) / a0);
    }
    void peak (double sr, double hz, float gainDb, double q)
    {
        const double A = std::pow (10.0, gainDb / 40.0), w = juce::MathConstants<double>::twoPi * hz / sr, al = std::sin (w) / (2.0 * q), a0 = 1 + al / A;
        b0 = (float) ((1 + al * A) / a0); b1 = (float) (-2 * std::cos (w) / a0); b2 = (float) ((1 - al * A) / a0);
        a1 = b1; a2 = (float) ((1 - al / A) / a0);
    }
};
struct BiquadState
{
    float z1 = 0, z2 = 0;
    inline float run (const Biquad& c, float x) noexcept { const float y = c.b0 * x + z1; z1 = c.b1 * x - c.a1 * y + z2; z2 = c.b2 * x - c.a2 * y; return y; }
};
/** What the pads' filters and EQ keep between blocks (per pad, two channels). */
struct PadFx
{
    Biquad low, mid, high;
    BiquadState sl[2], sm[2], sh[2];
    float ic1[2] {}, ic2[2] {};   // state-variable filter
    float lowDb = 0, midDb = 0, midHz = 0, highDb = 0;
    void clear() { for (int c = 0; c < 2; ++c) { sl[c] = {}; sm[c] = {}; sh[c] = {}; ic1[c] = ic2[c] = 0; } }
};
}

struct KitsmithProcessor::Fx { std::array<PadFx, KitsmithProcessor::numPads> pads; };

/** Punish (parallel compression into saturation) and Twist (a resonant low-pass that every hit throws open
    and that falls back as it rings), for each output pair. */
struct KitsmithProcessor::Master
{
    struct Pair { float env = 0, gr = 1, ic1[2] {}, ic2[2] {}, sweep = 0; };
    std::array<Pair, 8> pairs;
    std::atomic<bool> hit { false };
    void clear() { pairs = {}; }
};

float KitsmithProcessor::Pad::value (int p) const
{
    auto* prm = params[(size_t) p];
    return prm->convertFrom0to1 (prm->getValue());
}

void KitsmithProcessor::Pad::setValue (int p, float v)
{
    auto* prm = params[(size_t) p];
    prm->setValueNotifyingHost (prm->convertTo0to1 (juce::jlimit (prm->getNormalisableRange().start, prm->getNormalisableRange().end, v)));
}

KitsmithProcessor::KitsmithProcessor()
    : BuiltInProcessor ([] {
          auto b = BusesProperties().withOutput ("Main", juce::AudioChannelSet::stereo(), true);
          for (auto* n : { "Kick", "Snare", "Hats", "Toms", "Cymbals", "Perc", "Extra" }) b = b.withOutput (n, juce::AudioChannelSet::stereo(), true);
          return b; }()), Member ({ "Everything", "Kick", "Snare", "Hats", "Toms", "Cymbals", "Perc" })
{
    name = "Kitsmith";
    using F = juce::AudioParameterFloat;
    using R = juce::NormalisableRange<float>;
    auto attr = [] (const char* label) { return juce::AudioParameterFloatAttributes().withLabel (label); };
    addParameter (volume = new F (juce::ParameterID { "volume", 1 }, "Volume", R (-24.0f, 6.0f, 0.1f), 0.0f, attr ("dB")));
    addParameter (tune = new F (juce::ParameterID { "tune", 1 }, "Tune", R (-12.0f, 12.0f, 0.1f), 0.0f, attr ("st")));
    addParameter (decay = new F (juce::ParameterID { "decay", 1 }, "Decay", R (0.3f, 2.5f, 0.01f), 1.0f, attr ("x")));
    addParameter (punish = new F (juce::ParameterID { "punish", 1 }, "Punish", R (0.0f, 100.0f, 0.1f), 0.0f, attr ("%")));
    addParameter (twist = new F (juce::ParameterID { "twist", 1 }, "Twist", R (0.0f, 100.0f, 0.1f), 0.0f, attr ("%")));
    R cutoff (20.0f, 20000.0f, 1.0f); cutoff.setSkewForCentre (1000.0f);
    R midHz (150.0f, 8000.0f, 1.0f); midHz.setSkewForCentre (1000.0f);
    for (int i = 0; i < numPads; ++i)
    {
        auto& pd = pads[(size_t) i];
        const auto& def = padDefs[(size_t) i];
        pd.note = def.note; pd.name = def.name; pd.piece = def.piece;
        const juce::String n = pd.name + " ", k = "pad" + juce::String (i + 1) + "_";
        auto pid = [&] (const char* s) { return juce::ParameterID { k + s, 1 }; };
        auto add = [&] (int slot, juce::RangedAudioParameter* p) { pd.params[(size_t) slot] = p; addParameter (p); };
        add (pVol,     new F (pid ("vol"), n + "Volume", R (-60.0f, 12.0f, 0.1f), 0.0f, attr ("dB")));
        add (pPan,     new F (pid ("pan"), n + "Pan", R (-1.0f, 1.0f, 0.01f), def.pan));
        add (pTune,    new F (pid ("tune"), n + "Tune", R (-24.0f, 24.0f, 0.1f), 0.0f, attr ("st")));
        add (pAttack,  new F (pid ("attack"), n + "Attack", R (0.0f, 200.0f, 0.1f, 0.4f), 0.0f, attr ("ms")));
        add (pDecay,   new F (pid ("decay"), n + "Decay", R (5.0f, 100.0f, 0.1f), 100.0f, attr ("%")));
        add (pFilter,  new juce::AudioParameterChoice (pid ("filter"), n + "Filter", juce::StringArray { "Off", "Low-pass", "High-pass", "Band-pass" }, 0));
        add (pCutoff,  new F (pid ("cutoff"), n + "Cutoff", cutoff, 8000.0f, attr ("Hz")));
        add (pReso,    new F (pid ("reso"), n + "Resonance", R (0.0f, 1.0f, 0.01f), 0.1f));
        add (pLow,     new F (pid ("low"), n + "EQ Low", R (-15.0f, 15.0f, 0.1f), 0.0f, attr ("dB")));
        add (pMid,     new F (pid ("mid"), n + "EQ Mid", R (-15.0f, 15.0f, 0.1f), 0.0f, attr ("dB")));
        add (pMidHz,   new F (pid ("midhz"), n + "EQ Mid Freq", midHz, 1000.0f, attr ("Hz")));
        add (pHigh,    new F (pid ("high"), n + "EQ High", R (-15.0f, 15.0f, 0.1f), 0.0f, attr ("dB")));
        add (pDrive,   new F (pid ("drive"), n + "Drive", R (0.0f, 2.0f, 0.01f), 0.0f));   // past 1: wrecked
        add (pOut,     new juce::AudioParameterChoice (pid ("out"), n + "Output", juce::StringArray { "Main", "Kick", "Snare", "Hats", "Toms", "Cymbals", "Perc", "Extra" }, 0));
        add (pChoke,   new juce::AudioParameterChoice (pid ("choke"), n + "Choke Group", juce::StringArray { "Off", "1", "2", "3", "4" }, def.choke));
        add (pVelSens, new F (pid ("velsens"), n + "Velocity Sens", R (0.0f, 1.0f, 0.01f), 0.8f));
        add (pMute,    new juce::AudioParameterBool (pid ("mute"), n + "Mute", false));
        add (pHold,    new F (pid ("hold"), n + "Hold", R (0.0f, holdFull, 1.0f, 0.35f), holdFull, attr ("ms")));
        add (pDec,     new F (pid ("dec"), n + "Decay", R (10.0f, 8000.0f, 1.0f, 0.3f), 800.0f, attr ("ms")));
        add (pSus,     new F (pid ("sus"), n + "Sustain", R (0.0f, 100.0f, 0.1f), 100.0f, attr ("%")));
        add (pRel,     new F (pid ("rel"), n + "Release", R (5.0f, 4000.0f, 1.0f, 0.35f), 120.0f, attr ("ms")));
        add (pGate,    new juce::AudioParameterBool (pid ("gate"), n + "Gate", false));
        padData[(size_t) i] = new PadData();
    }
    addParameter (human = new F (juce::ParameterID { "human", 1 }, "Human", R (0.0f, 100.0f, 0.1f), 35.0f, attr ("%")));
    for (auto& b : buses) b.prepare (kit::Live::maxChunk);
    fx = std::make_unique<Fx>();
    masterFxState = std::make_unique<Master>();
    patternMidi.ensureSize (8192);
    unseen = rig::backstage; if (! unseen) loadFactoryKit ("Room Tone Zero");
}

KitsmithProcessor::~KitsmithProcessor() = default;

const std::vector<std::pair<int, juce::String>>& KitsmithProcessor::kitMap()
{
    static const std::vector<std::pair<int, juce::String>> m {
        { 49, "Crash" }, { 55, "Splash" }, { 52, "China" }, { 51, "Ride" }, { 53, "Ride Bell" }, { 46, "Hi-hat Open" }, { 42, "Hi-hat Closed" },
        { 44, "Hi-hat Pedal" }, { 56, "Cowbell" }, { 39, "Clap" }, { 38, "Snare" }, { 37, "Side Stick" }, { 48, "Tom 1" },
        { 45, "Tom 2" }, { 41, "Floor Tom" }, { 36, "Kick" } };
    return m;
}

int KitsmithProcessor::padForNote (int note) const noexcept
{
    for (int i = 0; i < numPads; ++i) if (pads[(size_t) i].note == note) return i;
    switch (note)
    {
        case 35: return 0;  case 40: return 1;  case 50: return 7;  case 47: return 8;  case 43: return 9;
        case 57: return 10; case 59: return 11; case 54: return 15; default: return -1;
    }
}

int KitsmithProcessor::findPad (const juce::String& s) const
{
    const auto key = s.trim().toLowerCase().removeCharacters (" -_");
    if (key.startsWith ("pad") && key.substring (3).containsOnly ("0123456789")) { const int i = key.substring (3).getIntValue() - 1; return juce::isPositiveAndBelow (i, numPads) ? i : -1; }
    for (int i = 0; i < numPads; ++i) if (pads[(size_t) i].name.toLowerCase().removeCharacters (" -_") == key) return i;
    const int note = gmDrumNote (s);
    return note > 0 ? padForNote (note) : -1;
}

void KitsmithProcessor::edited()
{
    ++version;
    if (! unseen && onEdited()) onEdited() (*this);
}

std::vector<kit::Layer> KitsmithProcessor::getLayers (int pad) const { return padData[(size_t) pad]->layers; }
int KitsmithProcessor::getLayerMode (int pad) const { return padData[(size_t) pad]->mode; }

void KitsmithProcessor::readyLive (PadData& d)
{
    int slot = 0;
    for (auto& l : d.layers) if (l.live != nullptr) { if (! l.ready) { l.live->prepare (sr); l.ready = true; } l.live->block.slot = slot % 4; ++slot; }
}

kit::Live* KitsmithProcessor::liveLayer (int pad, int layer) const
{
    if (! juce::isPositiveAndBelow (pad, numPads)) return nullptr;
    const auto& v = padData[(size_t) pad]->layers;
    return juce::isPositiveAndBelow (layer, (int) v.size()) ? v[(size_t) layer].live.get() : nullptr;
}

void KitsmithProcessor::swapPad (int pad, juce::ReferenceCountedObjectPtr<PadData> next)
{
    readyLive (*next);
    {
        const juce::SpinLock::ScopedLockType sl (stateLock);
        for (auto& v : voices) if (v.pad == pad) v.active = false;   // they point into the old samples
        std::swap (padData[(size_t) pad], next);
    }
    edited();   // the old data is let go here, on this thread
}

void KitsmithProcessor::setLayerMode (int pad, int mode)
{
    juce::ReferenceCountedObjectPtr<PadData> d = new PadData (*padData[(size_t) pad]);
    d->mode = juce::jlimit (0, numLayerModes - 1, mode);
    swapPad (pad, d);
}

std::pair<float, float> KitsmithProcessor::getCrossovers (int pad) const
{
    const auto& d = *padData[(size_t) juce::jlimit (0, numPads - 1, pad)];
    return { d.xLo, d.xHi };
}

void KitsmithProcessor::setCrossovers (int pad, float lowMid, float midHigh)
{
    juce::ReferenceCountedObjectPtr<PadData> d = new PadData (*padData[(size_t) pad]);
    d->xLo = juce::jlimit (30.0f, 8000.0f, lowMid);
    d->xHi = juce::jlimit (d->xLo * 1.25f, 16000.0f, midHigh);
    swapPad (pad, d);
}

float KitsmithProcessor::BandSplit::lp (float x, float g, float* st) noexcept
{
    constexpr float k = 1.41421356f;
    const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
    const float v3 = x - st[1], v1 = a1 * st[0] + a2 * v3, v2 = st[1] + a2 * st[0] + a3 * v3;
    st[0] = 2.0f * v1 - st[0]; st[1] = 2.0f * v2 - st[1];
    return v2;
}

float KitsmithProcessor::BandSplit::hp (float x, float g, float* st) noexcept
{
    constexpr float k = 1.41421356f;
    const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
    const float v3 = x - st[1], v1 = a1 * st[0] + a2 * v3, v2 = st[1] + a2 * st[0] + a3 * v3;
    st[0] = 2.0f * v1 - st[0]; st[1] = 2.0f * v2 - st[1];
    return x - k * v1 - v2;
}

float KitsmithProcessor::BandSplit::process (float x, int ch) noexcept
{
    auto& st = s[ch];
    switch (band)
    {
        case 1: return lp (lp (x, gLo, st[0]), gLo, st[1]);
        case 2: return lp (lp (hp (hp (x, gLo, st[0]), gLo, st[1]), gHi, st[2]), gHi, st[3]);
        case 3: return hp (hp (x, gHi, st[0]), gHi, st[1]);
        default: return x;
    }
}

bool KitsmithProcessor::setSamples (int pad, const juce::StringArray& sources, bool replace, juce::String* error)
{
    if (! juce::isPositiveAndBelow (pad, numPads)) return false;
    juce::ReferenceCountedObjectPtr<PadData> d = new PadData (*padData[(size_t) pad]);
    if (replace) d->layers.clear();
    int loaded = 0;
    for (auto& src : sources)
    {
        if (d->layers.size() >= 16) break;
        auto l = kit::makeLayer (src);
        if (! l.ok()) { if (error != nullptr) *error = "Couldn't read " + juce::File (src).getFileName(); continue; }
        d->layers.push_back (std::move (l));
        ++loaded;
    }
    if (loaded == 0 && ! sources.isEmpty()) return false;
    swapPad (pad, d);
    return true;
}

void KitsmithProcessor::removeLayer (int pad, int layer)
{
    juce::ReferenceCountedObjectPtr<PadData> d = new PadData (*padData[(size_t) pad]);
    if (! juce::isPositiveAndBelow (layer, (int) d->layers.size())) return;
    d->layers.erase (d->layers.begin() + layer);
    swapPad (pad, d);
}

void KitsmithProcessor::setLayer (int pad, int layer, const kit::Layer& s)
{
    juce::ReferenceCountedObjectPtr<PadData> d = new PadData (*padData[(size_t) pad]);
    if (! juce::isPositiveAndBelow (layer, (int) d->layers.size())) return;
    auto& l = d->layers[(size_t) layer];
    l.gainDb = juce::jlimit (-36.0f, 12.0f, s.gainDb);
    l.pan = juce::jlimit (-1.0f, 1.0f, s.pan);
    l.tune = juce::jlimit (-24.0f, 24.0f, s.tune);
    l.velLo = juce::jlimit (1, 127, s.velLo);
    l.velHi = juce::jlimit (l.velLo, 127, s.velHi);
    l.start = juce::jlimit (0.0f, 0.95f, s.start);
    l.reverse = s.reverse;
    swapPad (pad, d);
}

//==============================================================================
void KitsmithProcessor::checkpoint()
{
    if (holdUndo) return;
    const auto now = toXml().toString (juce::XmlElement::TextFormat().singleLine());
    if (! undoStack.empty() && undoStack.back() == now) return;
    undoStack.push_back (now); if (undoStack.size() > 40) undoStack.erase (undoStack.begin());
    redoStack.clear();
}
static bool goBack (KitsmithProcessor& k, std::vector<juce::String>& from, std::vector<juce::String>& to, const std::function<juce::String()>& now, const std::function<void (const juce::XmlElement&)>& put)
{
    juce::ignoreUnused (k);
    const auto here = now();
    while (! from.empty() && from.back() == here) from.pop_back();      // (nothing came of that one)
    if (from.empty()) return false;
    const auto s = from.back(); from.pop_back();
    to.push_back (here);
    if (auto x = juce::parseXML (s)) put (*x);
    return true;
}
bool KitsmithProcessor::undo() { return goBack (*this, undoStack, redoStack, [this] { return toXml().toString (juce::XmlElement::TextFormat().singleLine()); }, [this] (const juce::XmlElement& x) { fromXml (x); edited(); }); }
bool KitsmithProcessor::redo() { return goBack (*this, redoStack, undoStack, [this] { return toXml().toString (juce::XmlElement::TextFormat().singleLine()); }, [this] (const juce::XmlElement& x) { fromXml (x); edited(); }); }

juce::String KitsmithProcessor::describePad (int pad) const
{
    auto& d = *padData[(size_t) pad];
    if (d.layers.empty()) return "empty";
    auto s = d.layers[0].name();
    if (d.layers.size() > 1)
        s << " +" << (int) d.layers.size() - 1 << (d.mode == RoundRobin ? " round-robin" : d.mode == Random ? " random" : d.mode == Bands ? " band-split" : " layered");
    return s;
}

//==============================================================================
void KitsmithProcessor::applyDesignedPad (int i, const kit::DesignedKit::Pad& dp)
{
    juce::ReferenceCountedObjectPtr<PadData> d = new PadData();
    d->mode = juce::jlimit (0, numLayerModes - 1, dp.mode);
    d->xLo = dp.xLo; d->xHi = dp.xHi;
    for (auto& ld : dp.layers)
    {
        auto l = kit::makeLayer (ld.source);
        l.gainDb = ld.gainDb; l.tune = ld.tune; l.pan = ld.pan; l.velLo = ld.velLo; l.velHi = ld.velHi;
        if (l.ok()) d->layers.push_back (l);
    }
    auto& p = pads[(size_t) i];
    p.name = dp.label;
    // the pad's own settings back to neutral, then the kit's
    for (int k = 0; k < numPadParams; ++k)
        if (k != pOut && k != pChoke && k != pMute) p.params[(size_t) k]->setValueNotifyingHost (p.params[(size_t) k]->getDefaultValue());
    p.setValue (pTune, dp.tune);
    p.setValue (pPan, juce::jlimit (-1.0f, 1.0f, padDefs[(size_t) i].pan * 0.5f + dp.pan));
    // the layers' sum held to the same level on every pad (a stack of three would be far louder than one)
    {
        float sum = 0.0f, most = 0.0f;
        for (auto& l : dp.layers) { const float g = juce::Decibels::decibelsToGain (l.gainDb); sum += g; most = juce::jmax (most, g); }
        if (dp.level) p.setValue (pVol, dp.volDb);       // (measured: it is as loud as it should be)
        else {
        const float lin = dp.mode == Stack ? sum : dp.mode == Bands ? most * 1.2f : most;
        p.setValue (pVol, dp.volDb - juce::Decibels::gainToDecibels (juce::jmax (0.1f, lin)) - 2.0f);
        }
    }
    p.setValue (pDecay, dp.decayPct);
    for (int k = 0; k < numPadFx; ++k)
    {
        auto& set = padFxSet[(size_t) i][(size_t) k];
        if (set.locked) continue;
        if (k < (int) dp.fx.size())
        {
            set.set (dp.fx[(size_t) k].type, true);
            for (int j = 0; j < kit::Fx::numKnobs; ++j) setFxKnob (i, k, j, dp.fx[(size_t) k].k[j]);
            set.mix = dp.fx[(size_t) k].mix;
        }
        else set.set (kit::Fx::Off);
        set.on = true;
        prepareSlot (i, k);
    }
    readyLive (*d);
    const juce::SpinLock::ScopedLockType sl (stateLock);
    for (auto& v : voices) if (v.pad == i) v.active = false;
    std::swap (padData[(size_t) i], d);
}

void KitsmithProcessor::applyDesignedKit (const kit::DesignedKit& dk, bool keepLocked)
{
    // render every layer side by side first (the cache keeps them), then put them on the pads
    std::vector<juce::String> sources;
    for (int i = 0; i < numPads; ++i)
        if (! (keepLocked && locked[(size_t) i]))
            for (auto& l : dk.pads[(size_t) i].layers) sources.push_back (l.source);
    {
        juce::ThreadPool pool (juce::jlimit (1, 8, juce::SystemStats::getNumCpus()));
        for (auto& src : sources) pool.addJob ([src] { kit::loadSample (src); });
        while (pool.getNumJobs() > 0) juce::Thread::sleep (5);
    }
    for (int i = 0; i < numPads; ++i)
        if (! (keepLocked && locked[(size_t) i])) applyDesignedPad (i, dk.pads[(size_t) i]);
    if (! keepLocked || dk.masterChain.isNotEmpty()) loadMasterChain (dk.masterChain.isNotEmpty() ? dk.masterChain : juce::String ("Analog Chain"));
    *punish = dk.punish;
    *twist = dk.twist;
    *volume = dk.volumeDb;
    { bool live = false; for (auto& p : dk.pads) for (auto& l : p.layers) live = live || kit::Live::isLive (l.source); diceStyle = live ? Modelled : Designed; }
    edited();
}

void KitsmithProcessor::loadFactoryKit (const juce::String& kitNameIn)
{
    for (auto& m : kit::modelledKits())
        if (kitNameIn == m.name) { applyDesignedKit (kit::modelledKit (m), false); kitName = m.name; diceStyle = Modelled; edited(); return; }
    for (auto& dk : kit::designedKits())
        if (dk.name == kitNameIn)
        {
            applyDesignedKit (dk, false);
            kitName = dk.name;
            return;
        }
    // a hybrid kit: its own sound and name on every pad
    for (auto& hk : kit::hybridKits())
        if (hk.name == kitNameIn)
        {
            // render every pad's sounds side by side (each is a second or so of modelling)
            std::vector<juce::String> sources;
            for (auto& p : hk.pads) for (auto& src : p.sources()) sources.push_back (src);
            std::vector<kit::Sample::Ptr> rendered (sources.size());
            {
                juce::ThreadPool pool (juce::jlimit (1, 8, juce::SystemStats::getNumCpus()));
                for (size_t i = 0; i < sources.size(); ++i) pool.addJob ([&rendered, &sources, i] { rendered[i] = kit::loadSample (sources[i]); });
                while (pool.getNumJobs() > 0) juce::Thread::sleep (5);
            }
            size_t at = 0;
            for (int i = 0; i < numPads; ++i)
            {
                const auto& ps = hk.pads[(size_t) i];
                juce::ReferenceCountedObjectPtr<PadData> d = new PadData();
                for (auto& src : ps.sources())
                {
                    kit::Layer l;
                    l.source = src;
                    l.sample = rendered[at++];
                    if (l.sample != nullptr) d->layers.push_back (l);
                }
                if (! ps.bands.empty()) { d->mode = Bands; d->xLo = ps.xLo; d->xHi = ps.xHi; }
                pads[(size_t) i].name = ps.label;
                {
                    const juce::SpinLock::ScopedLockType sl (stateLock);
                    for (auto& v : voices) if (v.pad == i) v.active = false;
                    std::swap (padData[(size_t) i], d);
                }
            }
            kitName = hk.name;
            diceStyle = Hybrid;
            // its processing: neutral pads, a master chain to suit its character
            for (int i = 0; i < numPads; ++i)
                for (int k = 0; k < numPadFx; ++k) if (! padFxSet[(size_t) i][(size_t) k].locked) { padFxSet[(size_t) i][(size_t) k].set (kit::Fx::Off); prepareSlot (i, k); }
            const auto& c = hk.pads[0].sound;
            loadMasterChain (c.grit > 0.6f ? "Industrial Crush" : c.size > 0.8f ? "Trailer Glue" : c.grit > 0.4f ? "Punish Bus" : "Analog Chain");
            setFxType (0, 0, kit::Fx::Transient);
            *punish = juce::jlimit (0.0f, 60.0f, 15.0f + c.grit * 40.0f);
            *twist = 0.0f;
            edited();
            return;
        }
    const auto c = kit::kitCharacter (kitNameIn);
    for (int i = 0; i < numPads; ++i)
    {
        juce::ReferenceCountedObjectPtr<PadData> d = new PadData();
        kit::Layer l;
        l.source = kit::synthFor (c, pads[(size_t) i].piece, padDefs[(size_t) i].tomPitch, 1 + i).toSource();
        l.sample = kit::loadSample (l.source);
        d->layers.push_back (l);
        pads[(size_t) i].name = padDefs[(size_t) i].name;
        {
            const juce::SpinLock::ScopedLockType sl (stateLock);
            for (auto& v : voices) if (v.pad == i) v.active = false;
            std::swap (padData[(size_t) i], d);
        }
    }
    kitName = kit::factoryKits().contains (kitNameIn) ? kitNameIn : juce::String ("Studio");
    diceStyle = Classic;
    for (int i = 0; i < numPads; ++i)
        for (int k = 0; k < numPadFx; ++k) if (! padFxSet[(size_t) i][(size_t) k].locked) { padFxSet[(size_t) i][(size_t) k].set (kit::Fx::Off); prepareSlot (i, k); }
    loadMasterChain ("Clean");
    *punish = 0.0f;
    *twist = 0.0f;
    edited();
}

std::vector<int> KitsmithProcessor::browserPool() const
{
    return dicePool();
}

bool KitsmithProcessor::loadLibraryKit (int index)
{
    const auto& lib = kit::kitLibrary();
    if (! juce::isPositiveAndBelow (index, (int) lib.size())) return false;
    loadFactoryKit (lib[(size_t) index].name);
    return true;
}

juce::File KitsmithProcessor::kitsFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Tracksmith").getChildFile ("Kits");
}

juce::XmlElement KitsmithProcessor::toXml() const
{
    juce::XmlElement x ("KITSMITH");
    x.setAttribute ("name", kitName);
    x.setAttribute ("volume", volume->get());
    x.setAttribute ("tune", tune->get());
    x.setAttribute ("decay", decay->get());
    x.setAttribute ("punish", punish->get());
    x.setAttribute ("twist", twist->get());
    x.setAttribute ("human", human->get());
    x.setAttribute ("dice", diceStyle);
    x.setAttribute ("browseCategory", browserFilter.category);
    x.setAttribute ("browseTags", browserFilter.tags.joinIntoString ("|"));
    x.setAttribute ("browseSearch", browserFilter.search);
    x.setAttribute ("browseFavourites", browserFilter.favourites);
    x.setAttribute ("diceFollows", diceFollowsBrowser);
    static const char* keys[numPadParams] { "vol", "pan", "tune", "attack", "decay", "filter", "cutoff", "reso", "low", "mid", "midhz", "high", "drive", "out", "choke", "velsens", "mute",
                                            "hold", "dec", "sus", "rel", "gate" };
    for (int i = 0; i < numPads; ++i)
    {
        auto* p = x.createNewChildElement ("PAD");
        p->setAttribute ("i", i);
        p->setAttribute ("lock", locked[(size_t) i]);
        if (pads[(size_t) i].name != padDefs[(size_t) i].name) p->setAttribute ("label", pads[(size_t) i].name);
        p->setAttribute ("mode", padData[(size_t) i]->mode);
        if (padData[(size_t) i]->mode == Bands) { p->setAttribute ("xlo", padData[(size_t) i]->xLo); p->setAttribute ("xhi", padData[(size_t) i]->xHi); }
        for (int k = 0; k < numPadParams; ++k) p->setAttribute (keys[k], pads[(size_t) i].value (k));
        for (auto& l : padData[(size_t) i]->layers)
        {
            auto* e = p->createNewChildElement ("LAYER");
            e->setAttribute ("src", l.current());
            e->setAttribute ("gain", l.gainDb); e->setAttribute ("pan", l.pan); e->setAttribute ("tune", l.tune);
            e->setAttribute ("lo", l.velLo); e->setAttribute ("hi", l.velHi);
            if (l.start > 0.0f) e->setAttribute ("start", l.start);
            if (l.reverse) e->setAttribute ("rev", true);
            if (l.locked) e->setAttribute ("lock", true);
            if (l.muted) e->setAttribute ("mute", true);
            if (l.solo) e->setAttribute ("solo", true);
        }
        juce::String sec;
        for (bool b : sectionLock[(size_t) i]) sec << (b ? "1" : "0");
        if (sec != "000") p->setAttribute ("seclock", sec);
        if (padSolo[(size_t) i].load()) p->setAttribute ("solo", true);
        for (int k = 0; k < numPadFx; ++k)
            if (padFxSet[(size_t) i][(size_t) k].type.load() != kit::Fx::Off || padFxSet[(size_t) i][(size_t) k].locked)
                p->setAttribute ("fx" + juce::String (k), padFxSet[(size_t) i][(size_t) k].toString());
    }
    for (int k = 0; k < numMasterFx; ++k) x.setAttribute ("mfx" + juce::String (k), masterFxSet[(size_t) k].toString());
    if (masterLocked) x.setAttribute ("masterlock", true);
    if (! pattern.isEmpty() || pattern.locked || pattern.withSong) x.setAttribute ("pattern", pattern.text());
    return x;
}

void KitsmithProcessor::fromXml (const juce::XmlElement& x)
{
    *volume = (float) x.getDoubleAttribute ("volume", 0.0);
    *tune = (float) x.getDoubleAttribute ("tune", 0.0);
    *decay = (float) x.getDoubleAttribute ("decay", 1.0);
    *punish = (float) x.getDoubleAttribute ("punish", 0.0);
    *twist = (float) x.getDoubleAttribute ("twist", 0.0);
    *human = (float) x.getDoubleAttribute ("human", 0.0);     // (a kit from before it plays as it did)
    diceStyle = x.getIntAttribute ("dice", Classic);
    browserFilter.category = x.getStringAttribute ("browseCategory");
    browserFilter.tags = juce::StringArray::fromTokens (x.getStringAttribute ("browseTags"), "|", "");
    browserFilter.tags.removeEmptyStrings();
    browserFilter.search = x.getStringAttribute ("browseSearch");
    browserFilter.favourites = x.getBoolAttribute ("browseFavourites");
    diceFollowsBrowser = x.getBoolAttribute ("diceFollows", true);
    if (! x.hasTagName ("KITSMITH")) return;   // a Kitsmith session: the Studio kit with its three knobs
    kitName = x.getStringAttribute ("name", "Kit");
    masterLocked = x.getBoolAttribute ("masterlock", false);
    static const char* keys[numPadParams] { "vol", "pan", "tune", "attack", "decay", "filter", "cutoff", "reso", "low", "mid", "midhz", "high", "drive", "out", "choke", "velsens", "mute",
                                            "hold", "dec", "sus", "rel", "gate" };
    for (auto* p : x.getChildWithTagNameIterator ("PAD"))
    {
        const int i = p->getIntAttribute ("i", -1);
        if (! juce::isPositiveAndBelow (i, numPads)) continue;
        locked[(size_t) i] = p->getBoolAttribute ("lock", false);
        padSolo[(size_t) i] = p->getBoolAttribute ("solo", false);
        {
            const auto sec = p->getStringAttribute ("seclock", "000");
            for (int k = 0; k < 3; ++k) sectionLock[(size_t) i][(size_t) k] = sec[k] == '1';
        }
        pads[(size_t) i].name = p->getStringAttribute ("label", padDefs[(size_t) i].name);
        for (int k = 0; k < numPadParams; ++k)
            if (p->hasAttribute (keys[k])) pads[(size_t) i].setValue (k, (float) p->getDoubleAttribute (keys[k]));
            else if (k >= pHold) pads[(size_t) i].setValue (k, pads[(size_t) i].params[(size_t) k]->convertFrom0to1 (pads[(size_t) i].params[(size_t) k]->getDefaultValue()));
        for (int k = 0; k < numPadFx; ++k)
        {
            const auto fxs = p->getStringAttribute ("fx" + juce::String (k));
            auto& set = padFxSet[(size_t) i][(size_t) k];
            if (fxs.isNotEmpty()) set.fromString (fxs); else { set.set (kit::Fx::Off); set.locked = false; }
            prepareSlot (i, k);
        }
        juce::ReferenceCountedObjectPtr<PadData> d = new PadData();
        d->mode = juce::jlimit (0, numLayerModes - 1, p->getIntAttribute ("mode", 0));
        d->xLo = (float) p->getDoubleAttribute ("xlo", 180.0); d->xHi = (float) p->getDoubleAttribute ("xhi", 2500.0);
        for (auto* e : p->getChildWithTagNameIterator ("LAYER"))
        {
            auto l = kit::makeLayer (e->getStringAttribute ("src"));   // a missing file keeps its place (and its path) but is silent
            l.gainDb = (float) e->getDoubleAttribute ("gain"); l.pan = (float) e->getDoubleAttribute ("pan"); l.tune = (float) e->getDoubleAttribute ("tune");
            l.velLo = e->getIntAttribute ("lo", 1); l.velHi = e->getIntAttribute ("hi", 127);
            l.start = juce::jlimit (0.0f, 0.95f, (float) e->getDoubleAttribute ("start", 0.0));
            l.reverse = e->getBoolAttribute ("rev", false);
            l.locked = e->getBoolAttribute ("lock", false);
            l.muted = e->getBoolAttribute ("mute", false);
            l.solo = e->getBoolAttribute ("solo", false);
            d->layers.push_back (l);
        }
        readyLive (*d);
        const juce::SpinLock::ScopedLockType sl (stateLock);
        for (auto& v : voices) if (v.pad == i) v.active = false;
        std::swap (padData[(size_t) i], d);
    }
    for (int k = 0; k < numMasterFx; ++k)
    {
        auto& set = masterFxSet[(size_t) k];
        const auto fxs = x.getStringAttribute ("mfx" + juce::String (k));
        if (fxs.isNotEmpty()) set.fromString (fxs); else { set.set (kit::Fx::Off); set.locked = false; }
        prepareSlot (-1, k);
    }
    setPattern (kit::Pattern::read (x.getStringAttribute ("pattern", "tempo=" + juce::String (pattern.tempo, 2))));
    ++version;
}

void KitsmithProcessor::getStateInformation (juce::MemoryBlock& mb) { auto x = toXml(); x.setAttribute ("kin", uid()); x.setAttribute ("family", family()); copyXmlToBinary (x, mb); }

void KitsmithProcessor::setStateInformation (const void* data, int size)
{
    if (auto x = getXmlFromBinary (data, size)) { setUid (x->getStringAttribute ("kin")); setFamily (x->getStringAttribute ("family")); fromXml (*x); }
}

bool KitsmithProcessor::saveKit (const juce::File& f)
{
    kitName = f.getFileNameWithoutExtension();
    f.getParentDirectory().createDirectory();
    const bool ok = toXml().writeTo (f);
    edited();
    return ok;
}

bool KitsmithProcessor::loadKit (const juce::File& f)
{
    auto x = juce::parseXML (f);
    if (x == nullptr || ! x->hasTagName ("KITSMITH")) return false;
    fromXml (*x);
    kitName = f.getFileNameWithoutExtension();
    edited();
    return true;
}

//==============================================================================
static juce::String stripDigits (const juce::String& s) { return s.removeCharacters ("0123456789").trim(); }

void KitsmithProcessor::applyHybridSound (int pad, const kit::HybridKit::PadSound& ps)
{
    setSamples (pad, ps.sources(), true);
    if (! ps.bands.empty()) { setLayerMode (pad, Bands); setCrossovers (pad, ps.xLo, ps.xHi); }
    else setLayerMode (pad, Stack);
    pads[(size_t) pad].name = ps.label;
}

juce::String KitsmithProcessor::dicePiece (int pad, int seed)
{
    if (! juce::isPositiveAndBelow (pad, numPads)) return {};
    const auto before = getLayers (pad);
    bool allLocked = ! before.empty();
    for (auto& l : before) allLocked = allLocked && l.locked;
    if (allLocked) return pads[(size_t) pad].name + ": every layer is locked";
    auto result = dicePieceRaw (pad, seed);
    keepLockedLayers (pad, before);
    return result;
}

void KitsmithProcessor::keepLockedLayers (int pad, const std::vector<kit::Layer>& before)
{
    bool any = false;
    for (auto& l : before) any = any || l.locked;
    if (! any) return;
    juce::ReferenceCountedObjectPtr<PadData> d = new PadData (*padData[(size_t) pad]);
    auto fresh = d->layers;
    d->layers.clear();
    size_t next = 0;
    for (auto& l : before)
    {
        if (l.locked) d->layers.push_back (l);
        else if (next < fresh.size()) d->layers.push_back (fresh[next++]);
    }
    while (next < fresh.size()) d->layers.push_back (fresh[next++]);
    swapPad (pad, d);
}

void KitsmithProcessor::setLayerFlags (int pad, int layer, bool lk, bool mu, bool so)
{
    if (! juce::isPositiveAndBelow (pad, numPads) || ! juce::isPositiveAndBelow (layer, (int) padData[(size_t) pad]->layers.size())) return;
    juce::ReferenceCountedObjectPtr<PadData> d = new PadData (*padData[(size_t) pad]);
    auto& l = d->layers[(size_t) layer];
    l.locked = lk; l.muted = mu; l.solo = so;
    swapPad (pad, d);
}

juce::String KitsmithProcessor::diceLayer (int pad, int layer, int seed)
{
    auto before = getLayers (pad);
    if (! juce::isPositiveAndBelow (layer, (int) before.size())) return {};
    if (before[(size_t) layer].locked) return "That layer is locked";
    // the new sound goes into this layer's place, keeping its level, pan, tune and range
    const auto keep = before[(size_t) layer];
    const int mode = getLayerMode (pad);
    const auto x = getCrossovers (pad);
    const auto name = pads[(size_t) pad].name;
    dicePieceRaw (pad, seed);
    // just the first new sound, in this layer's place
    {
        juce::ReferenceCountedObjectPtr<PadData> d = new PadData (*padData[(size_t) pad]);
        kit::Layer fresh = d->layers.empty() ? keep : d->layers.front();
        fresh.gainDb = keep.gainDb; fresh.pan = keep.pan; fresh.tune = keep.tune; fresh.velLo = keep.velLo; fresh.velHi = keep.velHi;
        fresh.locked = false; fresh.muted = keep.muted; fresh.solo = keep.solo;
        auto out = before;
        out[(size_t) layer] = fresh;
        d->layers = out;
        d->mode = mode; d->xLo = x.first; d->xHi = x.second;
        swapPad (pad, d);
    }
    pads[(size_t) pad].name = name;
    edited();
    return name + ", layer " + juce::String (layer + 1) + ": " + padData[(size_t) pad]->layers[(size_t) layer].name();
}

void KitsmithProcessor::setSectionLocked (int pad, int section, bool l)
{
    if (section == SecMaster) masterLocked = l;
    else sectionLock[(size_t) juce::jlimit (0, numPads - 1, pad)][(size_t) juce::jlimit (0, 2, section)] = l;
    edited();
}

juce::String KitsmithProcessor::diceSection (int pad, int section, float amount)
{
    switch (section)
    {
        case SecSound: diceSettings (pad, amount); return pads[(size_t) pad].name + ": new settings";
        case SecLayers:
        {
            // every unlocked layer gets a new sound (the pad's layer count and settings stay)
            const auto before = getLayers (pad);
            if (before.empty()) return dicePiece (pad);
            for (int i = 0; i < (int) before.size(); ++i) if (! before[(size_t) i].locked) diceLayer (pad, i);
            return pads[(size_t) pad].name + ": new sounds in its unlocked layers";
        }
        case SecPadFx: diceFx (pad, -1, amount); return pads[(size_t) pad].name + ": new effects";
        case SecMaster: diceFx (-1, -1, amount); return "New master effects";
        default: return {};
    }
}

juce::String KitsmithProcessor::dicePieceRaw (int pad, int seed)
{
    juce::Random r (seed >= 0 ? (juce::int64) seed : dice().nextInt64());
    if (const auto pool = browserPool(); ! pool.empty())
    {
        const auto dp = kit::breedPad (pool, pad, r, diceNudge);
        juce::ThreadPool tp (2);
        for (auto& l : dp.layers) { const auto src = l.source; tp.addJob ([src] { kit::loadSample (src); }); }
        while (tp.getNumJobs() > 0) juce::Thread::sleep (5);
        applyDesignedPad (pad, dp);
        edited();
        return pads[(size_t) pad].name + " (from " + browserFilter.describe() + "): " + describePad (pad);
    }
    if (diceStyle == Designed)
    {
        const auto dp = kit::diceDesignedPad (pad, r);
        juce::ThreadPool pool (2);
        for (auto& l : dp.layers) { const auto src = l.source; pool.addJob ([src] { kit::loadSample (src); }); }
        while (pool.getNumJobs() > 0) juce::Thread::sleep (5);
        applyDesignedPad (pad, dp);
        edited();
        return pads[(size_t) pad].name + ": " + describePad (pad);
    }
    if (diceStyle == Hybrid)
    {
        // a new hybrid sound in the kit's character (its other hybrid pads say what that is)
        kit::Hybrid ch;
        bool have = false;
        for (int i = 0; i < numPads && ! have; ++i)
            for (auto& l : padData[(size_t) i]->layers)
                if (i != pad && kit::Hybrid::fromSource (l.source, ch)) { have = true; break; }
        const auto ps = kit::diceHybridPadSound (pad, r, have ? &ch : nullptr);
        applyHybridSound (pad, ps);
        edited();
        return pads[(size_t) pad].name + ": " + describePad (pad);
    }
    pads[(size_t) pad].name = padDefs[(size_t) pad].name;
    const auto piece = pads[(size_t) pad].piece;
    std::vector<const kit::Library::Entry*> pool;
    for (auto& e : kit::Library::entries()) if (e.piece == piece) pool.push_back (&e);
    if (! pool.empty())
    {
        setSamples (pad, { pool[(size_t) r.nextInt ((int) pool.size())]->file.getFullPathName() }, true);
        return pads[(size_t) pad].name + ": " + describePad (pad);
    }
    std::array<float, 5> c { r.nextFloat(), r.nextFloat(), r.nextFloat(), r.nextFloat(), r.nextFloat() * 0.6f };
    setSamples (pad, { kit::synthFor (c, piece, padDefs[(size_t) pad].tomPitch, r.nextInt (100000)).toSource() }, true);
    return pads[(size_t) pad].name + ": " + describePad (pad);
}

juce::String KitsmithProcessor::diceKit (int seed)
{
    // what the locks keep: whole sections of a pad, single layers, the master chain
    struct Kept { std::vector<kit::Layer> layers; int mode = 0; std::pair<float, float> x; juce::String name; std::array<float, numPadParams> params {}; juce::StringArray fx; };
    std::array<Kept, numPads> kept;
    for (int i = 0; i < numPads; ++i)
    {
        auto& k = kept[(size_t) i];
        k.layers = getLayers (i); k.mode = getLayerMode (i); k.x = getCrossovers (i); k.name = pads[(size_t) i].name;
        for (int p = 0; p < numPadParams; ++p) k.params[(size_t) p] = pads[(size_t) i].value (p);
        for (int s = 0; s < numPadFx; ++s) k.fx.add (padFxSet[(size_t) i][(size_t) s].toString());
    }
    juce::StringArray masterKept;
    for (auto& m : masterFxSet) masterKept.add (m.toString());
    auto result = diceKitRaw (seed);
    for (int i = 0; i < numPads; ++i)
    {
        if (locked[(size_t) i]) continue;
        auto& k = kept[(size_t) i];
        if (sectionLock[(size_t) i][SecLayers])
        {
            juce::ReferenceCountedObjectPtr<PadData> d = new PadData();
            d->layers = k.layers; d->mode = k.mode; d->xLo = k.x.first; d->xHi = k.x.second;
            swapPad (i, d);
            pads[(size_t) i].name = k.name;
        }
        else keepLockedLayers (i, k.layers);
        if (sectionLock[(size_t) i][SecSound])
            for (int p = 0; p < numPadParams; ++p) if (p != pOut) pads[(size_t) i].setValue (p, k.params[(size_t) p]);
        if (sectionLock[(size_t) i][SecPadFx])
            for (int s = 0; s < numPadFx; ++s) { padFxSet[(size_t) i][(size_t) s].fromString (k.fx[s]); prepareSlot (i, s); }
    }
    if (masterLocked)
        for (int s = 0; s < numMasterFx; ++s) { masterFxSet[(size_t) s].fromString (masterKept[s]); prepareSlot (-1, s); }
    edited();
    return result;
}

juce::String KitsmithProcessor::diceKitRaw (int seed)
{
    juce::Random r (seed >= 0 ? (juce::int64) seed : dice().nextInt64());
    // following the browser: a kit bred from the kits its filter lets through
    if (const auto pool = browserPool(); ! pool.empty())
    {
        const auto dk = kit::breedKit (pool, r, diceNudge);
        applyDesignedKit (dk, true);
        kitName = "Dice: " + dk.name;
        edited();
        return "A new kit from " + browserFilter.describe() + ": " + dk.blurb + ", through " + dk.masterChain + " (locked pads stay)";
    }
    if (diceStyle == Designed)
    {
        const auto dk = kit::diceDesignedKit (r);
        applyDesignedKit (dk, true);
        kitName = "Dice: " + dk.name;
        edited();
        return "A new designed kit: " + dk.name + ", through " + dk.masterChain + " (locked pads stay)";
    }
    if (diceStyle == Hybrid)
    {
        const auto hk = kit::diceHybridKit (r);
        std::vector<int> todo;
        for (int i = 0; i < numPads; ++i) if (! locked[(size_t) i]) todo.push_back (i);
        std::vector<kit::Sample::Ptr> rendered ((size_t) numPads);
        {
            juce::ThreadPool pool (juce::jlimit (1, 8, juce::SystemStats::getNumCpus()));
            for (int i : todo) for (auto& src : hk.pads[(size_t) i].sources()) pool.addJob ([src] { kit::loadSample (src); });
            while (pool.getNumJobs() > 0) juce::Thread::sleep (5);
        }
        juce::ignoreUnused (rendered);
        for (int i : todo) applyHybridSound (i, hk.pads[(size_t) i]);
        kitName = "Dice: " + hk.name;
        edited();
        return "A new hybrid kit: " + hk.name + " (locked pads stay)";
    }
    for (int i = 0; i < numPads; ++i) if (! locked[(size_t) i]) pads[(size_t) i].name = padDefs[(size_t) i].name;
    auto& lib = kit::Library::entries();
    using kit::Piece;
    std::map<Piece, std::vector<const kit::Library::Entry*>> byPiece;
    std::map<juce::String, std::set<int>> coverage;   // a folder (or the folder above it) -> the pieces under it
    for (auto& e : lib)
    {
        if (e.piece == Piece::Unknown) continue;
        byPiece[e.piece].push_back (&e);
        coverage[e.folder].insert ((int) e.piece);
        coverage[juce::File (e.folder).getParentDirectory().getFullPathName()].insert ((int) e.piece);
    }
    if (byPiece.empty())
    {
        // no samples yet: sixteen fresh synthesised drums that share one character
        const auto names = kit::factoryKits();
        const auto base = names[r.nextInt (names.size())];
        auto c = kit::kitCharacter (base);
        for (auto& v : c) v = juce::jlimit (0.0f, 1.0f, v + (r.nextFloat() * 2.0f - 1.0f) * 0.2f);
        for (int i = 0; i < numPads; ++i)
            if (! locked[(size_t) i])
                setSamples (i, { kit::synthFor (c, pads[(size_t) i].piece, padDefs[(size_t) i].tomPitch, r.nextInt (100000), &r, 0.12f).toSource() }, true);
        kitName = "Dice: " + base + "-ish";
        edited();
        return "A fresh synthesised kit (" + base + "-ish). Add sample folders in Settings for the dice to pick from your own drums.";
    }
    // a home folder: one whose samples cover many pieces is a kit, so most pads come from it
    juce::String home;
    {
        double total = 0;
        for (auto& [f, s] : coverage) total += (double) (s.size() * s.size());
        double pick = r.nextDouble() * total;
        for (auto& [f, s] : coverage) { pick -= (double) (s.size() * s.size()); if (pick <= 0) { home = f; break; } }
    }
    auto inHome = [&] (const kit::Library::Entry* e) { return e->folder == home || e->folder.startsWith (home + juce::File::getSeparatorString()); };
    auto fallback = [] (Piece p)
    {
        switch (p) { case Piece::HatPedal: return Piece::HatClosed; case Piece::China: case Piece::Splash: return Piece::Crash; case Piece::Bell: return Piece::Ride;
                     case Piece::Cowbell: case Piece::Tamb: case Piece::Shaker: return Piece::Perc; case Piece::Stick: return Piece::Snare; default: return Piece::Unknown; }
    };
    int fromSamples = 0;
    const kit::Library::Entry* tomPick = nullptr;
    for (int i = 0; i < numPads; ++i)
    {
        if (locked[(size_t) i]) continue;
        auto piece = pads[(size_t) i].piece;
        auto* all = byPiece.count (piece) ? &byPiece[piece] : nullptr;
        if (all == nullptr && fallback (piece) != Piece::Unknown && byPiece.count (fallback (piece))) all = &byPiece[fallback (piece)];
        if (all == nullptr || all->empty())
        {
            std::array<float, 5> c { 0.5f, 0.5f, 0.55f, 0.45f, 0.15f };
            setSamples (i, { kit::synthFor (c, piece, padDefs[(size_t) i].tomPitch, r.nextInt (100000), &r, 0.2f).toSource() }, true);
            continue;
        }
        std::vector<const kit::Library::Entry*> local;
        for (auto* e : *all) if (inHome (e)) local.push_back (e);
        auto& pool = (! local.empty() && r.nextFloat() < 0.85f) ? local : *all;
        const kit::Library::Entry* e = pool[(size_t) r.nextInt ((int) pool.size())];
        if (piece == Piece::Tom)
        {
            // toms: three from one set if there are three, else one tom tuned down across the pads
            if (tomPick == nullptr) tomPick = e;
            std::vector<const kit::Library::Entry*> set;
            for (auto* t : *all) if (t->folder == tomPick->folder) set.push_back (t);
            std::sort (set.begin(), set.end(), [] (auto* a, auto* b) { return a->file.getFileName().compareNatural (b->file.getFileName()) < 0; });
            const int which = i == 7 ? 0 : i == 8 ? 1 : 2;
            if (set.size() >= 3) setSamples (i, { set[(size_t) (which * ((int) set.size() - 1) / 2)]->file.getFullPathName() }, true);
            else
            {
                setSamples (i, { tomPick->file.getFullPathName() }, true);
                auto l = getLayers (i);
                if (! l.empty()) { l[0].tune = which == 0 ? 0.0f : which == 1 ? -4.0f : -9.0f; setLayer (i, 0, l[0]); }
            }
            ++fromSamples;
            continue;
        }
        // its numbered siblings ("Snare 1..4") become round-robins: no machine-gun rolls
        juce::StringArray files;
        const auto stem = stripDigits (e->file.getFileNameWithoutExtension());
        for (auto* s : *all)
            if (s->folder == e->folder && stripDigits (s->file.getFileNameWithoutExtension()) == stem) files.add (s->file.getFullPathName());
        if (files.size() < 2 || files.size() > 8 || stem.isEmpty()) files = juce::StringArray { e->file.getFullPathName() };
        files.sortNatural();
        setSamples (i, files, true);
        if (files.size() > 1) setLayerMode (i, RoundRobin);
        ++fromSamples;
    }
    kitName = "Dice: " + juce::File (home).getFileName();
    edited();
    return "A new kit, mostly from \"" + juce::File (home).getFileName() + "\" (" + juce::String (fromSamples) + " pads from your samples).";
}

void KitsmithProcessor::diceSettings (int pad, float amount, int seed)
{
    juce::Random r (seed >= 0 ? (juce::int64) seed : dice().nextInt64());
    amount = juce::jlimit (0.0f, 1.0f, amount);
    auto bi = [&] { return r.nextFloat() * 2.0f - 1.0f; };
    for (int i = 0; i < numPads; ++i)
    {
        if ((pad >= 0 && i != pad) || (pad < 0 && locked[(size_t) i])) continue;
        auto& p = pads[(size_t) i];
        const bool centre = p.piece == kit::Piece::Kick || p.piece == kit::Piece::Snare;
        p.setValue (pTune, juce::jlimit (-12.0f, 12.0f, p.value (pTune) * (1.0f - amount) + bi() * 5.0f * amount));
        p.setValue (pDecay, juce::jlimit (25.0f, 100.0f, p.value (pDecay) * (1.0f - amount) + (45.0f + 55.0f * r.nextFloat()) * amount));
        if (! centre) p.setValue (pPan, juce::jlimit (-0.8f, 0.8f, p.value (pPan) + bi() * 0.3f * amount));
        p.setValue (pLow, juce::jlimit (-9.0f, 9.0f, p.value (pLow) * (1.0f - amount) + bi() * 5.0f * amount));
        p.setValue (pMid, juce::jlimit (-9.0f, 9.0f, p.value (pMid) * (1.0f - amount) + bi() * 5.0f * amount));
        p.setValue (pHigh, juce::jlimit (-9.0f, 9.0f, p.value (pHigh) * (1.0f - amount) + bi() * 5.0f * amount));
        p.setValue (pMidHz, 300.0f * std::pow (15.0f, r.nextFloat()));
        p.setValue (pDrive, juce::jlimit (0.0f, 0.8f, p.value (pDrive) * (1.0f - amount) + r.nextFloat() * r.nextFloat() * 0.7f * amount));
        if (r.nextFloat() < amount * 0.35f)
        {
            const bool bright = p.piece != kit::Piece::Kick && p.piece != kit::Piece::Tom && r.nextBool();
            p.setValue (pFilter, bright ? 2.0f : 1.0f);
            p.setValue (pCutoff, bright ? 150.0f * std::pow (10.0f, r.nextFloat()) : 1800.0f * std::pow (8.0f, r.nextFloat()));
            p.setValue (pReso, r.nextFloat() * 0.5f);
        }
        else if (amount > 0.6f) p.setValue (pFilter, 0.0f);
    }
    edited();
}

void KitsmithProcessor::setMultiOut (bool on)
{
    for (int i = 0; i < numPads; ++i) pads[(size_t) i].setValue (pOut, on ? (float) padDefs[(size_t) i].outGroup : 0.0f);
    edited();
    if (onMultiOut()) onMultiOut() (*this, on);
}

bool KitsmithProcessor::isMultiOut() const
{
    for (auto& p : pads) if (p.value (pOut) > 0.5f) return true;
    return false;
}

//==============================================================================
void KitsmithProcessor::prepareToPlay (double sampleRate, int maxBlock)
{
    sr = sampleRate;
    padBuf.setSize (2, juce::jmax (32, maxBlock));
    partBuf.setSize (7, juce::jmax (32, maxBlock));
    {
        const juce::SpinLock::ScopedLockType sl (stateLock);
        for (auto& p : padUnits) for (auto& u : p) u.prepare (sr);
        for (auto& p : masterUnits) for (auto& u : p) u.prepare (sr);
    }
    {
        const juce::SpinLock::ScopedLockType sl (stateLock);
        for (auto& d : padData) { for (auto& l : d->layers) l.ready = false; readyLive (*d); }
    }
    for (int i = 0; i < numPads; ++i) for (int k = 0; k < numPadFx; ++k) prepareSlot (i, k);
    for (int k = 0; k < numMasterFx; ++k) prepareSlot (-1, k);
    reset();
}

void KitsmithProcessor::reset()
{
    const juce::SpinLock::ScopedLockType sl (stateLock);
    for (auto& v : voices) v.active = false;
    for (auto& f : fx->pads) f.clear();
    masterFxState->clear();
    for (auto& p : padUnits) for (auto& u : p) u.reset();
    for (auto& p : masterUnits) for (auto& u : p) u.reset();
    previewPos = -1.0;
}

void KitsmithProcessor::trigger (int pad, float velocity, int note)
{
    auto& p = pads[(size_t) pad];
    auto& d = *padData[(size_t) pad];
    if (d.layers.empty()) return;
    const int choke = juce::roundToInt (p.value (pChoke));
    if (choke > 0)
        for (auto& v : voices)
            if (v.active && juce::roundToInt (pads[(size_t) v.pad].value (pChoke)) == choke) v.fadeStep = 1.0f / (float) (0.004 * sr);
    if (choke > 0)
        for (int i = 0; i < numPads; ++i)
            if (i != pad && juce::roundToInt (pads[(size_t) i].value (pChoke)) == choke) for (auto& l : padData[(size_t) i]->layers) if (l.live != nullptr) l.live->choke();
    const int vel = juce::jlimit (1, 127, juce::roundToInt (velocity * 127.0f));
    std::array<int, 16> match {};
    int numMatch = 0;
    bool anySolo = false;
    for (auto& l : d.layers) anySolo = anySolo || l.solo;
    for (int i = 0; i < (int) d.layers.size() && numMatch < 16; ++i)
    {
        const auto& l = d.layers[(size_t) i];
        if (! l.ok() || l.muted || (anySolo && ! l.solo)) continue;
        if (vel >= l.velLo && vel <= l.velHi) match[(size_t) numMatch++] = i;
    }
    if (numMatch == 0) return;
    int first = 0, count = numMatch;
    if (d.mode == RoundRobin) { first = dsp[(size_t) pad].rr++ % numMatch; count = 1; }
    else if (d.mode == Random) { first = rng.nextInt (numMatch); count = 1; }
    const float sens = p.value (pVelSens);
    const float level = (1.0f - sens) + sens * std::pow (juce::jlimit (0.0f, 1.0f, velocity), 1.6f);
    const float padTune = p.value (pTune) + tune->get();
    const float attackMs = p.value (pAttack);
    const float len = juce::jlimit (0.02f, 1.0f, p.value (pDecay) * 0.01f * decay->get());
    const float holdMs = p.value (pHold), decMs = p.value (pDec), sus = p.value (pSus) * 0.01f, relMs = p.value (pRel);
    const bool gate = p.value (pGate) > 0.5f;
    for (auto& u : padUnits[(size_t) pad]) u.hit();
    const float gLo = std::tan (juce::MathConstants<float>::pi * juce::jlimit (20.0f, (float) sr * 0.45f, d.xLo) / (float) sr);
    const float gHi = std::tan (juce::MathConstants<float>::pi * juce::jlimit (20.0f, (float) sr * 0.45f, d.xHi) / (float) sr);
    for (int k = 0; k < count; ++k)
    {
        const int li = match[(size_t) (first + k)];
        auto& l = d.layers[(size_t) li];
        const float hum = human->get() * 0.01f;
        if (l.live != nullptr)
        {
            auto& sp = dsp[(size_t) pad].split[(size_t) juce::jmin (li, 15)];
            sp = {};
            if (d.mode == Bands && d.layers.size() > 1) { sp.band = d.layers.size() == 2 ? (li == 0 ? 1 : 3) : juce::jmin (3, li + 1); sp.gLo = gLo; sp.gHi = d.layers.size() == 2 ? gLo : gHi; }
            l.live->strike ({ juce::jlimit (0.0f, 1.0f, velocity), padTune + l.tune, juce::jlimit (0.02f, 3.0f, p.value (pDecay) * 0.01f * decay->get()), attackMs, hum, sens / 0.8f, gate, relMs }, rng);
            continue;
        }
        // a free voice, else the oldest
        Voice* v = nullptr;
        for (auto& c : voices) if (! c.active) { v = &c; break; }
        if (v == nullptr) { v = &voices[0]; for (auto& c : voices) if (c.age > v->age) v = &c; }
        *v = Voice();
        v->sample = l.sample.get();
        v->pad = pad;
        v->note = note;
        v->gated = gate;
        // a band-split pad: the first layer is its lows, the second its mids, the rest its highs (two layers: lows and highs)
        if (d.mode == Bands && d.layers.size() > 1)
        {
            v->split.band = d.layers.size() == 2 ? (li == 0 ? 1 : 3) : juce::jmin (3, li + 1);
            v->split.gLo = gLo;
            v->split.gHi = d.layers.size() == 2 ? gLo : gHi;
        }
        const int sn = l.sample->audio.getNumSamples();
        v->reverse = l.reverse;
        const double startAt = (double) sn * juce::jlimit (0.0, 0.95, (double) l.start);
        v->pos = l.reverse ? (double) (sn - 2) - startAt : startAt;
        v->end = l.reverse ? 0.0 : (double) (sn - 1);
        v->step = l.sample->rate / sr * std::pow (2.0, (double) (padTune + l.tune) / 12.0);
        // Twist: the hit dives as it rings (up to about seven semitones over two seconds)
        const float tw = twist->get() * 0.01f;
        v->stepMul = tw > 0.001f ? std::pow (0.667, (double) tw / (2.0 * sr)) : 1.0;
        if (hum > 0.0f) v->step *= std::exp2 ((rng.nextFloat() - 0.5f) * 0.6f * hum / 12.0f);
        const float g = level * juce::Decibels::decibelsToGain (l.gainDb + (rng.nextFloat() - 0.5f) * 4.0f * hum);
        v->gainL = g * juce::jmin (1.0f, 1.0f - l.pan);
        v->gainR = g * juce::jmin (1.0f, 1.0f + l.pan);
        // the envelope
        v->env = attackMs < 0.5f ? 1.0f : 0.0f;
        v->attackStep = attackMs < 0.5f ? 0.0f : 1.0f / (float) (attackMs * 0.001 * sr);
        v->stage = attackMs < 0.5f ? 1 : 0;
        v->holdLeft = holdMs >= holdFull - 0.5f ? -1.0f : (float) (holdMs * 0.001 * sr);
        v->decCoef = (float) std::exp (-4.6 / (juce::jmax (1.0f, decMs) * 0.001 * sr));
        v->sus = sus;
        v->relCoef = (float) std::exp (-6.9 / (juce::jmax (1.0f, relMs) * 0.001 * sr));
        // the Length: the release starts where it ends (a one-shot's note-off)
        v->holdSamples = len < 0.995f ? (juce::int64) ((double) (sn - startAt) / v->step * (double) len) : -1;
        v->active = true;
    }
}

void KitsmithProcessor::setPattern (const kit::Pattern& next)
{
    pattern = next; const juce::SpinLock::ScopedLockType sl (stateLock);
    playing.take (next);
}
void KitsmithProcessor::Playing::take (const kit::Pattern& next)
{
    beats = next.beats(); step = next.stepBeats(); tempo = next.tempo; withSong = next.withSong; n = 0;
    for (auto& h : next.hits) if (h.step < next.steps && n < (int) hits.size()) hits[(size_t) n++] = { next.beatOf (h), h.pad, h.vel };
}
void KitsmithProcessor::tryOut()
{
    auto p = pattern; if (p.isEmpty()) { juce::Random r (kitName.hashCode()); auto words = browserFilter.tags; if (const int i = kit::findKitInfo (kitName); words.isEmpty() && i >= 0) words = kit::kitLibrary()[(size_t) i].allTags(); p = kit::roll (p, r, 0.5f, words); }
    { const juce::SpinLock::ScopedLockType sl (stateLock); trying.take (p); } tryStart = true;
}
void KitsmithProcessor::editPattern (const std::function<void (kit::Pattern&)>& fn) { auto p = pattern; fn (p); setPattern (p); edited(); }
void KitsmithProcessor::playPattern (bool on) { if (on) patternRestart = true; patternOn = on; }

const juce::MidiBuffer& KitsmithProcessor::patternInto (const juce::MidiBuffer& midi, int n, bool songPlays, double songAt)
{
    const double perSample = bpm / 60.0 / sr; const bool here = patternOn.load(), withSong = playing.withSong && songPlays;
    if (patternRestart.exchange (false)) patternAt = 0.0;
    if (tryStart.exchange (false) && ! here && ! songPlays) { patternAt = 0.0; tryLeft = juce::jmin (8.0, trying.beats); }
    if (here || withSong) tryLeft = 0;
    const bool once = tryLeft > 0; const auto& what = once ? trying : playing;
    if (! here && ! withSong && ! once) { patternStep = -1.0f; bool any = false; for (int g : letGoIn) any = any || g > 0; if (! any) return midi; }
    patternMidi.clear();
    // (with the song it is wherever the song is)
    const double p0 = withSong ? songAt : patternAt, p1 = p0 + n * perSample, len = what.beats;
    for (int i = 0; i < numPads; ++i) if (auto& g = letGoIn[(size_t) i]; g > 0) { if (g <= n) { patternMidi.addEvent (juce::MidiMessage::noteOff (10, pads[(size_t) i].note), juce::jlimit (0, n - 1, g - 1)); g = 0; } else g -= n; }
    if ((here || withSong || once) && len > 0)
    {
        for (int i = 0; i < what.n; ++i)
        {
            const auto& h = what.hits[(size_t) i]; double t = h.at + std::ceil ((p0 - h.at) / len - 1.0e-9) * len; if (t < p0) t += len;
            for (; t < p1; t += len) { if (once && t >= juce::jmin (8.0, len) - 1.0e-6) break; const int at = juce::jlimit (0, n - 1, (int) ((t - p0) / perSample)); patternMidi.addEvent (juce::MidiMessage::noteOn (10, pads[(size_t) h.pad].note, h.vel), at); letGoIn[(size_t) h.pad] = at + juce::jmax (n, (int) (what.step * 0.85 / perSample)); }
        }
        double w = std::fmod (p0, len); if (w < 0) w += len; patternStep = once ? -1.0f : (float) (w / what.step);
    }
    if (once) tryLeft -= n * perSample;
    if (! withSong) patternAt = std::fmod (p1, juce::jmax (0.01, len));
    patternMidi.addEvents (midi, 0, n, 0); return patternMidi;
}

void KitsmithProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    bool anyPadSolo = false;
    for (auto& ps : padSolo) anyPadSolo = anyPadSolo || ps.load();
    buffer.clear();
    const int n = buffer.getNumSamples();
    const juce::SpinLock::ScopedTryLockType sl (stateLock);
    if (! sl.isLocked()) return;   // samples are being swapped: one silent block
    if (padBuf.getNumSamples() < n) padBuf.setSize (2, n, false, false, true);
    bool songPlays = false, songTempo = false; double songAt = 0;
    if (auto* ph = getPlayHead())
        if (const auto pos = ph->getPosition())
        {
            if (const auto b = pos->getBpm()) { bpm = *b; songTempo = true; }
            songPlays = pos->getIsPlaying(); if (const auto q = pos->getPpqPosition()) songAt = *q; else songPlays = false;
        }
    hasSongTempo = songTempo; if (! songTempo) bpm = tryLeft > 0 ? trying.tempo : playing.tempo;
    const auto& events = patternInto (midi, n, songPlays, songAt);
    auto& padFx = fx->pads;
    const float master = juce::Decibels::decibelsToGain (volume->get()) * 0.8f;
    const int outPairs = buffer.getNumChannels() / 2;

    // what other tracks are listening to, drum by drum
    static const int partOf[numPads] { 1, 2, 2, 2, 3, 3, 3, 4, 4, 4, 5, 5, 5, 5, 5, 6 };
    bool wanted[7] {}; bool anyWanted = false;
    for (int k = 1; k < 7; ++k) { wanted[k] = heard (k); anyWanted = anyWanted || wanted[k]; }
    if (anyWanted) { if (partBuf.getNumSamples() < n) partBuf.setSize (7, n, false, false, true); for (int k = 1; k < 7; ++k) if (wanted[k]) partBuf.clear (k, 0, n); }

    auto render = [&] (int from, int to)
    {
        const int len = to - from;
        if (len <= 0) return;
        for (int pi = 0; pi < numPads; ++pi)
        {
            bool any = false;
            for (auto& v : voices) if (v.active && v.pad == pi) { any = true; break; }
            for (auto& l : padData[(size_t) pi]->layers) any = any || (l.live != nullptr && l.live->sounding());
            auto& units = padUnits[(size_t) pi];
            bool ringing = false;
            for (int k = 0; k < numPadFx; ++k) if (padFxSet[(size_t) pi][(size_t) k].type.load (std::memory_order_relaxed) != kit::Fx::Off && units[(size_t) k].ringing()) ringing = true;
            auto& f = padFx[(size_t) pi];
            if (! any && ! ringing) { if (dsp[(size_t) pi].wasActive) { f.clear(); dsp[(size_t) pi].wasActive = false; } continue; }
            dsp[(size_t) pi].wasActive = true;
            auto* L = padBuf.getWritePointer (0);
            auto* R = padBuf.getWritePointer (1);
            juce::FloatVectorOperations::clear (L, len);
            juce::FloatVectorOperations::clear (R, len);
            for (auto& v : voices)
            {
                if (! v.active || v.pad != pi) continue;
                const auto& a = v.sample->audio;
                const int sn = a.getNumSamples();
                const float* s0 = a.getReadPointer (0);
                const float* s1 = a.getNumChannels() > 1 ? a.getReadPointer (1) : s0;
                for (int i = 0; i < len; ++i)
                {
                    const int ip = (int) v.pos;
                    if (v.reverse ? ip <= 0 : ip >= sn - 1) { v.active = false; break; }
                    const float fr = (float) (v.pos - (double) ip);
                    // the envelope: attack, hold, decay to sustain, release
                    switch (v.stage)
                    {
                        case 0: v.env += v.attackStep; if (v.env >= 1.0f) { v.env = 1.0f; v.stage = 1; } break;
                        case 1: if (v.holdLeft >= 0.0f) { v.holdLeft -= 1.0f; if (v.holdLeft <= 0.0f) v.stage = 2; } break;
                        case 2: v.env = v.sus + (v.env - v.sus) * v.decCoef; if (std::abs (v.env - v.sus) < 1.0e-4f) { v.env = v.sus; v.stage = 3; } break;
                        case 4: v.env *= v.relCoef; break;
                        default: break;
                    }
                    if (v.holdSamples >= 0 && v.age >= v.holdSamples && v.stage < 4) v.stage = 4;
                    if (v.fadeStep > 0.0f) v.fade -= v.fadeStep * juce::jmax (0.05f, v.fade);
                    const float e = v.env * v.fade;
                    float xl = s0[ip] + (s0[ip + 1] - s0[ip]) * fr, xr = s1[ip] + (s1[ip + 1] - s1[ip]) * fr;
                    if (v.split.band != 0) { xl = v.split.process (xl, 0); xr = v.split.process (xr, 1); }
                    L[i] += xl * v.gainL * e;
                    R[i] += xr * v.gainR * e;
                    v.pos += v.reverse ? -v.step : v.step;
                    v.step *= v.stepMul;
                    ++v.age;
                    if (v.fade < 1.0e-4f || (v.stage >= 2 && v.env < 1.0e-4f)) { v.active = false; break; }
                }
            }
            for (int li = 0; li < (int) padData[(size_t) pi]->layers.size(); ++li)
            {
                auto& l = padData[(size_t) pi]->layers[(size_t) li];
                if (l.live == nullptr || ! l.live->sounding()) continue;
                auto& sp = dsp[(size_t) pi].split[(size_t) juce::jmin (li, 15)];
                const float g = juce::Decibels::decibelsToGain (l.gainDb), gl = g * juce::jmin (1.0f, 1.0f - l.pan), gr = g * juce::jmin (1.0f, 1.0f + l.pan);
                for (int at = 0; at < len; at += kit::Live::maxChunk)
                {
                    const int m = juce::jmin (kit::Live::maxChunk, len - at);
                    float a[kit::Live::maxChunk] {}, b[kit::Live::maxChunk] {};
                    l.live->render (a, b, m, buses[(size_t) pi], bpm);
                    for (int i = 0; i < m; ++i) { if (sp.band != 0) { a[i] = sp.process (a[i], 0); b[i] = sp.process (b[i], 1); } L[at + i] += a[i] * gl; R[at + i] += b[i] * gr; }
                }
            }
            auto& p = pads[(size_t) pi];
            const float drv = p.value (pDrive);
            if (drv > 0.001f)
            {
                // up to 1 a tanh saturator; past it, 40 dB more into a lopsided clip (a kick turns into a square
                // wave with a click on it)
                const float d1 = juce::jmin (drv, 1.0f), over = juce::jmax (0.0f, drv - 1.0f);
                const float g = (1.0f + 9.0f * d1 * d1) * std::pow (10.0f, over * 2.0f), norm = 1.0f / std::tanh (g * 0.7f);
                const float bias = 0.25f * over;
                auto shape = [&] (float x) { return (std::tanh (x * g + bias) - std::tanh (bias)) * norm * 0.7f; };
                for (int i = 0; i < len; ++i) { L[i] = shape (L[i]); R[i] = shape (R[i]); }
            }
            const int ftype = juce::roundToInt (p.value (pFilter));
            if (ftype > 0)
            {
                const float g = std::tan (juce::MathConstants<float>::pi * juce::jlimit (20.0f, (float) sr * 0.45f, p.value (pCutoff)) / (float) sr);
                const float k = 1.0f / (0.707f + p.value (pReso) * 9.0f);
                const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
                for (int c = 0; c < 2; ++c)
                {
                    auto* x = c == 0 ? L : R;
                    float ic1 = f.ic1[c], ic2 = f.ic2[c];
                    for (int i = 0; i < len; ++i)
                    {
                        const float v3 = x[i] - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
                        ic1 = 2.0f * v1 - ic1; ic2 = 2.0f * v2 - ic2;
                        x[i] = ftype == 1 ? v2 : ftype == 2 ? x[i] - k * v1 - v2 : v1;
                    }
                    f.ic1[c] = ic1; f.ic2[c] = ic2;
                }
            }
            const float lo = p.value (pLow), mi = p.value (pMid), mh = p.value (pMidHz), hi = p.value (pHigh);
            if (lo != f.lowDb) { f.lowDb = lo; f.low.shelf (sr, 110.0, lo, false); }
            if (mi != f.midDb || mh != f.midHz) { f.midDb = mi; f.midHz = mh; f.mid.peak (sr, mh, mi, 0.9); }
            if (hi != f.highDb) { f.highDb = hi; f.high.shelf (sr, 7500.0, hi, true); }
            for (int c = 0; c < 2; ++c)
            {
                auto* x = c == 0 ? L : R;
                if (std::abs (lo) > 0.05f) for (int i = 0; i < len; ++i) x[i] = f.sl[c].run (f.low, x[i]);
                if (std::abs (mi) > 0.05f) for (int i = 0; i < len; ++i) x[i] = f.sm[c].run (f.mid, x[i]);
                if (std::abs (hi) > 0.05f) for (int i = 0; i < len; ++i) x[i] = f.sh[c].run (f.high, x[i]);
            }
            // the pad's effects
            for (int k = 0; k < numPadFx; ++k) units[(size_t) k].process (padFxSet[(size_t) pi][(size_t) k], L, R, len, bpm);
            const float pan = p.value (pPan);
            const float g = (p.value (pMute) > 0.5f || (anyPadSolo && ! padSolo[(size_t) pi].load())) ? 0.0f : juce::Decibels::decibelsToGain (p.value (pVol), -59.0f) * master;
            const float gl = g * juce::jmin (1.0f, 1.0f - pan), gr = g * juce::jmin (1.0f, 1.0f + pan);
            int pair = juce::roundToInt (p.value (pOut));
            if (pair >= outPairs) pair = 0;
            buffer.addFrom (pair * 2, from, L, len, gl);
            if (buffer.getNumChannels() > pair * 2 + 1) buffer.addFrom (pair * 2 + 1, from, R, len, gr);
            else buffer.addFrom (pair * 2, from, R, len, gr);
            if (wanted[partOf[pi]]) { partBuf.addFrom (partOf[pi], from, L, len, gl * 0.5f); partBuf.addFrom (partOf[pi], from, R, len, gr * 0.5f); }
            padPeak[(size_t) pi] = juce::jmax (padPeak[(size_t) pi].load(), juce::jmax (padBuf.getMagnitude (0, 0, len) * gl, padBuf.getMagnitude (1, 0, len) * gr));
        }
    };

    if (const int a = auditionNote.exchange (-1); a >= 0)
        if (const int pi = padForNote (a); pi >= 0) { trigger (pi, auditionVel.load(), -1); masterFxState->hit = true; }
    int done = 0;
    for (const auto meta : events)
    {
        const auto m = meta.getMessage();
        if (m.isAllSoundOff()) { for (auto& v : voices) v.active = false; for (auto& d : padData) for (auto& l : d->layers) if (l.live != nullptr) l.live->choke(); continue; }
        if (m.isAllNotesOff()) { for (auto& v : voices) if (v.gated && v.stage < 4) v.stage = 4; for (auto& d : padData) for (auto& l : d->layers) if (l.live != nullptr) l.live->letGo(); continue; }
        if (! m.isNoteOn() && ! m.isNoteOff()) continue;
        const int at = juce::jlimit (done, n, meta.samplePosition);
        render (done, at);
        done = at;
        if (m.isNoteOff())
        {
            for (auto& v : voices) if (v.active && v.gated && v.note == m.getNoteNumber() && v.stage < 4) v.stage = 4;
            if (const int pi = padForNote (m.getNoteNumber()); pi >= 0 && pads[(size_t) pi].value (pGate) > 0.5f) for (auto& l : padData[(size_t) pi]->layers) if (l.live != nullptr) l.live->letGo();
            continue;
        }
        if (const int pi = padForNote (m.getNoteNumber()); pi >= 0) { trigger (pi, m.getFloatVelocity(), m.getNoteNumber()); masterFxState->hit = true; }
    }
    render (done, n);

    // the kit's Twist and Punish, on every output
    const float tw = twist->get() * 0.01f, pu = punish->get() * 0.01f;
    const bool newHit = masterFxState->hit.exchange (false);
    if (tw > 0.001f || pu > 0.001f)
    {
        for (int pr = 0; pr < juce::jmin (8, buffer.getNumChannels() / 2); ++pr)
        {
            auto& st = masterFxState->pairs[(size_t) pr];
            auto* L = buffer.getWritePointer (pr * 2);
            auto* R = buffer.getWritePointer (pr * 2 + 1);
            if (newHit) st.sweep = 1.0f;
            const float sweepFall = std::exp (-1.0f / (float) (0.45 * sr));
            const float att = std::exp (-1.0f / (float) (0.001 * sr)), rel = std::exp (-1.0f / (float) (0.12 * sr));
            const float k = 1.0f / (0.707f + 4.5f * tw);
            for (int i = 0; i < n; ++i)
            {
                float l = L[i], r = R[i];
                if (tw > 0.001f)
                {
                    // the filter: thrown open by each hit, it falls back towards a low growl
                    const float fc = 250.0f * std::pow (60.0f, st.sweep);
                    st.sweep *= sweepFall;
                    const float g = std::tan (juce::MathConstants<float>::pi * juce::jmin (fc, (float) sr * 0.45f) / (float) sr);
                    const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
                    float* io[2] { &l, &r };
                    for (int c = 0; c < 2; ++c)
                    {
                        const float x = *io[c];
                        const float v3 = x - st.ic2[c], v1 = a1 * st.ic1[c] + a2 * v3, v2 = st.ic2[c] + a2 * st.ic1[c] + a3 * v3;
                        st.ic1[c] = 2.0f * v1 - st.ic1[c]; st.ic2[c] = 2.0f * v2 - st.ic2[c];
                        *io[c] = x + (v2 - x) * tw;
                    }
                }
                if (pu > 0.001f)
                {
                    // the crushed copy: a fast, hard compressor and a saturator, added back underneath
                    const float lvl = juce::jmax (std::abs (l), std::abs (r));
                    st.env = lvl > st.env ? lvl + att * (st.env - lvl) : lvl + rel * (st.env - lvl);
                    const float thr = 0.1f;
                    const float target = st.env > thr ? std::pow (thr / st.env, 0.75f) : 1.0f;
                    st.gr = target;
                    const float drive = 1.5f + 5.0f * pu;
                    const float cl = std::tanh (l * st.gr * drive * 2.0f) * 0.35f, cr = std::tanh (r * st.gr * drive * 2.0f) * 0.35f;
                    l += cl * pu * 0.7f;
                    r += cr * pu * 0.7f;
                }
                L[i] = l; R[i] = r;
            }
        }
    }

    // the master effects, on every output pair in use
    for (int pr = 0; pr < juce::jmin (8, buffer.getNumChannels() / 2); ++pr)
    {
        auto* L = buffer.getWritePointer (pr * 2);
        auto* R = buffer.getWritePointer (pr * 2 + 1);
        for (int k = 0; k < numMasterFx; ++k)
        {
            auto& u = masterUnits[(size_t) pr][(size_t) k];
            if (newHit) u.hit();
            u.process (masterFxSet[(size_t) k], L, R, n, bpm);
        }
    }

    for (int k = 1; k < 7; ++k) if (wanted[k]) publish (k, partBuf.getReadPointer (k), partBuf.getReadPointer (k), n);
    if (heard (0) && buffer.getNumChannels() >= 2)
    {
        if (partBuf.getNumSamples() < n) partBuf.setSize (7, n, false, false, true);
        partBuf.clear (0, 0, n);
        for (int c = 0; c < buffer.getNumChannels(); ++c) partBuf.addFrom (0, 0, buffer, c, 0, n, 0.5f);
        publish (0, partBuf.getReadPointer (0), partBuf.getReadPointer (0), n);
    }

    // a sample being auditioned (the browser, the sample chooser): straight out, untouched
    if (previewStart.exchange (false)) previewPos = 0.0;
    if (previewPos >= 0.0 && previewSample != nullptr && buffer.getNumChannels() >= 2)
    {
        const auto& a = previewSample->audio;
        const double step = previewSample->rate / sr;
        const float* s0 = a.getReadPointer (0);
        const float* s1 = a.getNumChannels() > 1 ? a.getReadPointer (1) : s0;
        auto* L = buffer.getWritePointer (0);
        auto* R = buffer.getWritePointer (1);
        for (int i = 0; i < n; ++i)
        {
            const int ip = (int) previewPos;
            if (ip >= a.getNumSamples() - 1) { previewPos = -1.0; break; }
            const float fr = (float) (previewPos - ip);
            L[i] += (s0[ip] + (s0[ip + 1] - s0[ip]) * fr) * 0.8f;
            R[i] += (s1[ip] + (s1[ip + 1] - s1[ip]) * fr) * 0.8f;
            previewPos += step;
        }
    }
}

//==============================================================================
juce::String KitsmithProcessor::outputName (int out) const
{
    juce::StringArray names;
    for (int i = 0; i < numPads; ++i)
        if (juce::roundToInt (pads[(size_t) i].value (pOut)) == out) names.addIfNotAlreadyThere (pads[(size_t) i].name);
    if (names.isEmpty()) return {};
    if (names.size() == 1) return names[0];
    const auto joined = names.joinIntoString (" / ");
    if (joined.length() <= 28) return joined;
    return names[0] + " +" + juce::String (names.size() - 1);
}

void KitsmithProcessor::prepareSlot (int pad, int slot)
{
    const auto t = (kit::Fx::Type) (pad < 0 ? masterFx (slot) : padFx (pad, slot)).type.load();
    const juce::SpinLock::ScopedLockType sl (stateLock);
    if (pad < 0) for (auto& p : masterUnits) p[(size_t) slot].prepareFor (t);
    else padUnits[(size_t) pad][(size_t) slot].prepareFor (t);
}

void KitsmithProcessor::setFxType (int pad, int slot, kit::Fx::Type t)
{
    auto& set = pad < 0 ? masterFx (slot) : padFx (pad, slot);
    set.set (t, true);
    set.on = true;
    prepareSlot (pad, slot);
    edited();
}

void KitsmithProcessor::setFxKnob (int pad, int slot, int knob, float value)
{
    auto& set = pad < 0 ? masterFx (slot) : padFx (pad, slot);
    if (knob < 0) { set.mix = juce::jlimit (0.0f, 1.0f, value); return; }
    const auto& k = kit::Fx::knobs ((kit::Fx::Type) set.type.load())[(size_t) juce::jlimit (0, kit::Fx::numKnobs - 1, knob)];
    set.knob[(size_t) juce::jlimit (0, kit::Fx::numKnobs - 1, knob)] = juce::jlimit (k.min, k.max, value);
}

void KitsmithProcessor::diceFx (int pad, int slot, float amount, int seed)
{
    juce::Random r (seed >= 0 ? (juce::int64) seed : dice().nextInt64());
    using F = kit::Fx;
    // what suits a pad, and what suits the master (weighted by repeats)
    static const std::vector<F::Type> padKinds { F::Drive, F::Drive, F::Crush, F::Filter, F::Filter, F::Comp, F::Transient, F::Transient, F::EQ,
                                                 F::Punish, F::Resonator, F::Tape, F::Delay, F::Reverb, F::Reverb, F::Chorus, F::Width };
    static const std::vector<F::Type> masterKinds { F::Tape, F::Tape, F::Comp, F::Comp, F::Punish, F::Drive, F::EQ, F::Transient, F::Reverb, F::Reverb,
                                                    F::Clipper, F::Width, F::Crush, F::Filter, F::Delay };
    const int count = pad < 0 ? numMasterFx : numPadFx;
    for (int k = 0; k < count; ++k)
    {
        if (slot >= 0 && k != slot) continue;
        auto& set = pad < 0 ? masterFx (k) : padFx (pad, k);
        if (slot < 0 && set.locked) continue;
        const bool fresh = amount > 0.75f || set.type.load() == F::Off;
        if (fresh)
        {
            // a pad's third slot is often left empty; the master usually ends on glue or a clipper
            if (slot < 0 && pad >= 0 && k == 2 && r.nextFloat() < 0.45f) { set.set (F::Off); prepareSlot (pad, k); continue; }
            const auto& kinds = pad < 0 ? masterKinds : padKinds;
            auto t = kinds[(size_t) r.nextInt ((int) kinds.size())];
            if (pad < 0 && k == count - 1 && slot < 0) t = r.nextBool() ? F::Clipper : F::Comp;
            set.set (t, true);
            set.on = true;
        }
        const auto t = (F::Type) set.type.load();
        const auto& ks = F::knobs (t);
        for (int i = 0; i < F::numKnobs; ++i)
        {
            const auto& sp = ks[(size_t) i];
            if (juce::String (sp.unit) == "dB" && juce::String (sp.name) == "Output") continue;   // levels stay put
            float v;
            if (! sp.choices.isEmpty()) v = (float) r.nextInt (sp.choices.size());
            else if (sp.skewCentre > 0.0f)
            {
                // a skewed knob rolls evenly across its travel
                juce::NormalisableRange<float> nr (sp.min, sp.max);
                nr.setSkewForCentre (sp.skewCentre);
                v = nr.convertFrom0to1 (r.nextFloat());
            }
            else v = sp.min + (sp.max - sp.min) * r.nextFloat();
            const float cur = set.knob[(size_t) i].load();
            set.knob[(size_t) i] = fresh ? v : juce::jlimit (sp.min, sp.max, cur + (v - cur) * amount);
        }
        // keep the extremes musical: no howling resonators, no wall-of-delay
        if (t == F::Resonator) set.knob[1] = juce::jmin (set.knob[1].load(), 90.0f);
        if (t == F::Delay) set.knob[1] = juce::jmin (set.knob[1].load(), 60.0f);
        if (t == F::Crush) set.knob[0] = juce::jmax (set.knob[0].load(), 4.0f);
        if (t == F::Reverb) set.knob[1] = juce::jmin (set.knob[1].load(), pad < 0 ? 4.0f : 6.0f);
        if (fresh) set.mix = F::isTail (t) ? 0.12f + 0.3f * r.nextFloat() : (r.nextFloat() < 0.6f ? 1.0f : 0.4f + 0.6f * r.nextFloat());
        prepareSlot (pad, k);
    }
    edited();
}

juce::StringArray KitsmithProcessor::masterChains()
{
    return { "Clean", "Analog Chain", "Trailer Glue", "Punish Bus", "Industrial Crush", "Lo-fi Bunker", "Huge Hall", "Tape Warmth", "Dark Room", "Smashed",
             "Rock Room", "Arena", "Metal Bus", "Grunge Crush", "Pop Punk", "Dream Tape", "Doom Weight" };
}

bool KitsmithProcessor::loadMasterChain (const juce::String& name)
{
    using F = kit::Fx;
    struct S { F::Type t; float k0, k1, k2, k3, mix; };
    std::vector<S> c;
    const auto n = name.toLowerCase().removeCharacters (" -_");
    if (n == "clean") c = {};
    else if (n == "analogchain") c = { { F::Tape, 45, 8, 30, 0, 1 }, { F::Comp, -20, 3.5f, 25, 180, 1 }, { F::EQ, 3.5f, -2.5f, 450, 2.5f, 1 }, { F::Clipper, 1.5f, -0.6f, 55, 0, 1 } };
    else if (n == "trailerglue") c = { { F::Transient, 35, 10, 0, 0, 1 }, { F::Comp, -24, 4, 30, 250, 1 }, { F::Reverb, 85, 3.6f, 40, 20, 0.22f }, { F::Clipper, 2, -0.5f, 40, 0, 1 } };
    else if (n == "punishbus") c = { { F::Punish, 45, 50, 55, -2, 1 }, { F::Tape, 30, 5, 20, 0, 1 }, { F::EQ, 4, -3, 380, 3, 1 }, { F::Clipper, 1, -0.6f, 30, 0, 1 } };
    else if (n == "industrialcrush") c = { { F::Drive, 55, 60, 2, -3, 0.7f }, { F::Crush, 9, 16000, 25, 0, 0.45f }, { F::Comp, -26, 6, 3, 120, 1 }, { F::Clipper, 2, -0.8f, 25, 0, 1 } };
    else if (n == "lofibunker") c = { { F::Crush, 10, 14000, 10, 0, 0.4f }, { F::Filter, 5000, 15, 0, 0, 1 }, { F::Reverb, 25, 1.1f, 70, 5, 0.22f }, { F::Tape, 40, 30, 40, 0, 1 } };
    else if (n == "hugehall") c = { { F::Comp, -18, 3, 20, 200, 1 }, { F::Reverb, 95, 5.5f, 35, 30, 0.32f }, { F::EQ, 3, -2, 500, 1.5f, 1 }, { F::Clipper, 1, -0.5f, 60, 0, 1 } };
    else if (n == "tapewarmth") c = { { F::Tape, 60, 18, 45, 0, 1 }, { F::Comp, -16, 2.5f, 30, 200, 1 }, { F::Off, 0, 0, 0, 0, 1 }, { F::Clipper, 1, -0.5f, 80, 0, 1 } };
    else if (n == "darkroom") c = { { F::Filter, 3200, 10, 0, 25, 1 }, { F::Reverb, 40, 1.6f, 80, 8, 0.3f }, { F::Tape, 40, 10, 55, 0, 1 }, { F::Comp, -20, 4, 15, 150, 1 } };
    // the acoustic kits' buses
    else if (n == "rockroom") c = { { F::Comp, -18, 3, 15, 160, 1 }, { F::Reverb, 45, 1.1f, 55, 5, 0.12f }, { F::EQ, 2, -1.5f, 400, 2, 1 }, { F::Clipper, 1.5f, -0.6f, 55, 0, 1 } };
    else if (n == "arena") c = { { F::Comp, -20, 3.5f, 20, 220, 1 }, { F::Reverb, 85, 2.4f, 40, 20, 0.16f }, { F::EQ, 3, -2, 420, 3, 1 }, { F::Clipper, 2, -0.5f, 50, 0, 1 } };
    else if (n == "metalbus") c = { { F::Comp, -24, 5, 4, 120, 1 }, { F::EQ, 3, -3.5f, 450, 4, 1 }, { F::Punish, 35, 45, 60, -3, 0.6f }, { F::Clipper, 3, -0.4f, 30, 0, 1 } };
    else if (n == "grungecrush") c = { { F::Comp, -30, 8, 2, 100, 0.7f }, { F::Drive, 30, 45, 0, -3, 0.4f }, { F::Reverb, 60, 1.4f, 60, 5, 0.18f }, { F::Clipper, 2, -0.6f, 40, 0, 1 } };
    else if (n == "poppunk") c = { { F::Comp, -22, 4, 6, 140, 1 }, { F::EQ, 2, -2, 400, 3.5f, 1 }, { F::Width, 120, 0, 150, 0, 1 }, { F::Clipper, 2, -0.5f, 45, 0, 1 } };
    else if (n == "dreamtape") c = { { F::Tape, 45, 35, 55, 0, 1 }, { F::Chorus, 0.4f, 30, 80, 12, 0.35f }, { F::Reverb, 90, 4.0f, 70, 30, 0.25f }, { F::Comp, -16, 2.5f, 25, 200, 1 } };
    else if (n == "doomweight") c = { { F::Drive, 40, 35, 0, -4, 0.5f }, { F::Comp, -26, 6, 10, 250, 1 }, { F::EQ, 5, -3, 600, -3, 1 }, { F::Reverb, 95, 4.5f, 75, 25, 0.2f } };
    else if (n == "smashed") c = { { F::Comp, -26, 8, 1.0f, 90, 1 }, { F::Drive, 40, 45, 0, -4, 0.6f }, { F::Width, 150, 0, 150, 0, 1 }, { F::Clipper, 3, -0.8f, 25, -1, 1 } };
    else return false;
    for (int k = 0; k < numMasterFx; ++k)
    {
        auto& set = masterFx (k);
        if (k < (int) c.size())
        {
            set.set (c[(size_t) k].t, true);
            const float v[] { c[(size_t) k].k0, c[(size_t) k].k1, c[(size_t) k].k2, c[(size_t) k].k3 };
            for (int i = 0; i < kit::Fx::numKnobs; ++i) setFxKnob (-1, k, i, v[i]);
            set.mix = c[(size_t) k].mix;
        }
        else set.set (F::Off);
        set.on = true;
        prepareSlot (-1, k);
    }
    edited();
    return true;
}

void KitsmithProcessor::preview (const juce::String& source)
{
    if (source.isEmpty()) { const juce::SpinLock::ScopedLockType sl (stateLock); previewPos = -1.0; previewSample = nullptr; return; }
    auto s = kit::loadSample (source);
    if (s == nullptr) return;
    {
        const juce::SpinLock::ScopedLockType sl (stateLock);
        std::swap (previewSample, s);
        previewPos = -1.0;
    }
    previewStart = true;
}

namespace kit
{
DesignedKit classicSnapshot (const juce::String& name)
{
    // the same synthesised drums loadFactoryKit plays
    kit::DesignedKit k;
    k.name = name; k.category = "Electronic & Synth"; k.masterChain = "Clean";
    const auto c = kit::kitCharacter (name);
    for (int i = 0; i < KitsmithProcessor::numPads; ++i)
    {
        auto& p = k.pads[(size_t) i];
        p.label = padDefs[(size_t) i].name;
        p.layers.push_back ({ kit::synthFor (c, padDefs[(size_t) i].piece, padDefs[(size_t) i].tomPitch, 1 + i).toSource() });
    }
    return k;
}
} // namespace kit

} // namespace ts
