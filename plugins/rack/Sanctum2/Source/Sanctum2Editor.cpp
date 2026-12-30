#include "Sanctum2Editor.h"
#include "Sanctum2Listen.h"
#include <cmath>
#include <algorithm>

using namespace snc;
using namespace snc::ui;

namespace
{
    constexpr float kSweep = 135.0f;   // a dial turns this far either side of the top

    void palette()
    {
        auto& P = sk::rite::pal();
        P.bg = juce::Colour (0xff141110);
        P.panel = juce::Colour (0xff1d2226);
        P.line = juce::Colour (0xff4a3a24);
        P.ink = c::ink;
        P.dim = c::dim;
        P.accent = juce::Colour (0xffe8683a);
        P.accent2 = juce::Colour (0xffffe2b8);
        P.glow = juce::Colour (0xffff9a55);
        sk::rite::applyLight();
    }

    juce::Path rectPath (juce::Rectangle<float> r) { juce::Path p; p.addRectangle (r); return p; }

    // half the size, each pixel the mean of four: scaling a render far down in one step makes its fine lines crawl
    juce::Image halved (const juce::Image& im)
    {
        const int w = im.getWidth() / 2, h = im.getHeight() / 2;
        juce::Image out (im.getFormat(), w, h, false);
        juce::Image::BitmapData a (im, juce::Image::BitmapData::readOnly), b (out, juce::Image::BitmapData::writeOnly);
        const int ps = a.pixelStride;
        for (int y = 0; y < h; ++y)
        {
            const auto* p = a.getLinePointer (y * 2); const auto* q = a.getLinePointer (y * 2 + 1); auto* o = b.getLinePointer (y);
            for (int x = 0; x < w; ++x, p += ps * 2, q += ps * 2, o += b.pixelStride)
                for (int k = 0; k < ps; ++k) o[k] = (juce::uint8) ((p[k] + p[k + ps] + q[k] + q[k + ps] + 2) >> 2);
        }
        return out;
    }
    juce::Image fit (juce::Image im, int w, int h)
    {
        while (im.getWidth() >= w * 2) im = halved (im);
        return im.getWidth() == w && im.getHeight() == h ? im : im.rescaled (w, h, juce::Graphics::highResamplingQuality);
    }
    void drawMark (juce::Graphics&, juce::Rectangle<float>, juce::Colour) {}
}

void snc::ui::inlaid (juce::Graphics& g, const juce::String& t, juce::Rectangle<float> r, juce::Justification j, juce::Colour col, float depth)
{
    g.setColour (juce::Colours::black.withAlpha (0.8f));
    g.drawText (t, r.translated (-0.4f * depth, -0.9f * depth), j, false);
    g.drawText (t, r.translated (0.7f * depth, 1.1f * depth), j, false);
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.drawText (t, r.translated (0.3f * depth, 1.6f * depth), j, false);
    g.setColour (col);
    g.drawText (t, r, j, false);
}

juce::AudioProcessorEditor* Sanctum2Traits::createEditor (sk::SkProcessorBase& p)
{
    palette();
    auto* w = sk::rite::makeEditor<MainEditor> (static_cast<Sanctum2Processor&> (p));
    if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())   // the first window fits the screen
    {
        const auto a = d->userArea;
        const float most = juce::jmin (0.90f * (float) a.getHeight() / (float) lay::H, 0.96f * (float) a.getWidth() / (float) lay::W);
        const float sc = (float) w->getWidth() / (float) lay::W;
        if (most > 0.3f && sc > most) w->setSize (juce::roundToInt ((float) lay::W * most), juce::roundToInt ((float) lay::H * most));
    }
    return w;
}

//==============================================================================
void Spot::setParam (int p)
{
    if (p == param) return;
    param = p;
    rp = dynamic_cast<juce::RangedAudioParameter*> (proc.state->getParameter (proc.info (p).id));
}

bool Spot::hitTest (int x, int y)
{
    if (kind != turn) return true;
    return getLocalBounds().toFloat().getCentre().getDistanceFrom ({ (float) x, (float) y }) <= (float) getWidth() * 0.5f;
}

void Spot::mouseDown (const juce::MouseEvent& e)
{
    down = true;
    if (onGrab) onGrab();
    if (kind != press && rp != nullptr)
    {
        start = rp->getValue();
        dragging = true;
        rp->beginChangeGesture();
        if (kind == slide) mouseDrag (e);
    }
    if (onChange) onChange();
}

