#include "KitsmithEditor.h"
#include "KitColours.h"
#include "UI/Theme.h"
#include "KitBrowser.h"

namespace ts
{
namespace
{
using K = KitsmithProcessor;
const int kHeaderH = 64, kPadW = 452, kW = 1140, kH = 780;
juce::Colour& accentRef() { static juce::Colour c (0xff4CC36A); return c; }   // the host's drums colour (Tracksmith sets it)



void drawThumb (juce::Graphics& g, juce::Rectangle<float> r, const std::vector<float>& t, juce::Colour c)
{
    if (t.empty()) return;
    g.setColour (c);
    const float w = r.getWidth() / (float) t.size();
    for (size_t i = 0; i < t.size(); ++i)
    {
        const float h = juce::jmax (1.0f, std::sqrt (juce::jlimit (0.0f, 1.0f, t[i])) * r.getHeight());
        g.fillRect (r.getX() + (float) i * w, r.getCentreY() - h * 0.5f, juce::jmax (1.0f, w - 0.5f), h);
    }
}

void drawCard (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& title)
{
    if (area.isEmpty()) return;
    g.setColour (col::card);
    g.fillRoundedRectangle (area.toFloat(), 7.0f);
    g.setColour (col::line);
    g.drawRoundedRectangle (area.toFloat().reduced (0.5f), 7.0f, 1.0f);
    if (title.isNotEmpty())
    {
        g.setColour (col::muted);
        g.setFont (Fonts::ui (9.5f, true));
        g.drawText (title, area.reduced (10, 5).removeFromTop (13), juce::Justification::centredLeft);
    }
}

/** A knob for one of a pad's parameters (its range, default and units from the parameter). */
void bindPadKnob (RotaryKnob& k, juce::RangedAudioParameter* prm, const juce::String& name, juce::Colour c)
{
    k.name = name;
    k.colour = c;
    const auto r = prm->getNormalisableRange();
    k.setNormalisableRange ({ (double) r.start, (double) r.end,
                              [r] (double, double, double v) { return (double) r.convertFrom0to1 ((float) v); },
                              [r] (double, double, double v) { return (double) r.convertTo0to1 ((float) v); } });
    k.setDoubleClickReturnValue (true, r.convertFrom0to1 (prm->getDefaultValue()));
    k.bipolar = r.start < 0.0f && r.end > 0.0f;
    const auto label = prm->getLabel();
    k.format = [label, r] (double v)
    {
        if (label == "Hz") return v >= 1000.0 ? juce::String (v / 1000.0, 1) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz";
        if (label == "dB") return (v > 0.05 ? "+" : "") + juce::String (v, 1) + " dB";
        if (label == "ms") return v >= 1000.0 ? juce::String (v / 1000.0, 2) + " s" : juce::String (juce::roundToInt (v)) + " ms";
        if (label == "st") return (v > 0.05 ? "+" : "") + juce::String (v, 1) + " st";
        if (label == "%") return juce::String (juce::roundToInt (v)) + "%";
        if (r.end <= 1.0f && r.start >= -1.0f) return juce::String (juce::roundToInt (v * 100.0)) + "%";
        return juce::String (v, 1);
    };
}
}

//==============================================================================
/** The selected layer drawn large, the pad's envelope over it: drag Attack, Hold, Decay / Sustain, the
    Length and the Release points, and the layer's start. */
class KitsmithEditor::WaveEnv : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit WaveEnv (KitsmithEditor& e) : ed (e)
    {
        setTooltip ("The pad's sample and its envelope: drag the points (Attack, Hold, Decay and Sustain, the Length, the Release) "
                    "and the green line (where the sample starts). Click the wave to hear it.");
    }
    enum Handle { None, Attack, Hold, Decay, Length, Release, Start };

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        g.setColour (juce::Colour (0xff101215));
        g.fillRoundedRectangle (b, 8.0f);
        g.setColour (col::line);
        g.drawRoundedRectangle (b.reduced (0.5f), 8.0f, 1.0f);
        auto layers = ed.proc.getLayers (ed.selected);
        const auto c = kitPadColour (ed.proc, ed.selected);
        if (layers.empty())
        {
            g.setColour (col::dim);
            g.setFont (Fonts::ui (13.0f));
            g.drawText ("Drop a sample here, or right-click the pad", b, juce::Justification::centred);
            return;
        }
        const int li = juce::jlimit (0, (int) layers.size() - 1, ed.selectedLayer);
        const auto& l = layers[(size_t) li];
        auto area = plot();
        // the wave: peaks at this width, from the sample itself
        if (l.sample != nullptr)
        {
            if (l.sample.get() != peaksOf || (int) peaks.size() != (int) area.getWidth())
            {
                peaksOf = l.sample.get();
                const auto& a = l.sample->audio;
                const int n = a.getNumSamples(), cols = juce::jmax (1, (int) area.getWidth());
                peaks.assign ((size_t) cols, 0.0f);
                for (int x = 0; x < cols; ++x)
                {
                    const int s0 = (int) ((juce::int64) x * n / cols), s1 = juce::jmax (s0 + 1, (int) ((juce::int64) (x + 1) * n / cols));
                    peaks[(size_t) x] = a.getMagnitude (s0, juce::jmin (s1, n) - s0);
                }
                float mx = 1.0e-6f;
                for (float v : peaks) mx = juce::jmax (mx, v);
                for (auto& v : peaks) v /= mx;
            }
            juce::Path w;
            const float cy = area.getCentreY(), hh = area.getHeight() * 0.48f;
            for (size_t x = 0; x < peaks.size(); ++x)
            {
                const size_t xi = l.reverse ? peaks.size() - 1 - x : x;
                const float h = juce::jmax (0.5f, std::pow (peaks[xi], 0.7f) * hh);
                w.addRectangle (area.getX() + (float) x, cy - h, 1.0f, h * 2.0f);
            }
            g.setColour (c.withAlpha (0.35f));
            g.fillPath (w);
            // what the envelope leaves of it, brighter
            juce::Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (envPath (true));
            g.setColour (c.withAlpha (0.75f));
            g.fillPath (w);
        }
        // the start
        const float sx = area.getX() + area.getWidth() * l.start;
        g.setColour (col::ok.withAlpha (0.9f));
        g.drawVerticalLine ((int) sx, area.getY(), area.getBottom());
        g.fillRoundedRectangle (sx - 3.0f, area.getY() - 2.0f, 6.0f, 8.0f, 2.0f);
        // the envelope
        g.setColour (col::bright.withAlpha (0.85f));
        g.strokePath (envPath (false), juce::PathStrokeType (1.6f));
        for (auto h : { Attack, Hold, Decay, Length, Release })
        {
            const auto p = handlePos (h);
            const bool hot = h == hover || h == dragging;
            g.setColour (hot ? col::bright : c);
            g.fillEllipse (juce::Rectangle<float> (hot ? 11.0f : 9.0f, hot ? 11.0f : 9.0f).withCentre (p));
            g.setColour (juce::Colour (0xff101215));
            g.drawEllipse (juce::Rectangle<float> (hot ? 11.0f : 9.0f, hot ? 11.0f : 9.0f).withCentre (p), 1.5f);
        }
        // labels: what's held, and the layer
        g.setColour (col::muted);
        g.setFont (Fonts::ui (10.5f, true));
        auto top = b.reduced (12.0f, 6.0f).removeFromTop (14.0f);
        g.drawText ((layers.size() > 1 ? "LAYER " + juce::String (li + 1) + " OF " + juce::String ((int) layers.size()) + ":  " : juce::String())
                        + (l.sample != nullptr ? l.sample->name : "missing"), top, juce::Justification::centredLeft, true);
        g.setColour (col::dim);
        g.setFont (Fonts::mono (9.5f));
        g.drawText (juce::String (seconds(), 2) + " s" + (l.reverse ? "  reversed" : ""), top, juce::Justification::centredRight);
        if (hover != None || dragging != None)
        {
            const auto h = dragging != None ? dragging : hover;
            auto& pad = ed.proc.getPad (ed.selected);
            juce::String t;
            auto ms = [] (float v) { return v >= 1000.0f ? juce::String (v / 1000.0f, 2) + " s" : juce::String (juce::roundToInt (v)) + " ms"; };
            if (h == Attack) t = "Attack " + ms (pad.value (K::pAttack));
            if (h == Hold) t = pad.value (K::pHold) >= K::holdFull - 0.5f ? juce::String ("Hold: to the end") : "Hold " + ms (pad.value (K::pHold));
            if (h == Decay) t = "Decay " + ms (pad.value (K::pDec)) + ", Sustain " + juce::String (juce::roundToInt (pad.value (K::pSus))) + "%";
            if (h == Length) t = "Length " + juce::String (juce::roundToInt (pad.value (K::pDecay))) + "%";
            if (h == Release) t = "Release " + ms (pad.value (K::pRel));
            if (h == Start) t = "Start " + juce::String (juce::roundToInt (l.start * 100.0f)) + "%";
            g.setColour (col::bright);
            g.setFont (Fonts::ui (11.0f, true));
            g.drawText (t, b.reduced (12.0f, 6.0f).removeFromBottom (14.0f), juce::Justification::centredLeft);
        }
    }
    void mouseMove (const juce::MouseEvent& e) override
    {
        const auto h = handleAt (e.position);
        if (h != hover) { hover = h; repaint(); }
        setMouseCursor (h == None ? juce::MouseCursor::PointingHandCursor : h == Decay ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::LeftRightResizeCursor);
    }
    void mouseExit (const juce::MouseEvent&) override { hover = None; repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        dragging = handleAt (e.position);
        if (dragging == None) { ed.proc.audition (ed.proc.getPad (ed.selected).note, 0.9f); return; }
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragging == None) return;
        auto& pad = ed.proc.getPad (ed.selected);
        const auto area = plot();
        const float x = juce::jlimit (area.getX(), area.getRight(), e.position.x);
        const float tMs = (x - area.getX()) / area.getWidth() * seconds() * 1000.0f;
        const float a = pad.value (K::pAttack), h = pad.value (K::pHold);
        switch (dragging)
        {
            case Attack: pad.setValue (K::pAttack, juce::jlimit (0.0f, 200.0f, tMs)); break;
            case Hold:
            {
                const float hold = tMs - a;
                pad.setValue (K::pHold, x >= area.getRight() - 6.0f ? K::holdFull : juce::jlimit (0.0f, K::holdFull - 1.0f, hold));
                break;
            }
            case Decay:
            {
                const float holdMs = h >= K::holdFull - 0.5f ? 0.0f : h;
                pad.setValue (K::pDec, juce::jlimit (10.0f, 8000.0f, tMs - a - holdMs));
                pad.setValue (K::pSus, juce::jlimit (0.0f, 100.0f, (area.getBottom() - e.position.y) / area.getHeight() * 100.0f));
                if (h >= K::holdFull - 0.5f) pad.setValue (K::pHold, 0.0f);   // a decay needs the hold to end
                break;
            }
            case Length: pad.setValue (K::pDecay, juce::jlimit (5.0f, 100.0f, (x - area.getX()) / area.getWidth() * 100.0f)); break;
            case Release:
            {
                const float lenX = lengthX();
                pad.setValue (K::pRel, juce::jlimit (5.0f, 4000.0f, (x - lenX) / area.getWidth() * seconds() * 1000.0f));
                break;
            }
            case Start:
            {
                auto layers = ed.proc.getLayers (ed.selected);
                const int li = juce::jlimit (0, (int) layers.size() - 1, ed.selectedLayer);
                if (layers.empty()) break;
                auto l = layers[(size_t) li];
                l.start = juce::jlimit (0.0f, 0.95f, (x - area.getX()) / area.getWidth());
                ed.proc.setLayer (ed.selected, li, l);
                break;
            }
            case None: break;
        }
        repaint();
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (dragging != None) ed.proc.audition (ed.proc.getPad (ed.selected).note, 0.9f);
        dragging = None;
        repaint();
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        // a point back to where it was
        auto& pad = ed.proc.getPad (ed.selected);
        auto reset = [&] (int p) { auto* prm = pad.params[(size_t) p]; prm->setValueNotifyingHost (prm->getDefaultValue()); };
        switch (handleAt (e.position))
        {
            case Attack: reset (K::pAttack); break;
            case Hold: reset (K::pHold); break;
            case Decay: reset (K::pDec); reset (K::pSus); break;
            case Length: reset (K::pDecay); break;
            case Release: reset (K::pRel); break;
            default: break;
        }
        repaint();
    }

