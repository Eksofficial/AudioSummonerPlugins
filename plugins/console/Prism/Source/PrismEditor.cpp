#include "SkPlaceClip.h"
#include "PrismEditor.h"
#include <algorithm>
#include "SkPresetMenu.h"
#include "SkSkinPref.h"
#include "SkOcclusionUI.h"
#include "PrismAssets.h"
#include <cmath>

using namespace prm;

namespace pcon
{
    static void cream (juce::Graphics& g, juce::Rectangle<float> r, float rad = 10.0f)
    {
        if (darkSkin) { sk::slate::panel (g, r, rad); return; }
        g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (r.translated (0.0f, 3.0f), rad);
        g.setGradientFill (juce::ColourGradient (kCreamHi, r.getX(), r.getY(), kCreamLo, r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, rad);
        g.setColour (kCream); g.fillRoundedRectangle (r.reduced (1.5f), rad - 1.0f);
        g.setColour (kCreamHi.withAlpha (0.8f)); g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.0f);
        for (auto p : { juce::Point<float> (r.getX() + 8, r.getY() + 8), { r.getRight() - 8, r.getY() + 8 }, { r.getX() + 8, r.getBottom() - 8 }, { r.getRight() - 8, r.getBottom() - 8 } })
        {
            g.setColour (kCreamLo); g.fillEllipse (p.x - 2.5f, p.y - 2.5f, 5.0f, 5.0f);
            g.setColour (kInkDim); g.drawLine (p.x - 1.5f, p.y + 1.0f, p.x + 1.5f, p.y - 1.0f, 0.8f);
        }
    }
    static void well (juce::Graphics& g, juce::Rectangle<float> r)
    {
        if (darkSkin) { sk::slate::inset (g, r); return; }
        g.setColour (juce::Colours::black.withAlpha (0.3f)); g.fillRoundedRectangle (r.translated (0.0f, 2.0f), 9.0f);
        g.setGradientFill (juce::ColourGradient (kWell.darker (0.25f), r.getX(), r.getY(), kWell.brighter (0.08f), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 9.0f);
        g.setColour (kWell.brighter (0.3f).withAlpha (0.6f)); g.drawRoundedRectangle (r.reduced (0.5f), 9.0f, 1.0f);
    }
    static void caption (juce::Graphics& g, const juce::String& t, juce::Rectangle<float> r, juce::Colour c = kInkDim, juce::Justification j = juce::Justification::centredLeft)
    {
        g.setColour (c); g.setFont (darkSkin ? sk::slate::font (9.5f).withExtraKerningFactor (0.1f) : mono (9.5f)); g.drawText (darkSkin ? sk::slate::corrupt (t.toUpperCase(), (int) r.getX() * 31 + (int) r.getY()) : t, r, j, false);
    }

    // ---- the 3D look (2.25, a test): plates rendered in Blender under the live parts
    const Plates& plates (int page)
    {
        juce::SharedResourcePointer<PlateStore> store;                       // kept alive by every open window's own pointer
        page = juce::jlimit (0, 2, page);
        auto& p = (darkSkin ? store->dark : store->light)[(size_t) page];
        if (! p.tried)
        {   // plate_<skin>_<base|lit|sheen>[_p<page>] (MAIN has no suffix)
            p.tried = true;
            auto img = [&] (const char* kind, const char* ext)
            {
                const juce::String nm = juce::String ("plate_") + (darkSkin ? "dark_" : "light_") + kind + (page > 0 ? "_p" + juce::String (page) : juce::String()) + "_" + ext;
                int n = 0;
                if (const char* d = PrismAssets::getNamedResource (nm.toRawUTF8(), n)) return juce::ImageFileFormat::loadFrom (d, (size_t) n);
                return juce::Image();
            };
            p.base = img ("base", "jpg"); p.lit = img ("lit", "jpg"); p.sheen = img ("sheen", "png");
        }
        return p;
    }
    int pageOf (const juce::Component& c)
    {
        if (auto* con = dynamic_cast<const PrismConsole*> (&c)) return con->currentPage();
        if (auto* con = c.findParentComponentOfClass<PrismConsole>()) return con->currentPage();
        return 0;
    }
    void drawPlate (juce::Graphics& g, const juce::Image& img, juce::Point<float> at, juce::Rectangle<float> clip)
    {
        if (! img.isValid()) return;
        const float k = (float) PrismConsole::kW / (float) img.getWidth();          // window px per plate px
        const auto src = ((clip + at) / k).getSmallestIntegerContainer().getIntersection (img.getBounds());
        if (src.isEmpty()) return;
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (clip.getSmallestIntegerContainer());
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.setOpacity (1.0f);                                                      // an image takes the current colour's alpha
        g.drawImage (img.getClippedImage (src), src.toFloat() * k - at);
    }
    juce::Point<float> windowPos (const juce::Component& c)
    {
        if (auto* con = c.findParentComponentOfClass<PrismConsole>()) return con->getLocalPoint (&c, juce::Point<float>());
        return c.getPosition().toFloat();
    }
    bool on3D (const juce::Component& c)
    {
        if (! threeD) return false;
        auto* con = c.findParentComponentOfClass<PrismConsole>();
        return con != nullptr && con->show3D();
    }
    static juce::File file3D() { return sk::skinpref::file().getSiblingFile ("prism-3d.txt"); }
    bool load3D() { const auto f = file3D(); return f.existsAsFile() && f.loadFileAsString().trim() == "3d=1"; }
    void save3D (bool on) { const auto f = file3D(); f.getParentDirectory().createDirectory(); f.replaceWithText (on ? "3d=1" : "3d=0"); }

    void Key::paint (juce::Graphics& g)
    {
        const auto b = getLocalBounds().toFloat().reduced (1.0f);
        const bool on = isOn && isOn();
        if (screenStyle) { sk::slate::screenKey (g, b, text, font, on, over, down, lit, kScreen); return; }
        if (sw)
        {
            const float ph = 15.0f;
            const juce::Rectangle<float> pill (b.getX() + 1.0f, b.getBottom() - ph - 1.0f, b.getWidth() - 2.0f, ph);
            const juce::Colour onC = darkSkin ? sk::slate::emberHi : lit, offC = darkSkin ? sk::slate::line : kCreamLo.darker (0.35f);
            g.setColour (darkSkin ? (on ? sk::slate::ink : sk::slate::dim) : kInk); g.setFont (mono (9.5f));
            g.drawText (text, juce::Rectangle<float> (b.getX(), b.getY(), b.getWidth(), 10.0f), juce::Justification::centred, false);
            if (on) { sk::slate::halo (g, pill.getCentre(), 16.0f, onC, 0.35f); }
            g.setColour (on ? onC : offC); g.fillRoundedRectangle (pill, ph * 0.5f);
            g.setColour (juce::Colours::black.withAlpha (0.35f)); g.drawRoundedRectangle (pill, ph * 0.5f, 1.0f);
            const float kr = ph - 4.0f, kx = on ? pill.getRight() - kr - 2.0f : pill.getX() + 2.0f;
            g.setColour (over ? juce::Colour (0xfff4f4f0) : juce::Colour (0xffd9dad4)); g.fillEllipse (kx, pill.getY() + 2.0f, kr, kr);
            g.setFont (mono (7.5f)); g.setColour (on ? (darkSkin ? sk::slate::bg : kInk) : (darkSkin ? sk::slate::dim : kInk));
            g.drawText (on ? "ON" : "OFF", on ? pill.withTrimmedRight (kr + 2.0f) : pill.withTrimmedLeft (kr + 3.0f), juce::Justification::centred, false);
            return;
        }
        if (plated && on3D (*this))
        {   // the cap is on the plate; lit, it is the lit plate's; the label is drawn
            if (on) drawPlate (g, plates (pageOf (*this)).lit, windowPos (*this), getLocalBounds().toFloat());
            const auto cap = b.reduced (0.8f, 0.0f).withTrimmedTop (0.4f).withTrimmedBottom (1.8f);
            if (down || over) { g.setColour (down ? juce::Colours::black.withAlpha (0.16f) : juce::Colours::white.withAlpha (0.07f)); g.fillRoundedRectangle (cap, 4.5f); }
            g.setColour (on ? (darkSkin ? sk::slate::bg : lit.darker (0.9f)) : (darkSkin ? sk::slate::ink : kInk));
            g.setFont (darkSkin ? sk::slate::font (font * 0.95f).withExtraKerningFactor (0.06f) : mono (font));
            g.drawText (darkSkin ? text.toUpperCase() : text, cap.reduced (2.0f, 0.0f).translated (0.0f, down ? 1.0f : 0.0f), juce::Justification::centred, true);
            return;
        }
        if (darkSkin) { sk::slate::key (g, b, text, font, on, over, down, lit == kLit ? sk::slate::emberHi : lit); return; }
        g.setColour (kCreamLo.darker (0.35f)); g.fillRoundedRectangle (b, 5.0f);
        const auto face = b.withTrimmedBottom (down ? 1.0f : 4.0f).withTrimmedTop (down ? 3.0f : 0.0f);
        if (on) { g.setColour (lit.withAlpha (0.28f)); g.fillRoundedRectangle (b.expanded (1.0f), 6.0f); }
        const juce::Colour top = on ? lit.brighter (0.35f) : (over ? kCreamHi.brighter (0.1f) : kCreamHi), bot = on ? lit : kCream;
        g.setGradientFill (juce::ColourGradient (top, face.getX(), face.getY(), bot, face.getX(), face.getBottom(), false));
        g.fillRoundedRectangle (face, 4.5f);
        g.setColour (juce::Colours::black.withAlpha (0.18f)); g.drawRoundedRectangle (face, 4.5f, 1.0f);
        g.setColour (on ? lit.darker (0.9f) : kInk);
        g.setFont (mono (font));
        g.drawText (text, face.reduced (2.0f, 0.0f), juce::Justification::centred, true);
    }

    Dial::Dial (sk::SkProcessorBase& p, int idx, juce::String lbl) : proc (p), index (idx), baseIndex (idx), label (lbl), baseLabel (lbl)
    {
        prm = proc.state->getParameter (proc.info (idx).id);
        setTooltip (proc.paramHelp (idx));
        setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    }
    float Dial::norm() const { return prm != nullptr ? prm->convertTo0to1 (proc.getParam (index)) : 0.0f; }
    void Dial::setNorm (float n) { if (prm != nullptr) prm->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, n)); }
    void Dial::mouseDown (const juce::MouseEvent& e) { if (e.mods.isPopupMenu()) { sk::rnd::toggleLock (proc, index); repaint(); return; } follow(); if (prm == nullptr) return; dragging = true; startNorm = norm(); prm->beginChangeGesture(); }
    void Dial::mouseDrag (const juce::MouseEvent& e)
    {
        if (! dragging) return;
        setNorm (startNorm - (float) e.getDistanceFromDragStartY() / (e.mods.isShiftDown() ? 700.0f : 170.0f));
    }
    void Dial::mouseUp (const juce::MouseEvent&) { if (dragging && prm != nullptr) prm->endChangeGesture(); dragging = false; }
    void Dial::mouseDoubleClick (const juce::MouseEvent&)
    {
        if (prm == nullptr) return;
        prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 (proc.info (index).def)); prm->endChangeGesture();
    }
    void Dial::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
    {
        if (prm == nullptr) return;
        prm->beginChangeGesture(); setNorm (norm() + (w.deltaY > 0 ? 0.03f : -0.03f)); prm->endChangeGesture();
    }

    void Dial::timerCallback()
    {
        const float dt = 0.04f;
        for (auto& r : runes) r.t += dt;
        runes.erase (std::remove_if (runes.begin(), runes.end(), [] (const Rune& r) { return r.t >= r.life; }), runes.end());
        if (atMax && darkSkin)
        {
            spawnIn -= dt;
            if (spawnIn <= 0.0f && runes.size() < 3)
            {
                static juce::Random rnd;
                runes.push_back ({ 0.0f, 1.4f + 0.8f * rnd.nextFloat(), rnd.nextFloat() * 2.0f - 0.6f, rnd.nextInt (12) });
                spawnIn = 0.5f + 0.5f * rnd.nextFloat();
            }
        }
        if (runes.empty() && ! atMax) stopTimer();
        repaint();
    }

    void Dial::paint (juce::Graphics& g)
    {
        const auto b = getLocalBounds().toFloat();
        const float valueH = 14.0f, labelH = 11.0f;
        const float s = juce::jmin (b.getWidth(), b.getHeight() - valueH - labelH - 2.0f);
        const juce::Rectangle<float> kb = juce::Rectangle<float> (s, s).withCentre ({ b.getCentreX(), b.getY() + s * 0.5f });
        const float cx = kb.getCentreX(), cy = kb.getCentreY(), R = s * 0.5f;
        const float n = norm();
        auto dir = [] (float t) { const float a = juce::degreesToRadians (-135.0f + 270.0f * t); return juce::Point<float> (std::sin (a), -std::cos (a)); };
        const float ringR = R * 0.80f, ringW = R * 0.17f, capR = R * 0.62f;
        if (plated && on3D (*this))
        {   // the collar, the channel and the cap are on the plate: the arc, the pointer (and the dark skin's ticks and ember dot) are drawn
            if (darkSkin)
            {
                const float r = R - 9.0f, ir = r - 6.0f;
                constexpr float a0 = juce::MathConstants<float>::pi * 1.2f, a1 = juce::MathConstants<float>::pi * 2.8f;
                const float ang = a0 + juce::jlimit (0.0f, 1.0f, n) * (a1 - a0);
                g.setColour (grimoire::col::fg.withAlpha (0.22f));
                for (int i = 0; i < 24; ++i)
                {
                    const float a = (float) i / 24.0f * juce::MathConstants<float>::twoPi, r0 = r + 3.0f, r1 = r + ((i % 2) ? 5.5f : 8.0f) * 0.7f;
                    g.drawLine (cx + r0 * std::sin (a), cy - r0 * std::cos (a), cx + r1 * std::sin (a), cy - r1 * std::cos (a), 1.0f);
                }
                if (n > 0.001f)
                {
                    juce::Path v; v.addCentredArc (cx, cy, r, r, 0.0f, a0, ang, true);
                    g.setColour (sk::slate::ember.withAlpha (0.25f)); g.strokePath (v, juce::PathStrokeType (4.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                    g.setColour (sk::slate::ember); g.strokePath (v, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                }
                g.setColour (grimoire::col::fg);
                g.drawLine (cx + ir * 0.25f * std::sin (ang), cy - ir * 0.25f * std::cos (ang), cx + ir * 0.92f * std::sin (ang), cy - ir * 0.92f * std::cos (ang), 1.8f);
                g.setColour (sk::slate::ember);
                g.fillEllipse (cx + (ir + 0.5f) * std::sin (ang) - 2.0f, cy - (ir + 0.5f) * std::cos (ang) - 2.0f, 4.0f, 4.0f);
            }
            else
            {
                if (n > 0.002f)
                {
                    juce::Path arc;
                    arc.addCentredArc (cx, cy, ringR, ringR, 0.0f, juce::degreesToRadians (-135.0f), juce::degreesToRadians (-135.0f + 270.0f * n), true);
                    g.setColour (col (0xff5aa9ee).withAlpha (0.25f)); g.strokePath (arc, juce::PathStrokeType (ringW * 1.05f, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
                    g.setColour (col (0xff5aa9ee)); g.strokePath (arc, juce::PathStrokeType (ringW * 0.7f, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
                }
                const auto d = dir (n);
                g.setColour (juce::Colours::white.withAlpha (0.45f));
                g.drawLine (cx + d.x * capR * 0.52f, cy + d.y * capR * 0.52f + 0.8f, cx + d.x * capR * 0.86f, cy + d.y * capR * 0.86f + 0.8f, 3.0f);
                g.setColour (col (0xff4a5668));
                g.drawLine (cx + d.x * capR * 0.52f, cy + d.y * capR * 0.52f, cx + d.x * capR * 0.86f, cy + d.y * capR * 0.86f, 3.0f);
            }
        }
        else if (darkSkin) grimoire::sigilKnob (g, { cx, cy }, R - 9.0f, n, false, false, sk::slate::ember);          // Matterize's knob
        else
        {
        g.setColour (kTick);
        for (float t : { 0.0f, 0.5f, 1.0f })
        {
            const auto d = dir (t);
            g.drawLine (cx + d.x * R * 0.84f, cy + d.y * R * 0.84f, cx + d.x * R * 1.04f, cy + d.y * R * 1.04f, 2.2f);
        }
        g.setColour (kRing); g.drawEllipse (cx - ringR, cy - ringR, ringR * 2.0f, ringR * 2.0f, ringW);
        if (n > 0.002f)
        {
            juce::Path arc;
            arc.addCentredArc (cx, cy, ringR, ringR, 0.0f, juce::degreesToRadians (-135.0f), juce::degreesToRadians (-135.0f + 270.0f * n), true);
            g.setColour (col (0xff5aa9ee)); g.strokePath (arc, juce::PathStrokeType (ringW * 0.8f, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
        }
        for (int i = 4; i >= 1; --i)
        {
            const float e = (float) i * 1.6f;
            g.setColour (juce::Colours::black.withAlpha (0.06f)); g.fillEllipse (cx - capR - e, cy - capR - e + 3.0f, (capR + e) * 2.0f, (capR + e) * 2.0f);
        }
        g.setGradientFill (juce::ColourGradient (col (0xfff6f9fd), cx - capR * 0.5f, cy - capR, col (0xffc3cfdf), cx + capR * 0.5f, cy + capR, false));
        g.fillEllipse (cx - capR, cy - capR, capR * 2.0f, capR * 2.0f);
        g.setColour (juce::Colours::white.withAlpha (0.8f)); g.drawEllipse (cx - capR + 0.5f, cy - capR + 0.5f, capR * 2.0f - 1.0f, capR * 2.0f - 1.0f, 1.0f);
        const auto d = dir (n);
        g.setColour (col (0xff4a5668));
        g.drawLine (cx + d.x * capR * 0.52f, cy + d.y * capR * 0.52f, cx + d.x * capR * 0.86f, cy + d.y * capR * 0.86f, 3.0f);
        }

        if (linkOff != 0.0f) sk::ui::drawLinkArc (g, cx, cy, R + 1.0f, n, linkOff);   // Summoner Link: how far Puppeteer moves it
        caption (g, label.toUpperCase(), { 0.0f, kb.getBottom() + 1.0f, b.getWidth(), labelH }, kInk, juce::Justification::centred);
        if (darkSkin)
        {
            // a small rune before the name, and runes rising off the dial when it is at its maximum
            const float lw = sk::slate::font (9.5f).withExtraKerningFactor (0.1f).getStringWidthFloat (label.toUpperCase());
            const float rx = b.getCentreX() - lw * 0.5f - 7.0f;
            if (rx > 3.0f) sk::slate::rune (g, { rx, kb.getBottom() + 1.0f + labelH * 0.5f }, (int) label.hashCode() & 0x7fffffff, 0.45f, sk::slate::ember.withAlpha (0.6f));
            const auto tip = juce::Point<float> (cx + std::sin (juce::degreesToRadians (135.0f)) * (R - 8.0f), cy - std::cos (juce::degreesToRadians (135.0f)) * (R - 8.0f));
            for (const auto& ru : runes)
            {
                const float u = ru.t / ru.life;
                sk::slate::rune (g, { tip.x + ru.dx * u * 9.0f, tip.y - u * 20.0f }, ru.glyph, 0.55f, sk::slate::emberHi.withAlpha (0.7f * std::sin (juce::MathConstants<float>::pi * u)));
            }
        }
        const float vw = juce::jmin (b.getWidth(), 66.0f);
        const juce::Rectangle<float> vr (b.getCentreX() - vw * 0.5f, b.getBottom() - valueH, vw, valueH);
        if (! darkSkin) { g.setColour (kScreen); g.fillRoundedRectangle (vr, 3.0f); }
        g.setColour (kText); g.setFont (mono (9.5f));
        g.drawText (skc::formatValue (proc.info (index), proc.getParam (index)), vr, juce::Justification::centred, true);
    }

    void Screen::paint (juce::Graphics& g)
    {
        const auto b = getLocalBounds().toFloat();
        const float rad = juce::jmin (11.0f, b.getHeight() * 0.35f);
        if (! (plated && on3D (*this))) { g.setColour (darkSkin ? sk::slate::line : col (0xff090c10)); g.fillRoundedRectangle (b, rad); }   // 3D: the bezel is on the plate
        const auto in = b.reduced (1.5f);
        g.setColour (kScreen); g.fillRoundedRectangle (in, rad - 1.5f);
        {
            juce::Graphics::ScopedSaveState ss (g);
            juce::Path clip; clip.addRoundedRectangle (in, rad - 1.5f);
            g.reduceClipRegion (clip);
            if (darkSkin) sk::slate::crtScreen (g, in, kScreen, this, [&] (juce::Graphics& gg) { if (draw) draw (gg, in); });
            else if (draw) draw (g, in);
            if (! darkSkin)
            {
            g.setColour (juce::Colours::black.withAlpha (0.16f));
            for (float y = in.getY() + 1.0f; y < in.getBottom(); y += 3.0f) g.fillRect (in.getX(), y, in.getWidth(), 1.0f);
            g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, in.getCentreX(), in.getCentreY(),
                                                     juce::Colours::black.withAlpha (0.45f), in.getX(), in.getY(), true));
            g.fillRect (in);
            g.setColour (juce::Colours::white.withAlpha (0.025f));
            g.fillRoundedRectangle (in.reduced (3.0f).withHeight (in.getHeight() * 0.35f), rad * 0.6f);
            }
        }
    }

    Strip::Strip (sk::SkProcessorBase& p, int idx, juce::String lbl) : proc (p), index (idx), label (std::move (lbl))
    {
        prm = proc.state->getParameter (proc.info (idx).id);
        setTooltip (proc.paramHelp (idx) + " Drag along it; double-click resets; right-click locks it from RND.");
        setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
    }
    void Strip::paint (juce::Graphics& g)
    {
        const auto b = getLocalBounds().toFloat();
        const auto tr = track();
        const float n = prm != nullptr ? prm->convertTo0to1 (proc.getParam (index)) : 0.0f;
        const auto lit = darkSkin ? sk::slate::emberHi : col (0xff5aa9ee);
        const bool p3 = plated && on3D (*this);                              // 3D: the slot and the thumb are the plate's
        caption (g, label, { 0.0f, 0.0f, 44.0f, b.getHeight() }, kInk);
        if (! p3) { g.setColour (darkSkin ? sk::slate::line : kCreamLo.darker (0.35f)); g.fillRoundedRectangle (tr, 2.0f); }
        g.setColour (lit); g.fillRoundedRectangle (tr.withWidth (juce::jmax (2.0f, tr.getWidth() * n)), 2.0f);
        if (darkSkin && n > 0.02f) sk::slate::halo (g, { tr.getX() + tr.getWidth() * n, tr.getCentreY() }, 10.0f, lit, 0.3f);
        const juce::Rectangle<float> th (tr.getX() + tr.getWidth() * n - 5.0f, b.getCentreY() - 9.0f, 10.0f, 18.0f);
        if (p3)
        {   // the lit plate has the thumb at the middle of the slot: its cap only, with a soft shadow of its own
            for (int i = 3; i >= 1; --i) { g.setColour (juce::Colours::black.withAlpha (0.09f)); g.fillRoundedRectangle (th.expanded ((float) i * 0.8f).translated (0.8f, 1.6f), 3.0f + (float) i * 0.8f); }
            drawPlate (g, plates (pageOf (*this)).lit, windowPos (*this) - juce::Point<float> (tr.getWidth() * (n - 0.5f), 0.0f), th.expanded (0.6f));
        }
        else
        {
        g.setColour (darkSkin ? sk::slate::ink : kCreamHi); g.fillRoundedRectangle (th, 3.0f);
        g.setColour (juce::Colours::black.withAlpha (0.45f)); g.drawRoundedRectangle (th, 3.0f, 1.0f);
        }
        if (darkSkin && n >= 0.985f) maxRunes (g, { th.getCentreX(), th.getY() + 2.0f }, index, 16.0f);
        const juce::Rectangle<float> pill (b.getRight() - 70.0f, b.getCentreY() - 9.0f, 68.0f, 18.0f);
        g.setColour (kScreen); g.fillRoundedRectangle (pill, 3.0f);
        g.setColour (kText); g.setFont (mono (9.5f));
        g.drawText (skc::formatValue (proc.info (index), proc.getParam (index)), pill, juce::Justification::centred, true);
        if (sk::rnd::isLocked (proc, index)) sk::rnd::drawLock (g, pill, kLit);
    }
    void Strip::setFromX (float x) { if (prm != nullptr) { const auto tr = track(); prm->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, (x - tr.getX()) / tr.getWidth())); } }
    void Strip::mouseDown (const juce::MouseEvent& e)
    {
        if (e.mods.isPopupMenu()) { sk::rnd::toggleLock (proc, index); repaint(); return; }
        if (prm == nullptr) return;
        dragging = true; prm->beginChangeGesture(); setFromX (e.position.x);
    }
    void Strip::mouseDrag (const juce::MouseEvent& e) { if (dragging) setFromX (e.position.x); }
    void Strip::mouseUp (const juce::MouseEvent&) { if (dragging && prm != nullptr) prm->endChangeGesture(); dragging = false; }
    void Strip::mouseDoubleClick (const juce::MouseEvent&)
    {
        if (prm == nullptr) return;
        prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 (proc.info (index).def)); prm->endChangeGesture();
    }
    void Strip::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
    {
        if (prm == nullptr) return;
        prm->beginChangeGesture(); prm->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, prm->getValue() + (w.deltaY > 0 ? 0.02f : -0.02f))); prm->endChangeGesture();
    }
}

//==============================================================================
juce::AudioProcessorEditor* PrismTraits::createEditor (sk::SkProcessorBase& p)
{
    skc::grimoireAccent() = { juce::Colour (0xffb9d8ff), juce::Colour (0xffeef6ff), juce::Colour (0xffd8d2c4), juce::Colour (0xff8fc0ff) };
    auto content = std::make_unique<PrismConsole> (static_cast<PrismProcessor&> (p));
    return new sk::ui::ScaledEditor (p, std::move (content), PrismConsole::kW, PrismConsole::kH, 0.7f);
}

//==============================================================================
pcon::Key* PrismConsole::key (const juce::String& text, juce::Rectangle<int> b, float font, std::function<bool()> on, std::function<void()> click, const juce::String& tip)
{
    auto k = std::make_unique<pcon::Key> (text);
    k->font = font; k->isOn = std::move (on); k->onClick = std::move (click); k->setTooltip (tip); k->setBounds (b);
    addAndMakeVisible (*k); if (building) reg (*k);
    keys.push_back (std::move (k));
    return keys.back().get();
}

pcon::Dial* PrismConsole::dial (int param, const juce::String& label, juce::Rectangle<int> b)
{
    auto d = std::make_unique<pcon::Dial> (typed, param, label);
    d->setBounds (b);
    addAndMakeVisible (*d); if (building) reg (*d);
    dials.push_back (std::move (d));
    return dials.back().get();
}

namespace
{
    struct PStyle
    {
        static juce::Colour lit() { return pcon::darkSkin ? sk::slate::emberHi : pcon::kLit; }
        static juce::Colour text() { return pcon::kText; }
        static juce::Colour dim() { return pcon::kTextDim; }
        static juce::Font font (float s) { return pcon::mono (s); }
    };
    const juce::Colour kLineCols[4] = { juce::Colour (0xffff9bb8), juce::Colour (0xff8fd1ff), juce::Colour (0xff9be88a), juce::Colour (0xffffc46b) };
    const juce::Colour kTableB (0xffffb066);
    constexpr int GX = 30, GW = 840, CW = 102;                                // the glass: x 30 to 870, three cells down each side (102 wide)
}

PrismConsole::PrismConsole (PrismProcessor& p) : typed (p)
{
    using namespace pcon;
    applySkin (sk::skinpref::pick ((bool) typed.state->state.getProperty ("darkSkin", false) ? 1 : 0) >= 1);
    skc::applyStyle();
    lnf.refresh();
    setLookAndFeel (&lnf);
    setSize (kW, kH);
    setWantsKeyboardFocus (false);
    for (int i = 0; i < 24; ++i) pulses.reserve (24);

    // ---- header
    brand.draw = [] (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setColour (kText); g.setFont (mono (17.0f)); g.drawText ("PRISM", r.withTrimmedLeft (12.0f).withTrimmedBottom (8.0f), juce::Justification::centredLeft, false);
        g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawText ("DELAY + CRYSTALLIZER", r.withTrimmedLeft (13.0f).withTrimmedTop (r.getHeight() - 11.0f), juce::Justification::centredLeft, false);
    };
    addAndMakeVisible (brand);
    presetScreen.draw = [this] (juce::Graphics& g, juce::Rectangle<float> r)
    {
        const int i = typed.getPresetIndex();
        juce::String n = juce::isPositiveAndBelow (i, typed.numPresets()) ? typed.presetName (i) : juce::String ("Custom");
        if (typed.presetIsEdited()) n << " *";
        g.setColour (kTextDim); g.setFont (mono (10.0f)); g.drawText (juce::String (i + 1).paddedLeft ('0', 2), r.withTrimmedLeft (10.0f), juce::Justification::centredLeft, false);
        g.setColour (kText); g.setFont (mono (12.0f)); g.drawText (n.toUpperCase(), r.withTrimmedLeft (34.0f).withTrimmedRight (8.0f), juce::Justification::centredLeft, true);
    };
    addAndMakeVisible (presetScreen);
    presetScreen.setInterceptsMouseClicks (true, false);
    presetScreen.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    presetScreen.addMouseListener (this, false);

    prevKey.text = "<"; nextKey.text = ">";
    prevKey.font = nextKey.font = 14.0f;
    prevKey.setTooltip ("Previous preset"); nextKey.setTooltip ("Next preset");
    prevKey.onClick = [this] { const int n = typed.numPresets(); if (n > 0) typed.applyPreset ((typed.getPresetIndex() + n - 1) % n); };
    nextKey.onClick = [this] { const int n = typed.numPresets(); if (n > 0) typed.applyPreset ((typed.getPresetIndex() + 1) % n); };
    addAndMakeVisible (prevKey); addAndMakeVisible (nextKey);

    bypassKey.text = "BYPASS"; bypassKey.lit = kRed; bypassKey.font = 11.0f;
    bypassKey.isOn = [this] { auto* b = typed.state->getParameter ("bypass"); return b != nullptr && b->getValue() > 0.5f; };
    bypassKey.onClick = [this] { flip ("bypass"); };
    bypassKey.setTooltip ("Pass the sound through untouched.");
    addAndMakeVisible (bypassKey);

    typed.recheckLicense();                                                    // a paid plugin: ENTER KEY until a key is given
    licenceKey.text = "ENTER KEY"; licenceKey.font = 10.0f; licenceKey.lit = kRed;
    licenceKey.isOn = [] { return true; };
    licenceKey.setTooltip ("This copy isn't activated: every 50 seconds the sound goes silent for 5 seconds. Click to enter your key.");
    licenceKey.onClick = [this]
    {
        sk::lic::showDialog (*this, juce::String (typed.getName()), [this] (const juce::String& k) { return typed.activateLicense (k); },
                             [this] { licenceKey.setVisible (false); });
    };
    addChildComponent (licenceKey);
    licenceKey.setVisible (! typed.licensed.load());

    skinKey.font = 9.5f;
    skinKey.isOn = [] { return darkSkin; };
    skinKey.text = darkSkin ? "LIGHT" : "DARK";
    skinKey.setTooltip ("Switch between the cream console and the dark one. Every console window on this computer opens in it.");
    skinKey.onClick = [this]
    {
        applySkin (! darkSkin);
        sk::slate::haunt().open(); panelCache = {};
        typed.state->state.setProperty ("darkSkin", darkSkin, nullptr); sk::skinpref::save (darkSkin ? 1 : 0);
        skinKey.text = darkSkin ? "LIGHT" : "DARK";
        repaint();
    };
    addAndMakeVisible (skinKey);
    if (typed.binauralOffered())                                                // the monitor key (SkMonitor.h): Binaural, Lo/Ro, Lt/Rt, Mono; saved with the session
    {
        binKey.text = sk::mon::keyText (typed.getMonitor()); binKey.font = 9.0f; binKey.lit = kLit;
        binKey.isOn = [this] { return typed.getMonitor() != sk::mon::off; };
        binKey.onClick = [this]
        {
            juce::PopupMenu m;
            m.addSectionHeader ("MONITOR (not in the bounce: set Off before you export)");
            for (int i = 0; i < sk::mon::kModes; ++i) m.addItem (i + 1, sk::mon::name (i), true, typed.getMonitor() == i);
            m.setLookAndFeel (&getLookAndFeel());   // the menu takes the window's look (a menu has none of its own)
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&binKey), [this] (int r)
            {
                if (r <= 0) return;
                typed.setMonitor (r - 1); binKey.text = sk::mon::keyText (r - 1); binKey.repaint(); repaint();
            });
        };
        binKey.setTooltip ("Monitor: how you hear the output. Binaural folds the speakers to your ears (headphones); Lo/Ro and Lt/Rt are the standard stereo fold-downs; Mono is a phone or TV speaker. On a stereo track the plugin runs as virtual 7.1 for each of them, so the placement can be heard. Monitoring only: set it to Off before you bounce.");
        addAndMakeVisible (binKey);
    }

    helpButton.accent = [] { return kLit; };
    helpButton.ink = [] { return kText; };
    helpButton.edge = [] { return kInkDim; };
    helpButton.fill = [] { return kScreen; };
    addAndMakeVisible (helpButton);

    // ---- the screens
    hexScreen.draw = [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawHex (g, r); };
    chainScreen.draw = [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawChain (g, r); };

    // ---- places (the same header as Temper's)
    brand.setBounds (30, 19, 190, 30);
    prevKey.setBounds (234, 20, 34, 28); presetScreen.setBounds (272, 19, 164, 30); nextKey.setBounds (440, 20, 32, 28); randKey.setBounds (476, 20, 32, 28);
    randKey.text = "RND"; randKey.font = 8.5f; randKey.isOn = [] { return false; };
    randKey.onClick = [this] { randomisePage(); };
    randKey.onRightClick = [this] { randMenu(); };
    randKey.setTooltip ("Randomise this page: every dial, cell and choice on it moves to a random value in a safe range. Right-click a dial, a cell or a key to lock it (a padlock shows). Output, Ceiling, Solo, Mute and the like are never moved. Right-click RND to undo the last random or unlock the page.");
    addAndMakeVisible (randKey);
    pageKey1.text = "MAIN"; pageKey2.text = "EXTRAS"; pageKey1.font = pageKey2.font = 9.0f;
    pageKey1.isOn = [this] { return page == 0; }; pageKey2.isOn = [this] { return page == 1; };
    pageKey1.onClick = [this] { setPage (0); }; pageKey2.onClick = [this] { setPage (1); };
    pageKey1.setTooltip ("The main page: the lines on the pad, the line's delay, the echo effects and the motion.");
    pageKey2.setTooltip ("The extras page: where the echoes sit in a surround room, groove and wobble, ducking, Freeze and what happens when the song stops. Saved with the preset.");
    pageKey1.setBounds (512, 20, 44, 28); pageKey2.setBounds (558, 20, 50, 28);
    addAndMakeVisible (pageKey1); addAndMakeVisible (pageKey2);
    thirdKey.text = "GAME"; thirdKey.font = 8.5f; thirdKey.screenStyle = true; thirdKey.isOn = [this] { return page == 2; }; thirdKey.onClick = [this] { setPage (2); };
    thirdKey.setTooltip ("The GAME page: the controls a game can drive, with their graphs and the 7.1 meters.");
    thirdKey.setBounds (164, 21, 52, 16); addAndMakeVisible (thirdKey);                    // in the title screen, top right
    helpButton.setBounds (612, 21, 26, 26);
    licenceKey.setBounds (648, 20, 80, 28);
    skinKey.setBounds (734, 20, 50, 28);
    bypassKey.setBounds (790, 20, 80, 28);
    if (typed.binauralOffered()) { licenceKey.setBounds (646, 20, 64, 28); binKey.setBounds (714, 20, 46, 28); skinKey.setBounds (764, 20, 46, 28); bypassKey.setBounds (814, 20, 56, 28); }

    // The glass: x 30 to 870. Three cells down each side (102 wide), the pad between them.
    const auto glassAt = [this] (int gy, int gh, int pg, std::function<void (juce::Graphics&, juce::Rectangle<float>)> pad)
    {
        const juce::Rectangle<int> gr (GX, gy, GW, gh);
        const auto padLocal = juce::Rectangle<float> ((float) CW + 1.0f, 2.0f, (float) (GW - 2 * CW - 2), (float) gh - 4.0f);
        return extraScreen (gr, [this, gr, pg, pad, padLocal] (juce::Graphics& g, juce::Rectangle<float> in)
        {
            drawGlass (g, in, gr, pg);
            { juce::Graphics::ScopedSaveState ss (g); g.reduceClipRegion (padLocal.toNearestInt()); pad (g, padLocal); }
            if (darkSkin) sk::slate::cracks (g, in);
        });
    };
    const auto padRect = [] (int gy, int gh) { return juce::Rectangle<int> (GX + CW + 1, gy + 2, GW - 2 * CW - 2, gh - 4); };
    const auto cellRect = [] (bool right, int gy, int gh, int row) { const int h0 = gh / 3; return juce::Rectangle<int> (right ? GX + GW - CW : GX + 1, gy + 1 + row * h0, CW - 1, row == 2 ? gh - 2 - 2 * h0 : h0); };
    const auto roomHit = [this] (juce::Rectangle<int> r, bool tables)
    {
        auto* h = addHit (r); h->hover = false;
        h->setTooltip (tables ? "Drag a circle (table A) or a square (table B) to place a line: its angle and how far out it sits. The wheel over one is its level."
                              : "Drag a dot to place its line: its angle and how far out it sits. It stays where you put it while the Echo Path turns it; the ring is where it sounds now. The wheel over a dot is its level.");
        h->onDown = [this, h, tables] (const juce::MouseEvent& e) { roomDown (e.position, h->getLocalBounds().toFloat(), tables); if (dragLine >= 0) { sel = dragLine; repaint(); } };
        h->onDrag = [this, h] (const juce::MouseEvent& e) { roomDrag (e.position, h->getLocalBounds().toFloat()); };
        h->onUp = [this] (const juce::MouseEvent&) { dragLine = -1; };
        h->onWheel = [this, h, tables] (const juce::MouseEvent& e, float dy) { roomWheel (e.position, dy, h->getLocalBounds().toFloat(), tables); };
    };
    const auto note = [this] (juce::Rectangle<int> b, std::function<juce::String()> text, float font = 8.5f)
    {
        extraScreen (b, [text, font] (juce::Graphics& g, juce::Rectangle<float> r)
        { g.setColour (kTextDim); g.setFont (mono (font)); g.drawFittedText (text(), r.reduced (8.0f, 6.0f).toNearestInt(), juce::Justification::topLeft, 8); });
    };

    // =========================================================================
    // MAIN: the pad, the line, the echo effects, the motion
    {
        const int gy = 72, gh = 264;
        glassAt (gy, gh, 0, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawPad (g, r); });
        choiceCell (cellRect (false, gy, gh, 0), "TOPOLOGY", pTopology);
        valueCell (cellRect (false, gy, gh, 1), "REVERSE", [this] { return pL (sel, lReverse); });
        actionCell (cellRect (false, gy, gh, 2), "TEMPO SYNC",
                    [this] { return typed.getParam (pSync) > 0.5f ? juce::String (kDivNames[juce::jlimit (0, 8, juce::roundToInt (typed.getParam (pL (sel, lDiv))))]) : juce::String ("OFF"); },
                    [this] { return typed.getParam (pSync) > 0.5f ? juce::String ("LINE ") + juce::String (sel + 1) + " NOTE" : juce::String ("CLICK: ON"); },
                    [this] { return typed.getParam (pSync) > 0.5f; }, [this] { flip (typed.info (pSync).id); }, typed.paramHelp (pSync));
        valueCell (cellRect (true, gy, gh, 0), "LINES", [] { return pLines; }, false)->setTooltip ("How many lines run (drag up and down). " + typed.paramHelp (pLines));
        valueCell (cellRect (true, gy, gh, 1), "GRAIN", [] { return pGrain; });
        valueCell (cellRect (true, gy, gh, 2), "SPREAD", [] { return pSpread; });

        auto* pad = addHit (padRect (gy, gh)); pad->hover = false; pad->setMouseCursor (juce::MouseCursor::CrosshairCursor);
        pad->setTooltip ("The lines as points: across is the line's time, up and down its pitch. Drag a point to move both (Shift for fine pitch); the wheel over a point is its Feedback; a double-click puts its pitch back to 0. Click a point to show that line in the cards below.");
        pad->onDown = [this, pad] (const juce::MouseEvent& e)
        {
            padLine = padNearest (e.position, pad->getLocalBounds().toFloat(), 18.0f);
            if (padLine >= 0) selectLine (padLine);
        };
        pad->onDrag = [this, pad] (const juce::MouseEvent& e) { if (padLine >= 0) padDrag (e.position, pad->getLocalBounds().toFloat(), e.mods.isShiftDown()); };
        pad->onUp = [this] (const juce::MouseEvent&) { padLine = -1; };
        pad->onDouble = [this, pad] (const juce::MouseEvent& e) { const int i = padNearest (e.position, pad->getLocalBounds().toFloat(), 18.0f); if (i >= 0) typed.setParamFromUi (pL (i, lPitch), 0.0f); };
        pad->onWheel = [this, pad] (const juce::MouseEvent& e, float dy)
        {
            int i = padNearest (e.position, pad->getLocalBounds().toFloat(), 30.0f); if (i < 0) i = sel;
            const int idx = pL (i, lFeedback);
            typed.setParamFromUi (idx, juce::jlimit (0.0f, 100.0f, typed.getParam (idx) + (dy > 0 ? 2.0f : -2.0f)));
        };

        // the line card: its delay (the dials follow the line you click), a chip for each line
        for (int L = 0; L < 4; ++L)
        {
            auto* d = dial (pL (L, lTime), "Time", { 28, 374, 100, 112 });
            d->altIndex = pL (L, lDiv); d->altLabel = "Note"; d->altOn = [this] { return typed.getParam (pSync) > 0.5f; };
            lineDials[L].push_back (d);
            lineDials[L].push_back (dial (pL (L, lFeedback), "Feedback", { 136, 374, 78, 92 }));
            lineDials[L].push_back (dial (pL (L, lSmear), "Smear", { 216, 374, 78, 92 }));
            const int fx[6] = { lHighPass, lLowPass, lSat, lDist, lBits, lRate };
            const char* fn[6] = { "HP", "LP", "Sat", "Dist", "Bits", "Rate" };
            for (int i = 0; i < 6; ++i) lineDials[L].push_back (dial (pL (L, fx[i]), fn[i], { 316 + i * 47, 444, 46, 88 }));
        }
        for (int i = 0; i < 4; ++i)
        {
            auto* k = key (juce::String (i + 1), { 30 + i * 25, 498, 23, 30 }, 11.0f, [this, i] { return sel == i; }, [this, i] { selectLine (i); },
                           "Show line " + juce::String (i + 1) + " in the cards (or click its point on the pad).");
            k->lit = kLineCols[i];
        }
        auto* pitchScreen = extraScreen ({ 138, 474, 154, 58 }, [this] (juce::Graphics& g, juce::Rectangle<float> r)
        {
            const float p = typed.getParam (pL (sel, lPitch));
            g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawText ("PITCH . DRAG", r.reduced (8.0f, 5.0f), juce::Justification::topLeft, false);
            g.setColour (kLineCols[sel]); g.setFont (mono (17.0f)); g.drawText ((p > 0.0f ? "+" : "") + juce::String (p, 1) + " ST", r.reduced (8.0f, 4.0f).withTrimmedTop (14.0f), juce::Justification::centredLeft, false);
            g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawText ("EVERY REPEAT", r.reduced (8.0f, 5.0f), juce::Justification::bottomRight, false);
        });
        auto* ph = addHit (pitchScreen->getBounds()); makeValue (ph, [this] { return pL (sel, lPitch); }); ph->setTooltip (typed.paramHelp (pL (0, lPitch)));

        // the echo effects (only on the echoes): the chain and six small dials
        chainScreen.setBounds (318, 374, 272, 62); addAndMakeVisible (chainScreen);

        // the motion: Wobble, Duck, Freeze and the delay mode
        dial (pWobble, "Wobble", { 618, 374, 76, 92 }); dial (pDuck, "Duck", { 698, 374, 76, 92 });
        key ("FREEZE", { 782, 380, 88, 40 }, 11.0f, [this] { return typed.getParam (pFreeze) > 0.5f; }, [this] { flip (typed.info (pFreeze).id); }, typed.paramHelp (pFreeze));
        extraScreen ({ 782, 426, 88, 40 }, [this] (juce::Graphics& g, juce::Rectangle<float> r)
        {
            g.setColour (kTextDim); g.setFont (mono (8.0f)); g.drawText ("HOLDS", r.reduced (6.0f, 3.0f), juce::Justification::topLeft, false);
            g.setColour (kText); g.setFont (mono (10.0f)); g.drawText (typed.getParam (pFrzBars) < 0.5f ? juce::String ("UNTIL OFF") : skc::formatValue (typed.info (pFrzBars), typed.getParam (pFrzBars)).toUpperCase(), r.reduced (6.0f, 3.0f), juce::Justification::bottomLeft, false);
        });
        hexScreen.setBounds (618, 470, 78, 62); addAndMakeVisible (hexScreen);
        const char* mn[4] = { "FADE", "DOPPLER", "SHIMMER", "DE-SHIM" };
        for (int i = 0; i < 4; ++i)
            key (mn[i], { 702 + (i % 2) * 85, 470 + (i / 2) * 32, 82, 30 }, 9.5f,
                 [this, i] { return juce::roundToInt (typed.getParam (pMode)) == i; }, [this, i] { typed.setParamFromUi (pMode, (float) i); }, typed.paramHelp (pMode));
    }
    selectLine (0);
    sk::slate::haunt().open();
    startTimerHz (30);

    for (auto* c : getChildren())                                         // everything made so far is page 1 (except the header)
        if (c != &brand && c != &presetScreen && c != &prevKey && c != &nextKey && c != &helpButton && c != &licenceKey && c != &skinKey && c != &binKey && c != &bypassKey && c != &pageKey1 && c != &pageKey2 && c != &thirdKey && c != &randKey)
            pageOf.push_back ({ c, 0 });

    // =========================================================================
    // EXTRAS: the room on the glass, groove and wobble, duck and freeze (they were small panels on MAIN)
    building = 1;
    {
        const int gy = 72, gh = 264;
        extraPanels.push_back ({ { 20, 64, 860, 280 }, false, 1 });
        glassAt (gy, gh, 1, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawRoom (g, r); });
        roomHit (padRect (gy, gh), false);
        choiceCell (cellRect (false, gy, gh, 0), "ECHO PATH", pPath);
        valueCell (cellRect (false, gy, gh, 1), "STEP", [] { return pStep; });
        valueCell (cellRect (false, gy, gh, 2), "RADIUS", [] { return pDistance; });
        valueCell (cellRect (true, gy, gh, 0), "REAR", [] { return pRearLvl; });
        CellDef lv; lv.r = cellRect (true, gy, gh, 1); lv.pg = 1;
        lv.top = [this] { return "LINE " + juce::String (sel + 1) + " LEVEL"; };
        lv.big = [this] { return skc::formatValue (typed.info (pLvl0 + sel), typed.getParam (pLvl0 + sel)).toUpperCase(); };
        lv.gauge = [this] { return normOf (pLvl0 + sel); };
        auto* lh = addCell (lv); makeValue (lh, [this] { return pLvl0 + sel; }); lh->setTooltip ("The level of the line you clicked in the room (or the wheel over its dot).");
        CellDef tr; tr.r = cellRect (true, gy, gh, 2); tr.pg = 1; tr.top = [] { return juce::String ("TRACK"); };
        tr.big = [this] { const int s = haveView ? view.slots : 2; return juce::String (s >= 8 ? "7.1" : (s >= 6 ? "5.1" : (s == 1 ? "MONO" : "STEREO"))); };
        tr.bot = [this] { return juce::String ((haveView ? view.slots : 2) >= 6 ? "SURROUND" : "ANGLES PAN"); };
        addCell (tr, false);

        extraPanels.push_back ({ { 20, 352, 424, 188 }, false, 1 }); extraCaps.push_back ({ "GROOVE AND WOBBLE", { 34, 357, 300, 14 }, 1 });
        dial (pSwing, "Swing", { 28, 374, 80, 92 }); dial (pHumanize, "Humanize", { 108, 374, 80, 92 }); dial (pGlide, "Glide", { 188, 374, 80, 92 }); dial (pWobRate, "Wob rate", { 268, 374, 80, 92 });
        cycleKey (pWobShape, { 352, 378, 84, 26 });
        key ("TAP", { 352, 410, 84, 56 }, 12.0f, [] { return false; },
             [this]
             {
                 // the average of the last taps sets the Time of every line (keeping their ratios); in sync the song's tempo rules, so it does nothing
                 if (typed.getParam (pSync) > 0.5f) return;
                 const double now = juce::Time::getMillisecondCounterHiRes();
                 if (! taps.empty() && now - taps.back() > 2200.0) taps.clear();
                 taps.push_back (now); if (taps.size() > 5) taps.erase (taps.begin());
                 if (taps.size() < 2) return;
                 const double ms = juce::jlimit (10.0, 2000.0, (taps.back() - taps.front()) / (double) (taps.size() - 1));
                 const float old0 = std::max (10.0f, typed.getParam (pL (0, lTime)));
                 for (int i = 0; i < kLines; ++i) typed.setParamFromUi (pL (i, lTime), (float) juce::jlimit (10.0, 2000.0, ms * typed.getParam (pL (i, lTime)) / old0));
             }, "Tap the beat: the Time of every line follows the last few taps (their ratios stay). With Tempo Sync on, the song's tempo rules instead.");
        note ({ 30, 474, 406, 58 }, [this]
        {
            if (typed.getParam (pSync) > 0.5f) return juce::String ("TAP: TEMPO SYNC IS ON, THE SONG'S TEMPO RULES. SWING DELAYS EVERY OTHER ECHO, HUMANIZE LOOSENS THE TIMING, GLIDE IS HOW SLOWLY A TIME CHANGE SLIDES.");
            const float ms = typed.getParam (pL (0, lTime));
            return "TAP: LINE 1 IS " + juce::String (juce::roundToInt (ms)) + " MS (" + juce::String (60000.0f / juce::jmax (10.0f, ms), 1) + " BPM IN QUARTERS). SWING DELAYS EVERY OTHER ECHO, HUMANIZE LOOSENS THE TIMING, GLIDE IS HOW SLOWLY A TIME CHANGE SLIDES.";
        }, 8.5f);

        extraPanels.push_back ({ { 452, 352, 428, 188 }, false, 1 }); extraCaps.push_back ({ "DUCK", { 466, 357, 190, 14 }, 1 }); extraCaps.push_back ({ "FREEZE AND THE TAIL", { 680, 357, 190, 14 }, 1 });
        cycleKey (pDuckKey, { 462, 378, 204, 26 });
        dial (pDuckAtk, "Attack", { 462, 410, 68, 90 }); dial (pDuckRel, "Release", { 530, 410, 68, 90 }); dial (pDuckSens, "Sens", { 598, 410, 68, 90 });
        cycleKey (pTail, { 678, 378, 194, 26 });
        dial (pFade, "Tail fade", { 682, 410, 90, 90 }); dial (pFrzBars, "Length", { 776, 410, 90, 90 });
        note ({ 462, 506, 408, 28 }, [] { return juce::String ("THE DUCK AND FREEZE DIALS ARE ON MAIN. TAIL: WHAT THE ECHOES DO WHEN THE SONG STOPS."); }, 8.0f);
    }

    // =========================================================================
    // GAME: the band, the place tables on the glass, the magic trail, the wall
    building = 2;
    {
        gameBand (pTrail, "Trail");                                                 // the game dial, THE GAME SENDS, Distance (SkGameBand.h)
        const int gy = 204, gh = 194;
        extraPanels.push_back ({ { 20, 198, 860, 206 }, false, 2 });
        glassAt (gy, gh, 2, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawTables (g, r); });
        roomHit (padRect (gy, gh), true);
        valueCell (cellRect (false, gy, gh, 0), "BETWEEN", [] { return pBetween; });
        valueCell (cellRect (false, gy, gh, 1), "ROOM SIZE", [] { return pSize; });
        valueCell (cellRect (false, gy, gh, 2), "B RADIUS", [] { return pBDistance; });
        actionCell (cellRect (true, gy, gh, 0), "GO TO A", [] { return juce::String ("A"); }, [] { return juce::String ("CIRCLES"); },
                    [this] { return typed.getParam (pBetween) < 0.5f; }, [this] { typed.setParamFromUi (pBetween, 0.0f); }, "Table A: the circles.");
        actionCell (cellRect (true, gy, gh, 1), "GO TO B", [] { return juce::String ("B"); }, [] { return juce::String ("SQUARES"); },
                    [this] { return typed.getParam (pBetween) > 99.5f; }, [this] { typed.setParamFromUi (pBetween, 100.0f); }, "Table B: the squares.");
        actionCell (cellRect (true, gy, gh, 2), "COPY", [] { return juce::String ("A > B"); }, [] { return juce::String ("CLICK"); }, [] { return false; }, [this]
        {
            for (int i = 0; i < 4; ++i) { typed.setParamFromUi (pBAngle0 + i, tableAng (false, i)); typed.setParamFromUi (pBLvl0 + i, typed.getParam (pLvl0 + i)); }
            typed.setParamFromUi (pBDistance, typed.getParam (pDistance));
        }, "Make table B the same as table A, to start from where you are.");

        extraPanels.push_back ({ { 20, 412, 428, 128 }, false, 2 }); extraCaps.push_back ({ "MAGIC TRAIL", { 34, 417, 300, 14 }, 2 });
        dial (pTrail, "Trail", { 28, 432, 74, 100 }); dial (pTrailLen, "Length", { 102, 432, 74, 100 }); dial (pTrailRoot, "Pitch", { 176, 432, 74, 100 }); dial (pTrailSpin, "Spin", { 250, 432, 74, 100 });
        cycleKey (pTrailScale, { 330, 434, 110, 26 });
        key ("FIRE", { 330, 466, 110, 66 }, 12.0f, [] { return false; }, [this] { typed.sendCommand (0); }, "Ring the trail now, with nothing coming in: a short run of the notes, to hear what it does.");

        extraPanels.push_back ({ { 456, 412, 424, 128 }, false, 2 }); extraCaps.push_back ({ "THE WALL . THE OUTPUT", { 470, 417, 300, 14 }, 2 });
        extraScreen ({ 464, 434, 90, 98 }, [this] (juce::Graphics& g, juce::Rectangle<float> r)
        {
            sk::game::titleT<PStyle> (g, r, "THE WALL");
            sk::occ::drawRoom (g, r.withTrimmedTop (16.0f), sk::occ::slotsFor (typed.getTotalNumOutputChannels()), typed.getParam (pOcc) * 0.01f,
                               typed.getParam (pOccSide), typed.getParam (pOccWidth), juce::Colour (0xffff8a6a), pcon::kText, pcon::kTextDim);
        });
        extraScreen ({ 558, 434, 138, 98 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { sk::game::titleT<PStyle> (g, r, "SPEAKERS"); sk::game::drawMetersT<PStyle> (g, r.withTrimmedTop (20.0f).reduced (5.0f, 3.0f), meters); });
        dial (pOcc, "Occl", { 700, 432, 45, 100 }); dial (pOccSide, "Side", { 745, 432, 45, 100 }); dial (pOccWidth, "Width", { 790, 432, 45, 100 }); dial (pOccLeak, "Leak", { 835, 432, 45, 100 });
    }
    building = 0;

    // ---- the strip at the foot (every page): Mix and Output
    mixStrip = std::make_unique<pcon::Strip> (typed, pMix, "MIX");       mixStrip->setBounds (32, 552, 400, 32); addAndMakeVisible (*mixStrip);
    outStrip = std::make_unique<pcon::Strip> (typed, pOutput, "OUTPUT"); outStrip->setBounds (468, 552, 400, 32); addAndMakeVisible (*outStrip);
    markPlated();
    set3D (pcon::load3D());                                                // the 3D look (a test): the user's choice, off until they turn it on
}

