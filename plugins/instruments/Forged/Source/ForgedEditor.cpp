#include "ForgedEditor.h"
#include <cmath>

using namespace fgd;
using namespace fgd::ui;

namespace
{
    // Forged's colours: hot iron red over soot, with molten gold for the pads. (Green is Beastiary's, orange Conjure's.)
    void forgedPalette()
    {
        // Classic: soot, bone, iron red
        skc::classic() = { juce::Colour (0xff140f0d), juce::Colour (0xff1d1613), juce::Colour (0xff1a1310), juce::Colour (0xff3a2a22),
                           juce::Colour (0xff4c362a), juce::Colour (0xffeee2d0), juce::Colour (0xffa39282), juce::Colour (0xffe0482a),
                           juce::Colour (0xffc9b8a4), juce::Colour (0xffc0583a), juce::Colour (0xff3a2418), juce::Colour (0xffffe2b0),
                           juce::Colour (0xffff7a3a), juce::Colour (0xff1d1613), juce::Colour (0xff4a2418) };
        // Grimoire: hot iron red, with molten gold as the second colour
        skc::grimoireAccent() = { juce::Colour (0xffe0482a), juce::Colour (0xffff7d55), juce::Colour (0xffeab35a), juce::Colour (0xff2a0d07) };
    }

    juce::Colour gold() { return skc::grimoireAccent().second; }

    juce::Font disp (float h) { return grimoire::on() ? grimoire::display (h) : skc::title (h * 0.82f); }
    juce::Font ital (float h) { return grimoire::on() ? grimoire::italic (h) : skc::sans (h * 0.85f); }

    juce::String noteName (int m)
    {
        static const char* const n[] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
        return juce::String (n[((m % 12) + 12) % 12]) + juce::String (m / 12 - 2);   // C3 = 60, so note 36 is C1
    }

    const juce::String deg = juce::String (juce::CharPointer_UTF8 ("\xc2\xb0"));

    // each generator type's colour on the ring, the tabs and the source picture
    juce::Colour typeColour (int t)
    {
        switch (t) { case tStrike: return skc::brass; case tSwing: return skc::text; case tBrass: return gold(); default: return juce::Colour (0xffff9a4a); }
    }

    // the speakers of each output, in kit slot order L R C LFE Ls Rs Lsr Rsr (degrees, 0 = front, + = right; -999 = none)
    constexpr float kSpk[3][8] = { { -30, 30, -999, -999, -999, -999, -999, -999 },
                                   { -30, 30, 0, -999, -110, 110, -999, -999 },
                                   { -30, 30, 0, -999, -90, 90, -150, 150 } };
    const char* const kSpkName[8] = { "L", "R", "C", "LFE", "Ls", "Rs", "Lsr", "Rsr" };
    const char* const kFmtName[3] = { "Stereo", "5.1", "7.1" };

    juce::String takesText (const Pad& P)
    {
        if (P.takes <= 0) return "New every hit";
        if (P.takes == 1) return "Locked";
        return "Cycle " + juce::String (P.takes);
    }

    juce::String beatsText (double b)
    {
        if (std::abs (b - std::round (b)) < 1e-6) return juce::String ((int) std::round (b)) + (std::abs (b - 1.0) < 1e-6 ? " beat" : " beats");
        return juce::String (b, 2) + " beats";
    }

    float hsh (int i, float seed) { const float v = std::sin ((float) i * 12.9898f + seed) * 43758.5453f; return v - std::floor (v); }

    // where renders go: one folder per render inside the house's render folder; folders that were dragged out are kept
    juce::File renderRoot() { return sk::render::renderFolder ("Forged"); }
    void pruneRenderFolders (int keep)
    {
        auto dirs = renderRoot().findChildFiles (juce::File::findDirectories, false);
        std::sort (dirs.begin(), dirs.end(), [] (const juce::File& a, const juce::File& b) { return a.getLastModificationTime() > b.getLastModificationTime(); });
        int n = 0;
        for (auto& d : dirs)
        {
            if (d.getChildFile (".kept").existsAsFile()) continue;   // a DAW may still read these files
            if (++n > keep) d.deleteRecursively();
        }
    }

    // a small box in the house look (the soft panels' face, a hairline)
    void cellBox (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour fill, juce::Colour edge, float w = 1.0f)
    {
        g.setColour (fill); grimoire::fillBox (g, r, 4.0f);
        g.setColour (edge); grimoire::drawBox (g, r, 4.0f, w);
    }

    // The sixteen Pad N Level dials stand in one place; only the chosen pad's shows
    class PadLevelStack : public juce::Component
    {
    public:
        PadLevelStack (sk::SkProcessorBase& p, std::array<sk::ui::Knob*, kPads>& out)
        {
            for (int k = 0; k < kPads; ++k)
            {
                knobs.push_back (std::make_unique<sk::ui::Knob> (p, pPad1 + k, "Pad Level"));
                addChildComponent (*knobs.back());
                out[(size_t) k] = knobs.back().get();
            }
            knobs[0]->setVisible (true);
        }
        void resized() override { for (auto& k : knobs) k->setBounds (getLocalBounds()); }
    private:
        std::vector<std::unique_ptr<sk::ui::Knob>> knobs;
    };

    // The gear's pop-up: the LFE send for surround tracks
    class SettingsPanel : public juce::Component, private juce::Timer
    {
    public:
        explicit SettingsPanel (sk::SkProcessorBase& p) : proc (p)
        {
            lfe = std::make_unique<sk::ui::Row> (p, p.lfeParam(), "LFE Send");
            lfe->setBounds (14, 30, 272, 22);
            addAndMakeVisible (*lfe);
            note = std::make_unique<sk::ui::Note> ("The output follows the track: stereo, 5.1 or 7.1. The LFE Send feeds the sub of a 5.1 or 7.1 track; Fold to stereo leaves it out.");
            note->setBounds (14, 58, 272, note->heightFor (272));
            addAndMakeVisible (*note);
            setSize (300, note->getBottom() + 12);
            update();
            sk::motion::decorateSliders (*this);
            startTimerHz (5);
        }
        ~SettingsPanel() override { stopTimer(); }
        void paint (juce::Graphics& g) override
        {
            g.fillAll (skc::panel);
            g.setColour (skc::brass);
            g.setFont ((grimoire::on() ? grimoire::display (13.0f) : skc::title (10.5f)).withExtraKerningFactor (0.15f));
            g.drawText ("OUTPUT", 14, 8, 272, 16, juce::Justification::centredLeft, false);
        }
    private:
        void timerCallback() override { update(); }
        void update() { lfe->setDimmed (proc.getOutputMode() < 2, "5.1 / 7.1 only"); }
        sk::SkProcessorBase& proc;
        std::unique_ptr<sk::ui::Row> lfe;
        std::unique_ptr<sk::ui::Note> note;
    };
}

juce::AudioProcessorEditor* ForgedTraits::createEditor (sk::SkProcessorBase& p)
{
    forgedPalette();
    skc::useSoftSkin();   // the soft skin (SkUI.h)
    skc::softBackTint = true;   // the window behind everything fades to a deep ember from halfway down
    skc::softBackColour = juce::Colour (0xff4a170c);
    return sk::ui::makeEditor<ForgedEditor> (static_cast<ForgedProcessor&> (p));
}

//==============================================================================
ValRow::ValRow (double lo, double hi, double def, double step)
{
    slider.setSliderStyle (juce::Slider::LinearHorizontal);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRange (lo, hi, step);
    slider.setDoubleClickReturnValue (true, def);
    slider.onDragStart = [this] { dragging = true; firstOfDrag = true; };
    slider.onDragEnd = [this] { dragging = false; };
    slider.onValueChange = [this]
    {
        repaint (0, 0, getWidth(), 15);
        if (quiet || ! onChange) return;
        const bool newStep = ! dragging || firstOfDrag;   // a drag is one undo step
        firstOfDrag = false;
        onChange (slider.getValue(), newStep);
    };
    addAndMakeVisible (slider);
}

void ValRow::resized() { slider.setBounds (0, 15, getWidth(), juce::jmax (8, getHeight() - 15)); }

void ValRow::setRange (double lo, double hi, double def, double step)
{
    if (slider.getMinimum() == lo && slider.getMaximum() == hi && slider.getInterval() == step) return;
    quiet = true;
    slider.setRange (lo, hi, step);
    slider.setDoubleClickReturnValue (true, def);
    quiet = false;
}

void ValRow::set (const juce::String& l, double v, const juce::String& help)
{
    quiet = true; slider.setValue (v, juce::dontSendNotification); quiet = false;
    label = l;
    setTooltip (help); slider.setTooltip (help);
    repaint();
}

void ValRow::paint (juce::Graphics& g)
{
    const auto v = format ? format (slider.getValue()) : juce::String (juce::roundToInt (slider.getValue()));
    g.setFont (skc::sans (11.5f, true));
    const int vw = juce::jmin (getWidth() / 2 + 10, (int) std::ceil (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), v)) + 2);
    g.setColour (skc::text);
    g.drawText (v, getWidth() - vw, 0, vw, 15, juce::Justification::centredRight, false);
    g.setFont (skc::sans (11.5f));
    g.setColour (skc::dim);
    g.drawFittedText (label, 0, 0, getWidth() - vw - 4, 15, juce::Justification::centredLeft, 1, 0.8f);
}

//==============================================================================
juce::Rectangle<int> Choices::cell (int i, int n) const
{
    const int w = getWidth() / juce::jmax (1, n);
    return { i * w, 0, i == n - 1 ? getWidth() - i * w : w, getHeight() };
}

void Choices::paint (juce::Graphics& g)
{
    const auto list = names ? names() : juce::StringArray();
    const int n = list.size(), sel = current ? current() : -1;
    for (int i = 0; i < n; ++i)
    {
        const auto r = cell (i, n).toFloat().reduced (2.0f, 0.0f);
        const bool on = i == sel;
        g.setColour (on ? skc::brass : skc::panel);
        g.fillRoundedRectangle (r, 1.5f);
        g.setColour (on ? skc::brass : (i == hover ? skc::dim : skc::border));
        g.drawRoundedRectangle (r, 1.5f, 1.0f);
        g.setColour (on ? skc::bg : (i == hover ? skc::text : skc::dim));
        g.setFont (skc::sans (fontSize, on));
        g.drawFittedText (list[i], r.toNearestInt().reduced (3, 0), juce::Justification::centred, 1, 0.7f);
    }
}

void Choices::mouseDown (const juce::MouseEvent& e)
{
    const int n = names ? names().size() : 0;
    for (int i = 0; i < n; ++i)
        if (cell (i, n).contains (e.getPosition())) { if (onPick) onPick (i); break; }
    repaint();
}

void Choices::mouseMove (const juce::MouseEvent& e)
{
    const int n = names ? names().size() : 0;
    int h = -1;
    for (int i = 0; i < n; ++i) if (cell (i, n).contains (e.getPosition())) h = i;
    if (h != hover) { hover = h; repaint(); }
}