private:
    KitsmithEditor& ed;
    Handle hover = None, dragging = None;
    std::vector<float> peaks;
    const kit::Sample* peaksOf = nullptr;

    juce::Rectangle<float> plot() const { return getLocalBounds().toFloat().reduced (14.0f, 24.0f); }
    float seconds() const
    {
        auto layers = ed.proc.getLayers (ed.selected);
        if (layers.empty()) return 1.0f;
        const auto& l = layers[(size_t) juce::jlimit (0, (int) layers.size() - 1, ed.selectedLayer)];
        if (l.sample == nullptr) return 1.0f;
        return juce::jmax (0.05f, (float) (l.sample->audio.getNumSamples() / l.sample->rate));
    }
    float xFor (float ms) const { const auto a = plot(); return a.getX() + juce::jlimit (0.0f, 1.0f, ms * 0.001f / seconds()) * a.getWidth(); }
    float lengthX() const { const auto a = plot(); return a.getX() + a.getWidth() * ed.proc.getPad (ed.selected).value (K::pDecay) * 0.01f; }
    juce::Point<float> handlePos (Handle h) const
    {
        auto& pad = ed.proc.getPad (ed.selected);
        const auto a = plot();
        const float at = pad.value (K::pAttack), hold = pad.value (K::pHold), dec = pad.value (K::pDec), sus = pad.value (K::pSus) * 0.01f;
        const bool full = hold >= K::holdFull - 0.5f;
        const float top = a.getY(), susY = a.getBottom() - a.getHeight() * sus;
        switch (h)
        {
            case Attack: return { xFor (at), top };
            case Hold: return { full ? juce::jmin (a.getRight(), lengthX()) : xFor (at + hold), top };
            case Decay: return { full ? juce::jmin (a.getRight(), lengthX()) : juce::jmin (xFor (at + hold + dec), lengthX()), full ? top : susY };
            case Length: return { lengthX(), levelAt (lengthX()) };
            case Release: return { juce::jmin (a.getRight(), lengthX() + pad.value (K::pRel) * 0.001f / seconds() * a.getWidth()), a.getBottom() };
            default: return {};
        }
    }
    /** The envelope's height (y) at an x. */
    float levelAt (float x) const
    {
        auto& pad = ed.proc.getPad (ed.selected);
        const auto a = plot();
        const float at = pad.value (K::pAttack), hold = pad.value (K::pHold), dec = pad.value (K::pDec), sus = pad.value (K::pSus) * 0.01f;
        const float t = (x - a.getX()) / a.getWidth() * seconds() * 1000.0f;
        float v;
        if (t < at) v = at > 0.0f ? t / at : 1.0f;
        else if (hold >= K::holdFull - 0.5f || t < at + hold) v = 1.0f;
        else v = sus + (1.0f - sus) * std::exp (-4.6f * (t - at - hold) / juce::jmax (1.0f, dec));
        return a.getBottom() - a.getHeight() * v;
    }
    juce::Path envPath (bool closed) const
    {
        const auto a = plot();
        auto& pad = ed.proc.getPad (ed.selected);
        const float lx = lengthX(), relW = pad.value (K::pRel) * 0.001f / seconds() * a.getWidth();
        const float lvl = levelAt (lx);
        juce::Path p;
        p.startNewSubPath (a.getX(), a.getBottom());
        for (float x = a.getX(); x <= lx; x += 2.0f) p.lineTo (x, levelAt (x));
        p.lineTo (lx, lvl);
        // the release: from where the Length ends, down to nothing
        for (float k = 0.0f; k <= 1.0f && lx + relW * k <= a.getRight() + 0.5f; k += 0.05f)
            p.lineTo (lx + relW * k, a.getBottom() - (a.getBottom() - lvl) * std::exp (-6.9f * k));
        if (closed) { p.lineTo (juce::jmin (a.getRight(), lx + relW), a.getBottom()); p.closeSubPath(); }
        juce::ignoreUnused (closed);
        return p;
    }
    Handle handleAt (juce::Point<float> p) const
    {
        for (auto h : { Decay, Hold, Attack, Release, Length })
            if (handlePos (h).getDistanceFrom (p) < 9.0f) return h;
        auto layers = ed.proc.getLayers (ed.selected);
        if (! layers.empty())
        {
            const auto& l = layers[(size_t) juce::jlimit (0, (int) layers.size() - 1, ed.selectedLayer)];
            const float sx = plot().getX() + plot().getWidth() * l.start;
            if (std::abs (p.x - sx) < 5.0f && p.y < plot().getY() + 14.0f) return Start;
        }
        return None;
    }
};

//==============================================================================
/** The pad's sound: level, pan, tune, the envelope's numbers, filter, drive, EQ and routing. */
class KitsmithEditor::SoundPage : public juce::Component
{
public:
    explicit SoundPage (KitsmithEditor& e) : ed (e)
    {
        struct Def { int param; const char* name; };
        static const Def defs[] { { K::pVol, "Volume" }, { K::pPan, "Pan" }, { K::pTune, "Tune" }, { K::pVelSens, "Velocity" }, { K::pDecay, "Length" },
                                  { K::pAttack, "Attack" }, { K::pHold, "Hold" }, { K::pDec, "Decay" }, { K::pSus, "Sustain" }, { K::pRel, "Release" },
                                  { K::pCutoff, "Cutoff" }, { K::pReso, "Reso" }, { K::pDrive, "Drive" },
                                  { K::pLow, "Low" }, { K::pMid, "Mid" }, { K::pMidHz, "Mid freq" }, { K::pHigh, "High" } };
        for (auto& d : defs)
        {
            auto* k = knobs.add (new RotaryKnob());
            bindPadKnob (*k, ed.proc.getPad (0).params[(size_t) d.param], d.name, accentRef());
            params.push_back (d.param);
            const int p = d.param;
            k->onValueChange = [this, k, p] { ed.proc.getPad (ed.selected).setValue (p, (float) k->getValue()); };
            k->onDragEnd = [this] { ed.proc.audition (ed.proc.getPad (ed.selected).note, 0.9f); };
            addAndMakeVisible (k);
        }
        knobFor (K::pHold)->format = [] (double v) { return v >= K::holdFull - 0.5 ? juce::String ("Full") : v >= 1000.0 ? juce::String (v / 1000.0, 2) + " s" : juce::String (juce::roundToInt (v)) + " ms"; };
        filterSeg.onChange = [this] (int i) { ed.proc.getPad (ed.selected).setValue (K::pFilter, (float) i); ed.proc.audition (ed.proc.getPad (ed.selected).note, 0.9f); };
        addAndMakeVisible (filterSeg);
        gateBtn.setClickingTogglesState (false);
        gateBtn.setTooltip ("Gate: the pad plays only while the note is held (its Release at note-off). Off: one-shot, it plays to its Length");
        gateBtn.onClick = [this] { auto& p = ed.proc.getPad (ed.selected); p.setValue (K::pGate, p.value (K::pGate) > 0.5f ? 0.0f : 1.0f); };
        gateBtn.setColour (juce::TextButton::buttonOnColourId, accentRef().withAlpha (0.8f));
        addAndMakeVisible (gateBtn);
        for (auto [box, param, tip] : { std::tuple { &outBox, (int) K::pOut, "The mixer output this pad plays through (Main, or its own channel)" },
                                         std::tuple { &chokeBox, (int) K::pChoke, "Pads in the same choke group cut each other off (hi-hats)" } })
        {
            if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (ed.proc.getPad (0).params[(size_t) param])) box->addItemList (c->choices, 1);
            box->setTooltip (tip);
            box->onChange = [this, b = box, p = param] { ed.proc.getPad (ed.selected).setValue (p, (float) (b->getSelectedId() - 1)); };
            addAndMakeVisible (*box);
        }
    }
    RotaryKnob* knobFor (int p) { for (size_t i = 0; i < params.size(); ++i) if (params[i] == p) return knobs[(int) i]; return nullptr; }
    void sync()
    {
        auto& pad = ed.proc.getPad (ed.selected);
        for (size_t i = 0; i < params.size(); ++i)
            if (! knobs[(int) i]->isMouseButtonDown()) knobs[(int) i]->setValue (pad.value (params[i]), juce::dontSendNotification);
        filterSeg.setSelected (juce::roundToInt (pad.value (K::pFilter)));
        const bool filterOn = pad.value (K::pFilter) > 0.5f;
        knobFor (K::pCutoff)->setEnabled (filterOn);
        knobFor (K::pReso)->setEnabled (filterOn);
        gateBtn.setToggleState (pad.value (K::pGate) > 0.5f, juce::dontSendNotification);
        knobFor (K::pRel)->name = pad.value (K::pGate) > 0.5f ? "Release" : "Release";
        outBox.setSelectedId (juce::roundToInt (pad.value (K::pOut)) + 1, juce::dontSendNotification);
        chokeBox.setSelectedId (juce::roundToInt (pad.value (K::pChoke)) + 1, juce::dontSendNotification);
    }
    void paint (juce::Graphics& g) override
    {
        for (auto& [r, t] : cards) drawCard (g, r, t);
        g.setColour (col::dim);
        g.setFont (Fonts::ui (9.0f, true));
        g.drawText ("OUTPUT", outBox.getBounds().translated (0, -13).withHeight (12), juce::Justification::centredLeft);
        g.drawText ("CHOKE", chokeBox.getBounds().translated (0, -13).withHeight (12), juce::Justification::centredLeft);
    }
    void resized() override
    {
        cards.clear();
        auto r = getLocalBounds();
        const int rowH = (r.getHeight() - 8) / 2;
        auto top = r.removeFromTop (rowH);
        r.removeFromTop (8);
        auto bottom = r;
        auto place = [this] (juce::Rectangle<int> card, std::initializer_list<int> ids)
        {
            auto in = card.reduced (8, 6).withTrimmedTop (14);
            const int n = (int) ids.size();
            const int w = in.getWidth() / juce::jmax (1, n);
            for (int id : ids) knobFor (id)->setBounds (in.removeFromLeft (w).withSizeKeepingCentre (juce::jmin (w, 62), juce::jmin (in.getHeight(), 66)));
        };
        // AMP | ENVELOPE (+ Gate)
        auto amp = top.removeFromLeft (top.getWidth() * 5 / 11);
        top.removeFromLeft (8);
        cards.push_back ({ amp, "PLAY" });
        cards.push_back ({ top, "ENVELOPE" });
        place (amp, { K::pVol, K::pPan, K::pTune, K::pVelSens, K::pDecay });
        auto env = top;
        gateBtn.setBounds (env.reduced (8, 6).removeFromTop (16).removeFromRight (54));
        place (env, { K::pAttack, K::pHold, K::pDec, K::pSus, K::pRel });
        // FILTER + DRIVE | EQ | ROUTING
        auto filt = bottom.removeFromLeft (bottom.getWidth() * 4 / 11);
        bottom.removeFromLeft (8);
        auto route = bottom.removeFromRight (124);
        bottom.removeFromRight (8);
        auto eq = bottom;
        cards.push_back ({ filt, "FILTER & DRIVE" });
        cards.push_back ({ eq, "EQ" });
        cards.push_back ({ route, "ROUTING" });
        {
            auto in = filt.reduced (8, 6).withTrimmedTop (14);
            filterSeg.setBounds (in.removeFromTop (22));
            in.removeFromTop (2);
            const int w = in.getWidth() / 3;
            for (int id : { (int) K::pCutoff, (int) K::pReso, (int) K::pDrive })
                knobFor (id)->setBounds (in.removeFromLeft (w).withSizeKeepingCentre (juce::jmin (w, 60), juce::jmin (in.getHeight(), 60)));
        }
        place (eq, { K::pLow, K::pMid, K::pMidHz, K::pHigh });
        {
            auto in = route.reduced (8, 6).withTrimmedTop (18);
            in.removeFromTop (12);
            outBox.setBounds (in.removeFromTop (24));
            in.removeFromTop (16);
            chokeBox.setBounds (in.removeFromTop (24));
        }
    }

private:
    KitsmithEditor& ed;
    juce::OwnedArray<RotaryKnob> knobs;
    std::vector<int> params;
    SegmentedButtons filterSeg { { "Off", "LP", "HP", "BP" }, accentRef() };
    juce::TextButton gateBtn { "GATE" };
    juce::ComboBox outBox, chokeBox;
    std::vector<std::pair<juce::Rectangle<int>, juce::String>> cards;
};

//==============================================================================
/** The pad's samples: how they take turns, and each one's level, tuning, pan, start, direction and the
    velocities it plays for. */
