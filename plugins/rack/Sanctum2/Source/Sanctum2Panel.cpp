#include "Sanctum2Panel.h"
#include <cmath>
#include <algorithm>
#include <complex>

namespace snc::ui
{
    namespace
    {
        constexpr float kPi = juce::MathConstants<float>::pi, kSweep = 0.75f * kPi;
        juce::Path arc (juce::Point<float> c, float r, float a, float b)
        {
            juce::Path p;
            if (std::abs (b - a) > 0.002f) p.addCentredArc (c.x, c.y, r, r, 0.0f, juce::jmin (a, b), juce::jmax (a, b), true);
            return p;
        }
        void ink (juce::Graphics& g, const juce::Path& p, juce::Colour col, float w) { g.setColour (col); g.strokePath (p, { w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded }); }
        void line (juce::Graphics& g, float x0, float y0, float x1, float y1, juce::Colour col, float w) { juce::Path p; p.startNewSubPath (x0, y0); p.lineTo (x1, y1); ink (g, p, col, w); }
        void say (juce::Graphics& g, const juce::String& t, juce::Font f, juce::Rectangle<float> r, juce::Colour col, juce::Justification j = juce::Justification::centred)
        {
            const float w = juce::GlyphArrangement::getStringWidth (f, t);
            if (w > r.getWidth()) f.setHorizontalScale (juce::jmax (0.72f, r.getWidth() / w));
            g.setFont (f); g.setColour (col); g.drawText (t, r, j, false);
        }
        float logScale (float x, float hi) { return juce::jlimit (0.0f, 1.0f, std::log1p (juce::jmax (0.0f, x)) / std::log1p (hi)); }
    }

    //==============================================================================
    Knob::Knob (Sanctum2Processor& p, int prm, const Look& l, juce::String nm, float r, bool tall)
        : proc (p), index (prm), info (kParams[prm]), lk (l), name (std::move (nm)), rad (r), isTall (tall)
    {
        rp = dynamic_cast<juce::RangedAudioParameter*> (proc.state->getParameter (info.id));
        kind = info.kind == 2 ? choose : info.kind == 1 ? flip : r > 40.0f ? dial : r < 0.0f ? fader : turn;
        hand = live = proc.getParam (index);
        setMouseCursor (kind == flip || kind == choose ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::UpDownResizeCursor);
        juce::String tip = info.name;
        if (const char* h = snc::help (prm)) if (*h != 0) tip << "\n" << h;
        setTooltip (tip);
    }

    void Knob::show (float h, float l, bool m)
    {
        if (std::abs (h - hand) < 1.0e-5f && std::abs (l - live) < (info.hi - info.lo) * 0.0015f && m == isMoved) return;
        hand = h; live = l; isMoved = m;
        repaint();
    }

    void Knob::drawTurn (juce::Graphics& g, juce::Point<float> c, float r, bool ring)
    {
        const float v = n (hand), a = -kSweep + 2.0f * kSweep * v, from = info.signedDisplay ? -kSweep + 2.0f * kSweep * n (0.0f) : -kSweep;
        const bool d = kind == dial;
        const float rr = d ? r + 11.0f : shoe ? r + 14.0f : r + 5.5f, w = d ? 6.0f : shoe ? 10.0f : 2.8f;
        if (ring)
        {
            ink (g, arc (c, rr, -kSweep, kSweep), lk.g.withAlpha (0.28f), w);
            ink (g, arc (c, rr, from, a), lk.a, w);
        }
        g.setColour (lk.k.brighter (over ? 0.10f : 0.0f)); g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
        g.setColour (aimed ? c::ember : lk.g); g.drawEllipse (c.x - r, c.y - r, 2 * r, 2 * r, aimed ? 3.0f : 1.4f);
        const float s = std::sin (a), k = -std::cos (a);
        line (g, c.x + s * r * 0.38f, c.y + k * r * 0.38f, c.x + s * r * 0.82f, c.y + k * r * 0.82f, lk.m, d ? 3.0f : 2.2f);
        if (isMoved)   // where the movers have it now
        {
            const float b = -kSweep + 2.0f * kSweep * n (live), rm = r < 15.0f ? rr : rr + w * 0.5f + (d ? 4.5f : 3.4f);   // (a small knob has no room outside its ring)
            ink (g, arc (c, rm, a, b), c::ember.withAlpha (0.75f), 1.6f);
            g.setColour (c::ember); g.fillEllipse (juce::Rectangle<float> (d ? 8.0f : 6.0f, d ? 8.0f : 6.0f).withCentre ({ c.x + std::sin (b) * rm, c.y - std::cos (b) * rm }));
        }
    }

    void Knob::paint (juce::Graphics& g)
    {
        const auto b = getLocalBounds().toFloat();
        const auto shown = formatValue (info, isMoved ? live : hand);
        if (kind == dial)
        {
            const juce::Point<float> c (b.getCentreX(), 62.0f);
            drawTurn (g, c, rad, true);
            const auto t = info.unit[0] != 0 ? shown : (info.signedDisplay && hand > 0.5f ? "+" : "") + juce::String (juce::roundToInt (isMoved ? live : hand));
            say (g, t, serif (23.0f), { 0.0f, 117.0f, b.getWidth(), 26.0f }, over ? lk.i : lk.a);
            return;
        }
        const float labY = isTall ? b.getHeight() - 37.0f : b.getHeight() - 31.0f;
        const juce::Point<float> c (b.getCentreX(), isTall ? (labY + 2.0f) * 0.5f + 1.0f : labY * 0.5f + 1.0f);
        const auto labF = plainCaption ? plain (13.0f) : caps (isTall ? 12.5f : 11.5f);
        say (g, name, labF, { 1.0f, labY, b.getWidth() - 2.0f, 16.0f }, lk.i);
        if (! words_around()) say (g, shown, plain (isTall ? 13.0f : 12.5f), { 0.0f, labY + 15.0f, b.getWidth(), 16.0f }, isMoved ? c::ember.brighter (lk.paper ? 0.0f : 0.25f) : over ? lk.i : lk.g.brighter (lk.paper ? 0.0f : 0.12f));
        if (kind == turn) { drawTurn (g, c, rad, true); return; }
        if (kind == fader)
        {
            const float top = 10.0f, h = labY - 18.0f, x = c.x - 3.0f, y = top + h * (1.0f - n (hand)), z = top + h * (1.0f - (info.signedDisplay ? n (0.0f) : 0.0f));
            for (int i = 0; i <= 8; ++i) line (g, x + 11.0f, top + h * (float) i / 8.0f, x + (i % 4 ? 14.0f : 18.0f), top + h * (float) i / 8.0f, lk.g.withAlpha (0.6f), 1.0f);
            g.setColour (lk.d); g.fillRoundedRectangle (x - 3.0f, top, 6.0f, h, 3.0f);
            g.setColour (lk.a); g.fillRoundedRectangle (x - 3.0f, juce::jmin (y, z), 6.0f, std::abs (y - z), 2.0f);
            if (isMoved) { const float yl = top + h * (1.0f - n (live)); g.setColour (c::ember); g.fillEllipse (x - 17.0f, yl - 3.0f, 6.0f, 6.0f); }
            g.setColour (over ? lk.m.brighter (0.2f) : lk.m); g.fillRoundedRectangle (x - 10.0f, y - 6.0f, 20.0f, 12.0f, 3.0f);
            if (aimed) { g.setColour (c::ember); g.drawRoundedRectangle (x - 12.0f, y - 8.0f, 24.0f, 16.0f, 4.0f, 2.5f); }
            line (g, x - 7.0f, y, x + 7.0f, y, lk.k, 1.5f);
            return;
        }
        if (kind == flip)
        {
            const bool on = hand > 0.5f;
            const auto r = juce::Rectangle<float> (34.0f, 18.0f).withCentre (c);
            g.setColour (on ? lk.a : lk.k); g.fillRoundedRectangle (r, 9.0f);
            g.setColour (over ? lk.i : lk.g); g.drawRoundedRectangle (r, 9.0f, 1.3f);
            g.setColour (on ? lk.k : lk.m); g.fillEllipse (juce::Rectangle<float> (12.0f, 12.0f).withCentre ({ c.x + (on ? 8.0f : -8.0f), c.y }));
            return;
        }
        // a chooser: a bar on a disc, a tick for each choice, or their names around it
        const int count = info.numChoices, now = juce::jlimit (0, count - 1, juce::roundToInt (hand));
        const float span = words ? 2.1f : juce::jmin (kSweep, 0.42f * (float) (count - 1));
        auto angle = [&] (int i) { return count > 1 ? -span + 2.0f * span * (float) i / (float) (count - 1) : 0.0f; };
        const float r = words ? 21.0f : rad;
        const auto cc = words ? juce::Point<float> (c.x, c.y + 6.0f) : c;
        for (int i = 0; i < count; ++i)
        {
            const float a = angle (i), s = std::sin (a), k = -std::cos (a);
            if (words)
            {
                const auto f = i == now ? strong (13.0f) : plain (13.0f);
                const auto rc = juce::Rectangle<float> (54.0f, 16.0f).withCentre ({ cc.x + s * (r + 27.0f), cc.y + k * (r + 16.0f) });
                say (g, info.choices[i], f, rc, i == now ? lk.a : lk.i.withAlpha (0.75f));
            }
            else line (g, cc.x + s * (r + 4.0f), cc.y + k * (r + 4.0f), cc.x + s * (r + 7.5f), cc.y + k * (r + 7.5f), i == now ? lk.a : lk.g.withAlpha (0.6f), i == now ? 2.6f : 1.3f);
        }
        g.setColour (lk.k.brighter (over ? 0.1f : 0.0f)); g.fillEllipse (cc.x - r, cc.y - r, 2 * r, 2 * r);
        g.setColour (lk.g); g.drawEllipse (cc.x - r, cc.y - r, 2 * r, 2 * r, 1.4f);
        juce::Path bar; bar.addRoundedRectangle (-3.0f, -r * 0.88f, 6.0f, r * 1.6f, 3.0f);
        g.setColour (lk.m); g.fillPath (bar, juce::AffineTransform::rotation (angle (now)).translated (cc.x, cc.y));
    }

