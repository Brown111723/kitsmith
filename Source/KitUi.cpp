#include "KitsmithEditor.h"

namespace ts::kitui
{
using L = rig::LayerBlock; using K = KitsmithProcessor;

static juce::String percent (float p) { return juce::String (juce::roundToInt (p)) + "%"; }

Val valFor (juce::RangedAudioParameter* q, juce::String name, juce::String tip)
{
    Val v; v.name = std::move (name); v.tip = std::move (tip);
    const auto& r = q->getNormalisableRange(); const auto unit = q->getLabel();
    v.p = [q] { return q->getValue(); }; v.setP = [q] (float x) { q->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, x)); };
    v.def = q->getDefaultValue(); v.two = r.start < 0 && r.end > 0 && (unit != "dB" || r.start == -r.end); if (unit == "st") v.semis = r.end - r.start;
    v.text = [q, unit, r]
    {
        const float x = q->convertFrom0to1 (q->getValue());
        if (r.start == -1.0f && r.end == 1.0f) return std::abs (x) < 0.005f ? juce::String ("Centre") : juce::String (juce::roundToInt (std::abs (x) * 100)) + (x < 0 ? " L" : " R");
        if (unit == "Hz") return x < 1000 ? juce::String (juce::roundToInt (x)) + " Hz" : juce::String (x / 1000, 2) + " kHz";
        if (unit == "ms") return x >= 1000 ? juce::String (x / 1000, 2) + " s" : juce::String (x, x < 10 ? 1 : 0) + " ms";
        if (unit == "dB") return x <= r.start + 0.01f && r.start < -50 ? juce::String ("Off") : (x > 0.05f ? "+" : "") + juce::String (x, 1) + " dB";
        if (unit == "st") return (x > 0.004f ? "+" : "") + juce::String (x, std::abs (x - std::round (x)) < 0.05f ? 0 : 1) + " st";
        if (unit == "%") return percent (x); if (unit == "x") return juce::String (x, 2) + "x";
        return percent (r.end > 0 ? x * 100 : x);
    };
    v.type = [q, r, unit] (juce::String t) { t = t.trim().toLowerCase(); float x = t.retainCharacters ("0123456789.-").getFloatValue(); if (unit == "Hz" && t.contains ("k")) x *= 1000; if (unit == "ms" && t.endsWith ("s") && ! t.endsWith ("ms")) x *= 1000; if (unit.isEmpty() && r.end <= 2) { x /= 100; if (t.contains ("l")) x = -std::abs (x); } q->setValueNotifyingHost (q->convertTo0to1 (juce::jlimit (r.start, r.end, x))); };
    return v;
}
Val valFor (K& proc, std::shared_ptr<kit::Live> l, int i, juce::String name)
{
    Val v; v.name = std::move (name); const auto& s = l->block.getSpecs()[(size_t) i];
    v.p = [l, i] { return l->block.getSpecs()[(size_t) i].toProportion (l->block.getBase (i)); };
    v.setP = [l, i, &proc] (float x) { l->block.set (i, l->block.getSpecs()[(size_t) i].fromProportion (juce::jlimit (0.0f, 1.0f, x))); l->block.touched(); juce::ignoreUnused (proc); };
    v.text = [l, i] { return l->block.formatValue (i, l->block.getBase (i)); };
    v.type = [l, i] (juce::String t) { t = t.trim().toLowerCase(); const auto& q = l->block.getSpecs()[(size_t) i]; float x = t.retainCharacters ("0123456789.-").getFloatValue(); if (q.unit == "ms" && t.endsWith ("s") && ! t.endsWith ("ms")) x *= 1000; if (q.unit == "Hz" && t.contains ("k")) x *= 1000; if (q.id == "pan" && t.contains ("l")) x = -std::abs (x); l->block.set (i, x); l->block.touched(); };
    v.def = s.toProportion (s.def); v.two = s.min < 0 && s.max > 0 && s.unit != "dB"; if (s.unit == "st") v.semis = s.max - s.min;
    static const std::map<int, const char*> tips { { L::pSize, "How big the object is: its pitch stays, its body changes" }, { L::pMat, "From soft (flesh, wood) to hard (glass, steel)" }, { L::pStiff, "Stiffer objects ring further from a clean harmonic series" }, { L::pRing, "How long it rings after it is struck" },
        { L::pBody, "How much of the hollow behind it you hear" }, { L::pForce, "How hard it is hit" }, { L::pRough, "The rattle in the strike" }, { L::pChaos, "Loose parts and bad joints: it stops behaving" }, { L::pMorph, "From one end of its family to the other" }, { L::pPlace, "Where it is struck: the middle, or out towards the edge" },
        { L::pPunch, "The first moments lean forward" }, { L::pPos, "Which shape of the wave's table you hear" }, { L::pLow, "Nothing below this" }, { L::pHigh, "Nothing above this" } };
    if (const auto it = tips.find (i); it != tips.end()) v.tip = it->second;
    return v;
}
Val valFor (std::shared_ptr<kit::Live> l, std::atomic<float> kit::Live::* m, juce::String name, float lo, float hi, float mid, juce::String unit, float def, juce::String tip)
{
    juce::NormalisableRange<float> r (lo, hi); if (mid > lo) r.setSkewForCentre (mid);
    Val v; v.name = std::move (name); v.tip = std::move (tip); v.def = r.convertTo0to1 (def); v.two = lo < 0; if (unit == "st") v.semis = hi - lo;
    v.p = [l, m, r] { return r.convertTo0to1 (juce::jlimit (r.start, r.end, (l.get()->*m).load())); };
    v.setP = [l, m, r, unit] (float x) { float y = r.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, x)); if (unit == "x") y = std::round (y); l.get()->*m = y; };
    v.text = [l, m, unit] { const float x = (l.get()->*m).load(); return unit == "x" ? juce::String (juce::roundToInt (x)) : unit == "st" ? (x > 0 ? "+" : "") + juce::String (x, std::abs (x - std::round (x)) < 0.05f ? 0 : 1) + " st" : juce::String (juce::roundToInt (x)) + " ms"; };
    v.type = [l, m, r] (juce::String t) { l.get()->*m = juce::jlimit (r.start, r.end, t.retainCharacters ("0123456789.-").getFloatValue()); };
    return v;
}
Val valFx (K& k, int pad, int slot, int knob)
{
    auto set = [&k, pad, slot] () -> kit::FxSettings& { return pad < 0 ? k.masterFx (slot) : k.padFx (pad, slot); };
    const auto type = (kit::Fx::Type) set().type.load(); Val v;
    if (knob < 0) { v.name = "Mix"; v.p = [set] { return set().mix.load(); }; v.setP = [set] (float x) { set().mix = juce::jlimit (0.0f, 1.0f, x); }; v.text = [set] { return percent (set().mix.load() * 100); }; v.type = [set] (juce::String t) { set().mix = juce::jlimit (0.0f, 1.0f, t.getFloatValue() * 0.01f); }; v.def = 1; return v; }
    const auto& s = kit::Fx::knobs (type)[(size_t) knob]; juce::NormalisableRange<float> r (s.min, s.max); if (s.skewCentre > 0) r.setSkewForCentre (s.skewCentre); const bool choice = ! s.choices.isEmpty();
    v.name = s.name; v.def = r.convertTo0to1 (s.def); v.two = s.min < 0 && s.max > 0 && (juce::String (s.unit) != "dB" || s.min == -s.max);
    v.p = [set, r, knob] { return r.convertTo0to1 (juce::jlimit (r.start, r.end, set().knob[(size_t) knob].load())); };
    v.setP = [set, r, knob, choice] (float x) { float y = r.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, x)); if (choice) y = std::round (y); set().knob[(size_t) knob] = y; };
    v.text = [set, type, knob] { return kit::Fx::formatKnob (type, knob, set().knob[(size_t) knob].load()); };
    v.type = [set, r, knob] (juce::String t) { t = t.toLowerCase(); float x = t.retainCharacters ("0123456789.-").getFloatValue(); if (t.contains ("k")) x *= 1000; set().knob[(size_t) knob] = juce::jlimit (r.start, r.end, x); };
    return v;
}