class KitsmithEditor::LayersPage : public juce::Component
{
public:
    explicit LayersPage (KitsmithEditor& e) : ed (e)
    {
        modeSeg.onChange = [this] (int i) { ed.proc.setLayerMode (ed.selected, i); showCrossovers(); };
        modeSeg.setTooltip ("How the pad's samples play: all at once, one after another, at random, or split into bands like a Rigsmith split "
                            "(the first sample is the lows, the second the mids, the third the highs). Velocity ranges still apply.");
        addAndMakeVisible (modeSeg);
        for (auto [k, name, lo, hi, def] : { std::tuple { &xLo, "Low | Mid", 30.0f, 2000.0f, 180.0f }, std::tuple { &xHi, "Mid | High", 400.0f, 12000.0f, 2500.0f } })
        {
            k->name = name; k->colour = accentRef();
            k->setRangeFrom (lo, hi, def, k == &xLo ? 200.0f : 2500.0f);
            k->format = [] (double v) { return v >= 1000.0 ? juce::String (v / 1000.0, 1) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz"; };
            k->onValueChange = [this] { ed.proc.setCrossovers (ed.selected, (float) xLo.getValue(), (float) xHi.getValue()); repaint(); };
            k->setTooltip (k == &xLo ? "Where the lows hand over to the mids (the first sample plays below it)" : "Where the mids hand over to the highs (the third sample plays above it)");
            addChildComponent (*k);
        }
        addBtn.setTooltip ("Add a sample as a new layer (you can listen before you choose)");
        addBtn.onClick = [this] { ed.chooseSamples (ed.selected, true); };
        addAndMakeVisible (addBtn);
    }
    struct Row : juce::Component
    {
        Row (LayersPage& o, int i) : owner (o), index (i)
        {
            for (auto [k, name, lo, hi, def] : { std::tuple { &gain, "Level", -36.0f, 12.0f, 0.0f }, std::tuple { &tune, "Tune", -24.0f, 24.0f, 0.0f },
                                                 std::tuple { &pan, "Pan", -1.0f, 1.0f, 0.0f }, std::tuple { &start, "Start", 0.0f, 0.95f, 0.0f } })
            {
                k->name = name; k->colour = accentRef();
                k->setRangeFrom (lo, hi, def);
                k->onDragEnd = [this] { push(); };
                k->onValueChange = [this, k] { if (! k->isMouseButtonDown()) push(); };
                addAndMakeVisible (*k);
            }
            gain.format = [] (double v) { return (v > 0.05 ? "+" : "") + juce::String (v, 1) + " dB"; };
            tune.format = [] (double v) { return (v > 0.05 ? "+" : "") + juce::String (v, 1) + " st"; };
            pan.format = [] (double v) { return std::abs (v) < 0.01 ? juce::String ("C") : juce::String (juce::roundToInt (std::abs (v) * 100.0)) + (v < 0 ? " L" : " R"); };
            start.format = [] (double v) { return juce::String (juce::roundToInt (v * 100.0)) + "%"; };
            vel.setSliderStyle (juce::Slider::TwoValueHorizontal);
            vel.setRange (1, 127, 1);
            vel.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
            vel.setTooltip ("The velocities this sample plays for (drag the ends to make velocity layers)");
            vel.setColour (juce::Slider::trackColourId, accentRef().withAlpha (0.6f));
            vel.onDragEnd = [this] { push(); };
            addAndMakeVisible (vel);
            rev.setTooltip ("Play it backwards");
            rev.setClickingTogglesState (true);
            rev.onClick = [this] { push(); };
            addAndMakeVisible (rev);
            play.setTooltip ("Listen to this sample on its own");
            play.onClick = [this] { auto ls = owner.ed.proc.getLayers (owner.ed.selected); if (juce::isPositiveAndBelow (index, (int) ls.size())) owner.ed.proc.preview (ls[(size_t) index].source); };
            addAndMakeVisible (play);
            // dice, lock, mute, solo: this layer on its own
            dice.glyph = icons::Dice; lock.glyph = icons::LockOpen; mute.glyph = icons::Mute; solo.glyph = icons::Solo;
            lock.on = icons::glyphColour (icons::LockOpen); mute.on = icons::glyphColour (icons::Mute); solo.on = icons::glyphColour (icons::Solo);
            dice.setTooltip ("Roll a new sound for this layer (its level, tune, pan and velocity range stay)");
            lock.setTooltip ("Lock this layer: the dice leave it alone");
            mute.setTooltip ("Mute this layer");
            solo.setTooltip ("Solo this layer (the pad plays only its soloed layers)");
            auto flags = [this] (int which)
            {
                auto& ed = owner.ed;
                auto ls = ed.proc.getLayers (ed.selected);
                if (! juce::isPositiveAndBelow (index, (int) ls.size())) return;
                auto l = ls[(size_t) index];
                if (which == 0)
                {
                    if (l.locked) { ed.say ("That layer is locked"); return; }
                    auto& e2 = ed;
                    const int pad = ed.selected, li = index;
                    juce::MessageManager::callAsync ([&e2, pad, li] { e2.say (e2.proc.diceLayer (pad, li)); e2.proc.audition (e2.proc.getPad (pad).note, 0.85f); });
                    return;
                }
                if (which == 1) l.locked = ! l.locked;
                if (which == 2) l.muted = ! l.muted;
                if (which == 3) l.solo = ! l.solo;
                ed.proc.setLayerFlags (ed.selected, index, l.locked, l.muted, l.solo);
                sync();
            };
            int w = 0;
            for (auto* b : { &dice, &lock, &mute, &solo }) { const int k = w++; b->onClick = [flags, k] { flags (k); }; addAndMakeVisible (*b); }
            remove.setTooltip ("Take this sample off the pad");
            remove.onClick = [this] { auto& ed = owner.ed; const int i = index; juce::MessageManager::callAsync ([&ed, i] { ed.proc.removeLayer (ed.selected, i); }); };
            addAndMakeVisible (remove);
            sync();
        }
        void push()
        {
            auto& ed = owner.ed;
            auto layers = ed.proc.getLayers (ed.selected);
            if (! juce::isPositiveAndBelow (index, (int) layers.size())) return;
            auto l = layers[(size_t) index];
            l.gainDb = (float) gain.getValue(); l.tune = (float) tune.getValue(); l.pan = (float) pan.getValue(); l.start = (float) start.getValue();
            l.velLo = (int) vel.getMinValue(); l.velHi = (int) vel.getMaxValue(); l.reverse = rev.getToggleState();
            owner.ownEdit = ed.proc.version.load() + 1;
            ed.proc.setLayer (ed.selected, index, l);
        }
        void sync()
        {
            auto layers = owner.ed.proc.getLayers (owner.ed.selected);
            if (! juce::isPositiveAndBelow (index, (int) layers.size())) return;
            auto& l = layers[(size_t) index];
            gain.setValue (l.gainDb, juce::dontSendNotification);
            tune.setValue (l.tune, juce::dontSendNotification);
            pan.setValue (l.pan, juce::dontSendNotification);
            start.setValue (l.start, juce::dontSendNotification);
            vel.setMinAndMaxValues (l.velLo, l.velHi, juce::dontSendNotification);
            rev.setToggleState (l.reverse, juce::dontSendNotification);
            lock.glyph = l.locked ? icons::LockClosed : icons::LockOpen;
            mute.setToggleState (l.muted, juce::dontSendNotification);
            solo.setToggleState (l.solo, juce::dontSendNotification);
            dice.setEnabled (! l.locked);
            for (auto* b : { &lock, &mute, &solo }) b->repaint();
        }
        void paint (juce::Graphics& g) override
        {
            auto layers = owner.ed.proc.getLayers (owner.ed.selected);
            if (! juce::isPositiveAndBelow (index, (int) layers.size())) return;
            auto& l = layers[(size_t) index];
            const bool sel = owner.ed.selectedLayer == index;
            auto r = getLocalBounds().toFloat();
            g.setColour (sel ? col::raised : col::card);
            g.fillRoundedRectangle (r, 7.0f);
            if (sel) { g.setColour (kitPadColour (owner.ed.proc, owner.ed.selected)); g.fillRoundedRectangle (r.withWidth (3.0f), 1.5f); }
            if (owner.ed.proc.getLayerMode (owner.ed.selected) == KitsmithProcessor::Bands && layers.size() > 1)
            {
                // which band this sample plays: a tag down the right of its name
                const int band = layers.size() == 2 ? (index == 0 ? 1 : 3) : juce::jmin (3, index + 1);
                const char* tags[] { "", "LOW", "MID", "HIGH" };
                const juce::Colour bc[] { col::muted, juce::Colour (0xffE0625A), juce::Colour (0xffF2C14E), juce::Colour (0xff4FC3F7) };
                auto tag = juce::Rectangle<float> (r.getX() + 120.0f, r.getY() + 5.0f, 42.0f, 14.0f);
                g.setColour (bc[band].withAlpha (0.2f));
                g.fillRoundedRectangle (tag, 3.0f);
                g.setColour (bc[band]);
                g.setFont (Fonts::ui (9.0f, true));
                g.drawText (tags[band], tag, juce::Justification::centred);
            }
            auto left = r.removeFromLeft (170.0f).reduced (10.0f, 6.0f);
            g.setColour (l.sample != nullptr ? col::text : col::rec);
            g.setFont (Fonts::ui (11.5f, true));
            g.drawText (l.sample != nullptr ? l.sample->name : "Missing: " + juce::File (l.source).getFileName(),
                        left.removeFromTop (15.0f).withTrimmedRight (owner.ed.proc.getLayerMode (owner.ed.selected) == KitsmithProcessor::Bands ? 46.0f : 0.0f), juce::Justification::centredLeft, true);
            if (l.sample != nullptr) drawThumb (g, left.reduced (0.0f, 4.0f), l.sample->thumb, kitPadColour (owner.ed.proc, owner.ed.selected).withAlpha (0.7f));
            g.setColour (col::dim);
            g.setFont (Fonts::mono (9.5f));
            g.drawText ("vel " + juce::String (l.velLo) + "-" + juce::String (l.velHi), vel.getBounds().translated (0, -12).withHeight (11), juce::Justification::centred);
        }
        void mouseDown (const juce::MouseEvent&) override { owner.ed.selectedLayer = index; owner.repaint(); owner.ed.repaint(); }
        void resized() override
        {
            auto r = getLocalBounds().reduced (6, 4);
            r.removeFromLeft (166);
            remove.setBounds (r.removeFromRight (24).withSizeKeepingCentre (22, 22));
            r.removeFromRight (6);
            for (auto* b : { &solo, &mute, &lock, &dice }) b->setBounds (r.removeFromRight (25).withSizeKeepingCentre (24, 24));
            r.removeFromRight (6);
            play.setBounds (r.removeFromRight (26).withSizeKeepingCentre (24, 24));
            r.removeFromRight (4);
            rev.setBounds (r.removeFromRight (42).withSizeKeepingCentre (42, 22));
            r.removeFromRight (8);
            for (auto* k : { &gain, &tune, &pan, &start }) k->setBounds (r.removeFromLeft (52));
            r.removeFromLeft (8);
            vel.setBounds (r.withTrimmedTop (14).withSizeKeepingCentre (r.getWidth(), 20));
        }
        LayersPage& owner;
        int index;
        RotaryKnob gain, tune, pan, start;
        juce::Slider vel;
        juce::TextButton rev { "REV" };
        IconButton play { "Listen", icons::play(), true };
        IconButton dice { "Roll", icons::dice() }, lock { "Lock", icons::dice() }, mute { "Mute", icons::dice() }, solo { "Solo", icons::dice() };
        juce::TextButton remove { "x" };
    };
    void rebuild()
    {
        rows.clear();
        const int n = (int) ed.proc.getLayers (ed.selected).size();
        for (int i = 0; i < juce::jmin (n, 8); ++i) addAndMakeVisible (rows.add (new Row (*this, i)));
        modeSeg.setSelected (ed.proc.getLayerMode (ed.selected));
        showCrossovers();
        resized();
        repaint();
    }
    void showCrossovers()
    {
        const bool b = ed.proc.getLayerMode (ed.selected) == KitsmithProcessor::Bands;
        const auto [lo, hi] = ed.proc.getCrossovers (ed.selected);
        if (! xLo.isMouseButtonDown()) xLo.setValue (lo, juce::dontSendNotification);
        if (! xHi.isMouseButtonDown()) xHi.setValue (hi, juce::dontSendNotification);
        xLo.setVisible (b);
        xHi.setVisible (b && ed.proc.getLayers (ed.selected).size() > 2);
        resized();
        repaint();
    }
    void sync()
    {
        for (auto* r : rows) if (! r->isMouseButtonDown (true)) r->sync();
        modeSeg.setSelected (ed.proc.getLayerMode (ed.selected));
        const bool b = ed.proc.getLayerMode (ed.selected) == KitsmithProcessor::Bands;
        if (b != xLo.isVisible()) showCrossovers();
    }
    void paint (juce::Graphics& g) override
    {
        g.setColour (col::muted);
        g.setFont (Fonts::ui (9.5f, true));
        g.drawText ("PLAYS", 0, 0, 60, 26, juce::Justification::centredLeft);
        if (! bandStrip.isEmpty())
        {
            // 20 Hz .. 20 kHz, the three bands coloured, the crossovers marked
            auto b = bandStrip.toFloat();
            g.setColour (juce::Colour (0xff0c0d10));
            g.fillRect (b);
            auto xOf = [&] (float hz) { return b.getX() + b.getWidth() * std::log (juce::jlimit (20.0f, 20000.0f, hz) / 20.0f) / std::log (1000.0f); };
            const auto [lo, hi] = ed.proc.getCrossovers (ed.selected);
            const bool three = ed.proc.getLayers (ed.selected).size() > 2;
            const float x1 = xOf (lo), x2 = three ? xOf (hi) : b.getRight();
            const juce::Colour cl (0xffE0625A), cm (0xffF2C14E), ch (0xff4FC3F7);
            g.setColour (cl.withAlpha (0.28f)); g.fillRect (b.withRight (x1));
            if (three) { g.setColour (cm.withAlpha (0.28f)); g.fillRect (b.withLeft (x1).withRight (x2)); }
            g.setColour (ch.withAlpha (0.28f)); g.fillRect (b.withLeft (three ? x2 : x1));
            g.setFont (Fonts::ui (10.0f, true));
            g.setColour (cl); g.drawText ("LOW", b.withRight (x1).reduced (6, 0), juce::Justification::centredLeft, false);
            if (three) { g.setColour (cm); g.drawText ("MID", b.withLeft (x1).withRight (x2), juce::Justification::centred, false); }
            g.setColour (ch); g.drawText ("HIGH", b.withLeft (three ? x2 : x1).reduced (6, 0), juce::Justification::centredRight, false);
            g.setColour (col::text);
            g.fillRect (x1 - 1.0f, b.getY(), 2.0f, b.getHeight());
            if (three) g.fillRect (x2 - 1.0f, b.getY(), 2.0f, b.getHeight());
            g.setColour (col::line2);
            g.drawRect (b, 1.0f);
        }
        const int n = (int) ed.proc.getLayers (ed.selected).size();
        if (n == 0)
        {
            g.setColour (col::dim);
            g.setFont (Fonts::ui (12.0f));
            g.drawText ("No samples on this pad yet: add one, or drop one on the pad", getLocalBounds().withTrimmedTop (40), juce::Justification::centredTop);
        }
        if (n > rows.size())
        {
            g.setColour (col::dim);
            g.setFont (Fonts::ui (11.0f));
            g.drawText ("+" + juce::String (n - rows.size()) + " more", getLocalBounds().removeFromBottom (16), juce::Justification::centredLeft);
        }
    }
    void resized() override
    {
        auto r = getLocalBounds();
        auto head = r.removeFromTop (26);
        head.removeFromLeft (52);
        addBtn.setBounds (head.removeFromRight (130));
        head.removeFromRight (10);
        modeSeg.setBounds (head.removeFromLeft (380));
        r.removeFromTop (6);
        if (xLo.isVisible())
        {
            // the crossovers, over a strip that shows the three bands
            auto xs = r.removeFromTop (62);
            bandStrip = xs.removeFromLeft (xs.getWidth() - 140).reduced (0, 6);
            xs.removeFromLeft (8);
            xLo.setBounds (xs.removeFromLeft (64));
            xHi.setBounds (xs.removeFromLeft (64));
            r.removeFromTop (6);
        }
        else bandStrip = {};
        const int rowH = juce::jmin (56, (r.getHeight() - 16) / juce::jmax (1, rows.size()));
        for (auto* row : rows) { row->setBounds (r.removeFromTop (rowH)); r.removeFromTop (3); }
    }
    KitsmithEditor& ed;
    int ownEdit = -1;

private:
    SegmentedButtons modeSeg { { "Layered", "Round-robin", "Random", "Band split" }, accentRef() };
    RotaryKnob xLo, xHi;
    juce::Rectangle<int> bandStrip;
    juce::TextButton addBtn { "+ Add sample..." };
    juce::OwnedArray<Row> rows;
};

//==============================================================================
namespace
{
/** Kitsmith's effects in Rigsmith's families, so they wear the same colours as the rig's and Synsmith's. */
rig::Category fxCategory (kit::Fx::Type t)
{
    using F = kit::Fx;
    switch (t)
    {
        case F::Drive: case F::Crush: case F::Tape: case F::Punish: case F::Clipper: return rig::Category::Drive;
        case F::Comp: case F::Transient: return rig::Category::Dynamics;
        case F::Filter: case F::Resonator: return rig::Category::Filter;
        case F::EQ: return rig::Category::Eq;
        case F::Delay: return rig::Category::Delay;
        case F::Reverb: return rig::Category::Reverb;
        case F::Chorus: case F::Width: return rig::Category::Modulation;
        default: return rig::Category::Utility;
    }
}
}

//==============================================================================
/** One effect slot, drawn like a Rigsmith effect: a header (its light - click for on / off - name and family,
    the effect chooser, dice, lock), then four knobs and the mix in the family's colour. */
class KitsmithEditor::FxSlot : public juce::Component, public juce::TooltipClient
{
public:
    FxSlot (KitsmithEditor& e, int padIn, int slotIn) : ed (e), pad (padIn), slot (slotIn)
    {
        makeDropdown (typeBtn);
        typeBtn.setTooltip ("The effect in this slot");
        typeBtn.onClick = [this] { typeMenu(); };
        addAndMakeVisible (typeBtn);
        dice.setTooltip ("Roll this slot: a new effect and settings (Shift: just new settings)");
        dice.onClick = [this]
        {
            const bool shift = juce::ModifierKeys::currentModifiers.isShiftDown();
            ed.proc.diceFx (padIndex(), slot, shift ? 0.5f : 1.0f);
            sync();
            if (padIndex() >= 0) ed.proc.audition (ed.proc.getPad (padIndex()).note, 0.9f);
        };
        addAndMakeVisible (dice);
        dice.glyph = icons::Dice;
        lock.glyph = icons::LockOpen;
        lock.on = col::warn;
        lock.setTooltip ("Lock: the dice leave this slot alone");
        lock.onClick = [this] { settings().locked = ! settings().locked; ed.proc.version++; sync(); };
        addAndMakeVisible (lock);
        for (int i = 0; i < kit::Fx::numKnobs; ++i)
        {
            auto* k = knobs.add (new RotaryKnob ({}, accentRef()));
            k->onValueChange = [this, i, k] { ed.proc.setFxKnob (padIndex(), slot, i, (float) k->getValue()); };
            addAndMakeVisible (k);
        }
        mix.name = "Mix";
        mix.colour = accentRef();
        mix.setRangeFrom (0.0f, 1.0f, 1.0f);
        mix.format = [] (double v) { return juce::String (juce::roundToInt (v * 100.0)) + "%"; };
        mix.onValueChange = [this] { ed.proc.setFxKnob (padIndex(), slot, -1, (float) mix.getValue()); };
        addAndMakeVisible (mix);
        sync();
    }
    int padIndex() const { return pad == -2 ? ed.selected : pad; }   // -2: follows the selected pad, -1: the master
    kit::FxSettings& settings() { return padIndex() < 0 ? ed.proc.masterFx (slot) : ed.proc.padFx (padIndex(), slot); }
    void typeMenu()
    {
        juce::PopupMenu m;
        const int cur = settings().type.load();
        const auto& names = kit::Fx::typeNames();
        m.addItem (1, "Empty", true, cur == kit::Fx::Off);
        m.addSeparator();
        auto section = [&] (const char* title, std::initializer_list<kit::Fx::Type> ts)
        {
            m.addSectionHeader (title);
            for (auto t : ts) m.addItem ((int) t + 1, names[(int) t], true, cur == (int) t);
        };
        section ("Grit", { kit::Fx::Drive, kit::Fx::Crush, kit::Fx::Tape, kit::Fx::Punish, kit::Fx::Clipper });
        section ("Shape", { kit::Fx::Filter, kit::Fx::EQ, kit::Fx::Comp, kit::Fx::Transient, kit::Fx::Resonator });
        section ("Space", { kit::Fx::Reverb, kit::Fx::Delay, kit::Fx::Chorus, kit::Fx::Width });
        juce::Component::SafePointer<FxSlot> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (typeBtn), [safe] (int r)
        {
            if (safe == nullptr || r <= 0) return;
            safe->ed.proc.setFxType (safe->padIndex(), safe->slot, (kit::Fx::Type) (r - 1));
            safe->sync();
            if (safe->padIndex() >= 0) safe->ed.proc.audition (safe->ed.proc.getPad (safe->padIndex()).note, 0.9f);
        });
    }
    void sync()
    {
        auto& s = settings();
        const auto t = (kit::Fx::Type) s.type.load();
        const bool any = t != kit::Fx::Off;
        if (t != shownType)
        {
            shownType = t;
            const auto& ks = kit::Fx::knobs (t);
            for (int i = 0; i < kit::Fx::numKnobs; ++i)
            {
                auto* k = knobs[i];
                const auto& sp = ks[(size_t) i];
                k->name = sp.name;
                k->choices = sp.choices;
                k->setRangeFrom (sp.min, sp.max, sp.def, sp.skewCentre, sp.choices.isEmpty() ? 0.0f : 1.0f);
                k->format = [t, i] (double v) { return kit::Fx::formatKnob (t, i, (float) v); };
                k->setVisible (any);
            }
            mix.setVisible (any);
            typeBtn.setButtonText (any ? kit::Fx::typeNames()[(int) t] : juce::String ("Choose..."));
            colour = any ? rig::categoryColour (fxCategory (t)) : col::muted;
            for (auto* k : knobs) k->colour = colour;
            mix.colour = colour;
            repaint();
        }
        for (int i = 0; i < kit::Fx::numKnobs; ++i)
            if (! knobs[i]->isMouseButtonDown()) knobs[i]->setValue (s.knob[(size_t) i].load(), juce::dontSendNotification);
        if (! mix.isMouseButtonDown()) mix.setValue (s.mix.load(), juce::dontSendNotification);
        if (s.on.load() != shownOn) { shownOn = s.on.load(); repaint(); }
        lock.glyph = s.locked ? icons::LockClosed : icons::LockOpen;
        lock.repaint();
        lock.setToggleState (s.locked, juce::dontSendNotification);
        for (auto* k : knobs) k->setEnabled (s.on.load());
        mix.setEnabled (s.on.load());
    }
    juce::Rectangle<int> ledR() const { return { 10, 0, 22, headH }; }
    void mouseUp (const juce::MouseEvent& e) override
    {
        // the light: on / off (it keeps its settings)
        if (shownType != kit::Fx::Off && ledR().expanded (4).contains (e.getPosition()) && ledR().expanded (4).contains (e.getMouseDownPosition()))
        {
            auto& s = settings();
            s.on = ! s.on.load();
            ed.proc.version++;
            sync();
        }
    }
    juce::String getTooltip() override { return "Click the light to switch the effect on or off (it keeps its settings)"; }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (juce::Colour (0xff16181c));
        g.fillRoundedRectangle (r, 10.0f);
        // the header strip
        {
            juce::Graphics::ScopedSaveState ss (g);
            juce::Path clip;
            clip.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), (float) headH, 10.0f, 10.0f, true, true, false, false);
            g.reduceClipRegion (clip);
            g.setColour (juce::Colour (0xff1a1c22));
            g.fillRect (r.withHeight ((float) headH));
        }
        g.setColour (juce::Colour (0xff262930));
        g.drawHorizontalLine (headH, r.getX(), r.getRight());
        const bool on = shownType != kit::Fx::Off && shownOn;
        // the light
        const auto led = juce::Rectangle<float> (11.0f, 11.0f).withCentre (ledR().toFloat().getCentre());
        if (on)
        {
            g.setColour (colour.withAlpha (0.22f)); g.fillEllipse (led.expanded (5.0f));
            g.setColour (colour.withAlpha (0.45f)); g.fillEllipse (led.expanded (2.0f));
            g.setColour (colour);
        }
        else g.setColour (juce::Colour (0xff2a2d36));
        g.fillEllipse (led);
        // the slot number and the family
        g.setColour (on ? juce::Colour (0xfff3f4f6) : col::muted);
        g.setFont (rig::theme::display (12.0f, 0.2f));
        const auto num = juce::String (slot + 1);
        g.drawText (num, juce::Rectangle<int> (ledR().getRight() + 2, 0, 14, headH), juce::Justification::centredLeft, false);
        if (shownType != kit::Fx::Off)
        {
            g.setColour (juce::Colour (0xff6d7382));
            g.setFont (Fonts::ui (9.0f, true));
            g.drawText (rig::categoryName (fxCategory (shownType)).toUpperCase(), familyR, juce::Justification::centredLeft, true);
        }
        g.setColour (juce::Colour (0xff262930));
        g.drawRoundedRectangle (r, 10.0f, 1.0f);
        if (shownType == kit::Fx::Off)
        {
            g.setColour (col::dim);
            g.setFont (Fonts::ui (11.0f));
            g.drawText ("Empty: choose an effect, or roll one", getLocalBounds().withTrimmedTop (headH), juce::Justification::centred);
        }
        else if (! on)
        {
            g.setColour (juce::Colour (0xff16181c).withAlpha (0.5f));
            g.fillRect (getLocalBounds().withTrimmedTop (headH + 1).reduced (2));
        }
    }
    void resized() override
    {
        auto r = getLocalBounds();
        auto head = r.removeFromTop (headH).reduced (8, 0);
        head.removeFromLeft (ledR().getRight() + 8);
        lock.setBounds (head.removeFromRight (26).withSizeKeepingCentre (26, 26));
        head.removeFromRight (2);
        dice.setBounds (head.removeFromRight (26).withSizeKeepingCentre (26, 26));
        head.removeFromRight (8);
        familyR = head.removeFromRight (juce::jmin (80, head.getWidth() / 3));
        typeBtn.setBounds (head.withSizeKeepingCentre (head.getWidth(), 24));
        r = r.reduced (8, 6);
        const int n = kit::Fx::numKnobs + 1;
        const bool wide = r.getWidth() > r.getHeight() * 2;
        if (wide)
        {
            const int w = r.getWidth() / n;
            for (auto* k : knobs) k->setBounds (r.removeFromLeft (w).withSizeKeepingCentre (juce::jmin (w, 62), juce::jmin (r.getHeight(), 64)));
            mix.setBounds (r.withSizeKeepingCentre (juce::jmin (r.getWidth(), 62), juce::jmin (r.getHeight(), 64)));
        }
        else
        {
            // two rows: the four knobs, then the mix
            auto row1 = r.removeFromTop (r.getHeight() / 2);
            const int w = row1.getWidth() / 2;
            auto a = row1.removeFromLeft (w), b = row1;
            auto row2 = r;
            knobs[0]->setBounds (a.removeFromLeft (w / 2 + 1).reduced (2));
            knobs[1]->setBounds (a.reduced (2));
            knobs[2]->setBounds (b.removeFromLeft (w / 2).reduced (2));
            knobs[3]->setBounds (b.reduced (2));
            mix.setBounds (row2.withSizeKeepingCentre (juce::jmin (row2.getWidth(), 60), row2.getHeight()).reduced (2));
        }
    }

    KitsmithEditor& ed;
    const int pad, slot;

