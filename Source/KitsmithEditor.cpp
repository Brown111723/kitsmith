#include "KitsmithEditor.h"
#include "KitDice.h"
#include "KitSamples.h"

namespace ts
{
using namespace kitui;
using K = KitsmithProcessor;

static juce::Colour& accentRef() { static juce::Colour c (0xff4CC56C); return c; }
void KitsmithEditor::setAccent (juce::Colour c) { accentRef() = c; }
juce::Colour KitsmithEditor::accent() { return accentRef(); }
static juce::File tipsFile() { return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Kitsmith").getChildFile ("NoTips.txt"); }
bool& KitsmithEditor::Tips::on() { static bool b = ! tipsFile().existsAsFile(); return b; }

/** Kitsmith's mark: four pads, one of them struck. */
static void drawKitIcon (juce::Graphics& g, juce::Rectangle<float> r)
{
    const float k = r.getWidth() / 100; const auto box = r.reduced (3 * k);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff292e37), r.getTopLeft(), juce::Colour (0xff0b0d11), r.getBottomLeft(), false)); g.fillRoundedRectangle (box, 23 * k); g.setColour (juce::Colour (0xff454d59)); g.drawRoundedRectangle (box, 23 * k, juce::jmax (1.0f, 1.4f * k));
    for (int i = 0; i < 4; ++i) { const juce::Rectangle<float> p (r.getX() + (i % 2 ? 53 : 19) * k, r.getY() + (i / 2 ? 53 : 19) * k, 28 * k, 28 * k); g.setColour (i == 2 ? model : juce::Colour (0xff4CC56C).withAlpha (i == 3 ? 0.75f : 1.0f)); g.fillRoundedRectangle (i == 2 ? p.expanded (2 * k) : p, 7 * k); }
}

