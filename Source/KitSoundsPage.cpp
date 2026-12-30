#include "KitsmithEditor.h"
#include "KitSamples.h"

namespace ts::kitui
{
using K = KitsmithProcessor; using F = rig::RecordingFacts;
namespace
{
void drawPeaks (juce::Graphics& g, juce::Rectangle<float> r, const std::vector<float>& p, juce::Colour c) { const int n = (int) p.size(); if (n == 0) return; g.setColour (c); const float w = r.getWidth() / (float) n; for (int i = 0; i < n; ++i) { const float h = juce::jmax (1.5f, p[(size_t) i] * r.getHeight()); g.fillRect (r.getX() + (float) i * w, r.getCentreY() - h / 2, juce::jmax (1.0f, w - 0.7f), h); } }

/** The user's folder: sorted by what is in it. A loop can be cut up across the pads, or only lend its rhythm. */
class SoundsView : public Page
{
public:
    explicit SoundsView (KitsmithEditor& e) : Page (e), cards (*this), big (*this)
    {
        setOpaque (true); search.setTextToShowWhenEmpty ("Search your sounds", soft); search.setFont (Fonts::ui (13)); search.setIndents (11, 9); search.setColour (juce::TextEditor::backgroundColourId, col::card); search.setColour (juce::TextEditor::outlineColourId, col::line2); search.setColour (juce::TextEditor::focusedOutlineColourId, wave);
        search.onTextChange = [this] { refill(); }; search.onEscapeKey = [this] { search.clear(); }; addAndMakeVisible (search);
        const char* const names[] { "All", "Hits", "Loops", "Pulses", "Tones", "Noise" }; for (int i = 0; i < 6; ++i) { auto* p = kinds.add (new Press (names[i])); p->left = true; p->onClick = [this, i] { kind() = i - 1; refill(); }; addAndMakeVisible (p); }
        folder.onClick = [this] { choose(); }; again.onClick = [this] { rig::SoundFolder::get().rescan(); refill(); }; again.setTooltip ("Looks for what is new in the folder");
        slice.setTooltip ("Its drums on the pads, one of each, and its rhythm in the pattern to change as you like"); rhythm.setTooltip ("Plays what the loop plays, with the kit you have"); sounds.setTooltip ("Its drums on the pads; the pattern stays as it is");
        slice.onClick = [this] { ed.cutLoop (picked, K::Both); }; rhythm.onClick = [this] { ed.cutLoop (picked, K::OnlyRhythm); }; sounds.onClick = [this] { ed.cutLoop (picked, K::OnlySounds); };
        put.onClick = [this] { place (false); }; over.onClick = [this] { place (true); }; slice.lit = wave; slice.on = true;
        for (auto* p : { &folder, &again, &slice, &rhythm, &sounds, &put, &over }) addAndMakeVisible (p);
        addAndMakeVisible (big);
        view.setViewedComponent (&cards, false); view.setScrollBarsShown (true, false); view.setScrollBarThickness (8); addAndMakeVisible (view); rig::SoundFolder::get().rescan(); refill();
    }
    static int& kind() { static int k = -1; return k; }
    void choose()
    {
        chooser = std::make_unique<juce::FileChooser> ("The folder your sounds are in", rig::SoundFolder::get().folder());
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [s = juce::Component::SafePointer<SoundsView> (this)] (const juce::FileChooser& f) { if (s != nullptr && f.getResult().isDirectory()) { rig::SoundFolder::get().choose (f.getResult()); s->refill(); } });
    }
    juce::String source() const { return pieces != nullptr && juce::isPositiveAndBelow (piece, (int) pieces->slices.size()) && pieces->slices.size() > 1 ? pieces->slices[(size_t) piece].source (picked) : picked; }
    float gain() const { return pieces == nullptr || pieces->slices.empty() ? 0.0f : kit::levelFor (pieces->slices[(size_t) juce::jlimit (0, (int) pieces->slices.size() - 1, piece)]); }
    void place (bool add)
    {
        if (picked.isEmpty()) return; ed.proc.preview ({}); ed.proc.checkpoint(); juce::String err; if (! ed.proc.setSamples (ed.selected, { source() }, ! add, &err)) { ed.say (err); return; }
        const int n = (int) ed.proc.getLayers (ed.selected).size() - 1; auto l = ed.proc.getLayers (ed.selected)[(size_t) n]; l.gainDb = gain(); ed.proc.setLayer (ed.selected, n, l); if (! add) ed.proc.getPad (ed.selected).name = kit::shortName (picked); ed.layer = n; ed.rebuild(); ed.hit (ed.selected, 0.85f);
    }
    void pick (const juce::String& path) { picked = path; piece = -1; pieces = kit::piecesOf (path); if (pieces == nullptr) { ed.say ("Couldn't read that one"); picked.clear(); } else ed.proc.preview (path); resized(); repaint(); big.repaint(); cards.repaint(); }
    void refill()
    {
        auto& f = rig::SoundFolder::get(); turn = f.turn(); all = f.all(); shown.clear(); std::array<int, 6> n {}; const auto q = search.getText().trim();
        for (int i = 0; i < (int) all.size(); ++i) { const auto& e = all[(size_t) i]; ++n[0]; ++n[(size_t) (1 + (int) e.facts.kind)]; if ((kind() < 0 || kind() == (int) e.facts.kind) && (q.isEmpty() || (e.name + " " + e.facts.about()).containsIgnoreCase (q))) shown.push_back (i); }
        static const char* const names[] { "All", "Hits", "Loops", "Pulses", "Tones", "Noise" }; for (int i = 0; i < 6; ++i) { kinds[i]->text = juce::String (names[i]) + "   " + juce::String (n[(size_t) i]); kinds[i]->quiet = i - 1 != kind(); kinds[i]->repaint(); }
        resized(); repaint(); cards.repaint();
    }
    void build() override { if (turn != rig::SoundFolder::get().turn()) refill(); resized(); repaint(); }
    void tick() override { auto& f = rig::SoundFolder::get(); if (turn != f.turn()) refill(); if (f.busy()) repaint (14, 610, 236, 60); }

