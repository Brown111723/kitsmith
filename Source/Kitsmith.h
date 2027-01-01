#pragma once

#include "Family/BuiltIn.h"
#include "Hybrid.h"
#include "KitFx.h"
#include "KitDesign.h"
#include "KitBrowser.h"
#include "KitLive.h"
#include "KitPattern.h"
#include "Engine/Judge.h"
#include "Engine/Kin.h"
#include <juce_audio_formats/juce_audio_formats.h>

namespace ts
{
namespace kit
{
/** What a drum is: decides which samples the dice reach for and how a synthesised one is built. */
enum class Piece { Kick, Snare, Stick, Clap, HatClosed, HatPedal, HatOpen, Tom, Crash, Ride, Bell, China, Splash, Cowbell, Tamb, Shaker, Perc, Unknown };
juce::String pieceName (Piece);
/** From a sample's file and folder names ("BD_808_03.wav", "Snares/Tight 2.wav"). Unknown if nothing fits. */
Piece classify (const juce::File&);

/** A synthesised drum: five characters 0..1 and a seed. Rendered once into a sample, then played like any other. */
struct Synth
{
    Piece piece = Piece::Kick;
    float tone = 0.5f, body = 0.5f, snap = 0.5f, decay = 0.5f, dirt = 0.2f, pitch = 0.5f;   // pitch: toms low..high
    int seed = 1;
    juce::String toSource() const;                       // "synth:kick:0.5,0.5,0.5,0.5,0.2,0.5,1"
    static bool fromSource (const juce::String&, Synth&);
    juce::String describe() const;                       // "Deep long kick"
    void render (double sampleRate, juce::AudioBuffer<float>& out) const;
};

struct Sample : juce::ReferenceCountedObject
{
    using Ptr = juce::ReferenceCountedObjectPtr<Sample>;
    juce::AudioBuffer<float> audio;   // 1 or 2 channels
    double rate = 48000;
    juce::String source, name;        // a file path or a synth source; what the pad shows
    std::vector<float> thumb;         // peaks for the editor
};
/** Loads a file (the first 30 seconds) or renders a synth source. Null if it can't. */
Sample::Ptr loadSample (const juce::String& source);

struct Layer
{
    juce::String source;
    float gainDb = 0, pan = 0, tune = 0;
    int velLo = 1, velHi = 127;
    float start = 0.0f;      // where it starts playing (0..0.95 of its length)
    bool reverse = false;    // played backwards (it swells into the end)
    bool locked = false;     // the dice leave this layer alone
    bool muted = false, solo = false;   // a soloed layer silences the pad's other (unsoloed) layers
    Sample::Ptr sample;
    std::shared_ptr<Live> live;         // played, not played back: a modelled object or a wave (then there is no sample)
    bool ready = false;                 // (its live one is prepared)
    /** What it is now, as a source (a live layer's knobs move). */
    juce::String current() const { return live != nullptr ? live->write() : source; }
    juce::String name() const { return live != nullptr ? live->name() : sample != nullptr ? sample->name : "Missing: " + juce::File (source).getFileName(); }
    bool ok() const { return live != nullptr || sample != nullptr; }
};
/** A layer from any source. ok() says whether there was one. */
Layer makeLayer (const juce::String& source);

/** The sample folders the dice choose from, and what's in them (scanned once, then cached). */
struct Library
{
    struct Entry { juce::File file; Piece piece; juce::String folder; };
    static juce::StringArray& folders();          // set by the app (Settings), read by every Kitsmith
    static const std::vector<Entry>& entries (bool rescan = false);
    static juce::File defaultFolder();            // Documents/Tracksmith/Samples
};

/** Built-in kits, all synthesised (nothing to install): "Studio", "808", "Rock", "Lo-fi", "Electro", then the hybrid kits. */
juce::StringArray factoryKits();
juce::StringArray classicKits();
juce::StringArray designedKitNames();   // recorded drums, designed and processed (KitDesign.h)
bool isHybridKit (const juce::String& name);
/** The kit menu's groups, in order, and which a built-in kit is in. */
juce::StringArray kitCategories();
/** A classic (synthesised) kit as a designed kit, for the browser's breeding. */
DesignedKit classicSnapshot (const juce::String& kitName);
juce::String kitCategory (const juce::String& kitName);
}

//==============================================================================
/** Kitsmith: sixteen pads on the General MIDI drum map. Each pad stacks, velocity-switches or round-robins any
    number of samples (your files, or synthesised drums so it plays out of the box), and has its own volume,
    pan, tune, envelope, filter, EQ, drive, choke group and mixer output. Dice for the whole kit, one piece, or
    the settings; locked pads are left alone. */
class KitsmithProcessor : public BuiltInProcessor, public rig::kin::Member
{
public:
    static constexpr int numPads = 16, numOuts = 8, maxVoices = 64;
    /** A pad's own controls. pDecay is the Length (how much of the sample plays); the envelope is Attack, Hold,
        Decay to the Sustain level, and Release (at the end of the Length, or at note-off when Gate is on). */
    enum PadParam { pVol, pPan, pTune, pAttack, pDecay, pFilter, pCutoff, pReso, pLow, pMid, pMidHz, pHigh, pDrive, pOut, pChoke, pVelSens, pMute,
                    pHold, pDec, pSus, pRel, pGate, numPadParams };
    static constexpr int numPadFx = 3, numMasterFx = 4;
    static constexpr float holdFull = 4000.0f;   // Hold at its top: until the Length ends
    /** How a pad's layers play: all at once, taking turns, at random, or split into frequency bands like a
        Rigsmith split (layer 1 the lows, 2 the mids, 3 and up the highs, at the pad's two crossovers). */
    enum LayerMode { Stack = 0, RoundRobin, Random, Bands, numLayerModes };