//==============================================================================
void Pick::paint (juce::Graphics& g)
{
    // stacked (taller than 24): the label on its own line and the box under it; else the label left and the box right
    const bool stacked = getHeight() > 24;
    g.setFont (skc::sans (11.5f));
    g.setColour (skc::dim);
    const int lw = stacked ? getWidth() : (int) std::ceil (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), label)) + 8;
    g.drawText (label, 0, 0, lw, stacked ? 14 : getHeight(), juce::Justification::centredLeft, false);
    const auto box = (stacked ? getLocalBounds().withTrimmedTop (15) : getLocalBounds().withTrimmedLeft (lw)).toFloat().reduced (0.5f);
    const bool over = isMouseOver();
    g.setColour (skc::panel);
    grimoire::fillBox (g, box, 3.0f);
    g.setColour (over ? skc::brass : skc::border);
    grimoire::drawBox (g, box, 3.0f, 1.0f);
    juce::Path tri;
    const float tx = box.getRight() - 9.0f, ty = box.getCentreY();
    tri.addTriangle (tx - 4.0f, ty - 2.0f, tx + 4.0f, ty - 2.0f, tx, ty + 3.0f);
    g.setColour (skc::brass);
    g.fillPath (tri);
    g.setColour (skc::text);
    g.setFont (skc::sans (11.0f));
    g.drawFittedText (text ? text() : juce::String(), box.toNearestInt().reduced (6, 0).withTrimmedRight (12), juce::Justification::centredLeft, 1, 0.75f);
}

void Pick::mouseUp (const juce::MouseEvent& e)
{
    if (getLocalBounds().contains (e.getPosition()) && onClick) onClick (this);
}

//==============================================================================
void Toggle::paint (juce::Graphics& g)
{
    const bool on = isOn && isOn();
    g.setFont (skc::sans (11.5f));
    g.setColour (skc::dim);
    g.drawFittedText (label, 0, 0, getWidth() - 46, getHeight(), juce::Justification::centredLeft, 1, 0.8f);
    const auto b = juce::Rectangle<float> ((float) getWidth() - 40.0f, (float) (getHeight() - 16) * 0.5f, 40.0f, 16.0f).reduced (0.5f);
    g.setColour (on ? skc::brass.withAlpha (0.35f) : skc::panel);
    g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
    g.setColour (on ? skc::brass : (isMouseOver() ? skc::dim : skc::border));
    g.drawRoundedRectangle (b, b.getHeight() * 0.5f, 1.0f);
    const float d = b.getHeight() - 6.0f;
    const float kx = on ? b.getRight() - 3.0f - d : b.getX() + 3.0f;
    g.setColour (on ? skc::brass : skc::dim);
    g.fillEllipse (kx, b.getY() + 3.0f, d, d);
}

void Toggle::mouseUp (const juce::MouseEvent& e)
{
    if (getLocalBounds().contains (e.getPosition()) && onToggle) { onToggle(); repaint(); }
}

//==============================================================================
void Body::resized()
{
    constexpr int gap = 13;
    const int colW = (getWidth() - gap * (cols - 1)) / juce::jmax (1, cols);
    std::vector<int> y ((size_t) juce::jmax (1, cols), 0);
    for (auto& it : items)
    {
        const int c = juce::jlimit (0, cols - 1, it.col);
        it.c->setBounds (c * (colW + gap), y[(size_t) c], colW, it.h);
        y[(size_t) c] += it.adv;
    }
}

//==============================================================================
PadCell::PadCell (Model& m, int index) : model (m), i (index)
{
    setTooltip ("Click to play this pad and edit it. MIDI note " + juce::String (36 + i) + " (" + noteName (36 + i) + ") plays it too.");
}

void PadCell::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    const bool on = model.sel == i, hover = isMouseOver();
    float gl = 0.0f;
    if (model.flashPad == i) gl = (float) juce::jlimit (0.0, 1.0, (model.flashUntil - juce::Time::getMillisecondCounterHiRes()) / 260.0);
    const auto face = skc::panel.darker (0.15f).interpolatedWith (gold(), gl * 0.8f);
    g.setColour (hover && gl < 0.05f ? face.brighter (0.08f) : face);
    grimoire::fillBox (g, r, 5.0f);
    if (on)
    {
        g.setColour (gold().withAlpha (0.12f));
        grimoire::fillBox (g, r, 5.0f);
    }
    g.setColour (on ? gold() : (hover ? gold().withAlpha (0.6f) : skc::border));
    grimoire::drawBox (g, r, 5.0f, on ? 1.6f : 1.0f);
    const auto& P = model.bank.pads[i];
    const bool lit = gl > 0.5f;
    g.setColour (lit ? skc::bg : (on ? gold() : skc::dim));
    g.setFont (skc::sans (9.5f));
    g.drawText (noteName (36 + i) + (P.choke > 0 ? "  C" + juce::String (P.choke) : juce::String()), getLocalBounds().reduced (6, 3), juce::Justification::topRight, false);
    g.setColour (lit ? skc::bg : (on ? skc::text : skc::text.withAlpha (0.85f)));
    g.setFont (disp (12.5f));
    g.drawFittedText (juce::String::fromUTF8 (P.name), getLocalBounds().reduced (6, 3).withTrimmedTop (11), juce::Justification::bottomLeft, 2, 0.8f);
}

void PadCell::mouseDown (const juce::MouseEvent&)
{
    model.proc.postEvent (Dsp::evPlay, (float) i, 0.9f);
    if (model.sel != i) { model.sel = i; model.layer = 0; if (model.show) model.show(); }
}

//==============================================================================
LayerTab::LayerTab (Model& m, int index) : model (m), l (index)
{
    setTooltip ("A layer of the chosen pad: click to edit it (the cards follow). M mutes it, S solos it (saved with the pad; a render follows it). An empty slot adds a layer.");
}

void LayerTab::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    const auto& P = model.pad();
    const bool hover = isMouseOver();
    if (l >= P.n)
    {
        juce::Path box, dashed;
        box.addRoundedRectangle (r, 5.0f);
        const float dashes[] = { 3.0f, 3.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (dashed, box, dashes, 2);
        g.setColour (hover ? skc::brass : skc::border);
        g.fillPath (dashed);
        g.setColour (hover ? skc::text : skc::dim);
        g.setFont (disp (12.5f));
        g.drawText ("+ Add", getLocalBounds(), juce::Justification::centred, false);
        return;
    }
    const auto& L = P.L[l];
    const bool on = model.layer == l;
    bool anySolo = false; for (int k = 0; k < P.n; ++k) anySolo = anySolo || P.L[k].solo;
    const bool quiet = ! L.on || (anySolo && ! L.solo);
    g.setColour (on ? skc::panel.interpolatedWith (skc::brass, 0.16f) : skc::panel.darker (0.15f));
    grimoire::fillBox (g, r, 5.0f);
    g.setColour (on ? skc::brass : (hover ? skc::dim : skc::border));
    grimoire::drawBox (g, r, 5.0f, on ? 1.5f : 1.0f);
    const auto& T = typeInfo (L.type);
    // the type's colour as a short bar along the top
    g.setColour (typeColour (L.type).withAlpha (quiet ? 0.3f : 0.9f));
    g.fillRoundedRectangle (r.getX() + 8.0f, r.getY() + 3.0f, 18.0f, 2.5f, 1.0f);
    g.setColour ((on ? skc::text : skc::text.withAlpha (0.85f)).withMultipliedAlpha (quiet ? 0.45f : 1.0f));
    g.setFont (disp (13.0f));
    g.drawFittedText (juce::String (l + 1) + "  " + T.name, 7, 7, getWidth() - 12, 17, juce::Justification::centredLeft, 1, 0.8f);
    g.setColour (skc::dim.withMultipliedAlpha (quiet ? 0.6f : 1.0f));
    g.setFont (ital (11.5f));
    g.drawFittedText (T.modes[juce::jlimit (0, T.nModes - 1, L.mode)], 7, getHeight() - 20, getWidth() - 42, 16, juce::Justification::centredLeft, 1, 0.75f);
    auto mini = [&g] (juce::Rectangle<int> b, const char* t, bool lit, juce::Colour c)
    {
        const auto f = b.toFloat();
        g.setColour (lit ? c : skc::bg.withAlpha (0.5f));
        g.fillRoundedRectangle (f, 2.0f);
        g.setColour (lit ? c : skc::border);
        g.drawRoundedRectangle (f, 2.0f, 1.0f);
        g.setColour (lit ? skc::bg : skc::dim);
        g.setFont (skc::sans (9.0f, true));
        g.drawText (t, b, juce::Justification::centred, false);
    };
    mini (muteBox(), "M", ! L.on, skc::dim);
    mini (soloBox(), "S", L.solo, gold());
}

void LayerTab::mouseUp (const juce::MouseEvent& e)
{
    if (! getLocalBounds().contains (e.getPosition())) return;
    auto& P = model.pad();
    if (l < P.n && muteBox().expanded (2).contains (e.getPosition())) { P.L[l].on = ! P.L[l].on; model.commit (true); }
    else if (l < P.n && soloBox().expanded (2).contains (e.getPosition())) { P.L[l].solo = ! P.L[l].solo; model.commit (true); }
    else if (l >= P.n) { for (int k = P.n; k <= l; ++k) P.L[k] = Layer(); P.n = l + 1; model.layer = l; model.commit (true); }
    else model.layer = l;
    if (model.show) model.show();
}

//==============================================================================
void Gear::paintButton (juce::Graphics& g, bool over, bool down)
{
    const auto c = getLocalBounds().toFloat().getCentre();
    g.setColour (down ? skc::text : (over ? skc::text.withAlpha (0.9f) : skc::brass));
    for (int i = 0; i < 8; ++i)
    {
        const float a = (float) i / 8.0f * juce::MathConstants<float>::twoPi;
        g.drawLine (c.x + 6.0f * std::sin (a), c.y - 6.0f * std::cos (a), c.x + 9.0f * std::sin (a), c.y - 9.0f * std::cos (a), 2.4f);
    }
    g.drawEllipse (c.x - 6.0f, c.y - 6.0f, 12.0f, 12.0f, 1.6f);
    g.drawEllipse (c.x - 2.5f, c.y - 2.5f, 5.0f, 5.0f, 1.2f);
}

void Caption::paint (juce::Graphics& g)
{
    g.setColour (skc::brass);
    g.setFont ((grimoire::on() ? grimoire::display (13.0f) : skc::title (10.5f)).withExtraKerningFactor (0.18f));
    g.drawText (text, getLocalBounds(), juce::Justification::centredLeft, false);
}

//==============================================================================
Plate::Plate (Model& m) : MapBase (m.proc), model (m) {}

void Plate::tick()
{
    if (model.proc.copyView (model.view))
    {
        model.haveView = true;
        if (model.view.hits != model.lastHits)
        {
            model.lastHits = model.view.hits;
            if (model.view.lastPad >= 0) { model.flashPad = model.view.lastPad; model.flashUntil = juce::Time::getMillisecondCounterHiRes() + 260.0; }
        }
    }
}