    struct Cards : juce::Component
    {
        explicit Cards (SoundsView& o) : page (o) {} SoundsView& page; int hover = -1;
        juce::Rectangle<float> at (int i) const { const float w = ((float) getWidth() - 16) / 3; return { (float) (i % 3) * (w + 8), (float) (i / 3) * 84.0f, w, 76 }; }
        void paint (juce::Graphics& g) override { for (int i = 0; i < (int) page.shown.size(); ++i) { const auto r = at (i); if (! r.toNearestInt().intersects (g.getClipBounds())) continue; const auto& e = page.all[(size_t) page.shown[(size_t) i]]; const bool on = e.path == page.picked; card (g, r, 8, on ? juce::Colour (0xff20262E) : i == hover ? col::raised : col::card); if (on) { g.setColour (sampleCol); g.drawRoundedRectangle (r.reduced (0.75f), 8, 1.5f); } drawPeaks (g, r.withTrimmedBottom (42).reduced (10, 6), e.facts.peaks, sampleCol.withAlpha (on ? 0.95f : 0.65f)); label (g, e.name, { r.getX() + 10, r.getBottom() - 42, r.getWidth() - 20, 18 }, 12, true, col::text); label (g, F::kindNames()[e.facts.kind].dropLastCharacters (e.facts.kind == F::Noise ? 0 : 1) + ", " + e.facts.about(), { r.getX() + 10, r.getBottom() - 23, r.getWidth() - 20, 16 }, 11, false, soft); } }
        int hit (juce::Point<float> p) const { for (int i = 0; i < (int) page.shown.size(); ++i) if (at (i).contains (p)) return i; return -1; }
        void mouseMove (const juce::MouseEvent& e) override { const int h = hit (e.position); if (h != hover) { hover = h; repaint(); } } void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
        void mouseUp (const juce::MouseEvent& e) override { if (const int h = hit (e.position); h >= 0 && ! e.mouseWasDraggedSinceMouseDown()) { const auto path = page.all[(size_t) page.shown[(size_t) h]].path; juce::MessageManager::callAsync ([s = juce::Component::SafePointer<SoundsView> (&page), path] { if (s != nullptr) s->pick (path); }); } }
    };
    /** The one that is chosen, with where it can be cut. */
    struct Big : juce::Component, juce::TooltipClient
    {
        explicit Big (SoundsView& o) : page (o) {} SoundsView& page;
        float x (int sample) const { return (float) getWidth() * (float) sample / (float) juce::jmax (1.0, page.pieces->facts.seconds * page.pieces->rate); }
        void paint (juce::Graphics& g) override
        {
            const auto r = getLocalBounds().toFloat(); card (g, r, 8, well); if (page.pieces == nullptr) return; const auto& s = page.pieces->slices;
            if (juce::isPositiveAndBelow (page.piece, (int) s.size()) && s.size() > 1) { g.setColour (sampleCol.withAlpha (0.22f)); g.fillRect (x (s[(size_t) page.piece].from), 0.0f, x (s[(size_t) page.piece].to) - x (s[(size_t) page.piece].from), r.getHeight()); }
            drawPeaks (g, r.reduced (0, 10), page.pieces->facts.peaks, sampleCol.withAlpha (0.85f)); if (s.size() > 1) { g.setColour (col::bright.withAlpha (0.5f)); for (auto& q : s) g.fillRect (x (q.from), 0.0f, 1.0f, r.getHeight()); }
        }
        void mouseDown (const juce::MouseEvent& e) override { if (page.pieces == nullptr) return; const auto& s = page.pieces->slices; page.piece = -1; if (s.size() > 1) for (int i = 0; i < (int) s.size(); ++i) if (e.position.x >= x (s[(size_t) i].from) && e.position.x < x (s[(size_t) i].to)) page.piece = i; page.ed.proc.preview (page.source()); page.resized(); page.repaint(); repaint(); }
        juce::String getTooltip() override { return page.pieces != nullptr && page.pieces->slices.size() > 1 ? "Click a piece to hear it and choose it" : "Click to hear it"; }
    };
    void paint (juce::Graphics& g) override
    {
        g.fillAll (col::bg); card (g, { 14, 12, 236, 702 }); card (g, { 930, 12, 336, 702 }); auto& f = rig::SoundFolder::get(); const bool none = f.folder() == juce::File();
        if (f.busy()) { label (g, "Listening to them", { 30, 618, 200, 18 }, 12, false, soft); card (g, { 30, 640, 204, 6 }, 3, well); card (g, { 30, 640, juce::jmax (6.0f, 204 * f.progress()), 6 }, 3, sampleCol); }
        else if (! none) label (g, f.folder().getFileName(), { 30, 648, 200, 18 }, 12, false, soft);
        if (shown.empty()) label (g, none ? "Choose the folder your sounds are in. They stay where they are." : f.busy() ? "One moment" : "Nothing here", { 264, 200, 652, 40 }, 14, false, soft, juce::Justification::centred);
        if (pieces == nullptr) { label (g, "Choose a sound to hear it, put it on a pad, or cut it up.", { 950, 40, 300, 40 }, 13, false, soft); return; }
        g.setColour (col::bright); g.setFont (Fonts::medium (17)); g.drawFittedText (juce::File (picked).getFileNameWithoutExtension(), { 950, 28, 296, 44 }, juce::Justification::topLeft, 2, 0.85f); label (g, pieces->facts.about(), { 950, 74, 296, 20 }, 12, true, sampleCol);
        const int n = (int) pieces->slices.size(); label (g, n > 1 ? piece >= 0 ? "Piece " + juce::String (piece + 1) + " of " + juce::String (n) + ": " + kit::pieceName (pieces->slices[(size_t) piece].piece) : juce::String (n) + " pieces. Click one to hear it." : juce::String ("One hit"), { 950, 226, 296, 20 }, 12, false, soft);
        if (n > 1) label (g, "The loop", { 950, 262, 200, 20 }, 13, true, col::bright); label (g, piece >= 0 && n > 1 ? "This piece" : "All of it", { 950, 440, 200, 20 }, 13, true, col::bright);
    }
    void resized() override
    {
        int y = 66; for (auto* k : kinds) { k->setBounds (24, y, 216, 33); y += 37; } folder.setBounds (24, 672, 134, 32); again.setBounds (164, 672, 76, 32); folder.setText (rig::SoundFolder::get().folder() == juce::File() ? "Choose the folder" : "Another folder"); again.setVisible (rig::SoundFolder::get().folder() != juce::File());
        search.setBounds (264, 12, 652, 36); view.setBounds (264, 58, 652, 656); cards.setSize (640, juce::jmax (view.getHeight(), ((int) shown.size() + 2) / 3 * 84)); big.setBounds (950, 104, 296, 116);
        const bool any = pieces != nullptr, loop = any && pieces->slices.size() > 1; for (auto* p : { &slice, &rhythm, &sounds }) p->setVisible (loop); for (auto* p : { &put, &over }) p->setVisible (any); big.setVisible (any);
        slice.setBounds (950, 288, 296, 36); rhythm.setBounds (950, 332, 296, 34); sounds.setBounds (950, 374, 296, 34); const auto n = ed.proc.getPad (ed.selected).name; put.text = "Put it on " + n; over.text = "Add it to " + n + " as a layer"; put.setBounds (950, 466, 296, 34); over.setBounds (950, 508, 296, 34);
    }
private:
    juce::TextEditor search; juce::OwnedArray<Press> kinds; Cards cards; Big big; juce::Viewport view; Press folder { "Choose the folder" }, again { "Look again" }, slice { "Slice it across the pads" }, rhythm { "Its rhythm, with this kit" }, sounds { "Its drums only" }, put, over;
    std::vector<rig::SoundFolder::Entry> all; std::vector<int> shown; int turn = -1, piece = -1; juce::String picked; std::shared_ptr<const kit::Pieces> pieces; std::unique_ptr<juce::FileChooser> chooser;
};
}
std::unique_ptr<Page> makeSoundsView (KitsmithEditor& e) { return std::make_unique<SoundsView> (e); }
} // namespace ts::kitui
