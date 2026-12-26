#pragma once

#include "Family/Theme.h"
#include "Kitsmith.h"

namespace ts
{
/** One colour per kind of drum, shared by Kitsmith's pads, its insert card and the drum editor: kicks and low
    impacts red, snares and claps amber, hats and shakers cyan, toms and taikos green, cymbals and metals violet,
    effects and risers pink, other percussion teal. Read from the pad's name (what it actually is now). */
inline juce::Colour kitKindColour (const juce::String& padName, int padIndex = -1)
{
    const auto n = padName.toLowerCase();
    auto has = [&n] (std::initializer_list<const char*> words) { for (auto* w : words) if (n.contains (w)) return true; return false; };
    static const juce::Colour kick (0xffFF6B5A), snare (0xffF6B93B), hat (0xff4CC9F0), tom (0xff6ED69A), cym (0xffB79CFF), fx (0xffF27BB5), perc (0xff3FC1B0);
    if (has ({ "riser", "reverse", "swell", "whoosh", "glitch", "sweep", "fx", "stutter", "rise", "fall", "drop" })) return fx;
    if (has ({ "kick", "impact", "boom", "sub", "bass drum", "thud", "808", "low hit", "stomp" })) return kick;
    if (has ({ "snare", "crack", "clap", "rim", "stick", "snap", "piccolo", "brush" })) return snare;
    if (has ({ "hat", "tick", "shaker", "tamb", "jingle", "sleigh", "click" })) return hat;
    if (has ({ "tom", "taiko", "war", "surdo", "timpani", "toms", "drum", "floor" })) return tom;
    if (has ({ "crash", "ride", "china", "splash", "cymbal", "gong", "metal", "anvil", "bell", "chain", "scrape", "smack", "stack", "pipe", "braam" })) return cym;
    if (has ({ "cowbell", "conga", "bongo", "clave", "block", "perc", "shaker", "agogo", "triangle" })) return perc;
    // nothing to go on: by where it sits on the map
    static const juce::Colour byPad[] { kick, snare, snare, snare, hat, hat, hat, tom, tom, tom, cym, cym, cym, cym, perc, fx };
    return padIndex >= 0 && padIndex < 16 ? byPad[padIndex] : col::accent;
}

inline juce::Colour kitPadColour (KitsmithProcessor& k, int pad) { return kitKindColour (k.getPad (pad).name, pad); }
}