// for the screenshot tool (SK_LAYOUT): the page on show as JSON (panels, captions, keys, dials, screens, strips), for the 3D plates' model
void PrismConsole::dumpLayout (const juce::File& f)
{
    auto rect = [] (juce::Rectangle<float> r) { juce::Array<juce::var> a; a.add (r.getX()); a.add (r.getY()); a.add (r.getWidth()); a.add (r.getHeight()); return juce::var (a); };
    auto obj = [] { return juce::var (new juce::DynamicObject()); };
    juce::var root = obj(); root.getDynamicObject()->setProperty ("page", page);
    juce::Array<juce::var> pan, cap, ks, ds, ss, st;
    for (const auto& e : extraPanels) if (e.pg == page) { auto o = obj(); o.getDynamicObject()->setProperty ("r", rect (e.r)); o.getDynamicObject()->setProperty ("well", e.well); pan.add (o); }
    for (const auto& c : extraCaps) if (c.pg == page) { auto o = obj(); o.getDynamicObject()->setProperty ("r", rect (c.r)); o.getDynamicObject()->setProperty ("t", c.t); cap.add (o); }
    for (auto& k : keys) if (k->isVisible())
    {
        auto o = obj(); auto* d = o.getDynamicObject();
        d->setProperty ("r", rect (k->getBounds().toFloat())); d->setProperty ("t", k->text); d->setProperty ("font", k->font);
        d->setProperty ("sw", k->sw); d->setProperty ("screen", k->screenStyle); d->setProperty ("lit", (int) (k->lit.getARGB() & 0xffffff)); ks.add (o);
    }
    for (auto& dl : dials) if (dl->isVisible()) { auto o = obj(); o.getDynamicObject()->setProperty ("r", rect (dl->getBounds().toFloat())); ds.add (o); }
    for (auto& x : extraScreens) if (x->isVisible()) { auto o = obj(); o.getDynamicObject()->setProperty ("r", rect (x->getBounds().toFloat())); ss.add (o); }
    for (auto* x : { &hexScreen, &chainScreen }) if (x->isVisible()) { auto o = obj(); o.getDynamicObject()->setProperty ("r", rect (x->getBounds().toFloat())); o.getDynamicObject()->setProperty ("main", true); ss.add (o); }
    for (auto* x : { mixStrip.get(), outStrip.get() }) if (x != nullptr && x->isVisible()) st.add (rect (x->getBounds().toFloat()));
    auto* d = root.getDynamicObject();
    d->setProperty ("panels", pan); d->setProperty ("caps", cap); d->setProperty ("keys", ks); d->setProperty ("dials", ds); d->setProperty ("screens", ss); d->setProperty ("strips", st);
    f.replaceWithText (juce::JSON::toString (root));
}

