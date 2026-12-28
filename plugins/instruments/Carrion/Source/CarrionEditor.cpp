#include "CarrionEditor.h"
#include <cmath>

using namespace crn;
using namespace crn::ui;

namespace
{
    // Carrion's colours: dried blood over soot, with old bone for the pads. (Red-orange iron is Forged's, bile green Pestilence's.)
    void carrionPalette()
    {
        // Classic: soot, bone, dried blood
        skc::classic() = { juce::Colour (0xff130e0f), juce::Colour (0xff1c1517), juce::Colour (0xff191213), juce::Colour (0xff382629),
                           juce::Colour (0xff4a3236), juce::Colour (0xffece0d0), juce::Colour (0xffa29086), juce::Colour (0xffb8404e),
                           juce::Colour (0xffcbb9a4), juce::Colour (0xffa04452), juce::Colour (0xff3a1820), juce::Colour (0xfff0e0c8),
                           juce::Colour (0xffe07484), juce::Colour (0xff1c1517), juce::Colour (0xff4a1822) };
        // Grimoire: dried blood, with old bone as the second colour
        skc::grimoireAccent() = { juce::Colour (0xffb8404e), juce::Colour (0xffe07484), juce::Colour (0xffdccdb0), juce::Colour (0xff200a10) };
    }

    juce::Colour bone() { return skc::grimoireAccent().second; }

    juce::Font disp (float h) { return grimoire::on() ? grimoire::display (h) : skc::title (h * 0.82f); }
    juce::Font ital (float h) { return grimoire::on() ? grimoire::italic (h) : skc::sans (h * 0.85f); }

    juce::String noteName (int m)
    {
        static const char* const n[] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
        return juce::String (n[((m % 12) + 12) % 12]) + juce::String (m / 12 - 2);   // C3 = 60, so note 36 is C1
    }

    const juce::String deg = juce::String (juce::CharPointer_UTF8 ("\xc2\xb0"));

    // the speakers of each output, in kit slot order L R C LFE Ls Rs Lsr Rsr (degrees, 0 = front, + = right; -999 = none)
    constexpr float kSpk[3][8] = { { -30, 30, -999, -999, -999, -999, -999, -999 },
                                   { -30, 30, 0, -999, -110, 110, -999, -999 },
                                   { -30, 30, 0, -999, -90, 90, -150, 150 } };
    const char* const kSpkName[8] = { "L", "R", "C", "LFE", "Ls", "Rs", "Lsr", "Rsr" };
    const char* const kFmtName[3] = { "Stereo", "5.1", "7.1" };

    // "Effort" for a body that works (wings, bone, flesh), "Speed" for one that moves over the ground
    const char* effortLabel (int b) { return (b == bClaws || b == bScales || b == bChitin) ? "Speed" : "Effort"; }

    const char* const kExportModes[4] = { "Variations", "Loops", "Size", "Effort" };
    const char* const kExportHelp[4] =
    {
        "Variations: renders the chosen pad again and again, each play new (as many as Files asks for). A pad with a loop is held for three seconds and then let go, so its release is in the file.",
        "Loops: renders the chosen pad's loop layers as seamless loops: a hovering wing is cut to whole strokes, any other loop is closed with a crossfade. Only for a pad with a loop.",
        "Size: renders the chosen pad five times, from smaller to bigger: every layer's Size moves by -30, -15, 0, +15 and +30.",
        "Effort: renders the chosen pad five times, from calmer to harder: every layer's Effort moves by -30, -15, 0, +15 and +30.",
    };

    float hsh (int i, float seed) { const float v = std::sin ((float) i * 12.9898f + seed) * 43758.5453f; return v - std::floor (v); }

    // where exports go: one folder per export inside the house's render folder; folders that were dragged out are kept
    juce::File exportRoot() { return sk::render::renderFolder ("Carrion"); }
    void pruneExportFolders (int keep)
    {
        auto dirs = exportRoot().findChildFiles (juce::File::findDirectories, false);
        std::sort (dirs.begin(), dirs.end(), [] (const juce::File& a, const juce::File& b) { return a.getLastModificationTime() > b.getLastModificationTime(); });
        int n = 0;
        for (auto& d : dirs)
        {
            if (d.getChildFile (".kept").existsAsFile()) continue;   // a DAW may still read these files
            if (++n > keep) d.deleteRecursively();
        }
    }

