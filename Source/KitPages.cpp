#include "KitsmithEditor.h"
#include "KitSamples.h"

namespace ts::kitui
{
using K = KitsmithProcessor;
namespace
{
/** A pad's place on the drum map, whatever is on it. */
juce::String kitPlace (int pad) { static const char* const n[16] { "Kick", "Snare", "Side stick", "Clap", "Hat", "Hat pedal", "Hat open", "Tom 1", "Tom 2", "Floor tom", "Crash", "Ride", "Ride bell", "China", "Splash", "Cowbell" }; return n[juce::jlimit (0, 15, pad)]; }

/** Kits: kinds down the left, tags across the top, cards, and the one you're on to the right. The dice follow it. */
class BrowsePage : public Page
{
public:
    explicit BrowsePage (KitsmithEditor& e) : Page (e), cards (*this)
    {
        search.setTextToShowWhenEmpty ("Search names, words, tags", soft); search.setFont (Fonts::ui (13)); search.setIndents (11, 9); search.setColour (juce::TextEditor::backgroundColourId, col::card); search.setColour (juce::TextEditor::outlineColourId, col::line2); search.setColour (juce::TextEditor::focusedOutlineColourId, wave);
        search.onTextChange = [this] { ed.proc.browserFilter.search = search.getText().trim(); refill(); }; search.onEscapeKey = [this] { search.clear(); }; addAndMakeVisible (search);
        follow.setTooltip ("On: every dice takes its parts from the kits shown here, and the big one makes a new kit of this kind"); follow.onClick = [this] { ed.proc.diceFollowsBrowser = ! ed.proc.diceFollowsBrowser; refill(); }; addAndMakeVisible (follow);
        clear.onClick = [this] { ed.proc.browserFilter = {}; search.setText ({}, false); refill(); }; addAndMakeVisible (clear);
        star.onClick = [this] { if (kit::findKitInfo (ed.proc.kitName) >= 0) { kit::toggleKitFavourite (ed.proc.kitName); if (kit::kitFavourites().contains (ed.proc.kitName)) rig::judge::Taste::get().add (ed.proc.hear(), rig::judge::Job::Beat, true, ed.proc.kitName); } refill(); }; addAndMakeVisible (star);
        drums.onClick = [this] { ed.pickDrum (ed.selected); }; addAndMakeVisible (drums);
        view2 = makeSoundsView (e); addChildComponent (*view2); which.get = [this] { return showing(); }; which.set = [this] (int i) { showing() = i; view2->setVisible (i == 1); if (i == 1) { view2->build(); view2->toFront (false); } which.toFront (false); repaint(); }; which.even = true; addAndMakeVisible (which); view2->setVisible (showing() == 1);
        view.setViewedComponent (&cards, false); view.setScrollBarsShown (true, false); view.setScrollBarThickness (8); addAndMakeVisible (view); refill();
    }
    static int& showing() { static int v = 0; return v; }
    void build() override { refill(); if (view2->isVisible()) { view2->build(); view2->toFront (false); which.toFront (false); } }
    void tick() override { if (view2->isVisible()) view2->tick(); }
    void refill()
    {
        auto& f = ed.proc.browserFilter; shown = kit::filterKits (f); const auto& lib = kit::kitLibrary(); kinds.clear(); chips.clear();
        auto kind = [&] (const juce::String& t, int n, bool on, std::function<void()> fn) { auto* p = kinds.add (new Press (t + "   " + juce::String (n))); p->left = true; p->quiet = ! on; p->onClick = [this, fn] { fn(); later(); }; addAndMakeVisible (p); };
       
        kind ("All kits", (int) lib.size(), f.category.isEmpty() && ! f.favourites , [this] { auto& g = ed.proc.browserFilter; g.category.clear(); g.favourites = false; });
        kind ("Favourites", kit::kitFavourites().size(), f.favourites, [this] { auto& g = ed.proc.browserFilter; g.favourites = ! g.favourites; g.category.clear(); });
        for (auto& c : kit::libraryCategories()) { int n = 0; for (auto& k : lib) n += k.category == c; kind (c, n, f.category == c, [this, c] { auto& g = ed.proc.browserFilter; g.category = g.category == c ? juce::String() : c; g.favourites = false; }); }
        for (auto& [group, tags] : kit::kitTagGroups()) for (auto& t : tags) { auto* p = chips.add (new Press (t)); p->on = f.tags.contains (t); p->onClick = [this, x = t] { auto& g = ed.proc.browserFilter.tags; if (g.contains (x)) g.removeString (x); else g.add (x); later(); }; if (t == kit::yourSamples) p->setTooltip (rig::SoundFolder::get().count() > 0 ? "The dice put your own sounds on the pads" : "Choose the folder your sounds are in first (Your sounds, on the left)"); addAndMakeVisible (p); }
        follow.on = ed.proc.diceFollowsBrowser; follow.lit = wave; clear.setVisible (! f.isEmpty()); const bool known = kit::findKitInfo (ed.proc.kitName) >= 0, fav = kit::kitFavourites().contains (ed.proc.kitName); star.setVisible (known); star.text = fav ? "A favourite" : "Make a favourite"; star.on = fav; star.lit = col::warn;
        resized(); repaint(); cards.repaint(); if (auto* p = getParentComponent()) p->repaint();
    }
    void later() { juce::MessageManager::callAsync ([s = juce::Component::SafePointer<BrowsePage> (this)] { if (s != nullptr) s->refill(); }); }
    struct Cards : juce::Component
    {
        explicit Cards (BrowsePage& p) : page (p) {} BrowsePage& page; int hover = -1;
        juce::Rectangle<float> at (int i) const { const float w = ((float) getWidth() - 8) / 2; return { (float) (i % 2) * (w + 8), (float) (i / 2) * 70.0f, w, 62 }; }
        void paint (juce::Graphics& g) override
        {
            for (int i = 0; i < (int) page.shown.size(); ++i)
            {
                const auto r = at (i); if (! r.toNearestInt().intersects (g.getClipBounds())) continue; const auto& k = kit::kitLibrary()[(size_t) page.shown[(size_t) i]]; const bool on = page.ed.proc.kitName == k.name;
                card (g, r, 9, on ? juce::Colour (0xff20262E) : i == hover ? col::raised : col::card); if (on) { g.setColour (KitsmithEditor::accent()); g.drawRoundedRectangle (r.reduced (0.75f), 9, 1.5f); }
                auto q = r.reduced (14, 10); if (kit::kitFavourites().contains (k.name)) { g.setColour (col::warn); g.fillEllipse (q.getRight() - 7, q.getY() + 5, 7, 7); }
                auto top = q.removeFromTop (20); label (g, k.name, top, 14, true, col::bright); if (k.style == "Modelled") label (g, "Modelled", top.withTrimmedLeft (widthOf (k.name, 14, true) + 8), 11, true, model); label (g, k.description, q, 12, false, soft);
            }
            if (page.shown.empty()) label (g, "Nothing has all of that. Take a tag off. (The dice go by what comes nearest.)", getLocalBounds().toFloat().removeFromTop (120), 13, false, soft, juce::Justification::centred);
        }
        int hit (juce::Point<float> p) const { for (int i = 0; i < (int) page.shown.size(); ++i) if (at (i).contains (p)) return i; return -1; }
        void mouseMove (const juce::MouseEvent& e) override { const int h = hit (e.position); if (h != hover) { hover = h; repaint(); } } void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
        void mouseUp (const juce::MouseEvent& e) override { if (const int h = hit (e.position); h >= 0) { const int n = page.shown[(size_t) h]; juce::MessageManager::callAsync ([s = juce::Component::SafePointer<KitsmithEditor> (&page.ed), n] { if (s != nullptr) { s->proc.checkpoint(); s->proc.loadLibraryKit (n); s->rebuild(); } }); } }
        void mouseDoubleClick (const juce::MouseEvent&) override { page.ed.showPage (KitsmithEditor::Kit); }
    };
    void paint (juce::Graphics& g) override
    {
        for (auto& [t, y] : groups) label (g, t, { 266, (float) y, 68, 26 }, 12, true, soft);
        card (g, { 14, 12, 236, 702 }); card (g, { 930, 12, 336, 702 }); auto r = juce::Rectangle<float> (930, 12, 336, 702).reduced (20, 20);
        const int i = kit::findKitInfo (ed.proc.kitName); g.setColour (col::bright); g.setFont (Fonts::medium (21)); g.drawFittedText (ed.proc.kitName, r.removeFromTop (30).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
        const auto* k = i >= 0 ? &kit::kitLibrary()[(size_t) i] : nullptr; label (g, k != nullptr ? k->category : "Yours", r.removeFromTop (22), 12, true, KitsmithEditor::accent()); r.removeFromTop (10); juce::TextLayout t;
        if (k != nullptr) { juce::AttributedString s; s.append (k->description, Fonts::ui (14), col::text); s.setLineSpacing (4); t.createLayout (s, r.getWidth()); t.draw (g, r.removeFromTop (t.getHeight() + 4)); r.removeFromTop (12); }
        { auto all = r.removeFromTop (8 * 23); const float w = all.getWidth() / 2; for (int p = 0; p < 16; ++p) { juce::Rectangle<float> row (all.getX() + (float) (p / 8) * w, all.getY() + (float) (p % 8) * 23, w - 6, 23); g.setColour (ed.padColour (p)); g.fillEllipse (row.getX(), row.getCentreY() - 3.5f, 7, 7); label (g, ed.proc.getPad (p).name, row.withTrimmedLeft (15), 12, true, col::text); } }
        r.removeFromTop (10); if (k != nullptr) label (g, k->tagLine(), r.removeFromTop (20), 12, false, soft); r.removeFromTop (12);
        // what the dice will do with what is chosen
        label (g, "What the dice will do", r.removeFromTop (22), 13, true, col::bright); const auto& f = ed.proc.browserFilter; const auto plan = ed.proc.dressPlan();
        auto say = [&] (const juce::String& word, const juce::String& what) { juce::AttributedString a; if (word.isNotEmpty()) a.append (word + ": ", Fonts::ui (12, true), wave); a.append (what, Fonts::ui (12), soft); a.setLineSpacing (2); t.createLayout (a, r.getWidth()); if (r.getY() + t.getHeight() > 655) return; t.draw (g, r.removeFromTop (t.getHeight() + 5)); };
        if (! ed.proc.diceFollowsBrowser) say ({}, "Anything at all: they aren't following your choices here."); else if (f.isEmpty()) say ({}, "Anything. Choose a kind or some words and they go by them, the pads' effects too."); else { say ({}, "A new kit made from parts of the ones shown here."); if (f.tags.contains (kit::yourSamples)) say (kit::yourSamples, rig::SoundFolder::get().count() > 0 ? "Hits, and pieces of loops, on the pads they suit." : "None yet: choose your folder on the left."); for (auto& [w, d] : plan) say (w, d); }
    }
    void resized() override
    {
        which.setBounds (24, 22, 216, 34); view2->setBounds (getLocalBounds());
        int y = 66; for (auto* k : kinds) { k->setBounds (24, y, 216, 33); y += 37; } clear.setBounds (24, 672, 216, 32);
        search.setBounds (264, 12, 440, 36); follow.setBounds (714, 12, 202, 36); int x = 336; y = 58; int at = 0; groups.clear();
        for (auto& [group, tags] : kit::kitTagGroups()) { if (at > 0) y += 31; x = 336; groups.push_back ({ group, y }); for (int k = 0; k < tags.size() && at < chips.size(); ++k, ++at) { auto* c = chips[at]; const int w = c->wants() - 6; if (x + w > 918) { x = 336; y += 29; } c->setBounds (x, y, w, 26); x += w + 4; } }
        view.setBounds (264, y + 38, 652, 714 - y - 38); cards.setSize (640, juce::jmax (view.getHeight(), ((int) shown.size() + 1) / 2 * 70)); star.setBounds (950, 670, 140, 32); drums.setBounds (1098, 670, 150, 32);
    }
private:
    juce::TextEditor search; Press follow { "Dice follow this" }, clear { "Clear the filter" }, star, drums { "Modelled drums" }; juce::OwnedArray<Press> kinds, chips; Cards cards; juce::Viewport view; std::vector<int> shown; std::vector<std::pair<juce::String, int>> groups; Choose which { { "Kits", "Your sounds" }, wave }; std::unique_ptr<Page> view2;
};

//==============================================================================
/** The pads, big: how high on one you click is how hard you hit it. */
class Pads : public juce::Component, public juce::TooltipClient
{
public:
    explicit Pads (KitsmithEditor& e) : ed (e) {} KitsmithEditor& ed;
    juce::Rectangle<float> at (int i) const { const float w = ((float) getWidth() - 24) / 4, h = ((float) getHeight() - 24) / 4; return { (float) (i % 4) * (w + 8), (float) (i / 4) * (h + 8), w, h }; }
    void paint (juce::Graphics& g) override
    {
        for (int i = 0; i < 16; ++i)
        {
            const auto r = at (i); const auto c = ed.padColour (i); const float f = ed.flash[(size_t) i]; const bool on = i == ed.selected; card (g, r, 9, on ? juce::Colour (0xff20262E) : col::raised); if (f > 0.01f) { g.setColour (c.withAlpha (0.4f * f)); g.fillRoundedRectangle (r, 9); } g.setColour (on ? c : col::line2); g.drawRoundedRectangle (r.reduced (0.75f), 9, 1.5f);
            const auto ls = ed.proc.getLayers (i); { juce::Graphics::ScopedSaveState ss (g); const auto pic = r.withTrimmedTop (26).reduced (22, 8); g.reduceClipRegion (r.reduced (4).toNearestInt()); if (! ls.empty()) drawLayer (g, pic, ls.front(), c.withAlpha (0.8f), f, juce::Time::getMillisecondCounterHiRes() * 0.001, true); }
            label (g, ed.proc.getPad (i).name, r.reduced (10, 6).removeFromTop (18), 12, true, on ? col::bright : col::text); if (const auto w = kitPlace (i); w != ed.proc.getPad (i).name) label (g, w, r.reduced (10, 6).removeFromTop (18), 11, false, soft, juce::Justification::centredRight);
        }
    }
    void mouseDown (const juce::MouseEvent& e) override { for (int i = 0; i < 16; ++i) if (const auto r = at (i); r.contains (e.position)) { ed.select (i); if (e.mods.isPopupMenu()) ed.padMenu (i); else ed.hit (i, juce::jlimit (0.15f, 1.0f, 1.05f - (e.position.y - r.getY()) / r.getHeight())); } }
    void mouseDoubleClick (const juce::MouseEvent&) override { ed.showPage (KitsmithEditor::Pad); }
    juce::String getTooltip() override { return "Click to play: high on a pad is hard, low is soft. Double-click to open it"; }
};

/** A channel for every pad, under its place in the strip. */
class Mixer : public juce::Component, public juce::TooltipClient
{
public:
    explicit Mixer (KitsmithEditor& e) : ed (e) {} KitsmithEditor& ed; int part = 0, chan = -1; float lastY = 0, lastX = 0; std::array<float, 16> held {};
    juce::Rectangle<float> slot (int i) const { return { (float) i * 78.35f, 0, 74.6f, (float) getHeight() }; }
    juce::Rectangle<float> fader (int i) const { const auto r = slot (i); return { r.getX() + 12, 60, 14, r.getHeight() - 108 }; }
    juce::Rectangle<float> pan (int i) const { const auto r = slot (i); return { r.getX() + 8, 34, r.getWidth() - 16, 8 }; }
    juce::Rectangle<float> small (int i, int k) const { const auto r = slot (i); return { r.getX() + 38, 64 + (float) k * 26, 28, 22 }; }
    juce::Rectangle<float> out (int i) const { const auto r = slot (i); return { r.getX() + 4, r.getBottom() - 26, r.getWidth() - 8, 20 }; }
    void paint (juce::Graphics& g) override
    {
        for (int i = 0; i < 16; ++i)
        {
            const auto r = slot (i); auto& p = ed.proc.getPad (i); const auto c = ed.padColour (i); if (i == ed.selected) card (g, r, 8, juce::Colour (0xff1D2229));
            label (g, p.name, r.reduced (6, 6).removeFromTop (18), 11, true, i == ed.selected ? col::bright : col::text);
            const auto pn = pan (i); const float v = p.value (K::pPan); g.setColour (well); g.fillRoundedRectangle (pn, 4); const float mid = pn.getCentreX(), x = mid + v * pn.getWidth() * 0.5f; g.setColour (c.withAlpha (0.5f)); g.fillRect (juce::jmin (mid, x), pn.getY() + 2, std::abs (x - mid), 4.0f); g.setColour (col::bright); g.fillRoundedRectangle (juce::jlimit (pn.getX(), pn.getRight() - 4, x - 2), pn.getY() - 2, 4, 12, 2);
            const auto f = fader (i); g.setColour (well); g.fillRoundedRectangle (f, 5); const float lv = p.params[K::pVol]->getValue(); g.setColour (c.withAlpha (0.35f)); g.fillRoundedRectangle (f.withTop (f.getBottom() - f.getHeight() * lv), 5);
            auto& h = held[(size_t) i]; if (h > 0.01f) { g.setColour (c.brighter (0.5f)); g.fillRoundedRectangle (f.withTop (f.getBottom() - f.getHeight() * h).reduced (3, 0), 3); } g.setColour (col::bright); g.fillRoundedRectangle (f.getX() - 5, f.getBottom() - f.getHeight() * lv - 3, f.getWidth() + 10, 6, 2.5f);
            for (int k = 0; k < 2; ++k) { const bool lit = k == 0 ? ed.proc.isMuted (i) : ed.proc.isSolo (i); card (g, small (i, k), 5, lit ? (k == 0 ? juce::Colour (0xffE06C6C) : col::warn) : chip); label (g, k == 0 ? "M" : "S", small (i, k), 11, true, lit ? juce::Colour (0xff14161A) : soft, juce::Justification::centred); }
            const float db = p.value (K::pVol); g.setColour (soft); g.setFont (Fonts::mono (10.5f)); g.drawText (db < -59 ? "Off" : juce::String (db, 1), juce::Rectangle<float> (r.getX() + 32, 120, 40, 16), juce::Justification::centred, false);
            const int o = juce::roundToInt (p.value (K::pOut)); card (g, out (i), 5, chip); label (g, p.params[K::pOut]->getCurrentValueAsText(), out (i), 11, false, o > 0 ? col::text : soft, juce::Justification::centred);
        }
    }
    int at (juce::Point<float> p) const { for (int i = 0; i < 16; ++i) if (slot (i).contains (p)) return i; return -1; }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const int i = at (e.position); part = 0; chan = i; if (i < 0) return; ed.select (i); lastX = e.position.x; lastY = e.position.y;
        if (small (i, 0).contains (e.position)) { ed.proc.setMuted (i, ! ed.proc.isMuted (i)); repaint(); return; } if (small (i, 1).contains (e.position)) { const bool on = ! ed.proc.isSolo (i); if (! e.mods.isShiftDown()) for (int j = 0; j < 16; ++j) ed.proc.setSolo (j, false); ed.proc.setSolo (i, on); repaint(); return; }
        if (out (i).contains (e.position)) { juce::PopupMenu m; auto* q = dynamic_cast<juce::AudioParameterChoice*> (ed.proc.getPad (i).params[K::pOut]); juce::Component::SafePointer<Mixer> s (this); for (int k = 0; k < q->choices.size(); ++k) m.addItem (q->choices[k], true, q->getIndex() == k, [s, i, k] { if (s != nullptr) { s->ed.proc.checkpoint(); s->ed.proc.getPad (i).setValue (K::pOut, (float) k); s->ed.touched(); s->repaint(); } }); m.showMenuAsync (juce::PopupMenu::Options().withMousePosition()); return; }
        if (fader (i).expanded (9, 6).contains (e.position)) part = 1; else if (pan (i).expanded (4, 7).contains (e.position)) part = 2; if (part > 0) { ed.proc.checkpoint(); mouseDrag (e); }
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (part == 0) return; auto& p = ed.proc.getPad (chan); const bool fine = e.mods.isShiftDown();
        if (part == 1) { const auto f = fader (chan); auto* q = p.params[K::pVol]; q->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, fine ? q->getValue() - (e.position.y - lastY) / f.getHeight() * 0.12f : (f.getBottom() - e.position.y) / f.getHeight())); }
        else { const auto r = pan (chan); float v = fine ? p.value (K::pPan) + (e.position.x - lastX) / r.getWidth() * 0.25f : (e.position.x - r.getCentreX()) / r.getWidth() * 2; if (! fine && std::abs (v) < 0.06f) v = 0; p.setValue (K::pPan, v); }
        lastX = e.position.x; lastY = e.position.y; ed.touched(); repaint();
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override { const int i = at (e.position); if (i < 0) return; if (fader (i).expanded (9, 6).contains (e.position)) ed.proc.getPad (i).setValue (K::pVol, 0); if (pan (i).expanded (4, 7).contains (e.position)) ed.proc.getPad (i).setValue (K::pPan, 0); ed.touched(); repaint(); }
    void tick() { for (int i = 0; i < 16; ++i) held[(size_t) i] = juce::jmax (ed.flash[(size_t) i] > 0.5f ? ed.flash[(size_t) i] * 0.75f : 0.0f, held[(size_t) i] * 0.9f); repaint(); }
    juce::String getTooltip() override { const auto p = getMouseXYRelative().toFloat(); const int i = at (p); if (i < 0) return {}; return out (i).contains (p) ? "Which of the mixer's channels this pad goes to" : pan (i).expanded (4, 7).contains (p) ? "Left or right. Double-click for the middle" : small (i, 0).contains (p) ? "Mute" : small (i, 1).contains (p) ? "Solo. Shift-click for more than one" : fader (i).expanded (9, 6).contains (p) ? "How loud. Shift for fine, double-click for 0 dB" : ""; }
};

class KitPage : public Page
{
public:
    explicit KitPage (KitsmithEditor& e) : Page (e), pads (e), mixer (e)
    {
        addAndMakeVisible (pads); addAndMakeVisible (mixer); auto& p = e.proc;
        const std::tuple<juce::RangedAudioParameter*, const char*, const char*> ks[] { { p.volume, "Volume", "The whole kit's level" }, { p.tune, "Tune", "The whole kit up or down. Modelled drums stay as long as they were" }, { p.decay, "Length", "Every pad's length at once" }, { p.human, "Human", "How unlike each other the hits are: where each is struck, how hard, and its tuning" }, { p.punish, "Punish", "A crushed copy underneath: squeezed flat and driven" }, { p.twist, "Twist", "Each hit dives in pitch and throws a filter open that falls back" } };
        for (auto& [q, n, t] : ks) addAndMakeVisible (dials.add (new Turn (e, valFor (q, n, t), KitsmithEditor::accent(), 62)));
        split.setTooltip ("Gives the pads their own mixer channels: kick, snare, hats, toms, cymbals, percussion"); split.lit = wave; split.onClick = [this] { ed.proc.checkpoint(); ed.proc.setMultiOut (! ed.proc.isMultiOut()); build(); }; addAndMakeVisible (split);
        chain.onClick = [this] { chains (ed, chain); }; chain.setTooltip ("Ready-made effects for the whole kit"); addAndMakeVisible (chain);
        for (int i = 0; i < K::numMasterFx; ++i) { auto* t = fx.add (new Press()); t->onClick = [this] { ed.showPage (KitsmithEditor::Effects); }; addAndMakeVisible (t); }
    }
    static void chains (KitsmithEditor& ed, juce::Component& under) { juce::PopupMenu m; juce::Component::SafePointer<KitsmithEditor> s (&ed); for (auto& n : K::masterChains()) m.addItem (n, [s, n] { if (s != nullptr) { s->proc.checkpoint(); s->proc.loadMasterChain (n); s->say (n); s->rebuild(); } }); m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&under)); }
    void build() override { split.on = ed.proc.isMultiOut(); for (int i = 0; i < fx.size(); ++i) { const auto t = (kit::Fx::Type) ed.proc.masterFx (i).type.load(); fx[i]->text = t == kit::Fx::Off ? juce::String ("Empty") : kit::Fx::typeNames()[(int) t]; fx[i]->quiet = t == kit::Fx::Off; } repaint(); }
    void tick() override { pads.repaint(); mixer.tick(); }
    void paint (juce::Graphics& g) override { card (g, { 14, 12, 726, 440 }); card (g, { 754, 12, 512, 440 }); card (g, { 14, 466, 1252, 248 }); label (g, "The whole kit", { 774, 24, 200, 26 }, 14, true, col::bright); label (g, "On everything, in this order", { 774, 330, 300, 20 }, 12, false, soft); }
    void resized() override
    {
        pads.setBounds (26, 24, 702, 416); mixer.setBounds (14, 470, 1252, 240); for (int i = 0; i < dials.size(); ++i) dials[i]->setBounds (780 + (i % 3) * 156, 66 + (i / 3) * 124, 146, 100);
        split.setBounds (1138, 22, split.wants(), 30); split.setTopRightPosition (1254, 22); for (int i = 0; i < fx.size(); ++i) fx[i]->setBounds (774 + i * 120, 356, 112, 34); chain.setBounds (774, 402, 156, 32);
    }
private:
    Pads pads; Mixer mixer; juce::OwnedArray<Turn> dials; Press split { "Split to mixer" }, chain { "Ready-made chains", true }; juce::OwnedArray<Press> fx;
};
}
std::unique_ptr<Page> makeBrowsePage (KitsmithEditor& e) { return std::make_unique<BrowsePage> (e); }
std::unique_ptr<Page> makeKitPage (KitsmithEditor& e) { return std::make_unique<KitPage> (e); }
void chainMenu (KitsmithEditor& e, juce::Component& under) { KitPage::chains (e, under); }
} // namespace ts::kitui
