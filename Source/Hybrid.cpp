#include "Hybrid.h"
#include "KitDesign.h"

namespace ts::kit
{
namespace
{
constexpr double twoPi = juce::MathConstants<double>::twoPi;

struct Rng
{
    juce::uint32 s;
    explicit Rng (int seed) : s ((juce::uint32) seed * 2654435761u + 0x9e3779b9u) { s |= 1u; next(); next(); }
    juce::uint32 next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    double uni() { return (double) (next() >> 8) / 16777216.0; }
    double bi() { return uni() * 2.0 - 1.0; }
    double range (double a, double b) { return a + (b - a) * uni(); }
};

using Mono = std::vector<float>;

struct Mode { double f, amp, t60; };

/** Damped sinusoids (rotating phasors), each gliding down from (1 + glide) x its frequency as the skin slackens. */
void addModes (Mono& out, int start, const std::vector<Mode>& modes, double sr, double glide, double glideTau)
{
    const int n = (int) out.size();
    for (auto& m : modes)
    {
        if (m.f <= 10.0 || m.f >= sr * 0.45 || m.amp <= 0.0) continue;
        const double d = std::exp (-6.907755 / (juce::jmax (0.005, m.t60) * sr));
        double amp = m.amp, ph = 0.0;
        const double gk = glideTau > 0.0 ? std::exp (-1.0 / (glideTau * sr)) : 0.0;
        double g = glide;
        for (int i = start; i < n; ++i)
        {
            const double f = m.f * (1.0 + g);
            ph += twoPi * f / sr;
            if (ph > twoPi) ph -= twoPi;
            out[(size_t) i] += (float) (amp * std::sin (ph));
            amp *= d;
            g *= gk;
            if (amp < 1.0e-5) break;
        }
    }
}

/** A noise burst through a one-pole low-pass (and optionally high-pass): a stick, a mallet, a crack. */
void addNoise (Mono& out, int start, Rng& r, double sr, double level, double attackMs, double decayMs, double lpHz, double hpHz = 0.0)
{
    const int n = (int) out.size();
    const double a = 1.0 - std::exp (-twoPi * juce::jmin (lpHz, sr * 0.45) / sr);
    const double h = hpHz > 0.0 ? std::exp (-twoPi * hpHz / sr) : 0.0;
    const double d = std::exp (-6.907755 / (juce::jmax (0.5, decayMs) * 0.001 * sr));
    const int att = juce::jmax (1, (int) (attackMs * 0.001 * sr));
    double lp = 0, hpz = 0, env = level;
    for (int i = start; i < n; ++i)
    {
        const int k = i - start;
        const double e = k < att ? level * (double) k / att : env;
        if (k >= att) env *= d;
        lp += a * (r.bi() - lp);
        double y = lp;
        if (h > 0.0) { hpz = y + h * (hpz - y); y -= hpz; }
        out[(size_t) i] += (float) (y * e * 2.0);
        if (k > att && env < 1.0e-5) break;
    }
}

/** A circular drumhead's overtones (Bessel zeros over the fundamental). */
const double membrane[] { 1.0, 1.594, 2.136, 2.296, 2.653, 2.918, 3.156, 3.501, 3.600, 3.652, 4.060, 4.154 };

Mono skin (Rng& r, double sr, double f0, double t60, double bright, double glide, double body, double lenS)
{
    Mono m ((size_t) (lenS * sr), 0.0f);
    std::vector<Mode> modes;
    // where it's struck (a little off centre each time): which overtones speak
    const double pos = r.range (0.15, 0.6);
    for (int k = 0; k < 12; ++k)
    {
        const double strike = 0.35 + 0.65 * std::abs (std::sin ((k + 1) * pos * 2.2));
        const double amp = (k == 0 ? 1.0 : (0.55 / (1.0 + 0.45 * k)) * (0.35 + 0.9 * bright)) * strike * r.range (0.8, 1.0);
        modes.push_back ({ f0 * membrane[k] * r.range (0.995, 1.005), amp, t60 * (k == 0 ? 1.0 : 0.55 / (1.0 + 0.6 * k)) * r.range (0.8, 1.2) });
    }
    // the shell and the air inside it
    modes.push_back ({ f0 * 0.62, 0.35 * body, t60 * 0.35, });
    modes.push_back ({ f0 * 2.71, 0.12 * bright, t60 * 0.2 });
    addModes (m, 0, modes, sr, glide, 0.035 + 0.08 * body);
    // the stick (or the mallet)
    addNoise (m, 0, r, sr, 0.25 + 0.6 * bright, 0.2, 2.0 + 10.0 * (1.0 - bright), 600.0 + 7000.0 * bright * bright, 120.0);
    return m;
}

/** A struck plate's partials: rectangular-plate modes for a random shape, dense and clashing. */
Mono plate (Rng& r, double sr, double f0, int count, double t60, double bright, double lenS, double clank)
{
    Mono m ((size_t) (lenS * sr), 0.0f);
    const double a = r.range (0.6, 1.0), b = r.range (1.1, 1.9);
    std::vector<double> fs;
    for (int i = 1; i <= 8; ++i)
        for (int j = 1; j <= 8; ++j)
            fs.push_back ((i * i / (a * a) + j * j / (b * b)) / (1.0 / (a * a) + 1.0 / (b * b)));
    std::sort (fs.begin(), fs.end());
    fs.erase (std::unique (fs.begin(), fs.end(), [] (double x, double y) { return std::abs (x - y) < 0.01; }), fs.end());
    std::vector<Mode> modes;
    for (int k = 0; k < juce::jmin (count, (int) fs.size()); ++k)
    {
        const double tilt = std::pow (1.0 + k, -0.9 + 0.8 * bright);
        modes.push_back ({ f0 * fs[(size_t) k] * r.range (0.99, 1.01), tilt * r.range (0.3, 1.0), t60 * r.range (0.35, 1.0) / (1.0 + 0.04 * k) });
    }
    addModes (m, 0, modes, sr, 0.0, 0.0);
    addNoise (m, 0, r, sr, clank, 0.1, 6.0, 9000.0, 800.0);
    return m;
}

/** A free bar or pipe: its bending modes. */
Mono pipe (Rng& r, double sr, double f0, double t60, double bright, double lenS)
{
    Mono m ((size_t) (lenS * sr), 0.0f);
    const double ratios[] { 1.0, 2.756, 5.404, 8.933, 13.34, 18.64 };
    std::vector<Mode> modes;
    for (int k = 0; k < 6; ++k) modes.push_back ({ f0 * ratios[k] * r.range (0.995, 1.005), std::pow (0.55 + 0.35 * bright, k) * r.range (0.7, 1.0), t60 / (1.0 + 0.5 * k) });
    addModes (m, 0, modes, sr, 0.0, 0.0);
    addNoise (m, 0, r, sr, 0.3, 0.1, 3.0, 8000.0, 1500.0);
    return m;
}

/** Many tiny impacts: a scrape, a chain, a shaker. */
Mono grains (Rng& r, double sr, int count, double lenS, double fLo, double fHi, double grainT60, double shape, int clusters)
{
    Mono m ((size_t) ((lenS + 0.3) * sr), 0.0f);
    for (int g = 0; g < count; ++g)
    {
        double t;
        if (clusters > 0)
        {
            const int c = (int) (r.uni() * clusters);
            t = (c + 0.15) * lenS / clusters + r.uni() * lenS / clusters * 0.45;
        }
        else
        {
            // density follows a swell (shape: where it peaks)
            double u;
            do u = r.uni(); while (r.uni() > std::pow (std::sin (juce::MathConstants<double>::pi * std::pow (u, shape)), 1.5));
            t = u * lenS;
        }
        const int start = (int) (t * sr);
        std::vector<Mode> modes;
        const double f = fLo * std::pow (fHi / fLo, r.uni());
        const double amp = r.range (0.2, 1.0);
        for (int k = 0; k < 3; ++k) modes.push_back ({ f * (k == 0 ? 1.0 : r.range (1.3, 3.1)), amp / (1 + k), grainT60 * r.range (0.5, 1.5) });
        // each grain only touches its own few milliseconds
        Mono tmp ((size_t) juce::jmin ((int) m.size() - start, (int) (grainT60 * 1.2 * sr) + 64), 0.0f);
        if (tmp.empty()) continue;
        addModes (tmp, 0, modes, sr, 0.0, 0.0);
        for (size_t i = 0; i < tmp.size(); ++i) m[(size_t) start + i] += tmp[i];
    }
    return m;
}

/** A sub drop: a sine falling from a thump to the floor. */
Mono subDrop (double sr, double fHi, double fLo, double tau, double t60, double lenS)
{
    Mono m ((size_t) (lenS * sr), 0.0f);
    double ph = 0, amp = 1.0;
    const double d = std::exp (-6.907755 / (t60 * sr));
    for (size_t i = 0; i < m.size(); ++i)
    {
        const double t = (double) i / sr;
        const double f = fLo + (fHi - fLo) * std::exp (-t / tau);
        ph += twoPi * f / sr;
        const double att = juce::jmin (1.0, t / 0.004);
        m[i] = (float) (std::sin (ph) * amp * att);
        amp *= d;
    }
    return m;
}

/** A brass "braam": a stack of detuned saws through a filter that opens on the hit and closes as it dies. */
Mono braamStack (Rng& r, double sr, double f0, double lenS, double bright, double att, double t60)
{
    Mono m ((size_t) (lenS * sr), 0.0f);
    const int voices = 7;
    double ph[voices], df[voices];
    for (int v = 0; v < voices; ++v)
    {
        ph[v] = r.uni();
        const double oct = v < 3 ? 1.0 : v < 5 ? 0.5 : v == 5 ? 2.0 : 1.5;
        df[v] = f0 * oct * (1.0 + r.bi() * 0.012);
    }
    double z1 = 0, z2 = 0;
    const double d = std::exp (-6.907755 / (juce::jmax (0.05, t60) * sr));
    double amp = 1.0;
    for (size_t i = 0; i < m.size(); ++i)
    {
        const double t = (double) i / sr;
        double x = 0;
        for (int v = 0; v < voices; ++v)
        {
            ph[v] += df[v] / sr;
            ph[v] -= std::floor (ph[v]);
            x += (2.0 * ph[v] - 1.0) * (v == 6 ? 0.4 : 1.0);
        }
        const double env = juce::jmin (1.0, t / juce::jmax (0.002, att)) * amp;
        amp *= d;
        const double fc = juce::jmin (sr * 0.4, f0 * (1.5 + (6.0 + 30.0 * bright) * env));
        const double a = 1.0 - std::exp (-twoPi * fc / sr);
        z1 += a * (x - z1);
        z2 += a * (z1 - z2);
        m[i] = (float) (std::tanh (z2 * 0.35) * env);
    }
    return m;
}

/** A tone of any shape: f (t) and amp (t) given, a sine (or a little FM). */
template <typename F, typename A>
Mono voice (double sr, double lenS, F freq, A amp, double fmRatio = 0.0, double fmIndex = 0.0, double fmDecay = 0.2)
{
    Mono m ((size_t) (lenS * sr), 0.0f);
    double ph = 0, mph = 0;
    for (size_t i = 0; i < m.size(); ++i)
    {
        const double t = (double) i / sr;
        const double f = freq (t);
        double pm = 0;
        if (fmRatio > 0.0) { mph += twoPi * f * fmRatio / sr; pm = fmIndex * std::exp (-t / fmDecay) * std::sin (mph); }
        ph += twoPi * f / sr;
        m[i] = (float) (std::sin (ph + pm) * amp (t));
    }
    return m;
}

/** An ensemble: the same hit played by several players a little apart in time, tuning, strength and place. */
void ensemble (const Mono& a, const Mono& b, juce::AudioBuffer<float>& out, int startAt, double sr, int players, double spreadMs, Rng& r, double width)
{
    const int n = out.getNumSamples();
    for (int p = 0; p < players; ++p)
    {
        const Mono& src = (p % 2 == 0) ? a : b;
        const double delay = p == 0 ? 0.0 : r.uni() * spreadMs * 0.001 * sr;
        const double ratio = p == 0 ? 1.0 : 1.0 + r.bi() * 0.025;
        const double gain = (p == 0 ? 1.0 : r.range (0.55, 0.95)) / std::sqrt ((double) players) * 1.4;
        const double pan = players == 1 ? 0.0 : juce::jlimit (-1.0, 1.0, (p == 0 ? 0.0 : r.bi()) * width);
        const float gl = (float) (gain * std::cos ((pan + 1.0) * juce::MathConstants<double>::pi * 0.25) * 1.414);
        const float gr = (float) (gain * std::sin ((pan + 1.0) * juce::MathConstants<double>::pi * 0.25) * 1.414);
        auto* L = out.getWritePointer (0);
        auto* R = out.getWritePointer (1);
        double pos = 0;
        for (int i = startAt + (int) delay; i < n; ++i, pos += ratio)
        {
            const int k = (int) pos;
            if (k + 1 >= (int) src.size()) break;
            const float x = src[(size_t) k] + (float) (pos - k) * (src[(size_t) k + 1] - src[(size_t) k]);
            L[i] += x * gl;
            R[i] += x * gr;
        }
    }
}

/** A room or hall: the convolution hall (KitDesign), a real-sounding space rather than a network of delays. */
void room (juce::AudioBuffer<float>& buf, double sr, double size, double bright, double mix)
{
    hall (buf, sr, (float) size, (float) bright, (float) mix * 0.85f);
}

/** Drive, then (past half way) bits and rate crushed. */
void grind (juce::AudioBuffer<float>& buf, double grit, Rng& r)
{
    if (grit <= 0.01) return;
    const int n = buf.getNumSamples();
    const float peak = juce::jmax (1.0e-6f, buf.getMagnitude (0, n));
    const double drive = 1.0 + grit * grit * 14.0;
    const double norm = 1.0 / std::tanh (drive);
    const bool crush = grit > 0.55;
    const double bits = crush ? juce::jmax (4.0, 14.0 - (grit - 0.55) * 22.0) : 24.0;
    const double q = std::pow (2.0, bits - 1.0);
    const int hold = crush ? 1 + (int) ((grit - 0.55) * 10.0) : 1;
    juce::ignoreUnused (r);
    for (int ch = 0; ch < 2; ++ch)
    {
        auto* d = buf.getWritePointer (ch);
        float held = 0;
        for (int i = 0; i < n; ++i)
        {
            double x = d[i] / peak;
            x = std::tanh (x * drive) * norm;
            if (crush)
            {
                if (i % hold == 0) held = (float) (std::round (x * q) / q);
                x = held;
            }
            d[i] = (float) (x * peak);
        }
    }
}

void tilt (juce::AudioBuffer<float>& buf, double sr, double bright)
{
    // the darker it is, the lower a gentle low-pass sits
    const double hz = 2500.0 * std::pow (8.0, bright);
    const double a = 1.0 - std::exp (-twoPi * juce::jmin (hz, sr * 0.45) / sr);
    for (int ch = 0; ch < 2; ++ch)
    {
        auto* d = buf.getWritePointer (ch);
        double z = 0;
        for (int i = 0; i < buf.getNumSamples(); ++i) { z += a * (d[i] - z); d[i] = (float) (d[i] * 0.35 + z * 0.65); }
    }
}

void toStereo (const Mono& m, juce::AudioBuffer<float>& out, int start, float gain, float pan)
{
    const float gl = gain * std::cos ((pan + 1.0f) * juce::MathConstants<float>::pi * 0.25f) * 1.414f;
    const float gr = gain * std::sin ((pan + 1.0f) * juce::MathConstants<float>::pi * 0.25f) * 1.414f;
    for (int i = start; i < out.getNumSamples() && (size_t) (i - start) < m.size(); ++i)
    {
        out.getWritePointer (0)[i] += m[(size_t) (i - start)] * gl;
        out.getWritePointer (1)[i] += m[(size_t) (i - start)] * gr;
    }
}
} // namespace

//==============================================================================
const juce::StringArray& Hybrid::kindKeys()
{
    static const juce::StringArray k { "taiko", "boom", "tom", "metal", "pipe", "anvil", "scrape", "chain", "sub", "impact",
                                       "crack", "stomp", "ticks", "shaker", "riser", "whoosh", "reverse", "glitch", "gong", "braam", "thud", "snap" };
    return k;
}

const juce::StringArray& Hybrid::kindNames()
{
    static const juce::StringArray k { "Taiko", "War Drum", "Big Tom", "Metal Hit", "Pipe", "Anvil", "Scrape", "Chain", "Sub Drop", "Impact",
                                       "Crack", "Stomp", "Ticks", "Shaker", "Riser", "Whoosh", "Reverse", "Glitch", "Gong", "Braam", "Thud", "Snap" };
    return k;
}

Hybrid::Kind Hybrid::kindFromName (const juce::String& s)
{
    const auto l = s.toLowerCase().removeCharacters (" -_");
    for (int i = 0; i < numKinds; ++i) if (l == kindKeys()[i] || l == kindNames()[i].toLowerCase().removeCharacters (" -_")) return (Kind) i;
    static const std::vector<std::pair<const char*, Kind>> words {
        { "war", Boom }, { "surdo", Boom }, { "bass", Boom }, { "drum", Taiko }, { "tom", Tom }, { "plate", Metal }, { "sheet", Metal }, { "clank", Metal },
        { "metal", Metal }, { "bar", Pipe }, { "bell", Anvil }, { "hammer", Anvil }, { "grind", Scrape }, { "chains", Chain }, { "sub", Sub },
        { "boom", Boom }, { "hit", Impact }, { "snare", Crack }, { "clap", Crack }, { "stomp", Stomp }, { "foot", Stomp },
        { "hat", Ticks }, { "tick", Ticks }, { "shake", Shaker }, { "rise", Riser }, { "swell", Reverse }, { "whoosh", Whoosh }, { "swoosh", Whoosh },
        { "reverse", Reverse }, { "glitch", Glitch }, { "stutter", Glitch }, { "gong", Gong }, { "tamtam", Gong }, { "braam", Braam },
        { "brass", Braam }, { "horn", Braam }, { "thud", Thud }, { "knock", Thud }, { "snap", Snap }, { "finger", Snap } };
    for (auto& [w, k] : words) if (l.contains (w)) return k;
    return Taiko;
}

juce::String Hybrid::toSource() const
{
    juce::String s = "hybrid:" + kindKeys()[(int) kind] + ":";
    for (float v : { tone, body, size, grit, decay, pitch, players, metal, sub }) s << juce::String (v, 3) << ",";
    s << juce::String (seed);
    if (flavour > 0) s << "," << flavour;
    return s;
}

int Hybrid::flavours (Kind k)
{
    switch (k)
    {
        case Sub: return 6;
        case Impact: case Crack: case Riser: case Reverse: return 4;
        case Taiko: case Boom: case Tom: case Stomp: return 4;
        case Ticks: case Braam: case Gong: return 3;
        default: return 1;
    }
}

juce::String Hybrid::flavourName (Kind k, int f)
{
    static const std::map<int, juce::StringArray> names {
        { Sub, { "sine", "808", "growl", "detuned", "wobble", "whomp" } },
        { Impact, { "", "braam hit", "gated", "doom" } },
        { Crack, { "", "clap", "snap", "gated" } },
        { Riser, { "", "shepard", "siren", "stutter" } },
        { Reverse, { "", "metal", "crack", "braam" } },
        { Taiko, { "", "rim", "sub", "flam" } }, { Boom, { "", "rim", "sub", "flam" } }, { Tom, { "", "rim", "sub", "flam" } }, { Stomp, { "", "rim", "sub", "flam" } },
        { Ticks, { "", "digital", "noise" } },
        { Braam, { "", "low", "screech" } }, { Gong, { "", "tam-tam", "bowed" } } };
    auto it = names.find ((int) k);
    return it != names.end() && f >= 0 && f < it->second.size() ? it->second[f] : juce::String();
}

bool Hybrid::fromSource (const juce::String& s, Hybrid& out)
{
    if (! s.startsWith ("hybrid:")) return false;
    auto parts = juce::StringArray::fromTokens (s.fromFirstOccurrenceOf ("hybrid:", false, false), ":", "");
    if (parts.size() < 2) return false;
    const int k = kindKeys().indexOf (parts[0]);
    out.kind = (Kind) juce::jmax (0, k);
    auto v = juce::StringArray::fromTokens (parts[1], ",", "");
    auto f = [&] (int i, float d) { return i < v.size() ? juce::jlimit (0.0f, 1.0f, v[i].getFloatValue()) : d; };
    out.tone = f (0, 0.5f); out.body = f (1, 0.5f); out.size = f (2, 0.5f); out.grit = f (3, 0.2f); out.decay = f (4, 0.5f);
    out.pitch = f (5, 0.5f); out.players = f (6, 0.2f); out.metal = f (7, 0.0f); out.sub = f (8, 0.0f);
    out.seed = v.size() > 9 ? v[9].getIntValue() : 1;
    out.flavour = v.size() > 10 ? juce::jlimit (0, juce::jmax (0, flavours (out.kind) - 1), v[10].getIntValue()) : 0;
    return true;
}

juce::String Hybrid::describe() const
{
    juce::StringArray w;
    w.add (size > 0.75f ? "huge" : size > 0.45f ? "big" : size < 0.15f ? "dry" : "");
    w.add (grit > 0.65f ? "crushed" : grit > 0.35f ? "gritty" : "");
    w.add (tone < 0.3f ? "dark" : tone > 0.72f ? "bright" : "");
    w.removeEmptyStrings();
    auto s = w.joinIntoString (" ");
    const auto fl = flavourName (kind, flavour);
    if (fl.isNotEmpty()) s << (s.isEmpty() ? "" : " ") << fl;
    s << (s.isEmpty() ? "" : " ") << kindNames()[(int) kind].toLowerCase();
    const int n = 1 + juce::roundToInt (players * 7.0f);
    if (n > 1 && (kind == Taiko || kind == Boom || kind == Tom || kind == Crack || kind == Stomp)) s << " x" << n;
    return s.substring (0, 1).toUpperCase() + s.substring (1) + " (hybrid)";
}

void Hybrid::render (double sr, juce::AudioBuffer<float>& out) const
{
    Rng r (seed);
    const int nPlayers = 1 + juce::roundToInt (players * 7.0f);
    const double spread = 6.0 + 30.0 * players;   // ms
    const double roomMix = 0.06 + 0.55 * size * size + 0.1 * size;
    double len = 1.5;
    auto make = [&] (double seconds) { len = seconds; out.setSize (2, (int) (seconds * sr)); out.clear(); };
    double tailFor = 0.4 + 4.0 * size * size;
    double gateAt = 0.0;   // a gated room: cut the tail here (seconds)
    const int fl = juce::jlimit (0, flavours (kind) - 1, flavour);

    switch (kind)
    {
        case Taiko: case Boom: case Tom: case Stomp:
        {
            double f0, t60, glide;
            if (kind == Taiko)     { f0 = 58.0 * std::pow (2.4, (double) pitch); t60 = 0.5 + 1.8 * decay; glide = 0.12 + 0.12 * body; }
            else if (kind == Boom) { f0 = 30.0 * std::pow (2.2, (double) pitch); t60 = 0.9 + 3.0 * decay; glide = 0.25 + 0.25 * body; }
            else if (kind == Tom)  { f0 = 72.0 * std::pow (3.0, (double) pitch); t60 = 0.25 + 1.1 * decay; glide = 0.08 + 0.1 * body; }
            else                   { f0 = 52.0 * std::pow (1.8, (double) pitch); t60 = 0.12 + 0.35 * decay; glide = 0.2; }
            const double bright = kind == Boom ? tone * 0.6 : tone;
            make (juce::jmin (8.0, t60 * 1.1 + tailFor + spread * 0.001));
            auto a = skin (r, sr, f0, t60, bright, glide, body, t60 * 1.1);
            auto b = skin (r, sr, f0 * r.range (0.985, 1.015), t60, bright, glide, body, t60 * 1.1);
            if (kind == Stomp)
                for (auto* m : { &a, &b }) addNoise (*m, 0, r, sr, 0.6, 0.5, 35.0, 900.0, 60.0);   // the floor
            if (fl == 1)   // the rim: a woody "kaa" on the edge
                for (auto* m : { &a, &b })
                {
                    auto rim = pipe (r, sr, 900.0 + 1400.0 * tone, 0.06 + 0.06 * decay, tone, 0.3);
                    for (size_t i = 0; i < rim.size() && i < m->size(); ++i) (*m)[i] += rim[i] * 0.5f;
                }
            ensemble (a, b, out, 0, sr, nPlayers, spread, r, 0.7);
            if (fl == 2)   // a sub under the skin
                toStereo (subDrop (sr, f0 * 1.4, f0 * 0.5, 0.06 + 0.1 * body, t60 * 1.2, len), out, 0, 0.9f, 0.0f);
            if (fl == 3)   // a flam: a softer grace hit just before
            {
                juce::AudioBuffer<float> late (2, out.getNumSamples());
                late.clear();
                const int gap = (int) ((0.018 + 0.03 * r.uni()) * sr);
                ensemble (a, b, late, gap, sr, juce::jmax (1, nPlayers / 2), spread, r, 0.7);
                out.applyGain (0.55f);
                for (int ch = 0; ch < 2; ++ch) out.addFrom (ch, 0, late, ch, 0, out.getNumSamples());
            }
            break;
        }
        case Crack:
        {
            make (juce::jmin (6.0, 0.6 + 0.5 * decay + tailFor));
            auto one = [&]
            {
                Mono m ((size_t) (0.6 * sr), 0.0f);
                addNoise (m, 0, r, sr, 0.9, 0.3, 50.0 + 220.0 * decay, 1500.0 + 9000.0 * tone, 500.0 + 1200.0 * tone);
                addModes (m, 0, { { 170.0 * std::pow (1.7, (double) pitch), 0.6 * body, 0.06 + 0.12 * body }, { 330.0 * std::pow (1.7, (double) pitch), 0.3, 0.05 } }, sr, 0.05, 0.02);
                if (metal > 0.01f)
                {
                    auto p = plate (r, sr, 900.0 + 1200.0 * tone, 10, 0.12 + 0.3 * decay, tone, 0.6, 0.1);
                    for (size_t i = 0; i < m.size(); ++i) m[i] += p[i] * metal * 0.6f;
                }
                return m;
            };
            auto a = one(), b = one();
            if (fl == 1)   // a clap: three or four bursts a few milliseconds apart, then the room
                for (auto* m : { &a, &b })
                {
                    std::fill (m->begin(), m->end(), 0.0f);
                    const int bursts = 3 + (int) (r.uni() * 2);
                    for (int k = 0; k < bursts; ++k)
                        addNoise (*m, (int) ((k * (0.007 + 0.005 * r.uni())) * sr), r, sr, k == bursts - 1 ? 1.0 : 0.6, 0.3, k == bursts - 1 ? 60.0 + 200.0 * decay : 6.0,
                                  2500.0 + 6000.0 * tone, 700.0 + 600.0 * tone);
                }
            if (fl == 2)   // a snap: short, high, metallic
                for (auto* m : { &a, &b })
                {
                    auto p = plate (r, sr, 1800.0 + 2500.0 * tone, 8, 0.05 + 0.08 * decay, 0.8, 0.3, 0.5);
                    for (size_t i = 0; i < p.size() && i < m->size(); ++i) (*m)[i] = (*m)[i] * 0.5f + p[i];
                }
            if (fl == 3) { tailFor = juce::jmax (tailFor, 1.5); gateAt = 0.18 + 0.35 * decay; }
            ensemble (a, b, out, 0, sr, nPlayers, 4.0 + 18.0 * players, r, 0.5);
            break;
        }
        case Metal: case Anvil: case Pipe:
        {
            Mono m;
            if (kind == Metal)     { const double t = 0.3 + 2.6 * decay; make (t + tailFor); m = plate (r, sr, 110.0 * std::pow (4.0, (double) pitch), 28, t, tone, t, 0.5); }
            else if (kind == Anvil){ const double t = 0.8 + 3.4 * decay; make (t + tailFor); m = plate (r, sr, 650.0 * std::pow (2.8, (double) pitch), 18, t, 0.6 + 0.4 * tone, t, 0.7); }
            else                   { const double t = 0.6 + 3.2 * decay; make (t + tailFor); m = pipe (r, sr, 240.0 * std::pow (4.5, (double) pitch), t, tone, t); }
            toStereo (m, out, 0, 0.8f, (float) r.bi() * 0.2f);
            if (nPlayers > 1)
            {
                auto m2 = kind == Pipe ? pipe (r, sr, 240.0 * std::pow (4.5, (double) pitch) * 1.06, 0.6 + 3.2 * decay, tone, len)
                                       : plate (r, sr, 140.0 * std::pow (4.0, (double) pitch), 22, 0.3 + 2.0 * decay, tone, len, 0.4);
                toStereo (m2, out, (int) (r.uni() * spread * 0.001 * sr), 0.5f, (float) r.bi() * 0.7f);
            }
            break;
        }
        case Scrape: case Chain: case Shaker: case Ticks:
        {
            Mono m;
            if (kind == Scrape)      { const double l = 0.4 + 1.4 * decay; make (l + 0.3 + tailFor); m = grains (r, sr, 260 + (int) (500 * body), l, 700.0 + 1500.0 * tone, 3000.0 + 6000.0 * tone, 0.02, 0.6 + pitch, 0);
                                       addNoise (m, 0, r, sr, 0.2, l * 300.0, l * 600.0, 4000.0 + 6000.0 * tone, 1500.0); }
            else if (kind == Chain)  { const double l = 0.3 + 0.9 * decay; make (l + 0.4 + tailFor); m = grains (r, sr, 40 + (int) (60 * body), l, 1800.0 + 2500.0 * tone, 5000.0 + 4000.0 * tone, 0.05 + 0.08 * decay, 1.0, 3 + (int) (r.uni() * 3)); }
            else if (kind == Shaker) { const double l = 0.08 + 0.25 * decay; make (l + 0.2 + tailFor * 0.5); m = grains (r, sr, 60 + (int) (60 * body), l, 4000.0 + 3000.0 * tone, 9000.0 + 6000.0 * tone, 0.006, 0.8, 0); }
            else if (fl == 1)        { const double l = 0.01 + 0.08 * decay; make (l + 0.15 + tailFor * 0.3);   // digital: a pulse click
                                       const double f = 3000.0 * std::pow (2.5, (double) pitch);
                                       m = voice (sr, l + 0.05, [f] (double) { return f; }, [l] (double t) { return t < l ? 1.0 - t / l : 0.0; }, 3.7, 4.0 + 6.0 * tone, 0.01);
                                       for (size_t i = 0; i < m.size(); ++i) m[i] = m[i] > 0 ? 0.6f * (float) std::pow (m[i], 0.3) : -0.6f * (float) std::pow (-m[i], 0.3);
                                       addNoise (m, 0, r, sr, 0.3, 0.05, 2.0, 16000.0, 6000.0); }
            else if (fl == 2)        { const double l = 0.03 + 0.4 * decay * decay; make (l + 0.2 + tailFor * 0.4);   // a plain noise hat
                                       m.assign ((size_t) ((l + 0.1) * sr), 0.0f);
                                       addNoise (m, 0, r, sr, 0.9, 0.1, l * 500.0, 16000.0, 6000.0 + 4000.0 * tone); }
            else                     { const double l = 0.04 + 0.6 * decay * decay; make (l + 0.2 + tailFor * 0.4);
                                       m = plate (r, sr, 2600.0 * std::pow (2.2, (double) pitch), 12, l, 0.8 + 0.2 * tone, l + 0.1, 0.0);
                                       addNoise (m, 0, r, sr, 0.5, 0.1, l * 600.0, 15000.0, 5000.0 + 3000.0 * tone); }
            toStereo (m, out, 0, 0.8f, (float) r.bi() * 0.3f);
            if (nPlayers > 1 && kind != Ticks)
            {
                auto m2 = grains (r, sr, kind == Shaker ? 60 : 120, len * 0.6, 1500.0, 9000.0, kind == Shaker ? 0.006 : 0.03, 0.8, 0);
                toStereo (m2, out, (int) (r.uni() * spread * 0.001 * sr), 0.4f, (float) r.bi() * 0.8f);
            }
            break;
        }
        case Sub:
        {
            const double t = 0.6 + 3.0 * decay;
            make (t + 0.2);
            const double fHi = 90.0 + 90.0 * body, fLo = 26.0 * std::pow (2.0, (double) pitch), tau = 0.04 + 0.2 * body;
            Mono m;
            auto drop = [=] (double tt) { return fLo + (fHi - fLo) * std::exp (-tt / tau); };
            auto fall = [=] (double tt) { return juce::jmin (1.0, tt / 0.004) * std::exp (-6.907755 * tt / t); };
            switch (fl)
            {
                case 1:   // 808: a quick drop, a long boom, driven, with a click
                {
                    const double fHi8 = fLo * (2.5 + 2.0 * body);
                    m = voice (sr, t + 0.2, [=] (double tt) { return fLo + (fHi8 - fLo) * std::exp (-tt / 0.03); }, fall);
                    const double drv = 1.5 + 4.0 * tone;
                    for (auto& x : m) x = (float) (std::tanh (x * drv) / std::tanh (drv));
                    addNoise (m, 0, r, sr, 0.5, 0.05, 1.5, 9000.0, 1500.0);
                    break;
                }
                case 2:   // growl: FM, the modulator dying away into the sine
                    m = voice (sr, t + 0.2, drop, fall, 1.0 + (int) (r.uni() * 3) * 0.5, 2.0 + 5.0 * tone, 0.15 + 0.5 * decay);
                    break;
                case 3:   // detuned: two sines and a fifth, beating
                {
                    m = voice (sr, t + 0.2, drop, fall);
                    const double det = 1.006 + 0.012 * r.uni();
                    auto b = voice (sr, t + 0.2, [=] (double tt) { return drop (tt) * det; }, fall);
                    auto c5 = voice (sr, t + 0.2, [=] (double tt) { return drop (tt) * 1.5; }, [=] (double tt) { return fall (tt) * 0.3 * tone; });
                    for (size_t i = 0; i < m.size(); ++i) m[i] = (m[i] + b[i] + c5[i]) * 0.55f;
                    break;
                }
                case 4:   // wobble: the pitch and level swing as it falls
                {
                    const double rate = 3.0 + 9.0 * tone;
                    m = voice (sr, t + 0.2, [=] (double tt) { return drop (tt) * (1.0 + 0.08 * std::sin (twoPi * rate * tt)); },
                               [=] (double tt) { return fall (tt) * (0.6 + 0.4 * std::cos (twoPi * rate * tt)); });
                    break;
                }
                case 5:   // whomp: it swoops up before it drops
                {
                    const double up = 0.05 + 0.1 * body;
                    m = voice (sr, t + 0.2, [=] (double tt) { return tt < up ? fLo + (fHi - fLo) * std::sin (juce::MathConstants<double>::halfPi * tt / up) : drop (tt - up) * 0.98 + fLo * 0.02; },
                               [=] (double tt) { return juce::jmin (1.0, tt / 0.03) * std::exp (-6.907755 * tt / t); });
                    break;
                }
                default:
                    m = subDrop (sr, fHi, fLo, tau, t, t + 0.2);
                    break;
            }
            addNoise (m, 0, r, sr, 0.15 + 0.4 * tone, 0.1, 3.0, 3000.0, 200.0);
            toStereo (m, out, 0, 1.0f, 0.0f);
            tailFor = 0.0;
            break;
        }
        case Impact:
        {
            const double t60 = 0.9 + 2.6 * decay;
            make (juce::jmin (9.0, t60 + tailFor + 0.2));
            auto a = skin (r, sr, 36.0 * std::pow (2.4, (double) pitch), t60, tone * 0.7, 0.3 + 0.2 * body, body, t60);
            auto b = skin (r, sr, 38.0 * std::pow (2.4, (double) pitch), t60, tone * 0.7, 0.3 + 0.2 * body, body, t60);
            ensemble (a, b, out, 0, sr, nPlayers, spread, r, 0.6);
            if (sub > 0.01f) toStereo (subDrop (sr, 110.0, 30.0 * std::pow (1.8, (double) pitch), 0.08 + 0.1 * body, 0.8 + 2.4 * decay, len), out, 0, sub * 1.1f, 0.0f);
            if (metal > 0.01f)
            {
                toStereo (plate (r, sr, 160.0 + 400.0 * tone, 26, 0.6 + 2.0 * decay, tone, len, 0.6), out, 0, metal * 0.55f, -0.3f);
                toStereo (plate (r, sr, 230.0 + 520.0 * tone, 22, 0.5 + 1.6 * decay, tone, len, 0.4), out, (int) (0.007 * sr), metal * 0.4f, 0.35f);
            }
            Mono crack ((size_t) (0.5 * sr), 0.0f);
            addNoise (crack, 0, r, sr, 1.0, 0.2, 60.0 + 80.0 * tone, 2500.0 + 7000.0 * tone, 400.0);
            toStereo (crack, out, 0, 0.35f + 0.35f * tone, 0.0f);
            if (fl == 1)   // a braam on the hit
                toStereo (braamStack (r, sr, 41.0 * std::pow (2.0, (double) pitch), len, tone, 0.01, 0.7 + 2.0 * decay), out, 0, 0.7f, 0.0f);
            if (fl == 2) { tailFor = juce::jmax (tailFor, 1.6); gateAt = 0.25 + 0.4 * decay; }
            if (fl == 3)   // doom: a long dive under it, low metal
            {
                toStereo (subDrop (sr, 220.0, 20.0 + 12.0 * pitch, 0.25 + 0.3 * body, 1.5 + 2.5 * decay, len), out, 0, 0.9f, 0.0f);
                toStereo (plate (r, sr, 70.0 + 60.0 * tone, 30, 1.2 + 2.0 * decay, tone * 0.5, len, 0.3), out, (int) (0.01 * sr), 0.5f, 0.0f);
            }
            break;
        }
        case Riser: case Whoosh:
        {
            const double L = kind == Riser ? 1.2 + 4.0 * decay : 0.8 + 1.8 * decay;
            make (L + (kind == Riser ? 0.15 : 0.6) + tailFor * 0.6);
            double bpL = 0, bpB = 0, ph[8] {};
            const int n = (int) (L * sr);
            for (int i = 0; i < n; ++i)
            {
                const double u = (double) i / n;
                double env, fc, pan;
                if (kind == Riser) { env = std::pow (u, 2.2); fc = 250.0 * std::pow (40.0, u); pan = std::sin (u * 9.0) * 0.4 * u; }
                else { env = std::pow (std::sin (juce::MathConstants<double>::pi * u), 1.6); fc = 400.0 * std::pow (12.0, std::sin (juce::MathConstants<double>::pi * u)); pan = u * 1.6 - 0.8; }
                fc *= 0.6 + 0.8 * tone;
                // a band-pass (two one-poles) on the noise
                const double a = 1.0 - std::exp (-twoPi * juce::jmin (fc * 1.6, sr * 0.45) / sr), bb = 1.0 - std::exp (-twoPi * fc * 0.6 / sr);
                bpL += a * (r.bi() - bpL);
                bpB += bb * (bpL - bpB);
                double x = (bpL - bpB) * 2.5;
                if (kind == Riser && fl == 1)
                {
                    // shepard: octaves that fade in low and out high, so it seems to rise for ever (and faster near the end)
                    double sum = 0;
                    const double climb = std::pow (u, 1.4) * 3.0;
                    for (int h = 0; h < 6; ++h)
                    {
                        double pos = std::fmod (h + climb, 6.0) / 6.0;
                        const double f = 55.0 * std::pow (2.0, pitch) * std::pow (2.0, pos * 6.0);
                        ph[h] += twoPi * f / sr;
                        sum += std::sin (ph[h]) * std::sin (juce::MathConstants<double>::pi * pos);
                    }
                    x = x * 0.35 + sum * 0.4;
                }
                else if (kind == Riser && fl == 2)
                {
                    // a siren: one bright tone climbing steeply, with vibrato
                    const double f = 110.0 * std::pow (2.0, pitch) * std::pow (16.0, std::pow (u, 1.5)) * (1.0 + 0.015 * std::sin (twoPi * (5.0 + 6.0 * u) * u * L));
                    ph[0] += twoPi * f / sr;
                    ph[0] -= twoPi * std::floor (ph[0] / twoPi);
                    x = x * 0.3 + (ph[0] / juce::MathConstants<double>::pi - 1.0) * 0.45;
                }
                else if (kind == Riser)
                {
                    // a rising tone under it: three octaves up, a few harmonics
                    const double f = 55.0 * std::pow (2.0, pitch * 2.0) * std::pow (8.0, u);
                    double tone6 = 0;
                    for (int h = 0; h < 6; ++h) { ph[h] += twoPi * f * (h + 1) / sr; tone6 += std::sin (ph[h]) / (h + 1); }
                    x = x * (0.6 + 0.4 * (1.0 - body)) + tone6 * 0.35 * body;
                }
                if (kind == Riser && fl == 3)
                {
                    // a stutter: chopped faster and faster into the hit
                    const double rate = 4.0 * std::pow (8.0, u);
                    ph[7] += twoPi * rate / sr;
                    x *= std::sin (ph[7]) > 0.0 ? 1.0 : 0.05;
                }
                const float gl = (float) (env * std::cos ((pan + 1.0) * 0.785398) * 1.414), gr = (float) (env * std::sin ((pan + 1.0) * 0.785398) * 1.414);
                out.getWritePointer (0)[i] += (float) x * gl;
                out.getWritePointer (1)[i] += (float) x * gr;
            }
            // a riser stops dead (it lands on the downbeat): a short fade, no more
            if (kind == Riser)
                for (int ch = 0; ch < 2; ++ch)
                    for (int i = 0; i < (int) (0.01 * sr) && n - 1 - i >= 0; ++i) out.getWritePointer (ch)[n - 1 - i] *= (float) i / (float) (0.01 * sr);
            break;
        }
        case Reverse:
        {
            // a big hit in a big room, played backwards: it swells into the downbeat
            Hybrid hit = *this;
            hit.kind = fl == 1 ? Metal : fl == 2 ? Crack : fl == 3 ? Braam : Impact;
            hit.flavour = 0;
            hit.size = juce::jmax (size, 0.6f);
            hit.metal = juce::jmax (metal, 0.5f);
            hit.sub = 0.0f;
            hit.grit = 0.0f;
            juce::AudioBuffer<float> h;
            hit.render (sr, h);
            const int keep = juce::jmin (h.getNumSamples(), (int) ((1.2 + 2.6 * decay) * sr));
            make ((double) keep / sr + 0.05);
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < keep; ++i) out.getWritePointer (ch)[i] = h.getReadPointer (ch)[keep - 1 - i];
            tailFor = 0.0;
            break;
        }
        case Glitch:
        {
            make (0.9 + 0.8 * decay + tailFor * 0.3);
            double t = 0.0, gap = 0.09 + 0.08 * (1.0 - body);
            Mono blip;
            const int which = (int) (r.uni() * 3);
            if (which == 0) blip = plate (r, sr, 1200.0 + 2000.0 * tone, 10, 0.05, tone, 0.08, 0.3);
            else if (which == 1) { blip.assign ((size_t) (0.06 * sr), 0.0f); addNoise (blip, 0, r, sr, 1.0, 0.1, 25.0, 6000.0, 300.0); }
            else blip = subDrop (sr, 300.0 + 500.0 * tone, 60.0, 0.01, 0.06, 0.07);
            while (t < 0.75 + 0.7 * decay)
            {
                const float g = (float) r.range (0.5, 1.0);
                toStereo (blip, out, (int) (t * sr), g, (float) r.bi() * 0.8f);
                t += gap;
                gap = juce::jmax (0.012, gap * (r.uni() < 0.5 ? 0.72 : 1.0));
            }
            break;
        }
        case Gong:
        {
            // a gong or tam-tam: a dense low plate that blooms after the strike (bowed: it swells in)
            const double t = 2.5 + 7.0 * decay;
            make (juce::jmin (12.0, t + tailFor * 0.5));
            const double f0 = 45.0 * std::pow (3.0, (double) pitch);
            auto m = plate (r, sr, f0, fl == 1 ? 48 : 34, t, tone, len, fl == 2 ? 0.0 : 0.35);
            if (fl == 1)   // tam-tam: the crash of high partials blooming a moment after the hit
            {
                auto hiss = grains (r, sr, 600, juce::jmin (len - 0.3, 1.5 + 2.0 * decay), 1500.0, 9000.0, 0.15, 0.35, 0);
                for (size_t i = 0; i < m.size() && i < hiss.size(); ++i) m[i] += hiss[i] * 0.25f;
            }
            if (fl == 2)   // bowed: a slow swell
                for (size_t i = 0; i < m.size(); ++i) m[i] *= (float) std::pow (juce::jmin (1.0, (double) i / (sr * (0.4 + 1.2 * body))), 2.0);
            Mono hum = subDrop (sr, f0 * 1.05, f0, 0.3, t * 0.8, len);
            for (size_t i = 0; i < m.size() && i < hum.size(); ++i) m[i] += hum[i] * 0.5f * body;
            toStereo (m, out, 0, 0.9f, (float) r.bi() * 0.2f);
            break;
        }
        case Braam:
        {
            // the trailer horn: low brass, a swell, a growl
            const double t = 0.8 + 3.5 * decay;
            make (t + 0.4 + tailFor * 0.5);
            const double f0 = (fl == 1 ? 27.5 : 36.0) * std::pow (2.0, (double) pitch);
            auto m = braamStack (r, sr, f0, len, fl == 2 ? juce::jmin (1.0, tone + 0.5) : tone, 0.03 + 0.25 * body, t);
            auto m2 = braamStack (r, sr, f0 * 1.004, len, tone, 0.03 + 0.25 * body, t);
            if (fl == 2)   // a screech above it
            {
                auto s3 = braamStack (r, sr, f0 * 8.0, len, 1.0, 0.1, t * 0.7);
                for (size_t i = 0; i < m.size(); ++i) m[i] += s3[i] * 0.35f;
            }
            ensemble (m, m2, out, 0, sr, juce::jmax (2, nPlayers), 12.0, r, 0.8);
            if (sub > 0.01f || fl == 1) toStereo (subDrop (sr, f0 * 2.0, f0, 0.1, t, len), out, 0, 0.6f + sub * 0.4f, 0.0f);
            break;
        }
        case Thud:
        {
            // a close, dry, heavy knock: a fist on a road case, a padded kick
            const double t60 = 0.12 + 0.45 * decay;
            make (t60 + 0.3 + tailFor * 0.4);
            const double f0 = 42.0 * std::pow (2.2, (double) pitch);
            auto a = skin (r, sr, f0, t60, tone * 0.4, 0.15 + 0.2 * body, 0.6 + 0.4 * body, t60 + 0.25);
            auto b = skin (r, sr, f0 * 1.01, t60, tone * 0.4, 0.15 + 0.2 * body, 0.6 + 0.4 * body, t60 + 0.25);
            for (auto* m : { &a, &b }) addNoise (*m, 0, r, sr, 0.5, 0.2, 8.0, 900.0 + 1500.0 * tone, 40.0);
            ensemble (a, b, out, 0, sr, juce::jmax (1, nPlayers / 2), spread * 0.5, r, 0.3);
            break;
        }
        case Snap:
        {
            // a finger snap, a stick click: a tiny band of noise and a tick
            make (0.4 + tailFor * 0.6);
            Mono m ((size_t) (0.3 * sr), 0.0f);
            const double f = 1400.0 * std::pow (2.5, (double) pitch);
            addNoise (m, 0, r, sr, 1.0, 0.05, 12.0 + 40.0 * decay, f * 2.2, f * 0.7);
            addModes (m, 0, { { f, 0.5, 0.012 + 0.02 * decay }, { f * 1.7, 0.3, 0.01 } }, sr, 0.0, 0.0);
            auto m2 = m;
            ensemble (m, m2, out, 0, sr, nPlayers, 3.0 + 25.0 * players, r, 0.7);
            break;
        }
        case numKinds: break;
    }