    // The gear's pop-up: the LFE send for surround tracks
    class SettingsPanel : public juce::Component, private juce::Timer
    {
    public:
        explicit SettingsPanel (sk::SkProcessorBase& p) : proc (p)
        {
            lfe = std::make_unique<sk::ui::Row> (p, p.lfeParam(), "LFE Send");
            lfe->setBounds (14, 30, 272, 22);
            addAndMakeVisible (*lfe);
            note = std::make_unique<sk::ui::Note> ("The output follows the track: stereo, 5.1 or 7.1. The LFE Send feeds the sub of a 5.1 or 7.1 track: the low thump of every body, under the speakers.");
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

juce::AudioProcessorEditor* CarrionTraits::createEditor (sk::SkProcessorBase& p)
{
    carrionPalette();
    skc::useSoftSkin();   // the soft skin (SkUI.h)
    skc::softBackTint = true;   // the window behind everything fades to old blood from halfway down
    skc::softBackColour = juce::Colour (0xff3e1219);
    return sk::ui::makeEditor<CarrionEditor> (static_cast<CarrionProcessor&> (p));
}

//==============================================================================
juce::Colour crn::ui::bodyColour (int b)
{
    switch (b)
    {
        case bWings:  return skc::text;
        case bClaws:  return bone();
        case bScales: return juce::Colour (0xffa9ab6c);   // lichen
        case bChitin: return juce::Colour (0xff9a90c8);   // a beetle's sheen
        case bBone:   return skc::text.interpolatedWith (bone(), 0.5f).darker (0.15f);
        default:      return skc::grimoireAccent().accentHi;   // flesh
    }
}

void crn::ui::drawSigil (juce::Graphics& g, int b, juce::Rectangle<float> r, juce::Colour col, float stroke)
{
    // drawn in a unit square, then fitted to r; every glyph sits inside a ring with four ticks, like a seal
    juce::Path p;
    p.addEllipse (0.04f, 0.04f, 0.92f, 0.92f);
    for (int k = 0; k < 4; ++k)
    {
        const float a = juce::MathConstants<float>::halfPi * (float) k;
        p.startNewSubPath (0.5f + std::sin (a) * 0.46f, 0.5f - std::cos (a) * 0.46f);
        p.lineTo (0.5f + std::sin (a) * 0.38f, 0.5f - std::cos (a) * 0.38f);
    }
    switch (b)
    {
        case bWings:
            for (int s = -1; s <= 1; s += 2)
            {
                const float m = (float) s;
                // the leading edge up and out, then the scalloped trailing edge back to the body
                p.startNewSubPath (0.5f, 0.46f);
                p.cubicTo (0.5f + m * 0.1f, 0.3f, 0.5f + m * 0.24f, 0.26f, 0.5f + m * 0.36f, 0.34f);
                p.quadraticTo (0.5f + m * 0.3f, 0.42f, 0.5f + m * 0.3f, 0.5f);
                p.quadraticTo (0.5f + m * 0.24f, 0.46f, 0.5f + m * 0.2f, 0.55f);
                p.quadraticTo (0.5f + m * 0.14f, 0.5f, 0.5f + m * 0.09f, 0.6f);
                p.quadraticTo (0.5f + m * 0.05f, 0.54f, 0.5f, 0.58f);
            }
            p.startNewSubPath (0.5f, 0.4f); p.lineTo (0.5f, 0.7f);
            break;
        case bClaws:
            p.startNewSubPath (0.28f, 0.3f); p.lineTo (0.72f, 0.3f);
            for (int k = 0; k < 3; ++k)
            {
                const float x = 0.34f + 0.16f * (float) k;
                p.startNewSubPath (x - 0.02f, 0.3f);
                p.quadraticTo (x + 0.1f, 0.48f, x - 0.03f, 0.76f);
            }
            break;
        case bScales:
            for (int row = 0; row < 3; ++row)
            {
                const float y = 0.33f + 0.15f * (float) row;
                const int n = row == 1 ? 2 : 3;
                for (int k = 0; k < n; ++k)
                {
                    const float x = row == 1 ? 0.41f + 0.18f * (float) k : 0.32f + 0.18f * (float) k;
                    p.addCentredArc (x, y, 0.09f, 0.09f, 0.0f, juce::MathConstants<float>::halfPi, juce::MathConstants<float>::pi * 1.5f, true);
                }
            }
            break;
        case bChitin:
            p.addEllipse (0.39f, 0.3f, 0.22f, 0.4f);
            p.startNewSubPath (0.5f, 0.38f); p.lineTo (0.5f, 0.7f);
            p.startNewSubPath (0.46f, 0.3f); p.quadraticTo (0.42f, 0.2f, 0.34f, 0.18f);
            p.startNewSubPath (0.54f, 0.3f); p.quadraticTo (0.58f, 0.2f, 0.66f, 0.18f);
            for (int k = 0; k < 3; ++k)
            {
                const float y = 0.4f + 0.11f * (float) k;
                for (int s = -1; s <= 1; s += 2)
                {
                    const float m = (float) s;
                    p.startNewSubPath (0.5f + m * 0.1f, y);
                    p.lineTo (0.5f + m * 0.2f, y - 0.05f + 0.04f * (float) k);
                    p.lineTo (0.5f + m * 0.27f, y + 0.04f + 0.03f * (float) k);
                }
            }
            break;
        case bBone:
            p.startNewSubPath (0.35f, 0.65f); p.lineTo (0.65f, 0.35f);
            p.addEllipse (0.21f, 0.6f, 0.12f, 0.12f);  p.addEllipse (0.28f, 0.67f, 0.12f, 0.12f);
            p.addEllipse (0.6f, 0.21f, 0.12f, 0.12f);  p.addEllipse (0.67f, 0.28f, 0.12f, 0.12f);
            break;
        default:   // flesh: a drop, and a drip falling from it
            p.startNewSubPath (0.5f, 0.22f);
            p.cubicTo (0.56f, 0.36f, 0.67f, 0.46f, 0.67f, 0.57f);
            p.cubicTo (0.67f, 0.68f, 0.59f, 0.74f, 0.5f, 0.74f);
            p.cubicTo (0.41f, 0.74f, 0.33f, 0.68f, 0.33f, 0.57f);
            p.cubicTo (0.33f, 0.46f, 0.44f, 0.36f, 0.5f, 0.22f);
            p.addEllipse (0.47f, 0.8f, 0.06f, 0.06f);
            break;
    }
    p.applyTransform (juce::AffineTransform::scale (r.getWidth(), r.getHeight()).translated (r.getX(), r.getY()));
    g.setColour (col);
    g.strokePath (p, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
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
        const bool on = i == sel, dim = dimmed && dimmed (i);
        g.setColour (on ? skc::brass : skc::panel);
        g.fillRoundedRectangle (r, 1.5f);
        g.setColour (on ? skc::brass : (i == hover && ! dim ? skc::dim : skc::border));
        g.drawRoundedRectangle (r, 1.5f, 1.0f);
        auto tr = r.toNearestInt().reduced (3, 0);
        if (marked && marked (i))
        {
            // a loop: a small circling arrow before the name
            const float cx = r.getX() + 9.0f, cy = r.getCentreY(), rr = 3.6f;
            juce::Path a;
            a.addCentredArc (cx, cy, rr, rr, 0.0f, 0.5f, juce::MathConstants<float>::twoPi - 0.2f, true);
            g.setColour (on ? skc::bg : bone().withAlpha (0.85f));
            g.strokePath (a, juce::PathStrokeType (1.1f));
            g.fillEllipse (cx + rr * std::sin (0.5f) - 1.3f, cy - rr * std::cos (0.5f) - 1.3f, 2.6f, 2.6f);
            tr = tr.withTrimmedLeft (11);
        }
        g.setColour (on ? skc::bg : (dim ? skc::dim.withAlpha (0.45f) : (i == hover ? skc::text : skc::dim)));
        g.setFont (skc::sans (fontSize, on));
        g.drawFittedText (list[i], tr, juce::Justification::centred, 1, 0.7f);
    }
}

void Choices::mouseDown (const juce::MouseEvent& e)
{
    const int n = names ? names().size() : 0;
    for (int i = 0; i < n; ++i)
        if (cell (i, n).contains (e.getPosition())) { if (onPick && ! (dimmed && dimmed (i))) onPick (i); break; }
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
juce::Rectangle<int> BodyPicker::cell (int i) const
{
    const int w = getWidth() / kNumBodies;
    return { i * w, 0, i == kNumBodies - 1 ? getWidth() - i * w : w, getHeight() };
}

void BodyPicker::paint (juce::Graphics& g)
{
    const int sel = model.pad().n > 0 ? model.lay().body : -1;
    for (int i = 0; i < kNumBodies; ++i)
    {
        const auto r = cell (i).toFloat().reduced (2.0f, 0.0f);
        const bool on = i == sel, over = i == hover;
        g.setColour (on ? skc::panel.interpolatedWith (skc::brass, 0.22f) : skc::panel);
        grimoire::fillBox (g, r, 3.0f);
        g.setColour (on ? skc::brass : (over ? skc::dim : skc::border));
        grimoire::drawBox (g, r, 3.0f, on ? 1.4f : 1.0f);
        const float s = juce::jmin (r.getWidth() - 8.0f, r.getHeight() - 17.0f);
        drawSigil (g, i, { r.getCentreX() - s * 0.5f, r.getY() + 3.0f, s, s },
                   on ? bodyColour (i) : bodyColour (i).withAlpha (over ? 0.8f : 0.5f), on ? 1.4f : 1.1f);
        g.setColour (on ? skc::text : (over ? skc::text : skc::dim));
        g.setFont (skc::sans (10.5f, on));
        g.drawFittedText (bodyInfo (i).name, r.toNearestInt().withTrimmedTop (juce::roundToInt (s) + 3).reduced (2, 0), juce::Justification::centred, 1, 0.7f);
    }
}

void BodyPicker::mouseDown (const juce::MouseEvent& e)
{
    for (int i = 0; i < kNumBodies; ++i)
        if (cell (i).contains (e.getPosition())) { if (onPick) onPick (i); break; }
    repaint();
}

void BodyPicker::mouseMove (const juce::MouseEvent& e)
{
    int h = -1;
    for (int i = 0; i < kNumBodies; ++i) if (cell (i).contains (e.getPosition())) h = i;
    if (h != hover) { hover = h; repaint(); }
}

//==============================================================================
void Pick::paint (juce::Graphics& g)
{
    // stacked (taller than 24): the label on its own line and the box under it; else the label left and the box right
    const bool stacked = getHeight() > 24, on = ! enabled || enabled();
    g.setFont (skc::sans (11.5f));
    g.setColour (skc::dim.withMultipliedAlpha (on ? 1.0f : 0.6f));
    const int lw = stacked ? getWidth() : (int) std::ceil (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), label)) + 8;
    g.drawText (label, 0, 0, lw, stacked ? 14 : getHeight(), juce::Justification::centredLeft, false);
    const auto box = (stacked ? getLocalBounds().withTrimmedTop (15) : getLocalBounds().withTrimmedLeft (lw)).toFloat().reduced (0.5f);
    const bool over = on && isMouseOver();
    g.setColour (skc::panel.withMultipliedAlpha (on ? 1.0f : 0.6f));
    grimoire::fillBox (g, box, 3.0f);
    g.setColour (over ? skc::brass : skc::border);
    grimoire::drawBox (g, box, 3.0f, 1.0f);
    if (on)
    {
        juce::Path tri;
        const float tx = box.getRight() - 9.0f, ty = box.getCentreY();
        tri.addTriangle (tx - 4.0f, ty - 2.0f, tx + 4.0f, ty - 2.0f, tx, ty + 3.0f);
        g.setColour (skc::brass);
        g.fillPath (tri);
    }
    g.setColour (on ? skc::text : skc::dim.withAlpha (0.6f));
    g.setFont (skc::sans (11.0f));
    g.drawFittedText (text ? text() : juce::String(), box.toNearestInt().reduced (6, 0).withTrimmedRight (12), juce::Justification::centredLeft, 1, 0.75f);
}

void Pick::mouseUp (const juce::MouseEvent& e)
{
    if (getLocalBounds().contains (e.getPosition()) && onClick && (! enabled || enabled())) onClick (this);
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
void crn::ui::Body::resized()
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
    setTooltip ("Press to play this pad and edit it (hold it for a loop: it sounds until you let go). MIDI note " + juce::String (36 + i) + " (" + noteName (36 + i) + ") plays it too.");
}

void PadCell::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    const bool on = model.sel == i, hover = isMouseOver();
    float gl = 0.0f;
    if (model.flashPad == i) gl = (float) juce::jlimit (0.0, 1.0, (model.flashUntil - juce::Time::getMillisecondCounterHiRes()) / 260.0);
    if (model.haveView && ((model.view.held >> i) & 1u)) gl = juce::jmax (gl, 0.35f);   // a loop held down
    const auto face = skc::panel.darker (0.15f).interpolatedWith (bone(), gl * 0.8f);
    g.setColour (hover && gl < 0.05f ? face.brighter (0.08f) : face);
    grimoire::fillBox (g, r, 5.0f);
    if (on)
    {
        g.setColour (bone().withAlpha (0.10f));
        grimoire::fillBox (g, r, 5.0f);
    }
    g.setColour (on ? bone() : (hover ? bone().withAlpha (0.6f) : skc::border));
    grimoire::drawBox (g, r, 5.0f, on ? 1.6f : 1.0f);
    const auto& P = model.bank.pads[i];
    const bool lit = gl > 0.5f;
    if (P.n > 0)
        drawSigil (g, P.L[0].body, { 5.0f, 4.0f, 13.0f, 13.0f }, lit ? skc::bg : bodyColour (P.L[0].body).withAlpha (on ? 1.0f : 0.7f), 1.0f);
    g.setColour (lit ? skc::bg : (on ? bone() : skc::dim));
    g.setFont (skc::sans (9.5f));
    g.drawText (noteName (36 + i), getLocalBounds().reduced (6, 3), juce::Justification::topRight, false);
    g.setColour (lit ? skc::bg : (on ? skc::text : skc::text.withAlpha (0.85f)));
    g.setFont (disp (12.5f));
    g.drawFittedText (juce::String::fromUTF8 (P.name), getLocalBounds().reduced (6, 3).withTrimmedTop (11), juce::Justification::bottomLeft, 2, 0.8f);
}

void PadCell::mouseDown (const juce::MouseEvent&)
{
    model.proc.postEvent (Dsp::evPlay, (float) i, 0.9f);
    if (model.sel != i) { model.sel = i; model.layer = 0; if (model.show) model.show(); }
}

void PadCell::mouseUp (const juce::MouseEvent&)
{
    model.proc.postEvent (Dsp::evRelease, (float) i);
}

//==============================================================================
LayerTab::LayerTab (Model& m, int index) : model (m), l (index)
{
    setTooltip ("A layer of the chosen pad: click to edit it (the cards follow). The small switch turns it on or off without losing its settings. An empty slot adds a layer.");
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
    const auto& B = bodyInfo (L.body);
    const bool on = model.layer == l, quiet = ! L.on;
    g.setColour (on ? skc::panel.interpolatedWith (skc::brass, 0.16f) : skc::panel.darker (0.15f));
    grimoire::fillBox (g, r, 5.0f);
    g.setColour (on ? skc::brass : (hover ? skc::dim : skc::border));
    grimoire::drawBox (g, r, 5.0f, on ? 1.5f : 1.0f);
    drawSigil (g, L.body, { r.getRight() - 19.0f, r.getY() + 4.0f, 15.0f, 15.0f }, bodyColour (L.body).withAlpha (quiet ? 0.35f : 0.95f), 1.0f);
    g.setColour ((on ? skc::text : skc::text.withAlpha (0.85f)).withMultipliedAlpha (quiet ? 0.45f : 1.0f));
    g.setFont (disp (13.0f));
    g.drawFittedText (juce::String (l + 1) + "  " + B.name, 7, 5, getWidth() - 28, 17, juce::Justification::centredLeft, 1, 0.75f);
    g.setColour (skc::dim.withMultipliedAlpha (quiet ? 0.6f : 1.0f));
    g.setFont (ital (11.5f));
    g.drawFittedText (B.actions[juce::jlimit (0, B.nActions - 1, L.action)], 7, getHeight() - 20, getWidth() - 28, 16, juce::Justification::centredLeft, 1, 0.75f);
    // the on switch
    const auto ob = onBox().toFloat();
    g.setColour (L.on ? skc::brass : skc::bg.withAlpha (0.5f));
    g.fillRoundedRectangle (ob, 2.0f);
    g.setColour (L.on ? skc::brass : skc::border);
    g.drawRoundedRectangle (ob, 2.0f, 1.0f);
    g.setColour (L.on ? skc::bg : skc::dim);
    g.fillEllipse (ob.getCentreX() - 2.5f, ob.getCentreY() - 2.5f, 5.0f, 5.0f);
}

void LayerTab::mouseUp (const juce::MouseEvent& e)
{
    if (! getLocalBounds().contains (e.getPosition())) return;
    auto& P = model.pad();
    if (l < P.n && onBox().expanded (3).contains (e.getPosition())) { P.L[l].on = ! P.L[l].on; model.commit (true); }
    else if (l >= P.n) { Dsp::setLayers (P, l + 1); model.layer = l; model.commit (true); }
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
    const juce::Point<float> c (kCx, kCy);

    // hairlines between the three parts of the plate
    g.setColour (skc::border.withAlpha (0.6f));
    g.fillRect (330.0f, 14.0f, 1.0f, 186.0f);
    g.fillRect (541.0f, 14.0f, 1.0f, 186.0f);

    // ---- around you: a dim pool of light, the ring, the speakers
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

    // the chosen layer: a line out to where it is (near the middle when it is close), its movement as a dashed path,
    // and a handle on the ring to drag
    const auto& P = model.pad();
    if (P.n > 0)
    {
        const auto& L = model.lay();
        const auto col = bodyColour (L.body);
        const auto where = at (L.az, kR * (0.3f + 0.62f * juce::jlimit (0.0f, 1.0f, L.dist)));
        g.setColour (col.withAlpha (0.3f));
        g.drawLine (juce::Line<float> (c, at (L.az, kR)), 1.0f);
        g.setColour (col.withAlpha (0.55f));
        g.drawEllipse (juce::Rectangle<float> (9.0f, 9.0f).withCentre (where), 1.2f);
        if (L.move > 0)
        {
            juce::Path mv, dashed;
            const float a = juce::degreesToRadians (L.az);
            switch (L.move)
            {
                case 1: mv.startNewSubPath (c.x - kR * 0.9f, c.y - kR * 0.55f); mv.lineTo (c.x + kR * 0.9f, c.y - kR * 0.55f); break;   // fly-by left to right
                case 2: mv.startNewSubPath (c.x + kR * 0.9f, c.y - kR * 0.55f); mv.lineTo (c.x - kR * 0.9f, c.y - kR * 0.55f); break;
                case 3: mv.startNewSubPath (c.x + kR * 0.3f, c.y - kR * 0.9f); mv.lineTo (c.x + kR * 0.3f, c.y + kR * 0.9f); break;      // front to back
                case 4: mv.startNewSubPath (c.x + kR * 0.3f, c.y + kR * 0.9f); mv.lineTo (c.x + kR * 0.3f, c.y - kR * 0.9f); break;
                case 5: mv.startNewSubPath (c.x, c.y - kR * 0.9f); mv.quadraticTo (c.x + kR * 0.35f, c.y, c.x, c.y + kR * 0.9f); break;  // overhead
                default:
                {
                    const float d = L.move == 6 ? 1.0f : -1.0f;   // orbit, orbit reverse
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
        g.setColour (col);
        g.fillPath (d);
    }

    for (int k = 0; k < 8; ++k)
    {
        if (kSpk[fmt][k] < -900.0f) continue;
        const auto p = at (kSpk[fmt][k], kR + 2.0f);
        const float lv = model.haveView ? juce::jlimit (0.0f, 1.0f, std::sqrt (v.peak[k])) : 0.0f;
        const auto sq = juce::Rectangle<float> (9.0f, 9.0f).withCentre (p);
        if (lv > 0.05f) glow (g, p, 8.0f + 10.0f * lv, skc::brass, 0.6f * lv);
        g.setColour (skc::bg.interpolatedWith (skc::brass, lv));
        g.fillRect (sq);
        g.setColour (lv > 0.02f ? skc::brass : skc::dim.withAlpha (0.8f));
        g.drawRect (sq, 1.0f);
        const auto lp = at (kSpk[fmt][k], kR + 15.0f);
        g.setColour (skc::dim);
        g.setFont (skc::sans (9.0f, true));
        g.drawText (kSpkName[k], juce::Rectangle<float> (30.0f, 12.0f).withCentre (lp), juce::Justification::centred, false);
    }

    // every sounding layer, in its body's colour: near the middle when close, out at the ring when far
    if (model.haveView)
        for (int i = 0; i < juce::jmin (v.nv, kMaxActive); ++i)
        {
            const float lv = juce::jlimit (0.0f, 1.0f, v.vlvl[i]);
            const float dd = juce::jlimit (0.0f, 1.0f, v.vdist[i]);
            const auto p = at (v.vaz[i], kR * (0.3f + 0.62f * dd));
            const float s = 4.0f + 7.0f * lv;
            glow (g, p, s * 1.8f, bodyColour (v.vbody[i]), 0.35f * lv);
            g.setColour (bodyColour (v.vbody[i]).withAlpha (0.4f + 0.6f * lv));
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
            const float lfe = model.haveView ? juce::jlimit (0.0f, 1.0f, std::sqrt (v.peak[3])) : 0.0f;
            const juce::Rectangle<float> b (c.x - 13.0f, c.y + 14.0f, 26.0f, 11.0f);
            g.setColour (skc::bg.interpolatedWith (bone(), lfe));
            g.fillRoundedRectangle (b, 2.0f);
            g.setColour (lfe > 0.02f ? bone() : skc::dim.withAlpha (0.8f));
            g.drawRoundedRectangle (b, 2.0f, 1.0f);
            g.setColour (lfe > 0.5f ? skc::bg : skc::dim);
            g.setFont (skc::sans (7.5f, true));
            g.drawText ("LFE", b, juce::Justification::centred, false);
        }
    }

    // what the ring shows, in words
    g.setColour (skc::dim);
    g.setFont (ital (12.0f));
    const int nv = model.haveView ? v.nv : 0;
    g.drawText (juce::String (nv) + (nv == 1 ? " layer sounding" : " layers sounding"), 434, 9, 100, 16, juce::Justification::centredRight, false);
    g.drawText (juce::String (kFmtName[fmt]) + ", following the track", 338, 188, 196, 16, juce::Justification::centred, false);

    // the chosen pad: its note, and how many layers it has (between - and +)
    g.setColour (skc::dim);
    g.setFont (skc::sans (10.5f));
    g.drawText ("MIDI " + juce::String (36 + model.sel) + ", " + noteName (36 + model.sel), 734, 10, 78, 18, juce::Justification::centredRight, false);
    g.setColour (skc::text);
    g.setFont (skc::sans (11.0f));
    g.drawText (juce::String (P.n) + (P.n == 1 ? " layer" : " layers"), 630, 38, 58, 24, juce::Justification::centred, false);
    g.setColour (skc::dim);
    g.setFont (ital (11.5f));
    g.drawText ("MIDI notes 36 to 51 play the pads; a held note holds a loop", 546, 184, 298, 18, juce::Justification::centredLeft, false);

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
FilesChip::FilesChip()
{
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    setTooltip ("Drag this onto a track in your DAW: every file of the newest export goes at once. Right-click to save copies in a folder of your own or to show the files.");
}

void FilesChip::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    const auto list = files ? files() : juce::StringArray();
    const bool ready = ! list.isEmpty();
    const bool hot = dragging || (ready && isMouseOver());
    g.setColour (hot ? skc::panel.interpolatedWith (skc::brass, 0.18f) : skc::panel.darker (0.15f));
    grimoire::fillBox (g, r, 4.0f);
    g.setColour (ready ? (hot ? skc::brass : bone()) : skc::border);
    grimoire::drawBox (g, r, 4.0f, 1.0f);
    // a rolled scroll
    const float sx = r.getX() + 8.0f, sy = r.getCentreY() - 8.0f;
    g.setColour (bone().withAlpha (ready ? 0.9f : 0.35f));
    g.fillRect (sx + 3.0f, sy + 2.0f, 10.0f, 12.0f);
    g.setColour (ready ? skc::brass : skc::border);
    g.fillRect (sx, sy, 3.0f, 16.0f); g.fillRect (sx + 13.0f, sy, 3.0f, 16.0f);
    const auto t = ready ? "Drag out: " + juce::String (list.size()) + (list.size() == 1 ? " file" : " files")
                         : (status ? status() : juce::String ("Nothing exported yet"));
    g.setColour (ready ? skc::text : skc::dim);
    g.setFont (skc::sans (10.5f));
    g.drawFittedText (t, getLocalBounds().withTrimmedLeft (28).reduced (2, 0), juce::Justification::centredLeft, 2, 0.8f);
}

void FilesChip::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) showMenu();
}

void FilesChip::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.mods.isPopupMenu() || e.getDistanceFromDragStart() < 5 || ! files) return;
    juce::StringArray list;
    for (const auto& f : files()) if (juce::File (f).existsAsFile()) list.add (f);
    if (list.isEmpty()) return;
    dragging = true;
    repaint();
    if (onDragged) onDragged();
    juce::DragAndDropContainer::performExternalDragDropOfFiles (list, false, this,
        [safe = juce::Component::SafePointer<FilesChip> (this)] { if (safe != nullptr) { safe->dragging = false; safe->repaint(); } });
}

