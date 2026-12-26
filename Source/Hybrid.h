#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

namespace ts::kit
{
/** Kitsmith's hybrid (cinematic / industrial) drums, built rather than sampled: drumheads struck and ringing
    at a real membrane's overtones (taikos, war drums, big toms) with the pitch drop of a slackening skin,
    struck metal (plates, pipes, anvils) at its clashing inharmonic partials, scrapes and chains made of many
    tiny impacts, sub drops, noise cracks, risers, whooshes, reversed swells and glitches - each played by an
    ensemble of players (their timing, tuning and strength a little apart) in a modelled room or hall, then
    driven and crushed. Rendered once into a sample, like the other synthesised drums.
    Source: "hybrid:<kind>:tone,body,size,grit,decay,pitch,players,metal,sub,seed[,flavour]" (each 0..1). */
struct Hybrid
{
    enum Kind { Taiko, Boom, Tom, Metal, Pipe, Anvil, Scrape, Chain, Sub, Impact, Crack, Stomp, Ticks, Shaker, Riser, Whoosh, Reverse, Glitch, Gong, Braam, Thud, Snap, numKinds };
    Kind kind = Taiko;
    float tone = 0.5f;     // dark .. bright (felt mallet .. wooden stick, dull .. ringing metal)
    float body = 0.5f;     // the weight and length of the low end
    float size = 0.5f;     // the room: dry .. huge hall
    float grit = 0.2f;     // clean .. driven .. crushed
    float decay = 0.5f;    // short .. long (a riser's length)
    float pitch = 0.5f;    // low .. high
    float players = 0.2f;  // 1 .. 8 players together
    float metal = 0.0f;    // an Impact's metal layer
    float sub = 0.0f;      // an Impact's sub layer
    int seed = 1;
    int flavour = 0;       // a variant of the kind (a sub drop: sine, 808, growl, detuned, wobble, whomp ...)

    static int flavours (Kind);                     // how many variants a kind has
    static juce::String flavourName (Kind, int);    // "808", "growl" ...

    static const juce::StringArray& kindKeys();     // "taiko", "boom", ...
    static const juce::StringArray& kindNames();    // "Taiko", "War Drum", ...
    static Kind kindFromName (const juce::String&); // loose: "war drum" -> Boom, "anvil" -> Anvil
    juce::String toSource() const;
    static bool fromSource (const juce::String&, Hybrid&);
    juce::String describe() const;                  // "Huge gritty taiko ensemble"
    void render (double sampleRate, juce::AudioBuffer<float>& out) const;
};

/** The hybrid kits: name, then a sound for each of Kitsmith's sixteen pads (and its name on that kit). */
struct HybridKit
{
    juce::String name, blurb;
    struct PadSound
    {
        juce::String label;
        Hybrid sound;
        /** A band-split pad (like a Rigsmith split): three sounds for its lows, mids and highs at two crossovers. Empty: one sound. */
        std::vector<Hybrid> bands;
        float xLo = 160.0f, xHi = 2800.0f;
        juce::StringArray sources() const;
    };
    std::array<PadSound, 16> pads;
};
const std::vector<HybridKit>& hybridKits();
/** A fresh hybrid kit from a seed: one shared character, each pad a kind that suits its place. */
HybridKit diceHybridKit (juce::Random&);
/** A fresh hybrid sound for a pad (index into Kitsmith's pads), in a kit's character if given. */
Hybrid diceHybridPad (int pad, juce::Random&, const Hybrid* character = nullptr);
/** The same, sometimes as a band-split stack (a sub under it, a crack over it). */
HybridKit::PadSound diceHybridPadSound (int pad, juce::Random&, const Hybrid* character = nullptr);
} // namespace ts::kit