    tilt (out, sr, tone);
    grind (out, juce::jmax ((double) grit, kind == Glitch ? 0.7 : 0.0), r);
    if (kind != Reverse) room (out, sr, size * (gateAt > 0 ? 1.4f : 1.0f), tone, roomMix * (kind == Sub ? 0.2 : kind == Thud ? 0.4 : gateAt > 0 ? 1.6 : 1.0));
    if (gateAt > 0.0)
    {
        // the eighties gated room: full and big, then shut
        const int at = (int) (gateAt * sr), rel = (int) (0.03 * sr);
        for (int ch = 0; ch < 2; ++ch)
        {
            auto* d = out.getWritePointer (ch);
            for (int i = at; i < out.getNumSamples(); ++i) d[i] *= i < at + rel ? 1.0f - (float) (i - at) / (float) rel : 0.0f;
        }
    }

    // no DC (a sub's or a skin's glide leaves some), the end fades, the peak sits at -1 dB
    const int n = out.getNumSamples();
    {
        const double a = std::exp (-twoPi * 18.0 / sr);
        for (int ch = 0; ch < 2; ++ch)
        {
            auto* d = out.getWritePointer (ch);
            double x1 = 0, y1 = 0;
            for (int i = 0; i < n; ++i) { const double y = d[i] - x1 + a * y1; x1 = d[i]; y1 = y; d[i] = (float) y; }
        }
    }
    const int fade = juce::jmin (n / 4, (int) (0.05 * sr));
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < fade; ++i) out.getWritePointer (ch)[n - 1 - i] *= (float) i / (float) fade;
    const float peak = out.getMagnitude (0, n);
    if (peak > 1.0e-6f) out.applyGain (0.89f / peak);
}