void Plate::paint (juce::Graphics& g)
{
    beginClip (g);
    const auto& v = model.view.v;
    const int fmt = juce::jlimit (0, 2, v.fmt);
    const bool folded = param (pFold) > 0.5f;
    const juce::Point<float> c (kCx, kCy);

    // hairlines between the three parts of the plate
    g.setColour (skc::border.withAlpha (0.6f));
    g.fillRect (330.0f, 14.0f, 1.0f, 186.0f);
    g.fillRect (541.0f, 14.0f, 1.0f, 186.0f);

    // ---- around you: a warm pool of light, the ring, the speakers
    {
        const auto glowC = skc::grimoireAccent().glow;
        g.setGradientFill (juce::ColourGradient (glowC.withAlpha (0.9f), c.x, c.y, glowC.withAlpha (0.0f), c.x + kR + 24.0f, c.y, true));
        g.fillEllipse (c.x - kR - 24.0f, c.y - kR - 24.0f, (kR + 24.0f) * 2.0f, (kR + 24.0f) * 2.0f);
    }
    g.setColour (skc::brass.withAlpha (0.28f));
    g.drawEllipse (c.x - kR, c.y - kR, kR * 2.0f, kR * 2.0f, 1.0f);
    g.setColour (skc::brass.withAlpha (0.14f));
    g.drawEllipse (c.x - kR * 0.5f, c.y - kR * 0.5f, kR, kR, 1.0f);
    auto at = [&] (float az, float rr) { const float a = juce::degreesToRadians (az); return juce::Point<float> (c.x + std::sin (a) * rr, c.y - std::cos (a) * rr); };

    // the chosen layer: its direction and spread as a wedge, its movement as a dashed path, a handle to drag
    const auto& P = model.pad();
    if (P.n > 0)
    {
        const auto& L = model.lay();
        const float half = juce::degreesToRadians (6.0f + 84.0f * juce::jlimit (0.0f, 1.0f, L.spread));
        const float a = juce::degreesToRadians (L.az);
        juce::Path wedge;
        wedge.addPieSegment (c.x - kR, c.y - kR, kR * 2.0f, kR * 2.0f, a - half, a + half, 0.22f);
        g.setColour (typeColour (L.type).withAlpha (0.13f));
        g.fillPath (wedge);
        g.setColour (typeColour (L.type).withAlpha (0.35f));
        g.strokePath (wedge, juce::PathStrokeType (1.0f));
        if (L.move > 0)
        {
            juce::Path mv, dashed;
            switch (L.move)
            {
                case 1: mv.startNewSubPath (c.x - kR * 0.9f, c.y - kR * 0.55f); mv.lineTo (c.x + kR * 0.9f, c.y - kR * 0.55f); break;   // fly-by left to right
                case 2: mv.startNewSubPath (c.x + kR * 0.9f, c.y - kR * 0.55f); mv.lineTo (c.x - kR * 0.9f, c.y - kR * 0.55f); break;
                case 3: mv.startNewSubPath (c.x + kR * 0.3f, c.y - kR * 0.9f); mv.lineTo (c.x + kR * 0.3f, c.y + kR * 0.9f); break;      // front to back
                case 4: mv.startNewSubPath (c.x + kR * 0.3f, c.y + kR * 0.9f); mv.lineTo (c.x + kR * 0.3f, c.y - kR * 0.9f); break;
                default:
                {
                    const float d = L.move == 5 ? 1.0f : -1.0f;   // orbit, orbit reverse
                    mv.addCentredArc (c.x, c.y, kR * 0.82f, kR * 0.82f, 0.0f, a, a + d * 1.6f, true);
                    break;
                }
            }
            const float dashes[] = { 3.0f, 3.0f };
            juce::PathStrokeType (1.2f).createDashedStroke (dashed, mv, dashes, 2);
            g.setColour (skc::text.withAlpha (0.55f));
            g.fillPath (dashed);
            const auto end = mv.getCurrentPosition();
            g.fillEllipse (end.x - 2.5f, end.y - 2.5f, 5.0f, 5.0f);
        }
        const auto hp = at (L.az, kR);
        juce::Path d;
        d.addQuadrilateral (hp.x, hp.y - 5.0f, hp.x + 5.0f, hp.y, hp.x, hp.y + 5.0f, hp.x - 5.0f, hp.y);
        g.setColour (typeColour (L.type));
        g.fillPath (d);
    }

    for (int k = 0; k < 8; ++k)
    {
        if (kSpk[fmt][k] < -900.0f) continue;
        const auto p = at (kSpk[fmt][k], kR + 2.0f);
        const bool live = ! folded || k < 2;
        const float lv = live && model.haveView ? juce::jlimit (0.0f, 1.0f, std::sqrt (v.peak[k])) : 0.0f;
        const auto sq = juce::Rectangle<float> (9.0f, 9.0f).withCentre (p);
        if (lv > 0.05f) glow (g, p, 8.0f + 10.0f * lv, skc::brass, 0.6f * lv);
        g.setColour (skc::bg.interpolatedWith (skc::brass, lv));
        g.fillRect (sq);
        g.setColour (lv > 0.02f ? skc::brass : skc::dim.withAlpha (live ? 0.8f : 0.35f));
        g.drawRect (sq, 1.0f);
        const auto lp = at (kSpk[fmt][k], kR + 15.0f);
        g.setColour (skc::dim.withAlpha (live ? 1.0f : 0.5f));
        g.setFont (skc::sans (9.0f, true));
        g.drawText (kSpkName[k], juce::Rectangle<float> (30.0f, 12.0f).withCentre (lp), juce::Justification::centred, false);
    }

    // every sounding layer
    if (model.haveView)
        for (int i = 0; i < v.nDots; ++i)
        {
            const float lv = juce::jlimit (0.0f, 1.0f, v.dotLvl[i]);
            const auto p = at (v.dotAz[i], kR * 0.74f);
            const float s = 4.0f + 7.0f * lv;
            glow (g, p, s * 1.8f, typeColour (v.dotType[i]), 0.35f * lv);
            g.setColour (typeColour (v.dotType[i]).withAlpha (0.4f + 0.6f * lv));
            g.fillEllipse (juce::Rectangle<float> (s, s).withCentre (p));
        }

    // you, and the sub under you
    {
        juce::Path you;
        you.addTriangle (c.x - 6.0f, c.y + 5.0f, c.x + 6.0f, c.y + 5.0f, c.x, c.y - 7.0f);
        g.setColour (skc::text.withAlpha (0.85f));
        g.fillPath (you);
        if (fmt > 0)
        {
            const float lfe = model.haveView && ! folded ? juce::jlimit (0.0f, 1.0f, std::sqrt (v.peak[3])) : 0.0f;
            const juce::Rectangle<float> b (c.x - 13.0f, c.y + 14.0f, 26.0f, 11.0f);
            g.setColour (skc::bg.interpolatedWith (gold(), lfe));
            g.fillRoundedRectangle (b, 2.0f);
            g.setColour (lfe > 0.02f ? gold() : skc::dim.withAlpha (folded ? 0.35f : 0.8f));
            g.drawRoundedRectangle (b, 2.0f, 1.0f);
            g.setColour (lfe > 0.5f ? skc::bg : skc::dim);
            g.setFont (skc::sans (7.5f, true));
            g.drawText ("LFE", b, juce::Justification::centred, false);
        }
    }

    // what the ring shows, in words
    g.setColour (skc::dim);
    g.setFont (ital (12.0f));
    const int nv = model.haveView ? v.voices : 0;
    g.drawText (juce::String (nv) + (nv == 1 ? " layer sounding" : " layers sounding"), 434, 9, 100, 16, juce::Justification::centredRight, false);
    g.drawText (fmt > 0 && folded ? juce::String (kFmtName[fmt]) + ", folded to stereo" : juce::String (kFmtName[fmt]) + ", following the track",
                338, 188, 196, 16, juce::Justification::centred, false);

    // the chosen pad: its note, and how many layers it has (between - and +)
    g.setColour (skc::dim);
    g.setFont (skc::sans (10.5f));
    g.drawText ("MIDI " + juce::String (36 + model.sel) + ", " + noteName (36 + model.sel), 734, 10, 78, 18, juce::Justification::centredRight, false);
    g.setColour (skc::text);
    g.setFont (skc::sans (11.0f));
    g.drawText (juce::String (P.n) + (P.n == 1 ? " layer" : " layers"), 630, 38, 58, 24, juce::Justification::centred, false);

    endClip (g);
}

void Plate::aimAt (juce::Point<float> p, bool newStep)
{
    if (model.pad().n <= 0) return;
    const float az = juce::radiansToDegrees (std::atan2 (p.x - kCx, kCy - p.y));
    model.lay().az = (float) juce::jlimit (-180, 180, juce::roundToInt (az));
    model.commit (newStep);
    if (model.show) model.show();
}

void Plate::mouseMove (const juce::MouseEvent& e)
{
    setMouseCursor (onRing (e.position) ? juce::MouseCursor::CrosshairCursor : juce::MouseCursor::NormalCursor);
}

void Plate::mouseDown (const juce::MouseEvent& e)
{
    aiming = onRing (e.position);
    if (aiming) aimAt (e.position, true);
}

void Plate::mouseDrag (const juce::MouseEvent& e) { if (aiming) aimAt (e.position, false); }
void Plate::mouseUp (const juce::MouseEvent&) { aiming = false; }

//==============================================================================
RenderChip::RenderChip()
{
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    setTooltip ("Drag this onto a track in your DAW: every file of the newest render goes at once. Right-click to save a copy or open the folder.");
}

void RenderChip::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    const auto list = files ? files() : juce::StringArray();
    const bool ready = ! list.isEmpty(), isBusy = busy && busy();
    const bool hot = dragging || (ready && isMouseOver());
    g.setColour (hot ? skc::panel.interpolatedWith (skc::brass, 0.18f) : skc::panel.darker (0.15f));
    grimoire::fillBox (g, r, 4.0f);
    g.setColour (ready ? (hot ? skc::brass : gold()) : skc::border);
    grimoire::drawBox (g, r, 4.0f, 1.0f);
    // a rolled scroll
    const float sx = r.getX() + 8.0f, sy = r.getCentreY() - 8.0f;
    g.setColour (gold().withAlpha (ready ? 0.9f : 0.35f));
    g.fillRect (sx + 3.0f, sy + 2.0f, 10.0f, 12.0f);
    g.setColour (ready ? skc::brass : skc::border);
    g.fillRect (sx, sy, 3.0f, 16.0f); g.fillRect (sx + 13.0f, sy, 3.0f, 16.0f);
    juce::String t;
    if (isBusy) t = "Rendering...";
    else if (ready) t = "Drag out: " + juce::String (list.size()) + (list.size() == 1 ? " file" : " files");
    else t = "Nothing rendered yet";
    g.setColour (ready || isBusy ? skc::text : skc::dim);
    g.setFont (skc::sans (10.5f));
    g.drawFittedText (t, getLocalBounds().withTrimmedLeft (28).reduced (2, 0), juce::Justification::centredLeft, 2, 0.8f);
}

void RenderChip::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) showMenu();
}

void RenderChip::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.mods.isPopupMenu() || e.getDistanceFromDragStart() < 5 || ! files) return;
    juce::StringArray list;
    for (const auto& f : files()) if (juce::File (f).existsAsFile()) list.add (f);
    if (list.isEmpty()) return;
    dragging = true;
    repaint();
    if (onDragged) onDragged();
    juce::DragAndDropContainer::performExternalDragDropOfFiles (list, false, this,
        [safe = juce::Component::SafePointer<RenderChip> (this)] { if (safe != nullptr) { safe->dragging = false; safe->repaint(); } });
}

void RenderChip::showMenu()
{
    const auto list = files ? files() : juce::StringArray();
    juce::PopupMenu m;
    m.addItem (1, "Save copies in a folder...", ! list.isEmpty());
    m.addItem (2, "Show the files", ! list.isEmpty());
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe = juce::Component::SafePointer<RenderChip> (this), list] (int r)
    {
        if (safe == nullptr || r == 0 || list.isEmpty()) return;
        if (r == 2) { juce::File (list[0]).revealToUser(); return; }
        if (safe->onDragged) safe->onDragged();
        safe->chooser = std::make_unique<juce::FileChooser> ("Choose a folder for the render", juce::File::getSpecialLocation (juce::File::userDesktopDirectory));
        safe->chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [list] (const juce::FileChooser& fc)
        {
            const auto dir = fc.getResult();
            if (! dir.isDirectory()) return;
            for (const auto& f : list) { const juce::File src (f); src.copyFileTo (dir.getNonexistentChildFile (src.getFileNameWithoutExtension(), ".wav", false)); }
        });
    });
}