void FilesChip::showMenu()
{
    const auto list = files ? files() : juce::StringArray();
    juce::PopupMenu m;
    m.addItem (1, "Save copies in a folder...", ! list.isEmpty());
    m.addItem (2, "Show the files", ! list.isEmpty());
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe = juce::Component::SafePointer<FilesChip> (this), list] (int r)
    {
        if (safe == nullptr || r == 0 || list.isEmpty()) return;
        if (r == 2) { juce::File (list[0]).revealToUser(); return; }
        if (safe->onDragged) safe->onDragged();
        safe->chooser = std::make_unique<juce::FileChooser> ("Choose a folder for the export", juce::File::getSpecialLocation (juce::File::userDesktopDirectory));
        safe->chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [list] (const juce::FileChooser& fc)
        {
            const auto dir = fc.getResult();
            if (! dir.isDirectory()) return;
            for (const auto& f : list) { const juce::File src (f); src.copyFileTo (dir.getNonexistentChildFile (src.getFileNameWithoutExtension(), ".wav", false)); }
        });
    });
}

//==============================================================================
CarrionEditor::CarrionEditor (CarrionProcessor& p)
    : Editor (p, { "Carr", "ion", "wings, claws, scales and bone",
                   "CARRION", "CREATURE FOLEY FROM PHYSICAL MODELS", { "PAD AND LAYER", "MASTER AND EXPORT" }, sk::ui::Emblem::claw, 3, "BOOK I", 1, 6 }),
      typed (p), model (p), board (model)
{
    model.commit = [this] (bool s) { commit (s); };
    model.show = [this] { showPad(); };

    buildPlate();
    buildLayerPage();
    buildMasterPage();
    enableLightMode();   // the light mode key (SkLight.h)
    finish();
    // card effects: on at Calm unless its own ON / OFF switch in the gear says OFF; a card shows them only while the pointer is on it
    // (or one of its controls is turned), then they fade
    sk::fx::useOwnSwitch ("carrion");
    cardFxWakeOnPointer();
    enableCardFx (true);

    // the page tabs say what is on them (and the hover help names them)
    for (auto* k : getChildren())
        if (auto* tb = dynamic_cast<sk::ui::TextButton*> (k))
        {
            if (tb->getButtonText() == "PAD AND LAYER") tb->setTooltip ("Page 1: the chosen layer of the chosen pad, from what makes the sound to the creature to where and when it plays.");
            if (tb->getButtonText() == "MASTER AND EXPORT") tb->setTooltip ("Page 2: the master section every pad goes through (Hall, Heft, Colour, Finish) and Export.");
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

CarrionEditor::~CarrionEditor()
{
    renderer.stop();
}

void CarrionEditor::buildPlate()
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
    auto* play = plate (std::make_unique<HoldButton> ("Play"), { 546, 38, 52, 24 });
    play->setTooltip ("Plays the chosen pad while you hold it (a loop sounds until you let go). Its MIDI note does the same.");
    play->onPress = [this] { typed.postEvent (Dsp::evPlay, (float) model.sel, 0.9f); };
    play->onRelease = [this] { typed.postEvent (Dsp::evRelease, (float) model.sel); };
    button ("-", { 602, 38, 26, 24 }, "Removes the last layer of this pad.", [this] (juce::Button*)
    {
        auto& P = model.pad();
        if (P.n > 1) { Dsp::setLayers (P, P.n - 1); model.layer = juce::jmin (model.layer, P.n - 1); commit (true); showPad(); }
    });
    button ("+", { 690, 38, 26, 24 }, "Adds a layer to this pad (up to four), a body at its defaults.", [this] (juce::Button*)
    {
        auto& P = model.pad();
        if (P.n < kLayers) { model.layer = P.n; Dsp::setLayers (P, P.n + 1); commit (true); showPad(); }
    });
    button ("Copy to", { 720, 38, 61, 24 }, "Copies this pad, every layer of it, onto another pad, as a copy with its own name.", [this] (juce::Button* b) { copyMenu (b); });
    button ("Restore", { 785, 38, 59, 24 }, "Puts back this pad's factory sound (Undo takes it back).", [this] (juce::Button*)
    {
        model.pad() = factoryBank().pads[model.sel];
        model.layer = juce::jmin (model.layer, juce::jmax (0, model.pad().n - 1));
        commit (true); showPad();
    });
    for (int l = 0; l < kLayers; ++l)
        plate (std::make_unique<LayerTab> (model, l), { 546 + l * 75, 70, 71, 46 });
    button ("Silence all", { 546, 124, 146, 24 }, "Stops every sound at once, loops, tails and all.", [this] (juce::Button*) { typed.postEvent (Dsp::evPanic); });
    button ("Bank", { 698, 124, 146, 24 }, "Saves all sixteen pads as a bank file (.carrion), loads one, or puts back the factory pads. The master section stays as it is.", [this] (juce::Button* b) { bankMenu (b); });
    plate (std::make_unique<sk::ui::Row> (proc, pVelocity, "Velocity"), { 546, 156, 298, 22 });
}

void CarrionEditor::buildLayerPage()
{
    auto art = [this] (int which)
    {
        return std::function<void (juce::Graphics&, juce::Rectangle<float>)> ([this, which] (juce::Graphics& g, juce::Rectangle<float> box) { drawArt (which, g, box); });
    };
    auto put = [this] (int page, std::unique_ptr<crn::ui::Body> b)
    {
        auto* raw = custom (page, std::move (b), 150);
        raw->setBounds (raw->getX(), 78, raw->getWidth(), 158);
        return raw;
    };
    auto pct = [] (double x) { return juce::String (juce::roundToInt (x)) + " %"; };

    // I. THE BODY: what makes the sound (the physical model), what it is or walks on, and what it does
    wideCard (0, "THE BODY", "what makes the sound", art (0), 3);
    {
        auto b = std::make_unique<crn::ui::Body> (1);
        auto* bp = b->add (std::make_unique<BodyPicker> (model), 0, 42, 46);
        bp->onPick = [this] (int t) { if (model.lay().body != t) { edit (Dsp::fBody, t, true); showPad(); } };
        auto* kd = b->add (std::make_unique<Choices>(), 0, 22, 26);
        kd->names = [this] { juce::StringArray s; const auto& B = bodyInfo (model.lay().body); for (int k = 0; k < B.nKinds; ++k) s.add (B.kinds[k]); return s; };
        kd->current = [this] { return model.lay().kind; };
        kd->onPick = [this] (int k) { if (model.lay().kind != k) { edit (Dsp::fKind, k, true); showPad(); } };
        kd->setTooltip ("Wings and bone: the kind of creature or bone. Claws, scales and chitin: the surface they work on, whose resonances answer them.");
        auto* ac = b->add (std::make_unique<Choices>(), 0, 22, 28);
        ac->names = [this] { juce::StringArray s; const auto& B = bodyInfo (model.lay().body); for (int a = 0; a < B.nActions; ++a) s.add (B.actions[a]); return s; };
        ac->current = [this] { return model.lay().action; };
        ac->marked = [this] (int a) { return isLoop (model.lay().body, a); };
        ac->onPick = [this] (int a) { if (model.lay().action != a) { edit (Dsp::fAction, a, true); showPad(); } };
        ac->setTooltip ("What the body does. The actions with a circling arrow are loops: they sound while the pad is held and stop (or do their release) when you let go.");
        auto rel = std::make_unique<Pick> ("Release");
        rel->text = [this]
        {
            const auto& L = model.lay();
            if (! L.loop()) return juce::String ("only for a loop");
            return L.rel >= 0 ? juce::String (bodyInfo (L.body).actions[L.rel]) : juce::String ("Stop");
        };
        rel->enabled = [this] { return model.lay().loop(); };
        rel->onClick = [this] (juce::Component* c) { releaseMenu (c); };
        rel->setTooltip ("What a loop does when you let go of its pad: a hover can land, or it just stops. Only for a loop.");
        auto on = std::make_unique<Toggle> ("Layer on");
        on->isOn = [this] { return model.pad().n > 0 && model.lay().on; };
        on->onToggle = [this] { edit (Dsp::fOn, model.lay().on ? 0.0 : 1.0, true); };
        on->setTooltip ("Switches this layer off without losing its settings (the small switch on its tab does the same).");
        b->add (std::make_unique<Pair> (std::move (rel), std::move (on), 0.62f), 0, 24, 28);
        put (0, std::move (b));
    }

    // II. THE CREATURE: how big, how hard it works, how heavy, how wet, and how each play differs
    wideCard (0, "THE CREATURE", "how it moves", art (1), 1);
    {
        auto b = std::make_unique<crn::ui::Body> (1);
        struct Spec { int field; double def; const char* label; const char* help; };
        static const Spec cs[5] =
        {
            { Dsp::fSize,   60, "Size",      "How big the creature is: bigger wings beat slower and lower, bigger claws and bones ring lower and heavier." },
            { Dsp::fEffort, 60, "Effort",    "How hard it works: a lazy stroke or a desperate one, a slow creep or a dash. Faster and harder is brighter and louder." },
            { Dsp::fWeight, 50, "Weight",    "How heavy the body is against the ground or the air: more weight, more low thump." },
            { Dsp::fWet,    0,  "Wetness",   "How wet it is: dry scales and chitin at 0, slime, blood and bubbles toward 100." },
            { Dsp::fVary,   30, "Variation", "How much each play differs from the last: timing, force, pitch and the surface's grain move a little." },
        };
        for (const auto& s : cs)
        {
            auto* f = b->add (std::make_unique<ValRow> (0.0, 100.0, s.def, 1.0), 0, 28, 31);
            f->set (s.label, s.def, s.help);
            f->format = pct;
            const int field = s.field;
            f->onChange = [this, field] (double x, bool step) { edit (field, x / 100.0, step); };
            creature.push_back (f);
        }
        put (0, std::move (b));
    }

    // III. THE PLACE: how loud and how high in the pad, when it starts, and where it is and how it moves around you
    wideCard (0, "THE PLACE", "where and when it plays", art (2), 2);
    {
        auto b = std::make_unique<crn::ui::Body> (2);
        struct Spec { int field; double lo, hi, def, step; const char* label; const char* help; int col; };
        static const Spec ps[5] =
        {
            { Dsp::fLevel, 0, 150, 80, 1,      "Level",     "How loud this layer is in the pad.", 0 },
            { Dsp::fPitch, -12, 12, 0, 0.1,    "Pitch",     "Moves the layer up or down, in semitones (the body sounds smaller or bigger).", 0 },
            { Dsp::fDelay, 0, 2000, 0, 1,      "Delay",     "How long after the pad is played this layer starts: 0 to 2000 ms.", 0 },
            { Dsp::fDist,  0, 100, 20, 1,      "Distance",  "How far away it is: far is quieter, darker, later and more in the Hall.", 1 },
            { Dsp::fAz,    -180, 180, 0, 1,    "Direction", "Where the layer sits around you: 0 is straight ahead, 90 is to your right. A movement starts from here. You can also drag it on the ring on the plate.", 1 },
        };
        for (const auto& s : ps)
        {
            auto* f = b->add (std::make_unique<ValRow> (s.lo, s.hi, s.def, s.step), s.col, 28, 32);
            f->set (s.label, s.def, s.help);
            const int field = s.field;
            const bool percent = field == Dsp::fLevel || field == Dsp::fDist;
            f->onChange = [this, field, percent] (double x, bool step) { edit (field, percent ? x / 100.0 : x, step); if (field == Dsp::fAz || field == Dsp::fDist) board.repaint(); };
            place.push_back (f);
        }
        place[0]->format = pct; place[3]->format = pct;
        place[1]->format = [] (double x) { return (x > 0.04 ? "+" : "") + juce::String (x, 1) + " st"; };
        place[2]->format = [] (double x) { return juce::String (juce::roundToInt (x)) + " ms"; };
        place[4]->format = [] (double x) { return juce::String (juce::roundToInt (x)) + deg; };
        auto* mv = b->add (std::make_unique<Pick> ("Movement"), 1, 32, 34);
        mv->text = [this] { return juce::String (kMoves[juce::jlimit (0, kNumMoves - 1, model.lay().move)]); };
        mv->onClick = [this] (juce::Component* c) { moveMenu (c); };
        mv->setTooltip ("How the layer moves around you while it sounds: a fly-by passes with the pitch drop of its speed, an orbit circles you.");
        put (0, std::move (b));
    }
}

void CarrionEditor::buildMasterPage()
{
    auto art = [this] (int which)
    {
        return std::function<void (juce::Graphics&, juce::Rectangle<float>)> ([this, which] (juce::Graphics& g, juce::Rectangle<float> box) { drawArt (which, g, box); });
    };
    auto put = [this] (std::unique_ptr<crn::ui::Body> b)
    {
        auto* raw = custom (1, std::move (b), 150);
        raw->setBounds (raw->getX(), 78, raw->getWidth(), 158);
        return raw;
    };
    auto row = [this] (crn::ui::Body& b, int prm, const juce::String& label, int col)
    {
        auto* r = b.add (std::make_unique<sk::ui::Row> (proc, prm, label), col, 28, 30);
        r->setStacked (true);
        return r;
    };
    auto dialOf = [this] (crn::ui::Body& b, int prm, const juce::String& label, int col)
    {
        return b.add (std::make_unique<sk::ui::Knob> (proc, prm, label), col, 72, 76);
    };

    // The master section, in the order the sound goes through it: the Hall, then tone, drive and low cut, then width
    // and volume into the limiter.
    // I. THE HALL
    wideCard (1, "THE HALL", "what it echoes in", art (3), 1);
    {
        auto b = std::make_unique<crn::ui::Body> (1);
        dialOf (*b, pHall, "Hall", 0);
        row (*b, pHallSize, "Hall Size", 0);
        auto note = std::make_unique<sk::ui::Note> ("Far layers send more.");
        const int nh = note->heightFor (124);
        b->add (std::move (note), 0, nh, nh);
        put (std::move (b));
    }

    // II. THE HEFT (0.6.0): the body under the sound, then (just before the Finish) Smash and Punch, as in Forged
    wideCard (1, "THE HEFT", "weight, density and punch", art (7), 1);
    {
        auto b = std::make_unique<crn::ui::Body> (1);
        dialOf (*b, pHeft, "Heft", 0);
        row (*b, pSmash, "Smash", 0);
        row (*b, pPunch, "Punch", 0);
        put (std::move (b));
    }

    // III. THE COLOUR: the tone's tilt, the drive, then the low cut
    wideCard (1, "THE COLOUR", "tone, drive and low cut", art (4), 1);
    {
        auto b = std::make_unique<crn::ui::Body> (1);
        row (*b, pTone, "Tone", 0);
        dialOf (*b, pDrive, "Drive", 0);
        row (*b, pCut, "Low Cut", 0);
        put (std::move (b));
    }

    // IV. THE FINISH: width, then the volume into the true-peak limiter
    wideCard (1, "THE FINISH", "width, level and the limiter", art (5), 1);
    {
        auto b = std::make_unique<crn::ui::Body> (1);
        row (*b, pWidth, "Width", 0);
        dialOf (*b, pVolume, "Volume", 0);
        auto note = std::make_unique<sk::ui::Note> ("Peaks stay under -1 dBTP.");
        const int nh = note->heightFor (124);
        b->add (std::move (note), 0, nh, nh);
        put (std::move (b));
    }

    // V. THE EXPORT: the chosen pad to files, through everything above
    wideCard (1, "THE EXPORT", "the pad to files", art (6), 2);
    {
        auto b = std::make_unique<crn::ui::Body> (2);
        auto* md = b->add (std::make_unique<Choices>(), 0, 22, 28);
        md->names = [] { juce::StringArray s; for (auto* m : kExportModes) s.add (m); return s; };
        md->current = [this] { return exportMode; };
        md->dimmed = [this] (int m) { return m == 1 && ! model.pad().hasLoop(); };
        md->onPick = [this] (int m) { exportMode = m; showPad(); };
        md->setTooltip (juce::String (kExportHelp[0]) + "\n" + kExportHelp[1] + "\n" + kExportHelp[2] + "\n" + kExportHelp[3]);
        exCount = b->add (std::make_unique<ValRow> (1.0, 16.0, 4.0, 1.0), 0, 28, 32);
        exCount->set ("Files", 4.0, "How many variations (or loops) to render, 1 to 16. A Size or Effort ladder is always five files.");
        exCount->onChange = [this] (double, bool) { repaint (20, 330, 860, 56); };
        exLoop = b->add (std::make_unique<ValRow> (2.0, 12.0, 4.0, 0.5), 0, 28, 32);
        exLoop->format = [] (double x) { return juce::String (x, 1) + " s"; };
        exLoop->set ("Loop length", 4.0, "About how long each loop is. A hovering wing is cut to a whole number of strokes, so it comes out near this.");
        auto* go = b->add (std::make_unique<sk::ui::TextButton> ("Export the pad"), 1, 24, 30);
        go->setTooltip ("Renders the chosen pad in the background, in stereo at the session's rate, through the master section as it is set now. Files go to the Carrion export folder; the newest are kept, and every export you drag out stays.");
        go->onClick = [this] { startExport(); };
        chip = b->add (std::make_unique<FilesChip>(), 1, 40, 46);
        chip->files = [o = out] { std::lock_guard<std::mutex> g (o->m); return o->files; };
        chip->status = [this]
        {
            if (renderer.busy()) return "Exporting " + juce::String (juce::jmin (out->done.load() + 1, juce::jmax (1, out->total.load()))) + " of " + juce::String (out->total.load()) + "...";
            { std::lock_guard<std::mutex> g (out->m); if (out->note.isNotEmpty()) return out->note; }
            return juce::String ("Export, then drag the files from here");
        };
        chip->onDragged = [o = out]
        {
            std::lock_guard<std::mutex> g (o->m);
            if (! o->files.isEmpty()) juce::File (o->files[0]).getParentDirectory().getChildFile (".kept").create();
        };
        auto note = std::make_unique<sk::ui::Note> ("Stereo WAV files at the session's rate, named after the pad.");
        const int nh = note->heightFor (180);
        b->add (std::move (note), 1, nh, nh);
        put (std::move (b));
    }
}

//==============================================================================
void CarrionEditor::edit (int field, double value, bool newStep)
{
    Dsp::setField (model.pad(), model.layer * Dsp::kFields + field, (float) value);
    commit (newStep);
}

void CarrionEditor::commit (bool newStep)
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

void CarrionEditor::repaintPlate()
{
    board.repaint();
    repaint (20, 330, 860, 56);   // the card pictures
}

void CarrionEditor::showPad()
{
    auto& P = model.pad();
    model.layer = juce::jlimit (0, juce::jmax (0, P.n - 1), model.layer);
    const auto& L = model.lay();
    if (nameLabel != nullptr && ! nameLabel->isBeingEdited()) nameLabel->setText (juce::String::fromUTF8 (P.name), juce::dontSendNotification);
    if (creature.size() == 5)
    {
        const double cv[5] = { L.size * 100.0, L.effort * 100.0, L.weight * 100.0, L.wet * 100.0, L.vary * 100.0 };
        const juce::String cl[5] = { "Size", effortLabel (L.body), "Weight", "Wetness", "Variation" };
        for (int i = 0; i < 5; ++i) creature[(size_t) i]->set (cl[i], cv[i], creature[(size_t) i]->getTooltip());
    }
    if (place.size() == 5)
    {
        const double pv[5] = { L.lvl * 100.0, L.pitch, L.dly, L.dist * 100.0, L.az };
        const juce::String pl[5] = { "Level", "Pitch", "Delay", "Distance", "Direction" };
        for (int i = 0; i < 5; ++i) place[(size_t) i]->set (pl[i], pv[i], place[(size_t) i]->getTooltip());
    }
    if (exLoop != nullptr) exLoop->setEnabled (exportMode == 1);
    if (exCount != nullptr) exCount->setEnabled (exportMode < 2);
    repaint();
}

//==============================================================================
std::vector<float> CarrionEditor::paramSnapshot() const
{
    std::vector<float> v ((size_t) typed.numParams() + 3);
    for (int i = 0; i < (int) v.size(); ++i) v[(size_t) i] = typed.getParam (i);
    return v;
}

// the master section's own step (the kit's parameter snapshots), as the kit's Undo does it
void CarrionEditor::kitStep (bool back)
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

void CarrionEditor::undoStep (bool back)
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

bool CarrionEditor::keyPressed (const juce::KeyPress& k)
{
    const auto m = k.getModifiers();
    const int code = k.getKeyCode();
    if (m.isCommandDown() && (code == 'Z' || code == 'z')) { undoStep (! m.isShiftDown()); return true; }
    if (m.isCommandDown() && (code == 'Y' || code == 'y')) { undoStep (false); return true; }
    return false;
}

//==============================================================================
void CarrionEditor::tick()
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

    // the pads light with each hit and while a loop is held
    static unsigned lastHeld = 0;
    if (model.view.held != lastHeld || model.flashUntil > juce::Time::getMillisecondCounterHiRes() - 40.0)
    {
        lastHeld = model.view.held;
        board.repaint (0, 0, 330, 212);
    }

    // the card pictures follow the pads, the meters and the export
    const auto& v = model.view.v;
    juce::int64 sig = (juce::int64) model.seenRev * 131 + model.sel * 17 + model.layer * 5 + (renderer.busy() ? 1 : 0)
                    + (juce::int64) juce::roundToInt (v.gr * 60.0f) * 1009 + (juce::int64) exportMode * 7 + (juce::int64) v.fmt * 100003
                    + (juce::int64) out->done.load() * 53;
    {
        std::lock_guard<std::mutex> g (out->m);
        sig += out->files.size() * 37;
    }
    if (sig != lastArtSig || renderer.busy())
    {
        lastArtSig = sig;
        repaint (20, 330, 860, 56);
        if (chip != nullptr) chip->repaint();
    }
}

void CarrionEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    auto& P = model.pad();
    juce::String nm = juce::String::fromUTF8 (P.name);
    if (nm.length() > 18) nm = nm.substring (0, 17).trimEnd() + "...";
    labels.add ("PAD");   values.add (nm);
    labels.add ("LAYER"); values.add (juce::String (model.layer + 1) + " of " + juce::String (P.n) + ", " + bodyInfo (model.lay().body).name);
    labels.add ("SOUNDING"); values.add (juce::String (model.haveView ? model.view.v.nv : 0));
    const float gr = model.view.v.gr;
    rightLabel = "LIMITER";
    rightValue = gr < 0.999f ? juce::String (20.0f * std::log10 (juce::jmax (1.0e-4f, gr)), 1) + " dB" : juce::String ("0.0 dB");
}

void CarrionEditor::openSettings()
{
    juce::CallOutBox::launchAsynchronously (withFxSwitch (std::make_unique<SettingsPanel> (proc)), getLocalArea (gear, gear->getLocalBounds()), this);
}

//==============================================================================
void CarrionEditor::copyMenu (juce::Component* from)
{
    juce::PopupMenu m;
    for (int i = 0; i < kPads; ++i) if (i != model.sel) m.addItem (i + 1, noteName (36 + i) + "  " + juce::String::fromUTF8 (model.bank.pads[i].name));
    juce::Component::SafePointer<CarrionEditor> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (from), [safe] (int r)
    {
        if (safe == nullptr || r <= 0 || r > kPads) return;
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

void CarrionEditor::moveMenu (juce::Component* from)
{
    juce::PopupMenu m;
    const int cur = model.lay().move;
    for (int i = 0; i < kNumMoves; ++i) m.addItem (i + 1, kMoves[i], true, i == cur);
    juce::Component::SafePointer<CarrionEditor> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (from), [safe] (int r)
    {
        if (safe != nullptr && r > 0) { safe->edit (Dsp::fMove, r - 1, true); safe->showPad(); }
    });
}

void CarrionEditor::releaseMenu (juce::Component* from)
{
    const auto& L = model.lay();
    if (! L.loop()) return;
    const auto& B = bodyInfo (L.body);
    juce::PopupMenu m;
    m.addItem (1, "Stop (nothing after the loop)", true, L.rel < 0);
    for (int a = 0; a < B.nActions; ++a)
        if (! isLoop (L.body, a)) m.addItem (a + 2, B.actions[a], true, L.rel == a);
    juce::Component::SafePointer<CarrionEditor> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (from), [safe] (int r)
    {
        if (safe != nullptr && r > 0) { safe->edit (Dsp::fRel, r - 2, true); safe->showPad(); }
    });
}