//==============================================================================
namespace
{
/** Kitsmith's sixteen pads, as a hybrid kit plays them (by default): the kind, its name, and a nudge. */
struct Slot { Hybrid::Kind kind; const char* label; float pitch, decay, players; };
const std::array<Slot, 16> slots { {
    { Hybrid::Impact,  "Impact",      0.45f, 0.45f, 0.4f },   // kick
    { Hybrid::Crack,   "Crack",       0.5f,  0.4f,  0.3f },   // snare
    { Hybrid::Pipe,    "Pipe",        0.4f,  0.4f,  0.0f },   // side stick
    { Hybrid::Stomp,   "Stomp",       0.45f, 0.5f,  0.7f },   // clap
    { Hybrid::Ticks,   "Ticks",       0.5f,  0.05f, 0.0f },   // hat closed
    { Hybrid::Shaker,  "Shaker",      0.5f,  0.3f,  0.2f },   // hat pedal
    { Hybrid::Scrape,  "Scrape",      0.5f,  0.45f, 0.0f },   // hat open
    { Hybrid::Taiko,   "Taiko High",  0.75f, 0.45f, 0.4f },   // tom 1
    { Hybrid::Taiko,   "Taiko Low",   0.35f, 0.55f, 0.5f },   // tom 2
    { Hybrid::Boom,    "War Drum",    0.35f, 0.6f,  0.6f },   // floor tom
    { Hybrid::Impact,  "Big Hit",     0.3f,  0.75f, 0.6f },   // crash
    { Hybrid::Anvil,   "Anvil",       0.4f,  0.5f,  0.0f },   // ride
    { Hybrid::Glitch,  "Glitch",      0.5f,  0.4f,  0.0f },   // ride bell
    { Hybrid::Reverse, "Reverse",     0.4f,  0.5f,  0.4f },   // china
    { Hybrid::Riser,   "Riser",       0.5f,  0.4f,  0.0f },   // splash
    { Hybrid::Sub,     "Sub Drop",    0.4f,  0.5f,  0.0f } } };  // cowbell

/** What may sit on each pad when the dice choose (the first is the usual). */
const std::array<std::vector<Hybrid::Kind>, 16>& choices()
{
    using H = Hybrid;
    static const std::array<std::vector<Hybrid::Kind>, 16> c { {
        { H::Impact, H::Boom, H::Impact, H::Stomp, H::Thud, H::Sub }, { H::Crack, H::Crack, H::Metal, H::Stomp, H::Snap },
        { H::Pipe, H::Metal, H::Anvil, H::Crack, H::Snap }, { H::Stomp, H::Crack, H::Stomp, H::Snap, H::Thud },
        { H::Ticks, H::Ticks, H::Shaker, H::Chain }, { H::Shaker, H::Chain, H::Ticks, H::Snap },
        { H::Scrape, H::Chain, H::Ticks, H::Scrape }, { H::Taiko, H::Tom, H::Taiko, H::Thud }, { H::Taiko, H::Tom, H::Boom }, { H::Boom, H::Taiko, H::Boom, H::Thud },
        { H::Impact, H::Impact, H::Metal, H::Boom, H::Gong, H::Braam }, { H::Anvil, H::Metal, H::Pipe, H::Gong }, { H::Glitch, H::Metal, H::Chain, H::Glitch, H::Snap },
        { H::Reverse, H::Whoosh, H::Reverse, H::Braam, H::Gong }, { H::Riser, H::Whoosh, H::Riser }, { H::Sub, H::Sub, H::Boom, H::Braam, H::Thud } } };
    return c;
}

Hybrid padSound (int pad, Hybrid::Kind kind, const Hybrid& c, Rng& r, float jitter, int flavour = -1)
{
    const auto& s = slots[(size_t) pad];
    Hybrid h = c;
    h.kind = kind;
    // the dice pick a variant too (a preset keeps the plain one unless it asks)
    h.flavour = flavour >= 0 ? juce::jmin (flavour, Hybrid::flavours (kind) - 1) : (int) (r.next() % (juce::uint32) Hybrid::flavours (kind));
    auto j = [&] (float v) { return juce::jlimit (0.0f, 1.0f, v + (float) r.bi() * jitter); };
    h.pitch = j (juce::jlimit (0.0f, 1.0f, s.pitch + (c.pitch - 0.5f)));
    h.decay = j (juce::jlimit (0.0f, 1.0f, s.decay + (c.decay - 0.5f)));
    h.players = j (juce::jlimit (0.0f, 1.0f, s.players * (0.4f + 1.2f * c.players)));
    h.tone = j (c.tone); h.body = j (c.body); h.size = j (c.size); h.grit = j (c.grit);
    // the pieces that are part of the groove stay tighter than the big hits
    if (pad >= 4 && pad <= 6) { h.size *= 0.6f; h.grit *= 0.6f; }
    if (pad == 1 || pad == 3) h.size *= 0.8f;
    if (kind == Hybrid::Impact && pad == 10) { h.size = juce::jmin (1.0f, h.size + 0.2f); h.metal = juce::jmin (1.0f, c.metal + 0.3f); h.sub = juce::jmin (1.0f, c.sub + 0.3f); }
    h.seed = (int) (r.next() % 100000u) + 1;
    return h;
}

/** Makes a pad a three-band stack: a low sound under it, a bright one over it, at crossovers that suit the pad. */
void bandUp (int pad, HybridKit::PadSound& ps, const Hybrid& c, Rng& r, bool dice)
{
    using H = Hybrid;
    static const std::vector<H::Kind> lows { H::Sub, H::Sub, H::Boom, H::Thud, H::Impact };
    static const std::vector<H::Kind> highsSnare { H::Crack, H::Snap, H::Metal, H::Ticks };
    static const std::vector<H::Kind> highsHit { H::Metal, H::Crack, H::Scrape, H::Anvil, H::Chain };
    const bool snareish = pad == 1 || pad == 2 || pad == 3;
    auto lowK = dice ? lows[(size_t) (r.next() % lows.size())] : (pad == 0 || pad == 10 ? H::Sub : H::Boom);
    auto hiK = snareish ? (dice ? highsSnare[(size_t) (r.next() % highsSnare.size())] : H::Crack)
                        : (dice ? highsHit[(size_t) (r.next() % highsHit.size())] : (pad == 0 ? H::Crack : H::Metal));
    if (lowK == ps.sound.kind) lowK = H::Sub;
    if (hiK == ps.sound.kind) hiK = H::Snap;
    auto lo = padSound (pad, lowK, c, r, dice ? 0.2f : 0.05f, dice ? -1 : 0);
    auto hi = padSound (pad, hiK, c, r, dice ? 0.2f : 0.05f, dice ? -1 : 0);
    lo.size *= 0.5f;   // the lows stay tight: the room lives in the mids and highs
    hi.decay *= 0.7f;
    if (hiK == H::Crack || hiK == H::Snap) hi.pitch = juce::jmin (1.0f, hi.pitch + 0.2f);
    ps.bands = { lo, ps.sound, hi };
    ps.xLo = (float) (snareish ? r.range (140.0, 260.0) : r.range (80.0, 180.0));
    ps.xHi = (float) (snareish ? r.range (2200.0, 5000.0) : r.range (1200.0, 3500.0));
}

HybridKit buildKit (const char* name, const char* blurb, const Hybrid& c, std::vector<std::pair<int, Hybrid::Kind>> swaps, int seed,
                    std::vector<std::pair<int, int>> flavoursOf = {}, std::vector<int> banded = {})
{
    HybridKit k;
    k.name = name; k.blurb = blurb;
    Rng r (seed);
    for (int i = 0; i < 16; ++i)
    {
        auto kind = slots[(size_t) i].kind;
        juce::String label = slots[(size_t) i].label;
        for (auto& [pad, kd] : swaps) if (pad == i) { kind = kd; label = Hybrid::kindNames()[(int) kd]; }
        if (i == 7 && kind == Hybrid::Tom) label = "Tom High";
        if (i == 8 && kind == Hybrid::Tom) label = "Tom Low";
        int fl = 0;
        for (auto& [pad, f] : flavoursOf) if (pad == i) fl = f;
        k.pads[(size_t) i] = { label, padSound (i, kind, c, r, 0.04f, fl) };
        if (fl > 0 && Hybrid::flavourName (kind, fl).isNotEmpty() && label == Hybrid::kindNames()[(int) kind])
            k.pads[(size_t) i].label = Hybrid::flavourName (kind, fl).substring (0, 1).toUpperCase() + Hybrid::flavourName (kind, fl).substring (1) + " " + label;
        if (std::find (banded.begin(), banded.end(), i) != banded.end()) bandUp (i, k.pads[(size_t) i], c, r, false);
    }
    return k;
}

Hybrid character (float tone, float body, float size, float grit, float decay, float players, float metal, float sub, float pitch = 0.5f)
{
    Hybrid h;
    h.tone = tone; h.body = body; h.size = size; h.grit = grit; h.decay = decay; h.players = players; h.metal = metal; h.sub = sub; h.pitch = pitch;
    return h;
}
} // namespace