//==============================================================================
/** The sixteen pads: name, light, level, and dice, lock, mute, solo. Click one to play and work on it. */
struct KitsmithEditor::Strip : juce::Component, juce::TooltipClient
{
    explicit Strip (KitsmithEditor& e) : ed (e) {}
    KitsmithEditor& ed; int hover = -1; std::array<float, 16> held {};
    juce::Rectangle<float> slot (int i) const { return { 14.0f + (float) i * 78.35f, 10, 74.6f, 79 }; }
    juce::Rectangle<float> tool (int i, int k) const { const auto r = slot (i); return { r.getX() + 5 + (float) k * 16.4f, r.getBottom() - 23, 15.6f, 18 }; }
    int at (juce::Point<float> p) const { for (int i = 0; i < 16; ++i) if (slot (i).contains (p)) return i; return -1; }
    void paint (juce::Graphics& g) override
    {
        const auto m = getMouseXYRelative().toFloat(); bool anySolo = false; for (int i = 0; i < 16; ++i) anySolo = anySolo || ed.proc.isSolo (i);
        for (int i = 0; i < 16; ++i)
        {
            const auto r = slot (i); const auto c = ed.padColour (i); const bool on = i == ed.selected, quiet = ed.proc.isMuted (i) || (anySolo && ! ed.proc.isSolo (i)); const float f = ed.flash[(size_t) i];
            card (g, r, 8, on ? juce::Colour (0xff20262E) : col::card); if (f > 0.01f) { g.setColour (c.withAlpha (0.34f * f)); g.fillRoundedRectangle (r, 8); } g.setColour (i == ed.over ? col::bright : on ? c : col::line2); g.drawRoundedRectangle (r.reduced (0.75f), 8, i == ed.over ? 2.5f : 1.5f);
            g.setColour (quiet ? col::dim : on ? col::bright : col::text); g.setFont (Fonts::ui (11, true)); g.drawFittedText (ed.proc.getPad (i).name, r.reduced (7, 6).removeFromTop (28).toNearestInt(), juce::Justification::topLeft, 2, 0.85f);
            auto bar = juce::Rectangle<float> (r.getX() + 7, r.getY() + 42, r.getWidth() - 14, 5); g.setColour (well); g.fillRoundedRectangle (bar, 2.5f);
            const float lv = held[(size_t) i]; if (lv > 0.02f) { g.setColour (quiet ? col::dim : c); g.fillRoundedRectangle (bar.withWidth (juce::jmax (4.0f, bar.getWidth() * lv)), 2.5f); }
            for (int k = 0; k < 4; ++k)
            {
                const auto t = tool (i, k); const bool h = isMouseOver() && t.contains (m); const bool lk = ed.proc.isLocked (i);
                if (k == 0) Dice::draw (g, t, h ? m.x : -1.0f, lk);
                else if (k == 1) { if (h) card (g, t, 4, chipOn); icons::drawLock (g, t.withSizeKeepingCentre (11, 11), lk ? col::warn : soft, lk); }
                else { const bool lit = k == 2 ? ed.proc.isMuted (i) : ed.proc.isSolo (i); card (g, t, 4, lit ? (k == 2 ? juce::Colour (0xffE06C6C) : col::warn) : h ? chipOn : chip); label (g, k == 2 ? "M" : "S", t, 10, true, lit ? juce::Colour (0xff14161A) : soft, juce::Justification::centred); }
            }
        }
    }
    void mouseMove (const juce::MouseEvent&) override { repaint(); } void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const int i = at (e.position); if (i < 0) return;
        if (e.mods.isPopupMenu()) { ed.select (i); ed.padMenu (i); return; }
        for (int k = 0; k < 4; ++k) if (tool (i, k).contains (e.position))
        {
            if (k == 0) { if (! ed.proc.isLocked (i)) { const float a = Dice::amountAt (tool (i, 0), e.position.x); ed.select (i); ed.proc.rollPad (i, a); ed.hit (i, 0.85f); } }
            else if (k == 1) ed.proc.setLocked (i, ! ed.proc.isLocked (i)); else if (k == 2) ed.proc.setMuted (i, ! ed.proc.isMuted (i)); else { const bool on = ! ed.proc.isSolo (i); if (! e.mods.isShiftDown()) for (int j = 0; j < 16; ++j) if (ed.proc.isSolo (j)) ed.proc.setSolo (j, false); ed.proc.setSolo (i, on); }
            repaint(); return;
        }
        ed.select (i); ed.hit (i, juce::jlimit (0.25f, 1.0f, 1.15f - (e.position.y - slot (i).getY()) / 56.0f));
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override { if (const int i = at (e.position); i >= 0 && e.position.y < tool (i, 0).getY()) ed.showPage (Pad); }
    juce::String getTooltip() override
    {
        const auto p = getMouseXYRelative().toFloat(); const int i = at (p); if (i < 0) return {};
        if (tool (i, 0).contains (p)) return ed.proc.isLocked (i) ? "Locked" : "Roll this pad: " + Dice::wordFor (Dice::amountAt (tool (i, 0), p.x)); if (tool (i, 1).contains (p)) return "Lock: the dice leave this pad alone"; if (tool (i, 2).contains (p)) return "Mute"; if (tool (i, 3).contains (p)) return "Solo. Shift-click to solo more than one";
        return ed.proc.getPad (i).name + " (" + gmDrumName (ed.proc.getPad (i).note) + ", note " + juce::String (ed.proc.getPad (i).note) + ")\n" + ed.proc.describePad (i) + "\nClick to play it, double-click to open it, right-click for more, or drop a sample on it";
    }
};