void CarrionEditor::bankMenu (juce::Component* from)
{
    juce::PopupMenu m;
    m.addItem (1, "Save the bank as...");
    m.addItem (2, "Load a bank...");
    m.addSeparator();
    m.addItem (3, "Put back all sixteen factory pads (Undo takes it back)");
    juce::Component::SafePointer<CarrionEditor> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (from), [safe] (int r)
    {
        if (safe == nullptr) return;
        if (r == 1) safe->saveBank();
        else if (r == 2) safe->loadBank();
        else if (r == 3) { safe->model.bank = factoryBank(); safe->commit (true); safe->showPad(); }
    });
}

void CarrionEditor::saveBank()
{
    chooser = std::make_unique<juce::FileChooser> ("Save the pads as a bank",
        juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("My creatures.carrion"), "*.carrion");
    juce::Component::SafePointer<CarrionEditor> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [safe] (const juce::FileChooser& fc)
    {
        if (safe == nullptr) return;
        auto f = fc.getResult();
        if (f == juce::File()) return;
        f = f.withFileExtension ("carrion");
        const std::string s = bankToText (safe->model.bank);
        if (! f.replaceWithData (s.data(), s.size()))
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Carrion", "The bank could not be saved to " + f.getFullPathName() + ".");
    });
}