private:
    static constexpr int headH = 34;
    juce::Colour colour = col::muted;
    bool shownOn = true;
    juce::Rectangle<int> familyR;
    juce::TextButton typeBtn;
    IconButton dice { "Roll", icons::dice() }, lock { "Lock", icons::lock (false) };
    juce::OwnedArray<RotaryKnob> knobs;
    RotaryKnob mix;
    kit::Fx::Type shownType = (kit::Fx::Type) -1;
};

//==============================================================================
/** The selected pad's three effects, or the kit's four master effects (with the named chains). */
class KitsmithEditor::FxPage : public juce::Component
{
public:
    FxPage (KitsmithEditor& e, bool masterIn) : ed (e), master (masterIn)
    {
        const int n = master ? K::numMasterFx : K::numPadFx;
        for (int i = 0; i < n; ++i) addAndMakeVisible (slots.add (new FxSlot (ed, master ? -1 : -2, i)));
        diceAll.setTooltip (master ? "Roll the master effects (locked slots stay)" : "Roll this pad's effects (locked slots stay)");
        diceAll.onClick = [this]
        {
            ed.proc.diceFx (master ? -1 : ed.selected, -1, 1.0f);
            sync();
            ed.proc.audition (ed.proc.getPad (ed.selected).note, 0.9f);
            ed.say (master ? "New master effects" : "New effects on " + ed.proc.getPad (ed.selected).name);
        };
        addAndMakeVisible (diceAll);
        diceAll.glyph = icons::Dice;
        if (master)
        {
            makeDropdown (chainBtn);
            chainBtn.setButtonText ("Chains");
            chainBtn.setTooltip ("Ready-made master chains: analog warmth, trailer glue, Punish, industrial crush, lo-fi, huge halls...");
            chainBtn.onClick = [this]
            {
                juce::PopupMenu m;
                const auto names = K::masterChains();
                for (int i = 0; i < names.size(); ++i) m.addItem (i + 1, names[i]);
                juce::Component::SafePointer<FxPage> safe (this);
                m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (chainBtn), [safe, names] (int r)
                {
                    if (safe == nullptr || r <= 0) return;
                    safe->ed.proc.loadMasterChain (names[r - 1]);
                    safe->sync();
                    safe->ed.say ("Master chain: " + names[r - 1]);
                });
            };
            addAndMakeVisible (chainBtn);
        }
    }
    void sync() { for (auto* s : slots) s->sync(); }
    void paint (juce::Graphics& g) override
    {
        g.setColour (col::muted);
        g.setFont (Fonts::ui (10.0f, true));
        g.drawText (master ? "THE KIT'S MASTER: after every pad, Punish and Twist" : "THIS PAD'S EFFECTS: after its filter and EQ, in order",
                    getLocalBounds().removeFromTop (26).withTrimmedLeft (36), juce::Justification::centredLeft);
    }
    void resized() override
    {
        auto r = getLocalBounds();
        auto head = r.removeFromTop (26);
        diceAll.setBounds (head.removeFromLeft (28).withSizeKeepingCentre (26, 26));
        if (master) chainBtn.setBounds (head.removeFromRight (150));
        r.removeFromTop (8);
        if (master)
        {
            // two by two
            auto top = r.removeFromTop ((r.getHeight() - 8) / 2);
            r.removeFromTop (8);
            const int w = (r.getWidth() - 8) / 2;
            slots[0]->setBounds (top.removeFromLeft (w)); top.removeFromLeft (8); slots[1]->setBounds (top);
            slots[2]->setBounds (r.removeFromLeft (w)); r.removeFromLeft (8); slots[3]->setBounds (r);
        }
        else
        {
            for (int i = 0; i < slots.size(); ++i)
            {
                slots[i]->setBounds (r.removeFromTop ((r.getHeight() - 8 * (slots.size() - 1 - i)) / (slots.size() - i)));
                r.removeFromTop (8);
            }
        }
    }

