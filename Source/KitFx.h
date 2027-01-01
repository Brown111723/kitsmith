#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include "Engine/Portion.h"
#include <array>
#include <atomic>
#include <vector>

namespace ts::kit
{
/** Kitsmith's effects: three slots on every pad and four on the kit's master, each any of these, with four
    knobs and a dry / wet mix. Built for big, dirty drums: drive and crush, a filter each hit throws open,
    compression, transient shaping, Punish (the crushed parallel copy), a tuned resonator that turns skins
    into metal, tape, rooms and halls, delays, width and a clipper. */
struct Fx
{
    enum Type { Off, Drive, Crush, Filter, Comp, Transient, EQ, Punish, Resonator, Tape, Delay, Reverb, Chorus, Width, Clipper, numTypes };
    static constexpr int numKnobs = 4;
    static const juce::StringArray& typeNames();      // "Off", "Drive", ...
    static const juce::StringArray& typeKeys();       // "off", "drive", ... (for Claude and saved kits)
    static Type typeFromName (const juce::String&);   // loose: "dist" -> Drive, "verb" -> Reverb
    /** A knob's name ("Drive", "Tone", ...) and its range, for a type; choice knobs list their options. */
    struct KnobSpec { const char* name; float min, max, def; const char* unit; float skewCentre = 0.0f; juce::StringArray choices = {}; };
    static const std::array<KnobSpec, numKnobs>& knobs (Type);
    static juce::String formatKnob (Type, int knob, float value);
    /** Is it a send-style effect (reverb, delay): its mix defaults lower and it rings on after the hit. */
    static bool isTail (Type t) { return t == Delay || t == Reverb; }
};

/** One slot's settings: set from any thread, read by the audio thread. */
struct FxSettings
{
    std::atomic<int> type { Fx::Off };
    std::array<std::atomic<float>, Fx::numKnobs> knob {};
    std::atomic<float> mix { 1.0f };
    std::atomic<bool> on { true };
    /** The part of the sound it works on (the rest goes past it): a range from low to high, and 0 all / 1 the hits / 2 what rings. */
    std::atomic<bool> rangeOn { false }, rangeOnly { false };
    std::atomic<float> rangeLo { 200.0f }, rangeHi { 6000.0f };
    std::atomic<int> rangePart { 0 };
    bool locked = false;   // the dice leave it (message thread)
    void set (Fx::Type, bool resetKnobs = true);
    void copyFrom (const FxSettings&);
    juce::String toString() const;              // "drive:0.6,0.5,1,0|1|1"
    void fromString (const juce::String&);
    juce::String describe() const;              // "Drive (Tape, 60%)"
};

/** One slot's sound: stereo state for whichever effect it is. Buffers are sized on the message thread
    (prepareFor), never on the audio thread. */
class FxUnit
{
public:
    void prepare (double sampleRate);
    /** Message thread, with the audio thread locked out: buffers for this type. */
    void prepareFor (Fx::Type);
    void reset();
    /** A hit just landed (filters and sweeps that follow the hits). */
    void hit() noexcept { hitFlag = true; }
    void process (const FxSettings&, float* L, float* R, int n, double bpm) noexcept;
    bool ringing() const noexcept { return tail > 0; }

private:
    void run (const FxSettings&, float* L, float* R, int n, double bpm) noexcept;
    rig::Portion portion; static constexpr int chunk = 256;
    double sr = 48000.0;
    int lastType = -1;
    bool hitFlag = false;
    int tail = 0;   // samples left of a tail after the input went quiet
    // shared state
    float z[2][8] {};        // filter states
    float env = 0.0f, env2 = 0.0f, gr = 1.0f, sweep = 0.0f, held[2] {}, holdCount = 0.0f;
    double lfo = 0.0;
    juce::uint32 noiseSeed = 0x2545F491u;
    // delay, chorus, resonator, reverb
    std::vector<float> dl[2];
    int dw = 0;
    std::array<std::vector<float>, 8> lines;
    std::array<int, 8> lineLen {}, linePos {};
    std::array<float, 8> lineLp {};
    std::vector<float> pre;
    int prePos = 0;
    // eq
    struct Bq { float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0; float s1[2] {}, s2[2] {}; float run (int c, float x) noexcept; };
    Bq eq[3];
    float eqKey[4] { -999, -999, -999, -999 };
};
} // namespace ts::kit