const std::vector<HybridKit>& hybridKits()
{
    using H = Hybrid;
    static const std::vector<HybridKit> kits {
        buildKit ("Foundry", "Hammered steel and big skins in a warehouse", character (0.6f, 0.6f, 0.55f, 0.35f, 0.5f, 0.4f, 0.7f, 0.4f), { { 11, H::Anvil }, { 2, H::Metal } }, 11, {}, { 1 }),
        buildKit ("Siege", "War drums by the dozen in a vast hall", character (0.35f, 0.85f, 0.9f, 0.25f, 0.7f, 0.95f, 0.25f, 0.6f, 0.4f), { { 7, H::Boom }, { 1, H::Stomp } }, 12, {}, { 9 }),
        buildKit ("War Taiko", "A taiko ensemble: clean, wooden, huge", character (0.6f, 0.65f, 0.7f, 0.05f, 0.55f, 0.8f, 0.0f, 0.2f), { { 0, H::Taiko }, { 12, H::Tom }, { 15, H::Boom } }, 13),
        buildKit ("Rust Ensemble", "Junk metal and gritty skins, many hands", character (0.55f, 0.55f, 0.5f, 0.6f, 0.45f, 0.7f, 0.6f, 0.3f), { { 5, H::Chain }, { 12, H::Metal } }, 14),
        buildKit ("Titan", "Trailer impacts and sub drops", character (0.45f, 0.95f, 0.85f, 0.3f, 0.8f, 0.6f, 0.5f, 0.9f, 0.35f), { { 1, H::Impact }, { 13, H::Whoosh } }, 15, {}, { 0, 10 }),
        buildKit ("Pulse Engine", "Tight, dry and machined for driving grooves", character (0.75f, 0.45f, 0.15f, 0.5f, 0.25f, 0.15f, 0.5f, 0.35f, 0.55f), { { 0, H::Stomp }, { 7, H::Tom }, { 8, H::Tom } }, 16),
        buildKit ("Ritual", "Dark tribal skins and stomps by firelight", character (0.25f, 0.75f, 0.55f, 0.15f, 0.6f, 0.75f, 0.1f, 0.3f, 0.35f), { { 1, H::Stomp }, { 12, H::Shaker }, { 2, H::Tom } }, 17),
        buildKit ("Dystopia", "Bit-crushed, cold and broken", character (0.4f, 0.6f, 0.5f, 0.85f, 0.45f, 0.35f, 0.6f, 0.6f), { { 6, H::Glitch }, { 2, H::Glitch } }, 18),
        buildKit ("Hammerfall", "Anvils, pipes and bright metal", character (0.85f, 0.5f, 0.5f, 0.2f, 0.65f, 0.3f, 0.9f, 0.25f, 0.6f), { { 1, H::Metal }, { 3, H::Pipe }, { 12, H::Anvil } }, 19),
        buildKit ("Cinder", "Small room, blown speakers", character (0.45f, 0.6f, 0.25f, 0.7f, 0.35f, 0.3f, 0.4f, 0.4f), { { 13, H::Glitch } }, 20),
        buildKit ("Collapse", "Swells, risers and reversed hits for builds", character (0.5f, 0.7f, 0.9f, 0.3f, 0.75f, 0.5f, 0.6f, 0.6f), { { 6, H::Whoosh }, { 12, H::Reverse }, { 2, H::Riser } }, 21),
        buildKit ("Ironclad", "Punchy metal snares and tight toms", character (0.7f, 0.6f, 0.35f, 0.4f, 0.35f, 0.25f, 0.8f, 0.4f), { { 7, H::Tom }, { 8, H::Tom }, { 9, H::Tom } }, 22),
        buildKit ("Monolith", "Slow, enormous and very long", character (0.3f, 1.0f, 1.0f, 0.2f, 1.0f, 0.7f, 0.4f, 0.8f, 0.25f), { { 1, H::Boom }, { 3, H::Boom } }, 23),
        buildKit ("Scrapyard", "Pipes, chains, sheet metal: a junkyard kit", character (0.65f, 0.4f, 0.4f, 0.45f, 0.45f, 0.4f, 0.8f, 0.2f, 0.55f), { { 0, H::Metal }, { 5, H::Chain }, { 11, H::Pipe }, { 7, H::Metal } }, 24),
        buildKit ("Thunderhead", "Storm-sized war drums with metal cracks", character (0.5f, 0.9f, 0.8f, 0.35f, 0.7f, 0.85f, 0.45f, 0.7f, 0.4f), { { 1, H::Crack }, { 12, H::Whoosh } }, 25, {}, { 1, 10 }),
        buildKit ("Neon Riot", "Hybrid trap: subs, glitches and claps", character (0.7f, 0.7f, 0.3f, 0.55f, 0.4f, 0.4f, 0.3f, 1.0f, 0.5f), { { 0, H::Sub }, { 1, H::Crack }, { 3, H::Crack }, { 7, H::Glitch } }, 26, {}, { 1 }),
        buildKit ("Braam Factory", "Brass braams, doom impacts and gongs: the trailer horn section", character (0.45f, 0.9f, 0.85f, 0.35f, 0.75f, 0.6f, 0.5f, 0.8f, 0.35f),
                  { { 10, H::Braam }, { 13, H::Reverse }, { 11, H::Gong }, { 15, H::Braam } }, 27, { { 0, 3 }, { 10, 0 }, { 13, 3 }, { 15, 1 }, { 11, 1 } }, { 0, 10 }),
        buildKit ("808 Underworld", "Hybrid trap from below: 808 subs, claps, digital ticks", character (0.65f, 0.75f, 0.3f, 0.45f, 0.5f, 0.3f, 0.3f, 1.0f, 0.45f),
                  { { 0, H::Sub }, { 3, H::Crack }, { 2, H::Snap }, { 9, H::Sub } }, 28, { { 0, 1 }, { 3, 1 }, { 4, 1 }, { 9, 5 }, { 15, 2 }, { 14, 3 } }, { 3 }),
        buildKit ("Gong Temple", "Gongs, tam-tams, rimmed taikos and a bowed swell", character (0.45f, 0.7f, 0.85f, 0.05f, 0.8f, 0.6f, 0.6f, 0.3f, 0.4f),
                  { { 10, H::Gong }, { 11, H::Gong }, { 12, H::Gong }, { 2, H::Snap } }, 29, { { 7, 1 }, { 8, 1 }, { 10, 1 }, { 12, 2 }, { 9, 2 } }),
        buildKit ("Gated Arena", "Eighties-sized: gated cracks and impacts, flammed toms", character (0.6f, 0.65f, 0.75f, 0.25f, 0.4f, 0.35f, 0.3f, 0.4f, 0.5f),
                  { { 7, H::Tom }, { 8, H::Tom }, { 9, H::Tom } }, 30, { { 0, 2 }, { 1, 3 }, { 3, 1 }, { 7, 3 }, { 8, 3 }, { 9, 3 }, { 10, 2 } }, { 1, 9 }),
        buildKit ("Wobble Pit", "Sub wobbles, growls and whomps under stomps and glitches", character (0.55f, 0.8f, 0.35f, 0.55f, 0.6f, 0.3f, 0.4f, 1.0f, 0.4f),
                  { { 0, H::Sub }, { 8, H::Sub }, { 9, H::Sub }, { 1, H::Stomp } }, 31, { { 0, 4 }, { 8, 2 }, { 9, 5 }, { 15, 3 }, { 14, 1 }, { 1, 2 } }),
        buildKit ("Knuckle", "Dry, close and heavy: thuds, snaps and knocks", character (0.4f, 0.8f, 0.1f, 0.3f, 0.3f, 0.2f, 0.2f, 0.3f, 0.45f),
                  { { 0, H::Thud }, { 1, H::Snap }, { 3, H::Snap }, { 7, H::Thud }, { 8, H::Thud } }, 32) };
    return kits;
}