private:
    KitsmithEditor& ed;
    const bool master;
    juce::OwnedArray<FxSlot> slots;
    IconButton diceAll { "Roll", icons::dice() };
    juce::TextButton chainBtn;
};

//==============================================================================
namespace
{
/** Beside the sample chooser: listen before you choose (play, stop, and auto-play as you move through). */
class SamplePreview : public juce::FilePreviewComponent
{
public:
    explicit SamplePreview (KitsmithProcessor& p) : proc (p)
    {
        play.onClick = [this] { if (file.existsAsFile()) proc.preview (file.getFullPathName()); };
        stop.onClick = [this] { proc.preview ({}); };
        autoPlay.setClickingTogglesState (true);
        autoPlay.setToggleState (true, juce::dontSendNotification);
        autoPlay.setTooltip ("Play each sample as you select it");
        for (auto* b : { &play, &stop, &autoPlay }) addAndMakeVisible (b);
        setSize (190, 120);
    }
    ~SamplePreview() override { proc.preview ({}); }
    void selectedFileChanged (const juce::File& f) override
    {
        file = f;
        repaint();
        if (autoPlay.getToggleState() && f.existsAsFile()) proc.preview (f.getFullPathName());
    }
    void paint (juce::Graphics& g) override
    {
        g.setColour (col::muted);
        g.setFont (Fonts::ui (11.0f, true));
        g.drawText ("LISTEN", getLocalBounds().removeFromTop (20).reduced (8, 0), juce::Justification::centredLeft);
        g.setColour (col::text);
        g.setFont (Fonts::ui (11.0f));
        g.drawFittedText (file.existsAsFile() ? file.getFileName() : juce::String ("Select a sample"), getLocalBounds().withTrimmedTop (84).reduced (8, 0), juce::Justification::topLeft, 2);
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (8).withTrimmedTop (16);
        auto row = r.removeFromTop (28);
        play.setBounds (row.removeFromLeft (56)); row.removeFromLeft (4);
        stop.setBounds (row.removeFromLeft (56));
        r.removeFromTop (6);
        autoPlay.setBounds (r.removeFromTop (26).withWidth (116));
    }

private:
    KitsmithProcessor& proc;
    juce::File file;
    juce::TextButton play { "Play" }, stop { "Stop" }, autoPlay { "Auto-play" };
};
}

//==============================================================================
//==============================================================================
/** The pages - Sound, Layers, Pad FX, Master FX - each with its own dice (rolls just that part of the pad, or the
    master) and lock (keeps the kit and pad dice off it). */
class KitsmithEditor::SectionBar : public juce::Component, public juce::TooltipClient
{
public:
    explicit SectionBar (KitsmithEditor& e) : ed (e) {}
    juce::Rectangle<float> tabR (int i) const { const float w = (float) getWidth() / 4.0f; return { w * (float) i, 0.0f, w - 62.0f, (float) getHeight() }; }
    juce::Rectangle<float> glyphR (int i, int g) const { auto t = tabR (i); return { t.getRight() + 4.0f + (float) g * 28.0f, 2.0f, 26.0f, (float) getHeight() - 4.0f }; }
    void paint (juce::Graphics& g) override
    {
        const char* names[] { "SOUND", "LAYERS", "PAD FX", "MASTER FX" };
        for (int i = 0; i < 4; ++i)
        {
            auto t = tabR (i);
            const bool on = ed.tab == i;
            g.setColour (on ? accentRef() : (hoverTab == i ? col::raised.brighter (0.08f) : col::raised));
            g.fillRoundedRectangle (t, 7.0f);
            if (! on) { g.setColour (col::line2); g.drawRoundedRectangle (t.reduced (0.5f), 7.0f, 1.0f); }
            g.setColour (on ? juce::Colour (0xff0B0D10) : col::text);
            g.setFont (Fonts::ui (11.0f, true).withExtraKerningFactor (0.05f));
            g.drawText (names[i], t, juce::Justification::centred);
            const bool lk = ed.proc.isSectionLocked (ed.selected, i);
            icons::drawGlyphButton (g, glyphR (i, 0), icons::Dice, false, hoverTab == i && hoverGlyph == 0, false, accentRef(), ! lk);
            icons::drawGlyphButton (g, glyphR (i, 1), lk ? icons::LockClosed : icons::LockOpen, false, hoverTab == i && hoverGlyph == 1, false, icons::glyphColour (icons::LockOpen));
        }
    }
    void hitAt (juce::Point<float> p, int& t, int& gl) const
    {
        t = gl = -1;
        for (int i = 0; i < 4; ++i)
        {
            if (tabR (i).contains (p)) { t = i; return; }
            for (int k = 0; k < 2; ++k) if (glyphR (i, k).contains (p)) { t = i; gl = k; return; }
        }
    }
    void mouseMove (const juce::MouseEvent& e) override { int t, gl; hitAt (e.position, t, gl); if (t != hoverTab || gl != hoverGlyph) { hoverTab = t; hoverGlyph = gl; repaint(); } }
    void mouseExit (const juce::MouseEvent&) override { hoverTab = hoverGlyph = -1; repaint(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        int t, gl; hitAt (e.position, t, gl);
        if (t < 0) return;
        if (gl < 0) { ed.showTab (t); return; }
        if (gl == 1) { ed.proc.setSectionLocked (ed.selected, t, ! ed.proc.isSectionLocked (ed.selected, t)); repaint(); return; }
        if (ed.proc.isSectionLocked (ed.selected, t)) { ed.say ("That part is locked"); return; }
        ed.say (ed.proc.diceSection (ed.selected, t, t == 1 ? 1.0f : ed.diceAmount()));
        ed.showTab (t);
        ed.selectPad (ed.selected);
        if (t != 3) ed.proc.audition (ed.proc.getPad (ed.selected).note, 0.85f);
    }
    juce::String getTooltip() override
    {
        const char* what[] { "this pad's settings (as far as the Dice range says)", "a new sound in each of this pad's unlocked layers",
                             "this pad's effects (its locked slots stay)", "the kit's master effects (locked slots stay)" };
        if (hoverTab < 0) return {};
        if (hoverGlyph == 0) return juce::String ("Roll ") + what[hoverTab];
        if (hoverGlyph == 1) return hoverTab == 3 ? "Lock the master effects: the kit dice leave them alone" : "Lock this part of the pad: the kit and pad dice leave it alone";
        return {};
    }
private:
    KitsmithEditor& ed;
    int hoverTab = -1, hoverGlyph = -1;
};

//==============================================================================
/** BROWSE: every kit by category and tags (genre, mood, character, intensity, style), a search, favourites;
    click a kit to load it. While a filter is set the kit and pad dice breed from the kits it lets through. */
class KitsmithEditor::BrowsePanel : public juce::Component, public juce::TooltipClient
{
public:
    explicit BrowsePanel (KitsmithEditor& e) : ed (e)
    {
        search.setTextToShowWhenEmpty ("Search kits, tags, moods...", col::dim);
        search.setText (ed.proc.browserFilter.search, juce::dontSendNotification);
        search.onTextChange = [this] { ed.proc.browserFilter.search = search.getText().trim(); refilter(); };
        addAndMakeVisible (search);
        follow.setClickingTogglesState (true);
        follow.setToggleState (ed.proc.diceFollowsBrowser, juce::dontSendNotification);
        follow.setColour (juce::TextButton::buttonOnColourId, accentRef().withAlpha (0.8f));
        follow.setTooltip ("On: the kit and pad dice breed new kits from the kits this filter lets through (their sounds, effects and master chains)");
        follow.onClick = [this] { ed.proc.diceFollowsBrowser = follow.getToggleState(); repaint(); };
        addAndMakeVisible (follow);
        roll.setColour (juce::TextButton::buttonColourId, accentRef().withAlpha (0.25f));
        roll.setTooltip ("A new kit bred from the kits shown (locked pads stay)");
        roll.onClick = [this]
        {
            const bool was = ed.proc.diceFollowsBrowser;
            ed.proc.diceFollowsBrowser = true;
            ed.say ("Rolling...");
            ed.say (ed.proc.browserFilter.isEmpty() ? ed.proc.diceKit() : ed.proc.diceKit());
            ed.proc.diceFollowsBrowser = was;
            ed.selectPad (ed.selected);
            repaint();
        };
        addAndMakeVisible (roll);
        clear.setTooltip ("Clear the filter");
        clear.onClick = [this] { ed.proc.browserFilter = {}; search.setText ({}, juce::dontSendNotification); refilter(); };
        addAndMakeVisible (clear);
        refilter();
    }

