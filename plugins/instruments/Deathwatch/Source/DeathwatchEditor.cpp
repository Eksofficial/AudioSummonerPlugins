#include "DeathwatchEditor.h"

using namespace dw;

namespace
{
    const juce::Colour kBeetle[kBeetles] = { juce::Colour (0xffe8683f), juce::Colour (0xffbf9f5f), juce::Colour (0xff74a794), juce::Colour (0xffa892c8) };
    const char* const kHeads[] = { "FOOD", "APPETITE", "FLURRY", "LOOP", "PITCH", "LEVEL" };

    void deathwatchPalette()
    {
        auto& P = sk::rite::pal();
        P.bg = juce::Colour (0xff1f2028);
        P.panel = juce::Colour (0xff171a21);
        P.line = juce::Colour (0xff4c4d52);
        P.ink = juce::Colour (0xffe8dcbc);
        P.dim = juce::Colour (0xffa9a08c);
        P.accent = juce::Colour (0xffe8683f);
        P.accent2 = juce::Colour (0xffe8dcbc);
        P.glow = juce::Colour (0xffc23b2b);
       #ifdef SK_GRIMOIRE
        sk::rite::grimoirePalette (P.accent, P.glow);
       #endif
    }

    // a beetle's colour on a plate: deeper on parchment (the timber is dark in both looks and keeps kBeetle)
    juce::Colour plateColour (int i) { return sk::lightmode::on() ? kBeetle[i].darker (0.4f) : kBeetle[i]; }

    // a beetle seen from above, head to the right of its own frame
    void beetleShape (juce::Graphics& g, juce::Point<float> at, float angle, float s, juce::Colour c, float tap)
    {
        juce::Graphics::ScopedSaveState state (g);
        g.addTransform (juce::AffineTransform::translation (tap * s * 0.35f, 0.0f).rotated (angle).translated (at.x, at.y));
        juce::Path legs;
        for (float d : { -0.55f, 0.05f, 0.6f })
            for (float side : { -1.0f, 1.0f })
            {
                legs.startNewSubPath (d * s * 0.5f, side * s * 0.3f);
                legs.lineTo (d * s * 0.75f, side * s * 0.72f);
                legs.lineTo (d * s * 0.95f - s * 0.12f, side * s * 0.92f);
            }
        const juce::PathStrokeType line (juce::jmax (1.0f, s * 0.11f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        g.setColour (c); g.strokePath (legs, line);
        const juce::Rectangle<float> body (-s * 0.9f, -s * 0.46f, s * 1.44f, s * 0.92f);
        g.setColour (juce::Colour (0xff14100e)); g.fillEllipse (body);
        g.setColour (c); g.drawEllipse (body, juce::jmax (1.0f, s * 0.11f));
        g.drawLine (-s * 0.85f, 0.0f, s * 0.3f, 0.0f, juce::jmax (1.0f, s * 0.11f));
        g.fillEllipse (s * 0.42f + tap * s * 0.2f, -s * 0.3f, s * 0.48f, s * 0.6f);
        juce::Path feelers;
        for (float side : { -1.0f, 1.0f })
        {
            feelers.startNewSubPath (s * 0.8f, side * s * 0.14f);
            feelers.quadraticTo (s * 1.15f, side * s * 0.2f, s * 1.18f, side * s * 0.55f);
        }
        g.strokePath (feelers, line);
    }

    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        beetleShape (g, r.getCentre(), -juce::MathConstants<float>::halfPi, juce::jmin (r.getWidth(), r.getHeight()) * 0.42f, c, 0.0f);
    }

    const char* const kAbout =
        "Deathwatch: four beetles bore patterns into old wood and tap them out.\n\n"
        "Each beetle has a ring on the end of the timber and a row beside it. The Elder knocks on the beat, the Watcher taps in flurries, the Borer scrapes between and the Mite stays busy. Appetite bores more holes, Flurry turns taps into quick runs, and a Loop of another length drifts against the rest.\n\n"
        "New brood deals new patterns. Stir moves one hole. Seal a beetle to keep its pattern. Click a ring to bore or fill a hole yourself; those holes stay with that beetle's pattern. Undo takes back the settings (a hole you made comes back with a second click).\n\n"
        "Food is what they tap: a knock, a tick, a rasp, a coffin nail, sawdust, the sigil you draw, or your own recording. Feed it a sound with the button or drop a file on a beetle; it is cut into small bites at its hits and saved with your project.\n\n"
        "It plays with your project. Run plays it while the project is stopped, at the Tempo dial; under Held note it sounds only while a key is down. Omen: the last bar of every few falls silent apart from three knocks.\n\n"
        "Drag MIDI gives the taps as notes (the Elder C1, the Watcher D1, the Borer F sharp 1, the Mite A sharp 1). Click Render the loop, then drag it: stereo, 5.1 or 7.1, as the track is. On a surround track the beetles sit around the room (Spread).";

    sk::rite::Spec deathwatchSpec()
    {
        auto s = sk::rite::wide::spec ("Deathwatch", kAbout, drawMark);
        s.sub = "beetles that tap out rhythms in old wood";
        return s;
    }
}

juce::AudioProcessorEditor* DeathwatchTraits::createEditor (sk::SkProcessorBase& p)
{
    deathwatchPalette();
    return sk::rite::makeEditor<DeathwatchEditor> (static_cast<DeathwatchProcessor&> (p));
}

//==============================================================================
DeathwatchTimber::DeathwatchTimber (DeathwatchProcessor& p, DeathwatchEditor& e) : typed (p), ed (e)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setTooltip ("Click a ring to bore or fill a hole.");
    startTimerHz (30);
}