void Spot::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging || rp == nullptr) return;
    if (kind == turn)
        rp->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, start + (float) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()) / (e.mods.isShiftDown() ? 1000.0f : 220.0f)));
    else
        rp->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, (e.position.x - 8.0f) / juce::jmax (1.0f, (float) getWidth() - 16.0f)));
}

void Spot::mouseUp (const juce::MouseEvent& e)
{
    if (dragging && rp != nullptr) rp->endChangeGesture();
    dragging = down = false;
    if (kind == press && onClick && getLocalBounds().contains (e.getPosition())) onClick();
    if (onChange) onChange();
}

void Spot::mouseDoubleClick (const juce::MouseEvent&)
{
    if (kind == press || rp == nullptr) return;
    rp->beginChangeGesture(); rp->setValueNotifyingHost (rp->getDefaultValue()); rp->endChangeGesture();
}

void Spot::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    if (kind == press || rp == nullptr || std::abs (w.deltaY) < 1.0e-4f) return;
    const auto& i = proc.info (param);
    const float d = (w.isReversed ? -1.0f : 1.0f) * (w.deltaY > 0 ? 1.0f : -1.0f);
    if (i.kind == 2) proc.setParamFromUi (param, juce::jlimit (0.0f, (float) (i.numChoices - 1), proc.getParam (param) + d));
    else proc.setParamFromUi (param, rp->convertFrom0to1 (juce::jlimit (0.0f, 1.0f, rp->getValue() + 0.02f * d)));
}