//==============================================================================
ForgedEditor::ForgedEditor (ForgedProcessor& p)
    : Editor (p, { "Forg", "ed", "struck metal, torn air, blown brass",
                   "FORGED", "CINEMATIC HITS FROM PHYSICAL MODELS", { "PAD AND LAYER", "MASTER AND RENDER" }, sk::ui::Emblem::flame, 3, "BOOK I", 1, 6 }),
      typed (p), model (p), board (model)
{
    model.commit = [this] (bool s) { commit (s); };
    model.show = [this] { showPad(); };

    buildPlate();
    buildPadPage();
    buildMasterPage();
    enableLightMode();   // the light mode key (SkLight.h)
    finish();
    // card effects: on at Calm unless its own ON / OFF switch in the gear says OFF; a card shows them only while the pointer is on it
    // (or one of its controls is turned), then they fade
    sk::fx::useOwnSwitch ("forged");
    cardFxWakeOnPointer();
    enableCardFx (true);

    // the page tabs say what is on them (and the hover help names them)
    for (auto* k : getChildren())
        if (auto* tb = dynamic_cast<sk::ui::TextButton*> (k))
        {
            if (tb->getButtonText() == "PAD AND LAYER") tb->setTooltip ("Page 1: the chosen pad and its layer, from the pad to the source to where and when it plays.");
            if (tb->getButtonText() == "MASTER AND RENDER") tb->setTooltip ("Page 2: the master section every pad goes through (Texture, Hall, Finish) and Render.");
        }
    // the header's Undo and Redo take back the pads too, in the order the changes were made
    for (auto* k : getChildren())
        if (auto* ab = dynamic_cast<sk::ui::ArrowButton*> (k))
        {
            if (ab->getName() == "Undo") { undoBtn = ab; ab->onClick = [this] { undoStep (true); }; ab->setTooltip ("Undo (Ctrl/Cmd + Z): the last change to the pads or the master section."); }
            if (ab->getName() == "Redo") { redoBtn = ab; ab->onClick = [this] { undoStep (false); }; ab->setTooltip ("Redo (Ctrl/Cmd + Shift + Z)."); }
        }
    kitSeenSize = typed.undoStack.size();
    if (! typed.undoStack.empty()) kitSeenBack = typed.undoStack.back();
    showPad();
}

ForgedEditor::~ForgedEditor()
{
    renderer.stop();
}

void ForgedEditor::buildPlate()
{
    setMap (board);
    plate (std::make_unique<Caption> ("PADS"), { 18, 8, 140, 18 });
    plate (std::make_unique<Caption> ("AROUND YOU"), { 340, 8, 130, 18 });
    for (int i = 0; i < kPads; ++i)
        plate (std::make_unique<PadCell> (model, i), { 18 + (i % 4) * 78, 32 + (i / 4) * 44, 74, 40 });

    // the chosen pad
    nameLabel = plate (std::make_unique<juce::Label>(), { 546, 5, 186, 27 });
    nameLabel->setEditable (false, true, false);
    nameLabel->setJustificationType (juce::Justification::centredLeft);
    nameLabel->setBorderSize (juce::BorderSize<int> (0, 2, 0, 2));
    nameLabel->setFont (disp (19.0f));
    nameLabel->setColour (juce::Label::textColourId, skc::screenText);   // (it sits on the dark plate, in Light too)
    nameLabel->setColour (juce::Label::textWhenEditingColourId, skc::screenText);
    nameLabel->setColour (juce::Label::backgroundWhenEditingColourId, skc::screenBg);
    nameLabel->setColour (juce::Label::outlineWhenEditingColourId, skc::brass);
    nameLabel->setTooltip ("The chosen pad's name: double-click to rename it.");
    nameLabel->onTextChange = [this]
    {
        auto& P = model.pad();
        const auto t = nameLabel->getText().trim();
        if (t.isEmpty() || t.toStdString() == P.name) { nameLabel->setText (juce::String::fromUTF8 (P.name), juce::dontSendNotification); return; }
        P.setName (t.toRawUTF8());
        nameLabel->setText (juce::String::fromUTF8 (P.name), juce::dontSendNotification);
        commit (true);
    };
    gear = plate (std::make_unique<Gear>(), { 818, 6, 24, 24 });
    gear->onClick = [this] { openSettings(); };

    auto button = [this] (const juce::String& t, juce::Rectangle<int> r, const juce::String& tip, std::function<void (juce::Button*)> fn)
    {
        auto* b = plate (std::make_unique<sk::ui::TextButton> (t), r);
        b->setTooltip (tip);
        b->onClick = [b, fn] { fn (b); };
        return b;
    };
    auto* play = button ("Play", { 546, 38, 52, 24 }, "Plays the chosen pad (so does its MIDI note).", [this] (juce::Button*) { typed.postEvent (Dsp::evPlay, (float) model.sel, 0.9f); });
    play->setTriggeredOnMouseDown (true);
    button ("-", { 602, 38, 26, 24 }, "Removes the last layer of this pad.", [this] (juce::Button*)
    {
        auto& P = model.pad();
        if (P.n > 1) { --P.n; model.layer = juce::jmin (model.layer, P.n - 1); commit (true); showPad(); }
    });
    button ("+", { 690, 38, 26, 24 }, "Adds a layer to this pad (up to four), a Strike at its defaults.", [this] (juce::Button*)
    {
        auto& P = model.pad();
        if (P.n < kLayers) { P.L[P.n] = Layer(); model.layer = P.n; ++P.n; commit (true); showPad(); }
    });
    button ("Copy to", { 720, 38, 61, 24 }, "Copies this pad, every layer of it, onto another pad, as a copy with its own name.", [this] (juce::Button* b) { copyMenu (b); });
    button ("Restore", { 785, 38, 59, 24 }, "Puts back this pad as the preset's kit has it (Undo takes it back).", [this] (juce::Button*)
    {
        model.pad() = kitBank (kitIndex()).pads[model.sel];
        model.layer = juce::jmin (model.layer, model.pad().n - 1);
        commit (true); showPad();
    });
    for (int l = 0; l < kLayers; ++l)
        plate (std::make_unique<LayerTab> (model, l), { 546 + l * 75, 70, 71, 46 });
    button ("Silence all", { 546, 124, 96, 24 }, "Stops every sound at once, tails and all.", [this] (juce::Button*) { typed.postEvent (Dsp::evPanic); });
    button ("Randomize", { 646, 124, 96, 24 }, "Makes a new sound on this pad: a hit with its whoosh, a riser that lands, a braam over a drum, each layer's mode and knobs drawn at random (Undo takes it back). The Bank menu randomizes every pad.", [this] (juce::Button*)
    {
        randomize (model.sel);
        commit (true); showPad();
    });
    button ("Bank", { 746, 124, 98, 24 }, "Saves all sixteen pads as a bank file (.forged), loads one, puts back the preset's kit or randomizes every pad.", [this] (juce::Button* b) { bankMenu (b); });
    plate (std::make_unique<sk::ui::ToggleRow> (proc, pNotesOnly, "Notes 36 to 51 only"), { 546, 156, 298, 22 });
    plate (std::make_unique<sk::ui::ToggleRow> (proc, pFold, "Fold to stereo"), { 546, 182, 298, 22 });
}

void ForgedEditor::buildPadPage()
{
    auto art = [this] (int which)
    {
        return std::function<void (juce::Graphics&, juce::Rectangle<float>)> ([this, which] (juce::Graphics& g, juce::Rectangle<float> box) { drawArt (which, g, box); });
    };
    auto put = [this] (int page, std::unique_ptr<Body> b, bool hasArt)
    {
        auto* raw = custom (page, std::move (b), 150);
        raw->setBounds (raw->getX(), hasArt ? 78 : 34, raw->getWidth(), hasArt ? 158 : 202);
        return raw;
    };

    // I. THE PAD: its level (a host parameter, so a mix can ride it), how much each hit differs, its takes, its choke group
    wideCard (0, "THE PAD", "how it plays", art (0));
    {
        auto b = std::make_unique<Body> (1);
        b->add (std::make_unique<PadLevelStack> (proc, padLevel), 0, 72, 76);
        vary = b->add (std::make_unique<ValRow> (0.0, 100.0, 30.0, 1.0), 0, 28, 32);
        vary->format = [] (double x) { return juce::String (juce::roundToInt (x)) + " %"; };
        vary->onChange = [this] (double x, bool step) { model.pad().vary = (float) (x / 100.0); commit (step); };
        auto* tk = b->add (std::make_unique<Pick> ("Takes"), 0, 22, 26);
        tk->text = [this] { return takesText (model.pad()); };
        tk->onClick = [this] (juce::Component* c) { takesMenu (c); };
        tk->setTooltip ("New every hit: Variation makes each hit new. Locked: one take, the same every hit. Cycle: the pad steps through its own takes in turn (round robin).");
        auto* ch = b->add (std::make_unique<Pick> ("Choke"), 0, 22, 26);
        ch->text = [this] { const int g = model.pad().choke; return g > 0 ? "Group " + juce::String (g) : juce::String ("None"); };
        ch->onClick = [this] (juce::Component* c) { chokeMenu (c); };
        ch->setTooltip ("A hit of a pad stops the other pads of its choke group (a 10 ms fade): an open and a closed sound, or a riser that the hit cuts.");
        put (0, std::move (b), true);
    }

    // II. THE SOURCE: the chosen layer's generator, its model and its controls
    wideCard (0, "THE SOURCE", "what sounds, layer by layer", art (1), 3);
    {
        auto b = std::make_unique<Body> (1);
        auto* ty = b->add (std::make_unique<Choices>(), 0, 24, 28);
        ty->fontSize = 11.5f;
        ty->names = [] { juce::StringArray s; for (int t = 0; t < kNumTypes; ++t) s.add (typeInfo (t).name); return s; };
        ty->current = [this] { return model.lay().type; };
        ty->onPick = [this] (int t)
        {
            auto& L = model.lay();
            if (L.type == t) return;
            L.type = t; L.mode = 0; L.defaults();   // a new type starts from its own defaults
            commit (true); showPad();
        };
        ty->setTooltip ("Strike: two objects collide. Swing: an object tears through the air. Brass: a section of lips in brass bores. Rise: a bowed plate, a rotor or rushing air that builds.");
        auto* md = b->add (std::make_unique<Choices>(), 0, 20, 26);
        md->names = [this] { juce::StringArray s; const auto& T = typeInfo (model.lay().type); for (int m = 0; m < T.nModes; ++m) s.add (T.modes[m]); return s; };
        md->current = [this] { return model.lay().mode; };
        md->onPick = [this] (int m) { auto& L = model.lay(); if (L.mode != m) { L.mode = m; commit (true); showPad(); } };
        md->setTooltip ("The model: what is struck, what swings, which section plays, what rises.");
        auto grid = std::make_unique<juce::Component>();
        for (int k = 0; k < kMaxKnobs; ++k)
        {
            auto f = std::make_unique<ValRow> (0.0, 100.0, 50.0, 1.0);
            f->onChange = [this, k] (double x, bool step) { model.lay().p[k] = (float) (x / 100.0); commit (step); };
            grid->addChildComponent (*f);
            knobs.push_back (f.release());
        }
        sourceKnobs = b->add (std::move (grid), 0, 104, 104);
        put (0, std::move (b), true);
    }

    // III. THE PLACE: where and when the chosen layer plays
    wideCard (0, "THE PLACE", "where and when it plays", art (2), 2);
    {
        auto b = std::make_unique<Body> (2);
        struct Spec { double lo, hi, def, step; const char* label; const char* help; int col; };
        static const Spec ps[6] =
        {
            { 0, 150, 80, 1,          "Level",     "How loud this layer is in the pad.", 0 },
            { -24, 24, 0, 0.1,        "Pitch",     "Moves the layer up or down, in semitones.", 0 },
            { 0, kMaxDelayMs, 0, 1,   "Delay",     "How long after the pad is struck this layer starts: 0 to 8000 ms, or in beats of the host's tempo. With Land on end, the time after the pad's riser ends.", 0 },
            { -180, 180, 0, 1,        "Direction", "Where the layer sits around you: 0 is straight ahead, 90 is to your right. You can also drag it on the ring on the plate.", 1 },
            { 0, 100, 10, 1,          "Spread",    "How wide the layer spreads from its direction.", 1 },
            { 0, 100, 25, 1,          "Hall Send", "How much of this layer goes to the Hall.", 1 },
        };
        for (int i = 0; i < 6; ++i)
        {
            auto* f = b->add (std::make_unique<ValRow> (ps[i].lo, ps[i].hi, ps[i].def, ps[i].step), ps[i].col, 28, 32);
            f->set (ps[i].label, ps[i].def, ps[i].help);
            place.push_back (f);
        }
        place[0]->onChange = [this] (double x, bool step) { model.lay().lvl = (float) (x / 100.0); commit (step); };
        place[1]->onChange = [this] (double x, bool step) { model.lay().pitch = (float) x; commit (step); };
        place[2]->onChange = [this] (double x, bool step) { auto& L = model.lay(); if (L.sync) L.beats = (float) x; else L.dly = (float) x; commit (step); };
        place[3]->onChange = [this] (double x, bool step) { model.lay().az = (float) x; commit (step); board.repaint(); };
        place[4]->onChange = [this] (double x, bool step) { model.lay().spread = (float) (x / 100.0); commit (step); board.repaint(); };
        place[5]->onChange = [this] (double x, bool step) { model.lay().send = (float) (x / 100.0); commit (step); };
        auto pct = [] (double x) { return juce::String (juce::roundToInt (x)) + " %"; };
        place[0]->format = pct; place[4]->format = pct; place[5]->format = pct;
        place[1]->format = [] (double x) { return (x > 0.04 ? "+" : "") + juce::String (x, 1) + " st"; };
        place[2]->format = [this] (double x) { return model.lay().sync ? beatsText (x) : juce::String (juce::roundToInt (x)) + " ms"; };
        place[3]->format = [] (double x) { return juce::String (juce::roundToInt (x)) + deg; };

        auto* sy = b->add (std::make_unique<Toggle> ("In beats"), 0, 22, 26);
        sy->isOn = [this] { return model.lay().sync; };
        sy->onToggle = [this]
        {
            auto& L = model.lay();
            // switching keeps the time: ms to the nearest quarter of a beat, beats to ms at the host's tempo
            const double bpm = juce::jlimit (20.0, 999.0, model.view.bpm);
            if (! L.sync) L.beats = (float) juce::jlimit (0.0, (double) kMaxBeats, std::round (L.dly * bpm / 60000.0 * 4.0) / 4.0);
            else L.dly = (float) juce::jlimit (0.0, (double) kMaxDelayMs, L.beats * 60000.0 / bpm);
            L.sync = ! L.sync;
            commit (true); showPad();
        };
        sy->setTooltip ("Delay in beats of the host's tempo (a quarter note is one beat) instead of milliseconds.");
        auto* la = b->add (std::make_unique<Toggle> ("Land on end"), 0, 22, 26);
        la->isOn = [this] { return model.lay().land; };
        la->onToggle = [this] { model.lay().land = ! model.lay().land; commit (true); showPad(); };
        la->setTooltip ("Starts this layer where the pad's riser ends (else its swing), take by take, so a hit lands on the end of a rise. Its Delay is then added after that.");
        auto* mv = b->add (std::make_unique<Pick> ("Movement"), 1, 32, 34);
        mv->text = [this] { return juce::String (kMoves[juce::jlimit (0, kNumMoves - 1, model.lay().move)]); };
        mv->onClick = [this] (juce::Component* c) { moveMenu (c); };
        mv->setTooltip ("How the layer moves around you while it sounds.");
        put (0, std::move (b), true);
    }
}