//==============================================================================
KitsmithEditor::KitsmithEditor (K& p) : AudioProcessorEditor (p), proc (p), content (*this)
{
    static LookAndFeel look; setLookAndFeel (&look);
    addAndMakeVisible (content); content.setBounds (0, 0, W, H);
    for (auto* b : { &prev, &next, &name, &undoBtn, &redoBtn, &helpBtn }) content.addAndMakeVisible (*b);
    prev.quiet = next.quiet = undoBtn.quiet = redoBtn.quiet = true;
    prev.onClick = [this] { step (-1); }; next.onClick = [this] { step (1); }; prev.setTooltip ("The kit before"); next.setTooltip ("The next kit"); name.setTooltip ("Kits, by kind; yours; save this one"); name.onClick = [this] { kitMenu(); };
    undoBtn.onClick = [this] { if (! proc.undo()) say ("Nothing to undo"); rebuild(); }; redoBtn.onClick = [this] { if (! proc.redo()) say ("Nothing to redo"); rebuild(); }; undoBtn.setTooltip ("Ctrl+Z"); redoBtn.setTooltip ("Ctrl+Y");
    helpBtn.lit = wave; helpBtn.on = Tips::on(); helpBtn.setTooltip ("Help like this when the mouse rests on something: on or off"); helpBtn.onClick = [this] { Tips::on() = ! Tips::on(); helpBtn.on = Tips::on(); if (Tips::on()) tipsFile().deleteFile(); else { tipsFile().getParentDirectory().createDirectory(); tipsFile().replaceWithText ("Help is off."); } helpBtn.repaint(); };
    static const char* names[] { "Browse", "Kit", "Pad", "Pattern", "Effects" };
    for (int i = 0; i < numPages; ++i) { auto* t = tabs.add (new Press (names[i])); t->onClick = [this, i] { showPage (i); }; content.addAndMakeVisible (t); }
    everything.menu = [this] { ui::BestOf::menu (everything); }; everything.roll = [this] (float a) { if (a >= 0.45f && ui::BestOf::wanted()) { closePicker(); bestOf.go (a); return; } proc.rollKit (a); say ("Rolled: " + Dice::wordFor (a)); rebuild(); }; content.addAndMakeVisible (everything); content.addAndMakeVisible (matcher);
    content.addChildComponent (bestOf); bestOf.setTopLeftPosition (W - 10 - ui::BestOf::W, 50); bestOf.job = rig::judge::Job::Beat;
    bestOf.start = [this] (float a) { return proc.contest (a); }; bestOf.use = [this] (const rig::judge::Entry& e) { proc.put (e); rebuild(); }; bestOf.hear = [this] { proc.tryOut(); };
    strip = std::make_unique<Strip> (*this); content.addAndMakeVisible (*strip);
    pages[Browse] = makeBrowsePage (*this); pages[Kit] = makeKitPage (*this); pages[Pad] = makePadPage (*this); pages[Effects] = makeFxPage (*this); pages[Pattern] = makePatternPage (*this);
    for (auto& pg : pages) content.addChildComponent (*pg);
    content.addChildComponent (veil); veil.onClick = [this] { closePicker(); };
    setResizable (true, true); if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) W / H); setResizeLimits (W * 6 / 10, H * 6 / 10, W * 2, H * 2);
    float k = 0.9f; if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()) k = juce::jlimit (0.6f, 1.0f, juce::jmin ((float) d->userArea.getWidth() * 0.94f / W, (float) (d->userArea.getHeight() - 60) * 0.94f / H));
    setSize ((int) (W * k), (int) (H * k)); setWantsKeyboardFocus (true);
    rebuild(); showPage (Kit); startTimerHz (30);
}
KitsmithEditor::~KitsmithEditor() { picker.reset(); proc.preview ({}); setLookAndFeel (nullptr); }