//==============================================================================
MainEditor::MainEditor (Sanctum2Processor& p)
    : sk::rite::Editor (p, [] {
          sk::rite::Spec s;
          s.title = "Sanctum 2";
          s.about = "Six results, one dial each. Turn Weight for lean or heavy, Bite for soft or sharp, Punch for smooth or hard, Dirt for ruin, Close for a mouth at the microphone, Space for distance.\n\n"
                    "Behind each dial stands a card. Click a dial to see its card in the middle, and use the arrows beside it (or click the card's name) to put another one there: the dial keeps its meaning, the character changes. "
                    "The card's own knobs turn with the dial, and you can move them by hand too; the dial then works on top of what you set.\n\n"
                    "Same loudness holds every dial at the level that came in, so you judge the change. Changes plays only what Sanctum adds or takes. Limit puts a limiter at the end.\n\n"
                    "Listen hears a few seconds of your sound and sets the dials for what you say it is: a place to start.";
          s.mark = drawMark;
          s.w = lay::W; s.h = lay::H;
          s.gearTip = "Input, output and listening settings";
          return s; }()),
      typed (p), card (p)
{
    groupPresets();
    menuSize (18.0f, 28);
    for (int i = 0; i < kNumDials; ++i)
    {
        auto refresh = [this, i] { repaint (lay::plate (i).expanded (4.0f).getSmallestIntegerContainer()); };
        plates[(size_t) i] = std::make_unique<Spot> (p, Spot::press);
        plates[(size_t) i]->onGrab = [this, i] { select (i); };
        addAndMakeVisible (*plates[(size_t) i]);
        dials[(size_t) i] = std::make_unique<Spot> (p, Spot::turn);
        auto& d = *dials[(size_t) i];
        d.setParam (pDial0 + i); claimMain (pDial0 + i);
        d.setTooltip (juce::String (kDialName[i]) + "\n" + snc::help (pDial0 + i) + " Double-click for 0.");
        d.onGrab = [this, i] { select (i); };
        d.onChange = refresh;
        addAndMakeVisible (d);
        slots[(size_t) i] = std::make_unique<Spot> (p, Spot::slide);
        slots[(size_t) i]->onGrab = [this, i] { select (i); };
        slots[(size_t) i]->onChange = refresh;
        addAndMakeVisible (*slots[(size_t) i]);
        claimMain (pCard0 + i);
    }
    card.onName = [this] { cardMenu(); };
    addAndMakeVisible (card);

    auto word = [] (const char* w) { return [w] { return juce::String (w); }; };
    key (lay::bypass, word ("Bypass"), "Pass the sound through untouched", [this]
    {
        if (auto* b = typed.state->getParameter ("bypass")) { b->beginChangeGesture(); b->setValueNotifyingHost (b->getValue() > 0.5f ? 0.0f : 1.0f); b->endChangeGesture(); }
    }, [this] { auto* b = typed.state->getParameter ("bypass"); return b != nullptr && b->getValue() > 0.5f; });
    auto stepPreset = [this] (int d) { const int n = typed.numPresets(), cur = typed.getPresetIndex(); if (n > 0) typed.applyPreset (((juce::isPositiveAndBelow (cur, n) ? cur : (d > 0 ? -1 : 0)) + d + n) % n); };
    key (lay::prev, word ("<"), "The preset before", [stepPreset] { stepPreset (-1); }, {}, 17.0f);
    key (lay::next, word (">"), "The next preset", [stepPreset] { stepPreset (1); }, {}, 17.0f);
    key (lay::cardL, word ("<"), "Another card behind this dial", [this] { stepCard (-1); }, {}, 19.0f);
    key (lay::cardR, word (">"), "Another card behind this dial", [this] { stepCard (1); }, {}, 19.0f);
    key (lay::listen, [this] { return listenLeft > 0 ? juce::String ("Hearing") : juce::String ("Listen"); },
         "Say what the sound is, press this and play a few seconds: Sanctum sets the dials as a place to start", [this]
         {
             if (listenLeft > 0) { listenLeft = 0; typed.sendCommand (2); return; }   // pressed again: never mind
             listenLeft = 30 * 20; repaint (lay::listen.expanded (5));
             typed.sendCommand (1);
         }, [this] { return listenLeft > 0; }, 17.0f);
    for (int i = 0; i < 6; ++i)
        key (lay::what (i), word (kWhat[i]), "What the sound is, for Listen", [this, i] { typed.setParamFromUi (pWhat, (float) i); }, [this, i] { return juce::roundToInt (typed.getParam (pWhat)) == i; });
    key (lay::same, word ("Same loudness"), snc::help (pSame), [this] { toggle (pSame); }, [this] { return typed.getParam (pSame) > 0.5f; });
    key (lay::changes, word ("Changes"), snc::help (pDelta), [this] { toggle (pDelta); }, [this] { return typed.getParam (pDelta) > 0.5f; }, 14.0f);
    key (lay::limit, word ("Limit"), juce::String (snc::help (pLimit)) + " Click once for on, again for off.", [this]
    {
        const bool on = typed.getParam (pLimit) > 0.5f;
        if (on && stage != kNumDials) { select (kNumDials); return; }   // it is on, and you are looking elsewhere: show its card first
        toggle (pLimit);
        select (on ? 0 : (int) kNumDials);
    }, [this] { return typed.getParam (pLimit) > 0.5f; });
    for (int q : { (int) pSame, (int) pDelta, (int) pLimit, (int) pLimCard, (int) pWhat }) claimMain (q);
    setting (pInput, "Input");
    setting (pOutput, "Output");
    outputSettings();

    // the frame's own preset list, gear and help answer the mouse as ever; the window draws their keys
    for (auto* k : getChildren())
    {
        if (dynamic_cast<sk::rite::Chip*> (k) != nullptr) { chipC = k; k->setAlpha (0.0f); }
        if (dynamic_cast<sk::rite::Glyph*> (k) != nullptr) k->setAlpha (0.0f);
    }
    stage = juce::jlimit (0, (int) kNumDials, (int) typed.state->state.getProperty ("lookingAt", 0));
    stageR = lay::mid.reduced (14);
    resized();
    clock.fn = [this] { frame(); };
    clock.startTimerHz (30);
    frame();
}

MainEditor::~MainEditor() { clock.stopTimer(); }

Spot* MainEditor::key (juce::Rectangle<int> r, std::function<juce::String()> text, const juce::String& tip, std::function<void()> click, std::function<bool()> litFn, float font)
{
    auto s = std::make_unique<Spot> (typed, Spot::press);
    s->setBounds (r);
    s->text = std::move (text); s->onClick = std::move (click); s->lit = std::move (litFn); s->font = font;
    s->setTooltip (tip);
    s->onChange = [this, r] { repaint (r.expanded (5)); };
    addAndMakeVisible (*s);
    keys.push_back (std::move (s));
    return keys.back().get();
}

