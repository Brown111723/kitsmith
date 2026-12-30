#include "KitsmithEditor.h"

namespace ts::kitui
{
using K = KitsmithProcessor; using P = kit::Pattern;
namespace
{
/** Sixteen rows, a step a cell: how tall a hit is, is how hard. */
class Grid : public juce::Component, public juce::TooltipClient
{
public:
    explicit Grid (KitsmithEditor& e) : ed (e) {} KitsmithEditor& ed; static constexpr int names = 150; static constexpr float rowH = 36.5f; int row = -1, step = -1, mode = 0; float vel = 0.8f, startY = 0, startVel = 0; bool moved = false;      // mode: 1 paint, 2 rub out, 3 how hard
    float cellW() const { return (float) (getWidth() - names) / (float) ed.proc.getPattern().steps; }
    juce::Rectangle<float> cell (int r, int s) const { const float w = cellW(); return { (float) names + (float) s * w, (float) r * rowH, w, rowH }; }
    bool find (juce::Point<float> p, int& r, int& s) const { r = juce::jlimit (0, 15, (int) (p.y / rowH)); s = juce::jlimit (0, ed.proc.getPattern().steps - 1, (int) ((p.x - names) / cellW())); return p.x >= names && p.y >= 0 && p.y < 16 * rowH; }
    int perBeat() const { const auto b = ed.proc.getPattern().stepBeats(); return juce::jmax (1, juce::roundToInt (1.0 / b)); }
    void paint (juce::Graphics& g) override
    {
        const auto& p = ed.proc.getPattern(); const int beat = perBeat(); const float w = cellW(), place = ed.proc.patternPlace(); const auto m = getMouseXYRelative().toFloat(); int hr = -1, hs = -1; if (isMouseOver() && ! find (m, hr, hs)) hs = -1;
        for (int r = 0; r < 16; ++r)
        {
            const float y = (float) r * rowH; const bool on = r == ed.selected; const auto c = ed.padColour (r); card (g, { 0, y + 1, (float) names - 6, rowH - 3 }, 6, on ? juce::Colour (0xff20262E) : col::raised); if (const float f = ed.flash[(size_t) r]; f > 0.02f) card (g, { 0, y + 1, (float) names - 6, rowH - 3 }, 6, c.withAlpha (0.4f * f));
            g.setColour (c); g.fillRoundedRectangle (0, y + 8, 3, rowH - 17, 1.5f); label (g, ed.proc.getPad (r).name, { 11, y, (float) names - 44, rowH - 1 }, 12, true, ed.proc.isMuted (r) || ed.proc.getLayers (r).empty() ? col::dim : on ? col::bright : col::text); if (ed.proc.isLocked (r)) icons::drawLock (g, { (float) names - 26, y + 12, 11, 11 }, col::warn, true);
            for (int s = 0; s < p.steps; ++s) { const auto q = cell (r, s).reduced (juce::jmin (1.2f, w * 0.07f), 1.5f); g.setColour ((s / beat) % 2 == 0 ? col::raised : col::card); g.fillRoundedRectangle (q, juce::jmin (4.0f, w * 0.2f)); if (r == hr && s == hs) { g.setColour (col::line2.brighter (0.2f)); g.fillRoundedRectangle (q, juce::jmin (4.0f, w * 0.2f)); } }
        }
        if (place >= 0) { const int s = (int) place; if (s < p.steps) { g.setColour (juce::Colours::white.withAlpha (0.07f)); g.fillRect ((float) names + (float) s * w, 0.0f, w, 16 * rowH); } }
        for (auto& h : p.hits) if (h.step < p.steps) { auto q = cell (h.pad, h.step).reduced (juce::jmin (1.2f, w * 0.07f), 1.5f).translated (h.shift * w, 0); const auto c = ed.padColour (h.pad); const bool now = place >= 0 && (int) place == h.step; g.setColour (c.withAlpha (0.18f)); g.fillRoundedRectangle (q, juce::jmin (4.0f, w * 0.2f)); g.setColour (now ? c.brighter (0.6f) : c.withAlpha (0.55f + 0.45f * h.vel)); g.fillRoundedRectangle (q.withTop (q.getBottom() - juce::jmax (4.0f, q.getHeight() * h.vel)), juce::jmin (4.0f, w * 0.2f)); }
        g.setColour (col::bright.withAlpha (0.16f)); for (int s = beat * 4; s < p.steps; s += beat * 4) g.fillRect ((float) names + (float) s * w - 0.5f, 0.0f, 1.0f, 16 * rowH);
    }
    void mouseMove (const juce::MouseEvent&) override { repaint(); } void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const bool in = find (e.position, row, step); mode = 0; moved = false; if (e.position.y >= 16 * rowH) return; if (! in) { ed.select (row); ed.hit (row, 0.85f); if (e.mods.isPopupMenu()) rowMenu (row); return; }
        ed.proc.checkpoint(); if (ed.selected != row) ed.select (row); const auto* h = ed.proc.getPattern().at (row, step); startY = e.position.y;
        if (h == nullptr) { if (e.mods.isPopupMenu()) { mode = 2; return; } mode = 1; vel = e.mods.isShiftDown() ? 0.4f : 0.85f; ed.proc.editPattern ([this] (P& p) { p.put (row, step, vel); }); ed.hit (row, vel); }
        else if (e.mods.isPopupMenu()) { mode = 2; ed.proc.editPattern ([this] (P& p) { p.put (row, step, 0); }); }
        else { mode = 3; startVel = h->vel; } ed.touched(); repaint();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (mode == 0) return; int r, s; find (e.position, r, s);
        if (mode == 3) { const float d = startY - e.position.y; if (std::abs (d) < 3 && ! moved) return; moved = true; const float v = juce::jlimit (0.05f, 1.0f, startVel + d / 60.0f); ed.proc.editPattern ([&] (P& p) { p.put (row, step, v); }); }
        else if (s != step) { step = s; ed.proc.editPattern ([&] (P& p) { if (mode == 2 || p.at (row, s) == nullptr) p.put (row, s, mode == 2 ? 0.0f : vel); }); }
        ed.touched(); repaint();
    }
    // a click on one that is there takes it out; a drag was for how hard
    void mouseUp (const juce::MouseEvent&) override { if (mode == 3) { if (! moved) ed.proc.editPattern ([this] (P& p) { p.put (row, step, 0); }); else ed.hit (row, ed.proc.getPattern().at (row, step) != nullptr ? ed.proc.getPattern().at (row, step)->vel : 0.8f); } mode = 0; ed.touched(); repaint(); }
    void rowMenu (int r)
    {
        juce::PopupMenu m; juce::Component::SafePointer<KitsmithEditor> s (&ed); m.addSectionHeader (ed.proc.getPad (r).name); auto edit = [s] (std::function<void (P&)> fn) { return [s, fn] { if (s != nullptr) { s->proc.checkpoint(); s->proc.editPattern (fn); s->rebuild(); } }; }; const int beat = perBeat();
        m.addItem ("Every beat", edit ([r, beat] (P& p) { for (int i = 0; i < p.steps; i += beat) p.put (r, i, 0.85f); })); m.addItem ("Every other step", edit ([r] (P& p) { for (int i = 0; i < p.steps; i += 2) p.put (r, i, i % 4 == 0 ? 0.8f : 0.55f); })); m.addItem ("Every step", edit ([r, beat] (P& p) { for (int i = 0; i < p.steps; ++i) p.put (r, i, i % beat == 0 ? 0.8f : i % 2 == 0 ? 0.6f : 0.4f); }));
        m.addItem ("One step later", edit ([r] (P& p) { for (auto& h : p.hits) if (h.pad == r) h.step = (h.step + 1) % p.steps; })); m.addItem ("One step earlier", edit ([r] (P& p) { for (auto& h : p.hits) if (h.pad == r) h.step = (h.step + p.steps - 1) % p.steps; })); m.addSeparator(); m.addItem ("Clear this row", edit ([r] (P& p) { p.hits.erase (std::remove_if (p.hits.begin(), p.hits.end(), [r] (auto& h) { return h.pad == r; }), p.hits.end()); }));
        juce::PopupMenu to; for (int i = 0; i < 16; ++i) if (i != r) to.addItem (ed.proc.getPad (i).name, edit ([r, i] (P& p) { for (auto& h : p.hits) if (h.pad == r || h.pad == i) h.pad = h.pad == r ? i : r; })); m.addSubMenu ("Swap with", to);
        m.addSeparator(); m.addItem (ed.proc.isLocked (r) ? "Unlock this pad" : "Lock this pad (the dice leave it and its row)", [s, r] { if (s != nullptr) { s->proc.setLocked (r, ! s->proc.isLocked (r)); s->rebuild(); } }); m.showMenuAsync (juce::PopupMenu::Options().withMousePosition());
    }
    juce::String getTooltip() override { const auto p = getMouseXYRelative().toFloat(); if (p.x < names) return "Click to hear it, right-click for ways to fill the row"; int r, s; find (p, r, s); if (const auto* h = ed.proc.getPattern().at (r, s)) return juce::String (juce::roundToInt (h->vel * 100)) + "%. Drag up or down for how hard, click to take it out"; return "Click or drag to put hits in (Shift: quiet ones). Right-drag rubs them out"; }
};

/** Drag it out of the window: the rhythm as a MIDI file. */
class TakeOut : public Press
{
public:
    explicit TakeOut (KitsmithEditor& e) : Press ("Drag to a track"), ed (e) { setMouseCursor (juce::MouseCursor::DraggingHandCursor); setTooltip ("Drag this onto a track: the rhythm goes there as MIDI, to play this kit"); } KitsmithEditor& ed; bool out = false;
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (out || e.getDistanceFromDragStart() < 6 || ed.proc.getPattern().isEmpty()) return; out = true; const auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Kitsmith").getChildFile (juce::File::createLegalFileName (ed.proc.getPattern().name.isEmpty() ? ed.proc.kitName : ed.proc.getPattern().name) + ".mid"); f.getParentDirectory().createDirectory(); f.deleteFile();
        { juce::FileOutputStream os (f); if (! os.openedOk() || ! ed.proc.patternMidiFile().writeTo (os)) { out = false; return; } } juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this, [s = juce::Component::SafePointer<TakeOut> (this)] { if (s != nullptr) s->out = false; });
    }
    void mouseUp (const juce::MouseEvent&) override { out = false; }
};

