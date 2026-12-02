#include "ShellshockEditor.h"
#include <algorithm>
#include <cmath>

using namespace shk;

namespace
{
    const juce::Colour kGreen (0xff7fb07a), kAmber (0xffe0a53a), kRed (0xffd9503a);

    void shellshockPalette()
    {
        // the wide Hand's look: a dark card with a dull red-gold accent
        skc::grimoireAccent() = { juce::Colour (0xffd9873a), juce::Colour (0xffeee2cc), juce::Colour (0xffa09684), juce::Colour (0xff0d0b0a) };
    }

    juce::Colour sevColour (float s)
    {
        return s < 0.5f ? kGreen.interpolatedWith (kAmber, s * 2.0f) : kAmber.interpolatedWith (kRed, (s - 0.5f) * 2.0f);
    }

    juce::Font captionFont() { return (grimoire::on() ? grimoire::display (13.0f) : skc::title (10.5f)).withExtraKerningFactor (0.1f); }

    using PV = std::function<float (int)>;

    class Caption : public juce::Component
    {
    public:
        explicit Caption (const juce::String& t) : text (t) { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics& g) override
        {
            g.setColour (skc::brass);
            g.setFont (captionFont());
            g.drawText (text, getLocalBounds(), juce::Justification::centredLeft, false);
        }
    private:
        juce::String text;
    };

    // a blow's course: the onset, then the recovery shape (the same maths as the engine)
    float courseAt (const PV& pv, float u)   // u 0..1 across the picture
    {
        const float on = 0.12f;
        if (u < on) { const float k = u / on; return k * k * (3.0f - 2.0f * k); }
        return (float) Dsp::shape (juce::roundToInt (pv (pShape)), (double) ((u - on) / (1.0f - on)));
    }

    void drawCourse (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, float marker)
    {
        juce::Path p;
        for (int i = 0; i <= 90; ++i)
        {
            const float u = (float) i / 90.0f, s = juce::jlimit (0.0f, 1.0f, courseAt (pv, u) * pv (pBlow) * 0.01f);
            const juce::Point<float> q (r.getX() + 6.0f + u * (r.getWidth() - 12.0f), r.getBottom() - 6.0f - s * (r.getHeight() - 12.0f));
            if (i == 0) p.startNewSubPath (q); else p.lineTo (q);
        }
        g.setColour (skc::brass); g.strokePath (p, juce::PathStrokeType (1.8f));
        if (marker >= 0.0f)
        {
            const float u = juce::jlimit (0.0f, 1.0f, marker), s = juce::jlimit (0.0f, 1.0f, courseAt (pv, u) * pv (pBlow) * 0.01f);
            g.setColour (sevColour (s));
            g.fillEllipse (r.getX() + 6.0f + u * (r.getWidth() - 12.0f) - 4.0f, r.getBottom() - 6.0f - s * (r.getHeight() - 12.0f) - 4.0f, 8.0f, 8.0f);
        }
    }

    // the tone the world has been squeezed to: a low-pass curve across 20 Hz .. 20 kHz
    void drawTone (juce::Graphics& g, juce::Rectangle<float> r, float cutoff, float duckDb, juce::Colour c)
    {
        juce::Path p;
        const float lo = std::log10 (20.0f), hi = std::log10 (20000.0f), cl = std::log10 (juce::jlimit (20.0f, 20000.0f, cutoff));
        const float level = juce::jlimit (-24.0f, 0.0f, duckDb);
        for (int i = 0; i <= 80; ++i)
        {
            const float u = (float) i / 80.0f, lf = lo + u * (hi - lo);
            const float over = std::pow (10.0f, (lf - cl)), db = level - 10.0f * std::log10 (1.0f + std::pow (over, 4.0f));   // 24 dB / octave
            const float y = juce::jmap (juce::jlimit (-48.0f, 0.0f, db), -48.0f, 0.0f, r.getBottom() - 4.0f, r.getY() + 4.0f);
            const juce::Point<float> q (r.getX() + 4.0f + u * (r.getWidth() - 8.0f), y);
            if (i == 0) p.startNewSubPath (q); else p.lineTo (q);
        }
        g.setColour (c); g.strokePath (p, juce::PathStrokeType (1.8f));
    }