void MainEditor::resized()
{
    sk::rite::Editor::resized();
    if (plates[0] == nullptr) return;
    for (int i = 0; i < kNumDials; ++i)
    {
        plates[(size_t) i]->setBounds (lay::plate (i).toNearestInt());
        const auto d = lay::dial (i);
        dials[(size_t) i]->setBounds (juce::Rectangle<float> (d.x - 70, d.y - 70, 140, 140).toNearestInt());
        const auto s = lay::slot (i);
        slots[(size_t) i]->setBounds (juce::Rectangle<float> (s.x - 8, s.y - 13, lay::kSlotW + 16, 26).toNearestInt());
    }
    card.setBounds (lay::card);
    if (chipC != nullptr) chipC->setBounds (lay::preset);
    int n = 0;
    for (auto* k : getChildren()) if (dynamic_cast<sk::rite::Glyph*> (k) != nullptr) k->setBounds (n++ == 0 ? lay::gear : lay::help);
}

void MainEditor::select (int s)
{
    if (s == stage) return;
    stage = s;
    typed.state->state.setProperty ("lookingAt", s, nullptr);
    repaint();
}

void MainEditor::stepCard (int d)
{
    const auto& c = cardsOf (stage);
    const int n = (int) c.size(), cur = juce::roundToInt (typed.getParam (cardParam (stage)));
    typed.setParamFromUi (cardParam (stage), (float) ((cur + d + n) % n));
}

void MainEditor::cardMenu()
{
    juce::PopupMenu m;
    m.addSectionHeader (stage < kNumDials ? juce::String (kDialName[stage]) + " is made by" : juce::String ("The limit is held by"));
    const auto& c = cardsOf (stage);
    for (size_t i = 0; i < c.size(); ++i) m.addItem ((int) i + 1, kModule[c[i]], true, c[i] == cardAt (stage));
    m.addSeparator();
    m.addItem (100, "Put this card's knobs back");
    m.setLookAndFeel (&getLookAndFeel());
    m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (card.localAreaToGlobal (juce::Rectangle<int> (20, 10, 179, 50))), [safe = juce::Component::SafePointer<MainEditor> (this)] (int r)
    {
        if (safe == nullptr || r <= 0) return;
        if (r < 100) { safe->typed.setParamFromUi (cardParam (safe->stage), (float) (r - 1)); return; }
        for (int q : moduleParams (safe->cardAt (safe->stage))) if (std::abs (safe->typed.getParam (q) - kParams[q].def) > 1.0e-5f) safe->typed.setParamFromUi (q, kParams[q].def);
    });
}

// 30 times a second: what has changed is drawn again, and nothing else
void MainEditor::frame()
{
    typed.copyView (view);
    const int id = cardAt (stage);
    const float x = stage < kNumDials ? typed.getParam (pDial0 + stage) / 100.0f : 0.0f;
    const bool playing = view.card[stage] == id && view.on[stage] > 0.0f;
    if (card.module() != id) repaint (lay::mid);
    card.tick (view, id, x, playing);
    for (int i = 0; i < kNumDials; ++i)
    {
        const int m = cardAt (i), sp = smallParam (m);
        slots[(size_t) i]->setParam (sp);
        slots[(size_t) i]->setTooltip (juce::String (kParams[sp].name) + "\n" + snc::help (sp));
        const int look[3] = { pDial0 + i, pCard0 + i, sp };
        bool moved = false;
        for (int q : look) if (std::abs (typed.getParam (q) - last[(size_t) q]) > 1.0e-6f) { last[(size_t) q] = typed.getParam (q); moved = true; }
        if (moved) repaint (lay::plate (i).expanded (4.0f).getSmallestIntegerContainer());
    }
    for (int q = pLimit; q <= pWhat; ++q) if (std::abs (typed.getParam (q) - last[(size_t) q]) > 1.0e-6f) { last[(size_t) q] = typed.getParam (q); repaint (lay::foot); }
    juce::String name = juce::isPositiveAndBelow (typed.getPresetIndex(), typed.numPresets()) ? typed.presetName (typed.getPresetIndex()) : juce::String ("Custom");
    if (typed.presetIsEdited()) name += " *";
    if (name != presetName) { presetName = name; repaint (0, 0, lay::W, 80); }
    if (auto* b = typed.state->getParameter ("bypass")) { const bool on = b->getValue() > 0.5f; if (on != wasBypassed) { wasBypassed = on; repaint (lay::bypass.expanded (5)); } }
    // Listen: three seconds of sound (silence does not count), or it gives up after twenty
    if (listenLeft > 0)
    {
        if (--listenLeft == 0) typed.sendCommand (2);
        else if (listenLeft < 30 * 20 - 8 && view.heardSec >= 3.0f)
        {
            listenLeft = 0;
            typed.sendCommand (2);
            const auto s = suggest (juce::roundToInt (typed.getParam (pWhat)), view);
            for (int i = 0; i < kNumDials; ++i) typed.setParamFromUi (pDial0 + i, s[(size_t) i]);
        }
        if (listenLeft == 0) repaint (lay::listen.expanded (5));
    }
    // the gem beats with what comes out
    const float want = juce::jlimit (0.15f, 1.0f, (view.peakDb + 48.0f) / 44.0f), g2 = glow + (want > glow ? 0.5f : 0.12f) * (want - glow);
    if (std::abs (g2 - glow) > 0.004f) { glow = g2; repaint (juce::Rectangle<float> (60, 60).withCentre (lay::logo).toNearestInt()); }
    repaint (lay::screen.expanded (2));
}