class PatternPage : public Page
{
public:
    explicit PatternPage (KitsmithEditor& e) : Page (e), grid (e), take (e)
    {
        play.lit = sampleCol; play.onClick = [this] { ed.proc.playPattern (! ed.proc.isPatternPlaying()); tick(); }; song.lit = wave; song.setTooltip ("On: it plays by itself whenever the song does"); song.onClick = [this] { edit ([] (P& p) { p.withSong = ! p.withSong; }); };
        rate.onClick = [this] { juce::PopupMenu m; for (int i = 0; i < P::rates().size(); ++i) m.addItem ("Steps of " + P::rates()[i], true, i == ed.proc.getPattern().rate, [s = juce::Component::SafePointer<PatternPage> (this), i] { if (s != nullptr) s->edit ([i] (P& p) { p.rate = i; }); }); m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&rate)); };
        length.onClick = [this] { juce::PopupMenu m; const auto& now = ed.proc.getPattern(); const int bar = juce::roundToInt (4.0 / now.stepBeats()); juce::Component::SafePointer<PatternPage> s (this); auto add = [&] (const juce::String& t, int n) { if (n >= 4 && n <= P::maxSteps) m.addItem (t, true, now.steps == n, [s, n] { if (s != nullptr) s->edit ([n] (P& p) { p.steps = n; }); }); }; add ("Half a bar", bar / 2); add ("1 bar", bar); add ("2 bars", bar * 2); add ("4 bars", bar * 4); add ("8 bars", bar * 8); juce::PopupMenu odd; for (int n : { 5, 7, 9, 10, 11, 12, 13, 14, 15, 20, 24, 28, 30 }) odd.addItem (juce::String (n) + " steps", true, now.steps == n, [s, n] { if (s != nullptr) s->edit ([n] (P& p) { p.steps = n; }); }); m.addSubMenu ("Odd ones", odd); m.addSeparator(); if (now.steps * 2 <= P::maxSteps) m.addItem ("Twice as long, played again", [s] { if (s != nullptr) s->edit ([] (P& p) { auto more = p.hits; for (auto& h : more) h.step += p.steps; p.hits.insert (p.hits.end(), more.begin(), more.end()); p.steps *= 2; }); }); m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&length)); };
        tools.onClick = [this] { menu(); }; ready.onClick = [this] { juce::PopupMenu m; juce::Component::SafePointer<PatternPage> s (this); for (auto& b : kit::beats()) m.addItem (b.name, true, ed.proc.getPattern().name == b.name, [s, &b] { if (s != nullptr) s->edit ([&b] (P& p) { auto q = kit::play (b, juce::Random::getSystemRandom()); q.withSong = p.withSong; q.locked = p.locked; if (! p.isEmpty()) q.tempo = p.tempo; p = q; }); if (s != nullptr && ! s->ed.proc.isPatternPlaying()) s->ed.proc.tryOut(); }); m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&ready)); };
        dice.roll = [this] (float a) { ed.proc.rollPattern (a); ed.rebuild(); if (! ed.proc.isPatternPlaying()) ed.proc.tryOut(); }; dice.locked = [this] { return ed.proc.getPattern().locked; }; dice.lock = [this] { edit ([] (P& p) { p.locked = ! p.locked; }); };
        clip.setTooltip ("Puts it on this track, where the playhead is"); clip.onClick = [this] { if (auto& f = K::onPatternToTrack()) ed.say (f (ed.proc) ? "On the track" : "Couldn't put it there"); };
        for (juce::Component* c : std::initializer_list<juce::Component*> { &grid, &play, &song, &rate, &length, &tools, &ready, &dice, &take }) addAndMakeVisible (c); addChildComponent (clip);
    }
    void edit (const std::function<void (P&)>& fn) { ed.proc.checkpoint(); ed.proc.editPattern (fn); ed.rebuild(); }
    void menu()
    {
        juce::PopupMenu m; juce::Component::SafePointer<PatternPage> s (this); auto add = [&] (const char* t, std::function<void (P&)> fn) { m.addItem (t, [s, fn] { if (s != nullptr) s->edit (fn); }); };
        add ("Straighten: every hit on its step", [] (P& p) { for (auto& h : p.hits) h.shift = 0; }); add ("Loosen it a little", [] (P& p) { auto& r = juce::Random::getSystemRandom(); for (auto& h : p.hits) { h.shift = juce::jlimit (-0.3f, 0.3f, h.shift + 0.16f * (r.nextFloat() - 0.5f)); h.vel = juce::jlimit (0.1f, 1.0f, h.vel + 0.14f * (r.nextFloat() - 0.5f)); } });
        add ("Half time", [] (P& p) { std::vector<P::Hit> v; if (p.steps * 2 <= P::maxSteps) { for (auto h : p.hits) { h.step *= 2; h.shift = 0; v.push_back (h); } p.steps *= 2; } else for (auto h : p.hits) if (h.step * 2 < p.steps) { h.step *= 2; v.push_back (h); } p.hits = v; });
        add ("Double time", [] (P& p) { P q = p; q.hits.clear(); for (int t = 0; t < 2; ++t) for (auto h : p.hits) { const int at = h.step / 2 + t * p.steps / 2; if (h.step % 2 == 0 && at < p.steps && q.at (h.pad, at) == nullptr) { h.step = at; q.hits.push_back (h); } } p = q; });
        add ("Backwards", [] (P& p) { for (auto& h : p.hits) { h.step = p.steps - 1 - h.step; h.shift = -h.shift; } }); add ("One step later", [] (P& p) { for (auto& h : p.hits) h.step = (h.step + 1) % p.steps; }); add ("One step earlier", [] (P& p) { for (auto& h : p.hits) h.step = (h.step + p.steps - 1) % p.steps; });
        add ("Harder", [] (P& p) { for (auto& h : p.hits) h.vel = juce::jmin (1.0f, h.vel * 1.15f + 0.04f); }); add ("Softer", [] (P& p) { for (auto& h : p.hits) h.vel = juce::jmax (0.08f, h.vel * 0.85f); }); m.addSeparator(); add ("Clear it", [] (P& p) { p.hits.clear(); p.name.clear(); }); m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&tools));
    }
    void build() override
    {
        const auto& p = ed.proc.getPattern(); song.on = p.withSong; rate.text = "Steps " + P::rates()[p.rate]; const double bars = p.beats() / 4; length.text = std::abs (bars - std::round (bars)) < 0.01 ? juce::String (juce::roundToInt (bars)) + (bars < 1.5 ? " bar" : " bars") : juce::String (p.steps) + " steps"; clip.setVisible (K::onPatternToTrack() != nullptr);
        turns.clear(); auto& proc = ed.proc; Val sw; sw.name = "Swing"; sw.tip = "Every other step late"; sw.p = [&proc] { return proc.getPattern().swing / 75.0f; }; sw.setP = [&proc] (float v) { proc.editPattern ([v] (P& q) { q.swing = 75.0f * juce::jlimit (0.0f, 1.0f, v); }); }; sw.text = [&proc] { return juce::String (juce::roundToInt (proc.getPattern().swing)) + "%"; }; sw.type = [sw] (juce::String t) { sw.setP (t.getFloatValue() / 75.0f); };
        Val te; te.name = "Tempo"; te.tip = "When there is no song to go by"; te.p = [&proc] { return ((float) proc.currentTempo() - 40) / 200; }; te.setP = [&proc] (float v) { proc.editPattern ([v] (P& q) { q.tempo = std::round (40 + 200 * juce::jlimit (0.0f, 1.0f, v)); }); }; te.text = [&proc] { const double t = proc.currentTempo(); return juce::String (t, std::abs (t - std::round (t)) < 0.05 ? 0 : 1) + (proc.hasTempo() ? " (song)" : " BPM"); }; te.type = [te] (juce::String t) { te.setP ((t.getFloatValue() - 40) / 200); }; te.def = 0.4f;
        for (auto& v : { te, sw }) { auto* t = turns.add (new Turn (ed, v, wave, 30)); t->cell = true; addAndMakeVisible (t); } resized(); repaint(); grid.repaint();
    }
    void tick() override { const bool on = ed.proc.isPatternPlaying(); if (play.on != on) { play.on = on; play.setText (on ? "Stop" : "Play"); play.repaint(); } grid.repaint(); }
    void paint (juce::Graphics& g) override { card (g, { 14, 12, 1252, 702 }); if (ed.proc.getPattern().isEmpty()) label (g, "Roll the dice for a rhythm, choose one, draw it, or slice a loop (Browse, Your sounds)", { 176, 688, 1070, 22 }, 12, false, soft, juce::Justification::centred); }
    void resized() override
    {
        int x = 28; auto put = [&x] (juce::Component& c, int w) { c.setBounds (x, 24, w, 34); x += w + 8; }; put (play, 72); put (dice, 72); x += 8; if (turns.size() == 2) { put (*turns[0], 142); put (*turns[1], 116); } put (rate, rate.wants() + 6); put (length, length.wants() + 6); put (ready, ready.wants() + 6); put (tools, tools.wants() + 6);
        const int w = take.wants() + 8; take.setBounds (1252 - w, 24, w, 34); int r = 1252 - w - 8; if (clip.isVisible()) { const int q = clip.wants() + 8; clip.setBounds (r - q, 24, q, 34); r -= q + 8; } const int q = song.wants() + 8; song.setBounds (r - q, 24, q, 34); grid.setBounds (28, 74, 1224, 16 * 37 - 6);
    }
private:
    Grid grid; TakeOut take; Press play { "Play" }, song { "With the song" }, rate { "", true }, length { "", true }, tools { "Change it", true }, ready { "Ready-made", true }, clip { "Make a clip" }; Dice dice { "the rhythm" }; juce::OwnedArray<Turn> turns;
};
}
std::unique_ptr<Page> makePatternPage (KitsmithEditor& e) { return std::make_unique<PatternPage> (e); }
} // namespace ts::kitui