    struct Pad
    {
        int note = 36;
        juce::String name;
        kit::Piece piece = kit::Piece::Kick;
        std::array<juce::RangedAudioParameter*, numPadParams> params {};
        float value (int p) const;   // in the parameter's own units
        void setValue (int p, float v);
    };

    KitsmithProcessor();
    ~KitsmithProcessor() override;

    bool acceptsMidi() const override { return true; }
    bool isBusesLayoutSupported (const BusesLayout&) const override { return true; }
    void prepareToPlay (double sampleRate, int maxBlock) override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void reset() override;
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;
    double getTailLengthSeconds() const override { return 4.0; }

    //--- pads (message thread) ------------------------------------------------------------------
    Pad& getPad (int i) noexcept { return pads[(size_t) i]; }
    int padForNote (int note) const noexcept;
    /** "kick", "Snare", "hi-hat open", "36", "pad 3" -> index, or -1. */
    int findPad (const juce::String& nameOrNote) const;
    std::vector<kit::Layer> getLayers (int pad) const;
    int getLayerMode (int pad) const;
    bool isLocked (int pad) const { return locked[(size_t) pad]; }
    void setLocked (int pad, bool l) { locked[(size_t) pad] = l; edited(); }
    /** Solo: while any pad is soloed only soloed pads sound. Mute is the pad's Mute parameter. */
    bool isSolo (int pad) const { return padSolo[(size_t) pad].load(); }
    void setSolo (int pad, bool s) { padSolo[(size_t) pad] = s; version++; }
    bool isMuted (int pad) const { return pads[(size_t) pad].value (pMute) > 0.5f; }
    void setMuted (int pad, bool m) { pads[(size_t) pad].setValue (pMute, m ? 1.0f : 0.0f); version++; }
    /** A layer's lock, mute and solo. */
    void setLayerFlags (int pad, int layer, bool locked, bool muted, bool solo);
    /** One layer's sound rolled again (its settings stay); the pad's other layers are left alone. */
    juce::String diceLayer (int pad, int layer, int seed = -1);
    juce::String dicePieceRaw (int pad, int seed);
    juce::String diceKitRaw (int seed);   // dicePiece without keeping locked layers
    /** The sections of a pad the dice can be kept off: its sound (settings), its layers, its effects; and the master. */
    enum Section { SecSound = 0, SecLayers, SecPadFx, SecMaster, numSections };
    bool isSectionLocked (int pad, int section) const
    {
        return section == SecMaster ? masterLocked : sectionLock[(size_t) juce::jlimit (0, numPads - 1, pad)][(size_t) juce::jlimit (0, 2, section)];
    }
    void setSectionLocked (int pad, int section, bool l);
    /** Rolls one section of a pad (the master: its chain). Locked layers and slots stay. */
    juce::String diceSection (int pad, int section, float amount = 1.0f);
    void setLayerMode (int pad, int mode);
    /** A Bands pad's crossovers (Hz): low|mid and mid|high. */
    std::pair<float, float> getCrossovers (int pad) const;
    void setCrossovers (int pad, float lowMid, float midHigh);
    /** Replaces the pad's samples (replace) or adds to them. Sources are files or synth sources. */
    bool setSamples (int pad, const juce::StringArray& sources, bool replace, juce::String* error = nullptr);
    void removeLayer (int pad, int layer);
    void setLayer (int pad, int layer, const kit::Layer& settings);   // gain, pan, tune, velocity range
    juce::String describePad (int pad) const;                          // "Kick: 808 Sub.wav (+2 layers)"
    /** The mixer channel name for an output (1..7): the pads that play through it ("War Drum", "Taiko High / Taiko Low"). */
    juce::String outputName (int out) const;