//==============================================================================
void Turn::changed() { ed.touched(); repaint(); }
void Turn::paint (juce::Graphics& g)
{
    if (! val.ok()) return;
    const bool hot = isMouseOver() || dragging; const float w = (float) getWidth();
    if (cell) { auto r = getLocalBounds().toFloat(); card (g, r, 6, hot ? chipOn : chip); label (g, val.name, r.reduced (9, 0), 12, true, colour); g.setColour (col::text); g.setFont (Fonts::mono (11)); g.drawText (val.text(), r.reduced (9, 0), juce::Justification::centredRight, false); return; }
    const float k = dia / 54.0f, r = 21.0f * k, p = val.p(); const juce::Point<float> c (w * 0.5f, dia * 0.5f + 1);
    const juce::PathStrokeType st (4.5f * k, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    g.setColour (track.brighter (hot ? 0.12f : 0.0f)); g.strokePath (ui::arc (c, r, 0, 1), st);
    const float z = val.two ? 0.5f : 0.0f; g.setColour (colour); g.strokePath (ui::arc (c, r, juce::jmin (p, z) - (val.two ? 0.004f : 0.0f), juce::jmax (p, z) + 0.004f), st);
    const float at = juce::MathConstants<float>::pi * (1.25f + 1.5f * p); const juce::Point<float> dir (std::sin (at), -std::cos (at)); g.setColour (col::bright); g.drawLine ({ c + dir * 8.0f * k, c + dir * 14.0f * k }, 2.4f * k);
    label (g, val.name, { 0, dia + 1, w, 16 }, 12, false, hot ? col::bright : col::text, juce::Justification::centred);
    g.setColour (soft); g.setFont (Fonts::mono (11)); g.drawText (val.text(), juce::Rectangle<float> (0, dia + 16, w, 15), juce::Justification::centred, false);
}
void Turn::mouseDown (const juce::MouseEvent& e)
{
    if (! val.ok()) return;
    if (e.mods.isPopupMenu()) { juce::PopupMenu m; m.addSectionHeader (val.name + ": " + val.text()); juce::Component::SafePointer<Turn> s (this); m.addItem ("Type a value", [s] { if (s != nullptr) s->typeIn(); }); m.addItem ("Back to where it starts", [s] { if (s != nullptr) { s->ed.proc.checkpoint(); s->val.setP (s->val.def); s->changed(); } }); m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this)); return; }
    ed.proc.checkpoint(); dragging = true; moved = 0; start = val.p(); last = e.position; fine = e.mods.isShiftDown(); repaint();
}
void Turn::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging) return;
    const float d = (e.position.x - last.x) - (e.position.y - last.y); last = e.position;
    if (e.mods.isShiftDown() != fine) { fine = ! fine; start = val.p(); moved = 0; }
    if (val.semis > 0) { moved += d * (fine ? 0.01f : 0.14f) / val.semis; float x = start + moved; if (! fine) x = std::round ((x - 0.5f) * val.semis) / val.semis + 0.5f; val.setP (x); }
    else { moved += d * (fine ? 0.0004f : 0.0045f); val.setP (start + moved); }
    changed();
}
void Turn::mouseDoubleClick (const juce::MouseEvent& e) { if (val.ok() && ! e.mods.isPopupMenu()) { val.setP (val.def); changed(); } }
void Turn::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (! val.ok() || std::abs (w.deltaY) < 1.0e-4f) return;
    if (val.semis > 0) val.setP (val.p() + (w.deltaY > 0 ? 1.0f : -1.0f) * (e.mods.isShiftDown() ? 0.05f : 1.0f) / val.semis); else val.setP (val.p() + w.deltaY * (e.mods.isShiftDown() ? 0.01f : 0.08f));
    changed();
}
void Turn::typeIn()
{
    box = std::make_unique<juce::TextEditor>(); addAndMakeVisible (*box); box->setBounds (getLocalBounds().withSizeKeepingCentre (juce::jmin (84, getWidth()), 26)); box->setFont (Fonts::ui (13)); box->setJustification (juce::Justification::centred); box->setText (val.text(), false); box->selectAll(); box->grabKeyboardFocus();
    auto done = [this] (bool take) { if (box == nullptr) return; if (take && box->getText().containsAnyOf ("0123456789")) { ed.proc.checkpoint(); val.type (box->getText()); changed(); } juce::MessageManager::callAsync ([s = juce::Component::SafePointer<Turn> (this)] { if (s != nullptr) { s->box.reset(); s->repaint(); } }); };
    box->onReturnKey = [done] { done (true); }; box->onEscapeKey = [done] { done (false); }; box->onFocusLost = [done] { done (true); };
}