int DeathwatchTimber::ringAt (juce::Point<float> p) const
{
    const float w = (float) getWidth(), q = p.getDistanceFrom ({ w * 0.5f, w * 0.5f }) / w;
    int best = -1;
    float near = 0.043f;
    for (int i = 0; i < kBeetles; ++i)
        if (std::abs (q - kRing[i]) < near) { near = std::abs (q - kRing[i]); best = i; }
    return best;
}

void DeathwatchTimber::mouseDown (const juce::MouseEvent& e)
{
    const int bi = ringAt (e.position);
    if (bi < 0) return;
    const auto v = ed.values();
    Nest nest;
    nestFrom (v.data(), nest);
    const Beetle& b = nest.b[(size_t) bi];
    const float c = (float) getWidth() * 0.5f;
    const double a = std::atan2 (e.position.y - c, e.position.x - c) + juce::MathConstants<double>::halfPi;
    const int step = ((juce::roundToInt (a / juce::MathConstants<double>::twoPi * b.loop) % b.loop) + b.loop) % b.loop;
    Ring32 r;
    pattern (nest, bi, haveView && view.step >= 0 ? view.step / b.loop : 0, r);
    applyEdits (ed.saved().edits, nest, bi, r);
    ed.toggleHole (bi, step, ! r[(size_t) step].on);
    repaint();
}

void DeathwatchTimber::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
    Dsp::View v;
    if (typed.copyView (v))
    {
        if (! haveView || v.stepsNow != view.stepsNow) viewAt = now;
        for (int i = 0; i < kBeetles; ++i)
        {
            if (haveView && v.b[(size_t) i].taps != taps[(size_t) i])
            {
                tapAt[(size_t) i] = now;
                if (v.b[(size_t) i].lastStep >= 0 && ripples.size() < 48) ripples.push_back ({ i, v.b[(size_t) i].lastStep, now, false });
            }
            taps[(size_t) i] = v.b[(size_t) i].taps;
        }
        if (haveView && v.knocks != knocks) ripples.push_back ({ 0, 0, now, true });
        knocks = v.knocks;
        view = v;
        haveView = true;
    }
    stepsShown = haveView && view.running ? view.stepsNow + juce::jmin (0.1, now - viewAt) * view.stepsPerSecond : 0.0;
    ripples.erase (std::remove_if (ripples.begin(), ripples.end(), [now] (const Ripple& r) { return now - r.born > 0.45; }), ripples.end());
    repaint();
}

// the end grain: drawn once for the size it is shown at
void DeathwatchTimber::grain (float scale)
{
    woodScale = scale;
    const int px = juce::jmax (8, juce::roundToInt ((float) getWidth() * scale));
    wood = juce::Image (juce::Image::ARGB, px, px, true);
    juce::Graphics g (wood);
    const float w = (float) px, m = w * 0.5f;
    XorShift r (311);
    g.fillAll (juce::Colour (0xff101318));
    auto wobble = [] (float a) { return 1.0f + 0.018f * std::sin (a * 3.0f + 1.3f) + 0.012f * std::sin (a * 7.0f + 4.0f) + 0.007f * std::sin (a * 13.0f); };
    auto ring = [&] (float rad)
    {
        juce::Path p;
        for (int i = 0; i <= 180; ++i)
        {
            const float a = (float) i / 180.0f * juce::MathConstants<float>::twoPi, q = rad * wobble (a);
            const juce::Point<float> at (m + std::cos (a) * q, m + std::sin (a) * q);
            if (i == 0) p.startNewSubPath (at); else p.lineTo (at);
        }
        p.closeSubPath();
        return p;
    };
    const auto face = ring (w * 0.462f);
    g.setColour (juce::Colour (0xff2a2320)); g.fillPath (face);
    g.setColour (juce::Colour (0xff17120f)); g.strokePath (face, juce::PathStrokeType (w * 0.014f));
    for (double rad = w * 0.012; rad < w * 0.45; rad += w * (0.006 + r() * 0.011))
    {
        const float thick = (float) (0.6 + r() * w * 0.003);
        g.setColour (juce::Colour (0xffbf9f5f).withAlpha ((float) (0.045 + r() * 0.1)));
        g.strokePath (ring ((float) rad), juce::PathStrokeType (thick));
    }
    for (int k = 0; k < 7; ++k)          // checks in the old wood
    {
        double an = r() * juce::MathConstants<double>::twoPi, q = w * (0.455 - r() * 0.02);
        const double first = an;
        juce::Path crack;
        crack.startNewSubPath (m + (float) (std::cos (first) * q), m + (float) (std::sin (first) * q));
        const double stop = w * (0.2 + r() * 0.2);
        while (q > stop)
        {
            q -= w * 0.022;
            an += (r() - 0.5) * 0.09;
            crack.lineTo (m + (float) (std::cos (an) * q), m + (float) (std::sin (an) * q));
        }
        g.setColour (juce::Colour (0xff08090c).withAlpha (0.75f));
        g.strokePath (crack, juce::PathStrokeType ((float) (w * (0.001 + r() * 0.003))));
    }
    for (int k = 0; k < 2600; ++k)
    {
        const double a = r() * juce::MathConstants<double>::twoPi, q = std::sqrt (r()) * w * 0.45;
        g.setColour (r() < 0.5 ? juce::Colour (0xffe8dcbc).withAlpha (0.05f) : juce::Colours::black.withAlpha (0.25f));
        g.fillRect (m + (float) (std::cos (a) * q), m + (float) (std::sin (a) * q), 1.5f, 1.5f);
    }
    for (int i = 0; i < kBeetles; ++i)
    {
        g.setColour (kBeetle[i].withAlpha (0.27f));
        g.drawEllipse (m - w * kRing[i], m - w * kRing[i], w * kRing[i] * 2.0f, w * kRing[i] * 2.0f, scale);
    }
}