void CarrionEditor::loadBank()
{
    chooser = std::make_unique<juce::FileChooser> ("Load a bank of pads", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.carrion");
    juce::Component::SafePointer<CarrionEditor> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe] (const juce::FileChooser& fc)
    {
        if (safe == nullptr) return;
        const auto f = fc.getResult();
        if (! f.existsAsFile()) return;
        juce::MemoryBlock mb;
        const bool read = f.getSize() < 1024 * 1024 && f.loadFileAsData (mb);
        const std::string s = read ? mb.toString().toStdString() : std::string();
        if (! read || ! safe->model.dsp().uiLoadText (s))
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Carrion", f.getFileName() + " is not a Carrion bank. Your pads are as they were.");
            return;
        }
        auto& w = *safe;
        w.model.bank = w.model.dsp().uiBank(); w.model.seenRev = w.model.dsp().uiRev();
        w.undoKinds.push_back ('P'); w.redoKinds.clear();
        w.typed.padsEdited();
        w.showPad();
    });
}

Master CarrionEditor::master() const
{
    Master m;
    m.hall = typed.getParam (pHall) / 100.0; m.hsize = typed.getParam (pHallSize) / 100.0;
    m.drive = typed.getParam (pDrive) / 100.0; m.tone = typed.getParam (pTone) / 100.0;
    m.cut = typed.getParam (pCut) / 100.0; m.width = typed.getParam (pWidth) / 100.0;
    m.vol = typed.getParam (pVolume) / 100.0;
    m.weight = typed.getParam (pHeft) / 100.0; m.smash = typed.getParam (pSmash) / 100.0; m.punch = typed.getParam (pPunch) / 100.0;   // 0.6.1: the export used the defaults of these three
    return m;
}