//==============================================================================
void Dice::draw (juce::Graphics& g, juce::Rectangle<float> d, float x, bool isLocked)
{
    if (x >= 0 && ! isLocked)
    {
        card (g, d.reduced (1), 6, chipOn); const float a = amountAt (d, x); juce::Graphics::ScopedSaveState ss (g);
        juce::Path p; p.addRoundedRectangle (d.reduced (1), 6); g.reduceClipRegion (p); g.setColour (wave.interpolatedWith (col::warn, a).withAlpha (0.55f)); g.fillRect (d.withWidth (3 + a * (d.getWidth() - 4)));
    }
    const float s = juce::jmin (17.0f, d.getHeight() * 0.62f, d.getWidth() * 0.75f); icons::drawDice (g, d.withSizeKeepingCentre (s, s), isLocked ? col::dim : col::text);
}
void Dice::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat(); if (! plainLook) card (g, r, 7, chip);
    const bool lk = locked && locked(), both = lock != nullptr; const auto m = getMouseXYRelative().toFloat();
    const auto d = both ? r.removeFromLeft (r.getWidth() * 0.5f) : r;
    draw (g, d, isMouseOver() && d.contains (m) ? m.x : -1.0f, lk);
    if (! both) return;
    if (isMouseOver() && r.contains (m)) card (g, r.reduced (1), 6, chipOn);
    const float s = juce::jmin (17.0f, r.getHeight() * 0.62f); icons::drawLock (g, r.withSizeKeepingCentre (s, s), lk ? col::warn : soft, lk);
}
void Dice::mouseDown (const juce::MouseEvent& e)
{
    if (menu && e.mods.isPopupMenu()) { menu(); return; }
    const float w = (float) getWidth() * (lock ? 0.5f : 1.0f);
    if (lock && e.position.x >= w) lock(); else if (! (locked && locked()) && roll) { const float a = amountAt ({ 0, 0, w, 10 }, e.position.x); auto fn = roll; juce::MessageManager::callAsync ([s = juce::Component::SafePointer<Dice> (this), fn, a] { if (s != nullptr) fn (a); }); }
    repaint();
}
juce::String Dice::getTooltip()
{
    const float w = (float) getWidth() * (lock ? 0.5f : 1.0f), x = (float) getMouseXYRelative().x;
    if (x >= w) return locked && locked() ? "Locked: the dice leave this alone. Click to unlock." : "Lock: keep the dice off this.";
    if (locked && locked()) return "Locked.";
    return "Roll " + what + ": " + wordFor (amountAt ({ 0, 0, w, 10 }, x)) + ". Click further left for less, further right for more.";
}