void DeathwatchTimber::paint (juce::Graphics& g)
{
    const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
    if (! wood.isValid() || std::abs (scale - woodScale) > 0.05f) grain (scale);
    const float w = (float) getWidth(), m = w * 0.5f;
    g.drawImage (wood, getLocalBounds().toFloat());

    const auto v = ed.values();
    Nest nest;
    nestFrom (v.data(), nest);
    const bool running = haveView && view.running && view.step >= 0;
    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
    auto dot = [&g] (juce::Point<float> c, float r) { g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f); };

    for (int bi = 0; bi < kBeetles; ++bi)
    {
        const Beetle& b = nest.b[(size_t) bi];
        const float rad = w * kRing[bi], alpha = b.on ? 1.0f : 0.22f;
        const int n = b.loop, pass = running ? view.step / n : 0;
        Ring32 r;
        pattern (nest, bi, pass, r);
        applyEdits (ed.saved().edits, nest, bi, r);
        auto angle = [n] (double i) { return (float) (-juce::MathConstants<double>::halfPi + i / n * juce::MathConstants<double>::twoPi); };
        auto on = [m] (float a, float q) { return juce::Point<float> (m + std::cos (a) * q, m + std::sin (a) * q); };
        for (int i = 0; i < n; ++i)
        {
            const auto at = on (angle (i), rad);
            const Hit& h = r[(size_t) i];
            if (! h.on) { g.setColour (juce::Colour (0xffa9a08c).withAlpha (0.45f * alpha)); dot (at, 1.4f); continue; }
            const float s = w * (0.008f + 0.010f * h.vel);
            g.setColour ((h.answer ? juce::Colour (0xff101318) : kBeetle[bi]).withMultipliedAlpha (alpha)); dot (at, s);
            g.setColour ((h.answer ? kBeetle[bi] : juce::Colour (0xff0b0c0f)).withMultipliedAlpha (alpha)); g.drawEllipse (at.x - s, at.y - s, s * 2.0f, s * 2.0f, 1.4f);
            if (h.burst > 1)             // the flurry: little holes trailing off
            {
                g.setColour (kBeetle[bi].withMultipliedAlpha (alpha));
                for (int k = 1; k < h.burst; ++k)
                    dot (on (angle (i) + (float) k * juce::jmin (0.045f, (float) (juce::MathConstants<double>::pi * 1.4 / n / h.burst)), rad + w * 0.024f), w * 0.0058f);
            }
        }
        const double here = running ? std::fmod (stepsShown, (double) n) : 0.0;
        const float tap = (float) juce::jmax (0.0, 1.0 - (now - tapAt[(size_t) bi]) / 0.11);
        beetleShape (g, on (angle (here), rad - w * 0.04f), angle (here) + juce::MathConstants<float>::halfPi, w * 0.022f, kBeetle[bi].withMultipliedAlpha (alpha), tap);
    }

    for (const Ripple& rp : ripples)
    {
        const float age = (float) juce::jlimit (0.0, 1.0, (now - rp.born) / 0.45);
        g.setColour (kBeetle[rp.beetle].withAlpha ((1.0f - age) * 0.7f));
        if (rp.knock) { const float q = w * (0.05f + age * 0.4f); g.drawEllipse (m - q, m - q, q * 2.0f, q * 2.0f, w * 0.012f); continue; }
        const int n = nest.b[(size_t) rp.beetle].loop;
        const double a = -juce::MathConstants<double>::halfPi + (double) rp.step / n * juce::MathConstants<double>::twoPi;
        const float q = w * (0.012f + age * 0.045f), x = m + (float) std::cos (a) * w * kRing[rp.beetle], y = m + (float) std::sin (a) * w * kRing[rp.beetle];
        g.drawEllipse (x - q, y - q, q * 2.0f, q * 2.0f, 1.4f);
    }

    // the heart of the timber: bar and beat, or the omen
    const float q = w * 0.075f;
    const bool omen = running && view.omen;
    g.setColour (juce::Colour (0xff101318)); g.fillEllipse (m - q, m - q, q * 2.0f, q * 2.0f);
    g.setColour (juce::Colour (omen ? 0xffc23b2b : 0x88bf9f5f)); g.drawEllipse (m - q, m - q, q * 2.0f, q * 2.0f, 1.4f);
    g.setColour (juce::Colour (omen ? 0xffe8683f : 0xffe8dcbc));
    const juce::String word = omen ? juce::String ("OMEN") : running ? juce::String (view.step / 16 + 1) + juce::String::fromUTF8 (" \xc2\xb7 ") + juce::String ((view.step / 4) % 4 + 1) : juce::String::fromUTF8 ("\xe2\x9c\xa0");
   #ifdef SK_GRIMOIRE
    g.setFont (sk::gm::book (omen ? 10.0f : 13.0f));
   #else
    g.setFont (sk::rite::cinzel (omen ? 9.0f : 12.0f));
   #endif
    g.drawText (word, getLocalBounds(), juce::Justification::centred, false);
}