void ForgedEditor::buildMasterPage()
{
    auto art = [this] (int which)
    {
        return std::function<void (juce::Graphics&, juce::Rectangle<float>)> ([this, which] (juce::Graphics& g, juce::Rectangle<float> box) { drawArt (which, g, box); });
    };
    auto put = [this] (std::unique_ptr<Body> b)
    {
        auto* raw = custom (1, std::move (b), 150);
        raw->setBounds (raw->getX(), 78, raw->getWidth(), 158);
        return raw;
    };
    auto row = [this] (Body& b, int prm, const juce::String& label, int col)
    {
        auto* r = b.add (std::make_unique<sk::ui::Row> (proc, prm, label), col, 28, 30);
        r->setStacked (true);
        return r;
    };
    auto dialOf = [this] (Body& b, int prm, const juce::String& label, int col)
    {
        return b.add (std::make_unique<sk::ui::Knob> (proc, prm, label), col, 72, 76);
    };

    // I. THE TEXTURE: drive into a short, moving, metallic delay pair (after the Lyra-8 FX)
    wideCard (1, "THE TEXTURE", "drive into a metal delay pair", art (3), 2);
    {
        auto b = std::make_unique<Body> (2);
        dialOf (*b, pTexMix, "Texture", 0);
        row (*b, pTexDrive, "Drive", 0);
        auto note = std::make_unique<sk::ui::Note> ("After the Lyra-8 FX. The dry hit stays clean.");
        const int nh = note->heightFor (124);
        b->add (std::move (note), 0, nh, nh);
        row (*b, pTexTime, "Time", 1);
        row (*b, pTexFb, "Feedback", 1);
        row (*b, pTexMotion, "Motion", 1);
        row (*b, pTexTone, "Tone", 1);
        put (std::move (b));
    }

    // II. THE HALL
    wideCard (1, "THE HALL", "what it rings in", art (4));
    {
        auto b = std::make_unique<Body> (1);
        dialOf (*b, pReverb, "Hall", 0);
        row (*b, pSize, "Size", 0);
        row (*b, pPre, "Pre-delay", 0);
        put (std::move (b));
    }

    // III. THE FINISH: the three-band smash, punch, drive and the layers' grit, then width, low cut, volume into the limiter
    wideCard (1, "THE FINISH", "weight, level and the limiter", art (5), 2);
    {
        auto b = std::make_unique<Body> (2);
        row (*b, pSmash, "Smash", 0);
        row (*b, pGlue, "Punch", 0);
        row (*b, pDrive, "Drive", 0);
        row (*b, pGrit, "Layer Grit", 0);
        row (*b, pVelocity, "Velocity", 0);
        dialOf (*b, pVolume, "Volume", 1);
        row (*b, pWidth, "Width", 1);
        row (*b, pCut, "Low Cut", 1);
        put (std::move (b));
    }

    // IV. THE RENDER: the chosen pad to files, through everything above
    wideCard (1, "THE RENDER", "the pad to files", art (6));
    {
        auto b = std::make_unique<Body> (1);
        renderTakes = b->add (std::make_unique<ValRow> (1.0, (double) kMaxTakes, 1.0, 1.0), 0, 28, 31);
        renderTakes->set ("Takes", 1.0, "How many takes of the pad to render, 1 to 16: each a new variation (or the pad's own takes when it cycles or is locked).");
        renderTakes->onChange = [this] (double, bool) { repaint (20, 330, 860, 56); };
        auto* fm = b->add (std::make_unique<Pick> ("Format"), 0, 22, 26);
        fm->text = [this] { const int f = renderFmt < 0 ? juce::jlimit (0, 2, model.view.v.fmt) : renderFmt; return juce::String (kFmtName[f]) + (renderFmt < 0 ? " (track)" : ""); };
        fm->onClick = [this] (juce::Component* c) { formatMenu (c); };
        fm->setTooltip ("Stereo, 5.1 or 7.1 files (5.1 and 7.1 carry their speaker layout). Track follows the track's own output.");
        auto* st = b->add (std::make_unique<Toggle> ("Stems"), 0, 22, 25);
        st->isOn = [this] { return renderStems; };
        st->onToggle = [this] { renderStems = ! renderStems; repaint (20, 330, 860, 56); };
        st->setTooltip ("Stems per layer: also writes each layer alone, through the same Hall, Texture and finish, lined up with its take.");
        auto* go = b->add (std::make_unique<sk::ui::TextButton> ("Render the pad"), 0, 24, 28);
        go->setTooltip ("Renders the chosen pad, with the master section as it is now, from the hit to the end of its tail. Files go to the Forged renders folder; the newest are kept, and every render you drag out stays.");
        go->onClick = [this] { startRender(); };
        auto* chip = b->add (std::make_unique<RenderChip>(), 0, 34, 34);
        chip->files = [out = renderOut] { std::lock_guard<std::mutex> g (out->m); return out->files; };
        chip->busy = [this] { return renderer.busy(); };
        chip->onDragged = [out = renderOut]
        {
            std::lock_guard<std::mutex> g (out->m);
            if (! out->files.isEmpty()) juce::File (out->files[0]).getParentDirectory().getChildFile (".kept").create();
        };
        put (std::move (b));
    }
}

//==============================================================================
void ForgedEditor::commit (bool newStep)
{
    model.dsp().uiEdit (model.bank, newStep);
    model.seenRev = model.dsp().uiRev();
    typed.padsEdited();
    if (newStep)
    {
        undoKinds.push_back ('P');
        if (undoKinds.size() > 400) undoKinds.erase (undoKinds.begin());
        redoKinds.clear();
        typed.redoStack.clear();   // a new change ends what Redo could put back, of either kind
    }
    repaintPlate();
}

void ForgedEditor::repaintPlate()
{
    board.repaint();
    repaint (20, 330, 860, 56);   // the card pictures
}

void ForgedEditor::showPad()
{
    auto& P = model.pad();
    model.layer = juce::jlimit (0, juce::jmax (0, P.n - 1), model.layer);
    const auto& L = model.lay();
    const auto& T = typeInfo (L.type);
    if (nameLabel != nullptr && ! nameLabel->isBeingEdited()) nameLabel->setText (juce::String::fromUTF8 (P.name), juce::dontSendNotification);
    for (int k = 0; k < kPads; ++k) if (padLevel[(size_t) k] != nullptr) padLevel[(size_t) k]->setVisible (k == model.sel);
    if (vary != nullptr) vary->set ("Variation", P.vary * 100.0, "How much every hit of this pad differs from the last: each layer's knobs, level, timing, pitch and direction move a little.");

    // the type's knobs, without those its model leaves unused, packed four across
    if (sourceKnobs != nullptr)
    {
        const unsigned hide = T.hide[juce::jlimit (0, 7, L.mode)];
        constexpr int gap = 12;
        const int colW = (sourceKnobs->getWidth() - 3 * gap) / 4;
        int slot = 0;
        for (int k = 0; k < kMaxKnobs; ++k)
        {
            auto& f = *knobs[(size_t) k];
            const bool show = k < T.nKnobs && ! ((hide >> k) & 1u);
            f.setVisible (show);
            if (! show) continue;
            f.setBounds ((slot % 4) * (colW + gap), (slot / 4) * 36, colW, 28);
            f.set (T.knobs[k].name, L.p[k] * 100.0, T.knobs[k].help);
            ++slot;
        }
    }
    if (place.size() == 6)
    {
        if (L.sync) place[2]->setRange (0.0, (double) kMaxBeats, 0.0, 0.25);
        else place[2]->setRange (0.0, (double) kMaxDelayMs, 0.0, 1.0);
        const double pv[6] = { L.lvl * 100.0, L.pitch, L.sync ? L.beats : L.dly, L.az, L.spread * 100.0, L.send * 100.0 };
        const juce::String pl[6] = { "Level", "Pitch", L.land ? "Delay after rise" : "Delay", "Direction", "Spread", "Hall Send" };
        for (int i = 0; i < 6; ++i) place[(size_t) i]->set (pl[i], pv[i], place[(size_t) i]->getTooltip());
    }
    repaint();
}