//==============================================================================
static juce::String matchName (const juce::String& to) { if (to.startsWith ("open:")) { if (auto* m = rig::kin::find (to.getTrailingIntValue())) return m->kinName(); return {}; } return to.fromFirstOccurrenceOf (":", false, false); }
juce::String MatchButton::target() const
{
    const auto to = ed.proc.matchWhat; if (to.startsWith ("open:") && rig::kin::find (to.getTrailingIntValue()) != nullptr) return to; if (to.startsWith ("kept:") && rig::kin::kept().contains (to.substring (5))) return to;
    juce::String one; int n = 0; for (auto* m : rig::kin::all()) if (m != &ed.proc && ! m->kinPlaysOnly()) { ++n; one = "open:" + juce::String (m->kinId); } return n == 1 ? one : juce::String();
}
void MatchButton::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat(), main = r.withTrimmedRight (22), end = r.withLeft (r.getRight() - 22); const auto m = getMouseXYRelative().toFloat(); card (g, r, 7, chip); juce::Graphics::ScopedSaveState ss (g); juce::Path p; p.addRoundedRectangle (r, 7); g.reduceClipRegion (p);
    if (isMouseOver() && end.contains (m)) { g.setColour (chipOn); g.fillRect (end); } if (isMouseOver() && main.contains (m)) { g.setColour (chipOn); g.fillRect (main); if (target().isNotEmpty()) { g.setColour (wave.interpolatedWith (col::warn, Dice::amountAt (main, m.x)).withAlpha (0.55f)); g.fillRect (main.withWidth (m.x)); } }
    label (g, "Match", main.withTrimmedLeft (3), 12, true, col::text, juce::Justification::centred); const auto c = end.getCentre(); juce::Path q; q.startNewSubPath (c.x - 5, c.y - 2); q.lineTo (c.x - 1, c.y + 2.5f); q.lineTo (c.x + 3, c.y - 2); g.setColour (soft); g.strokePath (q, juce::PathStrokeType (1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}
void MatchButton::mouseDown (const juce::MouseEvent& e) { const float w = (float) getWidth() - 22, a = Dice::amountAt ({ 0, 0, w, 10 }, e.position.x); if (e.position.x > w || e.mods.isPopupMenu()) { menu (0.35f); return; } if (const auto t = target(); t.isNotEmpty()) go (t, a); else menu (a); }
void MatchButton::go (const juce::String& to, float a)
{
    ed.proc.matchWhat = to; juce::ValueTree s; if (to.startsWith ("open:")) { if (auto* m = rig::kin::find (to.getTrailingIntValue())) s = m->kinSound(); } else s = rig::kin::ofKept (to.substring (5)); const auto n = matchName (to);
    juce::MessageManager::callAsync ([e = juce::Component::SafePointer<KitsmithEditor> (&ed), s, n, a] { if (e == nullptr) return; e->say (e->proc.matchTo (s, n, a) ? "Made from " + rig::kin::plainName (n) : juce::String ("Nothing here can take it: Match works on modelled layers that aren't locked")); e->rebuild(); });
}
void MatchButton::menu (float a)
{
    juce::PopupMenu m; juce::Component::SafePointer<MatchButton> s (this); const auto now = target(); m.addItem ("Whole song: a family of sounds...", [s] { if (s != nullptr) s->ed.showFamily (true); }); m.addSectionHeader ("Make a kit that belongs with"); bool any = false;
    for (auto* o : rig::kin::all()) if (o != &ed.proc && ! o->kinPlaysOnly()) { any = true; const auto t = "open:" + juce::String (o->kinId); m.addItem (o->kinName(), true, t == now, [s, t, a] { if (s != nullptr) s->go (t, a); }); } if (! any) m.addItem ("(no other Synsmith, Kitsmith or Rigsmith is open)", false, false, [] {});
    if (const auto k = rig::kin::kept(); ! k.isEmpty()) { m.addSeparator(); for (auto& n : k) m.addItem (n, true, "kept:" + n == now, [s, n, a] { if (s != nullptr) s->go ("kept:" + n, a); }); }
    m.addSeparator(); m.addItem ("Keep this kit, to match later", [s] { if (s != nullptr) { auto& p = s->ed.proc; s->ed.say (rig::kin::keep (p.kinSound(), p.kitName) ? "Kept " + p.kitName : juce::String ("Nothing to keep")); } }); m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (220));
}
juce::String MatchButton::getTooltip()
{
    if (getMouseXYRelative().x > getWidth() - 22) return "What to match"; const auto t = target(); return "Make a kit that belongs with " + (t.isEmpty() ? juce::String ("another sound") : matchName (t)) + ". " + (ed.proc.browserFilter.isEmpty() ? "It keeps this kit's shape: choose a kind in Browse first for something new." : "Its kind is what you chose in Browse. Left for close to it, right for a distant cousin.");
}