    void refilter()
    {
        shown = kit::filterKits (ed.proc.browserFilter);
        scroll = juce::jlimit (0, juce::jmax (0, (int) shown.size() * rowH - listR.getHeight()), scroll);
        repaint();
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (4);
        auto top = r.removeFromTop (30);
        search.setBounds (top.removeFromLeft (juce::jmin (300, top.getWidth() / 2)));
        top.removeFromLeft (8);
        clear.setBounds (top.removeFromLeft (54));
        roll.setBounds (top.removeFromRight (170));
        top.removeFromRight (8);
        follow.setBounds (top.removeFromRight (150));
        r.removeFromTop (8);
        chipsR = r.removeFromTop (juce::jmin (160, r.getHeight() / 3));
        r.removeFromTop (6);
        detailR = r.removeFromBottom (92);
        r.removeFromBottom (6);
        listR = r;
        refilter();
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (col::panel);
        hits.clear();
        auto& f = ed.proc.browserFilter;
        // the chips: categories, then the tag tabs and their tags
        auto c = chipsR;
        int x = c.getX(), y = c.getY();
        auto chip = [&] (const juce::String& text, bool on, juce::Colour colr, std::function<void()> click, bool small = false)
        {
            const int w = juce::GlyphArrangement::getStringWidthInt (Fonts::ui (small ? 10.5f : 11.0f, true), text) + 18, h = small ? 20 : 22;
            if (x + w > c.getRight()) { x = c.getX(); y += h + 5; }
            juce::Rectangle<int> rr (x, y, w, h);
            g.setColour (on ? colr.withAlpha (0.85f) : col::raised);
            g.fillRoundedRectangle (rr.toFloat(), 10.0f);
            g.setColour (on ? colr : col::line2);
            g.drawRoundedRectangle (rr.toFloat().reduced (0.5f), 10.0f, 1.0f);
            g.setColour (on ? col::bg : col::text);
            g.setFont (Fonts::ui (small ? 10.5f : 11.0f, true));
            g.drawText (text, rr, juce::Justification::centred);
            hits.push_back ({ rr, std::move (click) });
            x += w + 5;
        };
        chip ("All", f.category.isEmpty() && ! f.favourites, accentRef(), [this] { ed.proc.browserFilter.category = {}; ed.proc.browserFilter.favourites = false; refilter(); });
        chip (juce::String::fromUTF8 ("\xe2\x98\x85 Favourites"), f.favourites, col::warn, [this] { ed.proc.browserFilter.favourites = ! ed.proc.browserFilter.favourites; refilter(); });
        for (auto& cat : kit::libraryCategories())
            chip (cat, f.category == cat, accentRef(), [this, cat] { auto& ff = ed.proc.browserFilter; ff.category = ff.category == cat ? juce::String() : cat; refilter(); });
        x = c.getX(); y += 30;
        const auto& groups = kit::kitTagGroups();
        for (int gi = 0; gi < (int) groups.size(); ++gi)
        {
            int n = 0;
            for (auto& t : groups[(size_t) gi].second) if (f.tags.contains (t)) ++n;
            chip (groups[(size_t) gi].first.toUpperCase() + (n > 0 ? " (" + juce::String (n) + ")" : juce::String()), gi == tagGroup, col::muted, [this, gi] { tagGroup = gi; repaint(); }, true);
        }
        x = c.getX(); y += 26;
        for (auto& t : groups[(size_t) juce::jlimit (0, (int) groups.size() - 1, tagGroup)].second)
            chip (t, f.tags.contains (t), col::claude, [this, t] { auto& tg = ed.proc.browserFilter.tags; if (tg.contains (t)) tg.removeString (t); else tg.add (t); refilter(); }, true);

        // the kits
        g.setColour (col::card);
        g.fillRoundedRectangle (listR.toFloat(), 6.0f);
        {
            juce::Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (listR);
            const auto& lib = kit::kitLibrary();
            for (int i = scroll / rowH; i < (int) shown.size(); ++i)
            {
                juce::Rectangle<int> row (listR.getX(), listR.getY() + i * rowH - scroll, listR.getWidth(), rowH);
                if (row.getY() > listR.getBottom()) break;
                const auto& k = lib[(size_t) shown[(size_t) i]];
                const bool current = k.name == ed.proc.kitName, hot = i == hover;
                if (current || hot) { g.setColour (current ? accentRef().withAlpha (0.18f) : col::line2); g.fillRect (row.reduced (2, 1)); }
                auto in = row.reduced (10, 0);
                // the star
                auto star = in.removeFromLeft (20);
                const bool fav = kit::kitFavourites().contains (k.name);
                g.setColour (fav ? col::warn : col::dim);
                g.setFont (Fonts::ui (13.0f));
                g.drawText (juce::String::fromUTF8 (fav ? "\xe2\x98\x85" : "\xe2\x98\x86"), star, juce::Justification::centredLeft);
                hits.push_back ({ star.withHeight (rowH).withY (row.getY()), [this, name = k.name] { kit::toggleKitFavourite (name); refilter(); } });
                g.setColour (current ? accentRef() : col::bright);
                g.setFont (Fonts::ui (12.5f, true));
                g.drawText (k.name, in.removeFromLeft (180), juce::Justification::centredLeft, true);
                g.setColour (col::muted);
                g.setFont (Fonts::ui (11.0f));
                g.drawText (k.category, in.removeFromLeft (130), juce::Justification::centredLeft, true);
                // intensity: five bars
                auto bars = in.removeFromRight (50).withSizeKeepingCentre (50, 10);
                static const juce::StringArray levels { "Soft", "Moderate", "Strong", "Heavy", "Extreme" };
                const int lv = levels.indexOf (k.intensity) + 1;
                for (int b = 0; b < 5; ++b)
                {
                    g.setColour (b < lv ? (b >= 3 ? col::rec : accentRef()) : col::line2);
                    g.fillRect (bars.getX() + b * 10, bars.getY() + (4 - b) * 2, 7, 2 + b * 2);
                }
                in.removeFromRight (8);
                g.setColour (col::dim);
                g.setFont (Fonts::ui (10.5f));
                g.drawText (k.style + "  -  " + (k.genre.joinIntoString (", ") + "  " + k.character.joinIntoString (", ")), in, juce::Justification::centredLeft, true);
            }
            if (shown.empty())
            {
                g.setColour (col::muted);
                g.setFont (Fonts::ui (13.0f));
                g.drawText ("No kits match. Take a tag off, or clear the filter.", listR, juce::Justification::centred);
            }
        }
        // the one under the mouse (or the current kit)
        g.setColour (col::card);
        g.fillRoundedRectangle (detailR.toFloat(), 6.0f);
        const auto& lib = kit::kitLibrary();
        const int di = hover >= 0 && hover < (int) shown.size() ? shown[(size_t) hover] : kit::findKitInfo (ed.proc.kitName);
        auto d = detailR.reduced (12, 8);
        if (di >= 0)
        {
            const auto& k = lib[(size_t) di];
            g.setColour (col::bright);
            g.setFont (Fonts::ui (15.0f, true));
            g.drawText (k.name, d.removeFromTop (20), juce::Justification::centredLeft);
            g.setColour (col::text);
            g.setFont (Fonts::ui (12.0f));
            g.drawFittedText (k.description, d.removeFromTop (34), juce::Justification::topLeft, 2);
            g.setColour (col::claude);
            g.setFont (Fonts::ui (10.5f, true));
            g.drawFittedText (k.allTags().joinIntoString ("  /  "), d, juce::Justification::topLeft, 2);
        }
        // the count and what the dice follow
        g.setColour (col::muted);
        g.setFont (Fonts::ui (10.5f));
        const juce::String what = f.isEmpty() ? juce::String ("every kit") : f.describe();
        g.drawText (juce::String ((int) shown.size()) + " kits  -  " + (ed.proc.diceFollowsBrowser && ! f.isEmpty() ? "the dice breed from " + what : "showing " + what),
                    detailR.reduced (12, 6).removeFromBottom (14), juce::Justification::centredRight);
    }

    int rowAt (juce::Point<int> p) const
    {
        if (! listR.contains (p)) return -1;
        const int i = (p.y - listR.getY() + scroll) / rowH;
        return i < (int) shown.size() ? i : -1;
    }
    void mouseMove (const juce::MouseEvent& e) override { const int h = rowAt (e.getPosition()); if (h != hover) { hover = h; repaint(); } }
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        scroll = juce::jlimit (0, juce::jmax (0, (int) shown.size() * rowH - listR.getHeight()), scroll - juce::roundToInt (w.deltaY * 200.0f));
        repaint();
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        for (auto& [r, f] : hits) if (r.contains (e.getPosition())) { auto fn = f; fn(); return; }
        const int i = rowAt (e.getPosition());
        if (i < 0) return;
        const auto name = kit::kitLibrary()[(size_t) shown[(size_t) i]].name;
        ed.say ("Loading " + name + "...");
        juce::Component::SafePointer<BrowsePanel> safe (this);
        juce::MessageManager::callAsync ([safe, idx = shown[(size_t) i], name]
        {
            if (safe == nullptr) return;
            safe->ed.proc.loadLibraryKit (idx);
            safe->ed.say (name + ": " + kit::kitLibrary()[(size_t) idx].description);
            safe->ed.selectPad (safe->ed.selected);
            safe->ed.proc.audition (safe->ed.proc.getPad (0).note, 0.9f);
            safe->repaint();
        });
    }
    juce::String getTooltip() override
    {
        const int i = rowAt (getMouseXYRelative());
        return i >= 0 ? juce::String ("Click to load (the star: favourite)") : juce::String();
    }

    KitsmithEditor& ed;
    juce::TextEditor search;
    juce::TextButton follow { "DICE FOLLOW" }, roll { "ROLL FROM THESE" }, clear { "CLEAR" };
    std::vector<int> shown;
    int scroll = 0, hover = -1, tagGroup = 0;
    static constexpr int rowH = 26;
    juce::Rectangle<int> chipsR, listR, detailR;
    std::vector<std::pair<juce::Rectangle<int>, std::function<void()>>> hits;
};

