#pragma once

#include "KitUi.h"
#include "Family/FamilyPanel.h"

namespace ts
{
/** Kitsmith's window, drawn at 1280 x 880 and scaled to fit, in the look it shares with Synsmith. The sixteen pads run
    across the top of every page; under them:
      Browse    kits by kind and by tag (the dice follow it), and the modelled drums, one for a pad;
      Kit       the pads to play, the whole kit's knobs, and a mixer;
      Pad       the selected pad: its layers, what each is made of, and the pad's own shaping;
      Pattern   a rhythm for the kit, step by step: rolled, drawn, or a loop's own;
      Effects   every pad's side by side, the selected pad's three, and the kit's four. */
class KitsmithEditor : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, public juce::DragAndDropTarget, private juce::Timer
{
public:
    explicit KitsmithEditor (KitsmithProcessor&);
    ~KitsmithEditor() override;
    /** The kit's colour (Tracksmith: the drums colour from Settings). */
    static void setAccent (juce::Colour);
    static juce::Colour accent();
    void paint (juce::Graphics& g) override { g.fillAll (col::bg); }
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
    void fileDragMove (const juce::StringArray&, int x, int y) override { drop (padAt ({ x, y })); }
    void fileDragExit (const juce::StringArray&) override { drop (-1); }
    void filesDropped (const juce::StringArray& f, int x, int y) override { dropFiles (f, padAt ({ x, y })); }
    bool isInterestedInDragSource (const SourceDetails& d) override { return d.description.toString().startsWith ("file|"); }
    void itemDragMove (const SourceDetails& d) override { drop (padAt (d.localPosition)); }
    void itemDragExit (const SourceDetails&) override { drop (-1); }
    void itemDropped (const SourceDetails& d) override { dropFiles ({ d.description.toString().fromFirstOccurrenceOf ("file|", false, false) }, padAt (d.localPosition)); }

    KitsmithProcessor& proc;
    /** Match for a whole song. */
    void showFamily (bool);
    int selected = 0, layer = 0;
    juce::Colour padColour (int pad) const { return kitPadColour (proc, pad); }
    void select (int pad, bool play = false);
    void selectLayer (int);
    void hit (int pad, float velocity);
    /** A knob has moved (nothing else about the kit has changed). */
    void touched();
    void rebuild();
    enum PageId { Browse = 0, Kit, Pad, Pattern, Effects, numPages };
    void showPage (int);
    /** What the dice did, or anything else worth a line. */
    void say (const juce::String&);
    std::array<float, KitsmithProcessor::numPads> flash {};

    void chooseSamples (int pad, bool add);
    void cutLoop (const juce::String& path, int part);      // KitsmithProcessor::LoopPart
    void padMenu (int pad);
    void addLayerMenu (juce::Component& under);
    void pick (std::unique_ptr<kitui::Picker>, juce::Rectangle<int> area);
    void closePicker();
    void pickDrum (int pad); void pickObject(); void pickWave();
    void step (int);
    static std::vector<kit::Layer>& copied();
    static constexpr int W = 1280, H = 880;

private:
    struct Content : juce::Component { explicit Content (KitsmithEditor& e) : ed (e) {} void paint (juce::Graphics&) override; KitsmithEditor& ed; } content;
    struct Strip;
    struct Veil : juce::Component { std::function<void()> onClick; void mouseDown (const juce::MouseEvent&) override { if (onClick) onClick(); } } veil;
    void timerCallback() override;
    int padAt (juce::Point<int>) const;
    void drop (int pad);
    void dropFiles (const juce::StringArray&, int pad);
    void addFiles (const juce::StringArray&, int pad, bool add);
    void kitMenu();
    juce::String signature() const;
    int page = Kit, over = -1, lastVersion = -1;
    juce::String sig, note; juce::uint32 noteAt = 0;
    std::unique_ptr<kitui::Page> pages[numPages];
    std::unique_ptr<Strip> strip;
    ui::Press prev { juce::String::fromUTF8 ("\xe2\x80\xb9") }, next { juce::String::fromUTF8 ("\xe2\x80\xba") }, name { "", true }, undoBtn { "Undo" }, redoBtn { "Redo" }, helpBtn { "?" };
    juce::OwnedArray<ui::Press> tabs;
    kitui::Dice everything { "a whole kit" };
    kitui::MatchButton matcher { *this };
    ui::BestOf bestOf;
    std::unique_ptr<ui::FamilyPanel> familyPanel;
    std::unique_ptr<kitui::Picker> picker;
    struct Tips : juce::TooltipWindow { using juce::TooltipWindow::TooltipWindow; juce::String getTipFor (juce::Component& c) override { return on() ? juce::TooltipWindow::getTipFor (c) : juce::String(); } static bool& on(); } tips { this, 600 };
    std::unique_ptr<juce::Component> previewPanel;   // before the chooser: it outlives the dialog that shows it
    std::unique_ptr<juce::FileChooser> chooser;
};
} // namespace ts