//==============================================================================
void DeathwatchSigilPad::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xf2101318));
    g.setColour (juce::Colour (0xffbf9f5f).withAlpha (0.6f)); g.drawRect (getLocalBounds(), 1);
    g.setColour (juce::Colour (0xffe8dcbc));
   #ifdef SK_GRIMOIRE
    g.setFont (sk::gm::italic (12.0f));
   #else
    g.setFont (sk::rite::cinzel (11.0f));
   #endif
    g.drawText ("Draw a sigil from left to right: its line becomes a sound.", getLocalBounds().withHeight (50), juce::Justification::centred, false);
    g.drawText ("Done", done(), juce::Justification::centred, false);
    g.setColour (juce::Colour (0xffbf9f5f).withAlpha (0.7f)); g.drawRoundedRectangle (done(), 4.0f, 1.0f);
    const auto a = area();
    g.setColour (juce::Colour (0xff4c4d52)); g.drawHorizontalLine ((int) a.getCentreY(), a.getX(), a.getRight());
    juce::Path p;
    if (! stroke.empty())
    {
        p.startNewSubPath (stroke.front());
        for (auto& s : stroke) p.lineTo (s);
    }
    else
        for (int i = 0; i < kSigilSaved; ++i)
        {
            const juce::Point<float> at (a.getX() + a.getWidth() * (float) i / (float) (kSigilSaved - 1), a.getCentreY() - juce::jlimit (-1.0f, 1.0f, points[(size_t) i]) * a.getHeight() * 0.45f);
            if (i == 0) p.startNewSubPath (at); else p.lineTo (at);
        }
    g.setColour (juce::Colour (0xffe8683f)); g.strokePath (p, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved));
}

void DeathwatchSigilPad::mouseDown (const juce::MouseEvent& e)
{
    if (done().contains (e.position)) { setVisible (false); return; }
    stroke = { area().getConstrainedPoint (e.position) };
    repaint();
}

void DeathwatchSigilPad::mouseDrag (const juce::MouseEvent& e)
{
    if (stroke.empty()) return;
    stroke.push_back (area().getConstrainedPoint (e.position));
    repaint();
}

void DeathwatchSigilPad::mouseUp (const juce::MouseEvent&)
{
    if (stroke.size() < 4) { stroke.clear(); repaint(); return; }
    auto pts = stroke;
    std::stable_sort (pts.begin(), pts.end(), [] (juce::Point<float> a, juce::Point<float> b) { return a.x < b.x; });
    const auto a = area();
    size_t j = 0;
    for (int i = 0; i < kSigilSaved; ++i)
    {
        const float x = pts.front().x + (pts.back().x - pts.front().x) * (float) i / (float) (kSigilSaved - 1);
        while (j + 2 < pts.size() && pts[j + 1].x < x) ++j;
        const auto p = pts[j], q = pts[j + 1];
        const float u = q.x > p.x ? juce::jlimit (0.0f, 1.0f, (x - p.x) / (q.x - p.x)) : 0.0f;
        points[(size_t) i] = juce::jlimit (-1.0f, 1.0f, (a.getCentreY() - (p.y + (q.y - p.y) * u)) / (a.getHeight() * 0.5f));
    }
    stroke.clear();
    repaint();
    if (onDrawn) onDrawn (points);
}

//==============================================================================
DeathwatchDrag::DeathwatchDrag (sk::SkProcessorBase& p, int param, bool bar) : isBar (bar)
{
    setSliderStyle (bar ? juce::Slider::LinearHorizontal : juce::Slider::RotaryVerticalDrag);
    setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    setMouseDragSensitivity (160);
    setSliderSnapsToMousePosition (true);
    setTooltip (p.paramHelp (param));
    sk::help::setTipTitle (*this, juce::String (p.info (param).name));
    attachment = std::make_unique<juce::SliderParameterAttachment> (*p.state->getParameter (p.info (param).id), *this, nullptr);
    setDoubleClickReturnValue (true, p.info (param).def);
}

void DeathwatchDrag::paint (juce::Graphics& g)
{
    const auto& P = sk::rite::pal();
    const auto b = getLocalBounds().toFloat();
    if (isBar)
    {
        const float x0 = 6.0f, x1 = b.getWidth() - 6.0f, y = b.getCentreY();
        const float x = x0 + (x1 - x0) * (float) valueToProportionOfLength (getValue());
        g.setColour (P.line); g.fillRect (x0, y - 1.5f, x1 - x0, 3.0f);
        g.setColour (colour); g.fillRect (x0, y - 1.5f, x - x0, 3.0f);
        juce::Path d; d.addQuadrilateral (x, y - 5.0f, x + 5.0f, y, x, y + 5.0f, x - 5.0f, y); g.fillPath (d);
        return;
    }
    g.setColour (sk::lightmode::on() ? P.ink.withAlpha (0.07f) : P.bg.darker (0.45f)); g.fillRoundedRectangle (b.reduced (1.0f), 4.0f);
    if (sk::lightmode::on()) { g.setColour (P.ink.withAlpha (0.22f)); g.drawRoundedRectangle (b.reduced (1.0f), 4.0f, 1.0f); }
    if (isMouseOverOrDragging()) { g.setColour (colour); g.drawRoundedRectangle (b.reduced (1.0f), 4.0f, 1.0f); }
    g.setColour (P.ink);
   #ifdef SK_GRIMOIRE
    g.setFont (sk::gm::book (13.0f));
   #else
    g.setFont (sk::rite::mono (11.0f, 0.0f));
   #endif
    const int v = juce::roundToInt (getValue());
    g.drawText ((getMinimum() < 0.0 && v > 0 ? "+" : "") + juce::String (v), getLocalBounds(), juce::Justification::centred, false);
}

