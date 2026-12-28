#include "PanEditor.h"

namespace
{
    constexpr int kW = PanAudioProcessorEditor::designW;
    constexpr int kH = PanAudioProcessorEditor::designH;

    const juce::Rectangle<int>   fieldRect  (14, 50, 468, 398);
    const juce::Rectangle<float> panelSpk   (490.0f, 50.0f, 396.0f, 110.0f);
    const juce::Rectangle<float> panelMot   (490.0f, 168.0f, 396.0f, 196.0f);
    const juce::Rectangle<float> panelOpt   (490.0f, 372.0f, 396.0f, 76.0f);
    const juce::Rectangle<float> stripRect  (14.0f, 458.0f, 872.0f, 160.0f);

    constexpr float kRad = juce::MathConstants<float>::pi / 180.0f;
    constexpr float kSpeakerRing = 0.78f;   // speakers sit at this share of the field radius

    void drawDisplay (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setGradientFill (juce::ColourGradient (fab::displayTop, 0.0f, r.getY(), fab::displayBot, 0.0f, r.getBottom(), false));
        grimoire::fillBox (g, r, 10.0f);
        g.setColour (fab::border);
        grimoire::drawBox (g, r.reduced (0.5f), 10.0f, 1.0f);
    }

    void caption (juce::Graphics& g, const juce::String& t, juce::Rectangle<float> r)
    {
        g.setColour (fab::dim);
        g.setFont (fab::caps (9.0f));
        g.drawText (t, r, juce::Justification::centredLeft, false);
    }

    float wrap180 (float a)
    {
        a = std::fmod (a, 360.0f);
        if (a > 180.0f) a -= 360.0f;
        if (a < -180.0f) a += 360.0f;
        return a;
    }

    juce::String angleText (float a)
    {
        const float m = std::abs (a);
        if (m < 2.0f) return "front";
        if (m > 178.0f) return "behind";
        return juce::String (m, 1) + " deg " + (a > 0.0f ? "right" : "left");
    }

    juce::Colour accent() { return grimoire::on() ? grimoire::col::ember : fab::blue; }

    // colour per output (kit order L R C LFE Ls Rs Lsr Rsr)
    juce::Colour outColour (int c)
    {
        if (c <= 2) return fab::blue;
        if (c == 3) return fab::violet;
        return fab::teal;
    }
}

//==============================================================================
// PanFieldView
//==============================================================================
juce::Point<float> PanFieldView::centre() const
{
    return { (float) getWidth() * 0.5f, 24.0f + ((float) getHeight() - 46.0f) * 0.5f };
}

float PanFieldView::radius() const
{
    return std::min ((float) getWidth() * 0.5f - 44.0f, ((float) getHeight() - 46.0f) * 0.5f - 4.0f);
}

juce::Point<float> PanFieldView::toPx (float azDeg, float f) const
{
    const auto c = centre();
    const float a = azDeg * kRad, r = f * radius();
    return { c.x + r * std::sin (a), c.y - r * std::cos (a) };
}

void PanFieldView::setP (int idx, float v)
{
    if (auto* p = proc.param (idx)) p->setValueNotifyingHost (p->convertTo0to1 (v));
}

int PanFieldView::hit (juce::Point<float> p) const
{
    const int mode = (int) std::lround (proc.raw (pp::Mode));
    if (mode == pan71::ModeLine || mode == pan71::ModeSweep)
    {
        const float a0 = proc.raw (pp::Angle), mr = std::max (proc.raw (pp::Dist), 0.08f);
        if (p.getDistanceFrom (toPx (a0 + proc.raw (pp::PathA), mr)) < 11.0f) return 1;
        if (p.getDistanceFrom (toPx (a0 + proc.raw (pp::PathB), mr)) < 11.0f) return 2;
    }
    if (p.getDistanceFrom (centre()) <= radius() * 1.08f) return 3;
    return -1;
}

void PanFieldView::mouseMove (const juce::MouseEvent& e)
{
    const int h = hit (e.position);
    setMouseCursor (h > 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
}

void PanFieldView::applyDrag (const juce::MouseEvent& e)
{
    const auto c = centre();
    const float dx = e.position.x - c.x, dy = e.position.y - c.y;
    const float ang = std::atan2 (dx, -dy) / kRad;
    if (drag == 3)
    {
        setP (pp::Angle, ang);
        if (! e.mods.isShiftDown())
            setP (pp::Dist, juce::jlimit (0.0f, 1.0f, std::sqrt (dx * dx + dy * dy) / radius()));
    }
    else if (drag == 1) setP (pp::PathA, wrap180 (ang - proc.raw (pp::Angle)));
    else if (drag == 2) setP (pp::PathB, wrap180 (ang - proc.raw (pp::Angle)));
}

void PanFieldView::mouseDown (const juce::MouseEvent& e)
{
    drag = hit (e.position);
    touched.clear();
    auto add = [this] (int idx) { if (auto* p = proc.param (idx)) { p->beginChangeGesture(); touched.push_back (p); } };
    if (drag == 3) { add (pp::Angle); add (pp::Dist); }
    else if (drag == 1) add (pp::PathA);
    else if (drag == 2) add (pp::PathB);
    if (drag == 3) applyDrag (e);
}

void PanFieldView::mouseDrag (const juce::MouseEvent& e)
{
    if (drag > 0) applyDrag (e);
}

void PanFieldView::endGestures()
{
    for (auto* p : touched) p->endChangeGesture();
    touched.clear();
}

void PanFieldView::mouseUp (const juce::MouseEvent&)
{
    endGestures();
    drag = -1;
}

void PanFieldView::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (hit (e.position) != 3) return;
    // double-click: back to straight ahead at the default distance
    for (int idx : { (int) pp::Angle, (int) pp::Dist })
        if (auto* p = proc.param (idx))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->getDefaultValue());
            p->endChangeGesture();
        }
}