//==============================================================================
std::vector<float> ForgedEditor::paramSnapshot() const
{
    std::vector<float> v ((size_t) typed.numParams() + 3);
    for (int i = 0; i < (int) v.size(); ++i) v[(size_t) i] = typed.getParam (i);
    return v;
}

// the master section's own step (the kit's parameter snapshots), as the kit's Undo does it
void ForgedEditor::kitStep (bool back)
{
    auto& from = back ? typed.undoStack : typed.redoStack;
    auto& to = back ? typed.redoStack : typed.undoStack;
    if (from.empty()) return;
    const auto target = from.back();
    from.pop_back();
    to.push_back (paramSnapshot());
    for (int i = 0; i < (int) target.size(); ++i)
        if (target[(size_t) i] != typed.getParam (i)) typed.setParamFromUi (i, target[(size_t) i]);
    typed.undoSnap = paramSnapshot();
    kitSeenSize = typed.undoStack.size();
    kitSeenBack = typed.undoStack.empty() ? std::vector<float>() : typed.undoStack.back();
}

void ForgedEditor::undoStep (bool back)
{
    auto& from = back ? undoKinds : redoKinds;
    auto& to = back ? redoKinds : undoKinds;
    auto padOk = [this, back] { return back ? model.dsp().canUndo() : model.dsp().canRedo(); };
    auto kitOk = [this, back] { return back ? ! typed.undoStack.empty() : ! typed.redoStack.empty(); };
    auto doPad = [this, back]
    {
        if (back ? model.dsp().uiUndo() : model.dsp().uiRedo())
        {
            model.bank = model.dsp().uiBank(); model.seenRev = model.dsp().uiRev();
            typed.padsEdited();
            showPad();
        }
    };
    while (! from.empty())
    {
        const char k = from.back();
        from.pop_back();
        if (k == 'P' && padOk()) { doPad(); to.push_back ('P'); return; }
        if (k == 'K' && kitOk()) { kitStep (back); to.push_back ('K'); return; }
    }
    if (! back) return;   // (Redo puts back only what this window took back)
    if (padOk()) { doPad(); to.push_back ('P'); }
    else if (kitOk()) { kitStep (true); to.push_back ('K'); }
}

bool ForgedEditor::keyPressed (const juce::KeyPress& k)
{
    const auto m = k.getModifiers();
    const int code = k.getKeyCode();
    if (m.isCommandDown() && (code == 'Z' || code == 'z')) { undoStep (! m.isShiftDown()); return true; }
    if (m.isCommandDown() && (code == 'Y' || code == 'y')) { undoStep (false); return true; }
    return false;
}

//==============================================================================
void ForgedEditor::tick()
{
    // the pads changed from outside the window (a session restore, a loaded bank)
    if (model.dsp().uiRev() != model.seenRev) { model.bank = model.dsp().uiBank(); model.seenRev = model.dsp().uiRev(); showPad(); }

    // a new master step in the kit's history (a parameter changed under your hand)
    const auto& us = typed.undoStack;
    if (us.size() != kitSeenSize || (! us.empty() && us.back() != kitSeenBack))
    {
        if (us.size() >= kitSeenSize && ! us.empty())
        {
            undoKinds.push_back ('K');
            if (undoKinds.size() > 400) undoKinds.erase (undoKinds.begin());
            redoKinds.clear();
        }
        kitSeenSize = us.size();
        kitSeenBack = us.empty() ? std::vector<float>() : us.back();
    }
    if (undoBtn != nullptr) undoBtn->setEnabled (model.dsp().canUndo() || ! typed.undoStack.empty());
    if (redoBtn != nullptr) redoBtn->setEnabled (! redoKinds.empty());

    // the card pictures follow the pads, the meters and the render
    const auto& v = model.view.v;
    juce::int64 sig = (juce::int64) model.seenRev * 131 + model.sel * 17 + model.layer * 5 + (renderer.busy() ? 1 : 0)
                    + (juce::int64) juce::roundToInt (v.gr * 60.0f) * 1009 + (juce::int64) renderFmt * 7 + (renderStems ? 3 : 0)
                    + (juce::int64) v.fmt * 100003;
    {
        std::lock_guard<std::mutex> g (renderOut->m);
        sig += renderOut->files.size() * 37;
    }
    if (sig != lastArtSig || renderer.busy()) { lastArtSig = sig; repaint (20, 330, 860, 56); }
}

void ForgedEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    auto& P = model.pad();
    juce::String nm = juce::String::fromUTF8 (P.name);
    if (nm.length() > 18) nm = nm.substring (0, 17).trimEnd() + "...";
    labels.add ("PAD");   values.add (nm);
    labels.add ("LAYER"); values.add (juce::String (model.layer + 1) + " of " + juce::String (P.n) + ", " + typeInfo (model.lay().type).name);
    labels.add ("SOUNDING"); values.add (juce::String (model.haveView ? model.view.v.voices : 0));
    const float gr = model.view.v.gr;
    rightLabel = "LIMITER";
    rightValue = gr < 0.999f ? juce::String (20.0f * std::log10 (juce::jmax (1.0e-4f, gr)), 1) + " dB" : juce::String ("0.0 dB");
}

void ForgedEditor::openSettings()
{
    juce::CallOutBox::launchAsynchronously (withFxSwitch (std::make_unique<SettingsPanel> (proc)), getLocalArea (gear, gear->getLocalBounds()), this);
}

//==============================================================================
void ForgedEditor::copyMenu (juce::Component* from)
{
    juce::PopupMenu m;
    for (int i = 0; i < kPads; ++i) if (i != model.sel) m.addItem (i + 1, noteName (36 + i) + "  " + juce::String::fromUTF8 (model.bank.pads[i].name));
    juce::Component::SafePointer<ForgedEditor> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (from), [safe] (int r)
    {
        if (safe == nullptr || r <= 0) return;
        auto& w = *safe;
        auto& bank = w.model.bank;
        const int to = r - 1;
        // the copy gets a name of its own: "Name copy", then "Name copy 2" and so on, never one another pad has
        const juce::String base = juce::String::fromUTF8 (bank.pads[w.model.sel].name).upToLastOccurrenceOf (" copy", false, false).trim();
        auto taken = [&bank, to] (const juce::String& n) { for (int i = 0; i < kPads; ++i) if (i != to && n == juce::String::fromUTF8 (bank.pads[i].name)) return true; return false; };
        juce::String nm = base + " copy";
        for (int k = 2; taken (nm) && k < 100; ++k) nm = base + " copy " + juce::String (k);
        bank.pads[to] = bank.pads[w.model.sel];
        bank.pads[to].setName (nm.toRawUTF8());
        w.commit (true);
        w.model.sel = to; w.showPad();
    });
}

void ForgedEditor::moveMenu (juce::Component* from)
{
    juce::PopupMenu m;
    const int cur = model.lay().move;
    for (int i = 0; i < kNumMoves; ++i) m.addItem (i + 1, kMoves[i], true, i == cur);
    juce::Component::SafePointer<ForgedEditor> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (from), [safe] (int r)
    {
        if (safe != nullptr && r > 0) { safe->model.lay().move = r - 1; safe->commit (true); safe->showPad(); }
    });
}

void ForgedEditor::takesMenu (juce::Component* from)
{
    juce::PopupMenu m;
    const auto& P = model.pad();
    m.addItem (1, "New every hit", true, P.takes == 0);
    m.addItem (2, "The same every hit (locked)", true, P.takes == 1);
    juce::PopupMenu cyc;
    for (int n = 2; n <= kMaxTakes; ++n) cyc.addItem (100 + n, juce::String (n) + " takes", true, P.takes == n);
    m.addSubMenu ("Cycle through takes (round robin)", cyc, true, juce::Image(), P.takes >= 2);
    m.addSeparator();
    m.addItem (3, "Other takes (a new seed)", P.takes > 0);
    juce::Component::SafePointer<ForgedEditor> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (from), [safe] (int r)
    {
        if (safe == nullptr || r <= 0) return;
        auto& Q = safe->model.pad();
        if (r == 1) Q.takes = 0;
        else if (r == 2) Q.takes = 1;
        else if (r == 3) Q.seed = (std::uint32_t) juce::Random::getSystemRandom().nextInt() | 1u;
        else if (r >= 102) Q.takes = r - 100;
        safe->commit (true);
        safe->showPad();
    });
}

void ForgedEditor::chokeMenu (juce::Component* from)
{
    juce::PopupMenu m;
    const int cur = model.pad().choke;
    m.addItem (1, "None", true, cur == 0);
    for (int g = 1; g <= kChokeGroups; ++g)
    {
        juce::String who;
        for (int i = 0; i < kPads; ++i) if (i != model.sel && model.bank.pads[i].choke == g) who += (who.isEmpty() ? "  (with " : ", ") + juce::String::fromUTF8 (model.bank.pads[i].name);
        m.addItem (g + 1, "Group " + juce::String (g) + (who.isEmpty() ? juce::String() : who + ")"), true, cur == g);
    }
    juce::Component::SafePointer<ForgedEditor> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (from), [safe] (int r)
    {
        if (safe != nullptr && r > 0) { safe->model.pad().choke = r - 1; safe->commit (true); safe->showPad(); }
    });
}

// the kit of the preset on show (a user preset, or none: the factory pads)
int ForgedEditor::kitIndex() const
{
    const int i = typed.getPresetIndex();
    return i >= 0 && i < kNumKits && ! typed.isUserPreset (i) ? i : 0;
}

// a new sound on one pad (ForgedBank.h: randomizePad); the caller commits
void ForgedEditor::randomize (int pad)
{
    Rng r ((std::uint32_t) juce::Random::getSystemRandom().nextInt() | 1u);
    randomizePad (r, model.bank.pads[pad]);
    model.layer = 0;
}

void ForgedEditor::bankMenu (juce::Component* from)
{
    juce::PopupMenu m;
    m.addItem (1, "Save the bank as...");
    m.addItem (2, "Load a bank...");
    m.addSeparator();
    m.addItem (3, "Put back all sixteen pads of the kit " + juce::String (kitName (kitIndex())) + " (Undo takes it back)");
    m.addItem (4, "Randomize every pad (Undo takes it back)");
    juce::Component::SafePointer<ForgedEditor> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (from), [safe] (int r)
    {
        if (safe == nullptr) return;
        if (r == 1) safe->saveBank();
        else if (r == 2) safe->loadBank();
        else if (r == 3) { safe->model.bank = kitBank (safe->kitIndex()); safe->commit (true); safe->showPad(); }
        else if (r == 4) { for (int i = 0; i < kPads; ++i) safe->randomize (i); safe->commit (true); safe->showPad(); }
    });
}

void ForgedEditor::formatMenu (juce::Component* from)
{
    juce::PopupMenu m;
    m.addItem (1, "The track's own (" + juce::String (kFmtName[juce::jlimit (0, 2, model.view.v.fmt)]) + ")", true, renderFmt < 0);
    for (int f = 0; f < 3; ++f) m.addItem (f + 2, kFmtName[f], true, renderFmt == f);
    juce::Component::SafePointer<ForgedEditor> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (from), [safe] (int r)
    {
        if (safe != nullptr && r > 0) { safe->renderFmt = r - 2; safe->repaint(); }
    });
}

