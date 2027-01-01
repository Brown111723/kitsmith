#include "KitFx.h"

namespace ts::kit
{
namespace
{
constexpr float pi = juce::MathConstants<float>::pi;
inline float dbToGain (float db) noexcept { return std::pow (10.0f, db * 0.05f); }
inline float softClip (float x) noexcept { return x / (1.0f + std::abs (x)); }
inline float fastTanh (float x) noexcept
{
    x = juce::jlimit (-4.97f, 4.97f, x);
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}
/** A one-pole low-pass coefficient for a cutoff. */
inline float onePole (double sr, double hz) { return 1.0f - (float) std::exp (-juce::MathConstants<double>::twoPi * juce::jlimit (5.0, sr * 0.45, hz) / sr); }

const juce::StringArray delayNotes { "1/32", "1/16T", "1/16", "1/8T", "1/8", "1/8D", "1/4", "1/4D", "1/2", "1 bar" };
double delayBeats (int i)
{
    static const double b[] { 0.125, 1.0 / 6.0, 0.25, 1.0 / 3.0, 0.5, 0.75, 1.0, 1.5, 2.0, 4.0 };
    return b[juce::jlimit (0, 9, i)];
}
}

//==============================================================================
const juce::StringArray& Fx::typeNames()
{
    static const juce::StringArray n { "Off", "Drive", "Crush", "Filter", "Compressor", "Transient", "EQ", "Punish", "Resonator", "Tape",
                                       "Delay", "Reverb", "Chorus", "Width", "Clipper" };
    return n;
}

const juce::StringArray& Fx::typeKeys()
{
    static const juce::StringArray k { "off", "drive", "crush", "filter", "comp", "transient", "eq", "punish", "resonator", "tape",
                                       "delay", "reverb", "chorus", "width", "clipper" };
    return k;
}

Fx::Type Fx::typeFromName (const juce::String& s)
{
    const auto l = s.toLowerCase().removeCharacters (" -_");
    for (int i = 0; i < numTypes; ++i) if (l == typeKeys()[i] || l == typeNames()[i].toLowerCase()) return (Type) i;
    static const std::vector<std::pair<const char*, Type>> words {
        { "dist", Drive }, { "sat", Drive }, { "overdrive", Drive }, { "fuzz", Drive }, { "bit", Crush }, { "lofi", Crush }, { "decim", Crush },
        { "filt", Filter }, { "lowpass", Filter }, { "highpass", Filter }, { "compress", Comp }, { "squash", Comp }, { "transient", Transient },
        { "punch", Transient }, { "eq", EQ }, { "punish", Punish }, { "crushcomp", Punish }, { "reson", Resonator }, { "metal", Resonator },
        { "comb", Resonator }, { "tape", Tape }, { "wow", Tape }, { "delay", Delay }, { "echo", Delay }, { "verb", Reverb }, { "hall", Reverb },
        { "room", Reverb }, { "chorus", Chorus }, { "ensemble", Chorus }, { "wide", Width }, { "stereo", Width }, { "clip", Clipper }, { "limit", Clipper } };
    for (auto& [w, t] : words) if (l.contains (w)) return t;
    return Off;
}

const std::array<Fx::KnobSpec, Fx::numKnobs>& Fx::knobs (Type t)
{
    static const std::array<std::array<KnobSpec, numKnobs>, numTypes> specs { {
        { { { "-", 0, 1, 0, "" }, { "-", 0, 1, 0, "" }, { "-", 0, 1, 0, "" }, { "-", 0, 1, 0, "" } } },
        { { { "Drive", 0, 200, 45, "%" }, { "Tone", 0, 100, 55, "%" }, { "Mode", 0, 6, 0, "", 0, { "Tape", "Tube", "Fuzz", "Fold", "Rectify", "Destroy", "Grind" } }, { "Output", -24, 6, 0, "dB" } } },
        { { { "Bits", 1, 16, 8, "" }, { "Rate", 150, 48000, 12000, "Hz", 6000 }, { "Drive", 0, 200, 20, "%" }, { "Output", -24, 6, 0, "dB" } } },
        { { { "Cutoff", 20, 20000, 2000, "Hz", 1000 }, { "Reso", 0, 100, 25, "%" }, { "Type", 0, 3, 0, "", 0, { "Low-pass", "Band-pass", "High-pass", "Notch" } }, { "Hit sweep", -100, 100, 0, "%" } } },
        { { { "Threshold", -48, 0, -18, "dB" }, { "Ratio", 1, 20, 4, ":1", 4 }, { "Attack", 0.1f, 100, 10, "ms", 10 }, { "Release", 10, 1000, 150, "ms", 150 } } },
        { { { "Attack", -100, 100, 40, "%" }, { "Sustain", -100, 100, 0, "%" }, { "Clip", 0, 100, 0, "%" }, { "Output", -24, 6, 0, "dB" } } },
        { { { "Low", -18, 18, 0, "dB" }, { "Mid", -18, 18, 0, "dB" }, { "Mid freq", 100, 8000, 900, "Hz", 900 }, { "High", -18, 18, 0, "dB" } } },
        { { { "Amount", 0, 100, 50, "%" }, { "Drive", 0, 200, 50, "%" }, { "Tone", 0, 100, 50, "%" }, { "Output", -24, 6, 0, "dB" } } },
        { { { "Pitch", 30, 2000, 180, "Hz", 200 }, { "Feedback", 0, 99, 80, "%" }, { "Spread", 0, 100, 40, "%" }, { "Tone", 0, 100, 50, "%" } } },
        { { { "Drive", 0, 100, 40, "%" }, { "Wow", 0, 100, 15, "%" }, { "Age", 0, 100, 30, "%" }, { "Output", -24, 6, 0, "dB" } } },
        { { { "Time", 0, 9, 4, "", 0, delayNotes }, { "Feedback", 0, 95, 35, "%" }, { "Tone", 0, 100, 50, "%" }, { "Ping-pong", 0, 100, 60, "%" } } },
        { { { "Size", 0, 100, 60, "%" }, { "Decay", 0.2f, 12, 2.5f, "s", 2 }, { "Damp", 0, 100, 45, "%" }, { "Pre-delay", 0, 150, 15, "ms", 30 } } },
        { { { "Rate", 0.05f, 6, 0.6f, "Hz", 0.8f }, { "Depth", 0, 100, 45, "%" }, { "Width", 0, 100, 80, "%" }, { "Delay", 2, 30, 9, "ms", 10 } } },
        { { { "Width", 0, 200, 140, "%" }, { "Haas", 0, 30, 0, "ms" }, { "Bass mono", 20, 500, 120, "Hz", 120 }, { "Output", -24, 6, 0, "dB" } } },
        { { { "Gain", 0, 48, 6, "dB" }, { "Ceiling", -12, 0, -0.5f, "dB" }, { "Softness", 0, 100, 40, "%" }, { "Output", -24, 6, 0, "dB" } } } } };
    return specs[(size_t) juce::jlimit (0, numTypes - 1, (int) t)];
}

juce::String Fx::formatKnob (Type t, int knob, float v)
{
    const auto& k = knobs (t)[(size_t) juce::jlimit (0, numKnobs - 1, knob)];
    if (! k.choices.isEmpty()) return k.choices[juce::jlimit (0, k.choices.size() - 1, juce::roundToInt (v))];
    const juce::String unit (k.unit);
    if (unit == "Hz") return v >= 1000.0f ? juce::String (v / 1000.0f, v >= 10000.0f ? 1 : 2) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz";
    if (unit == "dB") return (v > 0.05f ? "+" : "") + juce::String (v, 1) + " dB";
    if (unit == "ms") return (v < 10.0f ? juce::String (v, 1) : juce::String (juce::roundToInt (v))) + " ms";
    if (unit == "s") return juce::String (v, 1) + " s";
    if (unit == ":1") return juce::String (v, 1) + ":1";
    if (unit == "%") return juce::String (juce::roundToInt (v)) + "%";
    return juce::String (juce::roundToInt (v));
}

//==============================================================================
void FxSettings::set (Fx::Type t, bool resetKnobs)
{
    type = (int) t;
    if (resetKnobs)
    {
        const auto& k = Fx::knobs (t);
        for (int i = 0; i < Fx::numKnobs; ++i) knob[(size_t) i] = k[(size_t) i].def;
        mix = Fx::isTail (t) ? 0.3f : 1.0f;
        rangeOn = false; rangeLo = 200.0f; rangeHi = 6000.0f; rangePart = 0;
    }
}

void FxSettings::copyFrom (const FxSettings& o)
{
    type = o.type.load();
    for (int i = 0; i < Fx::numKnobs; ++i) knob[(size_t) i] = o.knob[(size_t) i].load();
    mix = o.mix.load();
    on = o.on.load();
    rangeOn = o.rangeOn.load(); rangeLo = o.rangeLo.load(); rangeHi = o.rangeHi.load(); rangePart = o.rangePart.load();
}

juce::String FxSettings::toString() const
{
    juce::String s = Fx::typeKeys()[juce::jlimit (0, Fx::numTypes - 1, type.load())] + ":";
    for (int i = 0; i < Fx::numKnobs; ++i) s << juce::String (knob[(size_t) i].load(), 4) << (i + 1 < Fx::numKnobs ? "," : "");
    s << "|" << juce::String (mix.load(), 3) << "|" << (on.load() ? 1 : 0) << "|" << (locked ? 1 : 0);
    if (rangeOn.load() || rangePart.load() != 0) s << "|" << (rangeOn.load() ? 1 : 0) << "," << juce::String (rangeLo.load(), 1) << "," << juce::String (rangeHi.load(), 1) << "," << rangePart.load();
    return s;
}

void FxSettings::fromString (const juce::String& s)
{
    const auto parts = juce::StringArray::fromTokens (s, "|", "");
    const auto head = parts[0];
    const auto t = (Fx::Type) juce::jmax (0, Fx::typeKeys().indexOf (head.upToFirstOccurrenceOf (":", false, false)));
    set (t, true);
    const auto v = juce::StringArray::fromTokens (head.fromFirstOccurrenceOf (":", false, false), ",", "");
    const auto& k = Fx::knobs (t);
    for (int i = 0; i < Fx::numKnobs && i < v.size(); ++i)
        knob[(size_t) i] = juce::jlimit (k[(size_t) i].min, k[(size_t) i].max, v[i].getFloatValue());
    if (parts.size() > 1) mix = juce::jlimit (0.0f, 1.0f, parts[1].getFloatValue());
    if (parts.size() > 2) on = parts[2].getIntValue() != 0;
    if (parts.size() > 3) locked = parts[3].getIntValue() != 0;
    if (const auto r = juce::StringArray::fromTokens (parts.size() > 4 ? parts[4] : juce::String(), ",", ""); r.size() > 3)
        { rangeOn = r[0].getIntValue() != 0; rangeLo = juce::jlimit (20.0f, 20000.0f, r[1].getFloatValue()); rangeHi = juce::jlimit (20.0f, 20000.0f, r[2].getFloatValue()); rangePart = juce::jlimit (0, 2, r[3].getIntValue()); }
}

juce::String FxSettings::describe() const
{
    const auto t = (Fx::Type) type.load();
    if (t == Fx::Off) return "empty";
    auto s = Fx::typeNames()[(int) t];
    const auto& k = Fx::knobs (t);
    s << " (" << Fx::formatKnob (t, 0, knob[0]) << (k[2].choices.isEmpty() ? juce::String() : ", " + Fx::formatKnob (t, 2, knob[2]));
    if (mix.load() < 0.99f) s << ", " << juce::roundToInt (mix.load() * 100.0f) << "% wet";
    if (rangeOn.load()) s << ", " << juce::roundToInt (rangeLo.load()) << "-" << juce::roundToInt (rangeHi.load()) << " Hz only";
    if (const int p = rangePart.load(); p != 0) s << (p == 1 ? ", the hits only" : ", what rings only");
    s << ")";
    if (! on.load()) s << " [off]";
    return s;
}

//==============================================================================
float FxUnit::Bq::run (int c, float x) noexcept
{
    const float y = b0 * x + s1[c];
    s1[c] = b1 * x - a1 * y + s2[c];
    s2[c] = b2 * x - a2 * y;
    return y;
}

void FxUnit::prepare (double sampleRate)
{
    sr = sampleRate; portion.prepare (sr, chunk, 64);
    reset();
}

void FxUnit::prepareFor (Fx::Type t)
{
    auto sizeTo = [] (std::vector<float>& v, size_t n) { if (v.size() < n) v.assign (n, 0.0f); };
    const double rate = juce::jmax (sr, 48000.0);
    if (t == Fx::Delay)  for (auto& d : dl) sizeTo (d, (size_t) (rate * 2.6) + 4);   // a bar at 92 bpm
    if (t == Fx::Chorus) for (auto& d : dl) sizeTo (d, (size_t) (rate * 0.08) + 4);
    if (t == Fx::Width || t == Fx::Tape) for (auto& d : dl) sizeTo (d, (size_t) (rate * 0.04) + 4);
    if (t == Fx::Resonator) for (int k = 0; k < 4; ++k) sizeTo (lines[(size_t) k], (size_t) (rate / 25.0) + 8);
    if (t == Fx::Reverb)
    {
        for (int k = 0; k < 8; ++k) sizeTo (lines[(size_t) k], (size_t) (rate * 0.2) + 8);
        sizeTo (pre, (size_t) (rate * 0.16) + 4);
    }
    lastType = -1;   // the audio thread clears what it needs on its next block
}

void FxUnit::reset()
{
    for (auto& c : z) for (auto& v : c) v = 0.0f;
    env = env2 = 0.0f; gr = 1.0f; sweep = 0.0f; held[0] = held[1] = 0.0f; holdCount = 0.0f; lfo = 0.0;
    for (auto& d : dl) std::fill (d.begin(), d.end(), 0.0f);
    for (auto& l : lines) std::fill (l.begin(), l.end(), 0.0f);
    std::fill (pre.begin(), pre.end(), 0.0f);
    lineLp.fill (0.0f);
    linePos.fill (0);
    dw = prePos = 0;
    tail = 0;
    portion.reset();
    for (auto& e : eq) { e.s1[0] = e.s1[1] = e.s2[0] = e.s2[1] = 0.0f; }
}

void FxUnit::process (const FxSettings& s, float* L, float* R, int n, double bpm) noexcept
{
    const bool ranged = s.rangeOn.load (std::memory_order_relaxed), there = s.type.load (std::memory_order_relaxed) != Fx::Off && s.on.load (std::memory_order_relaxed);
    const float lo = ranged ? s.rangeLo.load (std::memory_order_relaxed) : rig::Portion::lowest, hi = ranged ? s.rangeHi.load (std::memory_order_relaxed) : rig::Portion::highest * 1.1f; const int part = s.rangePart.load (std::memory_order_relaxed);
    if (! there || ! portion.busy (lo, hi, part)) { run (s, L, R, n, bpm); return; }
    for (int at = 0; at < n; at += chunk)
    {
        const int m = juce::jmin (chunk, n - at); float* ch[2] { L + at, R + at }; juce::AudioBuffer<float> b (ch, 2, m);
        portion.split (b, m, lo, hi, part); run (s, ch[0], ch[1], m, bpm); portion.join (b, m, 0, s.rangeOnly.load (std::memory_order_relaxed));
    }
}

void FxUnit::run (const FxSettings& s, float* L, float* R, int n, double bpm) noexcept
{
    const int type = s.type.load (std::memory_order_relaxed);
    if (type != lastType) { reset(); lastType = type; }
    if (type == Fx::Off || ! s.on.load (std::memory_order_relaxed) || n <= 0) { hitFlag = false; return; }
    float k[Fx::numKnobs];
    for (int i = 0; i < Fx::numKnobs; ++i) k[i] = s.knob[(size_t) i].load (std::memory_order_relaxed);
    const float mix = s.mix.load (std::memory_order_relaxed);
    const float fsr = (float) sr;
    const bool newHit = hitFlag;
    hitFlag = false;

    // a quiet input: effects with no tail stop here; tails ring on for a while
    {
        float peak = 0.0f;
        for (int i = 0; i < n; ++i) peak = juce::jmax (peak, std::abs (L[i]), std::abs (R[i]));
        if (peak > 1.0e-6f) tail = (int) (sr * (type == Fx::Reverb ? juce::jlimit (0.5f, 14.0f, k[1] * 1.3f) : type == Fx::Delay ? 6.0 : 0.25));
        else if (tail <= 0 && type != Fx::Filter && type != Fx::Comp) return;
        else tail = juce::jmax (0, tail - n);
    }

    auto wetDry = [mix] (float dry, float wet) { return dry + (wet - dry) * mix; };

    switch (type)
    {
        case Fx::Drive:
        {
            const float d = k[0] * 0.01f, tone = k[1] * 0.01f, out = dbToGain (k[3]);
            const int mode = juce::roundToInt (k[2]);
            // up to 100% the pedal as it was; past it, 40 dB more (by 200%)
            const float d1 = juce::jmin (d, 1.0f), over = juce::jmax (0.0f, d - 1.0f);
            const float g = (1.0f + 30.0f * d1 * d1) * std::pow (10.0f, over * 2.0f);
            const float lpA = onePole (sr, 1500.0 * std::pow (12.0, (double) tone));
            for (int c = 0; c < 2; ++c)
            {
                auto* x = c == 0 ? L : R;
                float& lp = z[c][0];
                float& dc = z[c][1];
                for (int i = 0; i < n; ++i)
                {
                    const float in = x[i] * g;
                    float y;
                    switch (mode)
                    {
                        case 0:  y = fastTanh (in + 0.12f * in * in * (in > 0 ? 0.3f : -0.3f)); break;          // tape: soft, a little even
                        case 1:  y = in > 0 ? fastTanh (in) : fastTanh (in * 0.7f) * 1.25f; break;                // tube: asymmetric
                        case 2:  y = juce::jlimit (-1.0f, 1.0f, in * 2.0f); y = y * (1.5f - 0.5f * y * y); break;  // fuzz: hard
                        case 3:  y = std::sin (in * 1.2f); break;                                                 // fold
                        case 4:  y = fastTanh (std::abs (in) * 1.4f) * 1.2f - 0.25f; break;                         // rectify: octave-up grit
                        case 5:  y = juce::jlimit (-1.0f, 1.0f, std::sin (fastTanh (in * 2.0f) * 2.5f) * 1.6f); break; // destroy: clip, fold, clip
                        default: y = in > 0 ? fastTanh (in * 3.0f) : -std::sqrt (fastTanh (-in)) * 0.8f; break;      // grind: lopsided diode
                    }
                    dc = y + 0.995f * (dc - y);       // no DC (rectify, asymmetry)
                    y = y - dc;
                    lp += lpA * (y - lp);
                    x[i] = wetDry (x[i], lp * out * (1.1f / std::sqrt (juce::jmin (g, 31.0f))));
                }
            }
            break;
        }
        case Fx::Crush:
        {
            const float q = std::pow (2.0f, k[0] - 1.0f), hold = juce::jmax (1.0f, fsr / juce::jmax (300.0f, k[1])), drv = 1.0f + k[2] * 0.08f, out = dbToGain (k[3]);
            for (int i = 0; i < n; ++i)
            {
                holdCount += 1.0f;
                if (holdCount >= hold)
                {
                    holdCount -= hold;
                    held[0] = std::round (fastTanh (L[i] * drv) * q) / q;
                    held[1] = std::round (fastTanh (R[i] * drv) * q) / q;
                }
                L[i] = wetDry (L[i], held[0] * out);
                R[i] = wetDry (R[i], held[1] * out);
            }
            break;
        }
        case Fx::Filter:
        {
            if (newHit) sweep = 1.0f;
            const float res = k[1] * 0.01f, envAmt = k[3] * 0.01f;
            const int ft = juce::roundToInt (k[2]);
            const float kk = 2.0f - 1.94f * res;
            const float fall = std::exp (-1.0f / (0.25f * fsr));
            for (int i = 0; i < n; i += 16)
            {
                const int m = juce::jmin (16, n - i);
                const float fc = juce::jlimit (20.0f, fsr * 0.45f, k[0] * std::pow (2.0f, envAmt * sweep * 5.0f));
                sweep *= std::pow (fall, (float) m);
                const float g = std::tan (pi * fc / fsr);
                const float a1 = 1.0f / (1.0f + g * (g + kk)), a2 = g * a1, a3 = g * a2;
                for (int c = 0; c < 2; ++c)
                {
                    auto* x = (c == 0 ? L : R) + i;
                    float ic1 = z[c][0], ic2 = z[c][1];
                    for (int j = 0; j < m; ++j)
                    {
                        const float v3 = x[j] - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
                        ic1 = 2.0f * v1 - ic1; ic2 = 2.0f * v2 - ic2;
                        const float y = ft == 0 ? v2 : ft == 1 ? v1 * kk : ft == 2 ? x[j] - kk * v1 - v2 : x[j] - kk * v1;
                        x[j] = wetDry (x[j], y);
                    }
                    z[c][0] = ic1; z[c][1] = ic2;
                }
            }
            break;
        }
        case Fx::Comp:
        {
            const float thr = k[0], ratio = juce::jmax (1.0f, k[1]);
            const float att = std::exp (-1.0f / (k[2] * 0.001f * fsr)), rel = std::exp (-1.0f / (k[3] * 0.001f * fsr));
            const float makeup = dbToGain (-thr * (1.0f - 1.0f / ratio) * 0.3f);
            for (int i = 0; i < n; ++i)
            {
                const float lvl = juce::jmax (std::abs (L[i]), std::abs (R[i]), 1.0e-6f);
                const float db = 20.0f * std::log10 (lvl);
                const float over = db - thr;
                const float want = over > 0.0f ? -over * (1.0f - 1.0f / ratio) : 0.0f;
                env = want < env ? want + att * (env - want) : want + rel * (env - want);
                const float g = dbToGain (env) * makeup;
                L[i] = wetDry (L[i], L[i] * g);
                R[i] = wetDry (R[i], R[i] * g);
            }
            break;
        }
        case Fx::Transient:
        {
            const float a = k[0] * 0.01f, su = k[1] * 0.01f, clip = k[2] * 0.01f, out = dbToGain (k[3]);
            const float fastA = std::exp (-1.0f / (0.0007f * fsr)), fastR = std::exp (-1.0f / (0.02f * fsr));
            const float slowA = std::exp (-1.0f / (0.02f * fsr)), slowR = std::exp (-1.0f / (0.25f * fsr));
            for (int i = 0; i < n; ++i)
            {
                const float lvl = std::abs (L[i]) + std::abs (R[i]);
                env = lvl > env ? lvl + fastA * (env - lvl) : lvl + fastR * (env - lvl);
                env2 = lvl > env2 ? lvl + slowA * (env2 - lvl) : lvl + slowR * (env2 - lvl);
                const float diff = juce::jlimit (0.0f, 1.0f, (env - env2) / (env + 1.0e-5f));          // the attack part
                const float sustainPart = juce::jlimit (0.0f, 1.0f, env2 / (env + 1.0e-5f)) * (1.0f - diff);
                float g = 1.0f + a * diff * 3.0f + su * sustainPart * 1.5f;
                g = juce::jmax (0.05f, g);
                float l = L[i] * g, r = R[i] * g;
                if (clip > 0.001f) { const float cg = 1.0f + clip * 4.0f; l = fastTanh (l * cg) / fastTanh (cg) ; r = fastTanh (r * cg) / fastTanh (cg); }
                L[i] = wetDry (L[i], l * out);
                R[i] = wetDry (R[i], r * out);
            }
            break;
        }
        case Fx::EQ:
        {
            if (k[0] != eqKey[0] || k[1] != eqKey[1] || k[2] != eqKey[2] || k[3] != eqKey[3])
            {
                std::copy (k, k + 4, eqKey);
                auto shelf = [this] (Bq& b, double hz, float gainDb, bool high)
                {
                    const double A = std::pow (10.0, gainDb / 40.0), w = juce::MathConstants<double>::twoPi * hz / sr, cs = std::cos (w), sn = std::sin (w);
                    const double al = sn / 2.0 * std::sqrt (2.0), sq = 2.0 * std::sqrt (A) * al, sg = high ? -1.0 : 1.0;
                    const double a0 = (A + 1) + sg * (A - 1) * cs + sq;
                    b.b0 = (float) (A * ((A + 1) - sg * (A - 1) * cs + sq) / a0);
                    b.b1 = (float) (sg * 2 * A * ((A - 1) - sg * (A + 1) * cs) / a0);
                    b.b2 = (float) (A * ((A + 1) - sg * (A - 1) * cs - sq) / a0);
                    b.a1 = (float) (-sg * 2 * ((A - 1) + sg * (A + 1) * cs) / a0);
                    b.a2 = (float) (((A + 1) + sg * (A - 1) * cs - sq) / a0);
                };
                shelf (eq[0], 90.0, k[0], false);
                {
                    const double A = std::pow (10.0, k[1] / 40.0), w = juce::MathConstants<double>::twoPi * juce::jmin ((double) k[2], sr * 0.45) / sr, al = std::sin (w) / (2.0 * 0.8), a0 = 1 + al / A;
                    eq[1].b0 = (float) ((1 + al * A) / a0); eq[1].b1 = (float) (-2 * std::cos (w) / a0); eq[1].b2 = (float) ((1 - al * A) / a0);
                    eq[1].a1 = eq[1].b1; eq[1].a2 = (float) ((1 - al / A) / a0);
                }
                shelf (eq[2], 7000.0, k[3], true);
            }
            for (int i = 0; i < n; ++i)
            {
                float l = L[i], r = R[i];
                for (auto& b : eq) { l = b.run (0, l); r = b.run (1, r); }
                L[i] = wetDry (L[i], l);
                R[i] = wetDry (R[i], r);
            }
            break;
        }
        case Fx::Punish:
        {
            // a crushed copy underneath: very fast, very hard compression into saturation, its tone set by a tilt
            // past 100% drive the sound itself is slammed into a clip too, not just the copy under it
            const float amt = k[0] * 0.01f, dd = k[1] * 0.01f, tone = k[2] * 0.01f, out = dbToGain (k[3]);
            const float d1 = juce::jmin (dd, 1.0f), over = juce::jmax (0.0f, dd - 1.0f);
            const float drv = (1.0f + d1 * 6.0f) * std::pow (10.0f, over * 1.5f);
            const float sat = 1.0f + amt * over * 14.0f, dryKeep = 1.0f - 0.4f * amt * over;
            const float att = std::exp (-1.0f / (0.0008f * fsr)), rel = std::exp (-1.0f / (0.09f * fsr));
            const float lpA = onePole (sr, 900.0 * std::pow (15.0, (double) tone)), hpA = onePole (sr, 40.0);
            for (int i = 0; i < n; ++i)
            {
                const float lvl = juce::jmax (std::abs (L[i]), std::abs (R[i]));
                env = lvl > env ? lvl + att * (env - lvl) : lvl + rel * (env - lvl);
                const float g = env > 0.1f ? std::pow (0.1f / env, 0.75f) : 1.0f;
                float io[2] { L[i], R[i] };
                for (int c = 0; c < 2; ++c)
                {
                    float y = fastTanh (io[c] * g * drv * 2.0f) * (0.35f + 0.25f * over);
                    z[c][0] += lpA * (y - z[c][0]);
                    z[c][1] += hpA * (z[c][0] - z[c][1]);
                    y = z[c][0] - z[c][1];
                    const float dry = sat > 1.0f ? fastTanh (io[c] * sat) / std::sqrt (sat) * 1.2f : io[c];
                    io[c] = dry * dryKeep + y * amt * (0.8f + 0.6f * over);
                }
                L[i] = wetDry (L[i], io[0] * out);
                R[i] = wetDry (R[i], io[1] * out);
            }
            break;
        }
        case Fx::Resonator:
        {
            // four tuned combs (a chord of inharmonic partials): skins ring like metal, noise sings
            if (lines[0].empty()) break;
            const float f0 = juce::jlimit (30.0f, 2000.0f, k[0]), fb = k[1] * 0.0099f, spread = k[2] * 0.01f, tone = k[3] * 0.01f;
            static const float ratios[4] { 1.0f, 1.593f, 2.136f, 2.917f };
            float len[4];
            for (int c = 0; c < 4; ++c)
                len[c] = juce::jlimit (2.0f, (float) lines[(size_t) c].size() - 2.0f, fsr / (f0 * (1.0f + (ratios[c] - 1.0f) * spread)));
            const float lpA = onePole (sr, 1200.0 * std::pow (14.0, (double) tone));
            for (int i = 0; i < n; ++i)
            {
                const float in = (L[i] + R[i]) * 0.25f;
                float outL = 0.0f, outR = 0.0f;
                for (int c = 0; c < 4; ++c)
                {
                    auto& line = lines[(size_t) c];
                    const int sz = (int) line.size();
                    float rp = (float) linePos[(size_t) c] - len[c];
                    if (rp < 0) rp += (float) sz;
                    const int i0 = (int) rp, i1 = (i0 + 1) % sz;
                    const float fr = rp - (float) i0;
                    const float y = line[(size_t) i0] + (line[(size_t) i1] - line[(size_t) i0]) * fr;
                    lineLp[(size_t) c] += lpA * (y - lineLp[(size_t) c]);
                    line[(size_t) linePos[(size_t) c]] = in + fastTanh (lineLp[(size_t) c] * fb);
                    linePos[(size_t) c] = (linePos[(size_t) c] + 1) % sz;
                    (c & 1 ? outR : outL) += y;
                    (c & 1 ? outL : outR) += y * 0.35f;
                }
                L[i] = wetDry (L[i], outL * 0.6f);
                R[i] = wetDry (R[i], outR * 0.6f);
            }
            break;
        }
        case Fx::Tape:
        {
            const float d = k[0] * 0.01f, wow = k[1] * 0.01f, age = k[2] * 0.01f, out = dbToGain (k[3]);
            const float g = 1.0f + 6.0f * d;
            const float lpA = onePole (sr, 18000.0 * std::pow (0.12, (double) age));
            const float headA = onePole (sr, 95.0);
            const bool hasWow = wow > 0.001f && ! dl[0].empty();
            for (int i = 0; i < n; ++i)
            {
                float io[2] { L[i], R[i] };
                for (int c = 0; c < 2; ++c)
                {
                    float y = fastTanh (io[c] * g) / g * (1.0f + 0.4f * d);   // unity for quiet signals, the peaks rounded off
                    // the head bump (a little extra low end) and the high end lost with age
                    z[c][2] += headA * (y - z[c][2]);
                    y += z[c][2] * 0.35f * d;
                    z[c][0] += lpA * (y - z[c][0]);
                    y = z[c][0];
                    io[c] = y;
                }
                if (age > 0.01f)
                {
                    noiseSeed = noiseSeed * 1664525u + 1013904223u;
                    const float nz = ((float) (noiseSeed >> 9) / 4194304.0f - 1.0f) * 0.0025f * age * age;
                    io[0] += nz; io[1] += nz * 0.8f;
                }
                if (hasWow)
                {
                    // wow and flutter: a slow pitch wobble (a short modulated delay)
                    const int sz = (int) dl[0].size();
                    dl[0][(size_t) dw] = io[0];
                    dl[1][(size_t) dw] = io[1];
                    const float m = (float) (std::sin (lfo) * 0.8 + std::sin (lfo * 7.3) * 0.2);
                    lfo += juce::MathConstants<double>::twoPi * 0.6 / sr;
                    if (lfo > 1000.0) lfo -= juce::MathConstants<double>::twoPi * 100.0;
                    const float d = juce::jlimit (2.0f, (float) sz - 3.0f, fsr * (0.006f + 0.0035f * wow * m));
                    float rp = (float) dw - d;
                    if (rp < 0) rp += (float) sz;
                    const int i0 = (int) rp, i1 = (i0 + 1) % sz;
                    const float fr = rp - (float) i0;
                    io[0] = dl[0][(size_t) i0] + (dl[0][(size_t) i1] - dl[0][(size_t) i0]) * fr;
                    io[1] = dl[1][(size_t) i0] + (dl[1][(size_t) i1] - dl[1][(size_t) i0]) * fr;
                    dw = (dw + 1) % sz;
                }
                L[i] = wetDry (L[i], io[0] * out);
                R[i] = wetDry (R[i], io[1] * out);
            }
            break;
        }
        case Fx::Delay:
        {
            if (dl[0].empty()) break;
            const int sz = (int) dl[0].size();
            const double beats = delayBeats (juce::roundToInt (k[0]));
            const float time = (float) juce::jlimit (16.0, (double) sz - 4.0, beats * 60.0 / juce::jlimit (40.0, 300.0, bpm > 1.0 ? bpm : 120.0) * sr);
            const float fb = k[1] * 0.01f, pp = k[3] * 0.01f;
            const float lpA = onePole (sr, 1200.0 * std::pow (12.0, (double) (k[2] * 0.01f))), hpA = onePole (sr, 120.0);
            for (int i = 0; i < n; ++i)
            {
                float rp = (float) dw - time;
                if (rp < 0) rp += (float) sz;
                const int i0 = (int) rp, i1 = (i0 + 1) % sz;
                const float fr = rp - (float) i0;
                float yl = dl[0][(size_t) i0] + (dl[0][(size_t) i1] - dl[0][(size_t) i0]) * fr;
                float yr = dl[1][(size_t) i0] + (dl[1][(size_t) i1] - dl[1][(size_t) i0]) * fr;
                z[0][0] += lpA * (yl - z[0][0]); z[1][0] += lpA * (yr - z[1][0]);
                z[0][1] += hpA * (z[0][0] - z[0][1]); z[1][1] += hpA * (z[1][0] - z[1][1]);
                yl = z[0][0] - z[0][1]; yr = z[1][0] - z[1][1];
                const float inL = L[i], inR = R[i];
                // ping-pong: the repeats cross over
                dl[0][(size_t) dw] = fastTanh ((inL * (1.0f - pp * 0.5f) + inR * pp * 0.5f) + ((1.0f - pp) * yl + pp * yr) * fb);
                dl[1][(size_t) dw] = fastTanh ((inR * (1.0f - pp * 0.5f) + inL * pp * 0.5f) * (1.0f - pp) + ((1.0f - pp) * yr + pp * yl) * fb);
                dw = (dw + 1) % sz;
                L[i] = inL + yl * mix;
                R[i] = inR + yr * mix;
            }
            break;
        }
        case Fx::Reverb:
        {
            if (lines[0].empty() || pre.empty()) break;
            static const float base[8] { 29.7f, 37.1f, 41.1f, 43.7f, 53.3f, 59.9f, 67.3f, 73.1f };
            const float size = k[0] * 0.01f, t60 = juce::jmax (0.2f, k[1]), damp = k[2] * 0.01f;
            const int preLen = juce::jlimit (1, (int) pre.size() - 1, (int) (k[3] * 0.001f * fsr));
            const float scale = 0.45f + 2.1f * size;
            float g[8];
            for (int c = 0; c < 8; ++c)
            {
                lineLen[(size_t) c] = juce::jlimit (8, (int) lines[(size_t) c].size() - 1, (int) (base[c] * scale * 0.001f * fsr));
                g[c] = std::pow (10.0f, -3.0f * (float) lineLen[(size_t) c] / (t60 * fsr));
            }
            const float dA = onePole (sr, 1500.0 + 14000.0 * (1.0 - damp));
            for (int i = 0; i < n; ++i)
            {
                const float in = (L[i] + R[i]) * 0.5f;
                int rp = prePos - preLen;
                if (rp < 0) rp += (int) pre.size();
                const float x = pre[(size_t) rp];
                pre[(size_t) prePos] = in;
                prePos = (prePos + 1) % (int) pre.size();
                float o[8], sum = 0.0f;
                for (int c = 0; c < 8; ++c)
                {
                    if (linePos[(size_t) c] >= lineLen[(size_t) c]) linePos[(size_t) c] = 0;
                    o[c] = lines[(size_t) c][(size_t) linePos[(size_t) c]];
                    sum += o[c];
                }
                sum *= 0.25f;
                float yl = 0.0f, yr = 0.0f;
                for (int c = 0; c < 8; ++c)
                {
                    float v = (o[c] - sum) * g[c];
                    lineLp[(size_t) c] += dA * (v - lineLp[(size_t) c]);
                    v = lineLp[(size_t) c] + ((c & 1) ? -1.0f : 1.0f) * x * 0.3f;
                    lines[(size_t) c][(size_t) linePos[(size_t) c]] = v;
                    linePos[(size_t) c]++;
                    (c & 1 ? yr : yl) += o[c];
                }
                // wide but mono-safe
                const float m = (yl + yr) * 0.25f, sd = (yl - yr) * 0.25f * 0.75f;
                L[i] += (m + sd) * mix;
                R[i] += (m - sd) * mix;
            }
            break;
        }
        case Fx::Chorus:
        {
            if (dl[0].empty()) break;
            const int sz = (int) dl[0].size();
            const float rate = k[0], depth = k[1] * 0.01f, width = k[2] * 0.01f, base = k[3] * 0.001f * fsr;
            const double inc = juce::MathConstants<double>::twoPi * rate / sr;
            for (int i = 0; i < n; ++i)
            {
                dl[0][(size_t) dw] = L[i];
                dl[1][(size_t) dw] = R[i];
                float outs[2];
                for (int c = 0; c < 2; ++c)
                {
                    const float m = (float) std::sin (lfo + (c == 0 ? 0.0 : juce::MathConstants<double>::pi * width));
                    const float d = juce::jlimit (2.0f, (float) sz - 3.0f, base * (1.0f + 0.8f * depth * m));
                    float rp = (float) dw - d;
                    if (rp < 0) rp += (float) sz;
                    const int i0 = (int) rp, i1 = (i0 + 1) % sz;
                    outs[c] = dl[(size_t) c][(size_t) i0] + (dl[(size_t) c][(size_t) i1] - dl[(size_t) c][(size_t) i0]) * (rp - (float) i0);
                }
                lfo += inc;
                if (lfo > juce::MathConstants<double>::twoPi) lfo -= juce::MathConstants<double>::twoPi;
                dw = (dw + 1) % sz;
                L[i] = L[i] * (1.0f - 0.5f * mix) + outs[0] * mix * 0.7f;
                R[i] = R[i] * (1.0f - 0.5f * mix) + outs[1] * mix * 0.7f;
            }
            break;
        }
        case Fx::Width:
        {
            const float w = k[0] * 0.01f, out = dbToGain (k[3]);
            const int haas = dl[0].empty() ? 0 : juce::jlimit (0, (int) dl[0].size() - 2, (int) (k[1] * 0.001f * fsr));
            const float monoA = onePole (sr, k[2]);
            const int sz = dl[0].empty() ? 1 : (int) dl[0].size();
            for (int i = 0; i < n; ++i)
            {
                float l = L[i], r = R[i];
                if (haas > 0)
                {
                    dl[1][(size_t) dw] = r;
                    int rp = dw - haas;
                    if (rp < 0) rp += sz;
                    r = dl[1][(size_t) rp];
                    dw = (dw + 1) % sz;
                }
                float m = (l + r) * 0.5f, sd = (l - r) * 0.5f;
                // the lows stay in the middle
                z[0][0] += monoA * (sd - z[0][0]);
                sd = (sd - z[0][0]) * w;
                L[i] = wetDry (L[i], (m + sd) * out);
                R[i] = wetDry (R[i], (m - sd) * out);
            }
            break;
        }
        case Fx::Clipper:
        {
            const float g = dbToGain (k[0]), ceil = dbToGain (k[1]), soft = k[2] * 0.01f, out = dbToGain (k[3]);
            for (int i = 0; i < n; ++i)
            {
                float io[2] { L[i] * g / ceil, R[i] * g / ceil };
                for (auto& x : io)
                {
                    const float hard = juce::jlimit (-1.0f, 1.0f, x);
                    const float sft = fastTanh (x);
                    x = (hard + (sft - hard) * soft) * ceil;
                }
                L[i] = wetDry (L[i], io[0] * out);
                R[i] = wetDry (R[i], io[1] * out);
            }
            break;
        }
        default: break;
    }
}
} // namespace ts::kit
