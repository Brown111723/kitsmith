#pragma once

#include "Family/Panel.h"
#include "Family/BestOf.h"
#include "KitColours.h"
#include "Kitsmith.h"
#include "KitDrums.h"

namespace ts
{
class KitsmithEditor;

/** Kitsmith's own controls, in the look it shares with Synsmith (Rigsmith's Family/Panel.h). */
namespace kitui
{
using namespace ui;
const juce::Colour sampleCol { 0xff6ED69A };

/** Anything a knob can turn: a pad's or the kit's parameter, a live layer's knob, an effect's. */
struct Val
{
    juce::String name, tip;
    std::function<float()> p;                     // 0..1
    std::function<void (float)> setP;
    std::function<juce::String()> text;
    std::function<void (juce::String)> type;      // typed in
    float def = 0; bool two = false;              // where it starts; fills from the middle
    float semis = 0;                              // its range if it is a pitch (lands on whole ones)
    bool ok() const { return p != nullptr; }
};
Val valFor (juce::RangedAudioParameter*, juce::String name, juce::String tip = {});
Val valFor (KitsmithProcessor&, std::shared_ptr<kit::Live>, int param, juce::String name);
Val valFor (std::shared_ptr<kit::Live>, std::atomic<float> kit::Live::*, juce::String name, float lo, float hi, float mid, juce::String unit, float def, juce::String tip);
Val valFx (KitsmithProcessor&, int pad, int slot, int knob);

class Turn : public juce::Component, public juce::TooltipClient
{
public:
    Turn (KitsmithEditor& e, Val v, juce::Colour c, float size = 46.0f) : val (std::move (v)), colour (c), ed (e), dia (size) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { dragging = false; repaint(); }
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); } void mouseExit (const juce::MouseEvent&) override { repaint(); }
    juce::String getTooltip() override { return val.name + ": " + (val.ok() ? val.text() : juce::String()) + (val.tip.isEmpty() ? juce::String() : "\n" + val.tip); }
    void typeIn();
    Val val; juce::Colour colour; bool cell = false;       // cell: a letter and a value, not a ring
private:
    void changed();
    KitsmithEditor& ed; float dia; bool dragging = false, fine = false; float start = 0, moved = 0; juce::Point<float> last; std::unique_ptr<juce::TextEditor> box;
};

/** Dice and lock, as on Synsmith: where the dice is clicked is how far it goes. */
class Dice : public juce::Component, public juce::TooltipClient
{
public:
    Dice (juce::String w, bool bare = false) : what (std::move (w)), plainLook (bare) {}
    std::function<void (float)> roll; std::function<bool()> locked; std::function<void()> lock, menu;      // menu: right-click
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override { repaint(); } void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
    juce::String getTooltip() override;
    juce::String what;
    /** Draws the dice, filled as far as x (under 0: not under the mouse). */
    static void draw (juce::Graphics&, juce::Rectangle<float>, float x, bool locked);
    static float amountAt (juce::Rectangle<float> r, float x) { return juce::jlimit (0.0f, 1.0f, (x - r.getX() - 3.0f) / juce::jmax (1.0f, r.getWidth() - 6.0f)); }
    static juce::String wordFor (float a) { return a < 0.2f ? "a nudge" : a < 0.42f ? "subtle" : a < 0.68f ? "a new take" : a < 0.88f ? "bold" : "wild"; }
private:
    bool plainLook;
};

/** Match, as on Synsmith: a kit that belongs with another sound. The arrow says which. */
class MatchButton : public juce::Component, public juce::TooltipClient
{
public:
    explicit MatchButton (KitsmithEditor& e) : ed (e) {}
    void open() { menu (0.35f); }
    void paint (juce::Graphics&) override; void mouseDown (const juce::MouseEvent&) override; juce::String getTooltip() override;
    void mouseMove (const juce::MouseEvent&) override { repaint(); } void mouseExit (const juce::MouseEvent&) override { repaint(); }
    juce::String target() const;
private:
    void menu (float amount); void go (const juce::String& to, float amount); KitsmithEditor& ed;
};

/** A browser over the page: pictures to choose from, by group. */
class Picker : public juce::Component
{
public:
    struct Item { juce::String group, name, about; std::function<void (juce::Graphics&, juce::Rectangle<float>)> draw; std::function<void()> choose, listen; };
    Picker (juce::String title, juce::String hint, std::vector<Item>, std::function<void()> close);
    void paint (juce::Graphics&) override; void resized() override; void mouseDown (const juce::MouseEvent&) override {}
private:
    struct Grid : juce::Component { explicit Grid (Picker& p) : o (p) {} Picker& o; int hover = -1; juce::Rectangle<float> at (int) const; void paint (juce::Graphics&) override; int hit (juce::Point<float>) const; void mouseMove (const juce::MouseEvent&) override; void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); } void mouseUp (const juce::MouseEvent&) override; } grid { *this };
    void refill(); juce::String title, hint, group; std::vector<Item> items; std::vector<int> shown; std::function<void()> onClose; juce::Viewport view; juce::OwnedArray<Press> groups; Press shut { "Close" }; juce::TextEditor search;
};

/** A picture of a layer: its object, its wave, or its sample. */
void drawLayer (juce::Graphics&, juce::Rectangle<float>, const kit::Layer&, juce::Colour, float ringing, double time, bool small);
juce::Colour colourOf (const kit::Layer&);
/** One hit of a live layer, as a waveform (kept until its text changes). */
struct HitPicture { juce::String of; std::vector<float> top; double seconds = 1; void follow (const kit::Layer&); };

class Page : public juce::Component
{
public:
    explicit Page (KitsmithEditor& e) : ed (e) {}
    virtual void build() = 0;      // the kit, the pad or the layer is another one: make the controls again
    virtual void tick() {}         // 30 times a second while it shows
    KitsmithEditor& ed;
};
std::unique_ptr<Page> makeBrowsePage (KitsmithEditor&);
std::unique_ptr<Page> makeKitPage (KitsmithEditor&);
std::unique_ptr<Page> makePadPage (KitsmithEditor&);
std::unique_ptr<Page> makeFxPage (KitsmithEditor&);
std::unique_ptr<Page> makePatternPage (KitsmithEditor&);
/** The user's own sounds: in place of the kits on the Browse page. */
std::unique_ptr<Page> makeSoundsView (KitsmithEditor&);
}
} // namespace ts