void ForgedEditor::saveBank()
{
    const auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
    chooser = std::make_unique<juce::FileChooser> ("Save the bank", dir.getChildFile ("Forged bank.forged"), "*.forged");
    juce::Component::SafePointer<ForgedEditor> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [safe] (const juce::FileChooser& fc)
    {
        if (safe == nullptr) return;
        auto f = fc.getResult();
        if (f == juce::File()) return;
        f = f.withFileExtension ("forged");
        const std::string s = bankToText (safe->model.bank);
        if (! f.replaceWithData (s.data(), s.size()))
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Forged", "The bank could not be saved to " + f.getFullPathName() + ".");
    });
}

void ForgedEditor::loadBank()
{
    const auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
    chooser = std::make_unique<juce::FileChooser> ("Load a bank", dir, "*.forged");
    juce::Component::SafePointer<ForgedEditor> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe] (const juce::FileChooser& fc)
    {
        if (safe == nullptr) return;
        const auto f = fc.getResult();
        if (! f.existsAsFile()) return;
        juce::MemoryBlock mb;
        const bool read = f.getSize() < 4 * 1024 * 1024 && f.loadFileAsData (mb);
        const std::string s = read ? mb.toString().toStdString() : std::string();
        if (! read || ! safe->model.dsp().uiLoadText (s))
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Forged", f.getFileName() + " is not a Forged bank.");
            return;
        }
        auto& w = *safe;
        w.model.bank = w.model.dsp().uiBank(); w.model.seenRev = w.model.dsp().uiRev();
        w.undoKinds.push_back ('P'); w.redoKinds.clear();
        w.typed.padsEdited();
        w.showPad();
    });
}

void ForgedEditor::startRender()
{
    if (renderer.busy()) return;
    render::Job j;
    j.bank = model.bank; j.pad = model.sel;
    float v[kNumParams];
    for (int i = 0; i < kNumParams; ++i) v[i] = typed.getParam (i);
    masterFromParams (v, j.master);
    j.master.lfe = juce::jlimit (0.0, 1.0, (double) typed.getParam (typed.lfeParam()) / 100.0);
    j.padLevel = v[pPad1 + model.sel] / 100.0;
    j.fmt = renderFmt < 0 ? juce::jlimit (0, 2, model.view.v.fmt) : renderFmt;
    j.takes = juce::jlimit (1, kMaxTakes, juce::roundToInt (renderTakes != nullptr ? renderTakes->value() : 1.0));
    j.stems = renderStems;
    j.sr = typed.getSampleRate() > 8000.0 ? typed.getSampleRate() : 48000.0;
    j.bpm = model.view.bpm;
    j.seed = (std::uint32_t) juce::Random::getSystemRandom().nextInt() | 1u;
    {
        std::lock_guard<std::mutex> g (renderOut->m);
        renderOut->files.clear();
    }
    auto out = renderOut;
    renderer.request ([j, out] (juce::File& first, const std::atomic<bool>& cancel)
    {
        const auto takes = render::renderJob (j, &cancel);
        if (takes.empty() || cancel.load()) return false;
        const auto stamp = juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H%M%S");
        const auto dir = renderRoot().getChildFile (juce::File::createLegalFileName ("Forged " + juce::String::fromUTF8 (j.bank.pads[j.pad].name) + " " + stamp));
        if (! dir.createDirectory()) return false;
        juce::StringArray list;
        for (const auto& t : takes)
        {
            const auto f = dir.getNonexistentChildFile (juce::File::createLegalFileName (juce::String::fromUTF8 (t.name.c_str())), ".wav", false);
            const auto bytes = render::wavBytes (t.audio, t.nc, j.sr);
            if (! f.replaceWithData (bytes.data(), bytes.size())) return false;
            list.add (f.getFullPathName());
        }
        first = juce::File (list[0]);
        {
            std::lock_guard<std::mutex> g (out->m);
            out->files = list;
        }
        pruneRenderFolders (24);
        return true;
    });
    repaint();
}

