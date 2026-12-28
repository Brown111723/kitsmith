#pragma once

#include "Engine/Layer.h"
#include "Engine/Shelves.h"

namespace ts::kit
{
/** A pad's layer that is played, not played back: one of Synsmith's layers (a wave, or a modelled object that is really
    struck), with what a drum needs around it: a drop in pitch as it is hit, and several hits close together (a clap, a
    flam). No two hits are alike: where it is struck, how hard, and its tuning lean a little every time ("human").

    As text: "live:object=War drum;tune=-12;env=Thud;drop=14;droptime=60;hits=3;gap=11" (Shelves.h, and the four of its own).
    Settings from any thread; strike and render on the audio thread. */
class Live
{
public:
    static constexpr int maxChunk = 128, note = 48;
    Live() = default;
    explicit Live (const juce::String& text, juce::StringArray* problems = nullptr) { read (text, problems); }
    void read (const juce::String& text, juce::StringArray* problems = nullptr);
    juce::String write() const;                       // "live:..."
    static bool isLive (const juce::String& source) { return source.startsWith ("live:"); }
    /** Its object's or wave's name. */
    juce::String name() const;

    void prepare (double sampleRate);
    struct Hit { float velocity = 1, tune = 0, length = 1, attack = 0, human = 0, sensitivity = 1; bool held = false; float release = 0; };   // release: at most this long after letGo (0: its own)
    void strike (const Hit&, juce::Random&) noexcept;
    /** The key is up (a gated pad). */
    void letGo() noexcept { if (holdLeft > 0) holdLeft = 1; }
    void choke() noexcept { fadeStep = 1.0f / (float) (0.006 * sr); }
    /** Adds its next n (up to maxChunk) samples. buses: the pad's, where its layers hear each other. */
    void render (float* l, float* r, int n, rig::RigBuses& buses, double bpm) noexcept;
    bool sounding() const noexcept { return active; }

    rig::LayerBlock block;
    /** Semitones above where it lands, and how long it takes to fall there; how many hits, and the time between them. */
    std::atomic<float> drop { 0 }, dropTime { 60 }, hits { 1 }, gap { 12 };

private:
    void lean (int param, float value) noexcept;      // a knob, for this hit only
    double sr = 48000;
    bool active = false;
    int holdLeft = 0, moreHits = 0, nextHit = 0, quiet = 0;
    float vel = 1, tuneNow = 0, sinceHit = 0, level = 1, fade = 1, fadeStep = 0;
    juce::MidiBuffer events;
    juce::AudioBuffer<float> buf;
};
} // namespace ts::kit
