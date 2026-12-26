#pragma once

#include "Family/Theme.h"
#include "Family/Knobs.h"
#include "Kitsmith.h"

namespace ts
{
/** Kitsmith's window. Sixteen pads on the left (click to play, drop samples on them); on the right the
    selected pad: its sample drawn large with the envelope over it (drag the points), its sound, its layers,
    its three effects, and the kit's master effects. Dice and locks throughout. */
class KitsmithEditor : public juce::AudioProcessorEditor,
                       public juce::FileDragAndDropTarget,
                       public juce::DragAndDropTarget,
                       private juce::Timer
{
public:
    explicit KitsmithEditor (KitsmithProcessor&);
    /** The kit's colour (Tracksmith: the drums colour from Settings). */
    static void setAccent (juce::Colour);
    ~KitsmithEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hoverPad = hoverGlyph = -1; repaint(); }

    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
    void fileDragMove (const juce::StringArray&, int x, int y) override { setDropPad (padAt ({ x, y })); }
    void fileDragExit (const juce::StringArray&) override { setDropPad (-1); }
    void filesDropped (const juce::StringArray& files, int x, int y) override;
    bool isInterestedInDragSource (const SourceDetails& d) override { return d.description.toString().startsWith ("file|"); }
    void itemDragMove (const SourceDetails& d) override { setDropPad (padAt (d.localPosition)); }
    void itemDragExit (const SourceDetails&) override { setDropPad (-1); }
    void itemDropped (const SourceDetails& d) override;

    KitsmithProcessor& proc;
    int selected = 0, selectedLayer = 0;
    void say (const juce::String& s) { status = s; statusAt = juce::Time::getMillisecondCounter(); repaint(); }
    void chooseSamples (int pad, bool add);

private:
    class WaveEnv;
    class SoundPage;
    class LayersPage;
    class FxSlot;
    class FxPage;
    class SectionBar;
    class BrowsePanel;
    void showBrowser (bool);

    void timerCallback() override;
    juce::Rectangle<int> padArea (int) const;
    juce::Rectangle<float> padStrip (int) const;      // the pad's dice / lock / mute / solo
    int padStripH (int) const { return 20; }
    void padGlyph (int pad, int which);              // 0 dice, 1 lock, 2 mute, 3 solo
    int hoverPad = -1, hoverGlyph = -1;
    int padAt (juce::Point<int>) const;
    void setDropPad (int p) { if (p != dropPad) { dropPad = p; repaint(); } }
    void selectPad (int);
    void syncControls();
    void dropFiles (const juce::StringArray& files, int pad);
    void addFiles (const juce::StringArray& files, int pad, bool add);
    void kitMenu();
    void padMenu (int pad);
    void showTab (int);
    float diceAmount() const;

    int dropPad = -1, lastVersion = -1, tab = 0;
    std::array<float, KitsmithProcessor::numPads> flash {};
    // the header
    juce::TextButton kitBtn, multiOut { "Split to mixer" };
    IconButton diceKit { "Roll the kit", icons::dice() };
    std::array<RotaryKnob, 5> kitKnobs;
    // the selected pad's head
    IconButton playBtn { "Play the pad", icons::play(), true }, dicePiece { "Roll this pad's sound", icons::dice() },
               diceSet { "Roll this pad's settings", icons::dice() }, lockBtn { "Lock", icons::lock (false) };
    RotaryKnob diceRange { "Dice range" };
    IconButton muteBtn { "Mute", icons::dice() }, soloBtn { "Solo", icons::dice() };
    SegmentedButtons tabs { { "SOUND", "LAYERS", "PAD FX", "MASTER FX" } };
    std::unique_ptr<SectionBar> sectionBar;
    std::unique_ptr<BrowsePanel> browsePanel;
    juce::TextButton browseBtn { "BROWSE" };
    std::unique_ptr<WaveEnv> wave;
    std::unique_ptr<SoundPage> soundPage;
    std::unique_ptr<LayersPage> layersPage;
    std::unique_ptr<FxPage> padFxPage, masterPage;
    juce::Rectangle<int> padHead;
    juce::String status;
    juce::uint32 statusAt = 0;
    std::unique_ptr<juce::Component> previewPanel;   // before the chooser: it outlives the dialog that shows it
    std::unique_ptr<juce::FileChooser> chooser;
};

} // namespace ts
