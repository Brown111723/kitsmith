#include "UI/RangeStrip.h"
#include "KitsmithEditor.h"

namespace ts::kitui
{
using K = KitsmithProcessor; using L = rig::LayerBlock;
void chainMenu (KitsmithEditor&, juce::Component& under);
namespace
{
const juce::StringArray filterNames { "Off", "Low-pass", "High-pass", "Band-pass" };

/** The pad's layers, one under the other. */
class LayerList : public juce::Component, public juce::TooltipClient
{
public:
    explicit LayerList (KitsmithEditor& e) : ed (e) {} KitsmithEditor& ed;
    juce::Rectangle<float> row (int i) const { return { 0, (float) i * 64, (float) getWidth(), 58 }; }
    juce::Rectangle<float> tool (int i, int k) const { const auto r = row (i); return { r.getRight() - 94 + (float) k * 22, r.getBottom() - 25, 20, 20 }; }      // dice, lock, mute, solo
    void paint (juce::Graphics& g) override
    {
        const auto ls = ed.proc.getLayers (ed.selected); const auto m = getMouseXYRelative().toFloat();
        for (int i = 0; i < (int) ls.size(); ++i)
        {
            const auto& l = ls[(size_t) i]; const auto r = row (i); const auto c = l.muted ? col::dim : colourOf (l); const bool on = i == ed.layer; card (g, r, 8, on ? juce::Colour (0xff20262E) : col::raised); if (on) { g.setColour (c); g.drawRoundedRectangle (r.reduced (0.75f), 8, 1.5f); }
            const juce::Rectangle<float> pic (r.getX() + 8, r.getY() + 8, 58, 42); card (g, pic, 6, well); { juce::Graphics::ScopedSaveState ss (g); g.reduceClipRegion (pic.toNearestInt()); drawLayer (g, pic.reduced (6, 5), l, c, ed.flash[(size_t) ed.selected], 0.17, true); }
            label (g, l.name(), { r.getX() + 76, r.getY() + 7, r.getWidth() - 84, 18 }, 12, true, on ? col::bright : col::text); label (g, l.live == nullptr ? "Sample" : l.live->block.isModel() ? "Model" : "Wave", { r.getX() + 76, r.getY() + 32, 70, 16 }, 11, true, c);
            for (int k = 0; k < 4; ++k) { const auto t = tool (i, k); const bool h = isMouseOver() && t.contains (m); if (k == 0) Dice::draw (g, t, h ? m.x : -1.0f, l.locked); else if (k == 1) { if (h) card (g, t, 5, chipOn); icons::drawLock (g, t.withSizeKeepingCentre (12, 12), l.locked ? col::warn : soft, l.locked); } else { const bool lit = k == 2 ? l.muted : l.solo; card (g, t, 5, lit ? (k == 2 ? juce::Colour (0xffE06C6C) : col::warn) : h ? chipOn : chip); label (g, k == 2 ? "M" : "S", t, 11, true, lit ? juce::Colour (0xff14161A) : soft, juce::Justification::centred); } }
        }
        if (ls.empty()) label (g, "Nothing on this pad yet", { 0, 10, (float) getWidth(), 30 }, 13, false, soft, juce::Justification::centred);
    }
    int at (juce::Point<float> p) const { const int n = (int) ed.proc.getLayers (ed.selected).size(); for (int i = 0; i < n; ++i) if (row (i).contains (p)) return i; return -1; }
    void mouseMove (const juce::MouseEvent&) override { repaint(); } void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const int i = at (e.position); if (i < 0) return; const auto l = ed.proc.getLayers (ed.selected)[(size_t) i]; const int pad = ed.selected; juce::Component::SafePointer<KitsmithEditor> s (&ed);
        for (int k = 0; k < 4; ++k) if (tool (i, k).contains (e.position))
        {
            const float a = Dice::amountAt (tool (i, 0), e.position.x);
            juce::MessageManager::callAsync ([s, i, k, l, pad, a] { if (s == nullptr) return; if (k == 0) { if (l.locked) return; s->layer = i; s->proc.rollLayer (pad, i, a); s->rebuild(); s->hit (pad, 0.85f); } else { s->proc.checkpoint(); s->proc.setLayerFlags (pad, i, k == 1 ? ! l.locked : l.locked, k == 2 ? ! l.muted : l.muted, k == 3 ? ! l.solo : l.solo); s->rebuild(); } }); return;
        }
        if (e.mods.isPopupMenu()) { juce::PopupMenu m; m.addItem ("Take it off the pad", [s, pad, i] { if (s != nullptr) { s->proc.checkpoint(); s->proc.removeLayer (pad, i); s->rebuild(); } }); m.addItem ("Duplicate", [s, pad, l] { if (s != nullptr) { s->proc.checkpoint(); s->proc.setSamples (pad, { l.current() }, false); s->layer = (int) s->proc.getLayers (pad).size() - 1; s->proc.setLayer (pad, s->layer, l); s->rebuild(); } }); m.showMenuAsync (juce::PopupMenu::Options().withMousePosition()); }
        juce::MessageManager::callAsync ([s, i] { if (s != nullptr) s->selectLayer (i); });
    }
    juce::String getTooltip() override { const auto p = getMouseXYRelative().toFloat(); const int i = at (p); if (i < 0) return {}; if (tool (i, 0).contains (p)) return "Roll this layer: " + Dice::wordFor (Dice::amountAt (tool (i, 0), p.x)); return tool (i, 1).contains (p) ? "Lock: the dice leave this layer alone" : tool (i, 2).contains (p) ? "Mute" : tool (i, 3).contains (p) ? "Solo" : "Click to work on it, right-click to take it off or duplicate it"; }
};

/** What the selected layer is, and one hit of it. */
class Portrait : public juce::Component, public juce::TooltipClient
{
public:
    explicit Portrait (KitsmithEditor& e) : ed (e) {} KitsmithEditor& ed; HitPicture hit; juce::uint32 looked = 0;
    void paint (juce::Graphics& g) override
    {
        const auto ls = ed.proc.getLayers (ed.selected); if (ed.layer >= (int) ls.size()) return; const auto& l = ls[(size_t) ed.layer]; const auto c = colourOf (l); auto r = getLocalBounds().toFloat(); const float f = ed.flash[(size_t) ed.selected];
        if (l.live == nullptr) { card (g, r, 8, well); drawLayer (g, r.reduced (14, 12), l, c, 0, 0, false); if (l.start > 0) { const float x = r.getX() + 14 + (r.getWidth() - 28) * l.start; g.setColour (well.withAlpha (0.75f)); g.fillRect (r.getX() + 14, r.getY() + 6, x - r.getX() - 14, r.getHeight() - 12); g.setColour (col::bright); g.fillRect (x, r.getY() + 8, 1.5f, r.getHeight() - 16); } return; }
        auto a = r.removeFromLeft (r.getWidth() * 0.46f); r.removeFromLeft (8); card (g, a, 8, well); card (g, r, 8, well);
        { juce::Graphics::ScopedSaveState ss (g); g.reduceClipRegion (a.toNearestInt()); drawLayer (g, a.reduced (26, 20), l, c, f, juce::Time::getMillisecondCounterHiRes() * 0.001, false); }
        if (const auto now = juce::Time::getMillisecondCounter(); now - looked > 120) { looked = now; hit.follow (l); }
        const auto w = r.reduced (12, 12); float top = 0.05f; for (float v : hit.top) top = juce::jmax (top, v); juce::Path p; const int n = (int) hit.top.size(); for (int i = 0; i < n; ++i) { const float y = hit.top[(size_t) i] / top * w.getHeight() * 0.48f, x = w.getX() + w.getWidth() * (float) i / (float) n; if (i == 0) p.startNewSubPath (x, w.getCentreY() - y); else p.lineTo (x, w.getCentreY() - y); } for (int i = n; --i >= 0;) p.lineTo (w.getX() + w.getWidth() * (float) i / (float) n, w.getCentreY() + hit.top[(size_t) i] / top * w.getHeight() * 0.48f); p.closeSubPath();
        g.setColour (c.withAlpha (0.55f + 0.4f * f)); g.fillPath (p); label (g, hit.seconds < 1 ? juce::String (juce::roundToInt (hit.seconds * 1000)) + " ms" : juce::String (hit.seconds, 1) + " s", w.withTop (w.getBottom() - 14), 11, false, soft, juce::Justification::centredRight);
    }
    void mouseDown (const juce::MouseEvent& e) override { ed.hit (ed.selected, juce::jlimit (0.15f, 1.0f, 1.05f - e.position.y / (float) getHeight())); }
    juce::String getTooltip() override { return "Click to hit it: high is hard, low is soft"; }
};

class PadPage : public Page
{
public:
    explicit PadPage (KitsmithEditor& e) : Page (e), list (e), portrait (e)
    {
        view.setViewedComponent (&list, false); view.setScrollBarsShown (true, false); view.setScrollBarThickness (6); addAndMakeVisible (view); addAndMakeVisible (portrait);
        for (auto* p : { &add, &what, &drum, &type, &dirt, &ftype, &choke, &out, &gate, &reverse }) addChildComponent (*p); for (auto* p : { &add, &drum, &ftype, &choke, &out, &gate }) p->setVisible (true);
        add.onClick = [this] { ed.addLayerMenu (add); }; drum.onClick = [this] { ed.pickDrum (ed.selected); }; drum.setTooltip ("Puts a ready-made modelled drum on this pad"); what.onClick = [this] { if (auto* l = live()) { if (l->block.isModel()) ed.pickObject(); else ed.pickWave(); } }; addChildComponent (kind);
        kind.get = [this] { auto* l = live(); return l != nullptr && l->block.isModel() ? 0 : 1; }; kind.set = [this] (int i) { if (auto* l = live()) { ed.proc.checkpoint(); l->block.set (L::pSource, i == 0 ? 1.0f : 0.0f); l->block.touched(); ed.touched(); ed.rebuild(); ed.hit (ed.selected, 0.85f); } }; kind.even = true;
        mode.get = [this] { return ed.proc.getLayerMode (ed.selected); }; mode.set = [this] (int i) { ed.proc.checkpoint(); ed.proc.setLayerMode (ed.selected, i); ed.rebuild(); }; mode.even = true; mode.setTooltip ("How the layers play: all at once, one after another, any one of them, or each a band of the sound"); addAndMakeVisible (mode);
        type.onClick = [this] { menuFor (L::pFType, type); }; dirt.onClick = [this] { menuFor (L::pDirt, dirt); };
        ftype.onClick = [this] { param (K::pFilter, ftype); }; choke.onClick = [this] { param (K::pChoke, choke); }; choke.setTooltip ("Pads in the same choke group cut each other off, as an open hat is by a shut one"); out.onClick = [this] { param (K::pOut, out); }; out.setTooltip ("Which of the mixer's channels this pad goes to");
        gate.setTooltip ("On: it sounds only while the key is down"); gate.lit = wave; gate.onClick = [this] { ed.proc.checkpoint(); auto& p = ed.proc.getPad (ed.selected); p.setValue (K::pGate, p.value (K::pGate) > 0.5f ? 0.0f : 1.0f); ed.touched(); build(); };
        reverse.lit = wave; reverse.setTooltip ("Plays it backwards"); reverse.onClick = [this] { auto l = ed.proc.getLayers (ed.selected)[(size_t) ed.layer]; ed.proc.checkpoint(); l.reverse = ! l.reverse; ed.proc.setLayer (ed.selected, ed.layer, l); ed.rebuild(); ed.hit (ed.selected, 0.85f); };
        padDice.roll = [this] (float a) { ed.proc.rollPad (ed.selected, a); ed.rebuild(); ed.hit (ed.selected, 0.85f); }; padDice.locked = [this] { return ed.proc.isLocked (ed.selected); }; padDice.lock = [this] { ed.proc.setLocked (ed.selected, ! ed.proc.isLocked (ed.selected)); }; addAndMakeVisible (padDice);
        layerDice.roll = [this] (float a) { ed.proc.rollLayer (ed.selected, ed.layer, a); ed.rebuild(); ed.hit (ed.selected, 0.85f); }; layerDice.locked = [this] { const auto l = ed.proc.getLayers (ed.selected); return ed.layer < (int) l.size() && l[(size_t) ed.layer].locked; };
        layerDice.lock = [this] { const auto l = ed.proc.getLayers (ed.selected); if (ed.layer < (int) l.size()) { const auto& q = l[(size_t) ed.layer]; ed.proc.setLayerFlags (ed.selected, ed.layer, ! q.locked, q.muted, q.solo); } }; addAndMakeVisible (layerDice);
        shapeLock.lit = col::warn; shapeLock.setTooltip ("Keeps every dice off this card's knobs"); shapeLock.onClick = [this] { ed.proc.setSectionLocked (ed.selected, K::SecSound, ! ed.proc.isSectionLocked (ed.selected, K::SecSound)); build(); }; addAndMakeVisible (shapeLock);
    }
    kit::Live* live() { return ed.proc.liveLayer (ed.selected, ed.layer); }
    void menuFor (int p, Press& under) { auto* l = live(); if (l == nullptr) return; juce::PopupMenu m; const auto& c = l->block.getSpecs()[(size_t) p].choices; juce::Component::SafePointer<PadPage> s (this); for (int i = 0; i < c.size(); ++i) m.addItem (c[i], true, l->block.getChoice (p) == i, [s, p, i] { if (s != nullptr) if (auto* q = s->live()) { s->ed.proc.checkpoint(); q->block.set (p, (float) i); q->block.touched(); s->ed.touched(); s->build(); s->ed.hit (s->ed.selected, 0.85f); } }); m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&under)); }
    void param (int p, Press& under) { auto* q = dynamic_cast<juce::AudioParameterChoice*> (ed.proc.getPad (ed.selected).params[(size_t) p]); juce::PopupMenu m; juce::Component::SafePointer<PadPage> s (this); for (int i = 0; i < q->choices.size(); ++i) m.addItem (q->choices[i], true, q->getIndex() == i, [s, p, i] { if (s != nullptr) { s->ed.proc.checkpoint(); s->ed.proc.getPad (s->ed.selected).setValue (p, (float) i); s->ed.touched(); s->build(); } }); m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&under)); }
    /** A sample layer's own number (its layer is put back changed). */
    Val sampleVal (const char* name, float kit::Layer::* f, float lo, float hi, float def, std::function<juce::String (float)> text, float semis = 0)
    {
        const int pad = ed.selected, n = ed.layer; auto& proc = ed.proc; auto get = [&proc, pad, n, f] { const auto l = proc.getLayers (pad); return n < (int) l.size() ? l[(size_t) n].*f : 0.0f; };
        Val v; v.name = name; v.p = [=] { return (get() - lo) / (hi - lo); }; v.setP = [=, &proc] (float x) { auto l = proc.getLayers (pad); if (n >= (int) l.size()) return; auto q = l[(size_t) n]; q.*f = lo + (hi - lo) * juce::jlimit (0.0f, 1.0f, x); proc.setLayer (pad, n, q); }; v.text = [=] { return text (get()); }; v.type = [=] (juce::String t) { v.setP ((t.getFloatValue() - lo) / (hi - lo)); }; v.def = (def - lo) / (hi - lo); v.two = lo < 0 && hi == -lo; v.semis = semis; return v;
    }
    Val velVal (bool top)
    {
        const int pad = ed.selected, n = ed.layer; auto& proc = ed.proc; auto get = [&proc, pad, n, top] { const auto l = proc.getLayers (pad); return n < (int) l.size() ? (top ? l[(size_t) n].velHi : l[(size_t) n].velLo) : 1; };
        Val v; v.name = top ? "To" : "From"; v.tip = "How hard a hit must be for this layer to play"; v.p = [=] { return (float) (get() - 1) / 126.0f; }; v.setP = [=, &proc] (float x) { auto l = proc.getLayers (pad); if (n >= (int) l.size()) return; auto q = l[(size_t) n]; const int y = 1 + juce::roundToInt (126 * juce::jlimit (0.0f, 1.0f, x)); if (top) q.velHi = juce::jmax (q.velLo, y); else q.velLo = juce::jmin (q.velHi, y); proc.setLayer (pad, n, q); }; v.text = [=] { return juce::String (get()); }; v.type = [=] (juce::String t) { v.setP ((t.getFloatValue() - 1) / 126); }; v.def = top ? 1.0f : 0.0f; return v;
    }
    Val crossVal (bool high) { const int pad = ed.selected; auto& proc = ed.proc; juce::NormalisableRange<float> r (high ? 400.0f : 30.0f, high ? 16000.0f : 4000.0f); r.setSkewForCentre (high ? 2500.0f : 250.0f); Val v; v.name = high ? "Mid | high" : "Low | mid"; v.p = [=, &proc] { const auto x = proc.getCrossovers (pad); return r.convertTo0to1 (juce::jlimit (r.start, r.end, high ? x.second : x.first)); }; v.setP = [=, &proc] (float p) { auto x = proc.getCrossovers (pad); (high ? x.second : x.first) = r.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, p)); proc.setCrossovers (pad, x.first, x.second); }; v.text = [=, &proc] { const auto x = proc.getCrossovers (pad); return juce::String (juce::roundToInt (high ? x.second : x.first)) + " Hz"; }; v.type = [=] (juce::String t) { v.setP (r.convertTo0to1 (juce::jlimit (r.start, r.end, t.getFloatValue()))); }; v.def = r.convertTo0to1 (high ? 2500.0f : 180.0f); return v; }
    void build() override
    {
        turns.clear(); rows.clear(); const auto ls = ed.proc.getLayers (ed.selected); auto& pd = ed.proc.getPad (ed.selected); const bool any = ed.layer < (int) ls.size(); const auto l = any ? ls[(size_t) ed.layer].live : nullptr; const auto c = any ? colourOf (ls[(size_t) ed.layer]) : wave; const auto pc = ed.padColour (ed.selected);
        auto put = [&] (Val v, juce::Colour q, juce::Rectangle<int> at, bool cell = false, float size = 44) { auto* t = turns.add (new Turn (ed, std::move (v), q, size)); t->cell = cell; addAndMakeVisible (t); t->setBounds (at); };
        const int x0 = 404, w = 66; int y = 262;
        for (auto* p : { &what, &type, &dirt, &reverse }) p->setVisible (false); kind.setVisible (l != nullptr); layerDice.setVisible (any); portrait.setVisible (any);
        if (l != nullptr)
        {
            auto knob = [&] (int p, const char* n, int k) { put (valFor (ed.proc, l, p, n), c, { x0 + k * w, y, w, 78 }); };
            rows.push_back ({ "What it is", y }); if (l->block.isModel()) { int k = 0; for (auto& [p, n] : { std::pair { (int) L::pMorph, "Family" }, { (int) L::pSize, "Size" }, { (int) L::pMat, "Material" }, { (int) L::pStiff, "Stiffness" }, { (int) L::pRing, "Ring" }, { (int) L::pBody, "Body" }, { (int) L::pRough, "Rough" }, { (int) L::pChaos, "Chaos" } }) knob (p, n, k++); }
            else { int k = 0; for (auto& [p, n] : { std::pair { (int) L::pPos, "Position" }, { (int) L::pBendW, "Bend" }, { (int) L::pFold, "Fold" }, { (int) L::pHarm, "Harmonics" }, { (int) L::pUni, "Unison" }, { (int) L::pDet, "Detune" }, { (int) L::pSpread, "Spread" }, { (int) L::pNoise, "Noise" } }) knob (p, n, k++); }
            y += 92; rows.push_back ({ "The hit", y }); { const std::pair<int, const char*> es[] { { L::pAAtk, "A" }, { L::pADec, "D" }, { L::pASus, "S" }, { L::pARel, "R" } }; for (int k = 0; k < 4; ++k) put (valFor (ed.proc, l, es[k].first, es[k].second), c, { x0 + (k % 2) * 132 + 4, y + 4 + (k / 2) * 36, 126, 30 }, true); knob (L::pPunch, "Punch", 4); if (l->block.isModel()) { knob (L::pForce, "Force", 5); knob (L::pPlace, "Place", 6); } else knob (L::pWidth, "Width", 5); knob (L::pVLevel, "Level", 7); }
            y += 92; rows.push_back ({ "Pitch", y }); knob (L::pTune, "Tune", 0); put (valFor (l, &kit::Live::drop, "Drop", -36, 48, 0, "st", 0, "It starts this much higher and falls to its pitch as it is hit"), c, { x0 + w, y, w, 78 }); put (valFor (l, &kit::Live::dropTime, "Drop time", 3, 4000, 90, "ms", 60, "How long the fall takes"), c, { x0 + 2 * w, y, w, 78 });
            put (valFor (l, &kit::Live::hits, "Hits", 1, 8, 0, "x", 1, "How many close together: a clap, a flam, a crowd"), c, { x0 + 4 * w, y, w, 78 }); put (valFor (l, &kit::Live::gap, "Gap", 3, 120, 20, "ms", 12, "The time between them"), c, { x0 + 5 * w, y, w, 78 }); knob (L::pPan, "Pan", 7);
            y += 92; rows.push_back ({ "Filter", y }); knob (L::pFCut, "Cutoff", 2); knob (L::pFRes, "Resonance", 3); knob (L::pFEnv, "Envelope", 4); knob (L::pFDrive, "Dirt", 5); 
            type.text = l->block.getSpecs()[(size_t) L::pFType].choices[l->block.getChoice (L::pFType)]; dirt.text = l->block.getSpecs()[(size_t) L::pDirt].choices[l->block.getChoice (L::pDirt)]; type.setVisible (true); dirt.setVisible (true); type.setBounds (x0 + 6, y + 18, 118, 32); dirt.setBounds (x0 + 6 * w + 6, y + 18, 118, 32);
            what.setVisible (true); what.text = ls[(size_t) ed.layer].name(); what.repaint();
            y += 88; rows.push_back ({ "Range", y }); put (valFor (ed.proc, l, L::pLow, "Nothing below"), c, { x0 + 4, y, 170, 30 }, true); put (valFor (ed.proc, l, L::pHigh, "Nothing above"), c, { x0 + 180, y, 170, 30 }, true); put (velVal (false), c, { x0 + 362, y, 78, 30 }, true); put (velVal (true), c, { x0 + 446, y, 78, 30 }, true);
        }
        else if (any)
        {
            auto db = [] (float x) { return (x > 0.05f ? "+" : "") + juce::String (x, 1) + " dB"; }; rows.push_back ({ "The sample", y }); reverse.setVisible (true); reverse.on = ls[(size_t) ed.layer].reverse;
            put (sampleVal ("Level", &kit::Layer::gainDb, -36, 12, 0, db), c, { x0, y, w, 78 }); put (sampleVal ("Tune", &kit::Layer::tune, -24, 24, 0, [] (float x) { return (x > 0 ? "+" : "") + juce::String (x, std::abs (x - std::round (x)) < 0.05f ? 0 : 1) + " st"; }, 48), c, { x0 + w, y, w, 78 }); put (sampleVal ("Pan", &kit::Layer::pan, -1, 1, 0, [] (float x) { return std::abs (x) < 0.01f ? juce::String ("Centre") : juce::String (juce::roundToInt (std::abs (x) * 100)) + (x < 0 ? " L" : " R"); }), c, { x0 + 2 * w, y, w, 78 }); put (sampleVal ("Start", &kit::Layer::start, 0, 0.95f, 0, [] (float x) { return juce::String (juce::roundToInt (x * 100)) + "%"; }), c, { x0 + 3 * w, y, w, 78 }); reverse.setBounds (x0 + 4 * w + 10, y + 16, 100, 32); put (velVal (false), c, { x0 + 6 * w + 4, y + 2, 118, 30 }, true); put (velVal (true), c, { x0 + 6 * w + 4, y + 36, 118, 30 }, true);
            y += 100; rows.push_back ({ "Its envelope", y }); const std::pair<int, const char*> es[] { { K::pAttack, "Attack" }, { K::pHold, "Hold" }, { K::pDec, "Decay" }, { K::pSus, "Sustain" }, { K::pRel, "Release" } }; for (int k = 0; k < 5; ++k) put (valFor (pd.params[(size_t) es[k].first], es[k].second, "For every sample on this pad"), c, { x0 + k * w, y, w, 78 });
        }
        // the pad
        const std::tuple<int, const char*, const char*> ps[] { { K::pVol, "Volume", "" }, { K::pPan, "Pan", "" }, { K::pTune, "Tune", "The whole pad up or down" }, { K::pDecay, "Length", "All of it, or the front of it" }, { K::pDrive, "Drive", "Past halfway it breaks" }, { K::pVelSens, "Velocity", "How much harder hits are louder" }, { K::pLow, "Low", "" }, { K::pMid, "Mid", "" }, { K::pMidHz, "Mid at", "" }, { K::pHigh, "High", "" }, { K::pCutoff, "Cutoff", "" }, { K::pReso, "Resonance", "" } };
        for (int k = 0; k < 12; ++k) { const int col = k < 6 ? k % 3 : k < 10 ? (k - 6) : k - 10 + 2, row = k < 3 ? 0 : k < 6 ? 1 : k < 10 ? 2 : 3; const int ww = k < 6 ? 98 : 74; put (valFor (pd.params[(size_t) std::get<0> (ps[k])], std::get<1> (ps[k]), std::get<2> (ps[k])), pc, { 962 + col * ww + (k >= 6 ? 0 : 0), 68 + row * 104 + (row > 1 ? 18 : 0), ww, 84 }, false, k < 6 ? 52.0f : 42.0f); }
        ftype.text = filterNames[juce::roundToInt (pd.value (K::pFilter))]; choke.text = "Choke: " + pd.params[K::pChoke]->getCurrentValueAsText(); out.text = "To: " + pd.params[K::pOut]->getCurrentValueAsText(); gate.on = pd.value (K::pGate) > 0.5f; shapeLock.on = ed.proc.isSectionLocked (ed.selected, K::SecSound); for (auto* p : { &ftype, &choke, &out, &gate, &shapeLock }) p->repaint();
        const bool bands = ed.proc.getLayerMode (ed.selected) == K::Bands; if (bands) { put (crossVal (false), pc, { 28, 632, 130, 30 }, true); put (crossVal (true), pc, { 164, 632, 130, 30 }, true); }
        list.setSize (264, juce::jmax (40, (int) ls.size() * 64)); mode.repaint(); resized(); repaint();
    }
    void tick() override { portrait.repaint(); list.repaint(); }
    void paint (juce::Graphics& g) override
    {
        card (g, { 14, 12, 292, 702 }); card (g, { 320, 12, 620, 702 }); card (g, { 954, 12, 312, 702 }); label (g, ed.proc.getPad (ed.selected).name, { 30, 22, 180, 28 }, 15, true, col::bright); label (g, "The whole pad", { 974, 22, 160, 28 }, 14, true, col::bright);
        for (auto& [t, y] : rows) { g.setColour (soft); g.setFont (Fonts::ui (11, true)); g.drawFittedText (t, { 334, y + 14, 64, 30 }, juce::Justification::centredLeft, 2); }
        label (g, "Layers play", { 30, 562, 200, 18 }, 12, false, soft); label (g, "Equaliser", { 974, 278, 120, 16 }, 11, true, soft); label (g, "Filter", { 974, 390, 120, 16 }, 11, true, soft);
        if (! kind.isVisible() && portrait.isVisible()) label (g, ed.proc.getLayers (ed.selected)[(size_t) ed.layer].name(), { 336, 22, 400, 28 }, 14, true, col::bright); if (! portrait.isVisible()) label (g, "Add a layer, choose a modelled drum, or drop a sample on the pad", { 320, 300, 620, 40 }, 14, false, soft, juce::Justification::centred);
    }
    void resized() override
    {
        padDice.setBounds (236, 20, 58, 30); view.setBounds (28, 60, 272, 440); add.setBounds (28, 512, 128, 34); drum.setBounds (164, 512, 130, 34); mode.setBounds (28, 584, 266, 34);
        kind.setBounds (334, 21, 150, 32); what.setBounds (494, 21, 220, 32); layerDice.setBounds (866, 21, 60, 32); portrait.setBounds (334, 64, 592, 186);
        shapeLock.setBounds (1160, 21, 92, 30); ftype.setBounds (974, 424, 130, 32); choke.setBounds (974, 520, 132, 32); out.setBounds (1112, 520, 140, 32); gate.setBounds (974, 562, 132, 32);
    }