//==============================================================================
void MainEditor::refit (float s)
{
    if (std::abs (s - fitted) < 0.002f && base.isValid()) return;
    fitted = s;
    const int w = juce::roundToInt ((float) lay::W * s), h = juce::roundToInt ((float) lay::H * s);
    base = fit (asset ("win_base_jpg"), w, h);
    lit = fit (asset ("win_lit_jpg"), w, h);
}

void MainEditor::lightUp (juce::Graphics& g, const juce::Path& where, float alpha)
{
    juce::Graphics::ScopedSaveState s (g);
    g.reduceClipRegion (where);
    g.setOpacity (alpha);
    g.drawImage (lit, getLocalBounds().toFloat());
    g.setOpacity (1.0f);
}

const juce::Image& MainEditor::thumb (int module)
{
    auto& im = thumbs[module];
    if (! im.isValid())
    {
        Card c (typed);   // the card as it stands at rest, made small once
        c.tick ({}, module, 0.0f, false);
        im = halved (c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f));
    }
    return im;
}

void MainEditor::drawKey (juce::Graphics& g, const Spot& s)
{
    const auto r = s.getBounds().toFloat();
    if (! g.getClipBounds().toFloat().intersects (r)) return;
    const bool on = s.lit && s.lit();
    if (on) lightUp (g, rectPath (r.expanded (2.5f)));
    else if (s.over) lightUp (g, rectPath (r.expanded (2.5f)), 0.16f);
    g.setFont (serif (s.font));
    const auto t = r.translated (0.0f, s.down ? 0.4f : -0.8f);
    if (on) { g.setColour (juce::Colours::white.withAlpha (0.35f)); g.drawText (s.text(), t.translated (0.0f, 0.9f), juce::Justification::centred, false); g.setColour (c::dark); g.drawText (s.text(), t, juce::Justification::centred, false); }
    else inlaid (g, s.text(), t, juce::Justification::centred, s.over ? juce::Colours::white : c::ink, 0.8f);
}