//==============================================================================
DeathwatchRow::DeathwatchRow (DeathwatchProcessor& p, DeathwatchEditor& e, int b)
    : typed (p), ed (e), beetle (b),
      appetite (p, beetleParam (b, bAppetite), false), flurry (p, beetleParam (b, bFlurry), false),
      loop (p, beetleParam (b, bLoop), false), tune (p, beetleParam (b, bTune), false), level (p, beetleParam (b, bLevel), true)
{
    for (auto* s : { &appetite, &flurry, &loop, &tune, &level }) { addAndMakeVisible (*s); }
    setRepaintsOnMouseActivity (true);
    setTooltip ("The diamond wakes or stills this beetle. Seal keeps its pattern. The middle button is what it eats.");
}

void DeathwatchRow::resized()
{
    // the columns, from the row's left edge (the row starts at x 382 of the window)
    appetite.setBounds (200, 10, 42, 26);
    flurry.setBounds (250, 10, 42, 26);
    loop.setBounds (298, 10, 38, 26);
    tune.setBounds (340, 10, 36, 26);
    level.setBounds (382, 10, 86, 26);
}

void DeathwatchRow::refresh()
{
    const auto now = juce::String (juce::roundToInt (typed.getParam (beetleParam (beetle, bOn)))) + juce::String (juce::roundToInt (typed.getParam (beetleParam (beetle, bSeal))))
                   + juce::String (juce::roundToInt (typed.getParam (beetleParam (beetle, bFood)))) + ed.fedName (beetle);
    if (now != shown) { shown = now; repaint(); }
}

void DeathwatchRow::paint (juce::Graphics& g)
{
    const auto& P = sk::rite::pal();
    const bool awake = typed.getParam (beetleParam (beetle, bOn)) > 0.5f, sealed = typed.getParam (beetleParam (beetle, bSeal)) > 0.5f;
    const auto c = plateColour (beetle);
    for (auto* s : { &appetite, &flurry, &loop, &tune, &level }) s->colour = c;
    juce::Path d; d.addQuadrilateral (11.0f, 18.0f, 16.0f, 23.0f, 11.0f, 28.0f, 6.0f, 23.0f);
    g.setColour (c);
    if (awake) g.fillPath (d); else g.strokePath (d, juce::PathStrokeType (1.2f));
   #ifdef SK_GRIMOIRE
    g.setFont (sk::gm::book (14.0f));
   #else
    g.setFont (sk::rite::cinzel (12.0f));
   #endif
    g.setColour (c.withMultipliedAlpha (awake ? 1.0f : 0.45f));
    g.drawText (kBeetleNames[beetle], 22, 5, 86, 20, juce::Justification::centredLeft, false);
   #ifdef SK_GRIMOIRE
    g.setFont (sk::gm::italic (10.5f));
   #else
    g.setFont (sk::rite::mono (9.0f, 0.0f));
   #endif
    g.setColour (sealed ? P.ink : P.dim);
    g.drawText (sealed ? "sealed" : "seal", 22, 25, 60, 16, juce::Justification::centredLeft, false);

    const int food = juce::jlimit (0, kFoods - 1, juce::roundToInt (typed.getParam (beetleParam (beetle, bFood))));
    juce::String word = kFoodNames[food];
    if (food == fOwn && ed.fedName (beetle).isNotEmpty()) word = ed.fedName (beetle);
    const auto f = foodRect().toFloat();
   #ifdef SK_GRIMOIRE
    sk::gm::key (g, f, false, isMouseOver() && foodRect().contains (getMouseXYRelative()));
    g.setFont (sk::gm::book (12.0f));
   #else
    g.setColour (P.line); g.drawRoundedRectangle (f, 4.0f, 1.0f);
    g.setFont (sk::rite::mono (10.0f, 0.0f));
   #endif
    g.setColour (P.ink);
    g.drawFittedText (word, foodRect().reduced (5, 0), juce::Justification::centred, 1, 0.8f);
}

void DeathwatchRow::mouseDown (const juce::MouseEvent& e)
{
    if (foodRect().contains (e.getPosition())) { ed.chooseFood (beetle, *this); return; }
    if (e.x > 100) return;
    const int which = e.y >= 26 && e.x >= 20 ? bSeal : bOn;
    const int i = beetleParam (beetle, which);
    typed.setParamFromUi (i, typed.getParam (i) > 0.5f ? 0.0f : 1.0f);
    repaint();
}