    //--- effects: three slots on each pad, four on the kit's master ---------------------------------
    kit::FxSettings& padFx (int pad, int slot) { return padFxSet[(size_t) juce::jlimit (0, numPads - 1, pad)][(size_t) juce::jlimit (0, numPadFx - 1, slot)]; }
    kit::FxSettings& masterFx (int slot) { return masterFxSet[(size_t) juce::jlimit (0, numMasterFx - 1, slot)]; }
    /** Puts an effect in a slot (pad < 0: the master), its knobs at their defaults. Message thread. */
    void setFxType (int pad, int slot, kit::Fx::Type);
    /** A slot's knob or mix (knob -1), clamped to its range. */
    void setFxKnob (int pad, int slot, int knob, float value);
    /** Rolls effects: one slot, or (slot < 0) every unlocked slot of a pad / the master (pad < 0). amount 1 = fresh. */
    void diceFx (int pad, int slot, float amount = 1.0f, int seed = -1);
    /** Named chains for the master ("Analog Chain", "Trailer Glue", ...) and their names. */
    static juce::StringArray masterChains();
    bool loadMasterChain (const juce::String& name);
    /** Plays a sample file (or source) right now on the kit's output, for auditioning; empty stops it. */
    void preview (const juce::String& source);

    //--- kits ---------------------------------------------------------------------------------------
    juce::String kitName { "Studio" };
    void loadFactoryKit (const juce::String& name);
    /** Puts a designed kit on the pads (all of them, or only the unlocked ones). */
    void applyDesignedKit (const kit::DesignedKit&, bool keepLocked);
    void applyDesignedPad (int pad, const kit::DesignedKit::Pad&);
    bool saveKit (const juce::File&);
    bool loadKit (const juce::File&);
    static juce::File kitsFolder();   // Documents/Tracksmith/Kits