void MainEditor::drawDial (juce::Graphics& g, int i)
{
    const auto pl = lay::plate (i);
    if (! g.getClipBounds().toFloat().intersects (pl)) return;
    const auto d = lay::dial (i);
    const float v = typed.getParam (pDial0 + i);
    const bool two = twoWay (i);
    const float deg = two ? kSweep * v / 100.0f : -kSweep + 2.0f * kSweep * v / 100.0f, from = two ? 0.0f : -kSweep;
    // the chosen dial's frame
    if (stage == i)
    {
        juce::Path p; p.addRectangle (pl.reduced (2.0f)); p.addRectangle (pl.reduced (16.0f)); p.setUsingNonZeroWinding (false);
        lightUp (g, p);
    }
    // the arc
    if (std::abs (deg - from) > 0.4f)
    {
        juce::Path p;
        const float a0 = juce::degreesToRadians (juce::jmin (deg, from)), a1 = juce::degreesToRadians (juce::jmax (deg, from));
        p.addPieSegment (d.x - 67, d.y - 67, 134, 134, a0, a1, 45.0f / 67.0f);
        lightUp (g, p);
    }
    // the small slider
    auto& sl = *slots[(size_t) i];
    const auto s0 = lay::slot (i);
    const float sx = s0.x + sl.norm() * lay::kSlotW;
    if (sl.norm() > 0.004f) lightUp (g, rectPath ({ s0.x - 4.0f, s0.y - 7.0f, sx - s0.x + 4.0f, 14.0f }));
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    {
        g.setColour (juce::Colours::black.withAlpha (0.45f)); g.fillPath (sk::gm::diamondPath ({ sx + 1.6f, s0.y + 2.4f }, 9.0f));
        g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillPath (sk::gm::diamondPath ({ sx + 2.4f, s0.y + 3.6f }, 10.0f));
        g.setOpacity (1.0f);
        g.drawImage (asset ("win_stud_png"), { sx - 10.0f, s0.y - 10.0f, 20.0f, 20.0f });
    }
    // the fluted cap: one flute's worth of steps, then it repeats; the pointer turns all the way
    {
        const auto& kn = asset ("win_knob_png");
        const int n = 9, fw = kn.getWidth(), f = ((juce::roundToInt (deg / 2.0f) % n) + n) % n;
        const float w = (float) fw * 0.5f;
        g.drawImage (kn, juce::roundToInt (d.x - w * 0.5f), juce::roundToInt (d.y - w * 0.5f), juce::roundToInt (w), juce::roundToInt (w), 0, f * fw, fw, fw);
        const auto& pt = asset ("win_pointer_png");
        const float pw = (float) pt.getWidth() * 0.5f;
        g.drawImageTransformed (pt, juce::AffineTransform::scale (0.5f).translated (-pw * 0.5f, -pw * 0.5f).rotated (juce::degreesToRadians (deg)).translated (d.x, d.y));
    }
    g.setFont (serif (17.0f));
    inlaid (g, (two && v > 0.5f ? "+" : "") + juce::String (juce::roundToInt (v)), { d.x - 50, pl.getY() + 156, 100, 22 }, juce::Justification::centred, std::abs (v) < 0.5f ? c::dim : c::ember);
    // the words
    const float tx = lay::textX (i), ty = pl.getY();
    const int m = cardAt (i), sp = smallParam (m);
    g.setFont (serif (29.0f));
    inlaid (g, kDialName[i], { tx, ty + 17, 124, 34 }, juce::Justification::centredLeft, c::ember, 1.2f);
    g.setFont (ital (15.0f));
    inlaid (g, kDialLine[i], { tx, ty + 50, 128, 20 }, juce::Justification::centredLeft, c::dim, 0.7f);
    g.setFont (serif (20.0f));
    inlaid (g, kModule[m], { tx, ty + 90, 160, 26 }, juce::Justification::centredLeft, c::ink);
    g.setFont (serif (15.5f));
    inlaid (g, smallName (m), { tx, ty + 126, 100, 22 }, juce::Justification::centredLeft, c::dim, 0.7f);
    inlaid (g, formatValue (kParams[sp], typed.getParam (sp)), { tx + 40, ty + 126, lay::kSlotW - 40, 22 }, juce::Justification::centredRight, c::ink, 0.7f);
    g.setOpacity (1.0f);
    g.drawImage (thumb (m), lay::thumb (i));
}

void MainEditor::drawStrip (juce::Graphics& g)
{
    const auto r = lay::screen.toFloat();
    if (! g.getClipBounds().toFloat().intersects (r)) return;
    const auto in = r.reduced (9.0f, 7.0f);
    const float cy = in.getCentreY(), hh = in.getHeight() * 0.5f, dx = in.getWidth() / (float) snc::Dsp::kStrip;
    g.setColour (c::gold.withAlpha (0.20f)); g.fillRect (in.getX(), cy - 0.4f, in.getWidth(), 0.8f);
    auto size = [hh] (float p) { return hh * juce::jlimit (0.0f, 1.0f, std::pow (juce::jmax (0.0f, p), 0.6f)); };
    juce::Path was, is;
    for (int k = 0; k < snc::Dsp::kStrip; ++k)
    {
        const float x = in.getX() + (float) k * dx, a = size (view.before[k]), b = size (view.after[k]);
        if (a > 0.3f) was.addRectangle (x, cy - a, dx + 0.15f, 2.0f * a);
        if (b > 0.3f) is.addRectangle (x, cy - b, dx * 0.62f, 2.0f * b);
    }
    g.setColour (c::ink.withAlpha (0.24f)); g.fillPath (was);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffffb27a), 0.0f, cy, juce::Colour (0xffd2481f), 0.0f, in.getY(), false));
    g.setOpacity (0.9f); g.fillPath (is);
}