KitsmithEditor::KitsmithEditor (KitsmithProcessor& p) : juce::AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (tracksmithLookAndFeel());
    // the header: the kit, its dice, its five knobs, the split
    makeDropdown (kitBtn);
    kitBtn.setTooltip ("Kits: designed, hybrid and classic, yours; save this one; the master chains");
    kitBtn.onClick = [this] { kitMenu(); };
    for (auto* b : { &diceKit, &dicePiece }) b->glyph = icons::Dice;
    lockBtn.glyph = icons::LockOpen;
    lockBtn.on = col::warn;
    diceKit.setTooltip ("Roll a whole new kit (locked pads stay). The kit menu sets what kind: designed, hybrid or classic");
    diceKit.onClick = [this] { say ("Rolling..."); say (proc.diceKit()); selectPad (selected); };
    multiOut.setClickingTogglesState (true);
    multiOut.setTooltip ("Give the pads their own mixer channels, named after them (they fold under the kit)");
    multiOut.onClick = [this] { proc.setMultiOut (multiOut.getToggleState()); say (multiOut.getToggleState() ? "Each group of pads now has its own mixer channel" : "Everything plays through the kit's main output"); };
    struct KDef { juce::RangedAudioParameter* prm; const char* name; const char* tip; };
    const KDef kdefs[] { { proc.volume, "Volume", "The whole kit's level" }, { proc.tune, "Tune", "The whole kit up or down" },
                         { proc.decay, "Length", "Every pad's length at once: shorter, tighter hits, or longer ones" },
                         { proc.punish, "Punish", "A crushed, compressed copy of the kit underneath it: weight and aggression" },
                         { proc.twist, "Twist", "Movement: each hit dives in pitch and throws a resonant filter open that falls back" } };
    for (int i = 0; i < 5; ++i)
    {
        auto& k = kitKnobs[(size_t) i];
        bindPadKnob (k, kdefs[i].prm, kdefs[i].name, i >= 3 ? col::rec.withSaturation (0.7f) : accentRef());
        if (i == 2) k.format = [] (double v) { return juce::String (v, 2) + "x"; };
        auto* prm = kdefs[i].prm;
        k.onValueChange = [prm, &k] { prm->setValueNotifyingHost (prm->convertTo0to1 ((float) k.getValue())); };
        k.setTooltip (juce::String (kdefs[i].tip));
        addAndMakeVisible (k);
    }
    // the pad's head
    playBtn.setTooltip ("Play this pad");
    playBtn.onClick = [this] { proc.audition (proc.getPad (selected).note, 0.9f); };
    dicePiece.onClick = [this] { say (proc.dicePiece (selected)); selectedLayer = 0; proc.audition (proc.getPad (selected).note, 0.85f); };
    diceSet.icon = icons::faders();
    diceSet.setTooltip ("Roll this pad's settings as far as the Dice range says (Shift: every unlocked pad)");
    diceSet.onClick = [this]
    {
        const bool all = juce::ModifierKeys::currentModifiers.isShiftDown();
        proc.diceSettings (all ? -1 : selected, diceAmount());
        say (all ? "New settings for every unlocked pad" : "New settings for " + proc.getPad (selected).name);
        proc.audition (proc.getPad (selected).note, 0.85f);
    };
    diceRange.choices = { "Subtle", "Medium", "Wild", "Fresh" };
    diceRange.colour = accentRef();
    diceRange.setRangeFrom (0.0f, 3.0f, 1.0f, 0.0f, 1.0f);
    diceRange.setValue (1.0, juce::dontSendNotification);
    diceRange.setTooltip ("How far the settings dice move a pad: Subtle (a nudge) .. Fresh (all new settings)");
    dicePiece.setTooltip ("Roll every sound on this pad (its locked layers stay)");
    muteBtn.glyph = icons::Mute; muteBtn.on = icons::glyphColour (icons::Mute);
    soloBtn.glyph = icons::Solo; soloBtn.on = icons::glyphColour (icons::Solo);
    muteBtn.setTooltip ("Mute this pad");
    soloBtn.setTooltip ("Solo this pad (only soloed pads sound)");
    muteBtn.onClick = [this] { padGlyph (selected, 2); };
    soloBtn.onClick = [this] { padGlyph (selected, 3); };
    lockBtn.setTooltip ("Lock this pad: the kit dice leave it alone");
    lockBtn.onClick = [this] { padGlyph (selected, 1); };
    sectionBar = std::make_unique<SectionBar> (*this);
    browsePanel = std::make_unique<BrowsePanel> (*this);
    addChildComponent (*browsePanel);
    browseBtn.setClickingTogglesState (true);
    browseBtn.setColour (juce::TextButton::buttonOnColourId, accentRef().withAlpha (0.85f));
    browseBtn.setTooltip ("The library: every kit by category, genre, mood and character (the dice can follow it)");
    browseBtn.onClick = [this] { showBrowser (browseBtn.getToggleState()); };
    addAndMakeVisible (browseBtn);
    for (auto* c : std::initializer_list<juce::Component*> { &kitBtn, &diceKit, &multiOut, &playBtn, &diceRange, &dicePiece, &lockBtn, &muteBtn, &soloBtn, sectionBar.get() })
        addAndMakeVisible (c);
    tabs.onChange = [this] (int t) { showTab (t); };
    for (auto* b : tabs.buttons) b->setColour (juce::TextButton::buttonOnColourId, accentRef().withAlpha (0.85f));
    wave = std::make_unique<WaveEnv> (*this);
    soundPage = std::make_unique<SoundPage> (*this);
    layersPage = std::make_unique<LayersPage> (*this);
    padFxPage = std::make_unique<FxPage> (*this, false);
    masterPage = std::make_unique<FxPage> (*this, true);
    addAndMakeVisible (*wave);
    for (auto* c : std::initializer_list<juce::Component*> { soundPage.get(), layersPage.get(), padFxPage.get(), masterPage.get() }) addChildComponent (c);
    // on its own (standalone, a DAW) there's no mixer to split to
    multiOut.setVisible (KitsmithProcessor::onMultiOut() != nullptr);
    setSize (kW, kH);
    showTab (0);
    selectPad (0);
    startTimerHz (24);
}

KitsmithEditor::~KitsmithEditor() { proc.preview ({}); setLookAndFeel (nullptr); }

float KitsmithEditor::diceAmount() const
{
    static const float a[] { 0.15f, 0.4f, 0.7f, 1.0f };
    return a[juce::jlimit (0, 3, juce::roundToInt (diceRange.getValue()))];
}

void KitsmithEditor::showTab (int t)
{
    tab = juce::jlimit (0, 3, t);
    tabs.setSelected (tab);
    if (sectionBar != nullptr) sectionBar->repaint();
    soundPage->setVisible (tab == 0);
    layersPage->setVisible (tab == 1);
    padFxPage->setVisible (tab == 2);
    masterPage->setVisible (tab == 3);
    resized();
}

juce::Rectangle<int> KitsmithEditor::padArea (int i) const
{
    auto r = juce::Rectangle<int> (14, kHeaderH + 12, kPadW - 22, getHeight() - kHeaderH - 46);
    const int w = r.getWidth() / 4, h = r.getHeight() / 4;
    return { r.getX() + (i % 4) * w, r.getBottom() - (i / 4 + 1) * h, w - 8, h - 8 };   // pad 1 bottom-left
}

int KitsmithEditor::padAt (juce::Point<int> p) const
{
    for (int i = 0; i < K::numPads; ++i) if (padArea (i).contains (p)) return i;
    return -1;
}

void KitsmithEditor::selectPad (int p)
{
    if (p != selected) selectedLayer = 0;
    selected = juce::jlimit (0, K::numPads - 1, p);
    layersPage->rebuild();
    syncControls();
    padFxPage->sync();
    repaint();
}

void KitsmithEditor::syncControls()
{
    auto& pad = proc.getPad (selected);
    juce::RangedAudioParameter* kp[] { proc.volume, proc.tune, proc.decay, proc.punish, proc.twist };
    for (int i = 0; i < 5; ++i)
        if (! kitKnobs[(size_t) i].isMouseButtonDown()) kitKnobs[(size_t) i].setValue (kp[i]->convertFrom0to1 (kp[i]->getValue()), juce::dontSendNotification);
    muteBtn.setToggleState (pad.value (K::pMute) > 0.5f, juce::dontSendNotification);
    soloBtn.setToggleState (proc.isSolo (selected), juce::dontSendNotification);
    sectionBar->repaint();
    lockBtn.setToggleState (proc.isLocked (selected), juce::dontSendNotification);
    lockBtn.glyph = proc.isLocked (selected) ? icons::LockClosed : icons::LockOpen;
    lockBtn.repaint();
    multiOut.setToggleState (proc.isMultiOut(), juce::dontSendNotification);
    kitBtn.setButtonText (proc.kitName);
    if (soundPage->isVisible()) soundPage->sync();
    if (layersPage->isVisible()) layersPage->sync();
    if (padFxPage->isVisible()) padFxPage->sync();
    if (masterPage->isVisible()) masterPage->sync();
}

void KitsmithEditor::timerCallback()
{
    if (proc.version.load() != lastVersion)
    {
        lastVersion = proc.version.load();
        if (layersPage->ownEdit != lastVersion) layersPage->rebuild();
        const int n = (int) proc.getLayers (selected).size();
        if (selectedLayer >= n) selectedLayer = 0;
        wave->repaint();
        repaint();
    }
    syncControls();
    for (int i = 0; i < K::numPads; ++i)
        flash[(size_t) i] = juce::jmax (flash[(size_t) i] * 0.82f, juce::jlimit (0.0f, 1.0f, proc.padPeak[(size_t) i].exchange (0.0f) * 1.5f));
    repaint (0, kHeaderH, kPadW, getHeight() - kHeaderH);
    wave->repaint();
    if (status.isNotEmpty() && juce::Time::getMillisecondCounter() - statusAt > 6000) { status.clear(); repaint(); }
}

void KitsmithEditor::paint (juce::Graphics& g)
{
    g.fillAll (col::panel);
    g.setColour (col::header);
    g.fillRect (0, 0, getWidth(), kHeaderH);
    g.setColour (col::line);
    g.fillRect (0, kHeaderH - 1, getWidth(), 1);
    {
        // the mark: four pads, in Kitsmith's colour, then the wordmark
        auto mark = juce::Rectangle<float> (18.0f, (float) kHeaderH * 0.5f - 10.0f, 20.0f, 20.0f);
        g.setColour (accentRef());
        g.drawRoundedRectangle (mark, 4.0f, 1.6f);
        for (int k = 0; k < 4; ++k)
            g.fillRoundedRectangle (mark.getX() + 4.0f + (float) (k % 2) * 7.0f, mark.getY() + 4.0f + (float) (k / 2) * 7.0f, 5.0f, 5.0f, 1.0f);
        g.setColour (col::bright);
        g.setFont (Fonts::wordmark (15.0f));
        g.drawText ("KITSMITH", 46, 0, 130, kHeaderH, juce::Justification::centredLeft);
        g.setColour (col::muted);
        g.setFont (Fonts::ui (9.5f, true));
        g.drawText ("KIT", kitBtn.getX() - 34, kitBtn.getY(), 30, kitBtn.getHeight(), juce::Justification::centredRight);
        // a hairline between the kit's knobs and the macros
        g.setColour (col::line2);
        g.drawVerticalLine (kitKnobs[3].getX() - 6, 12.0f, (float) kHeaderH - 12.0f);
    }

    for (int i = 0; i < K::numPads; ++i)
    {
        auto r = padArea (i).toFloat();
        const auto c = kitPadColour (proc, i);
        auto& pad = proc.getPad (i);
        const bool muted = pad.value (K::pMute) > 0.5f;
        g.setColour (c.withAlpha (0.07f + 0.45f * flash[(size_t) i]));
        g.fillRoundedRectangle (r, 9.0f);
        g.setColour (i == dropPad ? col::bright : i == selected ? c : c.withAlpha (0.3f));
        g.drawRoundedRectangle (r.reduced (0.75f), 9.0f, i == selected || i == dropPad ? 2.0f : 1.0f);
        // a strip of the pad's kind colour along the top, then its name, note and effects, the sound, and
        // dice, lock, mute and solo along the foot
        g.setColour (c.withAlpha (muted ? 0.3f : 0.9f));
        g.fillRoundedRectangle (r.reduced (10.0f, 0.0f).withHeight (2.5f).translated (0.0f, 1.0f), 1.0f);
        auto in = r.reduced (8.0f, 6.0f);
        g.setColour (muted ? col::dim : col::bright);
        g.setFont (Fonts::ui (12.5f, true));
        g.drawText (pad.name, in.removeFromTop (16.0f), juce::Justification::centredLeft, true);
        const int out = juce::roundToInt (pad.value (K::pOut));
        int fx = 0;
        for (int k = 0; k < K::numPadFx; ++k) if (proc.padFx (i, k).type.load() != kit::Fx::Off) ++fx;
        juce::String info = juce::MidiMessage::getMidiNoteName (pad.note, true, true, 3) + " " + juce::String (pad.note);
        if (fx > 0) info << "  fx" << fx;
        if (out > 0) info << "  >" << out;
        g.setColour (col::dim);
        g.setFont (Fonts::mono (9.5f));
        g.drawText (info, in.removeFromTop (13.0f), juce::Justification::centredLeft, true);
        in.removeFromBottom (padStripH (i));
        auto layers = proc.getLayers (i);
        if (! layers.empty() && layers[0].sample != nullptr)
            drawThumb (g, in.reduced (0.0f, 3.0f), layers[0].sample->thumb, c.withAlpha (muted ? 0.25f : 0.6f));
        icons::drawGlyphStrip (g, padStrip (i), proc.isLocked (i), muted, proc.isSolo (i), hoverPad == i ? hoverGlyph : -1);
    }

    // the selected pad's name
    auto& pad = proc.getPad (selected);
    g.setColour (kitPadColour (proc, selected));
    g.setFont (Fonts::ui (18.0f, true));
    g.drawText (pad.name, padHead.withTrimmedLeft (34), juce::Justification::centredLeft);
    if (status.isNotEmpty())
    {
        g.setColour (col::ok);
        g.setFont (Fonts::ui (12.0f));
        g.drawText (status, 16, getHeight() - 26, kPadW - 24, 18, juce::Justification::centredLeft, true);
    }
}