void KitsmithEditor::Content::paint (juce::Graphics& g)
{
    g.fillAll (col::bg); g.setColour (col::header); g.fillRect (0, 0, W, 54); g.setColour (col::line2); g.fillRect (0, 53, W, 1);
    drawKitIcon (g, { 12, 13, 28, 28 }); g.setColour (col::bright); g.setFont (Fonts::wordmark (13.5f)); g.drawText ("KITSMITH", 47, 0, 112, 53, juce::Justification::centredLeft);
    card (g, { 160, 9, 300, 36 }, 8, col::raised);
    const bool fresh = ed.note.isNotEmpty() && juce::Time::getMillisecondCounter() - ed.noteAt < 6000; const auto& f = ed.proc.browserFilter; const bool follow = ed.proc.diceFollowsBrowser && ! f.isEmpty();
    static const char* const styles[] { "Your samples", "Hybrid kits", "Designed kits", "Modelled kits" };
    label (g, fresh ? "" : "Dice", { 962, 12, 136, 14 }, 10, true, soft, juce::Justification::centredRight);
    label (g, fresh ? ed.note : follow ? f.describe() : juce::String (styles[juce::jlimit (0, 3, ed.proc.diceStyle)]), fresh ? juce::Rectangle<float> (962, 9, 136, 36) : juce::Rectangle<float> (962, 26, 136, 16), 12, false, follow || fresh ? wave : col::text, juce::Justification::centredRight);
}
void KitsmithEditor::resized()
{
    content.setTransform (juce::AffineTransform::scale ((float) getWidth() / W, (float) getHeight() / H));
    prev.setBounds (162, 11, 32, 32); name.setBounds (196, 11, 228, 32); next.setBounds (426, 11, 32, 32);
    int x = 470; for (auto* t : tabs) { t->setBounds (x, 9, t->wants() + 10, 36); x += t->wants() + 14; }
    undoBtn.setBounds (x + 16, 11, 52, 32); redoBtn.setBounds (x + 70, 11, 52, 32); helpBtn.setBounds (x + 128, 13, 26, 28); everything.setBounds (1194, 9, 72, 36); matcher.setBounds (1106, 9, 84, 36);
    strip->setBounds (0, 54, W, 99); for (auto& pg : pages) pg->setBounds (0, 153, W, H - 153);
}
bool KitsmithEditor::keyPressed (const juce::KeyPress& k)
{
    if (familyPanel != nullptr && k.getModifiers().isCommandDown()) return false;    // (a family is the song's to take back)
    const auto cmd = juce::ModifierKeys::commandModifier;
    if (k == juce::KeyPress ('z', cmd, 0)) { undoBtn.onClick(); return true; } if (k == juce::KeyPress ('y', cmd, 0) || k == juce::KeyPress ('z', cmd | juce::ModifierKeys::shiftModifier, 0)) { redoBtn.onClick(); return true; }
    if (k == juce::KeyPress::escapeKey && picker != nullptr) { closePicker(); return true; }
    return false;
}
juce::String KitsmithEditor::signature() const
{
    juce::String s; s << selected << "/" << layer << ":" << proc.getLayerMode (selected) << ";" << proc.kitName << ";";
    for (auto& l : proc.getLayers (selected)) s << (l.live != nullptr ? juce::String::toHexString ((juce::pointer_sized_int) l.live.get()) + (l.live->block.isModel() ? "m" : "w") : l.source) << (l.locked ? "L" : "") << (l.muted ? "M" : "") << (l.solo ? "S" : "") << ",";
    for (int i = 0; i < K::numPadFx; ++i) s << proc.padFx (selected, i).type.load() << ","; for (int i = 0; i < K::numMasterFx; ++i) s << proc.masterFx (i).type.load() << ",";
    return s;
}
void KitsmithEditor::rebuild()
{
    layer = juce::jlimit (0, juce::jmax (0, (int) proc.getLayers (selected).size() - 1), layer); sig = signature(); lastVersion = proc.version.load();
    for (auto& pg : pages) pg->build(); name.setText (proc.kitName); content.repaint(); strip->repaint();
}
void KitsmithEditor::showFamily (bool on)
{
    if (! on) { if (auto* f = familyPanel.release()) { f->setVisible (false); juce::MessageManager::callAsync ([f] { delete f; }); } return; }
    closePicker(); familyPanel = std::make_unique<ui::FamilyPanel> (static_cast<rig::kin::Member&> (proc)); familyPanel->onClose = [this] { showFamily (false); }; familyPanel->onThisSound = [this] { showFamily (false); matcher.open(); };
    content.addAndMakeVisible (*familyPanel); familyPanel->setTopLeftPosition (W - 12 - ui::FamilyPanel::W, 52); familyPanel->toFront (false);
}
void KitsmithEditor::timerCallback()
{
    for (int i = 0; i < 16; ++i) { const float pk = proc.padPeak[(size_t) i].exchange (0.0f), m = meterOf (pk); auto& h = strip->held[(size_t) i]; if (m > h + 0.12f) flash[(size_t) i] = 1; h = juce::jmax (m, h - 0.03f); flash[(size_t) i] *= 0.86f; }
    if (proc.version.load() != lastVersion) { if (signature() != sig) rebuild(); else { lastVersion = proc.version.load(); name.setText (proc.kitName); content.repaint(); } }
    if (note.isNotEmpty() && juce::Time::getMillisecondCounter() - noteAt > 6000) { note.clear(); content.repaint(); }
    strip->repaint(); pages[page]->tick();
}
void KitsmithEditor::showPage (int i)
{
    closePicker(); page = juce::jlimit (0, (int) numPages - 1, i);
    for (int k = 0; k < numPages; ++k) { pages[k]->setVisible (k == page); tabs[k]->quiet = k != page; tabs[k]->repaint(); }
    if (isShowing()) grabKeyboardFocus();
}
void KitsmithEditor::select (int p, bool play) { p = juce::jlimit (0, 15, p); if (p != selected) { selected = p; layer = 0; rebuild(); } if (play) hit (p, 0.85f); }
void KitsmithEditor::selectLayer (int l) { layer = l; rebuild(); }
void KitsmithEditor::hit (int p, float v) { proc.audition (proc.getPad (p).note, v); }
void KitsmithEditor::touched() { proc.liveEdited(); lastVersion = proc.version.load(); }
void KitsmithEditor::say (const juce::String& s) { note = s; noteAt = juce::Time::getMillisecondCounter(); content.repaint(); }
void KitsmithEditor::step (int d)
{
    auto list = kit::filterKits (proc.browserFilter); const auto& lib = kit::kitLibrary(); if (list.empty()) for (int i = 0; i < (int) lib.size(); ++i) list.push_back (i);
    int at = d > 0 ? -1 : 0; for (int i = 0; i < (int) list.size(); ++i) if (lib[(size_t) list[(size_t) i]].name == proc.kitName) at = i;
    proc.checkpoint(); proc.loadLibraryKit (list[(size_t) ((at + d + (int) list.size()) % (int) list.size())]); rebuild();
}