void PanFieldView::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    drawDisplay (g, b);
    const auto c = centre();
    const float R = radius();
    const juce::Colour acc = accent();
    const int mode = (int) std::lround (proc.raw (pp::Mode));
    const float a0 = proc.raw (pp::Angle), d0 = proc.raw (pp::Dist), maxM = proc.raw (pp::DistMaxM);
    const bool useC = proc.raw (pp::UseCentre) > 0.5f;

    caption (g, "FIELD  -  TOP DOWN, YOU FACE UP", { 16.0f, 8.0f, 300.0f, 16.0f });

    // distance rings, marked in metres
    for (int k = 1; k <= 4; ++k)
    {
        const float f = 0.25f * (float) k;
        g.setColour (k == 4 ? fab::border : fab::faint);
        g.drawEllipse (c.x - f * R, c.y - f * R, 2.0f * f * R, 2.0f * f * R, 1.0f);
    }
    // spokes to the speakers and the ring they stand on
    static const float spkAng[7] = { 0.f, 30.f, 90.f, 150.f, -150.f, -90.f, -30.f };
    g.setColour (fab::spoke);
    for (float a : spkAng)
    {
        const auto p = toPx (a, 1.0f);
        g.drawLine (c.x, c.y, p.x, p.y, 1.0f);
    }
    g.setColour (fab::outline.withAlpha (0.7f));
    {
        const float rr = kSpeakerRing * R;
        g.drawEllipse (c.x - rr, c.y - rr, 2.0f * rr, 2.0f * rr, 1.0f);
    }
    g.setFont (fab::sans (8.5f));
    for (int k = 1; k <= 4; ++k)
    {
        const float f = 0.25f * (float) k, m = pan71::Engine::metresAt (f, maxM);
        const auto p = toPx (62.0f, f);
        const juce::String t = (m < 10.0f ? juce::String (m, 1) : juce::String (juce::roundToInt (m))) + " m";   // (String (m, 0) prints every digit: "10.6826")
        const juce::Rectangle<float> tr (p.x - 18.0f, p.y - 6.0f, 36.0f, 12.0f);
        g.setColour (fab::displayBot.withAlpha (0.85f));
        grimoire::fillBox (g, tr.reduced (4.0f, 0.0f), 3.0f);
        g.setColour (fab::dim);
        g.drawText (t, tr, juce::Justification::centred, false);
    }

    // motion path
    {
        juce::Path path, fill;
        auto poly = [&path, this] (int n, const std::function<juce::Point<float> (float)>& fn)
        {
            for (int i = 0; i <= n; ++i)
            {
                const auto q = fn ((float) i / (float) n);
                if (i == 0) path.startNewSubPath (q); else path.lineTo (q);
            }
        };
        const float r0 = std::max (d0, 0.02f);
        bool arrowOrbit = false;
        if (mode == pan71::ModeOrbit)
        {
            path.addEllipse (c.x - r0 * R, c.y - r0 * R, 2.0f * r0 * R, 2.0f * r0 * R);
            arrowOrbit = true;
        }
        else if (mode == pan71::ModeLine)
        {
            const float pa = proc.raw (pp::PathA), pb = proc.raw (pp::PathB);
            const auto pA = toPx (a0 + pa, d0), pB = toPx (a0 + pa + wrap180 (pb - pa), d0);
            path.startNewSubPath (pA);
            path.lineTo (pB);
        }
        else if (mode == pan71::ModeSweep)
        {
            const float pa = proc.raw (pp::PathA), pb = proc.raw (pp::PathB);
            poly (64, [&] (float t) { return toPx (a0 + pa + (pb - pa) * t, d0); });
        }
        else if (mode == pan71::ModeFigure8)
        {
            const float fa = proc.raw (pp::Fig8Angle), fd = proc.raw (pp::Fig8Dist);
            poly (160, [&] (float t)
            {
                const float th = 2.0f * juce::MathConstants<float>::pi * t;
                return toPx (a0 + fa * std::sin (th), juce::jlimit (0.0f, 1.0f, d0 + fd * std::sin (2.0f * th)));
            });
        }
        else if (mode == pan71::ModeRandom)
        {
            const float wa = proc.raw (pp::WanderAmount);
            const float rr = std::min (1.0f, r0 + 0.07f) * R;
            fill.addPieSegment (c.x - rr, c.y - rr, 2.0f * rr, 2.0f * rr, (a0 - wa) * kRad, (a0 + wa) * kRad, 0.0f);
            g.setColour (acc.withAlpha (0.08f));
            g.fillPath (fill);
            poly (64, [&] (float t) { return toPx (a0 - wa + 2.0f * wa * t, d0); });
        }
        if (mode != pan71::ModeStill)
        {
            const float dashes[] = { 4.0f, 3.0f };
            juce::Path dashed;
            juce::PathStrokeType (1.2f).createDashedStroke (dashed, path, dashes, 2);
            g.setColour (acc.withAlpha (0.8f));
            g.fillPath (dashed);
        }
        if (arrowOrbit)
        {
            const float th = (a0 + 50.0f) * kRad, dir = proc.raw (pp::OrbitDir) < 0.5f ? 1.0f : -1.0f;
            const auto p = toPx (a0 + 50.0f, r0);
            const juce::Point<float> t (dir * std::cos (th), dir * std::sin (th)), n (-t.y, t.x);
            juce::Path tri;
            tri.addTriangle (p + t * 7.0f, p - t * 3.0f + n * 5.0f, p - t * 3.0f - n * 5.0f);
            g.setColour (acc);
            g.fillPath (tri);
        }
    }

    // speakers
    {
        static const char* const names[7] = { "C", "R", "Rs", "Rsr", "Lsr", "Ls", "L" };
        static const int outs[7] = { 2, 1, 5, 7, 6, 4, 0 };
        for (int k = 0; k < 7; ++k)
        {
            const int o = outs[k];
            const float gl = std::sqrt (juce::jlimit (0.0f, 1.0f, view.gain[o]));
            const float al = (o == 2 && ! useC) ? 0.35f : 1.0f;
            const auto p = toPx (spkAng[k], kSpeakerRing);
            const juce::Colour col = outColour (o);
            if (gl > 0.01f)
            {
                g.setColour (col.withAlpha (0.40f * gl * al));
                const float gr = 14.0f + 16.0f * gl;
                g.fillEllipse (p.x - gr, p.y - gr, 2.0f * gr, 2.0f * gr);
            }
            {
                juce::Graphics::ScopedSaveState ss (g);
                const float s = 1.0f + 0.4f * gl;
                g.addTransform (juce::AffineTransform::scale (s, s, p.x, p.y).rotated (spkAng[k] * kRad, p.x, p.y));
                const juce::Rectangle<float> body (p.x - 12.0f, p.y - 7.5f, 24.0f, 15.0f);
                g.setColour (fab::body.interpolatedWith (col, 0.65f * gl).withMultipliedAlpha (al));
                g.fillRoundedRectangle (body, 3.0f);
                g.setColour (fab::outline.interpolatedWith (col, gl).withMultipliedAlpha (al));
                g.drawRoundedRectangle (body, 3.0f, 1.2f);
                g.setColour (col.withAlpha ((0.5f + 0.5f * gl) * al));
                g.fillRoundedRectangle (body.getX() + 3.0f, body.getBottom() - 4.5f, body.getWidth() - 6.0f, 2.5f, 1.0f);   // baffle, facing you
            }
            const auto lp = toPx (spkAng[k], kSpeakerRing + 23.0f / R);
            g.setColour ((gl > 0.15f ? fab::text : fab::dim).withMultipliedAlpha (al));
            g.setFont (fab::caps (8.5f));
            g.drawText (names[k], juce::Rectangle<float> (lp.x - 18.0f, lp.y - 6.0f, 36.0f, 12.0f), juce::Justification::centred, false);
        }

        // LFE marker, bottom right corner
        const float gl = std::sqrt (juce::jlimit (0.0f, 1.0f, view.gain[pan71::OutLFE]));
        const juce::Point<float> p (b.getRight() - 40.0f, b.getBottom() - 44.0f);
        if (gl > 0.01f)
        {
            g.setColour (fab::violet.withAlpha (0.4f * gl));
            const float gr = 12.0f + 12.0f * gl;
            g.fillEllipse (p.x - gr, p.y - gr, 2.0f * gr, 2.0f * gr);
        }
        const juce::Rectangle<float> sq (p.x - 10.0f, p.y - 10.0f, 20.0f, 20.0f);
        g.setColour (fab::body.interpolatedWith (fab::violet, 0.65f * gl));
        g.fillRoundedRectangle (sq, 4.0f);
        g.setColour (fab::outline.interpolatedWith (fab::violet, gl));
        g.drawRoundedRectangle (sq, 4.0f, 1.2f);
        g.setColour (gl > 0.15f ? fab::text : fab::dim);
        g.setFont (fab::caps (8.5f));
        g.drawText ("LFE", juce::Rectangle<float> (p.x - 18.0f, p.y + 11.0f, 36.0f, 12.0f), juce::Justification::centred, false);
    }

    // listener
    {
        g.setColour (fab::listenerFill);
        g.fillEllipse (c.x - 8.0f, c.y - 8.0f, 16.0f, 16.0f);
        g.setColour (fab::listenerLine);
        g.drawEllipse (c.x - 8.0f, c.y - 8.0f, 16.0f, 16.0f, 1.0f);
        juce::Path nose;
        nose.addTriangle (c.x, c.y - 14.0f, c.x - 4.0f, c.y - 9.0f, c.x + 4.0f, c.y - 9.0f);
        g.setColour (fab::text);
        g.fillPath (nose);
    }

    // path ends A and B (Line, Sweep)
    auto ring = [&] (juce::Point<float> p, const char* txt)
    {
        g.setColour (fab::displayBot.withAlpha (0.7f));
        g.fillEllipse (p.x - 7.0f, p.y - 7.0f, 14.0f, 14.0f);
        g.setColour (acc);
        g.drawEllipse (p.x - 7.0f, p.y - 7.0f, 14.0f, 14.0f, 1.5f);
        g.setFont (fab::caps (8.0f));
        g.drawText (txt, juce::Rectangle<float> (p.x - 7.0f, p.y - 7.0f, 14.0f, 14.0f), juce::Justification::centred, false);
    };
    if (mode == pan71::ModeLine || mode == pan71::ModeSweep)
    {
        const float mr = std::max (d0, 0.08f);
        ring (toPx (a0 + proc.raw (pp::PathA), mr), "A");
        ring (toPx (a0 + proc.raw (pp::PathB), mr), "B");
    }

    // base position handle (what Angle and Distance say; the motion is added to it)
    {
        const auto p = toPx (a0, d0);
        if (mode != pan71::ModeStill)
        {
            g.setColour (acc.withAlpha (0.35f));
            g.drawLine (c.x, c.y, p.x, p.y, 1.0f);
        }
        g.setColour (acc);
        g.drawEllipse (p.x - 9.0f, p.y - 9.0f, 18.0f, 18.0f, 1.5f);
    }

    // live source dot(s)
    {
        const int n = view.numSources;
        if (n >= 2)
        {
            const auto pl = toPx (view.srcAngleDeg[0], view.distance), pr = toPx (view.srcAngleDeg[1], view.distance);
            g.setColour (fab::text.withAlpha (0.25f));
            g.drawLine (pl.x, pl.y, pr.x, pr.y, 1.0f);
            const juce::Colour cols[2] = { fab::blue, fab::amber };
            const juce::Point<float> pp2[2] = { pl, pr };
            for (int i = 0; i < 2; ++i)
            {
                g.setColour (cols[i].withAlpha (0.25f));
                g.fillEllipse (pp2[i].x - 10.0f, pp2[i].y - 10.0f, 20.0f, 20.0f);
                g.setColour (cols[i]);
                g.fillEllipse (pp2[i].x - 5.5f, pp2[i].y - 5.5f, 11.0f, 11.0f);
                g.setColour (fab::displayBot);
                g.setFont (fab::sans (7.5f, true));
                g.drawText (i == 0 ? "L" : "R", juce::Rectangle<float> (pp2[i].x - 6.0f, pp2[i].y - 6.0f, 12.0f, 12.0f), juce::Justification::centred, false);
            }
        }
        else
        {
            const auto p = toPx (view.angleDeg, view.distance);
            g.setColour (fab::amber.withAlpha (0.25f));
            g.fillEllipse (p.x - 11.0f, p.y - 11.0f, 22.0f, 22.0f);
            g.setColour (fab::amber);
            g.fillEllipse (p.x - 5.5f, p.y - 5.5f, 11.0f, 11.0f);
        }
    }

    g.setColour (fab::dim);
    g.setFont (fab::sans (9.0f));
    fab::fitText (g, "drag: angle and distance   shift: angle only   double-click: reset",
                juce::Rectangle<float> (14.0f, b.getBottom() - 20.0f, b.getWidth() - 100.0f, 12.0f), juce::Justification::centredLeft);
}