    //--- dice -----------------------------------------------------------------------------------------
    /** A whole new kit from your sample folders (pieces that sound like they belong together), or freshly
        synthesised drums with one shared character when there are no samples. Locked pads stay. */
    juce::String diceKit (int seed = -1);
    /** A new sound for one pad. */
    juce::String dicePiece (int pad, int seed = -1);
    /** The dice as the window has them. amount: 0 a nudge (everything stays itself, its settings move), from about 0.4 on
        parts are replaced, 1 anything. They follow the browser's filter; each is one step to undo; locks are kept. */
    void rollKit (float amount, rig::judge::Traits* heard = nullptr);
    /** Many rolls of the kit, made and listened to on other threads (Judge.h), and one of them put in place. */
    std::unique_ptr<rig::judge::Contest> contest (float amount, int howMany = 40, double seconds = 6.0);
    void put (const rig::judge::Entry&);
    rig::judge::Traits hear() const;
    /** Which effects the words chosen in Browse ask for: the word, and that in a sentence. */
    std::vector<std::pair<juce::String, juce::String>> dressPlan() const;
    void rollPad (int pad, float amount);
    void rollLayer (int pad, int layer, float amount);
    void rollFx (int pad, int slot, float amount);      // pad < 0: the master; slot < 0: all of them
    /** The kits the dice breed from now (none: the old ways, by diceStyle). */
    std::vector<int> dicePool() const;
    /** How loud a few hits of it are together, in dB, with its Volume at 0 (worked out to one side). */
    float loudness (rig::judge::Traits* heard = nullptr) const;
    /** Puts a modelled drum (KitDrums.h) on a pad. */
    void putDrum (int pad, int drum);
    /** The pad's (pad < 0: every unlocked pad's) settings. amount 1 = fresh, small = a subtle variation. */
    void diceSettings (int pad, float amount, int seed = -1);
    /** Routes each pad to its group's mixer output (Kick, Snare, Hats, Toms, Cymbals, Perc), or all back to Main. */
    void setMultiOut (bool on);
    bool isMultiOut() const;

    /** Plays a hit now (the editor's pads, the drum editor). Any thread. */
    void audition (int note, float velocity) { auditionVel.store (velocity); auditionNote.store (note); }
    std::array<std::atomic<float>, numPads> padPeak {};
    /** The pieces it plays, for the drum editor's rows (top to bottom). */
    static const std::vector<std::pair<int, juce::String>>& kitMap();
    /** Bumped whenever samples or the kit change (the editor repaints). */
    std::atomic<int> version { 0 };
    /** The app's hooks: the session is dirty; make / remove the mixer channels for the outputs. */
    static std::function<void (KitsmithProcessor&)>& onEdited() { static std::function<void (KitsmithProcessor&)> f; return f; }
    static std::function<void (KitsmithProcessor&, bool on)>& onMultiOut() { static std::function<void (KitsmithProcessor&, bool)> f; return f; }

    juce::AudioParameterFloat* volume = nullptr;   // dB
    juce::AudioParameterFloat* tune = nullptr;     // semitones
    juce::AudioParameterFloat* decay = nullptr;    // x length
    juce::AudioParameterFloat* punish = nullptr;   // %: parallel crush (compression and saturation)
    juce::AudioParameterFloat* twist = nullptr;    // %: movement (hits dive and sweep through a filter)
    juce::AudioParameterFloat* human = nullptr;    // %: how unlike each other the hits are

    //--- the family: others can match it, and it can match them (Rigsmith's Engine/Kin.h) ---------------
    juce::String kinName() const override { return (getTrack().isNotEmpty() ? getTrack() : "Kitsmith " + juce::String (kinId)) + ": " + kitName; }
    juce::ValueTree kinSound() override;
    juce::String kinGuess() const override { return "Drums"; }
    bool kinCanBe (const juce::String& role) const override { return role == "Drums"; }
    bool kinGrow (const juce::ValueTree& from, const juce::String& name, const juce::String&, float amount) override { return matchTo (from, name, amount); }
    void updateTrackProperties (const TrackProperties& t) override { setTrack (t.name.value_or (juce::String())); }
    /** Makes the kit belong with another sound (a SOUND): the browser's kind of kit, or this one's shape, made of the other's
        wave, materials and dirts. amount: 0 close, 1 a distant cousin. One step to undo; false if nothing could change. */
    bool matchTo (const juce::ValueTree& sound, const juce::String& name, float amount);
    juce::String matchWhat;     // "open:<id>" or "kept:<name>"

    //--- the rhythm -----------------------------------------------------------------------------------
    const kit::Pattern& getPattern() const { return pattern; }
    void setPattern (const kit::Pattern&);
    void editPattern (const std::function<void (kit::Pattern&)>&);
    /** Round and round in the window (with the song it plays by itself, if it is set to). */
    void playPattern (bool);
    bool isPatternPlaying() const { return patternOn.load(); }
    float patternPlace() const { return patternStep.load(); }      // in steps (-1: not playing)
    bool hasTempo() const { return hasSongTempo.load(); }          // the song gives one
    double currentTempo() const { return hasSongTempo.load() ? bpm : (double) pattern.tempo; }
    void rollPattern (float amount);
    /** Two bars of it (or of a rhythm that suits the kit, if there is none), so a new kit is heard. Not over something that is playing. */
    void tryOut();
    juce::MidiFile patternMidiFile() const;
    /** The app's hook: puts the rhythm on the track, as a clip. Without one it is dragged out as a file. */
    static std::function<bool (KitsmithProcessor&)>& onPatternToTrack() { static std::function<bool (KitsmithProcessor&)> f; return f; }

