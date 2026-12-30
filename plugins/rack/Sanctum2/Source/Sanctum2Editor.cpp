#include "Sanctum2Editor.h"
#include "Sanctum2Listen.h"
#include <cmath>

using namespace snc;
using namespace snc::ui;

namespace
{
    void palette()
    {
        auto& P = sk::rite::pal();
        P.bg = c::ground; P.panel = c::side; P.line = juce::Colour (0xff4a3a24); P.ink = c::ink; P.dim = c::dim;
        P.accent = juce::Colour (0xffe8683a); P.accent2 = juce::Colour (0xffffe2b8); P.glow = c::warm;
        sk::rite::applyLight();
    }
    void drawMark (juce::Graphics&, juce::Rectangle<float>, juce::Colour) {}
    void text (juce::Graphics& g, const juce::String& t, juce::Font f, juce::Rectangle<float> r, juce::Colour col, juce::Justification j = juce::Justification::left)
    {
        const float w = juce::GlyphArrangement::getStringWidth (f, t);
        if (w > r.getWidth()) f.setHorizontalScale (juce::jmax (0.72f, r.getWidth() / w));
        g.setFont (f); g.setColour (col); g.drawText (t, r, j, false);
    }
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

void Key::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    const bool on = lit && lit(), over = isMouseOver();
    if (! bare)
    {
        g.setColour (on ? c::lit : over ? c::key.brighter (0.14f) : c::key); g.fillRoundedRectangle (r, 5.0f);
        g.setColour (c::gold.withAlpha (over ? 0.8f : 0.42f)); g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);
    }
    text (g, words(), strong (15.5f), r.reduced (4.0f, 0.0f), bare ? on ? c::ember : over ? juce::Colours::white : c::ink : on ? c::dark : c::ink, juce::Justification::centred);
}

//==============================================================================
Chain::Chain (Sanctum2Processor& p) : proc (p) { setTooltip ("The chain\nThe sound goes through these from the top down. Click one to see it, drag it to put it somewhere else."); setMouseCursor (juce::MouseCursor::PointingHandCursor); }

