#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include "KitFx.h"

namespace ts::kit
{
//==============================================================================
/** Kitsmith's recorded percussion: real big drums, timpani, snares, cymbals, gongs and metals (VSCO 2 CE,
    public domain), built in. A source "perc:Big Drum Mallet 1" plays one as it is. */
struct PercEntry { juce::String name, kind; const char* data = nullptr; size_t size = 0; };
const std::vector<PercEntry>& percBank();
/** The names, optionally of one kind ("taiko", "boom", "timpani", "snare", "metal", "gong", "swell", ...). */
juce::StringArray percNames (const juce::String& kind = {});
bool loadPerc (const juce::String& name, juce::AudioBuffer<float>& out, double& rate);

/** A big room for offline renders: a synthetic stereo hall impulse (early reflections, a diffuse tail that
    darkens as it decays) convolved by FFT. size 0..1 (small room .. cathedral), bright 0..1, mix 0..1. */
void hall (juce::AudioBuffer<float>& buf, double sampleRate, float size, float bright, float mix, int seed = 7);

//==============================================================================
/** A designed sound: any source (recorded, hybrid, synthesised, a file) through the processing the big
    cinematic libraries are known for, rendered once: an ensemble of players, a sub octave under it, punch
    (transient shaping and parallel compression), grit (analog-style drive), crush, a tone tilt, a real hall,
    then glued and levelled. Source: "designed:players,spread,tune,punch,grit,tone,room,sub,crush,width,length,rev,seed|<base>". */
struct Designed
{
    juce::String base;      // "perc:Big Drum Mallet 1", "hybrid:...", "synth:...", or a file
    float players = 0.0f;   // 1 .. 8 players together
    float spread = 0.3f;    // how loose they are (timing and tuning)
    float tune = 0.0f;      // semitones
    float punch = 0.5f;     // softer .. slammed transients
    float grit = 0.0f;      // clean .. driven hard
    float tone = 0.5f;      // dark .. bright
    float room = 0.3f;      // dry .. huge hall
    float sub = 0.0f;       // an octave below, under it
    float crush = 0.0f;     // bits and rate
    float width = 0.5f;     // mono .. wide
    float length = 1.0f;    // how much of it (a shorter hit)
    bool reverse = false;   // played backwards, room and all (it swells in)
    int seed = 1;

    juce::String toSource() const;
    static bool fromSource (const juce::String&, Designed&);
    juce::String describe() const;   // "Big Drum Mallet x6, gritty, huge hall"
    void render (double sampleRate, juce::AudioBuffer<float>& out) const;
};

//==============================================================================
/** A designed kit: sixteen pads, each a stack of layers with its own settings and effects, and the kit's
    master chain, Punish and Twist. */
struct DesignedKit
{
    struct Layer { juce::String source; float gainDb = 0, tune = 0, pan = 0; int velLo = 1, velHi = 127; };
    struct FxDef { Fx::Type type = Fx::Off; float k[Fx::numKnobs] {}; float mix = 1.0f; };
    struct Pad
    {
        juce::String label;
        std::vector<Layer> layers;
        std::vector<FxDef> fx;
        float tune = 0, pan = 0, volDb = 0, decayPct = 100;
        int mode = 0;   // 0 stack, 1 round-robin, 2 random, 3 band-split (layers: low, mid, high)
        float xLo = 180.0f, xHi = 2500.0f;
        bool level = false;   // volDb is its volume as it is (measured), not worked out from the layers
    };
    juce::String name, blurb, masterChain { "Analog Chain" };
    juce::String category { "Cinematic" };   // the kit menu's group: Rock, Metal, Pop & Punk, Indie, Industrial, Cinematic ...
    float punish = 0, twist = 0, volumeDb = -3;
    std::array<Pad, 16> pads;
};
const std::vector<DesignedKit>& designedKits();
/** The acoustic kits: a real rock kit (the Salamander Drumkit, built in) tuned, processed and mixed for rock, metal,
    punk, indie and pop, with velocity layers and round robins on every drum (KitAcoustic.cpp). */
const std::vector<DesignedKit>& acousticKits();
/** The brutal kits (after Damage, Damage 2 and Oblivion): punchy, dirty, aggressive hybrids. Also in designedKits(). */
const std::vector<DesignedKit>& brutalKits();
/** A fresh designed kit from the dice: recorded drums and hybrid layers in one character, with effects. */
DesignedKit diceDesignedKit (juce::Random&);
/** A fresh designed sound for one pad (its place on the kit decides what it can be). */
DesignedKit::Pad diceDesignedPad (int pad, juce::Random&);
} // namespace ts::kit
