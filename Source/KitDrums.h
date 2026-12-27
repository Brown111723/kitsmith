#pragma once

#include "KitDesign.h"

namespace ts::kit
{
/** The modelled drums: played live from objects and waves (KitLive.h), no recordings. */
struct Drum { const char* name; const char* group; const char* tags; std::vector<const char*> layers; const char* fx; };
const std::vector<Drum>& drums();
int findDrum (const juce::String& name);
juce::StringArray drumGroups();
/** One as a pad (0..15: the hats' three pads are the same pair, shut, pedalled and open). */
DesignedKit::Pad drumPad (int drum, float tune = 0.0f, int pad = 0);
float drumLevel (const juce::String& group);      // where it sits in a kit, in dB
/** The ones that suit a pad's place. */
std::vector<int> drumsForPad (int pad);

struct ModelledKit { const char* name; const char* category; const char* blurb; const char* tags; const char* chain; float punish; const char* drums; };
const std::vector<ModelledKit>& modelledKits();
DesignedKit modelledKit (const ModelledKit&);
} // namespace ts::kit