void MainEditor::paint (juce::Graphics& g)
{
    refit (juce::jlimit (0.5f, 2.0f, g.getInternalContext().getPhysicalPixelScaleFactor()));
    g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
    g.drawImage (base, getLocalBounds().toFloat());
    lightUp (g, rectPath (juce::Rectangle<float> (58, 58).withCentre (lay::logo)), glow);

    // the title
    g.setFont (serif (36.0f));
    inlaid (g, "Sanctum 2", { 100, 12, 300, 42 }, juce::Justification::centredLeft, c::ink, 1.4f);
    g.setFont (ital (15.0f));
    inlaid (g, "six results, one dial each", { 101, 50, 300, 20 }, juce::Justification::centredLeft, c::dim, 0.7f);

    for (int i = 0; i < kNumDials; ++i) drawDial (g, i);

    // the middle: the light round the well, whose card this is, and one gem for each card that could stand here
    {
        const auto m = lay::mid.toFloat();
        juce::Path p; p.addRectangle (m.reduced (12.0f)); p.addRectangle (m.reduced (24.0f)); p.setUsingNonZeroWinding (false);
        lightUp (g, p);
        g.setFont (ital (17.0f));
        inlaid (g, stage < kNumDials ? juce::String (kDialName[stage]) + " is made by" : juce::String ("The limit is held by"), { m.getX(), 111, m.getWidth(), 20 }, juce::Justification::centred, c::ink.withAlpha (0.85f), 0.8f);
        const auto& cs = cardsOf (stage);
        const int now = cardAt (stage);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.setOpacity (1.0f);
        for (size_t k = 0; k < cs.size(); ++k)
        {
            const float x = m.getCentreX() + ((float) k - 0.5f * (float) (cs.size() - 1)) * 24.0f;
            g.drawImage (asset (cs[k] == now ? "win_dot_on_png" : "win_dot_off_png"), { x - 10.0f, 645.0f, 20.0f, 20.0f });
        }
    }

    // the keys, and the frame's own three
    for (auto& k : keys) drawKey (g, *k);
    if (g.getClipBounds().getY() < 80)
    {
        g.setFont (serif (17.0f));
        juce::String shown = presetName;
        inlaid (g, shown, lay::preset.toFloat().reduced (10.0f, 0.0f).translated (0.0f, -0.8f), juce::Justification::centred, c::ink, 0.8f);
        g.setFont (serif (18.0f));
        inlaid (g, "?", lay::help.toFloat().translated (0.0f, -0.8f), juce::Justification::centred, c::ink, 0.8f);
        const auto gc = lay::gear.toFloat().getCentre().translated (0.0f, -0.6f);
        juce::Path cog;
        for (int k = 0; k < 16; ++k)
        {
            const float a = juce::MathConstants<float>::twoPi * ((float) k + 0.5f) / 16.0f, rr = (k / 1) % 2 == 0 ? 8.4f : 6.2f;
            const float a2 = juce::MathConstants<float>::twoPi * ((float) k + 1.5f) / 16.0f;
            const juce::Point<float> p0 (gc.x + rr * std::cos (a), gc.y + rr * std::sin (a)), p1 (gc.x + rr * std::cos (a2), gc.y + rr * std::sin (a2));
            if (k == 0) cog.startNewSubPath (p0); else cog.lineTo (p0);
            cog.lineTo (p1);
        }
        cog.closeSubPath();
        cog.addEllipse (gc.x - 2.9f, gc.y - 2.9f, 5.8f, 5.8f);
        cog.setUsingNonZeroWinding (false);
        g.setColour (juce::Colours::black.withAlpha (0.8f)); g.fillPath (cog, juce::AffineTransform::translation (0.6f, 1.0f));
        g.setColour (c::ink); g.fillPath (cog);
    }
    drawStrip (g);
    if (g.getClipBounds().getBottom() > 815)
    {
        g.setFont (ital (13.0f));
        inlaid (g, brand::versionLabel() + (view.latencyMs > 0.05f ? juce::String (", ") + juce::String (view.latencyMs, 1) + " ms" : juce::String()), { 40, 818, 300, 18 }, juce::Justification::centredLeft, c::dim, 0.5f);
        inlaid (g, view.channels >= 8 ? "7.1" : view.channels >= 6 ? "5.1" : view.channels == 1 ? "Mono" : "Stereo", { 860, 818, 300, 18 }, juce::Justification::centredRight, c::dim, 0.5f);
    }
}