    //==========================================================================
    void artBlow (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, const Dsp::View*)
    {
        drawCourse (g, r, pv, -1.0f);
    }

    void artWorld (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, const Dsp::View* v)
    {
        // the tone at full effect (and the live one when something is happening)
        const int e = juce::jlimit (0, 4, juce::roundToInt (pv (pEffect)));
        const float m = pv (pMuffle) * 0.01f, dk = pv (pDuck) * 0.01f;
        const float cutoff = (float) Dsp::recipeLp (e, (double) m, 1.0);
        drawTone (g, r, cutoff, -24.0f * dk, skc::brass.withAlpha (0.45f));
        if (v != nullptr && v->sev > 0.01f) drawTone (g, r, v->lpHz, v->duckDb, skc::brass);
    }

    void artBody (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, const Dsp::View* v)
    {
        // a heartbeat line (it jumps with each beat), and a ring tone's wave above it
        const float heart = juce::jlimit (0.0f, 1.0f, pv (pHeart) * 0.01f), ring = juce::jlimit (0.0f, 1.0f, pv (pRing) * 0.01f);
        const float mid = r.getCentreY() + 6.0f, x0 = r.getX() + 6.0f, w = r.getWidth() - 12.0f;
        const float pulse = v != nullptr ? v->beat : 0.0f;
        juce::Path p; p.startNewSubPath (x0, mid);
        for (int i = 1; i <= 80; ++i)
        {
            const float u = (float) i / 80.0f, ph = std::fmod (u * 3.0f, 1.0f);
            float y = 0.0f;
            if (ph > 0.16f && ph < 0.24f) y = -std::sin ((ph - 0.16f) / 0.08f * 3.14159f);
            else if (ph > 0.38f && ph < 0.46f) y = 0.6f * std::sin ((ph - 0.38f) / 0.08f * 3.14159f);
            p.lineTo (x0 + u * w, mid - y * (r.getHeight() * 0.32f) * (0.25f + 0.75f * heart) * (1.0f + pulse * 0.2f));
        }
        g.setColour (skc::brass); g.strokePath (p, juce::PathStrokeType (1.6f));
        juce::Path q; q.startNewSubPath (x0, r.getY() + 12.0f);
        for (int i = 1; i <= 120; ++i) q.lineTo (x0 + (float) i / 120.0f * w, r.getY() + 12.0f + std::sin ((float) i * 0.9f) * 5.0f * ring);
        g.setColour (skc::brass.withAlpha (0.5f)); g.strokePath (q, juce::PathStrokeType (1.2f));
    }
}

juce::AudioProcessorEditor* ShellshockTraits::createEditor (sk::SkProcessorBase& p)
{
    shellshockPalette();
    skc::useSoftSkin();   // the soft skin (SkUI.h)
    return sk::ui::makeEditor<ShellshockEditor> (static_cast<ShellshockProcessor&> (p));
}

//==============================================================================
ShellshockMap::ShellshockMap (ShellshockProcessor& p) : MapBase (p), typed (p) {}

void ShellshockMap::tick()
{
    if (typed.copyView (view)) haveView = true;
    if (haveView)
    {
        sevShown += (view.sev - sevShown) * 0.3f;
        ringShown += (view.ring - ringShown) * 0.2f;
        beatShown += (view.beat - beatShown) * 0.5f;
        breathShown += (view.breath - breathShown) * 0.2f;
        if (lastTriggers < 0) lastTriggers = view.triggers;
        if (view.triggers != lastTriggers) { lastTriggers = view.triggers; flash = 1.0f; }
        flash *= 0.85f;
    }
    repaint();
}