HybridKit diceHybridKit (juce::Random& jr)
{
    Rng r (jr.nextInt (1 << 30));
    Hybrid c = character ((float) r.uni(), (float) r.range (0.35, 1.0), (float) r.uni(), (float) (r.uni() * r.uni()), (float) r.range (0.2, 0.9),
                          (float) r.uni(), (float) r.uni(), (float) r.uni(), (float) r.range (0.3, 0.7));
    HybridKit k;
    static const char* adj[] { "Iron", "Ash", "Black", "Steel", "Ember", "Grave", "Storm", "Void", "Rust", "Titan", "Bone", "Chrome" };
    static const char* noun[] { "Forge", "Legion", "March", "Engine", "Rite", "Siege", "Pulse", "Hammer", "Tide", "Citadel", "Furnace", "Machine" };
    k.name = juce::String (adj[r.next() % 12]) + " " + noun[r.next() % 12];
    k.blurb = "A hybrid kit from the dice";
    for (int i = 0; i < 16; ++i)
    {
        const auto& opts = choices()[(size_t) i];
        const auto kind = r.uni() < 0.45 ? opts[0] : opts[(size_t) (r.next() % opts.size())];
        const juce::String label = kind == slots[(size_t) i].kind ? juce::String (slots[(size_t) i].label) : Hybrid::kindNames()[(int) kind];
        k.pads[(size_t) i] = { label, padSound (i, kind, c, r, 0.1f), {}, 160.0f, 2800.0f };
        const bool bandable = i <= 3 || (i >= 7 && i <= 10);
        if (bandable && r.uni() < 0.4) bandUp (i, k.pads[(size_t) i], c, r, true);
    }
    return k;
}