void PrismConsole::markPlated()
{
    // 2.27: EXTRAS and GAME have plates too; a key that sits on a screen's glass (GAME's SYNC and SWEEP) stays drawn
    auto pg = [this] (const juce::Component* c) { for (const auto& e : pageOf) if (e.c == c) return e.page; return -1; };
    auto onMain = [&] (const juce::Component* c) { return pg (c) >= 0; };
    auto onGlass = [this, &pg] (const juce::Component* c)
    {
        for (auto& x : extraScreens) if (pg (x.get()) == pg (c) && x->getBounds().expanded (1).contains (c->getBounds())) return true;
        return false;
    };
    for (auto& k : keys) k->plated = onMain (k.get()) && ! k->sw && ! k->screenStyle && ! onGlass (k.get());
    for (auto* k : { &prevKey, &nextKey, &randKey, &pageKey1, &pageKey2, &binKey, &skinKey, &bypassKey }) k->plated = true;   // not the licence key (it goes once the key is in)
    for (auto& d : dials) d->plated = onMain (d.get());
    for (auto& x : extraScreens) x->plated = onMain (x.get());
    for (auto* x : { &brand, &presetScreen, &hexScreen, &chainScreen }) x->plated = true;
    mixStrip->plated = outStrip->plated = true;
}