//==============================================================================
// PanDistPanel
//==============================================================================
PanDistPanel::PanDistPanel (PanAudioProcessor& p)
    : sMax ("MAX DISTANCE", " m", 1, fab::blue), sRef ("REFERENCE DISTANCE", " m", 2, fab::blue),
      sFloor ("LEVEL FLOOR", " dB", 1, fab::teal), sAir ("AIR ABSORPTION", "", 2, fab::teal),
      sClose ("CLOSE BRIGHTNESS", "", 2, fab::teal), sCloseM ("CLOSE DISTANCE", " m", 1, fab::teal),
      sRear ("REAR DARKNESS", "", 2, fab::violet),
      hardSeg (p.apvts, "hardOut", { "PAN", "FRONT", "CTR", "SIDES", "REARS", "LFE" }),
      sKeepLR ("KEEP L/R BEHIND", fab::blue)
{
    using Att = juce::AudioProcessorValueTreeState::SliderAttachment;
    atts.push_back (std::make_unique<Att> (p.apvts, "distMaxM", sMax));
    atts.push_back (std::make_unique<Att> (p.apvts, "refDistM", sRef));
    atts.push_back (std::make_unique<Att> (p.apvts, "floorDb", sFloor));
    atts.push_back (std::make_unique<Att> (p.apvts, "air", sAir));
    atts.push_back (std::make_unique<Att> (p.apvts, "closeBright", sClose));
    atts.push_back (std::make_unique<Att> (p.apvts, "closeM", sCloseM));
    atts.push_back (std::make_unique<Att> (p.apvts, "rearDark", sRear));
    batts.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "keepLR", sKeepLR));
    const pan71::Params d;
    sMax.setDoubleClickReturnValue (true, d.distMaxM);   sRef.setDoubleClickReturnValue (true, d.refDistM);
    sFloor.setDoubleClickReturnValue (true, d.floorDb);  sAir.setDoubleClickReturnValue (true, d.air);
    sMax.setTooltip (p.paramHelp ("distMaxM"));  sRef.setTooltip (p.paramHelp ("refDistM"));
    sFloor.setTooltip (p.paramHelp ("floorDb")); sAir.setTooltip (p.paramHelp ("air"));
    sClose.setDoubleClickReturnValue (true, d.closeBright);  sCloseM.setDoubleClickReturnValue (true, d.closeM);
    sRear.setDoubleClickReturnValue (true, d.rearDark);
    sClose.setTooltip (p.paramHelp ("closeBright")); sCloseM.setTooltip (p.paramHelp ("closeM"));
    sRear.setTooltip (p.paramHelp ("rearDark"));
    hardSeg.setTooltip (p.paramHelp ("hardOut")); sKeepLR.setTooltip (p.paramHelp ("keepLR"));
    for (auto* s : { &sMax, &sRef, &sFloor, &sAir, &sClose, &sCloseM, &sRear }) addAndMakeVisible (*s);
    addAndMakeVisible (hardSeg); addAndMakeVisible (sKeepLR);
    setSize (260, 10 + 36 * 7 + 4 + 26 + 30);
}