juce::StringArray HybridKit::PadSound::sources() const
{
    juce::StringArray s;
    if (bands.empty()) s.add (sound.toSource());
    for (auto& b : bands) s.add (b.toSource());
    return s;
}

HybridKit::PadSound diceHybridPadSound (int pad, juce::Random& jr, const Hybrid* ch)
{
    HybridKit::PadSound ps;
    ps.sound = diceHybridPad (pad, jr, ch);
    ps.label = Hybrid::kindNames()[(int) ps.sound.kind];
    Rng r (jr.nextInt (1 << 30));
    const bool bandable = pad <= 3 || (pad >= 7 && pad <= 10);
    if (bandable && r.uni() < 0.4)
    {
        bandUp (pad, ps, ch != nullptr ? *ch : ps.sound, r, true);
        ps.label << " Stack";
    }
    return ps;
}

Hybrid diceHybridPad (int pad, juce::Random& jr, const Hybrid* ch)
{
    Rng r (jr.nextInt (1 << 30));
    pad = juce::jlimit (0, 15, pad);
    Hybrid c = ch != nullptr ? *ch : character ((float) r.uni(), (float) r.range (0.3, 1.0), (float) r.uni(), (float) (r.uni() * r.uni()), (float) r.range (0.2, 0.9),
                                                 (float) r.uni(), (float) r.uni(), (float) r.uni());
    const auto& opts = choices()[(size_t) pad];
    // a pad re-roll moves further than a kit's own spread: wider jitter, and any variant of any kind that fits
    return padSound (pad, opts[(size_t) (r.next() % opts.size())], c, r, ch != nullptr ? 0.3f : 0.05f);
}
} // namespace ts::kit