void PrismConsole::set3D (bool on)
{
    pcon::threeD = on;
    helpButton.setAlpha (show3D() ? 0.0f : 1.0f);   // the plate has the help key (it still takes the click)
    plateCache = {}; sheenCache = {};
    repaint();
}

pcon::Hit* PrismConsole::addHit (juce::Rectangle<int> r)
{
    auto h = std::make_unique<pcon::Hit>(); h->proc = &typed; h->setBounds (r);
    addAndMakeVisible (*h); if (building) reg (*h);
    hits.push_back (std::move (h)); return hits.back().get();
}
pcon::Hit* PrismConsole::addCell (CellDef d, bool interactive)
{
    d.pg = building; const auto r = d.r;
    cellDefs.push_back (std::move (d));
    return interactive ? addHit (r) : nullptr;
}
void PrismConsole::makeValue (pcon::Hit* h, std::function<int()> param)
{
    h->param = std::move (param); h->setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    h->onDown = [this, h] (const juce::MouseEvent&) { if (auto* p = paramOf (h->paramIndex())) { h->startNorm = p->getValue(); p->beginChangeGesture(); h->gest = p; } };
    h->onDrag = [h] (const juce::MouseEvent& e) { if (h->gest != nullptr) h->gest->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, h->startNorm - (float) e.getDistanceFromDragStartY() / (e.mods.isShiftDown() ? 700.0f : 170.0f))); };
    h->onUp = [h] (const juce::MouseEvent&) { if (h->gest != nullptr) h->gest->endChangeGesture(); h->gest = nullptr; };
    h->onDouble = [this, h] (const juce::MouseEvent&) { const int i = h->paramIndex(); if (auto* p = paramOf (i)) { p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 (typed.info (i).def)); p->endChangeGesture(); } };
    h->onWheel = [this, h] (const juce::MouseEvent&, float dy) { if (auto* p = paramOf (h->paramIndex())) { p->beginChangeGesture(); p->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, p->getValue() + (dy > 0 ? 0.03f : -0.03f))); p->endChangeGesture(); } };
}
pcon::Hit* PrismConsole::valueCell (juce::Rectangle<int> r, const juce::String& top, std::function<int()> param, bool rnd)
{
    CellDef d; d.r = r; d.top = [top] { return top; };
    d.big = [this, param] { const int i = param(); return skc::formatValue (typed.info (i), typed.getParam (i)).toUpperCase(); };
    d.gauge = [this, param] { return normOf (param()); };
    auto* h = addCell (std::move (d));
    makeValue (h, param); h->rnd = rnd;
    h->setTooltip (typed.paramHelp (h->paramIndex()) + " Drag up and down; double-click resets; right-click locks it from RND.");
    return h;
}
pcon::Hit* PrismConsole::choiceCell (juce::Rectangle<int> r, const juce::String& top, int param)
{
    CellDef d; d.r = r; d.top = [top] { return top; };
    d.big = [this, param] { const auto& pi = typed.info (param); const int i = juce::roundToInt (typed.getParam (param)); return juce::isPositiveAndBelow (i, pi.numChoices) ? juce::String (pi.choices[i]).toUpperCase() : juce::String(); };
    d.bot = [] { return juce::String ("CLICK TO CHOOSE"); };
    d.on = [] { return true; };
    auto* h = addCell (std::move (d));
    h->param = [param] { return param; };
    h->setTooltip (typed.paramHelp (param) + " Click to choose.");
    h->onUp = [this, h, param] (const juce::MouseEvent& e)
    {
        if (! h->getLocalBounds().contains (e.getPosition())) return;
        const auto& pi = typed.info (param); const int cur = juce::roundToInt (typed.getParam (param));
        juce::PopupMenu m;
        for (int i = 0; i < pi.numChoices; ++i) m.addItem (i + 1, juce::String (pi.choices[i]), true, i == cur);
        m.setLookAndFeel (&getLookAndFeel());   // the menu takes the window's look (a menu has none of its own)
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (h), [this, param] (int res) { if (res > 0) typed.setParamFromUi (param, (float) (res - 1)); });
    };
    return h;
}
pcon::Hit* PrismConsole::actionCell (juce::Rectangle<int> r, const juce::String& top, std::function<juce::String()> big, std::function<juce::String()> bot, std::function<bool()> on, std::function<void()> click, const juce::String& tip)
{
    CellDef d; d.r = r; d.top = [top] { return top; }; d.big = std::move (big); d.bot = std::move (bot); d.on = std::move (on);
    auto* h = addCell (std::move (d));
    h->setTooltip (tip);
    h->onUp = [h, click] (const juce::MouseEvent& e) { if (h->getLocalBounds().contains (e.getPosition()) && click) click(); };
    return h;
}