//==============================================================================
// The small pictures at the top of the cards, drawn in the box's own coordinates, reading the pad, the layer and the master.
void ForgedEditor::drawArt (int which, juce::Graphics& g, juce::Rectangle<float> box)
{
    const auto gold_ = gold(), red = skc::brass, dimRed = skc::brass.withAlpha (0.4f);
    const float x0 = box.getX(), y0 = box.getY(), w = box.getWidth(), h = box.getHeight();
    auto n01 = [this] (int idx) { const auto& in = typed.info (idx); return juce::jlimit (0.0f, 1.0f, (typed.getParam (idx) - in.lo) / (in.hi - in.lo)); };
    auto small = [&g] (const juce::String& t, juce::Rectangle<float> r, juce::Justification j)
    {
        g.setColour (skc::dim);
        g.setFont (skc::sans (9.0f));
        g.drawText (t, r, j, false);
    };
    const auto& P = model.pad();
    const auto& L = model.lay();

    switch (which)
    {
        case 0:   // the pad: a row of hits, each as tall as it would land: varied, locked, or a cycle of takes; the level lifts them all
        {
            const int n = 12;
            const float lvl = 0.35f + 0.65f * juce::jlimit (0.0f, 1.0f, typed.getParam (pPad1 + model.sel) / 150.0f);
            for (int k = 0; k < n; ++k)
            {
                const int key = P.takes <= 0 ? k : (P.takes == 1 ? 0 : k % P.takes);
                const float var = P.takes == 1 ? 0.0f : P.vary;
                const float hh = (h - 14.0f) * lvl * (1.0f - 0.75f * var * hsh (key, 3.0f + (float) (P.seed % 97)));
                const float x = x0 + 8.0f + (float) k * (w - 16.0f) / (float) (n - 1);
                const bool cycStart = P.takes >= 2 && k % P.takes == 0;
                g.setColour ((cycStart ? gold_ : red).withAlpha (0.55f + 0.45f * (1.0f - (float) k / (float) n)));
                g.fillRect (x - 1.2f, y0 + h - 5.0f - hh, 2.4f, hh);
            }
            g.setColour (dimRed);
            g.fillRect (x0 + 4.0f, y0 + h - 5.0f, w - 8.0f, 1.0f);
            small (takesText (P).toLowerCase(), { x0 + 4.0f, y0 + 1.0f, w - 8.0f, 11.0f }, juce::Justification::centredLeft);
            if (P.choke > 0) small ("choke " + juce::String (P.choke), { x0 + 4.0f, y0 + 1.0f, w - 8.0f, 11.0f }, juce::Justification::centredRight);
            break;
        }
        case 1:   // the source: a picture of the generator, its knobs moving it
        {
            const auto col = typeColour (L.type);
            const auto& T = typeInfo (L.type);
            auto kv = [&L] (int k) { return juce::jlimit (0.0f, 1.0f, L.p[k]); };
            const float cx = x0 + w * 0.5f, base = y0 + h - 8.0f;
            switch (L.type)
            {
                case tStrike:   // a striker falls on a plate that rings
                {
                    const float pw = 50.0f + 90.0f * kv (1), sr = 3.0f + 6.0f * kv (3);
                    const int rings = 1 + juce::roundToInt (kv (4) * 4.0f);
                    for (int r = 0; r < rings; ++r)
                    {
                        const float rr = pw * 0.5f + 10.0f + 9.0f * (float) r;
                        g.setColour (col.withAlpha (0.5f - 0.09f * (float) r));
                        g.drawEllipse (cx - rr, base - 6.0f - rr * 0.18f, rr * 2.0f, rr * 0.36f, 1.0f);
                    }
                    g.setColour (col);
                    g.fillRoundedRectangle (cx - pw * 0.5f, base - 3.0f, pw, 4.0f, 1.5f);
                    const float sy = base - 10.0f - sr - 12.0f * (1.0f - kv (0));
                    g.setColour (gold_);
                    g.fillEllipse (cx - sr, sy - sr, sr * 2.0f, sr * 2.0f);
                    for (int k = 0; k < 3; ++k)   // speed lines above the striker
                        g.drawLine (cx - 5.0f + 5.0f * (float) k, sy - sr - 3.0f, cx - 5.0f + 5.0f * (float) k, sy - sr - 3.0f - 10.0f * kv (0), 1.0f);
                    break;
                }
                case tSwing:   // an arc through the air, with the whistle along it
                {
                    const float span = 90.0f + 140.0f * kv (1), lift = 12.0f + 14.0f * kv (0);
                    juce::Path arc;
                    arc.startNewSubPath (cx - span * 0.5f, base);
                    arc.quadraticTo (cx, base - lift * 2.0f, cx + span * 0.5f, base);
                    g.setColour (col.withAlpha (0.35f));
                    g.strokePath (arc, juce::PathStrokeType (1.0f + 4.0f * kv (2)));
                    juce::Path wh;
                    const int n = 60;
                    for (int i = 0; i <= n; ++i)
                    {
                        const float t = (float) i / (float) n;
                        const float x = cx - span * 0.5f + span * t;
                        const float y = base - lift * 4.0f * t * (1.0f - t) + 3.0f * kv (3) * std::sin (t * (10.0f + 30.0f * kv (0)));
                        if (i == 0) wh.startNewSubPath (x, y); else wh.lineTo (x, y);
                    }
                    g.setColour (col);
                    g.strokePath (wh, juce::PathStrokeType (1.2f));
                    const float hx = cx + span * (kv (4) - 0.5f) * 0.6f;
                    g.setColour (gold_);
                    g.fillEllipse (hx - 3.0f, base - lift - 3.0f, 6.0f, 6.0f);
                    break;
                }
                case tBrass:   // a bell and its blare
                {
                    juce::Path bell;
                    const float bx = cx - 70.0f, by = y0 + h * 0.55f, bh = 10.0f + 10.0f * kv (7);
                    bell.startNewSubPath (bx - 40.0f, by - 2.0f);
                    bell.quadraticTo (bx, by - 3.0f, bx + 14.0f, by - bh);
                    bell.lineTo (bx + 14.0f, by + bh);
                    bell.quadraticTo (bx, by + 3.0f, bx - 40.0f, by + 2.0f);
                    bell.closeSubPath();
                    g.setColour (col.withAlpha (0.85f));
                    g.fillPath (bell);
                    const int lines = 2 + juce::roundToInt (kv (5) * 4.0f);
                    for (int i = 0; i < lines; ++i)
                    {
                        juce::Path wv;
                        const float yy = by + ((float) i - (float) (lines - 1) * 0.5f) * 5.0f;
                        for (int s = 0; s <= 40; ++s)
                        {
                            const float t = (float) s / 40.0f;
                            const float x = bx + 20.0f + t * 150.0f;
                            const float y = yy + (1.0f + 3.0f * kv (3)) * std::sin (t * 18.0f + (float) i) * (0.4f + kv (4) * 0.6f);
                            if (s == 0) wv.startNewSubPath (x, y); else wv.lineTo (x, y);
                        }
                        g.setColour (col.withAlpha (0.25f + 0.5f * kv (3)));
                        g.strokePath (wv, juce::PathStrokeType (1.0f));
                    }
                    break;
                }
                default:   // a rise: a curve that climbs (late with tension), pulses along it
                {
                    juce::Path rise;
                    const float span = 120.0f + 120.0f * kv (0), top = y0 + 6.0f + 12.0f * (1.0f - kv (1));
                    const bool down = L.mode == 2;
                    const float k = 1.0f + 4.0f * kv (4);
                    for (int i = 0; i <= 50; ++i)
                    {
                        const float t = (float) i / 50.0f;
                        const float f = std::pow (t, k);
                        const float x = cx - span * 0.5f + span * t;
                        const float y = down ? top + (base - top) * f : base - (base - top) * f;
                        if (i == 0) rise.startNewSubPath (x, y); else rise.lineTo (x, y);
                    }
                    g.setColour (col);
                    g.strokePath (rise, juce::PathStrokeType (1.4f));
                    const int pulses = 4 + juce::roundToInt (kv (3) * 14.0f);
                    for (int i = 1; i < pulses; ++i)
                    {
                        const float t = (float) i / (float) pulses;
                        const float x = cx - span * 0.5f + span * t;
                        g.setColour (col.withAlpha (0.25f + 0.4f * kv (2)));
                        g.drawLine (x, base + 2.0f, x, base - 4.0f - 6.0f * t, 1.0f);
                    }
                    if (L.mode == 3) { g.setColour (gold_); g.fillRect (cx + span * 0.5f, top - 2.0f, 2.0f, base - top + 4.0f); }   // Suck stops dead
                    break;
                }
            }
            small ("layer " + juce::String (model.layer + 1) + " of " + juce::String (P.n), { x0 + 6.0f, y0 + 1.0f, 120.0f, 11.0f }, juce::Justification::centredLeft);
            small (juce::String (T.name).toLowerCase() + ", " + juce::String (T.modes[juce::jlimit (0, T.nModes - 1, L.mode)]).toLowerCase(),
                   { x0 + w - 166.0f, y0 + 1.0f, 160.0f, 11.0f }, juce::Justification::centredRight);
            break;
        }
        case 2:   // the place: you from above with the layer's wedge, and when it starts on a short time line
        {
            const juce::Point<float> c (x0 + 34.0f, y0 + h * 0.5f + 2.0f);
            const float r = h * 0.5f - 4.0f;
            g.setColour (dimRed);
            g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 1.0f);
            const float a = juce::degreesToRadians (L.az), half = juce::degreesToRadians (6.0f + 84.0f * L.spread);
            juce::Path wedge;
            wedge.addPieSegment (c.x - r, c.y - r, r * 2.0f, r * 2.0f, a - half, a + half, 0.0f);
            g.setColour (typeColour (L.type).withAlpha (0.45f));
            g.fillPath (wedge);
            g.setColour (skc::text);
            g.fillEllipse (c.x - 2.0f, c.y - 2.0f, 4.0f, 4.0f);
            // the time line: 0 to the delay (or a riser first, with Land on end), the layer's level as the height of its mark
            const float tx = x0 + 78.0f, tw = w - 90.0f, ty = y0 + h - 9.0f;
            g.setColour (dimRed);
            g.fillRect (tx, ty, tw, 1.0f);
            const double ms = L.sync ? L.beats * 60000.0 / juce::jlimit (20.0, 999.0, model.view.bpm) : L.dly;
            float at = (float) juce::jlimit (0.0, 1.0, std::sqrt (ms / 4000.0));
            if (L.land)
            {
                juce::Path rp;
                rp.startNewSubPath (tx, ty);
                rp.quadraticTo (tx + tw * 0.35f, ty, tx + tw * 0.45f, y0 + 8.0f);
                g.setColour (skc::dim);
                g.strokePath (rp, juce::PathStrokeType (1.0f));
                at = 0.45f + 0.55f * at;
            }
            const float mx = tx + tw * at, mh = (h - 16.0f) * juce::jlimit (0.15f, 1.0f, L.lvl / 1.5f + 0.2f);
            g.setColour (typeColour (L.type));
            g.fillRect (mx - 1.5f, ty - mh, 3.0f, mh);
            small (L.land ? "lands on the rise" : (ms < 0.5 ? "on the hit" : (L.sync ? beatsText (L.beats) : juce::String (juce::roundToInt (ms)) + " ms") + " after"),
                   { tx, y0 + 1.0f, tw, 11.0f }, juce::Justification::centredRight);
            if (L.move > 0) small (juce::String (kMoves[L.move]).toLowerCase(), { tx, y0 + 1.0f, tw * 0.6f, 11.0f }, juce::Justification::centredLeft);
            break;
        }
        case 3:   // the texture: two delay lines answering each other, more echoes with feedback, closer with a short time
        {
            const float mix = n01 (pTexMix), dr = n01 (pTexDrive), tm = n01 (pTexTime), fb = n01 (pTexFb), mo = n01 (pTexMotion), tn = n01 (pTexTone);
            const float base = y0 + h - 6.0f;
            g.setColour (gold_);
            g.fillRect (x0 + 10.0f, base - (h - 10.0f) * (0.5f + 0.5f * dr), 3.0f, (h - 10.0f) * (0.5f + 0.5f * dr));   // the dry hit
            const float gap = 5.0f + 20.0f * tm;
            float amp = (h - 12.0f) * (0.3f + 0.7f * mix);
            float x = x0 + 14.0f;
            for (int i = 0; i < 40 && x < x0 + w - 6.0f && amp > 1.0f; ++i)
            {
                x += gap * (1.0f + 0.25f * mo * std::sin ((float) i * 1.3f));
                const auto col = (i % 2 ? red : red.interpolatedWith (skc::text, 0.5f * tn));
                g.setColour (col.withAlpha (0.85f));
                g.fillRect (x, base - amp, 2.0f, amp);
                amp *= 0.35f + 0.6f * fb;
            }
            g.setColour (dimRed);
            g.fillRect (x0 + 6.0f, base, w - 12.0f, 1.0f);
            break;
        }
        case 4:   // the hall: an arch that grows with Size, echoes that grow with Hall, a gap before them with Pre-delay
        {
            const float rv = n01 (pReverb), sz = n01 (pSize), pre = n01 (pPre);
            const float cx = x0 + w * 0.32f, baseY = y0 + h - 2.0f;
            auto arch = [&] (float ax, float rx, float leg, juce::Colour col)
            {
                juce::Path a;
                a.startNewSubPath (ax - rx, baseY);
                a.lineTo (ax - rx, baseY - leg);
                a.addCentredArc (ax, baseY - leg, rx, rx, 0.0f, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, false);
                a.lineTo (ax + rx, baseY);
                g.setColour (col);
                g.strokePath (a, juce::PathStrokeType (1.0f));
            };
            const float rx = 9.0f + 9.0f * sz;
            arch (cx, rx, 14.0f + 6.0f * sz, gold_);
            arch (cx, rx * 0.45f, 10.0f, gold_.withAlpha (0.45f));
            const int echoes = 2 + juce::roundToInt (3.0f * sz);
            const float ex = cx + rx + 8.0f + 18.0f * pre;
            for (int i = 0; i < echoes; ++i)
            {
                const float er = 5.0f + 4.0f * (float) i;
                g.setColour (red.withAlpha (juce::jlimit (0.05f, 1.0f, (0.15f + 0.8f * rv) * (1.0f - 0.18f * (float) i))));
                g.drawEllipse (ex + er * 0.6f - er, baseY - 14.0f - er, er * 2.0f, er * 2.0f, 1.0f);
            }
            break;
        }
        case 5:   // the finish: a hit's shape squashed by Smash and Punch under the -1 dBTP lid, and the limiter's pull, live
        {
            const float sm = n01 (pSmash), pu = n01 (pGlue), dr = n01 (pDrive), vol = n01 (pVolume), wd = n01 (pWidth);
            const float base = y0 + h - 5.0f, lid = y0 + 9.0f;
            const float gw = w - 60.0f;
            juce::Path env;
            env.startNewSubPath (x0 + 8.0f, base);
            for (int i = 0; i <= 60; ++i)
            {
                const float t = (float) i / 60.0f;
                float e = std::exp (-t * (7.0f - 5.0f * sm));
                e = std::pow (e, 1.0f - 0.5f * sm);
                if (t < 0.06f) e = juce::jmin (1.0f, e * (1.0f + pu));
                e = std::tanh (e * (1.0f + 2.0f * dr)) / std::tanh (1.0f + 2.0f * dr);
                env.lineTo (x0 + 8.0f + gw * t, base - (base - lid) * e * (0.5f + 0.5f * vol));
            }
            env.lineTo (x0 + 8.0f + gw, base);
            env.closeSubPath();
            g.setColour (red.withAlpha (0.25f + 0.2f * wd));
            g.fillPath (env);
            g.setColour (red);
            g.strokePath (env, juce::PathStrokeType (1.0f));
            const float dashes[] = { 3.0f, 3.0f };
            g.setColour (gold_.withAlpha (0.8f));
            g.drawDashedLine (juce::Line<float> (x0 + 6.0f, lid, x0 + 8.0f + gw, lid), dashes, 2, 1.0f);
            small ("-1 dBTP", { x0 + 8.0f + gw - 50.0f, lid + 1.0f, 50.0f, 10.0f }, juce::Justification::centredRight);
            // the limiter, now
            const float grDb = model.view.v.gr > 0.0f ? -20.0f * std::log10 (juce::jmax (1.0e-4f, model.view.v.gr)) : 0.0f;
            const float f = juce::jlimit (0.0f, 1.0f, grDb / 12.0f);
            const juce::Rectangle<float> meter (x0 + w - 40.0f, y0 + 6.0f, 8.0f, h - 12.0f);
            g.setColour (skc::bg.withAlpha (0.6f));
            g.fillRect (meter);
            g.setColour (gold_);
            g.fillRect (meter.withHeight (meter.getHeight() * f));
            g.setColour (dimRed);
            g.drawRect (meter, 1.0f);
            small ("LIM", { x0 + w - 30.0f, y0 + 6.0f, 28.0f, 10.0f }, juce::Justification::centredLeft);
            break;
        }
        default:   // the render: the takes as small files (with a stem under each per layer), the format, and how far it got
        {
            const int takes = juce::jlimit (1, kMaxTakes, juce::roundToInt (renderTakes != nullptr ? renderTakes->value() : 1.0));
            const int stems = renderStems ? juce::jlimit (1, kLayers, P.n) : 0;
            const int shown = juce::jmin (takes, 8);
            const float cw = (w - 12.0f) / (float) shown;
            const bool busy = renderer.busy();
            juce::StringArray files;
            {
                std::lock_guard<std::mutex> gl (renderOut->m);
                files = renderOut->files;
            }
            for (int i = 0; i < shown; ++i)
            {
                const float bx = x0 + 6.0f + cw * (float) i;
                const float th = stems > 0 ? 12.0f : h - 18.0f;
                const bool lit = ! files.isEmpty() || (busy && (int) (juce::Time::getMillisecondCounter() / 200) % shown >= i);
                g.setColour ((lit ? gold_ : red).withAlpha (lit ? 0.85f : 0.45f));
                g.drawRoundedRectangle (bx + 1.0f, y0 + 14.0f, cw - 3.0f, th, 2.0f, 1.0f);
                g.fillRect (bx + 4.0f, y0 + 14.0f + th * 0.5f - 0.5f, (cw - 9.0f) * (0.4f + 0.6f * hsh (i, 1.0f)), 1.0f);
                for (int s = 0; s < stems; ++s)
                {
                    const float sy = y0 + 29.0f + (float) s * 4.0f;
                    if (sy > y0 + h - 2.0f) break;
                    g.setColour (typeColour (P.L[s].type).withAlpha (0.7f));
                    g.fillRect (bx + 2.0f, sy, cw - 5.0f, 2.0f);
                }
            }
            const int f = renderFmt < 0 ? juce::jlimit (0, 2, model.view.v.fmt) : renderFmt;
            small (juce::String (takes) + (takes == 1 ? " take, " : " takes, ") + juce::String (kFmtName[f]).toLowerCase(), { x0 + 4.0f, y0 + 1.0f, w - 8.0f, 11.0f }, juce::Justification::centredLeft);
            break;
        }
    }
}