private:
    LayerList list; juce::Viewport view; Portrait portrait; juce::OwnedArray<Turn> turns; std::vector<std::pair<juce::String, int>> rows; Dice padDice { "this pad" }, layerDice { "this layer" }; Choose kind { { "Object", "Wave" }, wave }, mode { { "All", "In turn", "Random", "Bands" }, wave };
    Press add { "Add a layer", true }, what { "", true }, drum { "Modelled drums" }, type { "", true }, dirt { "", true }, ftype { "", true }, choke { "", true }, out { "", true }, gate { "While held" }, reverse { "Reverse" }, shapeLock { "Keep these" };
};

//==============================================================================
class Slot : public juce::Component
{
public:
    Slot (KitsmithEditor& e, bool m, int s) : ed (e), master (m), slot (s)
    {
        type.onClick = [this] { menu(); }; addAndMakeVisible (type); light.setTooltip ("On or off"); light.lit = m ? KitsmithEditor::accent() : wave; light.onClick = [this] { auto& x = set(); ed.proc.checkpoint(); x.on = ! x.on.load(); ed.touched(); light.on = x.on.load(); light.setText (light.on ? "On" : "Off"); repaint(); }; addAndMakeVisible (light);
        dice.roll = [this] (float a) { ed.proc.rollFx (pad(), slot, a); ed.rebuild(); ed.hit (ed.selected, 0.85f); }; dice.locked = [this] { return set().locked; }; dice.lock = [this] { set().locked = ! set().locked; ed.touched(); }; addAndMakeVisible (dice);
    }
    int pad() const { return master ? -1 : ed.selected; } kit::FxSettings& set() { return master ? ed.proc.masterFx (slot) : ed.proc.padFx (ed.selected, slot); }
    void build() { turns.clear(); const auto t = (kit::Fx::Type) set().type.load(); type.text = t == kit::Fx::Off ? juce::String ("Choose an effect") : kit::Fx::typeNames()[(int) t]; const bool any = t != kit::Fx::Off; light.setVisible (any); light.on = set().on.load(); light.text = light.on ? "On" : "Off"; if (any) for (int k = 0; k < 5; ++k) addAndMakeVisible (turns.add (new Turn (ed, valFx (ed.proc, pad(), slot, k == 4 ? -1 : k), master ? KitsmithEditor::accent() : wave, 42))); range.reset(); if (any) { auto& f = set(); range = std::make_unique<rig::RangeStrip> (rig::RangeStrip::Of { f.rangeOn, f.rangeLo, f.rangeHi, f.rangePart, f.rangeOnly }, master ? KitsmithEditor::accent() : wave); range->begin = [this] { ed.proc.checkpoint(); }; range->edited = [this] { ed.touched(); }; addAndMakeVisible (*range); } resized(); repaint(); }
    void menu() { juce::PopupMenu m; const auto cur = set().type.load(); juce::Component::SafePointer<Slot> s (this); for (int i = 0; i < kit::Fx::numTypes; ++i) { m.addItem (i == 0 ? juce::String ("Nothing") : kit::Fx::typeNames()[i], true, cur == i, [s, i] { if (s != nullptr) { s->ed.proc.checkpoint(); s->ed.proc.setFxType (s->pad(), s->slot, (kit::Fx::Type) i); s->ed.rebuild(); s->ed.hit (s->ed.selected, 0.85f); } }); if (i == 0) m.addSeparator(); } m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&type)); }
    void paint (juce::Graphics& g) override { card (g, getLocalBounds().toFloat(), 9, col::raised); label (g, juce::String (slot + 1), { 12, 12, 16, 30 }, 13, true, soft); if (set().type.load() == kit::Fx::Off) label (g, "Empty", { 0, 60, (float) getWidth(), (float) getHeight() - 70 }, 13, false, col::dim, juce::Justification::centred); }
    void resized() override { const int w = getWidth(); type.setBounds (30, 11, juce::jmin (160, w - 160), 32); light.setBounds (type.getRight() + 6, 11, 40, 32); dice.setBounds (w - 66, 11, 56, 32); const int n = 3, cw = (w - 20) / n; for (int k = 0; k < turns.size(); ++k) turns[k]->setBounds (10 + (k % n) * cw + (k >= n ? cw / 2 : 0), 46 + (k / n) * 78, cw, 75); if (range != nullptr) range->setBounds (10, getHeight() - 40, w - 20, 32); }