// ---- dragging the room (EXTRAS) and the place tables (GAME)
namespace
{
    struct Ring { juce::Point<float> c; float R; };
    Ring ringOf (juce::Rectangle<float> r) { return { { r.getCentreX(), r.getCentreY() + 8.0f }, std::min (r.getWidth() * 0.5f - 24.0f, r.getHeight() * 0.5f - 22.0f) }; }
    juce::Point<float> ringAt (const Ring& k, float rad, float deg) { const float a = juce::degreesToRadians (deg); return { k.c.x + std::sin (a) * rad, k.c.y - std::cos (a) * rad }; }
    float ringRad (const Ring& k, float d) { return k.R * (0.2f + 0.8f * juce::jlimit (0.0f, 1.0f, d)); }                  // 0 = near the middle (spread over every speaker), 1 = at the speakers
    float radFrac (const Ring& k, float len) { return juce::jlimit (0.0f, 1.0f, (len / k.R - 0.2f) / 0.8f); }
}

// where line i is placed (its angle before the Echo Path moves it), and how far out (a share of the Distance)
float PrismConsole::placedAng (int i) const
{
    if (haveView) return view.placedAngle[(size_t) i];
    return tableAng (false, i);
}
float PrismConsole::tableAng (bool tableB, int i) const
{
    const int base = tableB ? pBAngle0 : pAngle0;
    double a[4]; for (int q = 0; q < 4; ++q) a[q] = typed.getParam (base + q);
    if (prm::anglesAtDefault (a)) return (float) prm::autoAngle (juce::jlimit (1, 4, juce::roundToInt (typed.getParam (pLines))), i);
    return (float) a[i];
}
void PrismConsole::materialiseAngles (bool tableB)
{
    const int base = tableB ? pBAngle0 : pAngle0;
    double a[4]; for (int q = 0; q < 4; ++q) a[q] = typed.getParam (base + q);
    if (! prm::anglesAtDefault (a)) return;
    const float f[4] = { tableAng (tableB, 0), tableAng (tableB, 1), tableAng (tableB, 2), tableAng (tableB, 3) };
    for (int q = 0; q < 4; ++q) typed.setParamFromUi (base + q, f[q]);
}
float PrismConsole::placedDist (int i) const { return typed.getParam (pDistance) * 0.01f * typed.getParam (pLDist0 + i) * 0.01f; }

void PrismConsole::roomDown (juce::Point<float> p, juce::Rectangle<float> r, bool tables)
{
    const auto k = ringOf (r);
    const int n = juce::jlimit (1, 4, juce::roundToInt (typed.getParam (pLines)));
    const float dB = typed.getParam (pBDistance) * 0.01f;
    float best = 18.0f; dragLine = -1; dragB = false;
    for (int i = 0; i < n; ++i)                                                   // the dots are grabbed where they are placed, not where the Echo Path has taken them
    {
        const float aA = tables ? tableAng (false, i) : placedAng (i);
        const float dd = p.getDistanceFrom (ringAt (k, ringRad (k, placedDist (i)), aA));
        if (dd < best) { best = dd; dragLine = i; dragB = false; }
        if (tables)
        {
            const float db = p.getDistanceFrom (ringAt (k, ringRad (k, dB), tableAng (true, i)));
            if (db < best) { best = db; dragLine = i; dragB = true; }
        }
    }
    dragTables = tables;
    if (dragLine >= 0) { materialiseAngles (dragB); roomDrag (p, r); }
}

void PrismConsole::roomDrag (juce::Point<float> p, juce::Rectangle<float> r)
{
    if (dragLine < 0) return;
    const auto k = ringOf (r);
    const float dx = p.x - k.c.x, dy = p.y - k.c.y, len = std::sqrt (dx * dx + dy * dy), frac = radFrac (k, len);
    if (len > 5.0f) typed.setParamFromUi (dragB ? pBAngle0 + dragLine : pAngle0 + dragLine, (float) juce::roundToInt (juce::radiansToDegrees (std::atan2 (dx, -dy))));
    if (dragB) { typed.setParamFromUi (pBDistance, (float) juce::roundToInt (frac * 100.0f)); return; }
    float g = typed.getParam (pDistance) * 0.01f;
    if (g < 0.05f) { typed.setParamFromUi (pDistance, 100.0f); g = 1.0f; }
    typed.setParamFromUi (pLDist0 + dragLine, (float) juce::roundToInt (juce::jlimit (0.0f, 1.0f, frac / g) * 100.0f));
}

void PrismConsole::roomWheel (juce::Point<float> p, float dy, juce::Rectangle<float> r, bool tables)
{
    roomDown (p, r, tables);
    if (dragLine < 0) return;
    const int idx = (dragB ? pBLvl0 : pLvl0) + dragLine;
    typed.setParamFromUi (idx, juce::jlimit (-24.0f, 6.0f, typed.getParam (idx) + dy * 6.0f));
    dragLine = -1;
}

void PrismConsole::selectLine (int L)
{
    sel = juce::jlimit (0, 3, L);
    for (int i = 0; i < 4; ++i) for (auto* d : lineDials[i]) { d->setVisible (page == 0 && i == sel); d->setAlpha (1.0f); }
    repaint();
}

void PrismConsole::flip (const char* id)
{
    if (auto* prm = typed.state->getParameter (id))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->getValue() < 0.5f ? 1.0f : 0.0f);
        prm->endChangeGesture();
    }
}

static constexpr int kItem3D = 91001;   // the preset menu's 3D item (presets are 1..n, PLACE is 90001-90002)

void PrismConsole::presetMenu()
{
    juce::PopupMenu m;
    const int cur = typed.getPresetIndex();
    sk::fillPresetMenu (m, typed, cur);
    sk::clip::addItems (m, typed, typed.getName());                                   // PLACE: copy / paste between consoles (SkPlaceClip.h)
    m.addSeparator(); m.addItem (kItem3D, "3D look (test)", true, pcon::threeD);   // 2.25: off by default, kept for the user; every page since 2.27
    m.setLookAndFeel (&getLookAndFeel());   // the menu takes the window's look (a menu has none of its own)
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetScreen).withMaximumNumColumns (3),
                     [this] (int r)
                     {
                         if (r == kItem3D) { pcon::save3D (! pcon::threeD); set3D (! pcon::threeD); return; }
                         if (sk::clip::handle (r, typed, typed.getName())) return; if (r > 0) typed.applyPreset (r - 1);
                     });
}

void PrismConsole::timerCallback()
{
    if (typed.copyView (view)) haveView = true;
    { float m8[8]; const int mk = typed.copyMeters (m8); float w8[8]; typed.copyWetMeters (w8); meters.update (m8, mk, w8); }
    t += 1.0f / 30.0f;
    if (pcon::darkSkin)                                                      // the haunting: the glow, the eye, the cracks (about 15 repaints a second)
    {
        sk::slate::haunt().tick (haveView ? juce::jmax (view.inLevel, view.wetLevel) : 0.0f, haveView && view.wetLevel >= 0.98f);
        if ((++hauntTick & 1) == 0) repaint();
    }
    blink = (blink + 1) % 30;
    inSm += (view.inLevel - inSm) * 0.35f;
    if (lastHits >= 0 && view.hits != lastHits) pulses.push_back (0.0f);
    lastHits = view.hits;
    for (auto& a : pulses) a += 1.0f / 30.0f;
    pulses.erase (std::remove_if (pulses.begin(), pulses.end(), [] (float a) { return a > 12.0f; }), pulses.end());
    if (pulses.size() > 10) pulses.erase (pulses.begin());

    for (auto* k : { &prevKey, &nextKey, &bypassKey, &skinKey, &binKey, &licenceKey, &pageKey1, &pageKey2, &thirdKey }) k->refresh();
    if (licenceKey.isVisible() && typed.licensed.load()) licenceKey.setVisible (false);
    for (auto& k : keys) k->refresh();
    for (auto& d : dials) d->refresh();
    for (pcon::Screen* s : { &presetScreen, &hexScreen, &chainScreen }) s->repaint();
    for (auto* st : { mixStrip.get(), outStrip.get() }) if (st != nullptr) st->refresh();
    for (auto& x : extraScreens) x->repaint();
    for (auto& c : cycles)
    {
        const auto& pi = typed.info (c.second); const int i = juce::roundToInt (typed.getParam (c.second));
        const juce::String tx = juce::isPositiveAndBelow (i, pi.numChoices) ? juce::String (pi.choices[i]).toUpperCase() : juce::String();
        if (c.first->text != tx) { c.first->text = tx; c.first->repaint(); }
    }
    if (! startPageDone) { startPageDone = true; if (const char* e = std::getenv ("SK_START_PAGE")) setPage (std::atoi (e)); if (std::getenv ("SK_DARK") != nullptr) skinKey.onClick();
                          if (const char* e3 = std::getenv ("SK_3D")) set3D (std::atoi (e3) != 0);
                          if (const char* lp = std::getenv ("SK_LAYOUT")) dumpLayout (juce::File (juce::String (lp)));
                          if (std::getenv ("SK_PLATE") != nullptr) { platePrint = true; for (auto* c : getChildren()) c->setVisible (false); repaint(); } }     // for the screenshot tool (SK_PLATE: the bare panels, the print for the 3D plate)
    for (auto* d : lineDials[sel]) d->setAlpha (sel < juce::roundToInt (typed.getParam (pLines)) ? 1.0f : 0.45f);          // a line that is off
}

