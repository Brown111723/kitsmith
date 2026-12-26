#include "KitDesign.h"
#include "Kitsmith.h"
#include <KitsmithData.h>
#include <juce_dsp/juce_dsp.h>

namespace ts::kit
{
namespace
{
constexpr double twoPi = juce::MathConstants<double>::twoPi;

struct Rng
{
    juce::uint32 s;
    explicit Rng (int seed) : s ((juce::uint32) seed * 2654435761u + 0x6d2b79f5u) { s |= 1u; next(); next(); }
    juce::uint32 next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    double uni() { return (double) (next() >> 8) / 16777216.0; }
    double bi() { return uni() * 2.0 - 1.0; }
    double range (double a, double b) { return a + (b - a) * uni(); }
};

/** Biquad, direct form II transposed, for offline tone shaping. */
struct Bq
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    static Bq shelf (double sr, double hz, double gainDb, bool high)
    {
        Bq b;
        const double A = std::pow (10.0, gainDb / 40.0), w = twoPi * hz / sr, cs = std::cos (w), sn = std::sin (w);
        const double al = sn / 2.0 * std::sqrt (2.0), sq = 2.0 * std::sqrt (A) * al, s = high ? -1.0 : 1.0;
        const double a0 = (A + 1) + s * (A - 1) * cs + sq;
        b.b0 = A * ((A + 1) - s * (A - 1) * cs + sq) / a0;
        b.b1 = s * 2 * A * ((A - 1) - s * (A + 1) * cs) / a0;
        b.b2 = A * ((A + 1) - s * (A - 1) * cs - sq) / a0;
        b.a1 = -s * 2 * ((A - 1) + s * (A + 1) * cs) / a0;
        b.a2 = ((A + 1) + s * (A - 1) * cs - sq) / a0;
        return b;
    }
    static Bq lowpass (double sr, double hz, double q = 0.707)
    {
        Bq b;
        const double w = twoPi * juce::jmin (hz, sr * 0.45) / sr, al = std::sin (w) / (2.0 * q), cs = std::cos (w), a0 = 1 + al;
        b.b0 = (1 - cs) / 2 / a0; b.b1 = (1 - cs) / a0; b.b2 = b.b0; b.a1 = -2 * cs / a0; b.a2 = (1 - al) / a0;
        return b;
    }
    static Bq highpass (double sr, double hz, double q = 0.707)
    {
        Bq b;
        const double w = twoPi * juce::jmin (hz, sr * 0.45) / sr, al = std::sin (w) / (2.0 * q), cs = std::cos (w), a0 = 1 + al;
        b.b0 = (1 + cs) / 2 / a0; b.b1 = -(1 + cs) / a0; b.b2 = b.b0; b.a1 = -2 * cs / a0; b.a2 = (1 - al) / a0;
        return b;
    }
    static Bq peak (double sr, double hz, double gainDb, double q)
    {
        Bq b;
        const double A = std::pow (10.0, gainDb / 40.0), w = twoPi * juce::jmin (hz, sr * 0.45) / sr, al = std::sin (w) / (2.0 * q), a0 = 1 + al / A;
        b.b0 = (1 + al * A) / a0; b.b1 = -2 * std::cos (w) / a0; b.b2 = (1 - al * A) / a0; b.a1 = b.b1; b.a2 = (1 - al / A) / a0;
        return b;
    }
    double run (double x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    void apply (float* d, int n) { for (int i = 0; i < n; ++i) d[i] = (float) run (d[i]); }
};

void applyBq (juce::AudioBuffer<float>& b, const Bq& proto)
{
    for (int ch = 0; ch < b.getNumChannels(); ++ch) { Bq q = proto; q.apply (b.getWritePointer (ch), b.getNumSamples()); }
}

/** Reads src (any rate) at a ratio into dst from `at`, adding with gains: one player of an ensemble. */
void addResampled (const juce::AudioBuffer<float>& src, juce::AudioBuffer<float>& dst, double at, double ratio, float gl, float gr)
{
    const int n = dst.getNumSamples(), sn = src.getNumSamples();
    const float* s0 = src.getReadPointer (0);
    const float* s1 = src.getNumChannels() > 1 ? src.getReadPointer (1) : s0;
    auto* L = dst.getWritePointer (0);
    auto* R = dst.getWritePointer (1);
    const int start = (int) std::ceil (at);
    double pos = ((double) start - at) * ratio;
    for (int i = juce::jmax (0, start); i < n; ++i, pos += ratio)
    {
        const int k = (int) pos;
        if (k + 1 >= sn) break;
        const float fr = (float) (pos - k);
        L[i] += (s0[k] + (s0[k + 1] - s0[k]) * fr) * gl;
        R[i] += (s1[k] + (s1[k + 1] - s1[k]) * fr) * gr;
    }
}

/** FFT convolution of one channel with an impulse (offline, one big transform). */
std::vector<float> convolve (const float* x, int nx, const std::vector<float>& h)
{
    const int ny = nx + (int) h.size() - 1;
    int order = 1;
    while ((1 << order) < ny) ++order;
    const int size = 1 << order;
    juce::dsp::FFT fft (order);
    std::vector<float> a ((size_t) size * 2, 0.0f), b ((size_t) size * 2, 0.0f);
    std::copy (x, x + nx, a.begin());
    std::copy (h.begin(), h.end(), b.begin());
    fft.performRealOnlyForwardTransform (a.data());
    fft.performRealOnlyForwardTransform (b.data());
    for (int i = 0; i <= size / 2; ++i)
    {
        const float ar = a[(size_t) (2 * i)], ai = a[(size_t) (2 * i + 1)], br = b[(size_t) (2 * i)], bi = b[(size_t) (2 * i + 1)];
        a[(size_t) (2 * i)] = ar * br - ai * bi;
        a[(size_t) (2 * i + 1)] = ar * bi + ai * br;
    }
    fft.performRealOnlyInverseTransform (a.data());
    a.resize ((size_t) ny);
    return a;
}
} // namespace

//==============================================================================
const std::vector<PercEntry>& percBank()
{
    static const std::vector<PercEntry> bank = []
    {
        std::vector<PercEntry> out;
        auto readBank = [&out] (const char* p, size_t total)
        {
            if (total < 8 || std::memcmp (p, "KPB1", 4) != 0) return;
            size_t at = 4;
            auto u16 = [&] { const auto v = (juce::uint16) ((juce::uint8) p[at] | ((juce::uint8) p[at + 1] << 8)); at += 2; return v; };
            auto u32 = [&] { juce::uint32 v = 0; for (int k = 0; k < 4; ++k) v |= (juce::uint32) (juce::uint8) p[at + (size_t) k] << (8 * k); at += 4; return v; };
            auto str = [&] { const auto n = u16(); juce::String s = juce::String::fromUTF8 (p + at, (int) n); at += n; return s; };
            const auto count = u32();
            for (juce::uint32 i = 0; i < count && at < total; ++i)
            {
                PercEntry e;
                e.name = str();
                e.kind = str();
                e.size = u32();
                e.data = p + at;
                at += e.size;
                if (at > total) break;
                out.push_back (e);
            }
        };
        // the orchestral percussion (VSCO 2 CE), then the rock kit (the Salamander Drumkit)
        readBank (KitsmithData::KitsmithPercussion_bin, (size_t) KitsmithData::KitsmithPercussion_binSize);
        readBank (KitsmithData::KitsmithDrums_bin, (size_t) KitsmithData::KitsmithDrums_binSize);
        return out;
    }();
    return bank;
}

juce::StringArray percNames (const juce::String& kind)
{
    juce::StringArray s;
    for (auto& e : percBank()) if (kind.isEmpty() || e.kind == kind) s.add (e.name);
    return s;
}

bool loadPerc (const juce::String& name, juce::AudioBuffer<float>& out, double& rate)
{
    for (auto& e : percBank())
    {
        if (! e.name.equalsIgnoreCase (name)) continue;
        juce::FlacAudioFormat flac;
        std::unique_ptr<juce::AudioFormatReader> r (flac.createReaderFor (new juce::MemoryInputStream (e.data, e.size, false), true));
        if (r == nullptr) return false;
        out.setSize (juce::jlimit (1, 2, (int) r->numChannels), (int) r->lengthInSamples);
        r->read (&out, 0, (int) r->lengthInSamples, 0, true, true);
        rate = r->sampleRate;
        return true;
    }
    return false;
}

//==============================================================================
void hall (juce::AudioBuffer<float>& buf, double sr, float size, float bright, float mix, int seed)
{
    if (mix <= 0.001f || buf.getNumSamples() == 0) return;
    if (buf.getNumChannels() < 2)
    {
        juce::AudioBuffer<float> st (2, buf.getNumSamples());
        st.copyFrom (0, 0, buf, 0, 0, buf.getNumSamples());
        st.copyFrom (1, 0, buf, 0, 0, buf.getNumSamples());
        buf = std::move (st);
    }
    Rng r (seed);
    size = juce::jlimit (0.0f, 1.0f, size);
    const double t60 = 0.35 + 5.2 * std::pow ((double) size, 1.4);
    const int len = (int) (sr * juce::jmin (7.0, t60 * 1.15 + 0.05));
    const double pre = 0.004 + 0.03 * size;
    const double onset = 0.002 + 0.025 * size;   // the diffuse tail fades in
    std::vector<float> ir[2];
    for (int ch = 0; ch < 2; ++ch)
    {
        auto& h = ir[ch];
        h.assign ((size_t) len, 0.0f);
        // the tail: noise in three bands, each dying at its own rate (the highs first)
        Bq lp = Bq::lowpass (sr, 280.0), hp = Bq::highpass (sr, 3500.0);
        const double tLow = t60 * 1.25, tMid = t60, tHigh = t60 * (0.3 + 0.45 * bright);
        for (int i = (int) (pre * sr); i < len; ++i)
        {
            const double t = (double) i / sr - pre;
            const double n = r.bi();
            const double lo = lp.run (n), hi = hp.run (n), mid = n - lo - hi;
            const double fade = juce::jmin (1.0, t / onset);
            const double v = lo * std::exp (-6.907755 * t / tLow) * 1.6 + mid * std::exp (-6.907755 * t / tMid)
                           + hi * std::exp (-6.907755 * t / tHigh) * (0.5 + 0.7 * bright);
            h[(size_t) i] = (float) (v * fade);
        }
        // early reflections: the walls, a little different on each side
        for (int k = 0; k < 14; ++k)
        {
            const double d = pre * 0.5 + (0.003 + r.uni() * (0.012 + 0.07 * size));
            const int at = (int) (d * sr);
            if (at < len) h[(size_t) at] += (float) (r.range (0.25, 0.8) * (r.uni() < 0.5 ? -1.0 : 1.0) * std::exp (-d * 12.0));
        }
    }
    // the impulse's energy to one, so the mix means the same at any size
    double e = 0;
    for (auto& h : ir) for (float v : h) e += (double) v * v;
    const float norm = (float) (1.0 / std::sqrt (juce::jmax (1.0e-9, e * 0.5)));
    const int n = buf.getNumSamples();
    juce::AudioBuffer<float> out (2, n + len);
    out.clear();
    for (int ch = 0; ch < 2; ++ch)
    {
        auto wet = convolve (buf.getReadPointer (ch), n, ir[ch]);
        auto* o = out.getWritePointer (ch);
        const float* d = buf.getReadPointer (ch);
        for (int i = 0; i < n; ++i) o[i] = d[i];
        for (size_t i = 0; i < wet.size() && (int) i < n + len; ++i) o[i] += wet[i] * norm * mix;
    }
    // trim the silent end
    int last = n + len - 1;
    const float floor = out.getMagnitude (0, n + len) * 0.0003f;
    while (last > n && std::abs (out.getSample (0, last)) < floor && std::abs (out.getSample (1, last)) < floor) --last;
    out.setSize (2, last + 1, true);
    buf = std::move (out);
}

//==============================================================================
juce::String Designed::toSource() const
{
    juce::String s = "designed:";
    for (float v : { players, spread, tune, punch, grit, tone, room, sub, crush, width, length }) s << juce::String (v, 3) << ",";
    s << (reverse ? 1 : 0) << "," << seed << "|" << base;
    return s;
}

bool Designed::fromSource (const juce::String& s, Designed& d)
{
    if (! s.startsWith ("designed:")) return false;
    const auto body = s.fromFirstOccurrenceOf ("designed:", false, false);
    d.base = body.fromFirstOccurrenceOf ("|", false, false);
    const auto v = juce::StringArray::fromTokens (body.upToFirstOccurrenceOf ("|", false, false), ",", "");
    auto f = [&] (int i, float def, float lo = 0.0f, float hi = 1.0f) { return i < v.size() ? juce::jlimit (lo, hi, v[i].getFloatValue()) : def; };
    d.players = f (0, 0); d.spread = f (1, 0.3f); d.tune = f (2, 0, -24, 24); d.punch = f (3, 0.5f); d.grit = f (4, 0); d.tone = f (5, 0.5f);
    d.room = f (6, 0.3f); d.sub = f (7, 0); d.crush = f (8, 0); d.width = f (9, 0.5f); d.length = f (10, 1.0f, 0.05f, 1.0f);
    d.reverse = v.size() > 11 && v[11].getIntValue() != 0;
    d.seed = v.size() > 12 ? v[12].getIntValue() : 1;
    return d.base.isNotEmpty();
}

juce::String Designed::describe() const
{
    juce::String b = base.startsWith ("perc:") ? base.substring (5) : base.startsWith ("bank:") ? base.fromLastOccurrenceOf ("/", false, false) : base.startsWith ("hybrid:") ? juce::String ("hybrid ") + base.fromFirstOccurrenceOf ("hybrid:", false, false).upToFirstOccurrenceOf (":", false, false)
                   : base.startsWith ("synth:") ? juce::String ("synth ") + base.fromFirstOccurrenceOf ("synth:", false, false).upToFirstOccurrenceOf (":", false, false)
                   : juce::File (base).getFileNameWithoutExtension();
    const int n = 1 + juce::roundToInt (players * 7.0f);
    if (n > 1) b << " x" << n;
    juce::StringArray w;
    if (grit > 0.6f) w.add ("crushed"); else if (grit > 0.3f) w.add ("gritty");
    if (crush > 0.3f) w.add ("lo-fi");
    if (sub > 0.4f) w.add ("sub");
    if (room > 0.75f) w.add ("huge hall"); else if (room > 0.45f) w.add ("hall"); else if (room < 0.12f) w.add ("dry");
    if (reverse) w.add ("reversed");
    return b + (w.isEmpty() ? juce::String() : ", " + w.joinIntoString (", "));
}

void Designed::render (double sr, juce::AudioBuffer<float>& out) const
{
    Rng r (seed);
    // the base, at this rate
    auto src = loadSample (base);
    if (src == nullptr || src->audio.getNumSamples() < 8) { out.setSize (2, 64); out.clear(); return; }
    const auto& a = src->audio;
    const double baseRatio = src->rate / sr * std::pow (2.0, tune / 12.0);
    const int keep = juce::jmax (64, (int) (a.getNumSamples() * juce::jlimit (0.05f, 1.0f, length)));
    juce::AudioBuffer<float> dry (a.getNumChannels(), keep);
    for (int ch = 0; ch < a.getNumChannels(); ++ch) dry.copyFrom (ch, 0, a, ch, 0, keep);
    if (length < 0.999f)
    {
        const int fade = juce::jmin (keep / 3, (int) (0.03 * src->rate));
        for (int ch = 0; ch < dry.getNumChannels(); ++ch) dry.applyGainRamp (ch, keep - fade, fade, 1.0f, 0.0f);
    }
    const int nPlayers = 1 + juce::roundToInt (players * 7.0f);
    const double spreadMs = 4.0 + 34.0 * spread * (nPlayers > 1 ? 1.0 : 0.0);
    const int outLen = (int) ((double) keep / baseRatio * 1.04 + spreadMs * 0.001 * sr + sr * 0.05) + 16;
    juce::AudioBuffer<float> mixb (2, outLen);
    mixb.clear();
    // the ensemble: each player a little late, a little out of tune, somewhere across the stage
    for (int p = 0; p < nPlayers; ++p)
    {
        const double delay = p == 0 ? 0.0 : r.uni() * spreadMs * 0.001 * sr;
        const double detune = p == 0 ? 1.0 : std::pow (2.0, r.bi() * (0.08 + 0.35 * spread) / 12.0);
        const double gain = (p == 0 ? 1.0 : r.range (0.5, 0.9)) / std::sqrt ((double) nPlayers) * (nPlayers > 1 ? 1.35 : 1.0);
        const double pan = nPlayers == 1 ? 0.0 : juce::jlimit (-1.0, 1.0, (p == 0 ? 0.0 : r.bi()) * width);
        const float gl = (float) (gain * std::cos ((pan + 1.0) * juce::MathConstants<double>::pi * 0.25) * 1.414);
        const float gr = (float) (gain * std::sin ((pan + 1.0) * juce::MathConstants<double>::pi * 0.25) * 1.414);
        addResampled (dry, mixb, delay, baseRatio * detune, gl, gr);
    }
    const int n = mixb.getNumSamples();
    // the sub: the same hit an octave down, only its lows
    if (sub > 0.01f)
    {
        juce::AudioBuffer<float> low (2, n);
        low.clear();
        addResampled (dry, low, 0.0, baseRatio * 0.5, 1.0f, 1.0f);
        applyBq (low, Bq::lowpass (sr, 110.0, 0.8));
        applyBq (low, Bq::lowpass (sr, 110.0, 0.6));
        for (int ch = 0; ch < 2; ++ch)
        {
            // mono, under everything
            auto* d = mixb.getWritePointer (ch);
            const float* l0 = low.getReadPointer (0);
            const float* l1 = low.getReadPointer (1);
            for (int i = 0; i < n; ++i) d[i] += 0.5f * (l0[i] + l1[i]) * sub * 2.2f;
        }
    }
    // the tone tilt and the scoop that makes big drums sit
    applyBq (mixb, Bq::shelf (sr, 280.0, (0.5 - tone) * 8.0, false));
    applyBq (mixb, Bq::shelf (sr, 3200.0, (tone - 0.5) * 12.0, true));
    applyBq (mixb, Bq::peak (sr, 420.0, -2.5 * punch, 0.9));
    applyBq (mixb, Bq::highpass (sr, 24.0));
    // punch: the attack pushed up against the body, then a parallel smash underneath
    if (punch > 0.01f)
    {
        float fast = 0, slow = 0, env = 0;
        const float fa = std::exp (-1.0f / (float) (0.0006 * sr)), fr = std::exp (-1.0f / (float) (0.015 * sr));
        const float sa = std::exp (-1.0f / (float) (0.018 * sr)), sr2 = std::exp (-1.0f / (float) (0.2 * sr));
        const float ca = std::exp (-1.0f / (float) (0.0015 * sr)), cr = std::exp (-1.0f / (float) (0.12 * sr));
        float peak = mixb.getMagnitude (0, n);
        if (peak < 1.0e-6f) peak = 1.0f;
        auto* L = mixb.getWritePointer (0);
        auto* R = mixb.getWritePointer (1);
        for (int i = 0; i < n; ++i)
        {
            const float lvl = (std::abs (L[i]) + std::abs (R[i])) / peak;
            fast = lvl > fast ? lvl + fa * (fast - lvl) : lvl + fr * (fast - lvl);
            slow = lvl > slow ? lvl + sa * (slow - lvl) : lvl + sr2 * (slow - lvl);
            const float att = juce::jlimit (0.0f, 1.0f, (fast - slow) / (fast + 1.0e-5f));
            const float g = 1.0f + punch * 2.2f * att;
            env = lvl > env ? lvl + ca * (env - lvl) : lvl + cr * (env - lvl);
            const float smash = env > 0.06f ? std::pow (0.06f / env, 0.85f) : 1.0f;
            const float pl = std::tanh (L[i] / peak * smash * 6.0f) * peak, pr = std::tanh (R[i] / peak * smash * 6.0f) * peak;
            L[i] = L[i] * g + pl * punch * 0.45f;
            R[i] = R[i] * g + pr * punch * 0.45f;
        }
    }
    // grit: an analog-style drive, harder as it goes (the highs softened after it)
    if (grit > 0.01f)
    {
        float peak = juce::jmax (1.0e-6f, mixb.getMagnitude (0, n));
        const float drive = 1.0f + grit * grit * 18.0f, norm = 1.0f / std::tanh (drive);
        for (int ch = 0; ch < 2; ++ch)
        {
            auto* d = mixb.getWritePointer (ch);
            for (int i = 0; i < n; ++i)
            {
                const float x = d[i] / peak;
                const float y = std::tanh (x * drive + 0.15f * grit * x * x) * norm;
                d[i] = (x + (y - x) * juce::jmin (1.0f, grit * 1.6f)) * peak;
            }
        }
        applyBq (mixb, Bq::lowpass (sr, 16000.0 - 9000.0 * grit, 0.6));
        applyBq (mixb, Bq::highpass (sr, 22.0));
    }
    if (crush > 0.01f)
    {
        const float peak = juce::jmax (1.0e-6f, mixb.getMagnitude (0, n));
        const double bits = 14.0 - crush * 10.0, q = std::pow (2.0, bits - 1.0);
        const int hold = 1 + (int) (crush * crush * 10.0);
        for (int ch = 0; ch < 2; ++ch)
        {
            auto* d = mixb.getWritePointer (ch);
            float held = 0;
            for (int i = 0; i < n; ++i)
            {
                if (i % hold == 0) held = (float) (std::round (d[i] / peak * q) / q) * peak;
                d[i] = d[i] + (held - d[i]) * juce::jmin (1.0f, crush * 1.5f);
            }
        }
    }
    // the hall
    hall (mixb, sr, room, tone, room < 0.02f ? 0.0f : 0.05f + 0.33f * room * room + 0.1f * room, seed);
    // glue: a slow-attack compressor over the lot (the hit stays sharp, the room comes up)
    {
        const int m = mixb.getNumSamples();
        float peak = juce::jmax (1.0e-6f, mixb.getMagnitude (0, m));
        float env = 0;
        const float att = std::exp (-1.0f / (float) (0.03 * sr)), rel = std::exp (-1.0f / (float) (0.3 * sr));
        auto* L = mixb.getWritePointer (0);
        auto* R = mixb.getWritePointer (1);
        for (int i = 0; i < m; ++i)
        {
            const float lvl = juce::jmax (std::abs (L[i]), std::abs (R[i])) / peak;
            env = lvl > env ? lvl + att * (env - lvl) : lvl + rel * (env - lvl);
            const float g = env > 0.35f ? std::pow (0.35f / env, 0.35f) : 1.0f;
            L[i] *= g; R[i] *= g;
        }
    }
    if (reverse)
        for (int ch = 0; ch < 2; ++ch)
        {
            auto* d = mixb.getWritePointer (ch);
            std::reverse (d, d + mixb.getNumSamples());
        }
    // no DC, ends faded, the peak at -1 dB
    const int m = mixb.getNumSamples();
    applyBq (mixb, Bq::highpass (sr, 18.0, 0.6));
    const int fade = juce::jmin (m / 4, (int) (0.04 * sr));
    for (int ch = 0; ch < 2; ++ch)
    {
        mixb.applyGainRamp (ch, m - fade, fade, 1.0f, 0.0f);
        if (reverse) mixb.applyGainRamp (ch, 0, juce::jmin (m / 4, (int) (0.01 * sr)), 0.0f, 1.0f);
    }
    const float pk = mixb.getMagnitude (0, m);
    if (pk > 1.0e-6f) mixb.applyGain (0.89f / pk);
    out = std::move (mixb);
}

//==============================================================================
namespace
{
using FT = Fx::Type;
DesignedKit::FxDef fx (FT t, float k0, float k1, float k2, float k3, float mix = 1.0f) { DesignedKit::FxDef f; f.type = t; f.k[0] = k0; f.k[1] = k1; f.k[2] = k2; f.k[3] = k3; f.mix = mix; return f; }

/** A kit's character: how every pad on it is processed. */
struct Character
{
    float players, spread, punch, grit, tone, room, sub, crush, width, tune;
    int variant;          // which recordings it reaches for
    const char* chain;
    float punish, twist;
};

juce::String des (const juce::String& base, const Character& c, int seed, float players, float room, float extraGrit = 0.0f, float tune = 0.0f,
                  float sub = -1.0f, bool reverse = false, float length = 1.0f, float punchMul = 1.0f)
{
    Designed d;
    d.base = base;
    d.players = juce::jlimit (0.0f, 1.0f, players);
    d.spread = c.spread;
    d.tune = c.tune + tune;
    d.punch = juce::jlimit (0.0f, 1.0f, c.punch * punchMul);
    d.grit = juce::jlimit (0.0f, 1.0f, c.grit + extraGrit);
    d.tone = c.tone;
    d.room = juce::jlimit (0.0f, 1.0f, room);
    d.sub = sub >= 0.0f ? sub : c.sub;
    d.crush = c.crush;
    d.width = c.width;
    d.length = length;
    d.reverse = reverse;
    d.seed = seed;
    return d.toSource();
}

juce::String perc (const char* name) { return juce::String ("perc:") + name; }

/** The sixteen pads in a character: recorded drums (chosen by variant) designed into ensembles and rooms,
    with synthesised and hybrid layers where they help (a kick's click and sub, a snare's crack). */
DesignedKit build (const char* name, const char* blurb, const Character& c, int seed, bool dice = false)
{
    DesignedKit k;
    k.name = name; k.blurb = blurb; k.masterChain = c.chain; k.punish = c.punish; k.twist = c.twist;
    Rng r (seed);
    auto s = [&] { return (int) (r.next() % 90000u) + 1; };
    const int v = c.variant;
    using L = DesignedKit::Layer;
    auto pad = [&] (int i, const char* label, std::vector<L> layers, std::vector<DesignedKit::FxDef> f = {}, int mode = 0, float vol = 0.0f)
    {
        auto& p = k.pads[(size_t) i];
        p.label = label; p.layers = std::move (layers); p.fx = std::move (f); p.mode = mode; p.volDb = vol;
    };
    // a band-split pad (like a Rigsmith split): layers are its lows, mids and highs
    auto bands = [&] (int i, float xLo, float xHi)
    {
        auto& p = k.pads[(size_t) i];
        p.mode = 3;
        p.xLo = dice ? xLo * (float) r.range (0.7, 1.4) : xLo;
        p.xHi = dice ? xHi * (float) r.range (0.7, 1.4) : xHi;
    };
    auto flav = [&] (Hybrid::Kind kd, int preset) { return dice ? (int) (r.next() % (juce::uint32) Hybrid::flavours (kd)) : juce::jmin (preset, Hybrid::flavours (kd) - 1); };

    // 0 kick: a recorded bass drum, close and punchy, with a synthesised click and sub under it
    static const char* kicks[] { "Bass Drum Muted 1", "Concert Bass Drum 1", "Bass Drum Deep", "Bass Drum Muted 2", "Concert Bass Drum 3" };
    Synth click; click.piece = Piece::Kick; click.tone = 0.8f; click.body = 0.75f; click.snap = 0.8f; click.decay = 0.35f; click.dirt = juce::jmin (1.0f, c.grit + 0.2f); click.seed = s();
    // three bands: a synthesised sub for the lows, the recorded drum for the body, the click on top
    Hybrid kSub; kSub.kind = Hybrid::Sub; kSub.body = dice ? (float) r.range (0.2, 0.9) : 0.45f; kSub.decay = dice ? (float) r.range (0.15, 0.6) : 0.3f;
    kSub.pitch = dice ? (float) r.range (0.2, 0.6) : 0.4f; kSub.tone = c.tone * 0.5f; kSub.flavour = flav (Hybrid::Sub, v == 3 ? 1 : 0); kSub.seed = s();
    pad (0, "Impact", { { kSub.toSource(), -3.0f, 0, 0 },
                        { des (perc (kicks[v % 5]), c, s(), c.players * 0.3f, c.room * 0.45f, 0.1f, -1.0f, juce::jmax (c.sub, 0.35f)), 0, 0, 0 },
                        { click.toSource(), -2.0f, 0, 0 } },
         { fx (FT::Transient, 45, -15, 20, 0) });
    bands (0, 100.0f, 3000.0f);
    // 1 snare: a marching or concert snare, driven, a crack layered in
    static const char* snares[] { "Marching Snare 1", "Concert Snare 1", "Snare Rimshot", "Marching Snare 1", "Concert Snare 2" };
    Hybrid crack; crack.kind = Hybrid::Crack; crack.tone = c.tone; crack.body = 0.6f; crack.size = c.room * 0.6f; crack.grit = c.grit; crack.decay = 0.4f; crack.players = c.players * 0.5f; crack.metal = c.variant == 4 ? 0.6f : 0.1f; crack.seed = s();
    Hybrid thud; thud.kind = Hybrid::Thud; thud.tone = c.tone; thud.body = 0.8f; thud.size = c.room * 0.3f; thud.decay = 0.3f; thud.pitch = dice ? (float) r.range (0.3, 0.8) : 0.55f; thud.seed = s();
    if (dice) crack.flavour = flav (Hybrid::Crack, 0);
    pad (1, "Crack", { { thud.toSource(), -4.0f, 0, 0 }, { des (perc (snares[v % 5]), c, s(), c.players * 0.6f, c.room * 0.7f, 0.15f), 0, 0, 0 }, { crack.toSource(), -3.0f, 0, 0 } },
         { fx (FT::Drive, 30 + 40 * c.grit, 55, 1, -2), fx (FT::Comp, -20, 4, 4, 120) });
    bands (1, 190.0f, 3600.0f);
    // 2 rim: the big drum's rim, or a stick click
    pad (2, "Rim", { { des (perc (v % 2 == 0 ? "Big Drum Rim 1" : "Big Drum Rim 2"), c, s(), 0.0f, c.room * 0.5f), 0, 0, 0 } });
    // 3 stomp: hands on the big drum, many of them
    pad (3, "Stomp", { { des (perc ("Big Drum Hand 1"), c, s(), 0.85f, c.room * 0.6f, 0.05f, -2.0f), 0, 0, 0 },
                       { des (perc ("Big Drum Hand 2"), c, s(), 0.85f, c.room * 0.6f, 0.05f, -2.0f), 0, 0, 0 } }, {}, 1);
    // 4-6 the "hats": ticks, shakers and a scrape
    pad (4, "Ticks", { { des (perc ("Stick Click"), c, s(), 0.15f, c.room * 0.3f, 0.0f, 2.0f, 0.0f, false, 1.0f, 0.5f), -3.0f, 0, 0 } });
    pad (5, "Shaker", { { des (perc (v % 2 == 0 ? "Cabasa" : "Sleigh Bells"), c, s(), 0.3f, c.room * 0.3f, 0.0f, 0.0f, 0.0f), -4.0f, 0, 0 } });
    pad (6, "Scrape", { { des (perc (v % 2 == 0 ? "Cymbal Scrape Rapid" : "Cymbal Scrape"), c, s(), 0.0f, c.room * 0.5f, 0.1f, 0.0f, 0.0f), -2.0f, 0, 0 } });
    // 7-9 the big skins: ensembles, round-robin between strikes
    static const char* highs[][2] { { "Big Drum Sticks 1", "Big Drum Sticks 2" }, { "Tenor Drum High 1", "Tenor Drum High 2" }, { "Timpani 4", "Timpani 5" },
                                    { "Big Drum Sticks 1", "Big Drum Sticks 3" }, { "Tenor Drum High 1", "Tenor Drum High 3" } };
    static const char* lows[][2] { { "Big Drum Mallet 1", "Big Drum Mallet 2" }, { "Tenor Drum Low 1", "Tenor Drum Low 2" }, { "Timpani 2", "Timpani 3" },
                                   { "Big Drum Mallet 2", "Big Drum Mallet 3" }, { "Tenor Drum Low 1", "Tenor Drum Low 3" } };
    static const char* booms[][2] { { "Concert Bass Drum 1", "Concert Bass Drum 2" }, { "Concert Bass Drum 2", "Bass Drum Deep" }, { "Concert Bass Drum 3", "Concert Bass Drum 1" },
                                    { "Bass Drum Deep", "Concert Bass Drum 2" }, { "Concert Bass Drum 1", "Bass Drum Deep" } };
    const auto& hi = highs[v % 5];
    const auto& lo = lows[v % 5];
    const auto& bo = booms[v % 5];
    pad (7, "Taiko High", { { des (perc (hi[0]), c, s(), c.players, c.room), 0, 0, -0.15f }, { des (perc (hi[1]), c, s(), c.players, c.room), 0, 0, -0.15f } }, {}, 1);
    pad (8, "Taiko Low", { { des (perc (lo[0]), c, s(), c.players, c.room, 0.0f, -2.0f), 0, 0, 0.1f }, { des (perc (lo[1]), c, s(), c.players, c.room, 0.0f, -2.0f), 0, 0, 0.1f } }, {}, 1);
    pad (9, "War Drum", { { des (perc (bo[0]), c, s(), juce::jmin (1.0f, c.players + 0.2f), juce::jmin (1.0f, c.room + 0.1f), 0.05f, -1.0f, juce::jmax (c.sub, 0.3f)), 0, 0, 0.25f },
                          { des (perc (bo[1]), c, s(), juce::jmin (1.0f, c.players + 0.2f), juce::jmin (1.0f, c.room + 0.1f), 0.05f, -1.0f, juce::jmax (c.sub, 0.3f)), 0, 0, 0.25f } }, {}, 1);
    // 10 big hit: a boom, a gong smack and a hybrid impact, all at once
    Hybrid imp; imp.kind = Hybrid::Impact; imp.tone = c.tone * 0.8f; imp.body = 0.95f; imp.size = juce::jmin (1.0f, c.room + 0.2f); imp.grit = c.grit; imp.decay = 0.75f; imp.players = 0.6f; imp.metal = 0.3f; imp.sub = 0.8f; imp.pitch = 0.35f; imp.seed = s();
    if (dice) imp.flavour = flav (Hybrid::Impact, 0);
    pad (10, "Big Hit", { { des (perc (bo[0]), c, s(), 1.0f, juce::jmin (1.0f, c.room + 0.25f), 0.1f, -3.0f, 0.7f), 0, 0, 0 },
                          { imp.toSource(), -1.0f, 0, 0 },
                          { des (perc (v % 2 == 0 ? "Gong Smack Low" : "Gong Smack"), c, s(), 0.2f, juce::jmin (1.0f, c.room + 0.2f), 0.1f), -2.0f, 0, 0 } });
    bands (10, 150.0f, 1800.0f);
    // 11 anvil: brake drums, driven
    pad (11, "Anvil", { { des (perc ("Brake Drum 1"), c, s(), 0.1f, c.room * 0.7f, 0.15f), 0, 0, 0.3f }, { des (perc ("Brake Drum 2"), c, s(), 0.1f, c.room * 0.7f, 0.15f), 0, 0, 0.3f } },
         { fx (FT::Resonator, 140.0f + 120.0f * (float) v, 55, 60, 60, 0.35f) }, 1);
    // 12 metal: a gong smack, crushed
    pad (12, "Metal Smack", { { des (perc ("Gong Smack"), c, s(), 0.0f, c.room * 0.6f, 0.3f, 2.0f, 0.0f, false, 0.6f), -1.0f, 0, -0.3f } },
         { fx (FT::Crush, 10, 14000, 30, 0, 0.5f) });
    // 13 reverse: the gong (or cymbal), backwards into the downbeat
    pad (13, "Reverse", { { des (perc (v % 2 == 0 ? "Gong Hard" : "Clash Cymbals"), c, s(), 0.0f, juce::jmin (1.0f, c.room + 0.3f), 0.0f, -2.0f, 0.0f, true, 0.7f), 0, 0, 0 },
                          { des (perc (bo[0]), c, s(), 0.6f, 1.0f, 0.0f, -3.0f, 0.4f, true, 1.0f), -4.0f, 0, 0 } });
    // 14 riser: a cymbal swell or gong roll, with the hall
    pad (14, "Swell", { { des (perc (v % 2 == 0 ? "Cymbal Swell" : "Gong Roll"), c, s(), 0.0f, juce::jmin (1.0f, c.room + 0.2f), 0.0f, 0.0f, 0.0f), 0, 0, 0 } });
    // 15 sub drop: synthesised, as deep as it goes
    Hybrid sd; sd.kind = Hybrid::Sub; sd.seed = s();
    sd.body = dice ? (float) r.range (0.2, 1.0) : 0.7f; sd.decay = dice ? (float) r.range (0.2, 0.9) : 0.5f;
    sd.pitch = dice ? (float) r.range (0.15, 0.65) : 0.35f; sd.tone = dice ? (float) r.uni() : 0.3f;
    sd.flavour = flav (Hybrid::Sub, v % Hybrid::flavours (Hybrid::Sub));
    pad (15, "Sub Drop", { { sd.toSource(), 0, 0, 0 } }, { fx (FT::Drive, 25 + 40 * c.grit, 30, 0, -2) });
    return k;
}

/** The brutal kits (after the big hybrid libraries: Damage, Damage 2, Oblivion): the real kit and the big drums,
    slammed and dirtied, with hybrid layers under and over every hit, and effects that never apologise. Variants:
    0 industrial kit (acoustic drums destroyed), 1 ensemble (big skins and many hands), 2 hybrid trap (808s,
    cracks and glitches), 3 doom (low, distorted, metal), 4 ritual (hands, skins, wind and metal). */
struct Brutal
{
    float grit, crush, punch, room, sub, players, tone, tune;
    int variant, driveMode;   // driveMode: the Drive effect's mode (0 Tape .. 5 Destroy, 6 Grind)
    const char* chain;
    float punish, twist;
    int palette = 0;   // 1 junkyard, 2 machine, 3 bone and wood: Rigsmith's designed foley and metals on the top pads
};

DesignedKit buildBrutal (const char* name, const char* blurb, const char* category, const Brutal& b, int seed)
{
    DesignedKit k;
    k.name = name; k.blurb = blurb; k.category = category; k.masterChain = b.chain; k.punish = b.punish; k.twist = b.twist; k.volumeDb = -4.0f;
    Rng r (seed);
    auto s = [&] { return (int) (r.next() % 90000u) + 1; };
    const int v = b.variant;
    // the character the designed layers are processed with
    Character c { b.players, 0.3f, b.punch, b.grit, b.tone, b.room, b.sub, b.crush, 0.7f, b.tune, v, b.chain, b.punish, b.twist };
    using L = DesignedKit::Layer;
    auto pad = [&] (int i, const char* label, std::vector<L> layers, std::vector<DesignedKit::FxDef> f = {}, int mode = 0, float vol = 0.0f)
    {
        auto& p = k.pads[(size_t) i];
        p.label = label; p.layers = std::move (layers); p.fx = std::move (f); p.mode = mode; p.volDb = vol;
    };
    auto bands = [&] (int i, float xLo, float xHi) { auto& p = k.pads[(size_t) i]; p.mode = 3; p.xLo = xLo; p.xHi = xHi; };
    auto hyb = [&] (Hybrid::Kind kd, float tone, float body, float size, float grit, float decay, float pitch, float players = 0.2f, int flavour = 0)
    {
        Hybrid h; h.kind = kd; h.tone = tone; h.body = body; h.size = size; h.grit = juce::jlimit (0.0f, 1.0f, grit); h.decay = decay; h.pitch = pitch;
        h.players = players; h.flavour = juce::jmin (flavour, Hybrid::flavours (kd) - 1); h.seed = s();
        return h;
    };
    const float g = b.grit, drv = 60.0f + 120.0f * g;   // the pads' Drive amount: 60 .. 180 %
    const float mode = (float) b.driveMode;
    auto drive = [&] (float extra = 0.0f, float tone = 55.0f, float out = -6.0f) { return fx (FT::Drive, juce::jlimit (0.0f, 200.0f, drv + extra), tone, mode, out); };
    auto clip = [&] (float gain) { return fx (FT::Clipper, gain, -0.8f, 30, -2); };
    const bool acousticKit = v == 0 || v == 3;
    const char* const kickA = v == 3 ? "Kick B FF 1" : "Kick A FF 1";
    const char* const snareA = v == 3 ? "Snare B FF 1" : "Snare A FF 1";

    // 0 kick: three bands - a sub (808, growl ...) for the lows, the drum for the body, a driven click on top
    Synth click; click.piece = Piece::Kick; click.tone = 0.85f; click.body = 0.6f; click.snap = 0.95f; click.decay = 0.25f; click.dirt = juce::jmin (1.0f, g + 0.35f); click.seed = s();
    const auto kSub = hyb (Hybrid::Sub, b.tone * 0.5f, 0.5f + 0.4f * b.sub, 0.0f, g * 0.6f, 0.25f + 0.3f * b.sub, 0.35f, 0.0f, v == 2 ? 1 : v == 3 ? 2 : 0);
    const juce::String kickBody = acousticKit ? des (perc (kickA), c, s(), 0.0f, b.room * 0.3f, 0.25f, -1.0f, juce::jmax (b.sub, 0.4f), false, 1.0f, 1.2f)
                                              : des (perc (v == 1 ? "Bass Drum Muted 1" : v == 4 ? "Big Drum Mallet 1" : "Bass Drum Deep"), c, s(), b.players * 0.4f, b.room * 0.4f, 0.25f, -2.0f, juce::jmax (b.sub, 0.4f), false, 0.8f, 1.2f);
    pad (0, "Slam Kick", { { kSub.toSource(), -2.0f, 0, 0 }, { kickBody, 0, 0, 0 }, { click.toSource(), -3.0f, 0, 0 } },
         { fx (FT::Transient, 60, -25, 30, 0), drive (0.0f, 60.0f), clip (6.0f + 10.0f * g) });
    bands (0, 110.0f, 2800.0f);
    // 1 snare: the drum crushed, a hybrid crack over it, a thud under it; Punish and a fast comp
    const auto crack = hyb (Hybrid::Crack, b.tone, 0.6f, b.room * 0.5f, g, 0.35f, 0.5f, b.players * 0.4f, v);
    const auto thud = hyb (Hybrid::Thud, b.tone, 0.8f, b.room * 0.3f, g * 0.5f, 0.3f, 0.55f);
    const juce::String snareBody = acousticKit ? des (perc (snareA), c, s(), 0.0f, b.room * 0.5f, 0.3f, 0.0f, 0.0f, false, 1.0f, 1.2f)
                                               : des (perc (v == 1 ? "Marching Snare 1" : v == 4 ? "Big Drum Rim 1" : "Snare Rimshot"), c, s(), b.players * 0.6f, b.room * 0.6f, 0.3f);
    pad (1, "Crush Snare", { { thud.toSource(), -5.0f, 0, 0 }, { snareBody, 0, 0, 0 }, { crack.toSource(), -2.0f, 0, 0 } },
         { fx (FT::Punish, 55 + 35 * g, 80 + 100 * g, 55, -3), fx (FT::Comp, -24, 6, 2, 90), drive (-20.0f, 60.0f) });
    bands (1, 200.0f, 3500.0f);
    // 2 rim: a cross stick or big drum rim, bit-crushed
    pad (2, "Rim Crush", { { des (perc (acousticKit ? "Cross Stick F 1" : "Big Drum Rim 2"), c, s(), 0.0f, b.room * 0.4f, 0.2f), 0, 0, 0 } },
         { fx (FT::Crush, 6.0f + 4.0f * (1.0f - b.crush), 9000.0f - 6000.0f * b.crush, 60, -3) });
    // 3 stomp / clap: many feet and hands, driven
    const auto stomp = hyb (Hybrid::Stomp, b.tone, 0.7f, b.room * 0.6f, g, 0.4f, 0.5f, 0.85f, v);
    pad (3, "Stomp", { { stomp.toSource(), 0, 0, 0 }, { des (perc ("Big Drum Hand 1"), c, s(), 0.9f, b.room * 0.6f, 0.2f, -2.0f), -4.0f, 0, 0 } },
         { drive (-30.0f) });
    // 4-6 the "hats": crushed hats or ticks, a crushed shaker, an open hat (or scrape) driven through a filter
    const auto ticks = hyb (Hybrid::Ticks, 0.7f, 0.3f, b.room * 0.3f, g, 0.2f, 0.6f, 0.2f, v);
    pad (4, "Crushed Hat", { { acousticKit ? des (perc ("Hat Closed F 1"), c, s(), 0.0f, b.room * 0.2f, 0.2f, 0.0f, 0.0f) : ticks.toSource(), 0, 0, 0 } },
         { fx (FT::Crush, 5.0f + 5.0f * (1.0f - b.crush), 7000.0f, 70, -4), fx (FT::Filter, 5000, 20, 2, 0) });
    const auto shaker = hyb (Hybrid::Shaker, 0.6f, 0.3f, b.room * 0.3f, g, 0.25f, 0.5f);
    pad (5, "Shaker Grit", { { shaker.toSource(), -2.0f, 0, 0 } }, { fx (FT::Crush, 8, 11000, 40, -2) });
    pad (6, "Open Hat Burn", { { acousticKit ? des (perc ("Hat Open F 1"), c, s(), 0.0f, b.room * 0.3f, 0.35f, 0.0f, 0.0f, false, 0.6f)
                                             : des (perc ("Cymbal Scrape"), c, s(), 0.0f, b.room * 0.4f, 0.3f, 0.0f, 0.0f, false, 0.7f), -2.0f, 0, 0 } },
         { drive (0.0f, 70.0f, -8.0f), fx (FT::Filter, 3000, 35, 2, 40) });
    // 7-9 toms: big drums and hybrid taikos, distorted, round-robin
    static const char* tomsHi[] { "Tom High FF 1", "Big Drum Sticks 1", "Tenor Drum High 1", "Tom High FF 1", "Big Drum Sticks 2" };
    static const char* tomsLo[] { "Tom Floor FF 1", "Big Drum Mallet 1", "Tenor Drum Low 1", "Tom Floor FF 1", "Big Drum Mallet 2" };
    const auto taiko = hyb (Hybrid::Taiko, b.tone, 0.7f, b.room, g, 0.5f, 0.6f, b.players, v);
    const auto boom = hyb (Hybrid::Boom, b.tone * 0.8f, 0.9f, b.room, g, 0.6f, 0.3f, b.players, v);
    pad (7, "Hi Tom Smash", { { des (perc (tomsHi[v % 5]), c, s(), b.players, b.room, 0.2f, 2.0f), 0, 0, -0.2f }, { taiko.toSource(), -4.0f, 0, -0.2f } }, { drive (-20.0f) });
    pad (8, "Taiko Grind", { { des (perc (tomsHi[v % 5]), c, s(), juce::jmin (1.0f, b.players + 0.2f), b.room, 0.2f, -2.0f), 0, 0, 0.1f }, { taiko.toSource(), -2.0f, 0, 0.1f } }, { drive (-10.0f) });
    pad (9, "War Boom", { { des (perc (tomsLo[v % 5]), c, s(), juce::jmin (1.0f, b.players + 0.3f), juce::jmin (1.0f, b.room + 0.1f), 0.2f, -3.0f, juce::jmax (b.sub, 0.4f)), 0, 0, 0.25f },
                          { boom.toSource(), -2.0f, 0, 0.25f } }, { drive (0.0f, 45.0f), clip (6.0f) });
    // 10 big hit: impact + boom + metal, three bands
    const auto imp = hyb (Hybrid::Impact, b.tone * 0.8f, 0.95f, juce::jmin (1.0f, b.room + 0.2f), g, 0.75f, 0.35f, 0.6f, v);
    pad (10, "Ruin Hit", { { kSub.toSource(), -1.0f, 0, 0 }, { imp.toSource(), 0, 0, 0 }, { des (perc ("Gong Smack"), c, s(), 0.2f, juce::jmin (1.0f, b.room + 0.2f), 0.4f), -3.0f, 0, 0 } },
         { drive (-20.0f, 40.0f), clip (4.0f) });
    bands (10, 140.0f, 2000.0f);
    // 11 metal: struck pipe / plate through a resonator, crushed
    const auto metal = hyb (v == 3 ? Hybrid::Anvil : Hybrid::Pipe, 0.7f, 0.5f, b.room * 0.6f, g, 0.5f, 0.5f, 0.1f, v);
    pad (11, "Metal Clang", { { metal.toSource(), 0, 0, 0.3f }, { des (perc ("Brake Drum 1"), c, s(), 0.0f, b.room * 0.6f, 0.3f), -3.0f, 0, 0.3f } },
         { fx (FT::Resonator, 120.0f + 90.0f * (float) v, 70, 60, 55, 0.4f), fx (FT::Crush, 9, 14000, 40, -2) });
    // 12 bell: an anvil, rung
    const auto anvil = hyb (Hybrid::Anvil, 0.8f, 0.4f, b.room * 0.5f, g * 0.6f, 0.6f, 0.6f);
    pad (12, "Anvil", { { anvil.toSource(), 0, 0, 0 } }, { drive (-40.0f, 65.0f) });
    // 13 china: the real china (or a gong) burnt
    pad (13, "Burnt China", { { acousticKit ? des (perc ("China 20 FF 1"), c, s(), 0.0f, b.room * 0.4f, 0.4f, -1.0f, 0.0f, false, 0.8f)
                                            : des (perc ("Gong Hard"), c, s(), 0.0f, b.room * 0.5f, 0.4f, 0.0f, 0.0f, false, 0.6f), 0, 0, -0.3f } },
         { drive (20.0f, 50.0f, -9.0f) });
    // 14 glitch / reverse: stutters for the fills
    const auto glitch = hyb (Hybrid::Glitch, 0.6f, 0.6f, 0.2f, g, 0.4f, 0.5f, 0.0f, v);
    const auto rev = hyb (Hybrid::Reverse, b.tone, 0.8f, juce::jmin (1.0f, b.room + 0.3f), g * 0.6f, 0.6f, 0.4f, 0.5f, v);
    pad (14, v == 2 || v == 0 ? "Glitch" : "Reverse", { { (v == 2 || v == 0 ? glitch : rev).toSource(), 0, 0, 0 } }, { fx (FT::Crush, 7, 9000, 50, -3, 0.6f) });
    // 15 braam / sub drop: the low growl under a downbeat
    const auto braam = hyb (v == 2 ? Hybrid::Sub : Hybrid::Braam, b.tone * 0.6f, 0.9f, juce::jmin (1.0f, b.room + 0.2f), g, 0.7f, 0.3f, 0.5f, v);
    pad (15, v == 2 ? "808 Drop" : "Braam", { { braam.toSource(), 0, 0, 0 } }, { drive (-30.0f, 40.0f) });

    // the palettes: Rigsmith's designed sounds (bank:) over the drums, processed in the kit's character
    auto bank = [&] (const char* ref, float extraGrit = 0.0f, float room = -1.0f, float tune = 0.0f, float len = 1.0f)
    { return des (juce::String ("bank:") + ref, c, s(), 0.0f, room >= 0.0f ? room : b.room * 0.5f, extraGrit, tune, 0.0f, false, len); };
    auto addLayer = [&] (int i, const juce::String& src, float gain) { k.pads[(size_t) i].layers.push_back ({ src, gain, 0, 0 }); };
    if (b.palette == 1)
    {
        addLayer (0, bank ("Clangs/Dumpster Slam", 0.3f, b.room * 0.3f, -2.0f, 0.5f), -6.0f);
        addLayer (1, bank ("Clangs/Locker Bang", 0.3f), -4.0f);
        pad (4, "Bolt Hat", { { bank ("Clangs/Bolt Hit", 0.2f, -1.0f, 5.0f, 0.3f), 0, 0, 0 } }, { fx (FT::Crush, 7, 9000, 50, -3) });
        pad (5, "Gravel", { { bank ("Foley/Gravel Step", 0.1f), 0, 0, 0 } });
        pad (6, "Chain Hat", { { bank ("Foley/Chain Rattle", 0.2f, -1.0f, 0.0f, 0.4f), 0, 0, 0 } }, { fx (FT::Filter, 3500, 25, 2, 30) });
        pad (11, "Junk Clang", { { bank ("Clangs/Junk Clang", 0.2f), 0, 0, 0 } }, { drive (-30.0f) });
        pad (12, "Wrench", { { bank ("Clangs/Wrench Drop", 0.1f, -1.0f, 0.0f, 0.6f), 0, 0, 0 } });
        pad (13, "Sheet Metal", { { bank ("Clangs/Sheet Metal Hit", 0.3f), 0, 0, 0 } }, { drive (-10.0f, 50.0f) });
        pad (14, "Glass Crunch", { { bank ("Foley/Glass Crunch", 0.1f), 0, 0, 0 } });
        pad (15, "Steel Door", { { bank ("Impacts/Steel Door Hit", 0.3f, juce::jmin (1.0f, b.room + 0.2f)), 0, 0, 0 } }, { clip (6.0f) });
    }
    else if (b.palette == 2)
    {
        addLayer (0, bank ("Industrial/Hydraulic Press", 0.3f, b.room * 0.2f, 0.0f, 0.2f), -6.0f);
        addLayer (1, bank ("Foley/Steam Burst", 0.2f, b.room * 0.3f, 0.0f, 0.25f), -6.0f);
        pad (4, "Servo Tick", { { bank ("Clangs/Bolt Hit", 0.3f, -1.0f, 7.0f, 0.25f), 0, 0, 0 } }, { fx (FT::Crush, 6, 8000, 60, -3) });
        pad (5, "Steam Hat", { { bank ("Foley/Steam Burst", 0.1f, -1.0f, 0.0f, 0.3f), 0, 0, 0 } });
        pad (6, "Pressure Hat", { { bank ("Foley/Pressure Release", 0.2f, -1.0f, 0.0f, 0.35f), 0, 0, 0 } }, { fx (FT::Filter, 4500, 30, 2, 50) });
        pad (11, "Anvil Tone", { { bank ("Metals/Anvil Tone", 0.2f), 0, 0, 0 } }, { fx (FT::Crush, 9, 14000, 40, -2) });
        pad (12, "Brake Tone", { { bank ("Metals/Brake Drum Tone", 0.2f), 0, 0, 0 } });
        pad (13, "Piston", { { bank ("Industrial/Hydraulic Press", 0.3f, -1.0f, 0.0f, 0.4f), 0, 0, 0 } }, { drive (-20.0f) });
        pad (14, "Glitch", { { bank ("Risers & FX/Glitch Stutter", 0.2f), 0, 0, 0 } });
        pad (15, "808 Slam", { { bank ("Impacts/Distorted 808", 0.2f, b.room * 0.3f), 0, 0, 0 } }, { clip (6.0f) });
    }
    else if (b.palette == 3)
    {
        addLayer (1, bank ("Foley/Bone Crack", 0.2f), -4.0f);
        pad (2, "Skull Knock", { { bank ("Foley/Skull Knock", 0.1f), 0, 0, 0 } });
        pad (3, "Footstep Stomp", { { bank ("Foley/Footstep Heavy", 0.2f, -1.0f, -2.0f), 0, 0, 0 }, { stomp.toSource(), -6.0f, 0, 0 } }, { drive (-30.0f) });
        pad (4, "Wood Tick", { { bank ("Foley/Wood Knock", 0.0f, -1.0f, 7.0f, 0.4f), 0, 0, 0 } });
        pad (5, "Rubble", { { bank ("Foley/Gravel Step", 0.1f), 0, 0, 0 } });
        pad (6, "Cloth Swish", { { bank ("Foley/Cloth Swish", 0.0f), 0, 0, 0 } });
        pad (11, "Bone Crack", { { bank ("Foley/Bone Crack", 0.2f, -1.0f, -3.0f), 0, 0, 0 } }, { drive (-30.0f, 50.0f) });
        pad (12, "Door Thud", { { bank ("Foley/Door Thud", 0.2f), 0, 0, 0 } });
        pad (13, "Blade", { { bank ("Foley/Blade Scrape", 0.1f, -1.0f, 0.0f, 0.6f), 0, 0, 0 } });
        pad (14, "Whoosh", { { bank ("Foley/Whoosh Short", 0.0f), 0, 0, 0 } });
    }
    return k;
}

const std::vector<DesignedKit>& brutalKitList()
{
    // grit crush punch room sub players tone tune | variant driveMode | chain punish twist
    static const std::vector<DesignedKit> kits {
        buildBrutal ("Wreckage", "The real kit destroyed: slammed kicks, crushed snares, burnt cymbals", "Brutal Hybrid", { 0.75f, 0.35f, 0.95f, 0.25f, 0.5f, 0.0f, 0.6f, 0.0f, 0, 5, "Punish Bus", 45, 5 }, 201),
        buildBrutal ("Black Iron", "Doom weight: low-tuned, distorted, metal on every off-beat", "Brutal Hybrid", { 0.85f, 0.25f, 0.9f, 0.35f, 0.7f, 0.1f, 0.4f, -3.0f, 3, 6, "Doom Weight", 50, 0 }, 202),
        buildBrutal ("Scorched Earth", "Ensemble skins in a hall, driven until they break", "Trailer Ensemble", { 0.6f, 0.1f, 0.85f, 0.8f, 0.6f, 0.85f, 0.45f, -1.0f, 1, 1, "Trailer Glue", 35, 0 }, 203),
        buildBrutal ("Sub Riot", "808s, cracks and glitches: hybrid trap for the action cue", "Hybrid Trap", { 0.55f, 0.4f, 0.95f, 0.3f, 1.0f, 0.2f, 0.65f, 0.0f, 2, 2, "Smashed", 40, 10 }, 204),
        buildBrutal ("Ashfall", "Ritual skins and hands, wind and metal in the dark", "Ritual & Tribal", { 0.4f, 0.1f, 0.7f, 0.7f, 0.5f, 0.8f, 0.3f, -2.0f, 4, 0, "Dark Room", 20, 10 }, 205),
        buildBrutal ("Meatgrinder", "Grind mode on everything: the dirtiest kit here", "Brutal Hybrid", { 1.0f, 0.5f, 1.0f, 0.2f, 0.55f, 0.0f, 0.55f, 0.0f, 0, 6, "Industrial Crush", 60, 10 }, 206),
        buildBrutal ("Hellfront", "War drums and booms, marching and slammed", "Trailer Ensemble", { 0.65f, 0.15f, 0.9f, 0.65f, 0.7f, 0.9f, 0.5f, -1.0f, 1, 5, "Punish Bus", 40, 0 }, 207),
        buildBrutal ("Neon Wound", "Glitched 808s and bit-crushed hats, with a grinding drop", "Hybrid Trap", { 0.7f, 0.65f, 0.9f, 0.2f, 0.9f, 0.1f, 0.7f, 1.0f, 2, 4, "Lo-fi Bunker", 35, 20 }, 208),
        buildBrutal ("Graveyard Shift", "Rusty acoustic drums in a concrete room, lo-fi and nasty", "Industrial", { 0.6f, 0.6f, 0.8f, 0.45f, 0.4f, 0.0f, 0.35f, -1.0f, 0, 2, "Grunge Crush", 40, 15 }, 209),
        buildBrutal ("Leviathan Rising", "The biggest ensemble: every drum a crowd, the hall enormous", "Trailer Ensemble", { 0.35f, 0.0f, 0.8f, 1.0f, 0.8f, 1.0f, 0.4f, -3.0f, 1, 0, "Huge Hall", 25, 0 }, 210),
        buildBrutal ("Furnace Heart", "Industrial pulse: metal, stomps and a kick like a press", "Industrial", { 0.7f, 0.3f, 0.95f, 0.35f, 0.6f, 0.4f, 0.6f, 0.0f, 0, 3, "Industrial Crush", 50, 5 }, 211),
        buildBrutal ("Desert Throne", "Low skins and hands under a vast sky: a desert-planet epic", "Ritual & Tribal", { 0.3f, 0.05f, 0.75f, 0.9f, 0.85f, 0.75f, 0.25f, -4.0f, 4, 1, "Huge Hall", 20, 5 }, 212),
        buildBrutal ("Rip and Tear", "Demonic and fast: metal kit, chainsaw drive, braams on the one", "Doom & Metal", { 0.95f, 0.3f, 1.0f, 0.3f, 0.65f, 0.0f, 0.55f, -2.0f, 3, 5, "Metal Bus", 55, 0 }, 213),
        buildBrutal ("Wasteland", "Broken drums and scrap metal, crushed to eight bits", "Industrial", { 0.65f, 0.85f, 0.85f, 0.4f, 0.5f, 0.2f, 0.45f, 0.0f, 0, 4, "Lo-fi Bunker", 45, 20 }, 214),
        buildBrutal ("Iron Legion", "Many hands on big drums, tight and punchy, made to drive", "Trailer Ensemble", { 0.5f, 0.05f, 0.95f, 0.5f, 0.55f, 0.7f, 0.55f, 0.0f, 1, 1, "Analog Chain", 30, 0 }, 215),
        buildBrutal ("Signal Decay", "Glitch and grit: a broken machine trying to keep time", "Hybrid Trap", { 0.5f, 0.75f, 0.85f, 0.3f, 0.7f, 0.0f, 0.6f, 2.0f, 2, 3, "Smashed", 30, 30 }, 216),
        buildBrutal ("Abyssal", "Deep, slow and distorted: the bottom of the ocean", "Doom & Metal", { 0.75f, 0.2f, 0.8f, 0.6f, 1.0f, 0.3f, 0.2f, -5.0f, 3, 6, "Doom Weight", 45, 10 }, 217),
        buildBrutal ("Bloodline", "Tribal war: hands, skins and booms, raw and close", "Ritual & Tribal", { 0.55f, 0.1f, 0.9f, 0.35f, 0.6f, 0.85f, 0.4f, 0.0f, 4, 5, "Punish Bus", 40, 0 }, 218),
        buildBrutal ("Steel Rain", "Metal kit with a hard top end: ringing chinas, crushed hats", "Doom & Metal", { 0.8f, 0.45f, 0.95f, 0.3f, 0.5f, 0.0f, 0.8f, 1.0f, 3, 5, "Metal Bus", 45, 5 }, 219),
        buildBrutal ("Collapse Theory", "Hybrid kit for collapse and chaos: impacts, reverses and grind", "Brutal Hybrid", { 0.85f, 0.4f, 0.9f, 0.55f, 0.75f, 0.4f, 0.5f, -1.0f, 1, 6, "Trailer Glue", 50, 20 }, 220),
        buildBrutal ("Pulse Reactor", "Tight, dry and mechanical: built for sequenced pulses", "Industrial", { 0.55f, 0.35f, 1.0f, 0.15f, 0.55f, 0.0f, 0.7f, 1.0f, 0, 3, "Analog Chain", 35, 10 }, 221),
        buildBrutal ("Cinder Dome", "Gladiator arena: big skins, stomps and roaring braams", "Trailer Ensemble", { 0.6f, 0.1f, 0.85f, 0.75f, 0.75f, 0.9f, 0.45f, -2.0f, 1, 5, "Arena", 35, 0 }, 222),
        buildBrutal ("Night Terror", "Quiet then violent: brittle hats, sub drops, screaming metal", "Brutal Hybrid", { 0.7f, 0.5f, 0.85f, 0.5f, 0.85f, 0.2f, 0.35f, -2.0f, 2, 6, "Dark Room", 40, 25 }, 223),
        buildBrutal ("Killing Floor", "The industrial-metal kit: acoustic drums through a broken console", "Industrial", { 0.9f, 0.55f, 1.0f, 0.25f, 0.55f, 0.0f, 0.5f, -1.0f, 0, 5, "Smashed", 55, 5 }, 224),
        // (v1.1) with Rigsmith's designed foley and metals: junkyards, machines, bones and wood
        buildBrutal ("Junkyard Riot", "Dumpster slams, bolts, chains and sheet metal on a slammed kit", "Brutal Hybrid", { 0.8f, 0.4f, 0.95f, 0.3f, 0.5f, 0.1f, 0.55f, 0.0f, 0, 5, "Industrial Crush", 50, 5, 1 }, 225),
        buildBrutal ("Scrap Cathedral", "Junk metal in a stone hall: huge, clanging and ugly", "Trailer Ensemble", { 0.5f, 0.1f, 0.8f, 0.85f, 0.6f, 0.7f, 0.45f, -2.0f, 1, 1, "Huge Hall", 30, 0, 1 }, 226),
        buildBrutal ("Rust Belt", "A rusted factory kit: hydraulic presses, steam and anvils", "Industrial", { 0.7f, 0.35f, 0.9f, 0.35f, 0.5f, 0.1f, 0.5f, -1.0f, 0, 3, "Industrial Crush", 45, 10, 2 }, 227),
        buildBrutal ("Assembly Line", "Machines that keep time: servos, pistons and glitches", "Industrial", { 0.55f, 0.4f, 1.0f, 0.2f, 0.6f, 0.0f, 0.65f, 1.0f, 2, 3, "Analog Chain", 35, 15, 2 }, 228),
        buildBrutal ("Ossuary", "Bones, skulls and footsteps in a crypt", "Ritual & Tribal", { 0.4f, 0.15f, 0.8f, 0.6f, 0.5f, 0.5f, 0.3f, -3.0f, 4, 1, "Dark Room", 25, 10, 3 }, 229),
        buildBrutal ("Bonefire", "Tribal skins, bone cracks and wood: a ritual by the fire", "Ritual & Tribal", { 0.5f, 0.1f, 0.85f, 0.4f, 0.6f, 0.8f, 0.4f, -1.0f, 4, 5, "Punish Bus", 35, 0, 3 }, 230),
        buildBrutal ("Mech Warfare", "Giant robots fighting: pistons, metal and 808 slams", "Brutal Hybrid", { 0.85f, 0.35f, 1.0f, 0.4f, 0.85f, 0.3f, 0.5f, -1.0f, 1, 5, "Punish Bus", 55, 10, 2 }, 231),
        buildBrutal ("Breach", "Doors blown open: steel doors, glass and a slammed kit", "Brutal Hybrid", { 0.75f, 0.3f, 0.95f, 0.4f, 0.6f, 0.2f, 0.55f, 0.0f, 0, 5, "Smashed", 50, 5, 1 }, 232),
        buildBrutal ("Grimdark", "The darkest war drums: low, distorted, slow and enormous", "Trailer Ensemble", { 0.75f, 0.1f, 0.85f, 0.85f, 0.9f, 0.9f, 0.25f, -5.0f, 1, 6, "Doom Weight", 45, 0 }, 233),
        buildBrutal ("Pit Fighter", "A dirty, close metal kit for breakdowns", "Doom & Metal", { 0.85f, 0.3f, 1.0f, 0.2f, 0.55f, 0.0f, 0.6f, -1.0f, 3, 5, "Metal Bus", 50, 0 }, 234),
        buildBrutal ("Necrotic", "Slow, rotten doom: sub braams and burnt chinas", "Doom & Metal", { 0.8f, 0.4f, 0.8f, 0.6f, 0.95f, 0.2f, 0.25f, -4.0f, 3, 6, "Doom Weight", 50, 15 }, 235),
        buildBrutal ("Hailstorm", "Hard, fast and bright: metal kit with crushed tops", "Doom & Metal", { 0.75f, 0.5f, 1.0f, 0.25f, 0.45f, 0.0f, 0.85f, 1.0f, 3, 4, "Metal Bus", 40, 0 }, 236),
        buildBrutal ("Ghost Protocol", "Spy-thriller hybrid: tight 808s, glitches and ticking metal", "Hybrid Trap", { 0.5f, 0.45f, 0.9f, 0.3f, 0.85f, 0.0f, 0.65f, 0.0f, 2, 3, "Analog Chain", 30, 20, 2 }, 237),
        buildBrutal ("Dread Drill", "Drill-style 808s and cracks, dark and sparse", "Hybrid Trap", { 0.6f, 0.35f, 0.95f, 0.25f, 1.0f, 0.1f, 0.5f, -1.0f, 2, 2, "Smashed", 35, 10 }, 238),
        buildBrutal ("Cyber Riot", "Neon city riot: glitched 808s and junk metal", "Hybrid Trap", { 0.7f, 0.6f, 0.95f, 0.3f, 0.9f, 0.2f, 0.7f, 1.0f, 2, 5, "Lo-fi Bunker", 45, 20, 1 }, 239),
        buildBrutal ("Iron Throne", "Royal war drums: ensembles, gongs and booms in a great hall", "Trailer Ensemble", { 0.45f, 0.05f, 0.85f, 0.9f, 0.75f, 0.95f, 0.45f, -2.0f, 1, 0, "Trailer Glue", 25, 0 }, 240),
        buildBrutal ("Spice Caravan", "Desert hands and low skins with wind and wood", "Ritual & Tribal", { 0.3f, 0.05f, 0.75f, 0.85f, 0.8f, 0.75f, 0.3f, -3.0f, 4, 0, "Huge Hall", 20, 5, 3 }, 241),
        buildBrutal ("Kraken", "Deep-sea doom: subs, slow skins and metal groans", "Doom & Metal", { 0.7f, 0.2f, 0.8f, 0.7f, 1.0f, 0.4f, 0.2f, -5.0f, 3, 1, "Doom Weight", 40, 15, 1 }, 242),
        buildBrutal ("Interrogation", "A cold room: knocks, chains and a single brutal kick", "Industrial", { 0.6f, 0.3f, 0.95f, 0.3f, 0.6f, 0.0f, 0.4f, -2.0f, 0, 2, "Dark Room", 35, 0, 3 }, 243),
        buildBrutal ("Blackout", "The power cut: crushed kit, static and steel doors", "Industrial", { 0.75f, 0.7f, 0.9f, 0.35f, 0.6f, 0.1f, 0.4f, -1.0f, 0, 4, "Lo-fi Bunker", 45, 15, 1 }, 244),
        buildBrutal ("Siege Engine", "Catapults and rams: huge booms, chains and wood", "Trailer Ensemble", { 0.55f, 0.1f, 0.85f, 0.75f, 0.85f, 0.85f, 0.4f, -2.0f, 1, 1, "Trailer Glue", 35, 0, 3 }, 245),
        buildBrutal ("Overclocked", "A machine pushed past red: pistons, grind and glitches", "Brutal Hybrid", { 0.95f, 0.5f, 1.0f, 0.25f, 0.7f, 0.0f, 0.6f, 0.0f, 0, 6, "Industrial Crush", 60, 20, 2 }, 246),
        buildBrutal ("Last Stand", "Heroic and desperate: marching ensembles, punchy and driven", "Trailer Ensemble", { 0.55f, 0.05f, 0.95f, 0.6f, 0.65f, 0.85f, 0.55f, 0.0f, 1, 5, "Punish Bus", 40, 0 }, 247),
        buildBrutal ("Torture Chamber", "Chains, blades, bones and a crushed kick", "Brutal Hybrid", { 0.8f, 0.45f, 0.9f, 0.4f, 0.6f, 0.1f, 0.35f, -2.0f, 0, 6, "Dark Room", 45, 10, 3 }, 248),
        buildBrutal ("Void Walker", "Sparse, huge and strange: reverses, subs and metal in a void", "Brutal Hybrid", { 0.5f, 0.3f, 0.75f, 0.95f, 0.9f, 0.4f, 0.3f, -3.0f, 2, 1, "Huge Hall", 30, 30 }, 249),
        buildBrutal ("Gear Grinder", "A rhythm of teeth and gears: tight, clanking and slammed", "Industrial", { 0.8f, 0.35f, 1.0f, 0.2f, 0.55f, 0.0f, 0.65f, 1.0f, 0, 6, "Smashed", 50, 10, 2 }, 250),
        buildBrutal ("Tomb Raiders", "Ancient ritual drums, bones and dust in a buried temple", "Ritual & Tribal", { 0.45f, 0.1f, 0.8f, 0.75f, 0.65f, 0.7f, 0.35f, -2.0f, 4, 1, "Dark Room", 25, 5, 3 }, 251),
        buildBrutal ("Shrapnel", "Explosive and metallic: impacts, glass and junk", "Brutal Hybrid", { 0.85f, 0.4f, 0.95f, 0.45f, 0.75f, 0.2f, 0.6f, 0.0f, 1, 5, "Industrial Crush", 55, 5, 1 }, 252) };
    return kits;
}
} // namespace

const std::vector<DesignedKit>& brutalKits() { return brutalKitList(); }

const std::vector<DesignedKit>& designedKits()
{
    // players spread punch grit tone room sub crush width tune variant chain punish twist
    static const std::vector<DesignedKit> kits = [] { std::vector<DesignedKit> kv {
        build ("Leviathan", "Huge taiko and bass drum ensembles in a vast hall", { 0.85f, 0.45f, 0.6f, 0.15f, 0.45f, 0.85f, 0.45f, 0.0f, 0.8f, -1.0f, 0, "Trailer Glue", 20, 0 }, 101),
        build ("Ironworks", "Brake drums, gong smacks and crushed skins: industrial", { 0.45f, 0.3f, 0.8f, 0.55f, 0.6f, 0.45f, 0.35f, 0.25f, 0.6f, 0.0f, 4, "Industrial Crush", 40, 10 }, 102),
        build ("Warpath", "Marching war drums and snares, many hands", { 0.75f, 0.35f, 0.7f, 0.25f, 0.55f, 0.6f, 0.3f, 0.0f, 0.75f, 0.0f, 1, "Analog Chain", 25, 0 }, 103),
        build ("Colossus", "Orchestral hybrid: timpani, concert bass drums, cymbals and sub", { 0.6f, 0.4f, 0.5f, 0.1f, 0.5f, 0.9f, 0.55f, 0.0f, 0.85f, 0.0f, 2, "Huge Hall", 15, 0 }, 104),
        build ("Grinder", "Brutal and close: slammed kicks, crushed snares", { 0.2f, 0.25f, 0.95f, 0.7f, 0.6f, 0.25f, 0.45f, 0.1f, 0.5f, 0.0f, 3, "Punish Bus", 25, 5 }, 105),
        build ("Black Ritual", "Dark tribal skins and hands by firelight", { 0.7f, 0.5f, 0.45f, 0.2f, 0.25f, 0.55f, 0.35f, 0.0f, 0.7f, -3.0f, 0, "Dark Room", 15, 0 }, 106),
        build ("Rust Engine", "Scrapes, metals and broken skins in a bunker", { 0.4f, 0.4f, 0.6f, 0.45f, 0.55f, 0.35f, 0.25f, 0.5f, 0.6f, 1.0f, 4, "Lo-fi Bunker", 30, 15 }, 107),
        build ("Titanfall", "Trailer impacts: boom, gong, sub and swells", { 0.8f, 0.4f, 0.75f, 0.3f, 0.4f, 0.8f, 0.8f, 0.0f, 0.85f, -2.0f, 3, "Trailer Glue", 35, 0 }, 108),
        build ("Steel Legion", "Metallic snares and ringing skins, tuned like steel", { 0.55f, 0.35f, 0.7f, 0.35f, 0.75f, 0.5f, 0.3f, 0.1f, 0.7f, 2.0f, 1, "Analog Chain", 30, 10 }, 109),
        build ("Dread March", "Slow and dystopian: tenor drums and gongs on tape", { 0.6f, 0.3f, 0.55f, 0.3f, 0.35f, 0.6f, 0.4f, 0.05f, 0.7f, -2.0f, 1, "Tape Warmth", 20, 20 }, 110),
        build ("Shockwave", "Hybrid trap meets war drums: subs and crushed cracks", { 0.35f, 0.3f, 0.9f, 0.5f, 0.65f, 0.3f, 0.9f, 0.2f, 0.6f, 0.0f, 3, "Smashed", 25, 0 }, 111),
        build ("Bunker Nine", "Lo-fi bass drums and gritty metal, small and close", { 0.3f, 0.4f, 0.6f, 0.45f, 0.35f, 0.2f, 0.4f, 0.55f, 0.5f, -1.0f, 0, "Lo-fi Bunker", 30, 0 }, 112),
        build ("Monument", "The biggest room: everything slow, deep and enormous", { 1.0f, 0.55f, 0.5f, 0.15f, 0.35f, 1.0f, 0.7f, 0.0f, 0.9f, -4.0f, 2, "Huge Hall", 15, 0 }, 113),
        build ("Kinetic", "Tight, dry and driving: for pulses and builds", { 0.25f, 0.2f, 0.85f, 0.35f, 0.7f, 0.15f, 0.35f, 0.0f, 0.5f, 1.0f, 3, "Analog Chain", 35, 10 }, 114),
        build ("Subterra", "Deep and subby: bass drums and 808 subs under everything", { 0.5f, 0.35f, 0.7f, 0.25f, 0.3f, 0.45f, 1.0f, 0.0f, 0.7f, -3.0f, 3, "Trailer Glue", 25, 0 }, 115),
        build ("Riot Gear", "Snares and stomps, crushed and in your face", { 0.65f, 0.3f, 0.9f, 0.6f, 0.7f, 0.3f, 0.4f, 0.3f, 0.6f, 1.0f, 1, "Smashed", 45, 10 }, 116),
        build ("Glass Cathedral", "Bright metals and tenor drums in a long stone hall", { 0.45f, 0.5f, 0.5f, 0.05f, 0.85f, 0.95f, 0.25f, 0.0f, 0.9f, 2.0f, 2, "Huge Hall", 10, 0 }, 117),
        build ("Afterburner", "Fast, dry and driven: for chase cues", { 0.35f, 0.2f, 0.95f, 0.45f, 0.65f, 0.1f, 0.5f, 0.15f, 0.55f, 0.0f, 4, "Punish Bus", 40, 20 }, 118) };
        for (auto& d : kv) if (d.name == "Ironworks" || d.name == "Riot Gear") d.category = "Industrial";
        for (auto& a : acousticKits()) kv.push_back (a);
        for (auto& b : brutalKitList()) kv.push_back (b);
        return kv; }();
    return kits;
}

DesignedKit diceDesignedKit (juce::Random& jr)
{
    Rng r (jr.nextInt (1 << 30));
    static const juce::StringArray chains { "Analog Chain", "Trailer Glue", "Punish Bus", "Industrial Crush", "Lo-fi Bunker", "Huge Hall", "Tape Warmth", "Dark Room", "Smashed" };
    Character c { (float) r.uni(), (float) r.range (0.2, 0.6), (float) r.range (0.4, 1.0), (float) (r.uni() * r.uni()), (float) r.range (0.25, 0.8),
                  (float) r.uni(), (float) r.uni(), (float) (r.uni() < 0.3 ? r.uni() * 0.6 : 0.0), (float) r.range (0.5, 0.9), (float) r.range (-4.0, 2.0),
                  (int) (r.next() % 5u), "", (float) (r.uni() * 50.0), (float) (r.uni() < 0.3 ? r.uni() * 25.0 : 0.0) };
    static const char* adj[] { "Iron", "Ash", "Black", "Steel", "Ember", "Grave", "Storm", "Void", "Rust", "Titan", "Bone", "Chrome", "Dread", "Siege" };
    static const char* noun[] { "Forge", "Legion", "March", "Engine", "Rite", "Hall", "Pulse", "Hammer", "Tide", "Citadel", "Furnace", "Machine", "Colossus", "Vault" };
    const juce::String name = juce::String (adj[r.next() % 14u]) + " " + noun[r.next() % 14u];
    auto k = build ("", "", c, (int) (r.next() % 100000u) + 1, true);
    k.name = name;
    k.blurb = "A designed kit from the dice";
    k.masterChain = chains[(int) (r.next() % (juce::uint32) chains.size())];
    return k;
}

DesignedKit::Pad diceDesignedPad (int pad, juce::Random& jr)
{
    auto k = diceDesignedKit (jr);
    return k.pads[(size_t) juce::jlimit (0, 15, pad)];
}
} // namespace ts::kit
