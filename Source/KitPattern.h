#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

namespace ts::kit
{
/** A rhythm for the kit: which pad on which step, how hard, and how far off the step it is (what is left of a loop's own
    feel). It plays in the window, with the song, or is taken out as MIDI. */
struct Pattern
{
    static constexpr int maxSteps = 128;
    struct Hit { int pad = 0, step = 0; float vel = 0.8f, shift = 0; };       // shift: -0.5..0.5 of a step
    int steps = 32, rate = 2;                 // rates(): 1/8, 1/8T, 1/16, 1/16T, 1/32
    float swing = 0;                          // %: every other step late (50: a triplet's worth)
    float tempo = 120;                        // what it plays at when there is no song
    bool withSong = false;                    // it plays whenever the song does
    bool locked = false;                      // the dice leave it
    juce::String name;
    std::vector<Hit> hits;

    static const juce::StringArray& rates();
    double stepBeats() const;                 // quarter notes
    double beats() const { return steps * stepBeats(); }
    /** Where a hit falls, in quarter notes from the start (can be a little under 0). */
    double beatOf (const Hit&) const;
    const Hit* at (int pad, int step) const;
    void put (int pad, int step, float vel);  // 0: takes it out
    bool isEmpty() const { return hits.empty(); }
    juce::String text() const;
    static Pattern read (const juce::String&);
    /** One time round, for a track. notes: each pad's. */
    juce::MidiFile midi (const std::array<int, 16>& notes) const;
};

/** Rhythms to start from. */
struct Beat { const char* name; const char* words; int steps, rate; float tempo, swing; std::vector<std::pair<const char*, const char*>> rows; };
const std::vector<Beat>& beats();
/** One of them, two bars of it, played by somebody (no two alike). Pads not in the kit's way of things are left out. */
Pattern play (const Beat&, juce::Random&);
/** The dice. amount: a nudge moves how hard and a few quiet hits; from the middle on it is another rhythm, one that goes with
    the words. */
Pattern roll (const Pattern&, juce::Random&, float amount, const juce::StringArray& words);
} // namespace ts::kit