void Chain::drawRow (juce::Graphics& g, int s, float y, bool lifted)
{
    const bool lim = s == kNumDials, on = ! lim || proc.getParam (pLimit) > 0.5f;
    const int m = card (s); const auto& l = look (m);
    const auto r = juce::Rectangle<float> (12, y, 216, kRow);
    if (lifted) { g.setColour (juce::Colours::black.withAlpha (0.4f)); g.fillRoundedRectangle (r.translated (3, 5), 5); }
    if (! on)
    {
        g.setColour (c::gold.withAlpha (0.35f)); g.drawRoundedRectangle (r.reduced (0.5f), 5, 1);
        text (g, "Limit", serif (18), { 58, y, 100, kRow - 2.0f }, c::dim); text (g, "off", plain (14), { 150, y, 66, kRow }, c::dim, juce::Justification::right);
        return;
    }
    g.setColour (l.p); g.fillRoundedRectangle (r, 5); g.setColour (lifted ? c::ember : l.g.withAlpha (0.5f)); g.drawRoundedRectangle (r.reduced (lifted ? 0.75f : 2.5f), 4, lifted ? 1.5f : 1.0f);
    drawSigil (g, l.sigil, { r.getX() + 3, y + 3, 39, 39 }, l.g);
    text (g, lim ? "Limit" : kDialName[s], serif (18.5f), { 58, y + 3, 100, 22 }, l.i); text (g, kModule[m], plain (13), { 58, y + 24, 110, 16 }, l.i.withAlpha (0.78f));
    if (lim) { text (g, "on", strong (16), { 150, y, 66, kRow }, l.a, juce::Justification::right); return; }
    const int v = juce::roundToInt (proc.getParam (pDial0 + s));
    text (g, (twoWay (s) && v > 0 ? "+" : "") + juce::String (v), strong (18), { 160, y, 58, kRow }, v == 0 ? l.i.withAlpha (0.5f) : l.a, juce::Justification::right);
}
void Chain::paint (juce::Graphics& g)
{
    text (g, "The chain", caps (15), { 14, 5, 120, 30 }, c::ink); text (g, "drag to reorder", ital (15), { 110, 5, 118, 30 }, c::dim, juce::Justification::right);
    for (int i = 0; i <= kNumDials; ++i)
    {
        const int s = i < kNumDials ? shown[i] : (int) kNumDials;
        if (dragging && s == held) { g.setColour (c::ember.withAlpha (0.25f)); g.fillRoundedRectangle (12, 40.0f + kStep * (float) i, 216, kRow, 5); continue; }
        drawRow (g, s, 40.0f + kStep * (float) i, false);
        if (i >= seen0 && i <= seen1) { g.setColour (c::ember); g.fillRoundedRectangle (3, 44.0f + kStep * (float) i, 4, kRow - 8.0f, 2); }
    }
    if (dragging) drawRow (g, held, juce::jlimit (34.0f, 46.0f + 5 * kStep, dy), true);
}
void Chain::tick (const Now& n, int a, int b)
{
    now = &n;
    bool changed = a != seen0 || b != seen1; seen0 = a; seen1 = b;
    if (! dragging) for (int i = 0; i < kNumDials; ++i) if (shown[i] != n.order[i]) { shown[i] = n.order[i]; changed = true; }
    for (int i = 0; i <= pLimCard; ++i) if (std::abs (last[(size_t) i] - n.set[(size_t) i]) > 1.0e-5f) { last[(size_t) i] = n.set[(size_t) i]; changed = true; }
    if (changed) repaint();
}
void Chain::mouseDown (const juce::MouseEvent& e) { const int i = (e.y - 40) / kStep; held = e.y < 40 || i > kNumDials ? -1 : i < kNumDials ? shown[i] : (int) kNumDials; dragging = false; }
void Chain::mouseDrag (const juce::MouseEvent& e)
{
    if (held < 0 || held == kNumDials || (! dragging && e.getDistanceFromDragStart() < 5)) return;
    dragging = true;
    const int from = (e.getMouseDownY() - 40) / kStep; dy = 40.0f + kStep * (float) from + (float) e.getDistanceFromDragStartY();
    const int to = juce::jlimit (0, kNumDials - 1, juce::roundToInt ((dy - 40.0f) / kStep));
    int* const end = shown + kNumDials; std::rotate (std::find (shown, end, held), std::find (shown, end, held) + 1, end); // out of the line...
    std::rotate (shown + to, end - 1, end);                                                                                // ...and back in where the hand is
    repaint();
}
void Chain::mouseUp (const juce::MouseEvent& e)
{
    if (dragging) for (int i = 0; i < kNumDials; ++i) if (juce::roundToInt (proc.getParam (pPlace0 + shown[i])) != i) proc.setParamFromUi (pPlace0 + shown[i], (float) i);
    const bool was = dragging; dragging = false; repaint();
    if (was || held < 0 || ! getLocalBounds().contains (e.getPosition())) return;
    if (held == kNumDials && proc.getParam (pLimit) < 0.5f) { if (onLimit) onLimit(); return; }
    if (onLook) onLook (held);
}

