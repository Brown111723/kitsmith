#pragma once

#include "Kitsmith.h"
#include "Engine/Recording.h"

/** The user's own sounds on the pads: whole ones, and the pieces of a loop. */
namespace ts::kit
{
/** A piece of a recording and what it is like. A layer's source for it: "cut:<from>-<to>|<path>" (samples of the file). */
struct Slice
{
    int from = 0, to = 0; double rate = 44100;
    float loud = -60;          // its loudest 60 ms, dB
    float peak = 0;
    float middle = 1000;       // the middle of its spectrum, Hz
    float low = 0, high = 0;   // the shares of it under 190 Hz and over 5 kHz, 0..1
    float seconds = 0;         // until it is 30 dB down
    Piece piece = Piece::Perc;
    juce::String source (const juce::String& path) const { return "cut:" + juce::String (from) + "-" + juce::String (to) + "|" + path; }
};
juce::String cutPath (const juce::String& source);      // the file a source plays from ("" if it plays none)

/** A file's name, short enough for a pad: "Song 30 Dec 2026 - PercX20.mp3" is PercX20. */
juce::String shortName (const juce::String& path);

/** Every hit in a recording (all of it if it is one hit), listened to; kept. */
struct Pieces { std::vector<Slice> slices; rig::RecordingFacts facts; double rate = 44100; };
std::shared_ptr<const Pieces> piecesOf (const juce::String& path);

/** How well a piece would do on a pad (higher is better, about 0 is no good). */
float suits (const Slice&, int pad);
/** One of the user's own sounds, or a piece of one, for a pad: a few looked at, the best taken. "" if there are none. */
struct Found { juce::String source, name; float gainDb = 0; };
Found findFor (int pad, juce::Random&, const juce::StringArray& notThese = {});
/** What a layer's level should be for it to be as loud as the modelled drums are. */
float levelFor (const Slice&);

/** A loop cut across the pads: which piece goes where, and the rhythm that puts it back together. */
struct Cut
{
    struct Pad { juce::String source, name; float gainDb = 0; bool used = false; };
    std::array<Pad, 16> pads; Pattern pattern; int pieces = 0;
};
Cut cutUp (const juce::String& path, juce::String& error);
} // namespace ts::kit