    void Knob::mouseDown (const juce::MouseEvent& e)
    {
        didDrag = false;
        if (rp == nullptr) return;
        if (e.mods.isPopupMenu())
        {
            juce::PopupMenu m;
            m.addSectionHeader (info.name);
            if (kind == choose) for (int i = 0; i < info.numChoices; ++i) m.addItem (1000 + i, info.choices[i], true, i == juce::roundToInt (proc.getParam (index)));
            else m.addItem (999, "Put it back to " + formatValue (info, info.def));
            if (canMove() && onMenu) onMenu (m);
            m.setLookAndFeel (&getLookAndFeel());
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [safe = juce::Component::SafePointer<Knob> (this)] (int r)
            {
                if (safe == nullptr || r <= 0) return;
                if (r >= 1000) safe->proc.setParamFromUi (safe->index, (float) (r - 1000));
                else if (r == 999) safe->proc.setParamFromUi (safe->index, safe->info.def);
                else if (safe->onMenuPick) safe->onMenuPick (r);
            });
            return;
        }
        if (kind == flip) return;
        start = rp->getValue();
        dragging = true;
        rp->beginChangeGesture();
    }
    void Knob::mouseDrag (const juce::MouseEvent& e)
    {
        if (! dragging || rp == nullptr) return;
        const float d = (float) (e.getDistanceFromDragStartX() * (kind == fader ? 0 : 1) - e.getDistanceFromDragStartY());
        if (std::abs (d) < 3.0f && ! didDrag) return;
        didDrag = true;
        if (kind == choose) { rp->setValueNotifyingHost (rp->convertTo0to1 ((float) juce::jlimit (0, info.numChoices - 1, juce::roundToInt (rp->convertFrom0to1 (start) + d / 18.0f)))); return; }
        const float travel = kind == fader ? juce::jmax (40.0f, (float) getHeight() - 55.0f) : 210.0f;
        rp->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, start + d / (travel * (e.mods.isShiftDown() ? 5.0f : 1.0f))));
    }
    void Knob::mouseUp (const juce::MouseEvent& e)
    {
        if (dragging) { rp->endChangeGesture(); dragging = false; }
        if (e.mods.isPopupMenu() || didDrag || ! getLocalBounds().contains (e.getPosition())) return;
        if (kind == flip) proc.setParamFromUi (index, proc.getParam (index) > 0.5f ? 0.0f : 1.0f);
        if (kind == choose && words)   // a click on a name takes it
        {
            const float labY = (float) getHeight() - 37.0f;
            const juce::Point<float> c ((float) getWidth() * 0.5f, (labY + 2.0f) * 0.5f + 7.0f);
            if (e.position.getDistanceFrom (c) > 23.0f)
            {
                const float a = std::atan2 (e.position.x - c.x, c.y - e.position.y);
                proc.setParamFromUi (index, (float) juce::jlimit (0, info.numChoices - 1, juce::roundToInt ((a + 2.1f) / 4.2f * (float) (info.numChoices - 1))));
                return;
            }
        }
        if (kind == choose) proc.setParamFromUi (index, (float) ((juce::roundToInt (proc.getParam (index)) + 1) % info.numChoices));
    }
    void Knob::mouseDoubleClick (const juce::MouseEvent&)
    {
        if (kind != choose && kind != flip) proc.setParamFromUi (index, info.def);
    }

    //==============================================================================
    void Hero::tick (const Now& now, int stage, const float* eff)
    {
        const bool on = now.view.card[stage] == id && now.view.on[stage] > 0.0f && eff[moduleRange (id).first] > 0.5f;
        float want[4] {};
        const float* q = now.view.mod[id];
        if (on) switch (id)
        {
            case mUndertow:  want[0] = juce::jlimit (0.0f, 1.0f, (q[0] + 12.0f) / 24.0f); want[1] = q[1]; break;
            case mBinding: case mShackle: case mCovenant: want[0] = logScale (q[0], 20.0f); break;
            case mFlagellant: want[0] = logScale (q[0], 20.0f); want[1] = q[1]; break;
            case mVeil:      want[0] = q[0] / 0.3f; want[1] = std::abs (q[1]) * 2.0f; break;
            case mHush:      want[0] = q[0] / 12.0f; break;
            case mBrand: case mGilding: want[0] = q[0] / 0.3f; break;
            case mApse:      want[0] = std::pow (juce::jmax (0.0f, q[0]), 0.45f) * 1.25f; break;
            case mMeasure:   want[0] = juce::jlimit (0.0f, 1.0f, (now.view.lufs + 30.0f) / 30.0f); want[1] = q[0] / 6.0f; break;
            case mSeal:      want[0] = q[0] / 18.0f; break;
            case mEchoes:    want[0] = std::pow (juce::jmax (0.0f, q[0]), 0.6f) * 1.6f; break;
            case mScroll:    want[0] = q[1]; break;
            case mWings:     want[0] = 0.5f + 0.5f * q[0]; want[1] = q[1]; break;
            case mChoir:     for (int i = 0; i < 4; ++i) want[i] = q[i] < -1.5f ? 0.0f : 0.35f + 0.65f * (0.5f + 0.5f * juce::jlimit (-1.0f, 1.0f, q[i])); break;
            default:         want[0] = q[0]; want[1] = q[1]; want[2] = q[2]; break;
        }
        else if (id == mUndertow) want[0] = 0.5f;
        const bool needle = id == mUndertow || id == mBinding || id == mShackle || id == mCovenant || id == mFlagellant || id == mWings || id == mMeasure;
        bool moved = false;
        for (int i = 0; i < 4; ++i)
        {
            const float w = juce::jlimit (0.0f, 1.0f, want[i]), v = m[i] + (w > m[i] ? needle ? 0.45f : 0.6f : needle ? 0.15f : 0.22f) * (w - m[i]);
            moved = moved || std::abs (v - m[i]) > 0.002f; m[i] = v;
        }
        if (id == mAbsolve) for (int i = 0; i < an::Absolve::NB; ++i) { const float w = on ? juce::jlimit (0.0f, 1.0f, now.view.cut[i] / 12.0f) : 0.0f, v = cut[i] + 0.35f * (w - cut[i]); moved = moved || std::abs (v - cut[i]) > 0.002f; cut[i] = v; }
        const float am = id == mBrand ? eff[brDrive] : id == mPilgrim ? eff[pgDistance] / 100.0f : id == mSeal ? eff[seCeil] : id == mMeasure ? (float) juce::roundToInt (eff[lmTarget]) : 0.0f;
        moved = moved || std::abs (am - amount) > 1.0e-4f; amount = am;
        t = now.t;
        if (on && now.sound && id == mScroll) { spin += 0.09f; moved = true; }
        if (on && now.sound && (id == mApse || id == mVigil || id == mFlagellant || (id == mStrike && m[0] > 0.02f))) moved = true;
        if (moved) repaint();
    }

    void Hero::paint (juce::Graphics& g)
    {
        const auto b = getLocalBounds().toFloat();
        const float cx = b.getCentreX(), cy = b.getCentreY();
        const auto gauge = [&] (float r, const char* word, float v, float redFrom, bool rope)
        {
            const juce::Point<float> c (cx, cy);
            g.setColour (lk.d); g.fillEllipse (cx - r, cy - r, 2 * r, 2 * r);
            g.setColour (lk.g); g.drawEllipse (cx - r, cy - r, 2 * r, 2 * r, rope ? 2.0f : 4.0f);
            if (rope) for (int i = 0; i < 40; ++i) { const float a = juce::MathConstants<float>::twoPi * (float) i / 40.0f; line (g, cx + std::sin (a) * (r - 1), cy - std::cos (a) * (r - 1), cx + std::sin (a + 0.11f) * (r + 6), cy - std::cos (a + 0.11f) * (r + 6), lk.g, 3.0f); }
            const juce::Point<float> p (cx, cy + r * 0.36f);
            const float R = r * 0.88f, sw = 0.9f;
            ink (g, arc (p, R, -sw, sw), lk.i.withAlpha (0.7f), 1.2f);
            ink (g, arc (p, R, -sw + 2 * sw * redFrom, sw), juce::Colour (0xffd9532c), 2.6f);
            for (int i = 0; i <= 6; ++i) { const float a = -sw + 2 * sw * (float) i / 6.0f; line (g, p.x + std::sin (a) * R, p.y - std::cos (a) * R, p.x + std::sin (a) * R * 1.08f, p.y - std::cos (a) * R * 1.08f, lk.i, 1.2f); }
            const float a = -sw + 2 * sw * v;
            line (g, p.x, p.y, p.x + std::sin (a) * R * 0.96f, p.y - std::cos (a) * R * 0.96f, lk.a, 2.2f);
            g.setColour (lk.g); g.fillEllipse (p.x - 4, p.y - 4, 8, 8);
            say (g, word, caps (11.5f), { cx - r, cy + r * 0.52f, 2 * r, 16 }, lk.i);
        };
        const auto flame = [&] (float x, float y, float s, float b1)
        {
            const float f = 1.0f + 0.10f * std::sin (t * 13.0f + x) + 0.06f * std::sin (t * 29.0f + x * 2);
            g.setColour (juce::Colour (0xffffb347).withAlpha (b1)); g.fillEllipse (x - 3.2f * s, y - 13.0f * s * f, 6.4f * s, 13.0f * s * f);
            g.setColour (juce::Colour (0xfffff3c9).withAlpha (b1)); g.fillEllipse (x - 1.5f * s, y - 7.0f * s * f, 3.0f * s, 6.5f * s * f);
        };
        const auto lancet = [] (float x, float y, float w, float h) { juce::Path p; p.startNewSubPath (x, y + h); p.lineTo (x, y + w * 0.9f); p.quadraticTo (x, y + w * 0.3f, x + w * 0.5f, y); p.quadraticTo (x + w, y + w * 0.3f, x + w, y + w * 0.9f); p.lineTo (x + w, y + h); p.closeSubPath(); return p; };
        switch (id)
        {
            case mUndertow:   gauge (57, "dB", m[0], 0.8f, false); break;
            case mBinding:    gauge (57, "Guilt", m[0], 0.72f, false); break;
            case mShackle:    gauge (52, "GR", m[0], 0.72f, true); break;
            case mFlagellant: gauge (52, "Guilt", juce::jlimit (0.0f, 1.0f, m[0] + (0.004f + 0.03f * m[0]) * std::sin (t * 41.0f)), 0.6f, false);
                              for (int i = 0; i < 5; ++i) { g.setColour (lk.d.interpolatedWith (lk.a, juce::jlimit (0.0f, 1.0f, m[1] * 5.0f - (float) i))); const juce::Rectangle<float> r (cx - 34 + 14 * (float) i, b.getBottom() - 13, 9, 9); g.fillEllipse (r); g.setColour (lk.g); g.drawEllipse (r, 1); } break;
            case mCovenant:
            {
                const juce::Rectangle<float> r (cx - 58, cy - 44, 116, 84);
                g.setColour (juce::Colour (0xffe9dcc0)); g.fillRect (r); g.setColour (lk.g); g.drawRect (r, 4.0f);
                const juce::Point<float> p (cx, r.getBottom() - 12); const auto ik = juce::Colour (0xff3a2a1a);
                ink (g, arc (p, 56, -0.82f, 0.82f), ik, 1.2f); ink (g, arc (p, 56, 0.36f, 0.82f), juce::Colour (0xffb8321c), 3.0f);
                for (int i = 0; i <= 6; ++i) { const float a = -0.82f + 1.64f * (float) i / 6; line (g, p.x + std::sin (a) * 56, p.y - std::cos (a) * 56, p.x + std::sin (a) * 61, p.y - std::cos (a) * 61, ik, 1.2f); }
                const float a = -0.82f + 1.64f * m[0]; line (g, p.x, p.y, p.x + std::sin (a) * 54, p.y - std::cos (a) * 54, ik, 2.0f);
                say (g, "GR", caps (12), { cx - 30, r.getBottom() - 36, 60, 14 }, ik);
                break;
            }
            case mVeil:
            {
                const auto w = lancet (cx - 27, 4, 54, b.getHeight() - 10);
                g.setColour (lk.d); g.fillPath (w);
                g.saveState(); g.reduceClipRegion (w);
                const float s = 2.0f * std::sin (t * 1.7f), o = 0.16f + 0.75f * m[1];
                juce::Path gh; gh.addEllipse (cx - 9 + s, 40, 18, 22); gh.startNewSubPath (cx - 13 + s, 62); gh.quadraticTo (cx + s, 50, cx + 13 + s, 62); gh.quadraticTo (cx + 22 + s, 100, cx + 17 - s, 126); gh.lineTo (cx + 6, 116); gh.lineTo (cx - 4, 128); gh.lineTo (cx - 17 - s, 116); gh.quadraticTo (cx - 22 + s, 100, cx - 13 + s, 62);
                g.setColour (lk.i.withAlpha (juce::jmin (1.0f, o))); g.fillPath (gh);
                g.restoreState(); ink (g, w, lk.g, 3.0f);
                break;
            }
            case mHush:
            {
                const float r = 54; juce::Path q; q.addEllipse (cx - r, cy - r, 2 * r, 2 * r);
                g.setColour (lk.d.interpolatedWith (lk.a, 0.8f * m[0])); g.fillPath (q);
                g.saveState(); g.reduceClipRegion (q);
                for (int i = -7; i <= 7; ++i) { const float o = (float) i * 14; line (g, cx + o - r, cy - r, cx + o + r, cy + r, lk.p.brighter (0.1f), 3.4f); line (g, cx + o + r, cy - r, cx + o - r, cy + r, lk.p.brighter (0.1f), 3.4f); }
                g.restoreState(); g.setColour (lk.g); g.drawEllipse (cx - r, cy - r, 2 * r, 2 * r, 4);
                break;
            }
            case mApse:
                for (int i = 0; i < 7; ++i)
                {
                    static const float hh[7] = { 40, 52, 45, 58, 48, 42, 50 };
                    const float x = cx - 60 + 17.3f * (float) i, y0 = b.getHeight() - 14, L = juce::jlimit (0.0f, 1.0f, m[0] * 7 - (float) i);
                    g.setColour (juce::Colour (0xff5d5342)); g.fillPath (lancet (x, 8, 15, y0 - 8)); ink (g, lancet (x, 8, 15, y0 - 8), lk.g, 1.2f);
                    g.setColour (juce::Colour (0xfff1e8d2)); g.fillRoundedRectangle (x + 3.5f, y0 - hh[i], 8, hh[i], 1.5f);
                    if (L > 0.02f) flame (x + 7.5f, y0 - hh[i] - 1, 1.0f, L);
                }
                break;
            case mMeasure:
            {
                const juce::Rectangle<float> r (8, cy - 40, b.getWidth() - 16, 34);
                g.setColour (juce::Colour (0xffe6dcc6)); g.fillRect (r); g.setColour (lk.g); g.drawRect (r, 3);
                const auto ik = juce::Colour (0xff33302c); const float x0 = r.getX() + 8, w = r.getWidth() - 16;
                for (int i = 0; i <= 30; ++i) line (g, x0 + w * (float) i / 30, r.getY() + 4, x0 + w * (float) i / 30, r.getY() + (i % 6 ? 9.0f : 14.0f), ik, 1);
                for (int v = -30; v <= 0; v += 12) say (g, juce::String (v), plain (12), { x0 + w * (float) (v + 30) / 30 - 14, r.getY() + 14, 28, 14 }, ik);
                static const float tg[4] = { -14, -16, -18, -23 }; const float tx = x0 + w * (tg[juce::jlimit (0, 3, (int) amount)] + 30) / 30;
                line (g, tx, r.getY() + 2, tx, r.getBottom() - 2, juce::Colour (0xffb8321c), 2);
                const float x = x0 + w * m[0]; juce::Path p; p.addTriangle (x - 7, r.getBottom() + 15, x + 7, r.getBottom() + 15, x, r.getBottom() + 2); g.setColour (lk.a); g.fillPath (p);
                say (g, juce::String (m[0] * 30 - 30, 1) + " LUFS", strong (15), { 0, r.getBottom() + 20, b.getWidth(), 18 }, lk.i);
                break;
            }
            case mVigil:
            {
                const float L = m[0], f = 0.9f + 0.1f * std::sin (t * 11.0f);
                g.setGradientFill (juce::ColourGradient (lk.a.withAlpha (0.42f * L * f), cx, cy + 8, lk.a.withAlpha (0.0f), cx + 62, cy + 8, true)); g.fillEllipse (cx - 62, cy - 54, 124, 124);
                juce::Path roof; roof.addTriangle (cx - 34, cy - 24, cx + 34, cy - 24, cx, cy - 52); g.setColour (lk.g); g.fillPath (roof);
                g.setColour (lk.g); g.drawEllipse (cx - 6, cy - 63, 12, 12, 2.4f);
                const juce::Rectangle<float> r (cx - 26, cy - 22, 52, 68); g.setColour (lk.d.interpolatedWith (lk.a, 0.35f * L)); g.fillRect (r); g.setColour (lk.g); g.drawRect (r, 3);
                g.fillRect (cx - 32, r.getBottom(), 64.0f, 7.0f);
                g.setColour (juce::Colour (0xfff1e8d2)); g.fillRect (cx - 5, r.getBottom() - 26, 10.0f, 24.0f);
                if (L > 0.03f) flame (cx, r.getBottom() - 27, 1.7f, L);
                for (float x : { cx - 10, cx + 10 }) line (g, x, r.getY(), x, r.getBottom(), lk.g.withAlpha (0.8f), 1.6f);
                break;
            }
            case mSeal:
            {
                const int nn = 16; const float hh = (b.getHeight() - 16) / nn;
                for (int side = 0; side < 2; ++side) for (int i = 0; i < nn; ++i)
                {
                    const float on = juce::jlimit (0.0f, 1.0f, m[0] * nn - (float) i); const juce::Rectangle<float> r (cx + (side ? 6.0f : -40.0f), 8 + hh * (float) i, 34, hh - 2.4f);
                    g.setColour (lk.d.interpolatedWith (i > 9 ? juce::Colour (0xffe0432c) : lk.a, on)); g.fillRect (r);
                }
                g.setColour (lk.g); g.drawRect (juce::Rectangle<float> (cx - 45, 3, 90, b.getHeight() - 7), 2.4f);
                break;
            }
            case mStrike:
            {
                juce::Path a; const float y = cy + 4;
                a.startNewSubPath (cx - 56, y - 18); a.quadraticTo (cx - 34, y - 4, cx - 18, y - 2); a.lineTo (cx - 14, y + 14); a.quadraticTo (cx - 16, y + 28, cx - 34, y + 32); a.lineTo (cx - 34, y + 46); a.lineTo (cx + 36, y + 46); a.lineTo (cx + 36, y + 32);
                a.quadraticTo (cx + 18, y + 28, cx + 16, y + 14); a.lineTo (cx + 20, y); a.lineTo (cx + 46, y - 6); a.lineTo (cx + 46, y - 18); a.closeSubPath();
                g.setColour (lk.g.interpolatedWith (lk.a, m[0])); g.fillPath (a);
                if (m[0] > 0.02f) for (int i = 0; i < 11; ++i) { const float q = -1.25f + 0.25f * (float) i, l0 = 14 + 6 * (float) (i % 3), l1 = l0 + 26 * m[0] * (0.6f + 0.4f * std::sin (t * 17 + (float) i * 2.1f)); line (g, cx + 6 + std::sin (q) * l0, y - 20 - std::cos (q) * l0, cx + 6 + std::sin (q) * l1, y - 20 - std::cos (q) * l1, lk.a.brighter (0.3f).withAlpha (m[0]), 2.2f); }
                break;
            }
            case mChoir:
                for (int i = 0; i < 4; ++i)
                {
                    const float x = cx - 60 + 31 * (float) i; const auto w = lancet (x, 6, 27, b.getHeight() - 14);
                    g.setColour (lk.d); g.fillPath (w); g.saveState(); g.reduceClipRegion (w);
                    static const juce::uint32 cl[5] = { 0xffd4483b, 0xff3f78c9, 0xffe0b13c, 0xff3f9a68, 0xff8c5cc0 };
                    for (int k = 0; k < 24; ++k) { juce::Path tr; const float xx = x + (float) (k % 2) * 13.5f, yy = 4 + (float) (k / 2) * 12; if ((k + i) % 2) tr.addTriangle (xx, yy, xx + 13.5f, yy, xx, yy + 12); else tr.addTriangle (xx + 13.5f, yy, xx + 13.5f, yy + 12, xx, yy + 12); g.setColour (juce::Colour (cl[(k * 3 + i) % 5]).withAlpha (0.16f + 0.84f * m[i])); g.fillPath (tr); g.setColour (juce::Colour (cl[(k * 7 + i + 2) % 5]).withAlpha (0.10f + 0.5f * m[i])); juce::Path t2; if ((k + i) % 2) t2.addTriangle (xx + 13.5f, yy, xx + 13.5f, yy + 12, xx, yy + 12); else t2.addTriangle (xx, yy, xx + 13.5f, yy, xx, yy + 12); g.fillPath (t2); }
                    g.restoreState(); ink (g, w, lk.g, 2.6f);
                }
                break;
            case mEchoes:
                for (int i = 4; i >= 0; --i)
                {
                    const float s = 0.22f + 0.195f * (float) i, L = juce::jlimit (0.0f, 1.0f, m[0] * 5.5f - (float) i);
                    const auto w = lancet (cx - 58 * s, b.getHeight() - 8 - (b.getHeight() - 14) * s, 116 * s, (b.getHeight() - 14) * s);
                    g.setColour (lk.d.interpolatedWith (lk.p, 0.18f * (float) i)); g.fillPath (w); ink (g, w, lk.g.withAlpha (0.55f).interpolatedWith (lk.a, L), 2.0f + 1.4f * L);
                }
                break;
            case mGilding:
            {
                const float L = m[0];
                g.setGradientFill (juce::ColourGradient (lk.a.withAlpha (0.35f * L), cx, cy, lk.a.withAlpha (0.0f), cx + 62, cy, true)); g.fillEllipse (cx - 62, cy - 62, 124, 124);
                for (int i = 0; i < 24; ++i) { const float a = juce::MathConstants<float>::twoPi * (float) i / 24, r1 = i % 2 ? 48.0f : 58.0f; juce::Path p; p.addTriangle (cx + std::sin (a - 0.09f) * 32, cy - std::cos (a - 0.09f) * 32, cx + std::sin (a + 0.09f) * 32, cy - std::cos (a + 0.09f) * 32, cx + std::sin (a) * r1, cy - std::cos (a) * r1); g.setColour (lk.g.interpolatedWith (juce::Colour (0xfffff0c0), 0.7f * L).withAlpha (i % 2 ? 0.6f : 1.0f)); g.fillPath (p); }
                g.setColour (lk.g); g.drawEllipse (cx - 27, cy - 27, 54, 54, 3); drawSigil (g, "eye", juce::Rectangle<float> (48, 48).withCentre ({ cx, cy }), lk.g.interpolatedWith (juce::Colour (0xfffff0c0), L));
                break;
            }
            case mScroll:
            {
                const juce::Rectangle<float> r (2, cy - 44, b.getWidth() - 4, 86); g.setColour (lk.d); g.fillRoundedRectangle (r, 6); g.setColour (lk.g); g.drawRoundedRectangle (r, 6, 3);
                for (int k = 0; k < 2; ++k)
                {
                    const juce::Point<float> c (cx + (k ? 29.0f : -29.0f), cy - 8); const float R = 25;
                    g.setColour (lk.p); g.fillEllipse (c.x - R, c.y - R, 2 * R, 2 * R); g.setColour (lk.g); g.drawEllipse (c.x - R, c.y - R, 2 * R, 2 * R, 2.4f);
                    for (int i = 0; i < 3; ++i) { const float a = spin + 2.094f * (float) i; g.setColour (lk.d); g.fillEllipse (juce::Rectangle<float> (13, 13).withCentre ({ c.x + std::sin (a) * 14, c.y - std::cos (a) * 14 })); }
                    g.setColour (lk.g); g.fillEllipse (c.x - 4, c.y - 4, 8, 8);
                }
                line (g, cx - 48, cy + 6, cx - 14, cy + 32, lk.g, 1.6f); line (g, cx + 48, cy + 6, cx + 14, cy + 32, lk.g, 1.6f);
                g.setColour (lk.d.interpolatedWith (lk.a, 0.25f + 0.75f * m[0])); g.fillRect (cx - 14, cy + 26, 28.0f, 10.0f); g.setColour (lk.g); g.drawRect (cx - 14, cy + 26, 28.0f, 10.0f, 1.4f);
                break;
            }
            case mShear:
            {
                const float open = 0.42f - 0.34f * m[1];
                for (float s : { -1.0f, 1.0f })
                {
                    juce::Path p; p.startNewSubPath (-5, 6); p.quadraticTo (-6, -40, 0, -72); p.quadraticTo (6, -40, 5, 6); p.closeSubPath();
                    g.setColour (lk.i.interpolatedWith (lk.a, m[1])); g.fillPath (p, juce::AffineTransform::rotation (s * open).translated (cx, cy + 20));
                    juce::Path h; h.addEllipse (-13, 14, 26, 30); g.setColour (lk.g); g.strokePath (h, juce::PathStrokeType (5), juce::AffineTransform::rotation (-s * (open + 0.35f)).translated (cx, cy + 12));
                }
                g.setColour (lk.d); g.fillEllipse (cx - 5, cy + 15, 10, 10); g.setColour (lk.g); g.drawEllipse (cx - 5, cy + 15, 10, 10, 2);
                break;
            }
            case mWings:
                for (int k = 0; k < 2; ++k)
                {
                    const float s = k ? 1.0f : -1.0f; const juce::Point<float> p (cx + s * 3, cy + 34);
                    juce::Path w; w.addPieSegment (p.x - 58, p.y - 84, 116, 116 + 52, k ? 0.03f : -1.35f, k ? 1.35f : -0.03f, 0.0f); w.applyTransform (juce::AffineTransform::scale (1, 0.94f, p.x, p.y));
                    g.setColour (juce::Colour (0xffe4dcc4)); g.fillPath (w); ink (g, w, lk.g, 2.8f);
                    const float v = k ? m[1] : 1.0f - m[0], a = s * (0.16f + 1.02f * v); line (g, p.x, p.y, p.x + std::sin (a) * 50, p.y - std::cos (a) * 68, juce::Colour (0xff9a2c1c), 2.4f);
                    say (g, k ? "Flap" : "Phase", caps (11), { p.x + (k ? 4.0f : -56.0f), p.y + 4, 52, 15 }, lk.i);
                }
                break;
            case mAbsolve:
            {
                const juce::Rectangle<float> r (4, 10, b.getWidth() - 8, b.getHeight() - 34); g.setColour (lk.d); g.fillRect (r); g.setColour (lk.g); g.drawRect (r, 3);
                const float w = (r.getWidth() - 14) / an::Absolve::NB, h = r.getHeight() - 14;
                for (int i = 0; i < an::Absolve::NB; ++i) for (int k = 0; k < 7; ++k) { g.setColour (lk.p.brighter (0.08f).interpolatedWith (lk.a, juce::jlimit (0.0f, 1.0f, cut[i] * 7 - (float) k))); g.fillEllipse (r.getX() + 7 + w * (float) i, r.getY() + 7 + h * (float) k / 7, w - 1.6f, juce::jmin (w + 1, h / 7 - 2)); }
                say (g, "low      dB cut      high", caps (10.5f), { 0, r.getBottom() + 4, b.getWidth(), 14 }, lk.i);
                break;
            }
            case mPilgrim:
            {
                const float y1 = b.getHeight() - 8, y0 = 26;
                for (int i = 0; i < 8; ++i) { const float u = (float) i / 8, v = (float) (i + 1) / 8, w0 = 58 - 50 * std::pow (u, 0.75f), w1 = 58 - 50 * std::pow (v, 0.75f), a = y1 + (y0 - y1) * std::pow (u, 0.75f), c2 = y1 + (y0 - y1) * std::pow (v, 0.75f); juce::Path p; p.addQuadrilateral (cx - w0, a, cx + w0, a, cx + w1, c2 + 1.5f, cx - w1, c2 + 1.5f); g.setColour (lk.g.interpolatedWith (lk.p, i % 2 ? 0.62f : 0.35f)); g.fillPath (p); }
                juce::Path star; star.addStar ({ cx, 13 }, 4, 3, 10); g.setColour (lk.a); g.fillPath (star);
                const float u = std::pow (juce::jlimit (0.0f, 1.0f, amount), 0.75f), y = y1 - 4 + (y0 - y1) * u * 0.94f, s = 1.0f - 0.72f * u; juce::ignoreUnused (reach);
                juce::Path f; f.addEllipse (-6, -42, 12, 12); f.addTriangle (-12, 0, 12, 0, 0, -34); g.setColour (lk.d); g.fillPath (f, juce::AffineTransform::scale (s).translated (cx, y)); line (g, cx + 13 * s, y, cx + 13 * s, y - 40 * s, lk.d, 2.4f * s);
                break;
            }
            default: break;
        }
    }

    //==============================================================================
    Picture::Picture (Sanctum2Processor& p, int s, int m) : proc (p), stage (s), module (m), lk (look (m))
    {
        a.fill (-120.0f); b.fill (-120.0f);
        if (m == mUndertow) grips = { unTune };
        if (m == mLitany) grips = { eqPf };
        if (m == mHush) grips = { hsFreq };
        if (m == mVeil) grips = { vlHp, vlLp };
        at.resize (grips.size());
        if (! grips.empty())
        {
            setTooltip (m == mVeil ? "Drag a ring to move that filter." : "Drag the ring: sideways for where it works, up and down for how much.");
            setMouseCursor (juce::MouseCursor::DraggingHandCursor);
        }
        else setInterceptsMouseClicks (false, false);
    }
    float Picture::xOf (float hz) const { const auto r = area(); return r.getX() + r.getWidth() * juce::jlimit (0.0f, 1.0f, std::log (hz / 28.0f) / std::log (18000.0f / 28.0f)); }
    float Picture::hzAt (float x) const { const auto r = area(); return 28.0f * std::pow (18000.0f / 28.0f, juce::jlimit (0.0f, 1.0f, (x - r.getX()) / r.getWidth())); }

    void Picture::spectrum (const float* x, double rate, std::array<float, kPts>& out)
    {
        constexpr int N = snc::Dsp::kRaw;
        static std::vector<float> win; static std::vector<std::complex<float>> q ((size_t) N), tw;
        static_assert (N == 4096);
        if (win.empty())
        {
            win.resize ((size_t) N); tw.resize ((size_t) N / 2);
            for (int i = 0; i < N; ++i) win[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) N);
            for (int i = 0; i < N / 2; ++i) tw[(size_t) i] = std::polar (1.0f, -juce::MathConstants<float>::twoPi * (float) i / (float) N);
        }
        for (int i = 0; i < N; ++i) { int r = 0; for (int k = 0; k < 12; ++k) r |= ((i >> k) & 1) << (11 - k); q[(size_t) r] = { x[i] * win[(size_t) i], 0.0f }; }
        for (int len = 2; len <= N; len <<= 1)
            for (int i = 0; i < N; i += len)
                for (int j = 0; j < len / 2; ++j)
                {
                    auto& u = q[(size_t) (i + j)]; auto& v = q[(size_t) (i + j + len / 2)]; const auto& w = tw[(size_t) (j * (N / len))];
                    const std::complex<float> z (v.real() * w.real() - v.imag() * w.imag(), v.real() * w.imag() + v.imag() * w.real());
                    v = u - z; u += z;
                }
        const float hz = (float) rate / (float) N;
        for (int p = 0; p < kPts; ++p)
        {
            const float f = 28.0f * std::pow (18000.0f / 28.0f, (float) p / (float) (kPts - 1)), lo = f / 1.05f / hz, hi = f * 1.05f / hz;
            float e = 0.0f; int cnt = 0;
            for (int k = juce::jmax (1, (int) lo); k <= juce::jmin (N / 2, (int) std::ceil (hi)); ++k) { e += std::norm (q[(size_t) k]); ++cnt; }
            const float db = 10.0f * std::log10 (e / (float) juce::jmax (1, cnt) / ((float) N * N / 16.0f) + 1.0e-12f) + 3.0f * std::log2 (f / 1000.0f);
            auto& o = out[(size_t) p];
            o += (db > o ? 0.5f : 0.13f) * (db - o);
        }
    }

    void Picture::tick (const Now& now, const float* eff)
    {
        bool moved = false;
        for (size_t i = 0; i < grips.size(); ++i) { moved = moved || at[i] != eff[grips[i]]; at[i] = eff[grips[i]]; }
        quiet = ! now.sound;
        still = quiet ? still + 1 : 0;
        if (still > 200 && ! moved) return;   // nothing plays and the picture has settled: nothing to draw
        const auto& v = now.view;
        if (stage == dWeight || stage == dBite) { spectrum (v.raw[stage][0], v.rate, a); spectrum (v.raw[stage][1], v.rate, b); }
        else if (stage == dDirt)
        {
            // from a rising zero crossing, so the wave stands still
            const float *x = v.raw[stage][0], *y = v.raw[stage][1];
            const int len = juce::jlimit (400, 1200, (int) (v.rate * 0.012));
            int s = snc::Dsp::kRaw - len - 1; float best = 0.0f; int found = -1;
            for (int i = s; i > juce::jmax (1, s - 1500); --i) if (x[i - 1] <= 0.0f && x[i] > 0.0f) { float top = 0.0f; for (int k = i; k < i + 60; ++k) top = juce::jmax (top, x[k]); if (top > best * 1.05f) { best = top; found = i; } }
            if (found > 0) s = found;
            w0.assign (x + s, x + s + len); w1.assign (y + s, y + s + len);
        }
        else { w0.assign (v.before[stage], v.before[stage] + snc::Dsp::kStrip); w1.assign (v.after[stage], v.after[stage] + snc::Dsp::kStrip); }
        repaint();
    }

    void Picture::paint (juce::Graphics& g)
    {
        const auto o = getLocalBounds().toFloat(), r = area();
        g.setColour (lk.d); g.fillRoundedRectangle (o.reduced (0.5f), 6.0f);
        g.setColour (lk.g.withAlpha (0.55f)); g.drawRoundedRectangle (o.reduced (0.75f), 6.0f, 1.2f);
        const float base = r.getBottom() - 18.0f;
        const auto was = lk.paper ? lk.i.withAlpha (0.8f) : lk.i.withAlpha (0.42f);
        g.saveState(); g.reduceClipRegion (r.getSmallestIntegerContainer());
        if (stage == dWeight || stage == dBite)
        {
            for (int hz : { 30, 100, 300, 1000, 3000, 10000 })
            {
                const float x = xOf ((float) hz);
                g.setColour (lk.g.withAlpha (0.16f)); g.fillRect (x, r.getY(), 1.0f, base - r.getY());
                say (g, hz < 1000 ? juce::String (hz) : juce::String (hz / 1000) + "k", plain (12.5f), { hz == 30 ? x : x - 20.0f, base + 3.0f, 40.0f, 15.0f }, lk.i.withAlpha (0.7f), hz == 30 ? juce::Justification::left : juce::Justification::centred);
            }
            auto Y = [&] (float db) { return juce::jlimit (r.getY() + 3.0f, base, base - (base - r.getY()) * (db + 86.0f) / 74.0f); };
            auto shape = [&] (const std::array<float, kPts>& q) { juce::Path p; for (int i = 0; i < kPts; ++i) { const float x = r.getX() + r.getWidth() * (float) i / (float) (kPts - 1); if (i == 0) p.startNewSubPath (x, Y (q[0])); else p.lineTo (x, Y (q[(size_t) i])); } return p; };
            auto filled = [&] (juce::Path p) { p.lineTo (r.getRight(), base); p.lineTo (r.getX(), base); p.closeSubPath(); return p; };
            const auto pa = shape (a), pb = shape (b);
            g.setColour (lk.i.withAlpha (0.20f)); g.fillPath (filled (pa));
            g.setColour (lk.a.withAlpha (0.18f)); g.fillPath (filled (pb));
            ink (g, pb, lk.a, 2.2f);
            for (size_t i = 0; i < grips.size(); ++i)
            {
                const float x = xOf (at[i]); const int k = juce::jlimit (0, kPts - 1, juce::roundToInt ((x - r.getX()) / r.getWidth() * (float) (kPts - 1)));
                const float y = juce::jlimit (r.getY() + 10.0f, base - 10.0f, Y (b[(size_t) k]));
                g.setColour (lk.i); g.fillEllipse (juce::Rectangle<float> (18, 18).withCentre ({ x, y }));
                g.setColour (held == (int) i ? c::ember : lk.p); g.fillEllipse (juce::Rectangle<float> (8, 8).withCentre ({ x, y }));
            }
        }
        else
        {
            const float cy = (r.getY() + base) * 0.5f, hh = (base - r.getY()) * 0.5f - 2.0f;
            g.setColour (lk.g.withAlpha (0.22f)); g.fillRect (r.getX(), cy - 0.5f, r.getWidth(), 1.0f);
            const size_t n = w0.size();
            if (stage == dDirt && n > 1)
            {
                float top = 0.02f; for (size_t i = 0; i < n; ++i) top = juce::jmax (top, std::abs (w0[i]), std::abs (w1[i]));
                auto shape = [&] (const std::vector<float>& q) { juce::Path p; for (size_t i = 0; i < n; ++i) { const float x = r.getX() + r.getWidth() * (float) i / (float) (n - 1), y = cy - q[i] / top * hh; if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y); } return p; };
                ink (g, shape (w0), was, 2.0f); ink (g, shape (w1), lk.a, 2.2f);
            }
            else if (n > 1)
            {
                const float dx = r.getWidth() / (float) n;
                auto shape = [&] (const std::vector<float>& q, float w) { juce::Path p; for (size_t i = 0; i < n; ++i) { const float h = hh * std::pow (juce::jlimit (0.0f, 1.0f, q[i]), 0.7f); if (h > 0.3f) p.addRectangle (r.getX() + dx * (float) i, cy - h, dx * w, 2 * h); } return p; };
                const auto p0 = shape (w0, 0.8f), p1 = shape (w1, 0.8f);
                g.setColour (lk.a); g.fillPath (p1); g.setColour (was); g.fillPath (p0);
            }
        }
        if (stage != dWeight && stage != dBite)
        {
            say (g, "as it came in", plain (13.0f), { r.getX() + 2, base + 2, 84, 16 }, lk.i.withAlpha (0.8f), juce::Justification::left);
            say (g, "now", strong (13.0f), { r.getX() + 88, base + 2, 40, 16 }, lk.a, juce::Justification::left);
        }
        g.restoreState();
        if (quiet) say (g, "Play something to see it here", ital (17.0f), r.withHeight (30.0f), lk.i.withAlpha (0.6f));
    }

    void Picture::mouseDown (const juce::MouseEvent& e)
    {
        held = -1; float best = 1.0e9f;
        for (size_t i = 0; i < grips.size(); ++i) if (const float d = std::abs (xOf (at[i]) - e.position.x); d < best) { best = d; held = (int) i; }
        if (held < 0) return;
        for (int p : { grips[(size_t) held], pDial0 + stage }) if (auto* q = proc.state->getParameter (kParams[p].id)) q->beginChangeGesture();
        dialStart = proc.getParam (pDial0 + stage);
        if (best > 14.0f) mouseDrag (e);
    }
    void Picture::mouseDrag (const juce::MouseEvent& e)
    {
        if (held < 0) return;
        const int p = grips[(size_t) held];
        auto put = [this] (int i, float v) { if (auto* q = dynamic_cast<juce::RangedAudioParameter*> (proc.state->getParameter (kParams[i].id))) q->setValueNotifyingHost (q->convertTo0to1 (juce::jlimit (kParams[i].lo, kParams[i].hi, v))); };
        // (the dial may be pushing the frequency too: take that off first)
        const float push = at[(size_t) held] / juce::jmax (1.0f, proc.getParam (p));
        if (std::abs (e.getDistanceFromDragStartX()) > 2 || ! e.mouseWasDraggedSinceMouseDown()) put (p, hzAt (e.position.x) / juce::jmax (0.01f, push));
        if (module != mVeil && std::abs (e.getDistanceFromDragStartY()) > 3) put (pDial0 + stage, dialStart - (float) e.getDistanceFromDragStartY() * 0.9f);
    }
    void Picture::mouseUp (const juce::MouseEvent&)
    {
        if (held >= 0) for (int p : { grips[(size_t) held], pDial0 + stage }) if (auto* q = proc.state->getParameter (kParams[p].id)) q->endChangeGesture();
        held = -1;
    }
    void Picture::mouseDoubleClick (const juce::MouseEvent& e)
    {
        for (size_t i = 0; i < grips.size(); ++i) if (std::abs (xOf (at[i]) - e.position.x) < 14.0f) proc.setParamFromUi (grips[i], kParams[grips[i]].def);
    }

    //==============================================================================
    Panel::Panel (Sanctum2Processor& p, int s) : stage (s), proc (p)
    {
        setSize (lay::kPanelW, lay::kPanelH);
        build (cardNow());
    }
    int Panel::cardNow() const { const auto& q = cardsOf (stage); return q[(size_t) juce::jlimit (0, (int) q.size() - 1, juce::roundToInt (proc.getParam (cardParam (stage))))]; }
    void Panel::step (int d) { const int n = (int) cardsOf (stage).size(); proc.setParamFromUi (cardParam (stage), (float) ((juce::roundToInt (proc.getParam (cardParam (stage))) + d + n) % n)); }

    void Panel::build (int module)
    {
        id = module;
        knobs.clear(); hero.reset(); picture.reset(); big.reset();
        const auto& l = look (id); const auto& pl = plan (id);
        auto add = [&] (int prm, float r, juce::Rectangle<float> b, bool tall, bool around = false)
        {
            auto k = std::make_unique<Knob> (proc, prm, l, label (prm), r, tall);
            k->words = around;
            k->setBounds (b.toNearestInt());
            addAndMakeVisible (*k);
            knobs.push_back (std::move (k));
        };
        float x = 16.0f; const float x1 = 448.0f, y0 = 72.0f, h = 141.0f;
        if (pl.hero)
        {
            if (id == mBrand)   // Brand's picture is its own drive, a horseshoe that heats
            { auto k = std::make_unique<Knob> (proc, brDrive, l, "Drive", 33.0f, true); k->shoe = true; k->setBounds (16, 72, 128, 141); addAndMakeVisible (*k); knobs.push_back (std::move (k)); }
            else { hero = std::make_unique<Hero> (id); hero->setBounds (18, 72, 128, 138); addAndMakeVisible (*hero); }
            x = 150.0f;
        }
        float units = 0.0f;
        auto width = [] (char c) { return c == 'B' ? 1.35f : c == 'W' ? 2.7f : c == 'S' ? 0.95f : c == 'F' ? 0.95f : 1.05f; };
        for (auto& q : pl.tall) units += width (q.second);
        const float cols = (float) juce::jmax (pl.top.size(), pl.bottom.size());
        units += cols;
        const float u = (x1 - x) / units;
        for (auto& q : pl.tall)
        {
            const float w = u * width (q.second);
            add (q.first, q.second == 'B' ? 25.0f : q.second == 'F' ? -1.0f : q.second == 'S' ? 17.0f : 20.0f, { x, y0, w, h }, true, q.second == 'W');
            x += w;
        }
        for (int row = 0; row < 2; ++row)
        {
            const auto& v = row == 0 ? pl.top : pl.bottom;
            const float off = 0.5f * (cols - (float) v.size()) * u;
            for (size_t i = 0; i < v.size(); ++i) add (v[i], 12.5f, { x + off + u * (float) i, y0 + 71.0f * (float) row, u, 70.0f }, false);
        }
        picture = std::make_unique<Picture> (proc, stage, id);
        picture->setBounds (454, 16, 474, lay::kPanelH - 32);
        addAndMakeVisible (*picture);
        big = std::make_unique<Knob> (proc, stage < kNumDials ? pDial0 + stage : id == mSeal ? (int) seGain : (int) lmGain, l, "", 42.0f);
        big->setBounds (950, 52, 132, 148);
        addAndMakeVisible (*big);
        eachKnob ([this] (Knob& k)
        {
            k.onMenu = [this, q = k.param()] (juce::PopupMenu& m) { if (onKnobMenu) onKnobMenu (m, q); };
            k.onMenuPick = [this, q = k.param()] (int r) { if (onKnobPick) onKnobPick (q, r); };
        });
        repaint();
    }

    void Panel::tick (const Now& now)
    {
        if (const int m = cardNow(); m != id) build (m);
        eff = now.set; effMoved = now.moved;
        if (stage < kNumDials) { law (id, now.set[(size_t) (pDial0 + stage)] / 100.0f, eff.data()); law (id, now.moved[(size_t) (pDial0 + stage)] / 100.0f, effMoved.data()); }
        for (auto& k : knobs) { const auto p = (size_t) k->param(); k->show (eff[p], now.moving ? effMoved[p] : eff[p], now.moving && std::abs (effMoved[p] - eff[p]) > 1.0e-4f * (kParams[p].hi - kParams[p].lo)); }
        if (big) { const auto p = (size_t) big->param(); big->show (now.set[p], now.moved[p], now.moving && std::abs (now.moved[p] - now.set[p]) > 0.001f); }
        const bool i = eff[(size_t) moduleRange (id).first] > 0.5f && (stage < kNumDials || now.set[pLimit] > 0.5f);
        if (i != in) { in = i; repaint(); }
        if (hero) hero->tick (now, stage, effMoved.data());
        picture->tick (now, effMoved.data());
    }

    Knob* Panel::knobAt (juce::Point<int> q)
    {
        Knob* r = nullptr;
        eachKnob ([&] (Knob& k) { if (k.canMove() && k.getBounds().contains (q)) r = &k; });
        return r;
    }

    void Panel::paint (juce::Graphics& g)
    {
        const auto& l = look (id); const auto b = getLocalBounds().toFloat();
        g.setColour (l.p); g.fillRoundedRectangle (b, 7.0f);
        g.setColour (l.g.withAlpha (0.66f)); g.drawRoundedRectangle (b.reduced (4.5f), 5.0f, 1.0f);
        g.setColour (l.g.withAlpha (0.27f)); g.drawRoundedRectangle (b.reduced (8.5f), 4.0f, 1.0f);
        drawSigil (g, l.sigil, { 14, 9, 58, 58 }, l.g);
        say (g, juce::String (kModule[id]).toUpperCase(), caps (25.0f), { 82, 16, id == mFlagellant ? 160.0f : 232.0f, 32 }, l.g, juce::Justification::left);
        say (g, l.sub, caps (11.5f), { 83, 47, 200, 16 }, l.i, juce::Justification::left);
        // in or out, and the arrows
        {
            const auto r = juce::Rectangle<float> (30, 16).withCentre (onR.toFloat().getCentre());
            const bool on = proc.getParam (moduleRange (id).first) > 0.5f;
            g.setColour (on ? l.a : l.k); g.fillRoundedRectangle (r, 8); g.setColour (l.g); g.drawRoundedRectangle (r, 8, 1.2f);
            g.setColour (on ? l.k : l.m); g.fillEllipse (juce::Rectangle<float> (10, 10).withCentre ({ r.getCentreX() + (on ? 7.0f : -7.0f), r.getCentreY() }));
        }
        for (int s = 0; s < 2; ++s)
        {
            const auto k = (s ? rR : lR).toFloat().getCentre(); const float d = s ? 1.0f : -1.0f;
            juce::Path p; p.startNewSubPath (k.x - 3 * d, k.y - 7); p.lineTo (k.x + 4 * d, k.y); p.lineTo (k.x - 3 * d, k.y + 7);
            ink (g, p, l.i, 2.4f);
        }
        if (id == mFlagellant) { g.setColour (l.k); g.fillRoundedRectangle (confessR.toFloat().reduced (2, 5), 4); g.setColour (l.g); g.drawRoundedRectangle (confessR.toFloat().reduced (2, 5), 4, 1.2f); say (g, "Confess", caps (11.5f), confessR.toFloat(), l.i); }
        say (g, stage < kNumDials ? juce::String (kDialName[stage]) : juce::String ("Limit"), serif (26.0f), { 936, 16, 160, 32 }, l.i);
    }
    void Panel::paintOverChildren (juce::Graphics& g)
    {
        if (in) return;   // a card that is out dims
        g.setColour (c::ground.withAlpha (0.55f)); g.fillRoundedRectangle (getLocalBounds().toFloat().withTrimmedTop (70.0f), 7.0f);
    }
    void Panel::mouseMove (const juce::MouseEvent& e)
    {
        const auto p = e.getPosition();
        setMouseCursor (nameR.contains (p) || onR.contains (p) || lR.contains (p) || rR.contains (p) ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    }
    void Panel::mouseUp (const juce::MouseEvent& e)
    {
        const auto p = e.getPosition();
        if (lR.contains (p)) step (-1);
        else if (rR.contains (p)) step (1);
        else if (onR.contains (p)) { const int q = moduleRange (id).first; proc.setParamFromUi (q, proc.getParam (q) > 0.5f ? 0.0f : 1.0f); repaint(); }
        else if (id == mFlagellant && confessR.contains (p)) { proc.setParamFromUi (flConfession, 1.0f); juce::Timer::callAfterDelay (150, [safe = juce::Component::SafePointer<Panel> (this)] { if (safe != nullptr) safe->proc.setParamFromUi (flConfession, 0.0f); }); }
        else if (nameR.contains (p)) cardMenu();
    }
    void Panel::cardMenu()
    {
        juce::PopupMenu m;
        m.addSectionHeader (stage < kNumDials ? juce::String (kDialName[stage]) + " is made by" : juce::String ("The limit is held by"));
        const auto& q = cardsOf (stage);
        for (size_t i = 0; i < q.size(); ++i) m.addItem ((int) i + 1, kModule[q[i]], true, q[i] == id);
        m.addSeparator(); m.addItem (100, "Put this card's knobs back");
        m.setLookAndFeel (&getLookAndFeel());
        m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (nameR)), [safe = juce::Component::SafePointer<Panel> (this)] (int r)
        {
            if (safe == nullptr || r <= 0) return;
            if (r < 100) { safe->proc.setParamFromUi (cardParam (safe->stage), (float) (r - 1)); return; }
            for (int i : moduleParams (safe->id)) if (std::abs (safe->proc.getParam (i) - kParams[i].def) > 1.0e-5f) safe->proc.setParamFromUi (i, kParams[i].def);
        });
    }
}