//==============================================================================
MainEditor::MainEditor (Sanctum2Processor& p)
    : sk::rite::Editor (p, [] {
          sk::rite::Spec s;
          s.title = "Sanctum 2";
          s.about = "Six results, one dial each. Turn Weight for lean or heavy, Bite for soft or sharp, Punch for smooth or hard, Dirt for ruin, Close for a mouth at the microphone, Space for distance.\n\n"
                    "Behind each dial stands a card. The arrows beside its name (or a click on the name) put another one there: the dial keeps its meaning, the character changes. "
                    "The card's own knobs turn with the dial, and you can move them by hand too; the dial then works on top of what you set.\n\n"
                    "Drag the lines at the left to change the order of the chain. Click a place in Movement for a Wave, a Follow or a Draw, then drag it onto any dial or knob.\n\n"
                    "Same loudness holds every dial at the level that came in, so you judge the change. Changes plays only what Sanctum adds or takes. Limit puts a limiter at the end.\n\n"
                    "Listen hears a few seconds of your sound and sets the dials for what you say it is: a place to start.";
          s.mark = drawMark;
          s.w = lay::W; s.h = lay::H;
          s.chipR = lay::preset; s.keyR = lay::licence;
          s.gearTip = "Input, output and listening settings";
          return s; }()),
      typed (p), chain (p), bar (p), pane (p, bar)
{
    groupPresets();
    menuSize (18.0f, 28);
    for (int i = 0; i <= pWhat; ++i) if (i != pInput) claimMain (i);
    addAndMakeVisible (chain); chain.setBounds (lay::chain.withHeight (392));
    chain.onLook = [this] (int s) { lookAt (s); };
    chain.onLimit = [this] { toggle (pLimit); frame(); lookAt (kNumDials); };

    for (int s = 0; s <= kNumDials; ++s)
    {
        panels[(size_t) s] = std::make_unique<Panel> (p, s);
        auto& q = *panels[(size_t) s];
        stack.addChildComponent (q);
        q.onKnobMenu = [this] (juce::PopupMenu& m, int prm)
        {
            m.addSeparator();
            for (int i = 0; i < kMovers; ++i) if (typed.getParam (moveParam (i, mvKind)) > 0.5f)
                m.addItem (100 + i, (isOn (typed, i, prm) ? "Take " : "Move it with ") + moverName (typed, i) + (isOn (typed, i, prm) ? " off it" : ""));
            if (freeMover (typed) >= 0) for (int k = 1; k <= 3; ++k) m.addItem (200 + k, juce::String ("Move it with a new ") + kMoveKind[k]);
        };
        q.onKnobPick = [this] (int prm, int r)
        {
            int s1 = r - 100;
            if (r > 200) { s1 = freeMover (typed); if (s1 < 0) return; makeMover (typed, s1, r - 200); }
            else if (isOn (typed, s1, prm)) { disconnect (typed, s1, prm); return; }
            connect (typed, s1, prm); openMover (s1);
        };
    }
    port.setViewedComponent (&stack, false);
    port.setScrollBarsShown (true, false);
    port.setScrollBarThickness (9);
    port.getVerticalScrollBar().setColour (juce::ScrollBar::thumbColourId, c::gold);
    port.getVerticalScrollBar().setColour (juce::ScrollBar::trackColourId, c::key);
    port.setSingleStepSizes (20, 58);
    addAndMakeVisible (port); port.setBounds (lay::stack);

    addAndMakeVisible (bar); bar.setBounds (lay::move);
    bar.onOpen = [this] (int s) { openMover (s); };
    bar.onCable = [this] (int s, juce::Point<int> q, bool go) { cable (s, q, go); };
    addChildComponent (pane); pane.setBounds (lay::pane);
    pane.onClose = [this] { openMover (-1); };

    output = std::make_unique<Knob> (p, pOutput, look (mEmpty), "Output", 34.0f, true);
    output->setBounds (lay::chain.getCentreX() - 60, 590, 120, 146);
    addAndMakeVisible (*output);

    auto word = [] (const char* w) { return [w] { return juce::String (w); }; };
    key (lay::bypass, word ("Bypass"), "Pass the sound through untouched", [this]
    {
        if (auto* b = typed.state->getParameter ("bypass")) { b->beginChangeGesture(); b->setValueNotifyingHost (b->getValue() > 0.5f ? 0.0f : 1.0f); b->endChangeGesture(); }
    }, [this] { auto* b = typed.state->getParameter ("bypass"); return b != nullptr && b->getValue() > 0.5f; })->bare = true;
    key (lay::listen, [this] { return listenLeft > 0 ? juce::String ("Hearing") : juce::String ("Listen"); },
         "Say what the sound is, press this and play a few seconds: Sanctum sets the dials as a place to start", [this]
         {
             if (listenLeft > 0) { listenLeft = 0; typed.sendCommand (2); return; }   // pressed again: never mind
             listenLeft = 30 * 20;
             typed.sendCommand (1);
         }, [this] { return listenLeft > 0; });
    key (lay::what, [this] { return juce::String (kWhat[juce::jlimit (0, 5, juce::roundToInt (typed.getParam (pWhat)))]) + juce::String::fromUTF8 ("  \xe2\x80\xba"); }, "What the sound is, for Listen", [this]
    {
        const juce::Component::SafePointer<MainEditor> safe (this);  // taken here: MSVC reads `this` in an init-capture of a nested lambda as the lambda itself
        juce::PopupMenu m;
        for (int i = 0; i < 6; ++i) m.addItem (i + 1, kWhat[i], true, i == juce::roundToInt (typed.getParam (pWhat)));
        m.setLookAndFeel (&getLookAndFeel());
        m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (lay::what)), [safe] (int r) { if (safe != nullptr && r > 0) safe->typed.setParamFromUi (pWhat, (float) (r - 1)); });
    });
    key (lay::same, word ("Same loudness"), snc::help (pSame), [this] { toggle (pSame); }, [this] { return typed.getParam (pSame) > 0.5f; });
    key (lay::changes, word ("Changes"), snc::help (pDelta), [this] { toggle (pDelta); }, [this] { return typed.getParam (pDelta) > 0.5f; });
    key (lay::limit, word ("Limit"), snc::help (pLimit), [this] { const bool on = typed.getParam (pLimit) > 0.5f; toggle (pLimit); if (! on) { frame(); lookAt (kNumDials); } }, [this] { return typed.getParam (pLimit) > 0.5f; });
    setting (pInput, "Input");
    outputSettings();

    // the frame's own preset list, gear and help answer the mouse as ever; the window draws their keys
    for (auto* k : getChildren())
    {
        if (dynamic_cast<sk::rite::Chip*> (k) != nullptr) { chipC = k; k->setAlpha (0.0f); }
        if (dynamic_cast<sk::rite::Glyph*> (k) != nullptr) k->setAlpha (0.0f);
    }
    addAndMakeVisible (wire); wire.setBounds (0, 0, lay::W, lay::H); wire.setVisible (false);
    stageR = { 560, 90, 440, 590 };
    resized();
    clock.fn = [this] { frame(); };
    frame();
    lookAt (juce::jlimit (0, (int) kNumDials, (int) typed.state->state.getProperty ("lookingAt", juce::roundToInt ((float) now.order[0]))));
    if (const int s = (int) typed.state->state.getProperty ("moverOpen", -1); juce::isPositiveAndBelow (s, kMovers)) openMover (s);
    clock.startTimerHz (30);
}