//==============================================================================
void KitsmithEditor::pick (std::unique_ptr<Picker> p, juce::Rectangle<int> area) { closePicker(); picker = std::move (p); veil.setBounds (content.getLocalBounds()); veil.setVisible (true); veil.toFront (false); content.addAndMakeVisible (*picker); picker->setBounds (area.expanded (16)); picker->toFront (true); }
void KitsmithEditor::closePicker() { veil.setVisible (false); if (picker != nullptr) { auto* p = picker.release(); p->setVisible (false); juce::MessageManager::callAsync ([p] { delete p; }); } }
void KitsmithEditor::pickDrum (int pad)
{
    std::vector<Picker::Item> items; const auto suits = kit::drumsForPad (pad); const auto& ds = kit::drums(); std::vector<int> order = suits; for (int i = 0; i < (int) ds.size(); ++i) if (std::find (suits.begin(), suits.end(), i) == suits.end()) order.push_back (i);
    juce::Component::SafePointer<KitsmithEditor> s (this);
    for (int i : order)
    {
        const auto& d = ds[(size_t) i]; auto l = std::make_shared<kit::Layer> (kit::makeLayer ("live:" + juce::String (d.layers.front())));
        items.push_back ({ d.group, d.name, d.tags, [l] (juce::Graphics& g, juce::Rectangle<float> r) { drawLayer (g, r, *l, colourOf (*l), 0.5f, 0.17, true); }, [s, pad, i] { if (s != nullptr) { s->proc.putDrum (pad, i); s->rebuild(); s->hit (pad, 0.85f); } }, {} });
    }
    pick (std::make_unique<Picker> ("Modelled drums", "Every one is played live from objects and waves. Click one to put it on " + proc.getPad (pad).name + ".", std::move (items), [s] { if (s != nullptr) s->closePicker(); }), { 180, 170, 920, 680 });
}
static void change (KitsmithEditor& ed, const std::function<void (rig::LayerBlock&)>& fn)
{
    if (auto* l = ed.proc.liveLayer (ed.selected, ed.layer)) { ed.proc.checkpoint(); fn (l->block); l->block.touched(); ed.touched(); ed.rebuild(); ed.hit (ed.selected, 0.85f); }
}
void KitsmithEditor::pickObject()
{
    std::vector<Picker::Item> items; juce::Component::SafePointer<KitsmithEditor> s (this);
    for (auto& o : rig::shelf::objects())
    {
        rig::LayerBlock b; rig::shelf::applyObject (b, o.name); const auto shape = b.modelSettings(); const juce::String n (o.name);
        items.push_back ({ rig::ModelVoice::kindNames()[o.kind], n, "", [shape] (juce::Graphics& g, juce::Rectangle<float> r) { drawObject (g, r, shape, model, 0.17, 0.7f, true); }, [s, n] { if (s != nullptr) change (*s, [n] (rig::LayerBlock& q) { rig::shelf::applyObject (q, n); if (const int x = q.getChoice (rig::LayerBlock::pExciter); x != rig::ModelVoice::Hammer && x != rig::ModelVoice::Pick) q.set (rig::LayerBlock::pExciter, (float) rig::ModelVoice::Hammer); }); }, {} });
    }
    pick (std::make_unique<Picker> ("Objects", "What this layer is. It keeps its envelope, its tuning and its place in the pad.", std::move (items), [s] { if (s != nullptr) s->closePicker(); }), { 180, 170, 920, 640 });
}
void KitsmithEditor::pickWave()
{
    std::vector<Picker::Item> items; juce::Component::SafePointer<KitsmithEditor> s (this); juce::StringArray first { "Basic shapes", "Digital", "Metal", "Aggressive", "Dark", "Vocal" };
    auto add = [&] (const rig::LayerBlock::WaveInfo& w) { const auto ref = w.ref; auto n = w.name; if (n.endsWith (" Table")) n = n.dropLastCharacters (6); items.push_back ({ w.category, n, "", [ref] (juce::Graphics& g, juce::Rectangle<float> r) { juce::String err; const auto t = rig::LayerBlock::findWave (ref, err); if (t == nullptr) return; for (int z = 0; z < 3; ++z) { const float* d = t->frame ((t->frames - 1) * z / 2); juce::Path p; for (int x = 0; x <= 50; ++x) { const juce::Point<float> q (r.getX() + (float) z * 5 + (r.getWidth() - 12) * (float) x / 50, r.getCentreY() + 6 - (float) z * 6 - d[juce::jmin (2047, x * 2048 / 50)] * r.getHeight() * 0.3f); if (x == 0) p.startNewSubPath (q); else p.lineTo (q); } g.setColour (wave.withAlpha (0.95f - 0.28f * (float) z)); g.strokePath (p, juce::PathStrokeType (1.4f)); } }, [s, ref] { if (s != nullptr) change (*s, [ref] (rig::LayerBlock& q) { juce::String err; q.set (rig::LayerBlock::pSource, 0); q.loadWave (ref, err); }); }, {} }); };
    for (auto& c : first) for (auto& w : rig::LayerBlock::waves()) if (w.category == c) add (w); for (auto& w : rig::LayerBlock::waves()) if (! first.contains (w.category)) add (w);
    pick (std::make_unique<Picker> ("Waves", "What this layer is. It keeps its envelope, its tuning and its place in the pad.", std::move (items), [s] { if (s != nullptr) s->closePicker(); }), { 180, 170, 920, 640 });
}
void KitsmithEditor::addLayerMenu (juce::Component& under)
{
    juce::PopupMenu m; juce::Component::SafePointer<KitsmithEditor> s (this); m.addSectionHeader ("Add a layer to " + proc.getPad (selected).name);
    auto add = [s] (const juce::String& src) { if (s == nullptr) return; s->proc.checkpoint(); if (s->proc.setSamples (s->selected, { src }, false)) { s->layer = (int) s->proc.getLayers (s->selected).size() - 1; s->rebuild(); s->hit (s->selected, 0.85f); } };
    m.addItem ("An object, struck", [add] { add ("live:object=War drum;env=Hammer;level=-10"); }); m.addItem ("A wave", [add] { add ("live:wave=Basic shapes/Basic Shapes;tune=-12;env=Thud;cutoff=2600;level=-10"); }); m.addItem ("A burst of noise", [add] { add ("live:wave=Digital/Noise Spectrum Dark;noise=90;env=Hammer;cutoff=6000;width=150;level=-12"); });
    m.addSeparator(); m.addItem ("A sample...", [s] { if (s != nullptr) s->chooseSamples (s->selected, true); });
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&under));
}

