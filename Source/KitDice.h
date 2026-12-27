#pragma once

#include "KitDesign.h"
#include "KitLive.h"

namespace ts::kit
{
/** The loudest 60 ms of one hit, in dB, worked out to one side. */
float loudnessOf (const juce::String& liveSource, float tune = 0.0f);
/** A live layer a little different (by: how far its knobs may go, in their travel), as loud as it was. */
juce::String nudgeLive (const juce::String& source, juce::Random&, float by);
/** A drum's layer made of something else: another object or wave with the same job, or an object nobody asked for. */
juce::String swapLive (const juce::String& source, juce::Random&, int pad, bool invent);
/** Any source, a little different (KitBrowser.cpp). */
juce::String nudgeSource (const juce::String& source, juce::Random&, float by);
} // namespace ts::kit