MainEditor::~MainEditor() { clock.stopTimer(); }

Key* MainEditor::key (juce::Rectangle<int> r, std::function<juce::String()> t, const juce::String& tip, std::function<void()> click, std::function<bool()> lit)
{
    auto k = std::make_unique<Key> (std::move (t), std::move (click), std::move (lit));
    k->setBounds (r); k->setTooltip (tip);
    addAndMakeVisible (*k);
    keys.push_back (std::move (k));
    return keys.back().get();
}

void MainEditor::resized()
{
    sk::rite::Editor::resized();
    int n = 0;
    for (auto* k : getChildren()) if (dynamic_cast<sk::rite::Glyph*> (k) != nullptr) k->setBounds (n++ == 0 ? lay::gear : lay::help);
}

void MainEditor::place()
{
    const bool lim = typed.getParam (pLimit) > 0.5f;
    if (std::equal (placed, placed + kNumDials, now.order) && lim == placedLimit && panels[0]->isVisible()) return;
    std::copy (now.order, now.order + kNumDials, placed); placedLimit = lim;
    const int pitch = lay::kPanelH + lay::kGap, n = kNumDials + (lim ? 1 : 0);
    const auto at = port.getViewPosition();
    stack.setSize (lay::kPanelW, n * pitch - lay::kGap);
    for (int i = 0; i < kNumDials; ++i) { auto& q = *panels[(size_t) placed[i]]; q.setTopLeftPosition (0, i * pitch); q.setVisible (true); }
    panels[kNumDials]->setTopLeftPosition (0, kNumDials * pitch); panels[kNumDials]->setVisible (lim);
    port.setViewPosition (at);
}