void PanDistPanel::resized()
{
    int y = 10;
    for (auto* s : { &sMax, &sRef, &sFloor, &sAir, &sClose, &sCloseM, &sRear })
    {
        s->setBounds (14, y, getWidth() - 28, 30);
        y += 36;
    }
    y += 4;
    hardSeg.setBounds (14, y, getWidth() - 28, 22);
    sKeepLR.setBounds (14, y + 28, getWidth() - 28, 20);
}

//==============================================================================
// Editor
//==============================================================================
PanAudioProcessorEditor::PanAudioProcessorEditor (PanAudioProcessor& p)
    : proc (p),
      field (p, view),
      kAngle   ("ANGLE",    " deg", 1, fab::blue),
      kDist    ("DIST",     "",     2, fab::blue),
      kSpread  ("SPREAD",   "",     2, fab::teal),
      kFocus   ("FOCUS",    "",     2, fab::teal),
      kWidth   ("WIDTH",    " deg", 0, fab::teal),
      kLfe     ("LFE SEND", "",     2, fab::violet),
      kRolloff ("ROLLOFF",  " dB",  1, fab::violet),
      kMix     ("MIX",      " %",   0, fab::amber),
      kOut     ("OUTPUT",   " dB",  1, fab::amber),
      modeSeg  (p.apvts, "mode", { "STILL", "LINE", "ORBIT", "FIG-8", "WANDER", "SWEEP" }),
      dirSeg   (p.apvts, "orbitDir", { "CW", "CCW" }),
      sSync        ("SYNC", fab::blue),
      sLoop        ("LOOP", fab::teal),
      sRestartPlay ("RESTART ON PLAY", fab::teal),
      sCentre      ("CENTRE", fab::blue),
      sDelay       ("DELAY", fab::teal),
      sDoppler     ("DOPPLER", fab::teal),
      sDistSpread  ("DIST SPREAD", fab::violet),
      sPreview     ("HEADPHONE PREVIEW", fab::teal),
      mSpeed       ("SPEED", " deg/s", 1, fab::blue),
      mPhase       ("PHASE", "", 2, fab::blue),
      mF8Angle     ("ANGLE SWING", " deg", 0, fab::teal),
      mF8Dist      ("DIST SWING", "", 2, fab::teal),
      mWanderAmt   ("AMOUNT", " deg", 0, fab::teal),
      mWanderRate  ("RATE", " Hz", 2, fab::teal),
      mSeed        ("SEED", "", 0, fab::violet),
      mPathA       ("A  FROM ANGLE", " deg", 0, fab::teal),
      mPathB       ("B  FROM ANGLE", " deg", 0, fab::teal),
      mSpreadAmt   ("AMOUNT", "", 2, fab::violet),
      beatsMenu    (p.apvts, "syncBeats", { 0.25f, 0.5f, 1.0f, 1.5f, 2.0f, 3.0f, 4.0f, 6.0f, 8.0f, 12.0f, 16.0f }, "CYCLE"),
      undo (*this, p.editorState, p.undoParams())
{
    undoButton.onClick = [this] { undo.step (true); };
    redoButton.onClick = [this] { undo.step (false); };
    undoButton.setTooltip ("Undo (Ctrl/Cmd + Z)");
    redoButton.setTooltip ("Redo (Ctrl/Cmd + Shift + Z)");
    undo.ignore (&undoButton); undo.ignore (&redoButton); undo.ignore (&restartButton);
    addAndMakeVisible (undoButton);
    addAndMakeVisible (redoButton);
    licenseButton.onClick = [this]
    {
        sk::lic::showDialog (*this, "Pan71", [this] (const juce::String& k) { return proc.gate.activateKey (k); },
                             [this] { licenseButton.setVisible (false); });
    };
    licenseButton.setTooltip ("This copy isn't activated: every 50 seconds the sound goes silent for 5 seconds. Click to enter your key.");
    proc.gate.recheck();
    licenseButton.setVisible (! proc.gate.isOk());
    licenseButton.setLookAndFeel (&fab::lnf());
    addChildComponent (licenseButton);
    addChildComponent (storeLink);
    setWantsKeyboardFocus (true);
    fab::applyStyle();
    addAndMakeVisible (styleSwitch);
    addAndMakeVisible (presetBar);
    helpButton.accent = [] { return fab::blue; };
    helpButton.ink    = [] { return fab::text; };
    helpButton.edge   = [] { return fab::border; };
    helpButton.fill   = [] { return fab::bar; };
    addAndMakeVisible (helpButton);
    for (int i = 0; i < PanAudioProcessor::presetCount(); ++i)
        presetBar.names.add (PanAudioProcessor::presetName (i));
    presetBar.onSelect = [this] (int i) { proc.applyPreset (i); presetBar.setState (i, false); };
    presetBar.addExtraItems = [this] (juce::PopupMenu& m) { sk::extra::addUserPresetItems (m, proc.userPresets, proc.editorState.userPreset, 1000); };
    presetBar.onExtra = [this] (int r)
    {
        sk::extra::handleMenu (r, 1000, *this, proc.userPresets, proc.presetParams(), proc.editorState.userPreset,
                               [this] { presetBar.overrideName = proc.editorState.userPreset; presetBar.repaint(); });
    };
    presetBar.overrideName = proc.editorState.userPreset;
    presetBar.setState (proc.getPresetIndex(), proc.presetIsEdited());
    presetBar.setTooltip ("Click for the list (and your own presets); the arrows step through.");
    setSize (kW, kH);

    addAndMakeVisible (field);
    field.setTooltip ("Top-down view with you in the middle, facing up. The speakers glow with the level they get. The ring is where Angle and Distance say the sound is; the filled dot is where it is now. Drag to place it (hold Shift to change only the angle). With Line or Sweep, drag the A and B markers.");

    for (auto* k : { &kAngle, &kDist, &kSpread, &kFocus, &kWidth, &kLfe, &kRolloff, &kMix, &kOut })
        addAndMakeVisible (*k);
    for (auto* c : std::initializer_list<juce::Component*> { &modeSeg, &dirSeg, &sSync, &sLoop, &sRestartPlay, &sCentre, &sDelay, &sDoppler,
                                                            &sDistSpread, &sPreview, &mSpeed, &mPhase, &beatsMenu, &restartButton, &distButton, &mSpreadAmt })
        addAndMakeVisible (*c);
    for (auto* c : std::initializer_list<juce::Component*> { &mF8Angle, &mF8Dist, &mWanderAmt, &mWanderRate, &mSeed, &mPathA, &mPathB })
        addChildComponent (*c);

    restartButton.onClick = [this] { proc.restartMotion(); };
    restartButton.setTooltip ("Starts the movement again from its beginning (Orbit: from the Phase; Line and Sweep: from A).");
    distButton.onClick = [this] { showDistanceSetup(); };
    distButton.setTooltip ("The distance law (how many metres Distance 1 is, the reference distance, the level floor, the air absorption), Close Brightness, Rear Darkness, Hard Output (send the sound to a fixed speaker or pair instead of panning) and Keep L/R.");

    auto& s = proc.apvts;
    auto sl = [&] (const char* id, juce::Slider& c) { sliderAtts.push_back (std::make_unique<SliderAtt> (s, id, c)); };
    auto bt = [&] (const char* id, juce::Button& c) { buttonAtts.push_back (std::make_unique<ButtonAtt> (s, id, c)); };
    sl ("angle", kAngle); sl ("dist", kDist); sl ("spread", kSpread); sl ("focus", kFocus); sl ("width", kWidth);
    sl ("lfeSend", kLfe); sl ("rolloff", kRolloff); sl ("mix", kMix); sl ("trimDb", kOut);
    sl ("speed", mSpeed); sl ("phase", mPhase); sl ("fig8Angle", mF8Angle); sl ("fig8Dist", mF8Dist);
    sl ("wanderAmount", mWanderAmt); sl ("wanderRate", mWanderRate); sl ("seed", mSeed);
    sl ("pathA", mPathA); sl ("pathB", mPathB); sl ("distSpread", mSpreadAmt);
    bt ("sync", sSync); bt ("loop", sLoop); bt ("restartOnPlay", sRestartPlay); bt ("useCentre", sCentre);
    bt ("delayOn", sDelay); bt ("doppler", sDoppler); bt ("distSpreadOn", sDistSpread); bt ("preview", sPreview);

    const std::pair<juce::Component*, const char*> helps[] = {
        { &kAngle, "angle" }, { &kDist, "dist" }, { &kSpread, "spread" }, { &kFocus, "focus" }, { &kWidth, "width" },
        { &kLfe, "lfeSend" }, { &kRolloff, "rolloff" }, { &kMix, "mix" }, { &kOut, "trimDb" },
        { &modeSeg, "mode" }, { &dirSeg, "orbitDir" }, { &sSync, "sync" }, { &sLoop, "loop" }, { &sRestartPlay, "restartOnPlay" },
        { &sCentre, "useCentre" }, { &sDelay, "delayOn" }, { &sDoppler, "doppler" }, { &sDistSpread, "distSpreadOn" },
        { &sPreview, "preview" }, { &mSpeed, "speed" }, { &mPhase, "phase" }, { &beatsMenu, "syncBeats" },
        { &mF8Angle, "fig8Angle" }, { &mF8Dist, "fig8Dist" }, { &mWanderAmt, "wanderAmount" }, { &mWanderRate, "wanderRate" },
        { &mSeed, "seed" }, { &mPathA, "pathA" }, { &mPathB, "pathB" }, { &mSpreadAmt, "distSpread" } };
    for (auto& h : helps)
        if (auto* tc = dynamic_cast<juce::SettableTooltipClient*> (h.first)) tc->setTooltip (proc.paramHelp (h.second));

    // Double-click a knob or slider to return it to its default
    const pan71::Params d;
    kAngle.setDoubleClickReturnValue (true, d.angle);   kDist.setDoubleClickReturnValue (true, pp::defaultDist);
    kSpread.setDoubleClickReturnValue (true, d.spread); kFocus.setDoubleClickReturnValue (true, d.focus);
    kWidth.setDoubleClickReturnValue (true, d.width);   kLfe.setDoubleClickReturnValue (true, d.lfeSend);
    kRolloff.setDoubleClickReturnValue (true, d.rolloff); kMix.setDoubleClickReturnValue (true, 100.0);
    kOut.setDoubleClickReturnValue (true, 0.0);
    mSpeed.setDoubleClickReturnValue (true, d.speed);   mPhase.setDoubleClickReturnValue (true, d.phase);
    mF8Angle.setDoubleClickReturnValue (true, d.fig8Angle); mF8Dist.setDoubleClickReturnValue (true, d.fig8Dist);
    mWanderAmt.setDoubleClickReturnValue (true, d.wanderAmount); mWanderRate.setDoubleClickReturnValue (true, d.wanderRate);
    mSeed.setDoubleClickReturnValue (true, d.seed);
    mPathA.setDoubleClickReturnValue (true, d.pathA);   mPathB.setDoubleClickReturnValue (true, d.pathB);
    mSpreadAmt.setDoubleClickReturnValue (true, d.distSpread);

    proc.getView (view);
    applyModeLayout();
    sk::motion::finishEditor (*this, ambient, "Pan71");   // ambient layer + shift = fine on every slider
    startTimerHz (30);
}