//==============================================================================
Picker::Picker (juce::String t, juce::String h, std::vector<Item> i, std::function<void()> c) : title (std::move (t)), hint (std::move (h)), items (std::move (i)), onClose (std::move (c))
{
    juce::StringArray g; for (auto& x : items) g.addIfNotAlreadyThere (x.group);
    auto add = [this] (const juce::String& name, const juce::String& what) { auto* p = groups.add (new Press (name)); p->onClick = [this, what] { group = what; refill(); }; addAndMakeVisible (p); };
    add ("All", {}); for (auto& x : g) add (x, x);
    shut.onClick = [this] { onClose(); }; addAndMakeVisible (shut);
    search.setTextToShowWhenEmpty ("Search", soft); search.setFont (Fonts::ui (13)); search.setIndents (10, 7); search.setColour (juce::TextEditor::backgroundColourId, well); search.setColour (juce::TextEditor::outlineColourId, col::line2); search.onTextChange = [this] { refill(); }; search.onEscapeKey = [this] { onClose(); }; addAndMakeVisible (search);
    view.setViewedComponent (&grid, false); view.setScrollBarsShown (true, false); view.setScrollBarThickness (8); addAndMakeVisible (view); refill();
}
void Picker::refill()
{
    shown.clear(); const auto q = search.getText().trim();
    for (int i = 0; i < (int) items.size(); ++i) if ((group.isEmpty() || items[(size_t) i].group == group) && (q.isEmpty() || (items[(size_t) i].name + " " + items[(size_t) i].about + " " + items[(size_t) i].group).containsIgnoreCase (q))) shown.push_back (i);
    for (int i = 0; i < groups.size(); ++i) { groups[i]->on = group == (i == 0 ? juce::String() : groups[i]->text); groups[i]->repaint(); }
    resized(); grid.repaint(); view.setViewPosition (0, 0);
}
void Picker::paint (juce::Graphics& g) { auto r = getLocalBounds().toFloat(); juce::DropShadow (juce::Colours::black.withAlpha (0.6f), 24, {}).drawForRectangle (g, getLocalBounds().reduced (16)); r = r.reduced (16); card (g, r, 12, col::raised); g.setColour (col::line2); g.drawRoundedRectangle (r.reduced (0.5f), 12, 1); label (g, title, { r.getX() + 20, r.getY() + 14, 300, 26 }, 16, true, col::bright); label (g, hint, { r.getX() + 20, r.getY() + 40, r.getWidth() - 300, 18 }, 12, false, soft); }
void Picker::resized()
{
    auto r = getLocalBounds().reduced (16); shut.setBounds (r.getRight() - 82, r.getY() + 14, 66, 30); search.setBounds (r.getRight() - 282, r.getY() + 14, 190, 30);
    int x = r.getX() + 16, y = r.getY() + 68; for (auto* p : groups) { if (x + p->wants() > r.getRight() - 16) { x = r.getX() + 16; y += 33; } p->setBounds (x, y, p->wants(), 28); x += p->wants() + 5; }
    view.setBounds (r.getX() + 16, y + 38, r.getWidth() - 28, r.getBottom() - y - 52); grid.setSize (view.getWidth() - 10, juce::jmax (10, ((int) shown.size() + 4) / 5 * 98));
}
juce::Rectangle<float> Picker::Grid::at (int i) const { const float w = ((float) getWidth() - 32) / 5; return { (float) (i % 5) * (w + 8), (float) (i / 5) * 98.0f, w, 90 }; }
void Picker::Grid::paint (juce::Graphics& g)
{
    for (int i = 0; i < (int) o.shown.size(); ++i)
    {
        const auto r = at (i); if (! r.toNearestInt().intersects (g.getClipBounds())) continue; auto& it = o.items[(size_t) o.shown[(size_t) i]];
        card (g, r, 8, i == hover ? col::card.brighter (0.1f) : col::bg); if (i == hover) { g.setColour (col::line2.brighter (0.3f)); g.drawRoundedRectangle (r.reduced (0.75f), 8, 1.5f); }
        { juce::Graphics::ScopedSaveState ss (g); auto pic = r.withTrimmedBottom (28).reduced (12, 6); g.reduceClipRegion (pic.expanded (6, 3).toNearestInt()); it.draw (g, pic); }
        label (g, it.name, r.withTop (r.getBottom() - 26).reduced (10, 0).withTrimmedBottom (4), 12, true, col::text);
    }
}
int Picker::Grid::hit (juce::Point<float> p) const { for (int i = 0; i < (int) o.shown.size(); ++i) if (at (i).contains (p)) return i; return -1; }
void Picker::Grid::mouseMove (const juce::MouseEvent& e) { const int h = hit (e.position); if (h == hover) return; hover = h; repaint(); if (h >= 0 && o.items[(size_t) o.shown[(size_t) h]].listen) o.items[(size_t) o.shown[(size_t) h]].listen(); }
void Picker::Grid::mouseUp (const juce::MouseEvent& e) { if (const int h = hit (e.position); h >= 0) { auto fn = o.items[(size_t) o.shown[(size_t) h]].choose; auto close = o.onClose; juce::MessageManager::callAsync ([fn, close] { fn(); close(); }); } }