void MainEditor::lookAt (int s)
{
    auto& q = *panels[(size_t) s];
    if (! q.isVisible()) return;
    const int top = q.getY(), have = port.getViewPositionY(), room = port.getHeight();
    if (top < have || top + lay::kPanelH > have + room) port.setViewPosition (0, juce::jlimit (0, juce::jmax (0, stack.getHeight() - room), top - (top > have ? room - lay::kPanelH : 0)));
}

void MainEditor::openMover (int s)
{
    if (s >= 0 && typed.getParam (moveParam (s, mvKind)) < 0.5f) s = -1;
    bar.open = s; pane.show (s); bar.repaint();
    port.setBounds (lay::stack.withBottom (s >= 0 ? lay::pane.getY() - lay::kGap : lay::stack.getBottom()));   // every panel can still be reached
    typed.state->state.setProperty ("moverOpen", s, nullptr);
}

void MainEditor::Cable::paint (juce::Graphics& g)
{
    juce::Path p; p.startNewSubPath (a); p.cubicTo (a.x, a.y - 60.0f, b.x, b.y + 60.0f, b.x, b.y);
    g.setColour (juce::Colours::black.withAlpha (0.5f)); g.strokePath (p, juce::PathStrokeType (5.0f));
    g.setColour (on ? c::ember : c::warm.withAlpha (0.8f)); g.strokePath (p, juce::PathStrokeType (2.6f)); g.fillEllipse (juce::Rectangle<float> (12, 12).withCentre (b));
}

void MainEditor::cable (int slot, juce::Point<int> onBar, bool letGo)
{
    const auto q = onBar + bar.getPosition();
    if (pulled < 0) pullUp = false;
    pulled = letGo ? -1 : slot; pullAt = onBar;
    if (q.y < lay::stack.getBottom() - 70) pullUp = true;
    if (! letGo && pane.isVisible()) { pane.setVisible (false); port.setBounds (lay::stack); }   // out of the way of the panels
    Knob* k = nullptr;
    if (lay::stack.contains (q)) for (auto& pn : panels) if (pn->isVisible()) if (auto* f = pn->knobAt (pn->getLocalPoint (this, q))) k = f;
    if (output->getBounds().contains (q)) k = output.get();
    if (k != aimed) { if (aimed != nullptr) aimed->target (false); aimed = k; if (k != nullptr) k->target (true); }
    wire.a = (bar.box (slot).getCentre() + bar.getPosition()).toFloat(); wire.b = q.toFloat(); wire.on = k != nullptr;
    wire.setVisible (! letGo); wire.toFront (false); wire.repaint();
    if (! letGo) return;
    if (aimed != nullptr) aimed->target (false);
    aimed = nullptr;
    if (k != nullptr) connect (typed, slot, k->param());
    openMover (k != nullptr || bar.open >= 0 ? slot : -1);
}