//==============================================================================
int KitsmithEditor::padAt (juce::Point<int> p) const { const auto q = strip->getLocalPoint (this, p).toFloat(); return strip->at (q); }
void KitsmithEditor::drop (int p) { if (p != over) { over = p; strip->repaint(); } }
void KitsmithEditor::addFiles (const juce::StringArray& files, int pad, bool add)
{
    juce::String err; proc.checkpoint();
    if (proc.setSamples (pad, files, ! add, &err)) { selected = pad; layer = add ? (int) proc.getLayers (pad).size() - 1 : 0; rebuild(); hit (pad, 0.85f); say (proc.getPad (pad).name + ": " + proc.describePad (pad)); }
    else say (err);
}
void KitsmithEditor::dropFiles (const juce::StringArray& files, int pad)
{
    drop (-1); if (pad < 0) pad = selected;
    juce::StringArray audio; for (auto& f : files) if (juce::File (f).hasFileExtension ("wav;aif;aiff;flac;ogg;mp3")) audio.add (f);
    if (audio.isEmpty()) { say ("Kitsmith takes wav, aiff, flac, ogg and mp3"); return; }
    juce::PopupMenu m; juce::Component::SafePointer<KitsmithEditor> s (this); const auto loop = audio.size() == 1 ? kit::piecesOf (audio[0]) : nullptr; const bool cuts = loop != nullptr && loop->slices.size() > 2;
    if (proc.getLayers (pad).empty() && ! cuts) { addFiles (audio, pad, false); return; }
    if (cuts) { const auto f = audio[0]; m.addSectionHeader (juce::File (f).getFileName()); m.addItem ("Slice it across the pads", [s, f] { if (s != nullptr) s->cutLoop (f, K::Both); }); m.addItem ("Its rhythm, with this kit's drums", [s, f] { if (s != nullptr) s->cutLoop (f, K::OnlyRhythm); }); m.addSeparator(); }
    m.addSectionHeader (proc.getPad (pad).name + ": " + (audio.size() == 1 ? juce::File (audio[0]).getFileName() : juce::String (audio.size()) + " samples"));
    m.addItem ("Replace the pad's sound", [s, audio, pad] { if (s != nullptr) s->addFiles (audio, pad, false); }); m.addItem (audio.size() == 1 ? "Add as a new layer" : "Add as new layers", [s, audio, pad] { if (s != nullptr) s->addFiles (audio, pad, true); });
    m.showMenuAsync (juce::PopupMenu::Options().withMousePosition());
}
namespace
{
/** Beside the sample chooser: listen before you choose. */
class SamplePreview : public juce::FilePreviewComponent
{
public:
    explicit SamplePreview (K& p) : proc (p)
    {
        play.onClick = [this] { if (file.existsAsFile()) proc.preview (file.getFullPathName()); }; stop.onClick = [this] { proc.preview ({}); };
        autoPlay.setClickingTogglesState (true); autoPlay.setToggleState (true, juce::dontSendNotification); for (auto* b : { &play, &stop, &autoPlay }) addAndMakeVisible (b); setSize (190, 120);
    }
    ~SamplePreview() override { proc.preview ({}); }
    void selectedFileChanged (const juce::File& f) override { file = f; repaint(); if (autoPlay.getToggleState() && f.existsAsFile()) proc.preview (f.getFullPathName()); }
    void paint (juce::Graphics& g) override { label (g, "Listen", getLocalBounds().removeFromTop (20).reduced (8, 0).toFloat(), 12, true, soft); g.setColour (col::text); g.setFont (Fonts::ui (11)); g.drawFittedText (file.existsAsFile() ? file.getFileName() : juce::String ("Select a sample"), getLocalBounds().withTrimmedTop (84).reduced (8, 0), juce::Justification::topLeft, 2); }
    void resized() override { auto r = getLocalBounds().reduced (8).withTrimmedTop (16), row = r.removeFromTop (28); play.setBounds (row.removeFromLeft (56)); row.removeFromLeft (4); stop.setBounds (row.removeFromLeft (56)); r.removeFromTop (6); autoPlay.setBounds (r.removeFromTop (26).withWidth (116)); }
private:
    K& proc; juce::File file; juce::TextButton play { "Play" }, stop { "Stop" }, autoPlay { "Auto-play" };
};
}
void KitsmithEditor::cutLoop (const juce::String& path, int part)
{
    juce::String err; if (! proc.cutLoop (path, (K::LoopPart) part, err)) { say (err); return; }
    selected = 0; layer = 0; rebuild(); say (part == K::OnlySounds ? "On the pads" : "In the pattern"); if (part != K::OnlySounds) showPage (Pattern); proc.tryOut();
}
void KitsmithEditor::chooseSamples (int pad, bool add)
{
    chooser.reset(); auto* pv = new SamplePreview (proc); previewPanel.reset (pv);   // (an earlier dialog goes before its preview panel does)
    chooser = std::make_unique<juce::FileChooser> (add ? "Add a layer to " + proc.getPad (pad).name : "Samples for " + proc.getPad (pad).name, kit::Library::defaultFolder(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3", false);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectMultipleItems, [this, pad, add] (const juce::FileChooser& fc) { proc.preview ({}); juce::StringArray files; for (auto& f : fc.getResults()) files.add (f.getFullPathName()); if (! files.isEmpty()) addFiles (files, pad, add); }, pv);
}
void KitsmithEditor::padMenu (int pad)
{
    juce::PopupMenu m; juce::Component::SafePointer<KitsmithEditor> s (this); m.addSectionHeader (proc.getPad (pad).name);
    m.addItem ("Choose a modelled drum", [s, pad] { if (s != nullptr) s->pickDrum (pad); }); m.addItem ("Load samples...", [s, pad] { if (s != nullptr) s->chooseSamples (pad, false); }); m.addItem ("Add a sample as a layer...", [s, pad] { if (s != nullptr) s->chooseSamples (pad, true); });
    m.addSeparator(); m.addItem ("Copy", [s, pad] { if (s == nullptr) return; copied().clear(); for (auto& l : s->proc.getLayers (pad)) copied().push_back (l); });
    m.addItem ("Paste over this", ! copied().empty(), false, [s, pad] { if (s == nullptr) return; s->proc.checkpoint(); juce::StringArray src; for (auto& l : copied()) src.add (l.current()); s->proc.setSamples (pad, src, true); for (int i = 0; i < (int) copied().size(); ++i) s->proc.setLayer (pad, i, copied()[(size_t) i]); s->rebuild(); });
    m.addSeparator(); m.addItem ("Its settings back to where they start", [s, pad] { if (s == nullptr) return; s->proc.checkpoint(); for (int k = 0; k < K::numPadParams; ++k) if (k != K::pOut && k != K::pChoke) { auto* q = s->proc.getPad (pad).params[(size_t) k]; q->setValueNotifyingHost (q->getDefaultValue()); } s->touched(); s->rebuild(); });
    m.addItem ("One of your own sounds for it", rig::SoundFolder::get().count() > 0, false, [s, pad] { if (s == nullptr) return; const auto f = kit::findFor (pad, juce::Random::getSystemRandom()); if (f.source.isEmpty()) { s->say ("Nothing there suits it"); return; } s->proc.checkpoint(); s->proc.setSamples (pad, { f.source }, true); auto l = s->proc.getLayers (pad)[0]; l.gainDb = f.gainDb; s->proc.setLayer (pad, 0, l); s->rebuild(); s->hit (pad, 0.85f); });
    m.addItem ("Clear its effects", [s, pad] { if (s == nullptr) return; s->proc.checkpoint(); for (int k = 0; k < K::numPadFx; ++k) s->proc.setFxType (pad, k, kit::Fx::Off); s->rebuild(); });
    m.showMenuAsync (juce::PopupMenu::Options().withMousePosition());
}
std::vector<kit::Layer>& KitsmithEditor::copied() { static std::vector<kit::Layer> c; return c; }
void KitsmithEditor::kitMenu()
{
    juce::PopupMenu m; juce::Component::SafePointer<KitsmithEditor> s (this); const auto& lib = kit::kitLibrary();
    auto load = [s] (int i) { if (s == nullptr) return; s->proc.checkpoint(); s->proc.loadLibraryKit (i); s->rebuild(); };
    { juce::PopupMenu q; for (int i = 0; i < (int) lib.size(); ++i) if (lib[(size_t) i].style == "Modelled") q.addItem (lib[(size_t) i].name, true, proc.kitName == lib[(size_t) i].name, [load, i] { load (i); }); m.addSubMenu ("Modelled kits", q); m.addSeparator(); }
    for (auto& c : kit::libraryCategories()) { juce::PopupMenu q; for (int i = 0; i < (int) lib.size(); ++i) if (lib[(size_t) i].category == c && lib[(size_t) i].style != "Modelled") q.addItem (lib[(size_t) i].name, true, proc.kitName == lib[(size_t) i].name, [load, i] { load (i); }); if (q.getNumItems() > 0) m.addSubMenu (c, q); }
    auto files = K::kitsFolder().findChildFiles (juce::File::findFiles, false, "*.kitsmith"); files.sort(); m.addSeparator();
    if (! files.isEmpty()) { juce::PopupMenu q; for (auto& f : files) q.addItem (f.getFileNameWithoutExtension(), [s, f] { if (s == nullptr) return; s->proc.checkpoint(); if (! s->proc.loadKit (f)) s->say ("Couldn't read that kit"); s->rebuild(); }); m.addSubMenu ("Your kits", q); }
    m.addItem ("Save this kit...", [s] { if (s == nullptr) return; K::kitsFolder().createDirectory(); s->chooser = std::make_unique<juce::FileChooser> ("Save kit", K::kitsFolder().getChildFile (juce::File::createLegalFileName (s->proc.kitName)).withFileExtension ("kitsmith"), "*.kitsmith"); s->chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting, [s] (const juce::FileChooser& fc) { if (s != nullptr && fc.getResult() != juce::File()) { s->say (s->proc.saveKit (fc.getResult().withFileExtension ("kitsmith")) ? "Saved " + s->proc.kitName : juce::String ("Couldn't save there")); s->rebuild(); } }); });
    juce::PopupMenu d; const std::pair<int, const char*> styles[] { { K::Modelled, "Modelled drums" }, { K::Designed, "Recorded drums, processed" }, { K::Hybrid, "Hybrid drums" }, { K::Classic, "Your own samples (or plain synthesised drums)" } };
    for (auto& [v, n] : styles) d.addItem (n, true, proc.diceStyle == v, [s, x = v] { if (s != nullptr) { s->proc.diceStyle = x; s->content.repaint(); } }); m.addSubMenu ("What the dice make, when Browse has nothing chosen", d);
    m.addItem ("Look through your sample folders again", [s] { if (s != nullptr) s->say (juce::String ((int) kit::Library::entries (true).size()) + " samples found"); });
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&name).withMinimumWidth (240));
}
} // namespace ts