private:
    KitsmithEditor& ed; bool master; int slot; Press type { "", true }, light { "On" }; Dice dice { "this effect" }; juce::OwnedArray<Turn> turns; std::unique_ptr<rig::RangeStrip> range;
};
/** Every pad's effects at once, each under its pad: click one to work on it, drag it to another pad to put a copy there. */
class AllFx : public juce::Component, public juce::TooltipClient
{
public:
    explicit AllFx (KitsmithEditor& e) : ed (e) {} KitsmithEditor& ed; int from = -1, slotFrom = -1; bool dragging = false; juce::Point<float> at;
    juce::Rectangle<float> tile (int pad, int slot) const { return { (float) pad * 78.35f, 2.0f + (float) slot * 33, 74.6f, 30 }; }
    std::pair<int, int> hit (juce::Point<float> p) const { for (int i = 0; i < 16; ++i) for (int k = 0; k < K::numPadFx; ++k) if (tile (i, k).contains (p)) return { i, k }; return { -1, -1 }; }
    void paint (juce::Graphics& g) override
    {
        const auto m = getMouseXYRelative().toFloat(); const auto over = isMouseOver() || dragging ? hit (dragging ? at : m) : std::pair { -1, -1 };
        for (int i = 0; i < 16; ++i) for (int k = 0; k < K::numPadFx; ++k)
        {
            const auto r = tile (i, k); const auto& f = ed.proc.padFx (i, k); const auto t = (kit::Fx::Type) f.type.load(); const bool any = t != kit::Fx::Off, on = f.on.load(), here = i == ed.selected, h = over == std::pair { i, k };
            card (g, r, 6, any ? here ? juce::Colour (0xff27303A) : col::raised : h ? col::raised : well.withAlpha (0.5f)); if (h) { g.setColour (dragging ? wave : col::line2.brighter (0.4f)); g.drawRoundedRectangle (r.reduced (0.75f), 6, 1.5f); }
            if (any) { g.setColour (on ? ed.padColour (i) : col::dim); g.fillRoundedRectangle (r.getX(), r.getY() + 6, 3, r.getHeight() - 12, 1.5f); label (g, kit::Fx::typeNames()[(int) t], r.withTrimmedLeft (9).withTrimmedRight (3), 11, true, on ? col::text : col::dim); rig::drawRangeMark (g, { r.getX() + 9, r.getBottom() - 5, r.getWidth() - 14, 2 }, f.rangeOn.load(), f.rangeLo.load(), f.rangeHi.load(), f.rangePart.load(), ed.padColour (i)); }
            else { g.setColour (h ? soft : col::line2); const auto c = r.getCentre(); g.fillRect (c.x - 4, c.y - 0.75f, 8.0f, 1.5f); g.fillRect (c.x - 0.75f, c.y - 4, 1.5f, 8.0f); }
        }
    }
    void mouseMove (const juce::MouseEvent&) override { repaint(); } void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        std::tie (from, slotFrom) = hit (e.position); dragging = false; if (from < 0) return; const int pad = from, slot = slotFrom; if (pad != ed.selected) ed.select (pad); ed.hit (pad, 0.8f);
        const auto cur = ed.proc.padFx (pad, slot).type.load(); if (! e.mods.isPopupMenu() && cur != 0) return; juce::PopupMenu m; juce::Component::SafePointer<AllFx> s (this);
        if (cur != 0) { m.addItem ("On", true, ed.proc.padFx (pad, slot).on.load(), [s, pad, slot] { if (s != nullptr) { s->ed.proc.checkpoint(); auto& f = s->ed.proc.padFx (pad, slot); f.on = ! f.on.load(); s->ed.touched(); s->ed.rebuild(); } }); m.addItem ("Take it off", [s, pad, slot] { if (s != nullptr) { s->ed.proc.checkpoint(); s->ed.proc.setFxType (pad, slot, kit::Fx::Off); s->ed.rebuild(); } }); m.addSeparator(); }
        for (int i = 1; i < kit::Fx::numTypes; ++i) m.addItem (kit::Fx::typeNames()[i], true, cur == i, [s, pad, slot, i] { if (s != nullptr) { s->ed.proc.checkpoint(); s->ed.proc.setFxType (pad, slot, (kit::Fx::Type) i); s->ed.rebuild(); s->ed.hit (pad, 0.85f); } }); from = -1; m.showMenuAsync (juce::PopupMenu::Options().withMousePosition());
    }
    void mouseDrag (const juce::MouseEvent& e) override { if (from >= 0 && ed.proc.padFx (from, slotFrom).type.load() != 0 && e.getDistanceFromDragStart() > 6) { dragging = true; at = e.position; setMouseCursor (juce::MouseCursor::CopyingCursor); repaint(); } }
    void mouseUp (const juce::MouseEvent& e) override
    {
        setMouseCursor (juce::MouseCursor::NormalCursor); if (! dragging) return; dragging = false; const auto [pad, slot] = hit (e.position); repaint(); if (pad < 0 || (pad == from && slot == slotFrom)) return;
        ed.proc.checkpoint(); const auto text = ed.proc.padFx (from, slotFrom).toString(); ed.proc.setFxType (pad, slot, (kit::Fx::Type) ed.proc.padFx (from, slotFrom).type.load()); ed.proc.padFx (pad, slot).fromString (text); ed.proc.padFx (pad, slot).locked = false; ed.touched(); ed.select (pad); ed.rebuild(); ed.hit (pad, 0.85f);
    }
    juce::String getTooltip() override { const auto [p, k] = hit (getMouseXYRelative().toFloat()); if (p < 0) return {}; const bool any = ed.proc.padFx (p, k).type.load() != 0; return ed.proc.getPad (p).name + ": " + (any ? ed.proc.padFx (p, k).describe() + "\nClick to work on it, drag it to another pad for a copy, right-click for more" : juce::String ("nothing. Click to put an effect here")); }
};
class FxPage : public Page
{
public:
    explicit FxPage (KitsmithEditor& e) : Page (e), every (e)
    {
        addAndMakeVisible (every);
        for (int i = 0; i < K::numPadFx; ++i) addAndMakeVisible (slots.add (new Slot (e, false, i))); for (int i = 0; i < K::numMasterFx; ++i) addAndMakeVisible (slots.add (new Slot (e, true, i)));
        padDice.roll = [this] (float a) { ed.proc.rollFx (ed.selected, -1, a); ed.rebuild(); ed.hit (ed.selected, 0.85f); }; padDice.locked = [this] { return ed.proc.isSectionLocked (ed.selected, K::SecPadFx); }; padDice.lock = [this] { ed.proc.setSectionLocked (ed.selected, K::SecPadFx, ! ed.proc.isSectionLocked (ed.selected, K::SecPadFx)); };
        kitDice.roll = [this] (float a) { ed.proc.rollFx (-1, -1, a); ed.rebuild(); ed.hit (ed.selected, 0.85f); }; kitDice.locked = [this] { return ed.proc.isSectionLocked (0, K::SecMaster); }; kitDice.lock = [this] { ed.proc.setSectionLocked (0, K::SecMaster, ! ed.proc.isSectionLocked (0, K::SecMaster)); };
        chain.onClick = [this] { chainMenu (ed, chain); }; for (juce::Component* c : std::initializer_list<juce::Component*> { &padDice, &kitDice, &chain }) addAndMakeVisible (c);
    }
    void build() override { for (auto* s : slots) s->build(); every.repaint(); repaint(); }
    void paint (juce::Graphics& g) override { card (g, { 14, 118, 1252, 294 }); card (g, { 14, 420, 1252, 294 }); label (g, ed.proc.getPad (ed.selected).name, { 32, 125, 500, 30 }, 14, true, col::bright); label (g, "The whole kit", { 32, 427, 300, 30 }, 14, true, col::bright); }
    void resized() override { for (int i = 0; i < 3; ++i) slots[i]->setBounds (28 + i * 411, 160, 402, 242); for (int i = 0; i < 4; ++i) slots[3 + i]->setBounds (28 + i * 308, 462, 300, 242); padDice.setBounds (1192, 124, 60, 30); kitDice.setBounds (1192, 426, 60, 30); chain.setBounds (1024, 426, 158, 30); every.setBounds (14, 12, 1254, 102); }
private:
    AllFx every; juce::OwnedArray<Slot> slots; Dice padDice { "this pad's effects" }, kitDice { "the kit's effects" }; Press chain { "Ready-made chains", true };
};
}
std::unique_ptr<Page> makePadPage (KitsmithEditor& e) { return std::make_unique<PadPage> (e); }
std::unique_ptr<Page> makeFxPage (KitsmithEditor& e) { return std::make_unique<FxPage> (e); }
} // namespace ts::kitui