//==============================================================================
void DeathwatchWoods::paint (juce::Graphics& g)
{
    const auto& P = sk::rite::pal();
    static const char* const about[4] = { "warm and solid", "deep and hollow", "dry and close", "small and bright" };
    static constexpr float sx[4] = { 1.0f, 1.15f, 1.0f, 0.85f }, sy[4] = { 0.9f, 0.9f, 0.55f, 0.9f };
    const int now = juce::roundToInt (typed.getParam (pWood));
    const float w = ((float) getWidth() - 24.0f) / 4.0f, h = (float) getHeight();
    for (int i = 0; i < 4; ++i)
    {
        const juce::Rectangle<float> r ((float) i * (w + 8.0f), 0.0f, w, h - 2.0f);
        const bool on = i == now, over = isMouseOver() && getMouseXYRelative().x * 4 / juce::jmax (1, getWidth()) == i;
       #ifdef SK_GRIMOIRE
        sk::gm::panel (g, r, 6.0f, juce::Colour (on ? sk::gm::theme().card : sk::gm::theme().panel), on || over ? 0.95f : 0.45f, 0.16f, on ? P.accent : juce::Colour(), false);
       #else
        sk::rite::wide::plate (g, r, {});
       #endif
        g.setColour (on ? P.accent : P.dim);
        for (float q = 4.0f; q < 17.0f; q += 3.4f)
            g.drawEllipse (r.getX() + 28.0f - q * sx[i], r.getCentreY() - q * sy[i], q * sx[i] * 2.0f, q * sy[i] * 2.0f, 1.0f);
        g.setColour (on ? P.ink : P.dim);
       #ifdef SK_GRIMOIRE
        g.setFont (sk::gm::book (14.5f));
       #else
        g.setFont (sk::rite::cinzel (13.0f));
       #endif
        g.drawText (kWoodNames[i], r.withTrimmedLeft (56.0f).withTrimmedTop (6.0f).withHeight (20.0f), juce::Justification::centredLeft, false);
        g.setColour (P.dim);
       #ifdef SK_GRIMOIRE
        g.setFont (sk::gm::italic (10.5f));
       #else
        g.setFont (sk::rite::mono (9.0f, 0.0f));
       #endif
        g.drawText (about[i], r.withTrimmedLeft (56.0f).withTrimmedTop (26.0f).withHeight (16.0f), juce::Justification::centredLeft, false);
    }
}

//==============================================================================
DeathwatchEditor::DeathwatchEditor (DeathwatchProcessor& p)
    : sk::rite::wide::Window (p, deathwatchSpec()), typed (p), woods (p), timber (p, *this)
{
    readKept();
    // what shapes everything, across the top
    at (woods, { 20, 72, 840, 50 });
    at (heads[0], { 22, 134, 40, 24 });
    auto* starts = choice (pStart, { 62, 134, 190, 24 }, true);
    starts->names = { "TRANSPORT", "HELD NOTE" };
    tempo = level (pTempo, "Tempo", { 262, 134, 150, 24 }, 46);
    at (heads[1], { 424, 134, 56, 24 });
    choice (pPhrase, { 482, 134, 128, 24 }, false);
    at (heads[2], { 624, 134, 46, 24 });
    auto* omen = choice (pOmen, { 672, 134, 188, 24 }, true);
    omen->names = { "NEVER", "4", "8", "16" };

    at (timber, { 20, 176, DeathwatchTimber::kSide, DeathwatchTimber::kSide });
    addChildComponent (pad);
    pad.setBounds (20, 176, DeathwatchTimber::kSide, DeathwatchTimber::kSide);
    pad.onDrawn = [this] (const std::array<float, kSigilSaved>& pts)
    {
        for (int i = 0; i < kSigilN; ++i)
            kept.sigil[(size_t) i] = 0.5f * (pts[(size_t) (i / 2)] + pts[(size_t) juce::jmin (kSigilSaved - 1, (i + 1) / 2)]);
        kept.hasSigil = true;
        putKept();
    };

    // the nest, a row a beetle
    plateAt ({ 376, 176, 484, 232 }, "THE NEST");
    for (int i = 0; i < kBeetles; ++i)
    {
        rows[(size_t) i] = std::make_unique<DeathwatchRow> (p, *this, i);
        at (*rows[(size_t) i], { 382, 204 + i * 49, 472, DeathwatchRow::kHeight });
    }

    // the dials of the whole nest
    plateAt ({ 376, 418, 484, 100 }, {});
    const std::pair<int, const char*> dials[] = { { pAnswer, "Answer" }, { pRestless, "Restless" }, { pSwing, "Swing" }, { pStray, "Stray" },
                                                  { pHollow, "Hollow" }, { pCrypt, "Crypt" }, { pRot, "Rot" }, { pVolume, "Level" } };
    for (int i = 0; i < 8; ++i) dial (dials[i].first, dials[i].second, 408 + i * 60, 424, 58);

    // the buttons, and what you drag out
    flip ("RUN", pRun, { 20, 528, 80, 36 });
    key ("NEW BROOD", { 106, 528, 112, 36 }, [this] { newBrood(); }, "New patterns for every beetle that is not sealed.");
    key ("STIR", { 224, 528, 64, 36 }, [this] { stir(); }, "Move one hole for every awake beetle that is not sealed.");
    key (juce::String::fromUTF8 ("KNOCK \xc3\x97" "3"), { 294, 528, 92, 36 }, [this] { typed.sendCommand (cmdKnock); }, "Three knocks, now.");
    key ("FEED A SOUND", { 398, 528, 140, 36 }, [this]
    {
        juce::StringArray who;
        for (int i = 0; i < kBeetles; ++i) who.add (juce::String ("Feed ") + kBeetleNames[i]);
        sk::rite::openList (timber, who, -1, [this] (int i) { browse (i); });
    }, "Load a recording for a beetle to eat (or drop a file on the beetle).");
    at (midiChip, { 550, 528, 148, 36 });
    at (loopChip, { 710, 528, 150, 36 });
    midiChip.readyText = "Drag MIDI";
    midiChip.files = [o = out] { std::lock_guard<std::mutex> l (o->m); return o->midi.existsAsFile() ? std::vector<juce::File> { o->midi } : std::vector<juce::File>(); };
    midiChip.onDragged = [o = out] (const std::vector<juce::File>& f) { std::lock_guard<std::mutex> l (o->m); for (auto& q : f) o->dragged.addIfNotAlreadyThere (q.getFullPathName()); };
    midiChip.setTooltip ("Drag the taps into your project as MIDI notes, one for each beetle. Right-click to save a copy.");
    loopChip.busyText = "Rendering";
    loopChip.readyText = "Render the loop";
    loopChip.files = [o = out] { std::lock_guard<std::mutex> l (o->m); return o->loop.existsAsFile() ? std::vector<juce::File> { o->loop } : std::vector<juce::File>(); };
    loopChip.busy = [this] { return renderer.busy(); };
    loopChip.onClick = [this] { renderLoop(); };
    loopChip.onDragged = midiChip.onDragged;
    loopChip.setTooltip ("Click to render the loop, then drag it into your project: stereo, 5.1 or 7.1, as the track is.");

    // set once
    setting (pSpread);
    setting (p.lfeParam(), "LFE send");
    outputSettings();
   #ifdef SK_GRIMOIRE
    enableLightMode ([] { deathwatchPalette(); });
   #endif
    finish();
}