//==============================================================================
juce::Colour colourOf (const kit::Layer& l) { return l.live == nullptr ? sampleCol : l.live->block.isModel() ? model : wave; }
void drawLayer (juce::Graphics& g, juce::Rectangle<float> r, const kit::Layer& l, juce::Colour c, float ringing, double time, bool small)
{
    if (l.live != nullptr && l.live->block.isModel()) { drawObject (g, r, l.live->block.modelSettings(), c, time, ringing, small); return; }
    if (l.live != nullptr)
    {
        const auto* t = l.live->block.wave(); if (t == nullptr) return;
        for (int z = 0; z < 4; ++z) { const float* d = t->frame ((t->frames - 1) * z / 3); juce::Path p; const float dx = r.getWidth() * 0.03f, w = r.getWidth() - 4 * dx, h = r.getHeight() * 0.8f; for (int x = 0; x <= 60; ++x) { const juce::Point<float> q (r.getX() + (float) z * dx + w * (float) x / 60, r.getBottom() - (float) z * r.getHeight() * 0.07f - h * 0.5f - juce::jlimit (-1.1f, 1.1f, d[juce::jmin (2047, x * 2048 / 60)]) * h * 0.42f); if (x == 0) p.startNewSubPath (q); else p.lineTo (q); } g.setColour (c.withAlpha (0.95f - 0.22f * (float) z)); g.strokePath (p, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved)); }
        return;
    }
    if (l.sample == nullptr) { label (g, "Missing", r, 12, false, soft, juce::Justification::centred); return; }
    const auto& t = l.sample->thumb; const int n = (int) t.size(); g.setColour (c.withAlpha (0.9f)); float top = 0.05f; for (float v : t) top = juce::jmax (top, v);
    for (int i = 0; i < n; ++i) { const float h = juce::jmax (1.0f, t[(size_t) (l.reverse ? n - 1 - i : i)] / top * r.getHeight() * 0.94f); g.fillRect (r.getX() + r.getWidth() * (float) i / (float) n, r.getCentreY() - h / 2, juce::jmax (1.0f, r.getWidth() / (float) n - 0.6f), h); }
}
void HitPicture::follow (const kit::Layer& l)
{
    if (l.live == nullptr) return;
    const auto text = l.live->write(); if (text == of) return; of = text;
    const juce::ScopedNoDenormals quick; kit::Live v (text); v.prepare (16000.0); rig::RigBuses b; b.prepare (kit::Live::maxChunk); juce::Random r (2); v.strike ({ 0.85f, 0, 1, 0, 0, 1, false }, r);
    const auto& q = v.block; seconds = juce::jlimit (0.12, 3.0, (q.getBase (L::pAAtk) + q.getBase (L::pADec) * 0.55 + 40.0) * 0.001); top.assign (240, 0.0f);
    const int n = (int) (seconds * 16000); for (int at = 0; at < n; at += 32) { float a[32] {}, c[32] {}; v.render (a, c, 32, b, 120.0); auto& t = top[(size_t) juce::jmin (239, (int) ((juce::int64) at * 240 / n))]; for (int i = 0; i < 32; ++i) t = juce::jmax (t, std::abs (a[i]), std::abs (c[i])); }
    for (int i = 1; i < 240; ++i) if (top[(size_t) i] <= 0) top[(size_t) i] = top[(size_t) i - 1];
}
} // namespace ts::kitui