    //--- the user's own sounds ------------------------------------------------------------------------
    enum LoopPart { Both, OnlySounds, OnlyRhythm };
    /** Cuts a loop into its drums, puts them on the pads and its rhythm in the pattern. One step to undo. */
    bool cutLoop (const juce::String& path, LoopPart, juce::String& error);

    //--- undo ---------------------------------------------------------------------------------------
    /** Remembers the kit as it is, before something changes it (message thread). */
    void checkpoint();
    bool undo();
    bool redo();
    bool canUndo() const { return ! undoStack.empty(); }
    bool canRedo() const { return ! redoStack.empty(); }
    /** The live layer itself, to turn its knobs (null: that layer is a sample). */
    kit::Live* liveLayer (int pad, int layer) const;
    /** One of its knobs has moved. */
    void liveEdited() { edited(); }
    /** What the kit dice builds: classic drums (from your samples, or synthesised) or hybrid ones. */
    enum DiceStyle { Classic = 0, Hybrid, Designed, Modelled };
    int diceStyle = Modelled;

    //--- the browser --------------------------------------------------------------------------------
    /** BROWSE's filter (category, tags, search, favourites). While it lets kits through and diceFollowsBrowser is
        on, the kit and pad dice breed from those kits (their sounds, effects and master chains). */
    kit::KitFilter browserFilter;
    bool diceFollowsBrowser = true;
    float diceNudge = 0.12f;   // how far a bred pad strays from its donor
    std::vector<int> browserPool() const;
    /** Loads a kit from the library (an index into kit::kitLibrary()). */
    bool loadLibraryKit (int index);

private:
    struct PadData : juce::ReferenceCountedObject
    {
        std::vector<kit::Layer> layers;
        int mode = Stack;
        float xLo = 180.0f, xHi = 2500.0f;   // the Bands crossovers
    };
    /** A Linkwitz-Riley (two Butterworths) band of a voice: 0 all, 1 low, 2 mid, 3 high. */
    struct BandSplit
    {
        int band = 0;
        float gLo = 0, gHi = 0;
        float s[2][4][2] {};   // [channel][stage][ic1, ic2]
        static float lp (float x, float g, float* st) noexcept;
        static float hp (float x, float g, float* st) noexcept;
        float process (float x, int ch) noexcept;
    };
    struct Voice
    {
        const kit::Sample* sample = nullptr;
        double pos = 0, step = 1, stepMul = 1, end = 0;
        float gainL = 0, gainR = 0, env = 0, attackStep = 1, decayMul = 1, fade = 1, fadeStep = 0;
        // the envelope: 0 attack, 1 hold, 2 decay, 3 sustain, 4 release
        int stage = 0;
        float holdLeft = 0, decCoef = 0, sus = 1, relCoef = 0;
        juce::int64 holdSamples = 0, age = 0;
        int pad = -1, note = -1;
        bool active = false, reverse = false, gated = false;
        BandSplit split;
    };
    struct PadDsp { int rr = 0; bool wasActive = false; std::array<BandSplit, 16> split; };
    struct Fx;   // the pads' filter and EQ state