// 30 times a second
void MainEditor::frame()
{
    now.t += 1.0f / 30.0f;
    typed.copyView (now.view);
    for (int i = 0; i < kNumParams; ++i) now.set[(size_t) i] = typed.getParam (i);
    now.moving = mv::apply (now.set.data(), now.view.move, now.moved.data());
    chainOrder (now.set.data(), now.order);
    place();
    if (pulled >= 0 && pullUp)   // a cable held at the edge of the panels scrolls them, so a knob further down can be reached
    {
        const int y = pullAt.y + bar.getY(), by = y < lay::stack.getY() + 26 ? -14 : y > lay::stack.getBottom() - 26 && y < lay::stack.getBottom() ? 14 : 0;
        if (by != 0) { port.setViewPosition (0, juce::jlimit (0, juce::jmax (0, stack.getHeight() - port.getHeight()), port.getViewPositionY() + by)); cable (pulled, pullAt, false); }
    }
    auto fall = [] (float& v, float to) { v = juce::jmax (to, v * 0.86f); };
    auto level = [] (float x) { return juce::jlimit (0.0f, 1.0f, 1.0f + 20.0f * std::log10 (juce::jmax (1.0e-6f, x)) / 60.0f); };
    const float i0 = inLevel, o0 = outLevel;
    fall (inLevel, level (now.view.inPeak)); fall (outLevel, level (now.view.outPeak));
    inTop = juce::jmax (inLevel, inTop - 0.004f); outTop = juce::jmax (outLevel, outTop - 0.004f);
    now.sound = now.view.inPeak > 3.0e-4f || now.view.outPeak > 3.0e-4f;
    if (std::abs (i0 - inLevel) + std::abs (o0 - outLevel) > 0.002f || inTop > inLevel + 0.001f || outTop > outLevel + 0.001f) repaint (lay::meters);
    const auto seen = port.getViewArea();
    int a = 99, b = -1;
    for (int i = 0; i <= kNumDials; ++i)
    {
        auto& q = *panels[(size_t) (i < kNumDials ? now.order[i] : (int) kNumDials)];
        if (! q.isVisible() || ! seen.intersects (q.getBounds())) continue;
        q.tick (now);
        if (seen.getIntersection (q.getBounds()).getHeight() > 110) { a = juce::jmin (a, i); b = i; }
    }
    chain.tick (now, a, b);
    bar.tick (now);
    if (pane.isVisible()) pane.tick (now);
    output->show (now.set[pOutput], now.moved[pOutput], now.moving && std::abs (now.moved[pOutput] - now.set[pOutput]) > 0.01f);
    for (auto& k : keys) k->tick();

    juce::String name = juce::isPositiveAndBelow (typed.getPresetIndex(), typed.numPresets()) ? typed.presetName (typed.getPresetIndex()) : juce::String ("Custom");
    if (typed.presetIsEdited()) name += " *";
    if (name != presetName) { presetName = name; repaint (lay::preset); }
    const int ch = now.view.channels;
    juce::String f = brand::versionLabel() + ", " + (ch >= 8 ? "7.1" : ch >= 6 ? "5.1" : ch == 1 ? "mono" : "stereo") + (now.view.latencyMs > 0.05f ? ", " + juce::String (now.view.latencyMs, 1) + " ms" : juce::String());
    if (f != foot) { foot = f; repaint (lay::chain); }
    // Listen: three seconds of sound (silence does not count), or it gives up after twenty
    if (listenLeft > 0)
    {
        if (--listenLeft == 0) typed.sendCommand (2);
        else if (listenLeft < 30 * 20 - 8 && now.view.heardSec >= 3.0f)
        {
            listenLeft = 0;
            typed.sendCommand (2);
            const auto s = suggest (juce::roundToInt (typed.getParam (pWhat)), now.view);
            for (int i = 0; i < kNumDials; ++i) typed.setParamFromUi (pDial0 + i, s[(size_t) i]);
        }
    }
    const float want = juce::jlimit (0.15f, 1.0f, outLevel), g2 = glow + (want > glow ? 0.5f : 0.12f) * (want - glow);
    if (std::abs (g2 - glow) > 0.004f) { glow = g2; repaint (20, 10, 42, 42); }   // the gem beats with what comes out
}