DeathwatchEditor::~DeathwatchEditor()
{
    renderer.stop();
    std::lock_guard<std::mutex> l (out->m);
    for (auto& f : out->written) if (! out->dragged.contains (f)) juce::File (f).deleteFile();
}

std::vector<float> DeathwatchEditor::values() const
{
    std::vector<float> v ((size_t) kNumParams);
    for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = typed.getParam (i);
    return v;
}

// the holes and the sigil live in the engine's saved text; the window keeps a copy it can read and change
void DeathwatchEditor::readKept()
{
    const auto text = typed.extraNow();
    if (text == keptText) return;
    keptText = text;
    parseSaved (text, kept);
    if (! kept.hasSigil) defaultSigil (kept.sigil);
    timber.repaint();
}

void DeathwatchEditor::putKept()
{
    keptText = savedText (kept);
    typed.putExtra (keptText);
}

void DeathwatchEditor::toggleHole (int beetle, int step, bool bore)
{
    readKept();
    setHole (kept, beetle, juce::roundToInt (typed.getParam (beetleParam (beetle, bSeed))), step, bore);
    putKept();
}

void DeathwatchEditor::newBrood()
{
    auto& r = juce::Random::getSystemRandom();
    for (int i = 0; i < kBeetles; ++i)
        if (typed.getParam (beetleParam (i, bSeal)) < 0.5f)
        {
            typed.setParamFromUi (beetleParam (i, bSeed), (float) (1 + r.nextInt (9999)));
            typed.setParamFromUi (beetleParam (i, bStir), 0.0f);
        }
}

void DeathwatchEditor::stir()
{
    for (int i = 0; i < kBeetles; ++i)
        if (typed.getParam (beetleParam (i, bSeal)) < 0.5f && typed.getParam (beetleParam (i, bOn)) > 0.5f)
            typed.setParamFromUi (beetleParam (i, bStir), (float) juce::jmin (999, juce::roundToInt (typed.getParam (beetleParam (i, bStir))) + 1));
}

void DeathwatchEditor::chooseFood (int beetle, juce::Component& anchor)
{
    juce::StringArray names;
    for (auto* n : kFoodNames) names.add (n);
    names.set (fOwn, "Your sound...");
    names.set (fSigil, "Your sigil (draw it)");
    const int now = juce::roundToInt (typed.getParam (beetleParam (beetle, bFood)));
    sk::rite::openList (anchor, names, now, [this, beetle] (int i)
    {
        typed.setParamFromUi (beetleParam (beetle, bFood), (float) i);
        if (i == fSigil)
        {
            readKept();
            std::array<float, kSigilSaved> pts;
            for (int k = 0; k < kSigilSaved; ++k) pts[(size_t) k] = kept.sigil[(size_t) (k * 2)];
            pad.show (pts);
        }
        if (i == fOwn) browse (beetle);
    });
}

void DeathwatchEditor::browse (int beetle)
{
    chooser = std::make_unique<juce::FileChooser> (juce::String ("A sound for ") + kBeetleNames[beetle], juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [safe = juce::Component::SafePointer<DeathwatchEditor> (this), beetle] (const juce::FileChooser& c)
                          {
                              if (safe != nullptr && c.getResult().existsAsFile()) safe->feed (beetle, c.getResult());
                          });
}

void DeathwatchEditor::feed (int beetle, const juce::File& f)
{
    juce::String error;
    if (! sk::render::loadFileToSlot (typed, f, beetle, kSlotSeconds, error)) { say (error); return; }
    typed.state->state.setProperty ("fed" + juce::String (beetle), f.getFileNameWithoutExtension(), nullptr);
    typed.setParamFromUi (beetleParam (beetle, bFood), (float) fOwn);
    say (juce::String (kBeetleNames[beetle]) + " is eating " + f.getFileName() + ".");
}

// the plates, and the names of the nest's columns beside its title
void DeathwatchEditor::paint (juce::Graphics& g)
{
    sk::rite::wide::Window::paint (g);
    static constexpr int centre[] = { 530, 603, 653, 699, 740, 807 };
    g.setColour (sk::rite::pal().dim);
    g.setFont (sk::rite::cinzel (8.5f).withExtraKerningFactor (0.04f));
    for (int i = 0; i < 6; ++i) g.drawText (kHeads[i], centre[i] - 30, 184, 60, 16, juce::Justification::centred, false);
}

void DeathwatchEditor::filesDropped (const juce::StringArray& files, int x, int y)
{
    int bi = -1;
    for (int i = 0; i < kBeetles; ++i) if (rows[(size_t) i]->getBounds().contains (x, y)) bi = i;
    if (bi < 0 && timber.getBounds().contains (x, y)) bi = timber.ringAt ((juce::Point<int> (x, y) - timber.getPosition()).toFloat());
    if (bi < 0) bi = kBeetles - 1;                                   // anywhere else: the Mite
    for (auto& path : files)
        if (sk::render::isAudioFile (path)) { feed (bi, juce::File (path)); break; }
}