void ShellshockMap::paint (juce::Graphics& g)
{
    beginClip (g);
    const auto text = skc::text, dim = skc::dim, brass = skc::brass;
    const PV pv = [this] (int i) { return param (i); };

    // the state: how hurt, as a bar, and the blow's course with a dot
    {
        const juce::Rectangle<float> r (324.0f, 12.0f, 330.0f, 22.0f);
        g.setColour (skc::mapBg.withAlpha (0.9f)); g.fillRoundedRectangle (r, 3.0f);
        g.setColour (brass.withAlpha (0.4f)); g.drawRoundedRectangle (r, 3.0f, 1.0f);
        g.setColour (sevColour (sevShown).withAlpha (0.85f));
        g.fillRoundedRectangle (r.reduced (3.0f).withWidth ((r.getWidth() - 6.0f) * juce::jlimit (0.0f, 1.0f, sevShown)), 2.0f);
        g.setColour (text); g.setFont (skc::title (11.0f));
        g.drawText ("HURT  " + juce::String (juce::roundToInt (100.0f * sevShown)) + " %", r.reduced (8.0f, 2.0f), juce::Justification::centredLeft, false);
        if (flash > 0.05f) { g.setColour (kRed.withAlpha (flash)); g.drawText ("BLOW", r.reduced (8.0f, 2.0f), juce::Justification::centredRight, false); }
    }
    {
        const juce::Rectangle<float> r (324.0f, 40.0f, 330.0f, 50.0f);
        g.setColour (skc::mapBg.withAlpha (0.9f)); g.fillRoundedRectangle (r, 3.0f);
        g.setColour (brass.withAlpha (0.4f)); g.drawRoundedRectangle (r, 3.0f, 1.0f);
        const bool running = haveView && view.run > 0.001f;
        float marker = -1.0f;
        if (running)   // where on the course the blow is, found from its strength (the course is monotone after the onset)
        {
            const float blow = juce::jmax (0.01f, param (pBlow) * 0.01f);
            marker = 0.12f + 0.88f * juce::jlimit (0.0f, 1.0f, 1.0f - view.run / blow);
            if (view.run / blow > 0.999f) marker = 0.12f;
        }
        drawCourse (g, r, pv, marker);
    }
    // the tone the world has been squeezed to
    {
        const juce::Rectangle<float> r (324.0f, 96.0f, 330.0f, 54.0f);
        g.setColour (skc::mapBg.withAlpha (0.9f)); g.fillRoundedRectangle (r, 3.0f);
        g.setColour (brass.withAlpha (0.12f));
        for (int k = 1; k < 4; ++k) g.drawHorizontalLine (juce::roundToInt (r.getY() + r.getHeight() * (float) k / 4.0f), r.getX() + 2.0f, r.getRight() - 2.0f);
        g.setColour (brass.withAlpha (0.4f)); g.drawRoundedRectangle (r, 3.0f, 1.0f);
        drawTone (g, r, haveView ? view.lpHz : 20000.0f, haveView ? view.duckDb : 0.0f, text);
        g.setColour (dim); g.setFont (skc::title (9.5f));
        g.drawText (haveView && view.lpHz < 19000.0f ? juce::String (juce::roundToInt (view.lpHz)) + " Hz" : juce::String ("open"), r.reduced (6.0f, 2.0f), juce::Justification::topRight, false);
    }
    // the lamps: ring, heart, breath
    {
        const float cy = 175.0f;
        auto lamp = [&] (float cx, const juce::String& label, float v, juce::Colour c, float size)
        {
            v = juce::jlimit (0.0f, 1.0f, v);
            g.setColour (c.withAlpha (0.12f + 0.8f * v)); g.fillEllipse (cx - size * 0.5f * (0.6f + 0.4f * v), cy - size * 0.5f * (0.6f + 0.4f * v), size * (0.6f + 0.4f * v), size * (0.6f + 0.4f * v));
            g.setColour (brass.withAlpha (0.6f)); g.drawEllipse (cx - size * 0.5f, cy - size * 0.5f, size, size, 1.0f);
            g.setColour (dim); g.setFont (skc::title (9.5f)); g.drawText (label, (int) cx - 40, (int) cy + 17, 80, 14, juce::Justification::centred, false);
        };
        lamp (380.0f, "RING", ringShown, juce::Colour (0xffe8d8a0), 24.0f);
        lamp (489.0f, "HEART", beatShown, kRed, 24.0f);
        lamp (598.0f, "BREATH", breathShown, juce::Colour (0xff9fb8c8), 24.0f);
    }
    endClip (g);
}