void MainEditor::paint (juce::Graphics& g)
{
    g.fillAll (c::ground);
    g.setColour (c::side); g.fillRect (0, 0, lay::W, 62); g.setColour (c::gold.withAlpha (0.55f)); g.fillRect (0.0f, 61.5f, (float) lay::W, 1.0f);
    {
        const juce::Point<float> m (41, 31); auto dia = [&] (float r) { juce::Path p; p.addQuadrilateral (m.x, m.y - r, m.x + r, m.y, m.x, m.y + r, m.x - r, m.y); return p; };
        g.setColour (c::gold); g.strokePath (dia (18.5f), juce::PathStrokeType (1.6f)); g.setColour (c::key.interpolatedWith (c::ember, 0.35f + 0.65f * glow)); g.fillPath (dia (7.5f));
    }
    text (g, "Sanctum 2", caps (28), { 76, 10, 340, 42 }, c::ink);
    // the preset, its arrows, the gear and the question mark: the frame's own controls lie over these
    const auto pr = lay::preset.toFloat();
    g.setColour (c::well); g.fillRoundedRectangle (pr, 5); g.setColour (c::gold.withAlpha (0.55f)); g.drawRoundedRectangle (pr.reduced (0.5f), 5, 1);
    text (g, presetName, strong (17), pr.reduced (40, 0), c::ink, juce::Justification::centred);
    for (int s = 0; s < 2; ++s) { const float x = s ? pr.getRight() - 17 : pr.getX() + 17, d = s ? 1.0f : -1.0f, y = pr.getCentreY(); juce::Path p; p.startNewSubPath (x - 3 * d, y - 6); p.lineTo (x + 3 * d, y); p.lineTo (x - 3 * d, y + 6); g.setColour (c::ink); g.strokePath (p, { 2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded }); }
    for (auto r : { lay::gear, lay::help }) { g.setColour (c::key); g.fillRoundedRectangle (r.toFloat(), 5); g.setColour (c::gold.withAlpha (0.42f)); g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 5, 1); }
    text (g, "?", strong (19), lay::help.toFloat(), c::ink, juce::Justification::centred);
    {
        const auto gc = lay::gear.toFloat().getCentre(); juce::Path cog;
        for (int k = 0; k < 8; ++k) { juce::Path t; t.addRoundedRectangle (-1.8f, -8.8f, 3.6f, 5.0f, 0.8f); cog.addPath (t, juce::AffineTransform::rotation (juce::MathConstants<float>::pi * (float) k / 4).translated (gc)); }
        g.setColour (c::ink); g.fillPath (cog); g.drawEllipse (gc.x - 4.6f, gc.y - 4.6f, 9.2f, 9.2f, 3.2f);
    }
    const auto mt = lay::meters.toFloat();
    for (int s = 0; s < 2; ++s)
    {
        const float y = mt.getY() + 10 + 16 * (float) s, x = mt.getX() + 30, w = mt.getWidth() - 34, v = s ? outLevel : inLevel, top = s ? outTop : inTop;
        text (g, s ? "Out" : "In", plain (13), { mt.getX() - 4, y - 8, 28, 16 }, c::ink, juce::Justification::right);
        g.setColour (c::well); g.fillRoundedRectangle (x, y - 2.5f, w, 5, 2.5f); g.setColour (s ? c::warm : c::ink); if (v > 0.01f) g.fillRoundedRectangle (x, y - 2.5f, w * v, 5, 2.5f);
        if (top > 0.02f) { g.setColour (top > 0.995f ? c::ember : juce::Colours::white); g.fillRect (x + w * top - 1, y - 5, 2.0f, 10.0f); }
    }
    const auto ch = lay::chain.toFloat();
    g.setColour (c::side); g.fillRoundedRectangle (ch, 7); g.setColour (c::gold.withAlpha (0.33f)); g.drawRoundedRectangle (ch.reduced (0.5f), 7, 1);
    text (g, foot, plain (12.5f), { ch.getX(), ch.getBottom() - 24, ch.getWidth(), 18 }, c::dim, juce::Justification::centred);
}