void KitsmithEditor::resized()
{
    auto top = juce::Rectangle<int> (0, 0, getWidth(), kHeaderH).reduced (14, 8);
    top.removeFromLeft (170);
    {
        auto k = top.removeFromLeft (290);
        k.removeFromLeft (36);   // the KIT label, beside the menu
        kitBtn.setBounds (k.removeFromLeft (220).withSizeKeepingCentre (220, 30));
        k.removeFromLeft (6);
        diceKit.setBounds (k.removeFromLeft (30).withSizeKeepingCentre (28, 28));
    }
    browseBtn.setBounds (top.removeFromLeft (86).withSizeKeepingCentre (80, 28));
    multiOut.setBounds (top.removeFromRight (118).withSizeKeepingCentre (118, 28));
    top.removeFromRight (16);
    for (int i = 4; i >= 0; --i)
    {
        kitKnobs[(size_t) i].setBounds (top.removeFromRight (58));
        if (i == 3) top.removeFromRight (12);
    }

    auto side = getLocalBounds().withTrimmedTop (kHeaderH).withTrimmedLeft (kPadW).reduced (12, 10);
    padHead = side.removeFromTop (40);
    {
        // play, the name ... the dice range, then dice, lock, mute, solo (always in that order)
        auto t = padHead;
        playBtn.setBounds (t.removeFromLeft (28).withSizeKeepingCentre (26, 26));
        for (auto* b : { &soloBtn, &muteBtn, &lockBtn, &dicePiece })
        {
            b->setBounds (t.removeFromRight (30).withSizeKeepingCentre (28, 28));
            t.removeFromRight (2);
        }
        t.removeFromRight (12);
        diceRange.setBounds (t.removeFromRight (62).withSizeKeepingCentre (62, 40));
    }
    side.removeFromTop (6);
    wave->setBounds (side.removeFromTop (200));
    side.removeFromTop (10);
    sectionBar->setBounds (side.removeFromTop (30));
    side.removeFromTop (10);
    for (auto* c : std::initializer_list<juce::Component*> { soundPage.get(), layersPage.get(), padFxPage.get(), masterPage.get() }) c->setBounds (side);
    if (browsePanel != nullptr) browsePanel->setBounds (getLocalBounds().withTrimmedTop (kHeaderH).withTrimmedLeft (kPadW).reduced (8, 8));
}

void KitsmithEditor::showBrowser (bool on)
{
    browseBtn.setToggleState (on, juce::dontSendNotification);
    browsePanel->setVisible (on);
    if (on) { browsePanel->toFront (false); browsePanel->refilter(); }
}

juce::Rectangle<float> KitsmithEditor::padStrip (int i) const
{
    auto r = padArea (i).toFloat().reduced (6.0f, 5.0f);
    return r.removeFromBottom ((float) padStripH (i)).removeFromRight (juce::jmin (r.getWidth(), 92.0f));
}

void KitsmithEditor::mouseMove (const juce::MouseEvent& e)
{
    const int p = padAt (e.getPosition());
    const int h = p >= 0 ? icons::glyphStripHit (padStrip (p), e.position) : -1;
    if (p != hoverPad || h != hoverGlyph) { hoverPad = p; hoverGlyph = h; repaint (0, kHeaderH, kPadW, getHeight() - kHeaderH); }
}

void KitsmithEditor::padGlyph (int p, int which)
{
    switch (which)
    {
        case 0:
            if (proc.isLocked (p)) { say (proc.getPad (p).name + " is locked"); break; }
            if (proc.isSectionLocked (p, K::SecLayers)) { say (proc.getPad (p).name + ": its layers are locked"); break; }
            say (proc.dicePiece (p));
            proc.audition (proc.getPad (p).note, 0.85f);
            break;
        case 1: proc.setLocked (p, ! proc.isLocked (p)); break;
        case 2: proc.setMuted (p, ! proc.isMuted (p)); break;
        case 3: proc.setSolo (p, ! proc.isSolo (p)); break;
        default: break;
    }
    syncControls();
    repaint();
}

void KitsmithEditor::mouseDown (const juce::MouseEvent& e)
{
    const int p = padAt (e.getPosition());
    if (p < 0) return;
    selectPad (p);
    if (e.mods.isPopupMenu()) { padMenu (p); return; }
    auto r = padArea (p);
    if (const int g = icons::glyphStripHit (padStrip (p), e.position); g >= 0) { padGlyph (p, g); return; }
    proc.audition (proc.getPad (p).note, juce::jlimit (0.25f, 1.0f, 1.0f - (float) (e.y - r.getY()) / (float) r.getHeight() * 0.7f));
}

void KitsmithEditor::addFiles (const juce::StringArray& files, int pad, bool add)
{
    juce::String err;
    if (proc.setSamples (pad, files, ! add, &err))
    {
        selectPad (pad);
        if (add) selectedLayer = (int) proc.getLayers (pad).size() - 1;
        proc.audition (proc.getPad (pad).note, 0.85f);
        say (proc.getPad (pad).name + ": " + proc.describePad (pad));
    }
    else say (err);
}

void KitsmithEditor::dropFiles (const juce::StringArray& files, int pad)
{
    setDropPad (-1);
    if (pad < 0) pad = selected;
    juce::StringArray audio;
    for (auto& f : files) if (juce::File (f).hasFileExtension ("wav;aif;aiff;flac;ogg;mp3")) audio.add (f);
    if (audio.isEmpty()) { say ("Kitsmith takes audio files (wav, aiff, flac, ogg, mp3)"); return; }
    if (proc.getLayers (pad).empty()) { addFiles (audio, pad, false); return; }
    // the pad has a sound already: replace it, or add a layer?
    juce::PopupMenu m;
    m.addSectionHeader (proc.getPad (pad).name + ": " + (audio.size() == 1 ? juce::File (audio[0]).getFileName() : juce::String (audio.size()) + " samples"));
    m.addItem (1, "Replace the pad's sound");
    m.addItem (2, audio.size() == 1 ? "Add as a new layer" : "Add as new layers");
    juce::Component::SafePointer<KitsmithEditor> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [safe, audio, pad] (int r)
    {
        if (safe != nullptr && r > 0) safe->addFiles (audio, pad, r == 2);
    });
}

void KitsmithEditor::filesDropped (const juce::StringArray& files, int x, int y)
{
    dropFiles (files, padAt ({ x, y }));
}

void KitsmithEditor::itemDropped (const SourceDetails& d)
{
    dropFiles ({ d.description.toString().fromFirstOccurrenceOf ("file|", false, false) }, padAt (d.localPosition));
}

void KitsmithEditor::chooseSamples (int pad, bool add)
{
    // the chooser that lets you listen first (play, stop, auto-play as you move through)
    chooser.reset();   // an earlier dialog goes before its preview panel does
    auto* pv = new SamplePreview (proc);
    previewPanel.reset (pv);
    chooser = std::make_unique<juce::FileChooser> (add ? "Add a layer to " + proc.getPad (pad).name : "Samples for " + proc.getPad (pad).name,
                                                   kit::Library::defaultFolder(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3", false);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectMultipleItems,
                          [this, pad, add] (const juce::FileChooser& fc)
                          {
                              proc.preview ({});
                              juce::StringArray files;
                              for (auto& f : fc.getResults()) files.add (f.getFullPathName());
                              if (! files.isEmpty()) addFiles (files, pad, add);
                          }, pv);
}

void KitsmithEditor::padMenu (int pad)
{
    juce::PopupMenu m;
    m.addSectionHeader (proc.getPad (pad).name);
    m.addItem (1, "Load samples (replace)...");
    m.addItem (2, "Add a layer...");
    m.addSeparator();
    m.addItem (3, "Roll its sound");
    m.addItem (4, "Roll its settings");
    m.addItem (7, "Roll its effects");
    m.addItem (5, "Lock (the dice leave it alone)", true, proc.isLocked (pad));
    m.addSeparator();
    m.addItem (6, "Reset its settings");
    m.addItem (8, "Clear its effects");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [this, pad] (int r)
    {
        if (r == 1) chooseSamples (pad, false);
        if (r == 2) chooseSamples (pad, true);
        if (r == 3) { say (proc.dicePiece (pad)); proc.audition (proc.getPad (pad).note, 0.85f); }
        if (r == 4) proc.diceSettings (pad, diceAmount());
        if (r == 5) proc.setLocked (pad, ! proc.isLocked (pad));
        if (r == 6)
            for (int k = 0; k < K::numPadParams; ++k)
                if (k != K::pOut && k != K::pChoke) { auto* prm = proc.getPad (pad).params[(size_t) k]; prm->setValueNotifyingHost (prm->getDefaultValue()); }
        if (r == 7) { proc.diceFx (pad, -1, 1.0f); proc.audition (proc.getPad (pad).note, 0.85f); }
        if (r == 8) for (int k = 0; k < K::numPadFx; ++k) proc.setFxType (pad, k, kit::Fx::Off);
        padFxPage->sync();
    });
}

void KitsmithEditor::kitMenu()
{
    juce::PopupMenu m;
    const auto factory = kit::factoryKits();
    // the built-in kits by kind: Rock, Metal, Pop & Punk, Indie, Industrial, Cinematic, Hybrid, Electronic
    for (auto& cat : kit::kitCategories())
    {
        juce::PopupMenu sub;
        bool any = false, current = false;
        for (int i = 0; i < factory.size(); ++i)
            if (kit::kitCategory (factory[i]) == cat)
            {
                juce::String label = factory[i];
                for (auto& d : kit::designedKits()) if (d.name == factory[i] && d.blurb.isNotEmpty()) label << "  -  " << d.blurb.upToFirstOccurrenceOf (":", false, false);
                sub.addItem (100 + i, label.substring (0, 90), true, proc.kitName == factory[i]);
                any = true; current = current || proc.kitName == factory[i];
            }
        if (any) m.addSubMenu (cat, sub, true, nullptr, current);
    }
    m.addSeparator();
    const auto files = K::kitsFolder().findChildFiles (juce::File::findFiles, false, "*.kitsmith");
    if (! files.isEmpty())
    {
        juce::PopupMenu yours;
        for (int i = 0; i < files.size(); ++i) yours.addItem (1000 + i, files[i].getFileNameWithoutExtension(), true, proc.kitName == files[i].getFileNameWithoutExtension());
        m.addSubMenu ("Your kits", yours);
    }
    m.addSeparator();
    juce::PopupMenu dice;
    dice.addItem (5, "Designed (recorded drums, processed)", true, proc.diceStyle == K::Designed);
    dice.addItem (4, "Hybrid (modelled)", true, proc.diceStyle == K::Hybrid);
    dice.addItem (3, "Classic (your samples, or synthesised)", true, proc.diceStyle == K::Classic);
    m.addSubMenu ("What the kit dice builds", dice);
    m.addItem (1, "Save this kit...");
    m.addItem (2, "Rescan sample folders (for the dice)");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (kitBtn), [this, factory, files] (int r)
    {
        if (r >= 1000 && r - 1000 < files.size()) { say (proc.loadKit (files[r - 1000]) ? "Loaded " + proc.kitName : juce::String ("Couldn't read that kit")); selectPad (selected); }
        else if (r >= 100) { proc.loadFactoryKit (factory[r - 100]); selectPad (selected); masterPage->sync(); padFxPage->sync(); say (factory[r - 100]); }
        else if (r >= 3 && r <= 5)
        {
            proc.diceStyle = r == 3 ? K::Classic : r == 4 ? K::Hybrid : K::Designed;
            say (juce::String ("The kit dice now builds ") + (r == 3 ? "classic" : r == 4 ? "hybrid" : "designed") + " kits");
        }
        else if (r == 2) say (juce::String ((int) kit::Library::entries (true).size()) + " samples found for the dice");
        else if (r == 1)
        {
            K::kitsFolder().createDirectory();
            chooser = std::make_unique<juce::FileChooser> ("Save kit", K::kitsFolder().getChildFile (proc.kitName.startsWith ("Dice") ? "My kit" : proc.kitName).withFileExtension ("kitsmith"), "*.kitsmith");
            chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                                  [this] (const juce::FileChooser& fc)
                                  {
                                      if (fc.getResult() != juce::File()) say (proc.saveKit (fc.getResult().withFileExtension ("kitsmith")) ? "Saved " + proc.kitName : juce::String ("Couldn't save there"));
                                  });
        }
    });
}

void KitsmithEditor::setAccent (juce::Colour c) { accentRef() = c; }

} // namespace ts