juce::uint64 DeathwatchEditor::soundHash() const
{
    juce::uint64 h = 1469598103934665603ULL;
    auto mix = [&h] (juce::uint64 v) { h = (h ^ v) * 1099511628211ULL; };
    for (int i = 0; i < kNumParams; ++i) mix ((juce::uint64) juce::roundToInt (typed.getParam (i) * 100.0f) + 1000000);
    for (char c : keptText) mix ((juce::uint64) (unsigned char) c);
    for (int i = 0; i < kBeetles; ++i) mix ((juce::uint64) fedName (i).hashCode64());
    mix ((juce::uint64) juce::roundToInt (typed.hostBpm.load() * 100.0));
    mix ((juce::uint64) typed.getOutputMode());
    return h;
}

void DeathwatchEditor::writeMidi()
{
    const auto bytes = midiBytes (values(), keptText, typed.hostBpm.load());
    const auto f = sk::render::renderFolder ("Deathwatch").getChildFile ("Deathwatch taps " + juce::String (++renderNo) + ".mid");
    f.getParentDirectory().createDirectory();
    if (! f.replaceWithData (bytes.data(), bytes.size())) return;
    std::lock_guard<std::mutex> l (out->m);
    out->written.add (f.getFullPathName());
    out->midi = f;
}

void DeathwatchEditor::renderLoop()
{
    LoopJob j;
    j.params = values();
    j.extra = keptText;
    typed.readMemory (j.memAudio, j.memMeta);
    j.sr = typed.engineSampleRate() > 1000.0 ? typed.engineSampleRate() : 48000.0;
    j.bpm = typed.hostBpm.load();
    j.lfe = typed.getParam (typed.lfeParam()) / 100.0;
    j.mode = (sk::OutMode) typed.getOutputMode();
    if (j.mode == sk::OutMode::binaural) j.mode = sk::OutMode::stereo;
    const auto hash = soundHash();
    const auto file = sk::render::renderFolder ("Deathwatch").getChildFile ("Deathwatch loop " + juce::String (++renderNo) + ".wav");
    renderer.request ([j, file, hash, o = out] (juce::File& made, const std::atomic<bool>& cancel)
    {
        const auto audio = dw::renderLoop (j, &cancel);
        if (audio.empty()) return false;
        const int nc = channelsOf (j.mode), n = (int) audio.size() / nc;
        juce::AudioBuffer<float> buf (nc, n);
        for (int c = 0; c < nc; ++c)
            for (int i = 0; i < n; ++i) buf.setSample (c, i, audio[(size_t) (i * nc + c)]);
        file.getParentDirectory().createDirectory();
        file.deleteFile();
        std::unique_ptr<juce::OutputStream> os (file.createOutputStream().release());
        if (os == nullptr) return false;
        juce::WavAudioFormat wav;
        // the channel mask says which speaker is which. 7.1 in a WAV is rears then sides, which JUCE names "surround" and "surround side"
        // (its own create7point1 cannot be written, and a bare count of 8 gives the SDDS speakers)
        using Set = juce::AudioChannelSet;
        const auto set = nc == 8 ? Set::channelSetWithChannels ({ Set::left, Set::right, Set::centre, Set::LFE, Set::leftSurround, Set::rightSurround, Set::leftSurroundSide, Set::rightSurroundSide })
                       : nc == 6 ? Set::create5point1() : Set::stereo();
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), j.sr, set, 24, {}, 0));   // (the channel mask says which speaker is which)
        if (w == nullptr) return false;
        os.release();
        if (! w->writeFromAudioSampleBuffer (buf, 0, n)) return false;
        w.reset();
        std::lock_guard<std::mutex> l (o->m);
        o->written.add (file.getFullPathName());
        o->loop = file;
        o->loopHash = hash;
        made = file;
        return true;
    });
}

void DeathwatchEditor::follow()
{
    readKept();
    for (auto& r : rows) r->refresh();
    woods.repaint();
    const bool playing = typed.hostPlaying.load();
    if (tempo != nullptr) sk::rite::wide::setEnabledLook (*tempo, ! playing);
    const auto h = soundHash();
    if (h != midiHash && ! sk::rite::wide::mouseHeld()) { midiHash = h; writeMidi(); }
    bool have = false, same = false;
    { std::lock_guard<std::mutex> l (out->m); have = out->loop.existsAsFile(); same = have && out->loopHash == h; }
    loopChip.readyText = ! have ? "Render the loop" : same ? "Drag the loop" : "Render again";
    midiChip.repaint(); loopChip.repaint();
    if (msgTicks > 0 && --msgTicks == 0) msg.clear();
    if (++ticks % 3 == 0) repaint (0, getHeight() - 80, getWidth() / 2, 30);   // the status line
}

void DeathwatchEditor::status (juce::String& s)
{
    s = msg.isNotEmpty() ? msg : juce::String ("Click a ring to bore or fill a hole. Drop a sound on a beetle.");
}

void DeathwatchEditor::footer (juce::String& left, juce::String& right)
{
    juce::ignoreUnused (left);
    const int m = typed.getOutputMode();
    right = m == (int) sk::OutMode::surround71 ? "7.1" : m == (int) sk::OutMode::surround51 ? "5.1" : "Stereo";
}