PanAudioProcessorEditor::~PanAudioProcessorEditor() { stopTimer(); }

void PanAudioProcessorEditor::showDistanceSetup()
{
    auto content = std::make_unique<PanDistPanel> (proc);
    juce::CallOutBox::launchAsynchronously (std::move (content), distButton.getScreenBounds(), nullptr);
}

void PanAudioProcessorEditor::timerCallback()
{
    proc.getView (view);
    presetBar.setState (proc.getPresetIndex(), proc.presetIsEdited());
    if (presetBar.overrideName != proc.editorState.userPreset) { presetBar.overrideName = proc.editorState.userPreset; presetBar.repaint(); }
    undo.tick();
    const int mode = (int) std::lround (proc.raw (pp::Mode));
    if (mode != shownMode) applyModeLayout();
    undoButton.setEnabled (undo.canUndo());
    redoButton.setEnabled (undo.canRedo());

    const bool stereoOut = proc.outputChannels() == 2;
    sPreview.setEnabled (! stereoOut);
    sPreview.setAlpha (stereoOut ? 0.5f : 1.0f);
    kWidth.setAlpha (proc.inputChannels() >= 2 ? 1.0f : 0.4f);

    const bool moves = mode != pan71::ModeStill;
    const bool cyc = moves && mode != pan71::ModeRandom;           // modes with a cycle (speed, sync, phase, loop)
    const bool sync = proc.raw (pp::Sync) > 0.5f;
    mSpeed.setAlpha (cyc && ! sync ? 1.0f : 0.4f);
    mPhase.setAlpha (cyc ? 1.0f : 0.4f);
    sSync.setAlpha (cyc ? 1.0f : 0.4f);
    sLoop.setAlpha (cyc ? 1.0f : 0.4f);
    beatsMenu.setEnabled (cyc && sync);
    beatsMenu.setAlpha (cyc && sync ? 1.0f : 0.5f);
    dirSeg.setAlpha (mode == pan71::ModeOrbit ? 1.0f : 0.4f);
    sDoppler.setAlpha (proc.raw (pp::DelayOn) > 0.5f ? 1.0f : 0.5f);
    mSpreadAmt.setAlpha (proc.raw (pp::DistSpreadOn) > 0.5f ? 1.0f : 0.4f);

    field.repaint();
    repaint (panelSpk.toNearestInt());
    repaint (juce::Rectangle<int> ((int) panelMot.getRight() - 170, (int) panelMot.getY() + 2, 160, 22));
}