void CarrionEditor::startExport()
{
    if (renderer.busy()) return;
    const Pad pad = model.pad();
    const int mode = exportMode;
    if (mode == 1 && ! pad.hasLoop())
    {
        { std::lock_guard<std::mutex> g (out->m); out->files.clear(); out->note = "This pad has no loop to export"; }
        if (chip != nullptr) chip->repaint();
        return;
    }
    const Master m = master();
    const double rate = model.haveView ? model.view.sampleRate : typed.getSampleRate();
    const double sr = (rate >= 22050.0 && rate <= 384000.0) ? rate : 48000.0;
    const int n = mode >= 2 ? 5 : juce::jlimit (1, 16, juce::roundToInt (exCount != nullptr ? exCount->value() : 4.0));
    const double loopSec = exLoop != nullptr ? exLoop->value() : 4.0;
    const auto seed = (std::uint32_t) juce::Random::getSystemRandom().nextInt() | 1u;
    auto o = out;
    o->done.store (0); o->total.store (n);
    { std::lock_guard<std::mutex> g (o->m); o->files.clear(); o->note.clear(); }
    renderer.request ([o, pad, m, sr, mode, n, loopSec, seed] (juce::File& res, const std::atomic<bool>& cancel) -> bool
    {
        const auto folder = exportRoot().getNonexistentChildFile (juce::String (render::fileStem (pad.name)) + "_"
                                                                  + juce::Time::getCurrentTime().formatted ("%Y%m%d_%H%M%S"), "", false);
        if (! folder.createDirectory()) { std::lock_guard<std::mutex> g (o->m); o->note = "The export folder could not be made"; return false; }
        auto e = std::make_unique<Engine>();
        e->prepare (sr);
        juce::StringArray files;
        std::vector<float> L, R;
        for (int k = 0; k < n; ++k)
        {
            if (cancel.load()) { folder.deleteRecursively(); return false; }
            const std::uint32_t s = mode >= 2 ? seed : seed + 0x9e3779b9u * (std::uint32_t) k;   // a ladder keeps one seed
            std::string tag; bool ok = false;
            if (mode == 0) { tag = render::twoDigits (k + 1); ok = render::renderShot (*e, pad, m, s, 1.0, 3.0, 30.0, L, R, &cancel); }
            else if (mode == 1) { tag = "Loop" + render::twoDigits (k + 1); ok = render::renderLoop (*e, pad, m, s, 1.0, loopSec, L, R, nullptr, &cancel); }
            else
            {
                tag = std::string (mode == 3 ? "Effort" : "Size") + std::to_string (k + 1);
                ok = render::renderShot (*e, render::ladderPad (pad, mode == 3, k), m, s, 1.0, 3.0, 30.0, L, R, &cancel);
            }
            if (cancel.load()) { folder.deleteRecursively(); return false; }
            if (ok && ! L.empty())
            {
                const auto f = folder.getChildFile (render::fileName (pad.name, tag));
                if (sk::render::writeWav (f, L, R, sr)) files.add (f.getFullPathName());
            }
            o->done.store (k + 1);
        }
        {
            std::lock_guard<std::mutex> g (o->m);
            o->files = files;
            o->note = files.isEmpty() ? juce::String ("Nothing came out: is every layer off?") : juce::String();
        }
        if (files.isEmpty()) folder.deleteRecursively();
        pruneExportFolders (24);
        res = files.isEmpty() ? juce::File() : juce::File (files[0]);
        return ! files.isEmpty();
    });
    repaint (20, 330, 860, 56);
}