//==============================================================================
ShellshockEditor::ShellshockEditor (ShellshockProcessor& p)
    : Editor (p, { "Shell", "shock", "the world, hurt",
                   "SHELLSHOCK", "WHEN THE LISTENER IS HURT", { "HURT" }, sk::ui::Emblem::skull, 3, "BOOK III", 3, 3 }),
      typed (p), map (p)
{
    setMap (map);
    setTightRows();

    // ---- the plate (860 x 212)
    auto list = [this] (int param, int cols, juce::Rectangle<int> r)
    {
        auto cg = std::make_unique<sk::ui::ChoiceGrid> (proc, param, cols);
        cg->setListStyle (true);
        plate (std::move (cg), r);
    };
    const int rowH = 24;
    plate (std::make_unique<Caption> ("EFFECT"),   { 16, 6, 120, 18 });    list (pEffect,  1, { 12, 24, 148, rowH * 7 });
    plate (std::make_unique<Caption> ("TRIGGER"),  { 166, 6, 120, 18 });   list (pTrigger, 1, { 162, 24, 150, rowH * 3 });
    plate (std::make_unique<Caption> ("RECOVERY"), { 166, 102, 120, 18 }); list (pShape,   1, { 162, 120, 150, rowH * 3 });
    {
        auto b = std::make_unique<sk::ui::TextButton> ("TRIGGER");
        b->setTooltip ("Starts a blow now: the world closes in, then wears off over Recover.");
        b->onClick = [this] { typed.sendCommand (cmdTrigger); };
        plate (std::move (b), { 662, 24, 186, 34 });
    }
    {
        auto b = std::make_unique<sk::ui::TextButton> ("CLEAR");
        b->setTooltip ("Ends the blow and the ringing at once (the Stun dial stays where it is).");
        b->onClick = [this] { typed.sendCommand (cmdClear); };
        plate (std::move (b), { 662, 66, 186, 34 });
    }

    // ---- the three cards
    const PV pv = [this] (int i) { return typed.getParam (i); };
    auto art = [this, pv] (int which)
    {
        return std::function<void (juce::Graphics&, juce::Rectangle<float>)> ([this, pv, which] (juce::Graphics& g, juce::Rectangle<float> box)
        {
            const shk::Dsp::View* v = map.hasView() ? &map.currentView() : nullptr;
            if (which == 0) artBlow (g, box, pv, v);
            else if (which == 1) artWorld (g, box, pv, v);
            else artBody (g, box, pv, v);
        });
    };

    wideCard (0, "I THE BLOW", "what hits", art (0));
    row (0, pStun, "Stun");
    row (0, pBlow, "Blow");
    row (0, pThresh, "Threshold");
    row (0, pOnset, "Onset");
    row (0, pRecover, "Recover");
    row (0, pSeed, "Seed");

    wideCard (0, "II THE WORLD", "what it hears", art (1));
    row (0, pMuffle, "Muffle");
    row (0, pDuck, "Duck");
    row (0, pSway, "Sway");
    row (0, pPressure, "Pressure");
    row (0, pMix, "Mix");
    row (0, pCeiling, "Ceiling");

    wideCard (0, "III THE BODY", "what it makes", art (2));
    row (0, pRing, "Ring");
    row (0, pRingHz, "Ring pitch");
    row (0, pHeart, "Heartbeat");
    row (0, pBreath, "Breath");
    row (0, pBubbles, "Bubbles");
    row (0, pOutput, "Output");

    finish();
}

void ShellshockEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    labels.add ("HURT");
    if (! map.hasView()) values.add ("0 %");
    else values.add (juce::String (juce::roundToInt (100.0f * map.currentView().sev)) + " %");
    labels.add ("TONE");
    if (! map.hasView() || map.currentView().lpHz > 19000.0f) values.add ("open");
    else values.add (juce::String (juce::roundToInt (map.currentView().lpHz)) + " Hz, " + juce::String (map.currentView().duckDb, 1) + " dB");
    rightLabel = "TRIGGER";
    static const char* const names[3] = { "manual", "hit", "play" };
    rightValue = names[juce::jlimit (0, 2, juce::roundToInt (typed.getParam (pTrigger)))];
}