void PanAudioProcessorEditor::styleChanged()
{
    fab::applyStyle();
    repaint();
    for (auto* c : getChildren())
        c->repaint();
}

void PanAudioProcessorEditor::applyModeLayout()
{
    shownMode = (int) std::lround (proc.raw (pp::Mode));
    const bool f8 = shownMode == pan71::ModeFigure8, wd = shownMode == pan71::ModeRandom;
    const bool pth = shownMode == pan71::ModeLine || shownMode == pan71::ModeSweep;
    mF8Angle.setVisible (f8); mF8Dist.setVisible (f8);
    mWanderAmt.setVisible (wd); mWanderRate.setVisible (wd); mSeed.setVisible (wd);
    mPathA.setVisible (pth); mPathB.setVisible (pth);
    repaint (panelMot.toNearestInt());
}

void PanAudioProcessorEditor::resized()
{
    ambient.setBounds (getLocalBounds());
    // header
    presetBar.setBounds (160, 7, 244, 26);
    helpButton.setBounds (408, 8, 24, 24);
    undoButton.setBounds (438, 7, 28, 26);
    redoButton.setBounds (470, 7, 28, 26);
    licenseButton.setBounds (506, 8, 130, 24);
    styleSwitch.setBounds (kW - 14 - 140, 8, 140, 24);

    field.setBounds (fieldRect);

    // motion panel
    const int mx = (int) panelMot.getX() + 12, my = (int) panelMot.getY();
    modeSeg.setBounds (mx, my + 26, 372, 22);
    mSpeed.setBounds (mx, my + 54, 176, 28);
    sSync.setBounds (mx + 184, my + 58, 108, 20);
    beatsMenu.setBounds (mx + 304, my + 54, 68, 28);
    mPhase.setBounds (mx, my + 86, 176, 28);
    sLoop.setBounds (mx + 184, my + 90, 108, 20);
    dirSeg.setBounds (mx + 304, my + 89, 68, 22);
    for (auto* c : { &mF8Angle, &mPathA })
        c->setBounds (mx, my + 122, 176, 28);
    for (auto* c : { &mF8Dist, &mPathB })
        c->setBounds (mx + 196, my + 122, 176, 28);
    mWanderAmt.setBounds (mx, my + 122, 112, 28);
    mWanderRate.setBounds (mx + 124, my + 122, 112, 28);
    mSeed.setBounds (mx + 248, my + 122, 124, 28);
    restartButton.setBounds (mx, my + 162, 84, 22);
    sRestartPlay.setBounds (mx + 96, my + 163, 190, 20);

    // options panel
    const int ox = (int) panelOpt.getX() + 12, oy = (int) panelOpt.getY();
    sCentre.setBounds (ox - 4, oy + 24, 118, 20);
    sDelay.setBounds (ox + 122, oy + 24, 112, 20);
    sDoppler.setBounds (ox + 242, oy + 24, 134, 20);
    sDistSpread.setBounds (ox - 4, oy + 49, 150, 22);
    mSpreadAmt.setBounds (ox + 156, oy + 48, 92, 24);
    distButton.setBounds (ox + 256, oy + 49, 120, 22);

    // knob strip
    for (int i = 0; i < 9; ++i)
    {
        FabKnob* knobs[9] = { &kAngle, &kDist, &kSpread, &kFocus, &kWidth, &kLfe, &kRolloff, &kMix, &kOut };
        knobs[i]->setBounds (18 + 96 * i, 494, 96, 120);
    }

    storeLink.setBounds (14, kH - 30, 240, 22);
    sPreview.setBounds (kW - 14 - 220, kH - 30, 220, 24);
}

void PanAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (fab::bg);
    grimoire::backdropWash (g, getLocalBounds().toFloat());   // (Slate: the accent deepens toward the foot)

    // ---------- Top bar ----------
    g.setColour (fab::bar);
    g.fillRect (0, 0, kW, 40);
    g.setColour (fab::border);
    g.fillRect (0, 40, kW, 1);

    if (grimoire::on())
    {
        grimoire::background (g, getLocalBounds().toFloat());
        g.setColour (fab::bar.withAlpha (0.6f));
        g.fillRect (0, 0, kW, 40);
        g.setColour (fab::border);
        g.fillRect (0, 40, kW, 1);
        grimoire::title (g, "Pan", "71", juce::Rectangle<float> (20.0f, 2.0f, 160.0f, 38.0f), 22.0f);
    }
    else
    {
        juce::AttributedString title;
        title.setJustification (juce::Justification::centredLeft);
        title.append ("PAN", fab::sans (15.0f, true), fab::text);
        title.append ("71",  fab::sans (15.0f, true), fab::blue);
        title.draw (g, juce::Rectangle<float> (20.0f, 0.0f, 120.0f, 40.0f));
    }

    // ---------- Panels ----------
    auto panel = [&g] (juce::Rectangle<float> r, const char* name)
    {
        g.setColour (fab::strip);
        grimoire::fillBox (g, r, 10.0f);
        g.setColour (fab::border);
        grimoire::drawBox (g, r.reduced (0.5f), 10.0f, 1.0f);
        caption (g, name, { r.getX() + 12.0f, r.getY() + 6.0f, r.getWidth() - 24.0f, 16.0f });
    };
    panel (panelSpk, "SPEAKERS  AND  READOUT");
    panel (panelMot, "MOTION");
    panel (panelOpt, "OPTIONS");

    // speaker level bars (kit order L R C LFE Ls Rs Lsr Rsr): the bar is the output peak, the tick the gain being applied
    {
        static const char* const names[8] = { "L", "R", "C", "LFE", "Ls", "Rs", "Lsr", "Rsr" };
        for (int c = 0; c < 8; ++c)
        {
            const float x = panelSpk.getX() + 14.0f + 28.0f * (float) c;
            const juce::Rectangle<float> r (x, panelSpk.getY() + 26.0f, 14.0f, 60.0f);
            const float f = juce::jlimit (0.0f, 1.0f, (view.outPeakDb[c] + 60.0f) / 60.0f);
            g.setColour (fab::barBg);
            g.fillRoundedRectangle (r, 1.0f);
            g.setColour (outColour (c));
            g.fillRoundedRectangle (r.withTop (r.getBottom() - std::max (2.0f, r.getHeight() * f)), 1.0f);
            const float gdb = 20.0f * std::log10 (std::max (view.gain[c], 1.0e-4f));
            const float fg = juce::jlimit (0.0f, 1.0f, (gdb + 60.0f) / 60.0f);
            g.setColour (fab::text);
            g.fillRect (r.getX() - 2.0f, r.getBottom() - r.getHeight() * fg - 1.0f, r.getWidth() + 4.0f, 2.0f);
            g.setColour (fab::dim);
            g.setFont (fab::caps (8.0f));
            fab::fitText (g, names[c], juce::Rectangle<float> (x - 7.0f, r.getBottom() + 3.0f, 28.0f, 12.0f), juce::Justification::centred);
        }

        // readouts
        const float x = panelSpk.getX() + 246.0f, w = panelSpk.getRight() - 12.0f - x;
        float y = panelSpk.getY() + 26.0f;
        auto line = [&] (const char* label, const juce::String& val)
        {
            g.setColour (fab::dim);
            g.setFont (fab::caps (8.0f));
            fab::fitText (g, label, juce::Rectangle<float> (x, y, 56.0f, 14.0f), juce::Justification::centredLeft);
            g.setColour (fab::text);
            g.setFont (fab::sans (10.0f));
            g.drawText (val, juce::Rectangle<float> (x + 44.0f, y, w - 44.0f, 14.0f), juce::Justification::centredRight, false);
            y += 15.0f;
        };
        line ("ANGLE", angleText (view.angleDeg));
        line ("DISTANCE", juce::String (view.distM, view.distM < 10.0f ? 2 : 1) + " m");
        line ("LEVEL", juce::String (view.levelDb, 1) + " dB");
        line ("DELAY", juce::String (view.delayMs, 1) + " ms");
        line ("AIR", view.airHz >= 1000.0f ? juce::String (view.airHz / 1000.0f, 1) + " kHz" : juce::String (juce::roundToInt (view.airHz)) + " Hz");
    }

    // motion status: phase bar and running / stopped
    {
        const int mode = (int) std::lround (proc.raw (pp::Mode));
        const float rx = panelMot.getRight() - 12.0f;
        const juce::Colour acc = accent();
        if (mode != pan71::ModeStill)
        {
            const juce::Rectangle<float> bar (rx - 56.0f, panelMot.getY() + 12.0f, 56.0f, 4.0f);
            g.setColour (fab::barBg);
            g.fillRoundedRectangle (bar, 1.0f);
            if (mode != pan71::ModeRandom)
            {
                g.setColour (view.moving ? acc : fab::dim);
                g.fillEllipse (bar.getX() + bar.getWidth() * juce::jlimit (0.0f, 1.0f, view.phase) - 4.0f, bar.getCentreY() - 4.0f, 8.0f, 8.0f);
            }
            g.setColour (view.moving ? fab::text : fab::dim);
            g.setFont (fab::caps (8.0f));
            fab::fitText (g, view.moving ? "MOVING" : "STOPPED", juce::Rectangle<float> (rx - 148.0f, panelMot.getY() + 6.0f, 76.0f, 14.0f), juce::Justification::centredRight);
        }

        // hints where a mode has no extra controls
        const char* hint = nullptr;
        if (mode == pan71::ModeStill) hint = "Still: the sound stays at the Angle and Distance. Pick a movement above.";
        else if (mode == pan71::ModeOrbit) hint = "Orbit: a full circle round you, at the Distance radius.";
        if (hint != nullptr)
        {
            g.setColour (fab::dim);
            g.setFont (fab::sans (9.5f));
            g.drawFittedText (hint, juce::Rectangle<float> (panelMot.getX() + 12.0f, panelMot.getY() + 122.0f, 372.0f, 28.0f).toNearestInt(), juce::Justification::centredLeft, 2, 0.9f);
        }
        else if (mode == pan71::ModeLine)
        {
            g.setColour (fab::dim);
            g.setFont (fab::sans (9.0f));
            fab::fitText (g, "a straight line from A to B: it passes closer to you mid-way", juce::Rectangle<float> (panelMot.getX() + 12.0f, panelMot.getY() + 150.0f, 372.0f, 12.0f), juce::Justification::centredLeft);
        }
    }

    // ---------- Bottom strip ----------
    g.setColour (fab::strip);
    grimoire::fillBox (g, stripRect, 10.0f);
    g.setColour (fab::border);
    grimoire::drawBox (g, stripRect.reduced (0.5f), 10.0f, 1.0f);

    struct Section { const char* name; int start; int count; juce::Colour col; };
    const Section sections[] = { { "POSITION", 0, 2, fab::blue }, { "SHAPE", 2, 3, fab::teal },
                                 { "LFE  AND  DISTANCE", 5, 2, fab::violet }, { "OUTPUT", 7, 2, fab::amber } };
    for (const auto& s : sections)
    {
        const float x0 = 18.0f + 96.0f * (float) s.start + 8.0f;
        const float x1 = 18.0f + 96.0f * (float) (s.start + s.count) - 8.0f;
        g.setColour (s.col.interpolatedWith (fab::dim, 0.35f));
        g.setFont (fab::caps (9.0f));
        g.drawText (s.name, juce::Rectangle<float> (x0, stripRect.getY() + 10.0f, x1 - x0, 16.0f), juce::Justification::centred, false);
        g.setColour (s.col.interpolatedWith (fab::strip, 0.62f));
        g.fillRect (x0, stripRect.getY() + 30.0f, x1 - x0, 1.0f);
    }

    grimoire::credit (g, juce::Rectangle<float> (260.0f, stripRect.getBottom() + 5.0f, (float) kW - 520.0f, 16.0f),   // clear of the Headphone Preview switch
                      fab::dim.withAlpha (0.8f));
}