//==============================================================================
// The small pictures at the top of the cards, drawn in the box's own coordinates, reading the pad, the layer and the master.
void CarrionEditor::drawArt (int which, juce::Graphics& g, juce::Rectangle<float> box)
{
    const auto bone_ = bone(), red = skc::brass, dimRed = skc::brass.withAlpha (0.4f);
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
    const auto& B = bodyInfo (L.body);
    const auto col = bodyColour (L.body);

    switch (which)
    {
        case 0:   // the body: its sigil, and what it is and does
        {
            const float s = h - 2.0f;
            drawSigil (g, L.body, { x0 + 6.0f, y0 + 1.0f, s, s }, col.withAlpha (L.on ? 1.0f : 0.4f), 1.4f);
            g.setColour (skc::text.withAlpha (L.on ? 0.9f : 0.5f));
            g.setFont (disp (14.0f));
            g.drawText (juce::String (B.name) + ", " + B.kinds[juce::jlimit (0, B.nKinds - 1, L.kind)], juce::Rectangle<float> (x0 + s + 14.0f, y0 + 2.0f, w - s - 20.0f, 17.0f),
                        juce::Justification::centredLeft, true);
            juce::String act = B.actions[juce::jlimit (0, B.nActions - 1, L.action)];
            if (L.loop()) act += L.rel >= 0 ? juce::String (", a loop that ends in ") + juce::String (B.actions[L.rel]).toLowerCase() : juce::String (", a loop");
            if (! L.on) act += " (off)";
            small (act.toLowerCase(), { x0 + s + 14.0f, y0 + 20.0f, w - s - 20.0f, 11.0f }, juce::Justification::centredLeft);
            small ("layer " + juce::String (model.layer + 1) + " of " + juce::String (P.n), { x0 + w - 106.0f, y0 + 1.0f, 100.0f, 11.0f }, juce::Justification::centredRight);
            break;
        }
        case 1:   // the creature: its strokes or steps in a row: taller when bigger, closer when harder, a low bar for weight,
                  // drops for wetness, uneven with variation
        {
            const float base = y0 + h - 6.0f;
            const float gap = 4.0f + 14.0f * (1.0f - L.effort);
            const float tall = (h - 12.0f) * (0.3f + 0.7f * L.size);
            int k = 0;
            for (float x = x0 + 6.0f; x < x0 + w - 6.0f; x += gap, ++k)
            {
                const float hh = tall * (1.0f - 0.6f * L.vary * hsh (k, 5.0f));
                g.setColour (col.withAlpha (0.5f + 0.5f * (1.0f - (x - x0) / w)));
                g.fillRect (x, base - hh, 1.6f, hh);
            }
            g.setColour (bone_.withAlpha (0.7f));
            g.fillRect (x0 + 4.0f, base, w - 8.0f, 1.0f + 3.0f * L.weight);
            const int drops = juce::roundToInt (L.wet * 6.0f);
            for (int d = 0; d < drops; ++d)
            {
                const float dx = x0 + 8.0f + (w - 16.0f) * hsh (d, 9.0f), dy = y0 + 4.0f + (h - 16.0f) * hsh (d, 2.0f);
                g.setColour (skc::grimoireAccent().accentHi.withAlpha (0.7f));
                g.fillEllipse (dx - 1.6f, dy - 1.6f, 3.2f, 3.2f);
            }
            break;
        }
        case 2:   // the place: you from above with where the layer is, and when it starts on a short time line
        {
            const juce::Point<float> c (x0 + 34.0f, y0 + h * 0.5f + 2.0f);
            const float r = h * 0.5f - 4.0f;
            g.setColour (dimRed);
            g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 1.0f);
            const float a = juce::degreesToRadians (L.az), rr = r * (0.25f + 0.75f * L.dist);
            g.setColour (col.withAlpha (0.45f));
            g.drawLine (c.x, c.y, c.x + std::sin (a) * rr, c.y - std::cos (a) * rr, 1.0f);
            g.setColour (col);
            g.fillEllipse (c.x + std::sin (a) * rr - 3.0f, c.y - std::cos (a) * rr - 3.0f, 6.0f, 6.0f);
            g.setColour (skc::text);
            g.fillEllipse (c.x - 2.0f, c.y - 2.0f, 4.0f, 4.0f);
            // the time line: 0 to the delay, the layer's level as the height of its mark, a higher pitch a thinner one
            const float tx = x0 + 78.0f, tw = w - 90.0f, ty = y0 + h - 9.0f;
            g.setColour (dimRed);
            g.fillRect (tx, ty, tw, 1.0f);
            const float at = (float) juce::jlimit (0.0, 1.0, std::sqrt (L.dly / 2000.0));
            const float mx = tx + tw * at, mh = (h - 16.0f) * juce::jlimit (0.15f, 1.0f, L.lvl / 1.5f + 0.2f);
            g.setColour (col);
            g.fillRect (mx - 1.5f, ty - mh, 3.0f, mh);
            small (L.dly < 0.5f ? "on the hit" : juce::String (juce::roundToInt (L.dly)) + " ms after", { tx, y0 + 1.0f, tw, 11.0f }, juce::Justification::centredRight);
            if (L.move > 0) small (juce::String (kMoves[L.move]).toLowerCase(), { tx, y0 + 1.0f, tw * 0.6f, 11.0f }, juce::Justification::centredLeft);
            break;
        }
        case 3:   // the hall: an arch that grows with Hall Size, echoes that grow with Hall
        {
            const float rv = n01 (pHall), sz = n01 (pHallSize);
            const float cx = x0 + w * 0.32f, baseY = y0 + h - 2.0f;
            auto arch = [&] (float ax, float rx, float leg, juce::Colour c)
            {
                juce::Path p;
                p.startNewSubPath (ax - rx, baseY);
                p.lineTo (ax - rx, baseY - leg);
                p.addCentredArc (ax, baseY - leg, rx, rx, 0.0f, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, false);
                p.lineTo (ax + rx, baseY);
                g.setColour (c);
                g.strokePath (p, juce::PathStrokeType (1.0f));
            };
            const float rx = 9.0f + 9.0f * sz;
            arch (cx, rx, 14.0f + 6.0f * sz, bone_);
            arch (cx, rx * 0.45f, 10.0f, bone_.withAlpha (0.45f));
            const int echoes = 2 + juce::roundToInt (3.0f * sz);
            const float ex = cx + rx + 10.0f;
            for (int i = 0; i < echoes; ++i)
            {
                const float er = 5.0f + 4.0f * (float) i;
                g.setColour (red.withAlpha (juce::jlimit (0.05f, 1.0f, (0.15f + 0.8f * rv) * (1.0f - 0.18f * (float) i))));
                g.drawEllipse (ex + er * 0.6f - er, baseY - 14.0f - er, er * 2.0f, er * 2.0f, 1.0f);
            }
            break;
        }
        case 4:   // the colour: the spectrum's tilt, bent by the drive, cut at the bottom
        {
            const float tn = n01 (pTone), dr = n01 (pDrive), cut = n01 (pCut);
            const float mid = y0 + h * 0.5f, xa = x0 + 6.0f, xb = x0 + w - 6.0f;
            juce::Path p;
            for (int i = 0; i <= 40; ++i)
            {
                const float t = (float) i / 40.0f;
                float y = mid - (tn - 0.5f) * (t - 0.5f) * (h - 10.0f);
                const float ct = 0.05f + 0.3f * cut;
                if (t < ct) y += (h * 0.45f) * std::pow (1.0f - t / ct, 2.0f);
                y = juce::jlimit (y0 + 2.0f, y0 + h - 2.0f, y);
                if (i == 0) p.startNewSubPath (xa + (xb - xa) * t, y); else p.lineTo (xa + (xb - xa) * t, y);
            }
            g.setColour (red);
            g.strokePath (p, juce::PathStrokeType (1.0f + 2.5f * dr));
            g.setColour (dimRed);
            g.fillRect (xa, mid, xb - xa, 1.0f);
            break;
        }
        case 5:   // the finish: the pair as wide as Width, a bar for the volume, and the limiter's pull, live
        {
            const float wd = n01 (pWidth), vol = n01 (pVolume);
            const float cy = y0 + h * 0.5f, cx = x0 + (w - 30.0f) * 0.5f;
            const float sp = 6.0f + (w * 0.3f) * wd;
            g.setColour (bone_.withAlpha (0.8f));
            g.fillEllipse (cx - sp - 3.0f, cy - 3.0f, 6.0f, 6.0f);
            g.fillEllipse (cx + sp - 3.0f, cy - 3.0f, 6.0f, 6.0f);
            g.setColour (dimRed);
            g.drawLine (cx - sp, cy, cx + sp, cy, 1.0f);
            g.setColour (red);
            g.fillRect (x0 + 6.0f, y0 + h - 5.0f, (w - 44.0f) * vol, 2.0f);
            const float grDb = model.view.v.gr > 0.0f ? -20.0f * std::log10 (juce::jmax (1.0e-4f, model.view.v.gr)) : 0.0f;
            const float f = juce::jlimit (0.0f, 1.0f, grDb / 12.0f);
            const juce::Rectangle<float> meter (x0 + w - 22.0f, y0 + 4.0f, 7.0f, h - 8.0f);
            g.setColour (skc::bg.withAlpha (0.6f));
            g.fillRect (meter);
            g.setColour (bone_);
            g.fillRect (meter.withHeight (meter.getHeight() * f));
            g.setColour (dimRed);
            g.drawRect (meter, 1.0f);
            break;
        }
        case 7:   // the weight: a low swell under a hit, deeper with Weight, fuller with Smash, a sharper front with Punch
        {
            const float wt = n01 (pHeft), sm = n01 (pSmash), pu = n01 (pPunch);
            const float base = y0 + h - 4.0f, xa = x0 + 6.0f, xb = x0 + w - 6.0f;
            juce::Path body, front;
            for (int i = 0; i <= 48; ++i)
            {
                const float t = (float) i / 48.0f;
                const float env = std::exp (-t * (4.5f - 2.5f * sm)) * (1.0f - std::exp (-t * 30.0f));
                const float y = base - (h - 10.0f) * (0.25f + 0.55f * wt) * env * (0.6f + 0.4f * std::sin (t * 9.0f * juce::MathConstants<float>::pi));
                if (i == 0) body.startNewSubPath (xa + (xb - xa) * t, base); else body.lineTo (xa + (xb - xa) * t, juce::jmin (base, y));
            }
            body.lineTo (xb, base);
            body.closeSubPath();
            g.setColour (dimRed);
            g.fillPath (body);
            const float fx = xa + (xb - xa) * 0.04f;
            front.startNewSubPath (fx, base);
            front.lineTo (fx + 3.0f, y0 + 4.0f + (h - 14.0f) * (1.0f - (0.4f + 0.6f * pu)));
            front.lineTo (fx + 10.0f, base);
            g.setColour (red);
            g.strokePath (front, juce::PathStrokeType (1.6f));
            g.setColour (bone_.withAlpha (0.5f));
            g.fillRect (xa, base, xb - xa, 1.0f);
            break;
        }
        default:   // the export: the files as small boxes (a ladder grows box by box), lit as they are written
        {
            const int n = exportMode >= 2 ? 5 : juce::jlimit (1, 16, juce::roundToInt (exCount != nullptr ? exCount->value() : 4.0));
            const int shown = juce::jmin (n, 8);
            const float cw = (w - 12.0f) / (float) shown;
            const bool busy = renderer.busy();
            const int done = out->done.load();
            bool have = false;
            { std::lock_guard<std::mutex> gl (out->m); have = ! out->files.isEmpty(); }
            for (int i = 0; i < shown; ++i)
            {
                const float bx = x0 + 6.0f + cw * (float) i;
                const float th = exportMode >= 2 ? (h - 18.0f) * (0.45f + 0.55f * (float) i / 4.0f) : h - 18.0f;
                const bool lit = (busy && i < done) || (! busy && have);
                g.setColour ((lit ? bone_ : red).withAlpha (lit ? 0.85f : 0.45f));
                g.drawRoundedRectangle (bx + 1.0f, y0 + h - 2.0f - th, cw - 3.0f, th, 2.0f, 1.0f);
                if (exportMode == 1)   // a loop: its end joins its start
                {
                    juce::Path a;
                    a.addCentredArc (bx + cw * 0.5f, y0 + h - 2.0f - th * 0.5f, cw * 0.22f, th * 0.22f, 0.0f, 0.4f, juce::MathConstants<float>::twoPi - 0.2f, true);
                    g.strokePath (a, juce::PathStrokeType (1.0f));
                }
                else g.fillRect (bx + 4.0f, y0 + h - 2.0f - th * 0.5f, (cw - 9.0f) * (0.4f + 0.6f * hsh (i, 1.0f)), 1.0f);
            }
            small (juce::String (n) + (n == 1 ? " file, " : " files, ") + juce::String (kExportModes[exportMode]).toLowerCase(), { x0 + 4.0f, y0 + 1.0f, w - 8.0f, 11.0f }, juce::Justification::centredLeft);
            break;
        }
    }
}