    struct Sections { juce::ReferenceCountedObjectPtr<PadData> data; juce::String name; std::array<float, numPadParams> params {}; juce::StringArray fx; };
    Sections keepSections (int pad) const;
    void putBack (int pad, const Sections&);            // the locked ones
    void varyPad (int pad, juce::Random&, float amount);
    void varyFx (kit::FxSettings&, juce::Random&, float amount);
    kit::DesignedKit::Pad breedOne (const std::vector<int>& pool, int pad, juce::Random&, float amount) const;
    float padTune (int pad) const;
    void edited();
    void swapPad (int pad, juce::ReferenceCountedObjectPtr<PadData> next);
    void trigger (int pad, float velocity, int note);
    void applyHybridSound (int pad, const kit::HybridKit::PadSound&);
    void prepareSlot (int pad, int slot);   // buffers for the slot's effect (audio thread locked out)
    void buildDefaultPads();
    juce::XmlElement toXml() const;
    void fromXml (const juce::XmlElement&);

    std::array<Pad, numPads> pads;
    std::array<bool, numPads> locked {};
    std::array<std::atomic<bool>, numPads> padSolo {};
    std::array<std::array<bool, 3>, numPads> sectionLock {};
    bool masterLocked = false;
    /** After a re-roll: the pad's locked layers back in their places, the new sound in the others. */
    void keepLockedLayers (int pad, const std::vector<kit::Layer>& before);
    std::array<juce::ReferenceCountedObjectPtr<PadData>, numPads> padData;   // swapped under stateLock
    std::vector<juce::ReferenceCountedObjectPtr<PadData>> retired;           // freed on the message thread
    juce::SpinLock stateLock;
    std::array<Voice, maxVoices> voices;
    std::array<PadDsp, numPads> dsp;
    std::array<rig::RigBuses, numPads> buses;       // where a pad's live layers hear each other
    void readyLive (PadData&);                      // its live layers, for this sample rate
    std::unique_ptr<Fx> fx;
    struct Master;   // Punish and Twist, per output pair
    std::unique_ptr<Master> masterFxState;
    std::array<std::array<kit::FxSettings, numPadFx>, numPads> padFxSet;
    std::array<kit::FxSettings, numMasterFx> masterFxSet;
    std::array<std::array<kit::FxUnit, numPadFx>, numPads> padUnits;
    std::array<std::array<kit::FxUnit, numMasterFx>, 8> masterUnits;
    kit::Sample::Ptr previewSample;
    std::atomic<bool> previewStart { false };
    double previewPos = -1.0;
    double bpm = 120.0;
    juce::AudioBuffer<float> padBuf, partBuf;
    std::atomic<int> auditionNote { -1 };
    std::atomic<float> auditionVel { 0.8f };
    juce::Random rng;
    bool unseen = false;                            // made backstage, to try things
    std::unique_ptr<juce::Random> ownDice;          // (its own: the shared one is the message thread's)
    juce::Random& dice() { return ownDice != nullptr ? *ownDice : juce::Random::getSystemRandom(); }
    void dress (juce::Random&, int only = -1);      // effects on the pads, by the words chosen
    float grit() const, gritAllowed() const;         // how much dirt there is, and how much the words chosen ask for
    void easeOff();                                 // brings the one down to the other
    void putFx (int pad, kit::Fx::Type, juce::Random&);
    void takeSamples (juce::Random&, float amount, int only = -1);
    kit::Pattern pattern;
    struct Playing { struct Hit { double at = 0; int pad = 0; float vel = 0; }; std::array<Hit, 1000> hits; int n = 0; double beats = 8, step = 0.25, tempo = 120; bool withSong = false; void take (const kit::Pattern&); } playing, trying;     // the audio thread's copies (stateLock)
    std::atomic<bool> tryStart { false }; double tryLeft = 0;
    std::atomic<bool> patternOn { false }, patternRestart { false }, hasSongTempo { false }; std::atomic<float> patternStep { -1.0f };
    double patternAt = 0; std::array<int, numPads> letGoIn {}; juce::MidiBuffer patternMidi;
    const juce::MidiBuffer& patternInto (const juce::MidiBuffer&, int n, bool songPlays, double songAt);
    static kit::Layer same (const kit::Layer&, const juce::String& source);     // its settings, another sound
    bool holdUndo = false;
    std::vector<juce::String> undoStack, redoStack;
    double sr = 48000;
    int nextVoice = 0;
};

/** General MIDI drum names (35..81), for rows and for Claude. */
juce::String gmDrumName (int note);
int gmDrumNote (const juce::String& pieceName);

} // namespace ts