//==============================================================================
void PrismConsole::paint (juce::Graphics& g)
{
    using namespace pcon;
    const auto b = getLocalBounds().toFloat();
    auto panels = [this] (juce::Graphics& gg)
    {
        cream (gg, { 20, 14, 860, 40 });
        if (page >= 1) { for (const auto& e : extraPanels) if (e.pg == page) { if (e.well) well (gg, e.r); else cream (gg, e.r); } }
        else
        {
            cream (gg, { 20, 64, 860, 280 });                                   // the bezel round the glass
            cream (gg, { 20, 352, 280, 188 }); cream (gg, { 308, 352, 292, 188 }); cream (gg, { 608, 352, 272, 188 });
        }
        well (gg, { 20, 548, 860, 40 });                                        // the strip: Mix and Output
    };
    if (show3D())
    {   // the 3D look: the rendered plate (scaled once to the screen's pixels and kept), then the live parts on top
        const float sc = juce::jmax (1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
        const int pw = (int) std::ceil (b.getWidth() * sc), ph = (int) std::ceil (b.getHeight() * sc);
        if (! plateCache.isValid() || plateCache.getWidth() != pw || plateCacheDark != darkSkin || plateCachePage != page)
        {
            plateCache = juce::Image (juce::Image::RGB, pw, ph, false);
            juce::Graphics ig (plateCache); ig.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            ig.drawImage (plates (page).base, juce::Rectangle<float> (0.0f, 0.0f, (float) pw, (float) ph));
            plateCacheDark = darkSkin; plateCachePage = page; sheenCache = {};
        }
        g.setOpacity (1.0f); g.drawImage (plateCache, b);
        // 2.26.2: no ember wash between the panels in the 3D look: the dark skin stays as clean as the light one
    }
    else if (darkSkin)
    {
        sk::slate::backdrop (g, b);
        const float sc = juce::jmax (1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
        const double nowS = sk::slate::Haunt::now();
        if (! panelCache.isValid() || panelCache.getWidth() != (int) std::ceil (b.getWidth() * sc) || nowS - panelCacheAt > 20.0)
        {
            panelCache = juce::Image (juce::Image::ARGB, (int) std::ceil (b.getWidth() * sc), (int) std::ceil (b.getHeight() * sc), true);
            juce::Graphics ig (panelCache); ig.addTransform (juce::AffineTransform::scale (sc));
            panels (ig); sk::slate::windowNails (ig, b);
            panelCacheAt = nowS;
        }
        g.drawImage (panelCache, b);
    }
    else
    {
        g.setGradientFill (juce::ColourGradient (kBack.brighter (0.08f), b.getCentreX(), 0.0f, kBack.darker (0.4f), b.getCentreX(), b.getBottom(), false));
        g.fillRect (b);
        panels (g);
    }
    if (platePrint) return;
    if (page >= 1) { for (const auto& c : extraCaps) if (c.pg == page) caption (g, c.t, c.r, kInk); }
    else
    {
        g.setColour (kLineCols[sel]); g.fillEllipse (34.0f, 359.0f, 8.0f, 8.0f);
        caption (g, "LINE " + juce::String (sel + 1) + " . ITS DELAY", { 48, 357, 240, 12 }, kInk);
        caption (g, "ECHO FX . LINE " + juce::String (sel + 1) + " . ONLY ON THE ECHOES", { 322, 357, 270, 12 }, kInk);
        caption (g, "MOTION AND MODE", { 622, 357, 240, 12 }, kInk);
    }
    grimoire::credit (g, juce::Rectangle<float> (20.0f, (float) kH - 28.0f, (float) kW - 40.0f, 18.0f), col (0xff8a8272), juce::Justification::centred);
}

void PrismConsole::paintOverChildren (juce::Graphics& g)
{
    if (! show3D()) return;
    const auto& sh = pcon::plates (page).sheen;                                   // the glass over the screens catches the light
    if (! sh.isValid()) return;
    const auto b = getLocalBounds().toFloat();
    const float sc = juce::jmax (1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    const int pw = (int) std::ceil (b.getWidth() * sc), ph = (int) std::ceil (b.getHeight() * sc);
    if (! sheenCache.isValid() || sheenCache.getWidth() != pw || sheenCachePage != page || sheenCacheDark != pcon::darkSkin)
    {
        sheenCache = juce::Image (juce::Image::ARGB, pw, ph, true); sheenCachePage = page; sheenCacheDark = pcon::darkSkin;
        juce::Graphics ig (sheenCache); ig.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        ig.drawImage (sh, juce::Rectangle<float> (0.0f, 0.0f, (float) pw, (float) ph));
    }
    g.setOpacity (1.0f); g.drawImage (sheenCache, b);
}

//==============================================================================
void PrismConsole::drawHex (juce::Graphics& g, juce::Rectangle<float> r)
{
    using namespace pcon;
    const int md = juce::jlimit (0, 3, juce::roundToInt (typed.getParam (pMode)));
    const auto c = juce::Point<float> (r.getCentreX(), r.getCentreY() - 2.0f);
    const float R = 28.0f;
    juce::Path hex;
    for (int i = 0; i < 6; ++i)
    {
        const float a = juce::degreesToRadians (30.0f + 60.0f * (float) i);
        const juce::Point<float> p (c.x + std::cos (a) * R * 0.92f, c.y + std::sin (a) * R);
        if (i == 0) hex.startNewSubPath (p); else hex.lineTo (p);
    }
    hex.closeSubPath();
    g.setColour (kText); g.strokePath (hex, juce::PathStrokeType (2.0f, juce::PathStrokeType::mitered));
    const juce::String num = juce::String (md + 1).paddedLeft ('0', 2);
    const juce::Rectangle<float> numBox (c.x - 30.0f, c.y - 14.0f, 60.0f, 28.0f);
    g.setFont (mono (20.0f));
    if (! darkSkin) { g.drawText (num, numBox, juce::Justification::centred, false); return; }

    // 2.27.1, the dark skin: the number is the eye. While there is sound the number squeezes shut into a line and opens as the eye,
    // in the number's own colour; it closes back into the number in silence, and while the mouse is over the hexagon (so it can be read)
    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
    const float dt = (float) juce::jlimit (0.0, 0.2, now - hexEyeT); hexEyeT = now;
    const bool hover = hexScreen.isMouseOver (true);
    hexHover += ((hover ? 1.0f : 0.0f) - hexHover) * (1.0f - std::exp (-dt / 0.12f));
    float m = sk::slate::haunt().eyeOpen() * (1.0f - hexHover);
    auto smooth = [] (float a, float b, float x) { const float t = juce::jlimit (0.0f, 1.0f, (x - a) / (b - a)); return t * t * (3.0f - 2.0f * t); };
    const float squash = 1.0f - smooth (0.0f, 0.5f, m);              // the digits' height: 1 is the number, 0 a line
    const float numW = g.getCurrentFont().getStringWidthFloat (num);
    if (squash > 0.04f)
    {
        juce::Graphics::ScopedSaveState keep (g);
        g.addTransform (juce::AffineTransform::scale (1.0f, squash, c.x, c.y));
        g.drawText (num, numBox, juce::Justification::centred, false);
    }
    const float lid = smooth (0.3f, 0.5f, m) * (1.0f - smooth (0.5f, 0.75f, m));   // the line the number becomes, before it opens
    if (lid > 0.01f) { g.setColour (kText.withAlpha (lid)); g.drawLine (c.x - numW * 0.5f, c.y, c.x + numW * 0.5f, c.y, 1.6f); }
    const float open = smooth (0.5f, 1.0f, m);
    if (open > 0.02f)
    {
        juce::Point<float> look (std::sin ((float) sk::slate::haunt().age() * 0.35f) * 0.3f, 0.0f);
        const auto mp = hexScreen.getMouseXYRelative().toFloat() + hexScreen.getPosition().toFloat();
        if (hexScreen.getBounds().expanded (30).toFloat().contains (mp))
        {
            const auto d = mp - (c + hexScreen.getPosition().toFloat()); const float len = std::max (1.0f, std::sqrt (d.x * d.x + d.y * d.y));
            look = { -d.x / len, -d.y / len };
        }
        // the eye, drawn as the number was: an almond in the number's colour, a pale iris and a slit pupil
        const float w = juce::jmax (numW + 6.0f, 30.0f), h = w * 0.30f * open;
        juce::Path a; a.startNewSubPath (c.x - w * 0.5f, c.y);
        a.quadraticTo (c.x, c.y - h * 2.0f, c.x + w * 0.5f, c.y); a.quadraticTo (c.x, c.y + h * 2.0f, c.x - w * 0.5f, c.y); a.closeSubPath();
        g.setColour (juce::Colours::black.withAlpha (0.7f * open)); g.fillPath (a);
        {
            juce::Graphics::ScopedSaveState keep (g);
            g.reduceClipRegion (a);
            const float ir = juce::jmin (h * 1.15f, w * 0.17f), ix = c.x + look.x * w * 0.16f, iy = c.y + look.y * h * 0.5f;
            g.setGradientFill (juce::ColourGradient (kText.withAlpha (open), ix, iy, kText.darker (0.9f).withAlpha (open), ix + ir, iy + ir, true));
            g.fillEllipse (ix - ir, iy - ir, ir * 2.0f, ir * 2.0f);
            g.setColour (juce::Colours::black.withAlpha (open)); g.fillEllipse (ix - ir * 0.22f, iy - ir * 0.8f, ir * 0.44f, ir * 1.6f);
        }
        g.setColour (kText.withAlpha (open)); g.strokePath (a, juce::PathStrokeType (1.6f));
    }
}

void PrismConsole::drawChain (juce::Graphics& g, juce::Rectangle<float> r)
{
    using namespace pcon;
    g.setColour (kTextDim); g.setFont (mono (9.5f));
    g.drawText (">> ON THE ECHOES, ON EVERY PASS", r.withTrimmedLeft (10.0f).withHeight (18.0f), juce::Justification::centredLeft, false);
    struct Stage { const char* name; bool on; };
    const Stage st[5] = { { "HP", typed.getParam (pL (sel, lHighPass)) > 21.0f }, { "LP", typed.getParam (pL (sel, lLowPass)) < 19990.0f }, { "SAT", typed.getParam (pL (sel, lSat)) > 0.4f },
                          { "DIST", typed.getParam (pL (sel, lDist)) > 0.4f }, { "CRUSH", typed.getParam (pL (sel, lBits)) < 15.95f || typed.getParam (pL (sel, lRate)) > 1.05f } };
    const float w = (r.getWidth() - 20.0f) / 5.0f;
    for (int i = 0; i < 5; ++i)
    {
        const juce::Rectangle<float> b (r.getX() + 10.0f + w * (float) i, r.getY() + 30.0f, w - 6.0f, 22.0f);
        g.setColour (st[i].on ? kLit.withAlpha (0.9f) : kTextDim.withAlpha (0.25f)); g.drawRoundedRectangle (b, 3.0f, 1.2f);
        if (st[i].on) { g.setColour (kLit.withAlpha (0.18f)); g.fillRoundedRectangle (b, 3.0f); }
        g.setColour (st[i].on ? kText : kTextDim.withAlpha (0.6f)); g.setFont (mono (9.0f));
        g.drawText (st[i].name, b, juce::Justification::centred, false);
        if (i < 4) { g.setColour (kTextDim.withAlpha (0.6f)); g.drawText (">", juce::Rectangle<float> (b.getRight() - 2.0f, b.getY(), 8.0f, b.getHeight()), juce::Justification::centred, false); }
    }
}

//==============================================================================
// the glass (every page): a faint grid, the two rules between the cells and the pad, the cells
void PrismConsole::drawGlass (juce::Graphics& g, juce::Rectangle<float> in, juce::Rectangle<int> glass, int pg)
{
    using namespace pcon;
    const auto off = glass.getPosition().toFloat();
    g.setColour (kTextDim.withAlpha (0.10f));
    for (float y = in.getY() + 8.0f; y < in.getBottom(); y += 16.0f)
        for (float x = in.getX() + 108.0f; x < in.getRight() - 104.0f; x += 16.0f) g.fillRect (x, y, 1.0f, 1.0f);
    g.setColour (kTextDim.withAlpha (0.28f));
    g.fillRect (102.0f, in.getY(), 1.0f, in.getHeight()); g.fillRect ((float) glass.getWidth() - 103.0f, in.getY(), 1.0f, in.getHeight());
    for (const auto& c : cellDefs)
        if (c.pg == pg) drawCell (g, c.r.toFloat() - off, c, c.r.getBottom() >= glass.getBottom() - 3);
}

void PrismConsole::drawCell (juce::Graphics& g, juce::Rectangle<float> r, const CellDef& c, bool lastRow)
{
    using namespace pcon;
    const auto lit = darkSkin ? sk::slate::emberHi : kLit;
    const bool on = c.on && c.on();
    if (! lastRow) { g.setColour (kTextDim.withAlpha (0.28f)); g.fillRect (r.getX() + 8.0f, r.getBottom() - 0.5f, r.getWidth() - 16.0f, 1.0f); }
    const juce::String top = c.top ? c.top() : juce::String();
    g.setColour (kTextDim); g.setFont (mono (8.5f));
    g.drawText (darkSkin ? sk::slate::corrupt (top, (int) r.getX() * 17 + (int) r.getY()) : top, r.reduced (9.0f, 6.0f).withHeight (12.0f), juce::Justification::centredLeft, false);
    if (c.big)
    {
        const juce::String b = c.big();
        const auto br = juce::Rectangle<float> (r.getX() + 4.0f, r.getY() + 20.0f, r.getWidth() - 8.0f, r.getHeight() - 40.0f);
        if (on) sk::slate::halo (g, br.getCentre(), 20.0f, lit, 0.12f);
        g.setColour (on ? lit : kText); g.setFont (mono (b.length() > 7 ? 11.0f : (b.length() > 4 ? 14.0f : 18.0f)));
        g.drawFittedText (b, br.toNearestInt(), juce::Justification::centred, 2, 0.8f);
    }
    if (c.gauge)
    {
        const float v = juce::jlimit (0.0f, 1.0f, c.gauge());
        const juce::Rectangle<float> tr (r.getX() + 12.0f, r.getBottom() - 15.0f, r.getWidth() - 24.0f, 4.0f);
        g.setColour (kTextDim.withAlpha (0.25f)); g.fillRoundedRectangle (tr, 2.0f);
        g.setColour (lit.withAlpha (0.9f)); g.fillRoundedRectangle (tr.withWidth (juce::jmax (2.0f, tr.getWidth() * v)), 2.0f);
        if (darkSkin && v >= 0.985f) maxRunes (g, { tr.getRight() - 2.0f, tr.getY() }, (int) r.getX() + (int) r.getY() * 3, 22.0f);
    }
    else if (c.bot)
    {
        g.setColour (kTextDim); g.setFont (mono (8.0f));
        g.drawText (c.bot(), juce::Rectangle<float> (r.getX(), r.getBottom() - 19.0f, r.getWidth(), 12.0f), juce::Justification::centred, false);
    }
}

//==============================================================================
// the pad: a point for each line (time across on a log scale, pitch up), the path through them in line order, the feedback going back round,
// the echoes as hills along the floor, the live spectrum of the echoes behind it all, a cursor for each sound you play
float PrismConsole::lineMsShown (int i) const
{
    const bool sync = typed.getParam (pSync) > 0.5f;
    if ((sync || padLine != i) && haveView && view.lineMs[(size_t) i] > 5.0f) return view.lineMs[(size_t) i];
    return typed.getParam (pL (i, lTime));
}
float PrismConsole::padX (float ms, juce::Rectangle<float> r) const { return r.getX() + 14.0f + (r.getWidth() - 28.0f) * std::log (juce::jlimit (10.0f, 2000.0f, ms) / 10.0f) / std::log (200.0f); }
float PrismConsole::padMs (float x, juce::Rectangle<float> r) const { return 10.0f * std::pow (200.0f, juce::jlimit (0.0f, 1.0f, (x - r.getX() - 14.0f) / (r.getWidth() - 28.0f))); }
float PrismConsole::padY (float st, juce::Rectangle<float> r) const { return juce::jmap (juce::jlimit (-24.0f, 24.0f, st), 24.0f, -24.0f, r.getY() + 40.0f, r.getBottom() - 22.0f); }
float PrismConsole::padSt (float y, juce::Rectangle<float> r) const { return juce::jlimit (-24.0f, 24.0f, juce::jmap (y, r.getY() + 40.0f, r.getBottom() - 22.0f, 24.0f, -24.0f)); }
int PrismConsole::padNearest (juce::Point<float> p, juce::Rectangle<float> r, float within) const
{
    const int n = juce::jlimit (1, 4, juce::roundToInt (typed.getParam (pLines)));
    int best = -1; float bd = within;
    for (int i = 0; i < n; ++i)
    {
        const float d = p.getDistanceFrom ({ padX (lineMsShown (i), r), padY (typed.getParam (pL (i, lPitch)), r) });
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}
void PrismConsole::padDrag (juce::Point<float> p, juce::Rectangle<float> r, bool fine)
{
    const int i = padLine;
    const float st = padSt (p.y, r);
    typed.setParamFromUi (pL (i, lPitch), fine ? std::round (st * 10.0f) / 10.0f : std::round (st * 2.0f) * 0.5f);
    const float ms = padMs (p.x, r);
    if (typed.getParam (pSync) > 0.5f)
    {
        // in sync the point snaps to the note lengths: the nearest to where you drag it, at the song's tempo
        const int cur = juce::jlimit (0, 8, juce::roundToInt (typed.getParam (pL (i, lDiv))));
        const float beat = haveView && view.lineMs[(size_t) i] > 5.0f ? view.lineMs[(size_t) i] / (float) prm::kDivBeats[cur] : 500.0f;
        int best = cur; float bd = 1.0e9f;
        for (int k = 0; k < 9; ++k) { const float d = std::abs (std::log ((float) prm::kDivBeats[k] * beat / ms)); if (d < bd) { bd = d; best = k; } }
        typed.setParamFromUi (pL (i, lDiv), (float) best);
    }
    else typed.setParamFromUi (pL (i, lTime), (float) juce::roundToInt (ms));
}

void PrismConsole::drawPad (juce::Graphics& g, juce::Rectangle<float> r)
{
    using namespace pcon;
    const auto lit = darkSkin ? sk::slate::emberHi : kLit;
    const int n = juce::jlimit (1, 4, juce::roundToInt (typed.getParam (pLines)));
    const int topo = juce::jlimit (0, 3, juce::roundToInt (typed.getParam (pTopology))), md = juce::jlimit (0, 3, juce::roundToInt (typed.getParam (pMode)));
    const bool frozen = haveView ? view.frozen : typed.getParam (pFreeze) > 0.5f, sync = typed.getParam (pSync) > 0.5f;

    // behind: the live spectrum of the echoes, very faint (25 Hz to 20 kHz across)
    if (haveView)
    {
        auto fx = [&] (double f) { return r.getX() + r.getWidth() * (float) (std::log (f / sk::SpecAnalyser::kFLo) / std::log (sk::SpecAnalyser::kFHi / sk::SpecAnalyser::kFLo)); };
        juce::Path line;
        for (int c = 0; c < sk::SpecAnalyser::kCols; ++c)
        {
            const float x = fx (sk::SpecAnalyser::colHz (c)), y = r.getBottom() - juce::jlimit (0.0f, 1.0f, (view.spec[(size_t) c] + 100.0f) / 92.0f) * r.getHeight() * 0.8f;
            if (c == 0) line.startNewSubPath (x, y); else line.lineTo (x, y);
        }
        juce::Path fill (line); fill.lineTo (r.getRight(), r.getBottom()); fill.lineTo (r.getX(), r.getBottom()); fill.closeSubPath();
        g.setColour (juce::Colour (0xff9fe0b4).withAlpha (0.02f)); g.fillPath (fill);
        g.setColour (juce::Colour (0xff9fe0b4).withAlpha (0.06f)); g.strokePath (line, juce::PathStrokeType (1.0f));
    }

    // the grid: time across, pitch up
    g.setFont (mono (8.0f, false));
    for (float m : { 20.0f, 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f })
    {
        const float x = padX (m, r);
        g.setColour (kTextDim.withAlpha (0.22f));
        for (float y = r.getY() + 36.0f; y < r.getBottom() - 4.0f; y += 6.0f) g.fillRect (x, y, 1.0f, 2.0f);
        g.setColour (kTextDim.withAlpha (0.75f));
        g.drawText (m >= 1000.0f ? juce::String (juce::roundToInt (m / 1000.0f)) + " S" : juce::String (juce::roundToInt (m)) + " MS", m >= 2000.0f ? juce::Rectangle<float> (x - 53.0f, r.getBottom() - 14.0f, 50.0f, 12.0f) : juce::Rectangle<float> (x + 3.0f, r.getBottom() - 14.0f, 50.0f, 12.0f),
                    m >= 2000.0f ? juce::Justification::centredRight : juce::Justification::centredLeft, false);
    }
    for (float st : { 12.0f, 0.0f, -12.0f })
    {
        const float y = padY (st, r);
        g.setColour (kTextDim.withAlpha (st == 0.0f ? 0.4f : 0.22f));
        if (st == 0.0f) g.fillRect (r.getX(), y, r.getWidth(), 1.0f);
        else for (float x = r.getX(); x < r.getRight(); x += 7.0f) g.fillRect (x, y, 2.0f, 1.0f);
        g.setColour (kTextDim.withAlpha (0.75f));
        g.drawText ((st > 0.0f ? "+" : "") + juce::String (juce::roundToInt (st)) + " ST", juce::Rectangle<float> (r.getRight() - 48.0f, y - 13.0f, 44.0f, 12.0f), juce::Justification::centredRight, false);
    }

    // the echoes as hills along the floor: a bump at every repeat of every line, as loud as the feedback leaves it
    const float floorY = r.getBottom() - 4.0f, hillH = r.getHeight() * 0.32f;
    float ms[4]; for (int i = 0; i < 4; ++i) ms[i] = juce::jmax (10.0f, lineMsShown (i));
    for (int i = 0; i < n; ++i)
    {
        const float fb = frozen ? 0.97f : juce::jlimit (0.0f, 0.97f, typed.getParam (pL (i, lFeedback)) * 0.01f);
        juce::Path p; p.startNewSubPath (r.getX(), floorY);
        for (float x = r.getX(); x <= r.getRight(); x += 3.0f)
        {
            const float lm = std::log (padMs (x, r));
            float a = 0.0f, amp = 1.0f;
            for (int k = 1; k <= 24 && amp > 0.02f; ++k)
            {
                const float tk = (float) k * ms[i];
                if (tk > 2400.0f) break;
                const float d = (lm - std::log (tk)) / 0.045f;
                a = juce::jmax (a, amp * std::exp (-0.5f * d * d));
                amp *= fb;
            }
            p.lineTo (x, floorY - a * hillH);
        }
        p.lineTo (r.getRight(), floorY); p.closeSubPath();
        g.setColour (kLineCols[i].withAlpha (i == sel ? 0.20f : 0.10f)); g.fillPath (p);
        g.setColour (kLineCols[i].withAlpha (i == sel ? 0.6f : 0.3f)); g.strokePath (p, juce::PathStrokeType (1.0f));
    }
    for (float age : pulses)                                                     // a cursor for every sound you played, at the real speed
    {
        const float m = age * 1000.0f;
        if (m > 10.0f && m < 2000.0f) { g.setColour (lit.withAlpha (0.18f * (1.0f - m / 2000.0f))); g.fillRect (padX (m, r), r.getY() + 34.0f, 1.0f, r.getHeight() - 38.0f); }
    }

    // the path through the points in line order, and the feedback going round from the last to the first
    juce::Point<float> P[4];
    for (int i = 0; i < n; ++i) P[i] = { padX (ms[i], r), padY (typed.getParam (pL (i, lPitch)), r) };
    if (n > 1)
    {
        juce::Path path; path.startNewSubPath (P[0]);
        for (int i = 1; i < n; ++i) path.lineTo (P[i]);
        g.setColour (lit.withAlpha (0.8f)); g.strokePath (path, juce::PathStrokeType (1.8f));
    }
    {
        const auto a = P[n - 1], b = P[0];
        juce::Path back; back.startNewSubPath (a);
        back.cubicTo (a.x + 46.0f, r.getBottom() - 30.0f, b.x - 46.0f, r.getBottom() - 30.0f, b.x, b.y);
        juce::Path dashed; const float dl[2] = { 4.0f, 4.0f };
        juce::PathStrokeType (1.2f).createDashedStroke (dashed, back, dl, 2);
        g.setColour (lit.withAlpha (0.5f)); g.fillPath (dashed);
        const juce::String fbt = "FEEDBACK " + juce::String (juce::roundToInt (typed.getParam (pL (sel, lFeedback)))) + " %";
        g.setColour (lit.withAlpha (0.8f)); g.setFont (mono (8.0f));
        g.drawText (fbt, juce::Rectangle<float> (juce::jlimit (r.getX() + 4.0f, r.getRight() - 120.0f, a.x + 16.0f), r.getBottom() - 46.0f, 116.0f, 12.0f), juce::Justification::centredLeft, false);
    }
    for (int i = 0; i < n; ++i)
    {
        const bool s = i == sel; const float rad = s ? 8.0f : 6.5f;
        if (s) sk::slate::halo (g, P[i], 20.0f, kLineCols[i], 0.35f);
        float flash = 0.0f;
        for (float age : pulses) flash = juce::jmax (flash, juce::jlimit (0.0f, 1.0f, 1.0f - std::abs (age * 1000.0f - ms[i]) / 90.0f));
        g.setColour (juce::Colour (0xff0b0f14)); g.fillEllipse (P[i].x - rad, P[i].y - rad, rad * 2.0f, rad * 2.0f);
        if (flash > 0.0f) { g.setColour (kLineCols[i].withAlpha (0.7f * flash)); g.fillEllipse (P[i].x - rad, P[i].y - rad, rad * 2.0f, rad * 2.0f); }
        g.setColour (kLineCols[i]); g.drawEllipse (P[i].x - rad, P[i].y - rad, rad * 2.0f, rad * 2.0f, 2.0f);
        g.setFont (mono (9.5f)); g.drawText (juce::String (i + 1), juce::Rectangle<float> (P[i].x + rad + 1.0f, P[i].y - rad - 12.0f, 14.0f, 12.0f), juce::Justification::centredLeft, false);
    }
    if (sel < n)                                                                // the bubble of the line you clicked
    {
        const float p = typed.getParam (pL (sel, lPitch));
        // it sits beside the point, where it hides no other point and stays inside the pad
        const juce::Point<float> tries[6] = { { 18.0f, -6.0f }, { -168.0f, -6.0f }, { -75.0f, -52.0f }, { -75.0f, 18.0f }, { 18.0f, -48.0f }, { -168.0f, 14.0f } };
        juce::Rectangle<float> bb;
        for (int k = 0; k < 6; ++k)
        {
            bb = juce::Rectangle<float> (P[sel].x + tries[k].x, P[sel].y + tries[k].y, 150.0f, 34.0f);
            bb.setX (juce::jlimit (r.getX() + 4.0f, r.getRight() - 154.0f, bb.getX()));
            bb.setY (juce::jlimit (r.getY() + 36.0f, r.getBottom() - 56.0f, bb.getY()));
            bool clear = ! bb.expanded (10.0f).contains (P[sel]);
            for (int j = 0; j < n && clear; ++j) if (j != sel && bb.expanded (12.0f).contains (P[j])) clear = false;
            if (clear) break;
        }
        g.setColour (juce::Colour (0xf20b0f14)); g.fillRoundedRectangle (bb, 5.0f);
        g.setColour (kLineCols[sel].withAlpha (0.7f)); g.drawRoundedRectangle (bb, 5.0f, 1.0f);
        g.setFont (mono (9.0f));
        g.setColour (kLineCols[sel]);
        g.drawText ("LINE " + juce::String (sel + 1) + " . " + (sync ? juce::String (kDivNames[juce::jlimit (0, 8, juce::roundToInt (typed.getParam (pL (sel, lDiv))))]) + " . " : juce::String()) + juce::String (juce::roundToInt (ms[sel])) + " MS",
                    bb.reduced (8.0f, 4.0f).withHeight (13.0f), juce::Justification::centredLeft, false);
        g.setColour (kText);
        g.drawText ((p > 0.0f ? "+" : "") + juce::String (p, 1) + " ST . FB " + juce::String (juce::roundToInt (typed.getParam (pL (sel, lFeedback)))) + " %",
                    bb.reduced (8.0f, 4.0f).withTrimmedTop (14.0f), juce::Justification::centredLeft, false);
    }

    // the title and the prompt (top left), what the mouse does (top right)
    const juce::String ttl = ">> " + juce::String (kTopologyNames[topo]).toUpperCase() + " . " + juce::String (kModeNames[md]).toUpperCase() + " . " + juce::String (n) + (n == 1 ? " LINE" : " LINES") + (frozen ? " . HELD" : "");
    const auto tr = juce::Rectangle<float> (r.getX() + 12.0f, r.getY() + 6.0f, r.getWidth() - 200.0f, 14.0f);
    g.setColour (kText); g.setFont (mono (10.5f)); g.drawText (ttl, tr, juce::Justification::centredLeft, false);
    if (darkSkin) sk::slate::flickerRune (g, mono (10.5f), ttl, tr, kScreen);
    float cx = r.getX() + 12.0f;
    const auto pr = juce::Rectangle<float> (cx, r.getY() + 21.0f, r.getWidth() - 200.0f, 13.0f);
    if (darkSkin)                                                              // now and then the prompt types a line nobody sent
    {
        const juce::String w = sk::slate::corrupt (sk::slate::haunt().prompt(), 7);
        if (w.isNotEmpty())
        {
            const juce::String tx = ">> " + w; g.setColour (juce::Colour (0xffe9b89a)); g.setFont (mono (9.5f, false));
            g.drawText (tx, pr, juce::Justification::centredLeft, true);
            cx += g.getCurrentFont().getStringWidthFloat (tx) + 3.0f;
        }
        else { g.setColour (kTextDim); g.setFont (mono (9.5f, false)); g.drawText (">>", pr, juce::Justification::centredLeft, false); cx += 20.0f; }
    }
    else { g.setColour (kTextDim); g.setFont (mono (9.5f, false)); g.drawText (">>", pr, juce::Justification::centredLeft, false); cx += 20.0f; }
    if (blink < 18) { g.setColour (kTextDim); g.fillRect (cx, r.getY() + 22.0f, 6.0f, 10.0f); }
    g.setColour (kTextDim); g.setFont (mono (8.0f));
    g.drawText ("DRAG: TIME . PITCH", juce::Rectangle<float> (r.getRight() - 186.0f, r.getY() + 6.0f, 176.0f, 12.0f), juce::Justification::centredRight, false);
    g.drawText ("WHEEL: FEEDBACK", juce::Rectangle<float> (r.getRight() - 186.0f, r.getY() + 18.0f, 176.0f, 12.0f), juce::Justification::centredRight, false);
}

//==============================================================================
// page 2: the machinery
void PrismConsole::setPage (int p)
{
    page = p; panelCache = {};
    for (auto& e : pageOf) e.c->setVisible (e.page == page);
    if (page == 0) selectLine (sel);
    set3D (pcon::threeD);
}

pcon::Key* PrismConsole::cycleKey (int param, juce::Rectangle<int> b)
{
    auto* k = key ({}, b, 9.5f, [] { return false; }, [this, param] { sk::slate::pickChoice (typed, param, cycles); }, typed.paramHelp (param) + (typed.info (param).numChoices > 2 ? " Click to choose." : " Click to change."));
    cycles.push_back ({ k, param });
    k->lockedFn = [this, param] { return sk::rnd::isLocked (typed, param); };
    k->onLock = [this, param] { sk::rnd::toggleLock (typed, param); };
    return k;
}

// RND: the dials and choice keys on show (whatever page is up, popovers included when open)
std::vector<int> PrismConsole::pageControls()
{
    std::vector<int> out;
    std::function<void (juce::Component&)> walk = [&] (juce::Component& p)
    {
        for (auto* ch : p.getChildren())
        {
            if (! ch->isVisible() || ! ch->isEnabled() || ch == &randKey) continue;
            if (auto* d = dynamic_cast<pcon::Dial*> (ch)) { out.push_back (d->currentIndex()); continue; }
            if (auto* k = dynamic_cast<pcon::Key*> (ch)) { for (auto& ck : cycles) if (ck.first == k) out.push_back (ck.second); continue; }
            if (auto* h = dynamic_cast<pcon::Hit*> (ch)) { if (h->rnd && h->paramIndex() >= 0) out.push_back (h->paramIndex()); continue; }
            if (auto* st = dynamic_cast<pcon::Strip*> (ch)) { out.push_back (st->currentIndex()); continue; }
            walk (*ch);
        }
    };
    walk (*this);
    std::sort (out.begin(), out.end()); out.erase (std::unique (out.begin(), out.end()), out.end());
    return out;
}
void PrismConsole::randomisePage() { randSession.randomise (typed, pageControls()); repaint(); }
void PrismConsole::randMenu()
{
    juce::PopupMenu m;
    m.addItem (1, "Randomise this page");
    m.addItem (2, "Undo the last random", randSession.canUndo());
    m.addItem (3, "Unlock every control on this page");
    m.setLookAndFeel (&getLookAndFeel());   // the menu takes the window's look (a menu has none of its own)
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&randKey), [this] (int r)
    {
        if (r == 1) randomisePage();
        else if (r == 2) randSession.undoLast (typed);
        else if (r == 3) { sk::rnd::unlockAll (typed, pageControls()); repaint(); }
    });
}

pcon::Screen* PrismConsole::extraScreen (juce::Rectangle<int> b, std::function<void (juce::Graphics&, juce::Rectangle<float>)> draw)
{
    auto s = std::make_unique<pcon::Screen>(); s->draw = std::move (draw); s->setBounds (b); addAndMakeVisible (*s); if (building) reg (*s);
    extraScreens.push_back (std::move (s)); return extraScreens.back().get();
}


void PrismConsole::drawTables (juce::Graphics& g, juce::Rectangle<float> r)
{
    using namespace pcon; using namespace sk::game;
    const int slots = haveView ? view.slots : 2;
    g.setColour (kTextDim); g.setFont (mono (9.5f));
    g.drawText (">> TABLE A . TABLE B . NOW", r.withTrimmedLeft (10.0f).withHeight (18.0f), juce::Justification::centredLeft, false);
    const auto c = juce::Point<float> (r.getCentreX(), r.getCentreY() + 8.0f); const float R = std::min (r.getWidth() * 0.5f - 24.0f, r.getHeight() * 0.5f - 22.0f);
    const float tt = now();
    g.setColour (kTextDim.withAlpha (0.25f));
    for (float f : { 0.4f, 0.7f, 1.0f }) g.drawEllipse (c.x - R * f, c.y - R * f, R * 2 * f, R * 2 * f, 1.0f);
    g.drawLine (c.x, c.y - R - 8, c.x, c.y + R + 8, 1.0f); g.drawLine (c.x - R - 8, c.y, c.x + R + 8, c.y, 1.0f);
    auto at = [&] (float rad, float deg) { const float a = juce::degreesToRadians (deg); return juce::Point<float> (c.x + std::sin (a) * rad, c.y - std::cos (a) * rad); };
    static const float s8[7] = { -150, -90, -30, 0, 30, 90, 150 }, s6[5] = { -110, -30, 0, 30, 110 }, s2[2] = { -30, 30 };
    const float* sp = slots >= 8 ? s8 : (slots >= 6 ? s6 : s2); const int ns = slots >= 8 ? 7 : (slots >= 6 ? 5 : 2);
    for (int i = 0; i < ns; ++i) { const auto p = at (R, sp[i]); g.setColour (kTextDim.withAlpha (0.7f)); g.fillRoundedRectangle (p.x - 5.0f, p.y - 4.0f, 10.0f, 8.0f, 2.0f); }
    const int n = juce::jlimit (1, 4, juce::roundToInt (typed.getParam (pLines)));
    const float dB = typed.getParam (pBDistance) * 0.01f, bw = haveView ? view.between : 0.0f;
    auto rad = [&] (float d, int) { return R * (0.2f + 0.8f * juce::jlimit (0.0f, 1.0f, d)); };
    for (int i = 0; i < n; ++i)
    {
        const float aA = tableAng (false, i), aB = tableAng (true, i);
        float dd = aB - aA; while (dd > 180.0f) dd -= 360.0f; while (dd < -180.0f) dd += 360.0f;
        // the way from A to B, drawn as a dotted arc
        for (int k = 0; k <= 24; ++k) { const float u = (float) k / 24.0f; const auto p = at (rad (placedDist (i) + (dB - placedDist (i)) * u, i), aA + dd * u); g.setColour (kLineCols[i].withAlpha (0.22f)); g.fillEllipse (p.x - 1.0f, p.y - 1.0f, 2.0f, 2.0f); }
        const auto pa = at (rad (placedDist (i), i), aA), pb = at (rad (dB, i), aB);
        g.setColour (kLineCols[i].withAlpha (0.8f)); g.drawEllipse (pa.x - 6.0f, pa.y - 6.0f, 12.0f, 12.0f, 1.4f);
        g.setColour (kTableB.withAlpha (0.9f)); g.drawRect (pb.x - 5.5f, pb.y - 5.5f, 11.0f, 11.0f, 1.4f);
        const float ang = placedAng (i), lvl = haveView ? juce::jlimit (0.0f, 1.0f, view.lineLevel[(size_t) i]) : 0.3f, dN = haveView ? view.lineDist[(size_t) i] : placedDist (i);
        const auto p = at (rad (dN, i), ang);
        if (haveView && std::abs (view.lineAngle[(size_t) i] - ang) > 1.5f)                       // the Echo Path turns the line round on top of its place: the ghost is where it sounds now
        {
            const auto gh = at (rad (dN, i), view.lineAngle[(size_t) i]);
            g.setColour (kLineCols[i].withAlpha (0.25f)); g.drawLine (p.x, p.y, gh.x, gh.y, 1.0f);
            g.setColour (kLineCols[i].withAlpha (0.55f)); g.drawEllipse (gh.x - 5.0f, gh.y - 5.0f, 10.0f, 10.0f, 1.4f);
        }
        sk::slate::halo (g, p, 12.0f, kLineCols[i], 0.25f + 0.4f * lvl);
        g.setColour (kLineCols[i]); g.fillEllipse (p.x - 5.0f, p.y - 5.0f, 10.0f, 10.0f);
        g.setColour (juce::Colour (0xff0c0d10)); g.setFont (mono (7.5f)); g.drawText (juce::String (i + 1), juce::Rectangle<float> (p.x - 6.0f, p.y - 5.0f, 12.0f, 10.0f), juce::Justification::centred, false);
    }
    // the magic trail: six notes on the outer ring, each a spark that glows while it rings
    if (haveView)
        for (int k = 0; k < 6; ++k)
        {
            const float l = view.trailLvl[(size_t) k], ang = view.trailAng[(size_t) k];
            if (l < 0.02f) continue;
            for (int tr = 5; tr >= 0; --tr) { const auto q = at (R + 10.0f, ang - 5.0f * (float) tr * (typed.getParam (pTrailSpin) >= 0.0f ? 1.0f : -1.0f)); g.setColour (kText.withAlpha (l * 0.5f * (1.0f - (float) tr / 6.0f))); g.fillEllipse (q.x - 2.0f, q.y - 2.0f, 4.0f, 4.0f); }
            const auto q = at (R + 10.0f, ang); const float sz = 3.0f + 4.0f * l * (0.8f + 0.2f * std::sin (tt * 14.0f + (float) k));
            g.setColour (kText.withAlpha (0.4f + 0.6f * l)); g.drawLine (q.x - sz, q.y, q.x + sz, q.y, 1.2f); g.drawLine (q.x, q.y - sz, q.x, q.y + sz, 1.2f);
        }
    g.setColour (kText); g.fillEllipse (c.x - 3.0f, c.y - 3.0f, 6.0f, 6.0f);
    g.setFont (mono (8.5f)); g.setColour (kTextDim);
    g.drawText ("BETWEEN " + juce::String (juce::roundToInt (bw * 100.0f)) + "%", r.withTrimmedTop (r.getHeight() - 14.0f).withTrimmedLeft (10.0f), juce::Justification::centredLeft, false);
    g.setColour (kLineCols[0]); g.drawText ("O A", r.withTrimmedTop (r.getHeight() - 14.0f).withTrimmedRight (46.0f), juce::Justification::centredRight, false);
    g.setColour (kTableB); g.drawText ("[] B", r.withTrimmedTop (r.getHeight() - 14.0f).withTrimmedRight (8.0f), juce::Justification::centredRight, false);
}

void PrismConsole::drawEchoMap (juce::Graphics& g, juce::Rectangle<float> r)
{
    using namespace pcon; using namespace sk::game;
    titleT<PStyle> (g, r, "THE ECHOES . TIME ACROSS, ANGLE UP");
    const auto a = r.reduced (14.0f, 30.0f).withTrimmedBottom (14.0f);
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (a, 3.0f);
    gridT<PStyle> (g, a, 8, 4);
    const int n = juce::jlimit (1, 4, juce::roundToInt (typed.getParam (pLines)));
    float tmax = 1000.0f; if (haveView) for (int i = 0; i < n; ++i) tmax = std::max (tmax, view.lineMs[(size_t) i] * 5.0f);
    tmax = std::min (8000.0f, tmax);
    g.setColour (kTextDim); g.setFont (mono (8.0f)); g.drawText ("FRONT", a.withHeight (10.0f).translated (3.0f, a.getHeight() * 0.5f - 5.0f), juce::Justification::centredLeft, false);
    g.drawText ("0", a.withTrimmedTop (a.getHeight() + 2.0f).withHeight (11.0f), juce::Justification::centredLeft, false);
    g.drawText (juce::String (juce::roundToInt (tmax)) + " MS", a.withTrimmedTop (a.getHeight() + 2.0f).withHeight (11.0f), juce::Justification::centredRight, false);
    const float play = std::fmod (now() * 0.5f, 1.0f);
    g.setColour (kText.withAlpha (0.3f)); g.fillRect (a.getX() + a.getWidth() * play - 0.5f, a.getY(), 1.0f, a.getHeight());
    for (int i = 0; i < n; ++i)
    {
        const float ms = haveView ? view.lineMs[(size_t) i] : typed.getParam (pL (i, lTime)), fb = typed.getParam (pL (i, lFeedback)) * 0.01f;
        const float ang = haveView ? view.effAngle[(size_t) i] : tableAng (false, i), y = a.getBottom() - a.getHeight() * (ang + 180.0f) / 360.0f;
        float lv = 1.0f;
        for (int k = 1; k * ms <= tmax && k < 40; ++k)
        {
            lv *= std::max (0.05f, fb); const float x = a.getX() + a.getWidth() * (float) k * ms / tmax;
            const float hit = std::exp (-std::abs (x - (a.getX() + a.getWidth() * play)) * 0.06f);
            g.setColour (kLineCols[i].withAlpha (0.25f + 0.6f * lv)); const float rr = 2.0f + 5.0f * lv + 2.5f * hit; g.fillEllipse (x - rr, y - rr, rr * 2.0f, rr * 2.0f);
            if (lv < 0.02f) break;
        }
    }
}

void PrismConsole::drawRoom (juce::Graphics& g, juce::Rectangle<float> r)
{
    using namespace pcon;
    const auto lit = darkSkin ? sk::slate::emberHi : kLit;
    const int slots = haveView ? view.slots : 2;
    g.setColour (kTextDim); g.setFont (mono (9.5f));
    g.drawText (">> " + juce::String (slots >= 8 ? "7.1" : (slots >= 6 ? "5.1" : (slots == 1 ? "MONO" : "STEREO"))) + " ROOM . " + juce::String (prm::kPathNames[juce::jlimit (0, 3, juce::roundToInt (typed.getParam (pPath)))]).toUpperCase(), r.withTrimmedLeft (10.0f).withHeight (18.0f), juce::Justification::centredLeft, false);
    const auto c = juce::Point<float> (r.getCentreX(), r.getCentreY() + 8.0f); const float R = std::min (r.getWidth() * 0.5f - 24.0f, r.getHeight() * 0.5f - 22.0f);
    g.setColour (kTextDim.withAlpha (0.25f));
    for (float f : { 0.4f, 0.7f, 1.0f }) g.drawEllipse (c.x - R * f, c.y - R * f, R * 2 * f, R * 2 * f, 1.0f);
    g.drawLine (c.x, c.y - R - 8, c.x, c.y + R + 8, 1.0f); g.drawLine (c.x - R - 8, c.y, c.x + R + 8, c.y, 1.0f);
    auto at = [&] (float rad, float deg) { const float a = juce::degreesToRadians (deg); return juce::Point<float> (c.x + std::sin (a) * rad, c.y - std::cos (a) * rad); };
    struct Sp { float a; const char* n; };
    std::vector<Sp> sp;
    if (slots >= 8) sp = { { -150, "Lsr" }, { -90, "Ls" }, { -30, "L" }, { 0, "C" }, { 30, "R" }, { 90, "Rs" }, { 150, "Rsr" } };
    else if (slots >= 6) sp = { { -110, "Ls" }, { -30, "L" }, { 0, "C" }, { 30, "R" }, { 110, "Rs" } };
    else sp = { { -30, "L" }, { 30, "R" } };
    for (const auto& s : sp)
    {
        const auto p = at (R, s.a);
        g.setColour (juce::Colour (0xff14161a)); g.fillRoundedRectangle (p.x - 11.0f, p.y - 8.0f, 22.0f, 16.0f, 3.0f);
        g.setColour (lit.withAlpha (0.6f)); g.drawRoundedRectangle (p.x - 11.0f, p.y - 8.0f, 22.0f, 16.0f, 3.0f, 1.2f);
        g.setFont (mono (8.5f)); g.setColour (kText); g.drawText (s.n, juce::Rectangle<float> (p.x - 11.0f, p.y - 8.0f, 22.0f, 16.0f), juce::Justification::centred, false);
    }
    const int n = juce::jlimit (1, 4, juce::roundToInt (typed.getParam (pLines)));
    static const juce::Colour cols[4] = { juce::Colour (0xffff9bb8), juce::Colour (0xff8fd1ff), juce::Colour (0xff9be88a), juce::Colour (0xffffc46b) };
    for (int i = 0; i < n; ++i)
    {
        const float ang = placedAng (i), lvl = haveView ? juce::jlimit (0.0f, 1.0f, view.lineLevel[(size_t) i]) : 0.3f, rr = R * (0.2f + 0.8f * juce::jlimit (0.0f, 1.0f, placedDist (i)));
        const auto p = at (rr, ang);
        if (haveView && std::abs (view.lineAngle[(size_t) i] - ang) > 1.5f)                       // the Echo Path moves it round the room on top of its place: the ring is where it sounds now
        {
            const auto gh = at (rr, view.lineAngle[(size_t) i]);
            g.setColour (cols[i].withAlpha (0.25f)); g.drawLine (p.x, p.y, gh.x, gh.y, 1.0f);
            g.setColour (cols[i].withAlpha (0.55f)); g.drawEllipse (gh.x - 5.0f, gh.y - 5.0f, 10.0f, 10.0f, 1.4f);
        }
        sk::slate::halo (g, p, 12.0f, cols[i], 0.25f + 0.4f * lvl);
        g.setColour (cols[i]); g.fillEllipse (p.x - 5.0f, p.y - 5.0f, 10.0f, 10.0f);
        g.setColour (juce::Colour (0xff0c0d10)); g.setFont (mono (7.5f)); g.drawText (juce::String (i + 1), juce::Rectangle<float> (p.x - 6.0f, p.y - 5.0f, 12.0f, 10.0f), juce::Justification::centred, false);
    }
    g.setColour (kText); g.fillEllipse (c.x - 3.0f, c.y - 3.0f, 6.0f, 6.0f);
}

// the game band: the game dial (top left), THE GAME SENDS with SYNC / SWEEP / sweep time, the Distance (y 64 to 190, as on every console)
sk::band::Look PrismConsole::bandLook() const
{
    sk::band::Look lk; lk.text = pcon::kText; lk.dim = pcon::kTextDim; lk.lit = pcon::darkSkin ? sk::slate::emberHi : pcon::kLit; lk.grid = pcon::kTextDim.withAlpha (0.22f);
    lk.font = [] (float hh, bool b) { return pcon::mono (hh, b); }; return lk;
}
void PrismConsole::gameBand (int param, const juce::String& name)
{
    extraPanels.push_back ({ juce::Rectangle<float> (20, 64, 128, 126), false, 2 }); extraCaps.push_back ({ "THE GAME DIAL", { 32, 68, 112, 14 }, 2 });
    dial (param, name, { 26, 84, 116, 102 });
    extraPanels.push_back ({ juce::Rectangle<float> (156, 64, 588, 126), false, 2 });
    bandWatch = std::make_unique<sk::band::Watch> (typed, param); bandName = name;
    auto* sc = extraScreen ({ 164, 72, 572, 110 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { sk::band::draw (g, r, *bandWatch, typed, bandName, bandLook()); });
    key ("SYNC", { 304, 154, 52, 22 }, 9.5f, [this] { return bandWatch->isSynced(); }, [this] { bandWatch->setSynced (! bandWatch->isSynced()); repaint(); },
         "SYNC on: one round of SWEEP lasts bars of the host's tempo and follows the song while it plays. Off: seconds.");
    bandSlider = std::make_unique<sk::band::Slider> (*bandWatch, bandLook());
    bandSlider->setBounds (362, 156, 220, 18); addAndMakeVisible (*bandSlider); reg (*bandSlider);
    key ("SWEEP", { 588, 154, 62, 22 }, 9.5f, [this] { return bandWatch->isSweeping(); }, [this] { bandWatch->toggleSweep(); },
         "The game dial moves up and down by itself, one round in the time beside it: hear the whole range while you set the rest. Off puts the dial back.");
    bandTime = std::make_unique<sk::band::TimeSlider> (*bandWatch, bandLook());
    bandTime->setBounds (656, 154, 72, 22); addAndMakeVisible (*bandTime); reg (*bandTime);
    bandWatch->onTick = [this, sc] { if (sc->isShowing()) { sc->repaint(); bandSlider->repaint(); bandTime->repaint(); } };
    if (typed.gameDistanceParam() >= 0)
    {
        extraPanels.push_back ({ juce::Rectangle<float> (752, 64, 128, 126), false, 2 }); extraCaps.push_back ({ "DISTANCE", { 764, 68, 112, 14 }, 2 });
        dial (typed.gameDistanceParam(), "Distance", { 758, 82, 116, 104 });
    }
}
