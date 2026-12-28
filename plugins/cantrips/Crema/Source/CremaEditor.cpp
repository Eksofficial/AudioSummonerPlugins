#include "CremaEditor.h"

using namespace crm;
using sk::cantrip::rgb;

namespace
{
    void cremaPalette()
    {
        auto& P = sk::rite::pal();
        P.bg = juce::Colour (0xff120d0a); P.panel = juce::Colour (0xff1e1611); P.line = juce::Colour (0xff5a4030);
        P.ink = juce::Colour (0xfff5ebdd); P.dim = juce::Colour (0xffab9782);
        P.accent = juce::Colour (0xffd9a45c); P.accent2 = juce::Colour (0xffffe0ae); P.glow = juce::Colour (0xffd9a45c);
        sk::rite::applyLight();   // light mode (SkLight.h), if the person has it on
    }

    // lifting and pressing, the lamps' own colours (darker on paper)
    juce::Colour liftColour() { return skc::parch() ? juce::Colour (0xffa86a08) : juce::Colour (0xffffc060); }
    juce::Colour pressColour() { return skc::parch() ? juce::Colour (0xffb8321a) : juce::Colour (0xffff6a48); }

    // the machine was drawn for a 224 x 126 scene: the same picture, moved into this taller one
    constexpr int kOx = -36, kOy = 46;
    struct Moved
    {
        sk::cantrip::Pix& px;
        void set (int x, int y, uint32_t c) { px.set (x + kOx, y + kOy, c); }
        void rect (int x, int y, int w, int h, uint32_t c) { px.rect (x + kOx, y + kOy, w, h, c); }
        void blend (int x, int y, juce::Colour c, float a) { px.blend (x + kOx, y + kOy, c, a); }
    };

    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {   // a cup with steam
        const float s = r.getWidth() / 24.0f, x = r.getX(), y = r.getY();
        auto P = [&] (float a, float b) { return juce::Point<float> (x + a * s, y + b * s); };
        juce::Path cup, h, v;
        cup.startNewSubPath (P (5, 11)); cup.lineTo (P (16, 11)); cup.lineTo (P (15, 17)); cup.quadraticTo (P (14.5f, 19), P (12.5f, 19)); cup.lineTo (P (8.5f, 19)); cup.quadraticTo (P (6.5f, 19), P (6, 17)); cup.closeSubPath();
        h.startNewSubPath (P (16, 12.5f)); h.quadraticTo (P (20, 12.5f), P (19, 15.5f)); h.quadraticTo (P (18, 17), P (15.3f, 16.5f));
        for (float a : { 8.5f, 12.5f }) { v.startNewSubPath (P (a, 9)); v.quadraticTo (P (a - 1.8f, 7), P (a, 5.5f)); v.quadraticTo (P (a + 1.6f, 4.2f), P (a, 2.8f)); }
        g.setColour (c);
        const juce::PathStrokeType st (1.5f * s, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        g.strokePath (cup, st); g.strokePath (h, st); g.strokePath (v, st);
    }

    juce::String hz (float f) { return f >= 1000.0f ? juce::String (f / 1000.0f, 1) + " kHz" : juce::String ((int) std::lround (f)) + " Hz"; }
    const char* const kBands[3] = { "LOW", "MID", "HIGH" };

    const char* const kAbout =
        "Crema is three-band upward and downward compression, the loud-and-close sound, with a Pull that brews it into your sound.\n\n"
        "Your sound is split into low, mid and high. In each band Down presses what is loud and Up lifts what is quiet, so detail comes forward and the tail fills in. "
        "Pull is how much of that crema is in the output: 0 is your sound as it was, 100 all crema. Drag the lever or turn the dial.\n\n"
        "PULL A SHOT takes Pull to 100 % for as long as it is on. Automate it for a moment of full crema.\n\n"
        "At the top, drag the two lines to choose where the bands meet. Each band has a meter with two lines you can drag: louder than the red line is pressed, quieter than the amber line is lifted. "
        "The thin bar beside it shows what the band is doing now. A band's Up share and Down share set how much of the main Up and Down it gets, Level how loud it is after the squeeze, SOLO lets you hear it alone.\n\n"
        "Along the bottom: Time is how quickly it grabs and lets go, Input how hard the sound is pushed in, and nothing quieter than Floor is lifted. "
        "Roast colours the squeezed sound: light (left) makes a new top from the mids, dark (right) thickens the lows and mids. "
        "FOLLOW LEVEL moves the lines with how loud your sound is, so a preset does the same to a quiet sound as to a loud one; the meters show the level against the lines. "
        "LEVEL MATCH keeps the result about as loud as your sound. DELTA plays only what Crema changes.\n\n"
        "In the gear: light mode, Stereo Link and the Ceiling. The machine's gauge is how hard it is working, the lamps are the bands, and the cup fills with what comes out.";

    uint32_t mixc (uint32_t a, uint32_t b, float t)
    {
        t = juce::jlimit (0.0f, 1.0f, t);
        auto ch = [&] (int s) { return (uint32_t) std::lround ((float) ((a >> s) & 255u) * (1.0f - t) + (float) ((b >> s) & 255u) * t); };
        return 0xff000000u | (ch (16) << 16) | (ch (8) << 8) | ch (0);
    }

    void line (Moved& px, float x0, float y0, float x1, float y1, int thick, uint32_t c)
    {
        const int n = (int) std::ceil (std::max (std::abs (x1 - x0), std::abs (y1 - y0))) + 1;
        for (int i = 0; i <= n; ++i)
        {
            const float t = (float) i / (float) n;
            const int x = (int) std::lround (x0 + (x1 - x0) * t), y = (int) std::lround (y0 + (y1 - y0) * t);
            px.rect (x - thick / 2, y - thick / 2, thick, thick, c);
        }
    }

    void disc (Moved& px, int cx, int cy, int r, uint32_t c)
    {
        for (int y = -r; y <= r; ++y)
            for (int x = -r; x <= r; ++x)
                if (x * x + y * y <= r * r + r) px.set (cx + x, cy + y, c);
    }

    // the machine's fixed points
    constexpr int kPivotX = 96, kPivotY = 20, kLeverLen = 64;
    constexpr int kSpoutX = 94, kSpoutY = 90;
    constexpr int kCupX = 83, kCupY = 98, kCupW = 22, kCupH = 15;
    constexpr int kGaugeX = 146, kGaugeY = 48, kGaugeR = 13;
    constexpr float kUpAngle = 0.95f, kDownAngle = -0.12f;   // the lever's angle at Pull 0 and Pull 100
}

juce::AudioProcessorEditor* CremaTraits::createEditor (sk::SkProcessorBase& p)
{
    cremaPalette();
    return sk::rite::makeEditor<CremaEditor> (static_cast<CremaProcessor&> (p));
}

//==============================================================================
CremaScene::CremaScene (CremaProcessor& p) : Scene (p, 144, 197, 30), typed (p) {}

float CremaScene::leverAngle (float pull) const
{
    return kUpAngle + (kDownAngle - kUpAngle) * juce::jlimit (0.0f, 1.0f, pull);
}

float CremaScene::pullFromPoint (juce::Point<float> p) const
{
    const float a = std::atan2 ((float) kPivotY - p.y, std::max (4.0f, p.x - (float) kPivotX));
    return juce::jlimit (0.0f, 1.0f, (kUpAngle - a) / (kUpAngle - kDownAngle));
}

void CremaScene::sceneDown (juce::Point<float> at, const juce::MouseEvent&)
{
    const auto p = at.translated ((float) -kOx, (float) -kOy);
    // the lever: anywhere right of the pivot and above the group head
    if (p.x > (float) kPivotX + 6.0f && p.y < 82.0f && p.x < (float) kPivotX + kLeverLen + 14.0f)
    {
        dragging = true;
        typed.setParamFromUi (pPull, std::round (pullFromPoint (p) * 100.0f));
    }
}

void CremaScene::sceneDrag (juce::Point<float> at, const juce::MouseEvent&)
{
    const auto p = at.translated ((float) -kOx, (float) -kOy);
    if (dragging) typed.setParamFromUi (pPull, std::round (pullFromPoint (p) * 100.0f));
}

void CremaScene::sceneUp (juce::Point<float>, const juce::MouseEvent&) { dragging = false; }

void CremaScene::update (float dt)
{
    haveView = typed.copyView (view) || haveView;
    if (polled) polled();
    const float pull = param (pPull) * 0.01f;
    const float shot = haveView ? view.shot : (param (pShot) > 0.5f ? 1.0f : 0.0f);
    const float target = pull + (1.0f - pull) * shot;
    shownPull += (target - shownPull) * std::min (1.0f, dt * 14.0f);

    // pressure: how hard the bands are working, on the gauge (0 to 24 dB, either way)
    float work = 0.0f;
    for (int i = 0; i < 3; ++i)
    {
        const float g = haveView ? view.gainDb[i] : 0.0f;
        work += std::abs (g);
        lamp[i] += (juce::jlimit (-1.0f, 1.0f, g / 9.0f) - lamp[i]) * std::min (1.0f, dt * 10.0f);
    }
    const float pressure = juce::jlimit (0.0f, 1.0f, work / 3.0f / 12.0f) * (0.25f + 0.75f * shownPull);
    needle += (pressure - needle) * std::min (1.0f, dt * 8.0f);

    // the stream and the cup
    const float out = haveView ? view.outDb : -120.0f;
    const float f = juce::jlimit (0.0f, 1.0f, (out + 60.0f) / 50.0f);
    flow += (f - flow) * std::min (1.0f, dt * 12.0f);
    if (emptying > 0.0f)
    {
        emptying -= dt;
        fill = std::max (0.0f, fill - dt * 2.5f);
    }
    else
    {
        fill += dt * flow * 0.05f;
        if (fill >= 1.0f) emptying = 0.5f;   // a full cup is taken away and a fresh one put down
    }
}

void CremaScene::render (sk::cantrip::Pix& canvas)
{
    // wall and counter
    const int top = 116 + kOy;   // the counter's edge
    for (int y = 0; y < sh; ++y)
        for (int x = 0; x < sw; ++x)
            canvas.set (x, y, mixc (0x16100c, 0x2a1d15, (float) y / (float) top));
    for (int y = 10; y < top - 4; y += 12)   // tiles
        for (int x = 0; x < sw; ++x) canvas.set (x, y, rgb (0x201610));
    for (int x = 0; x < sw + 8; x += 16)
        for (int y = 0; y < top - 4; ++y) canvas.set (x + ((y / 12) % 2) * 8, y, rgb (0x201610));

    // a shelf on the wall, with a jar of beans and two cups
    canvas.rect (4, 92, 32, 3, rgb (0x5a3a22)); canvas.rect (4, 92, 32, 1, rgb (0x7a5232)); canvas.rect (8, 95, 2, 4, rgb (0x3a2616)); canvas.rect (30, 95, 2, 4, rgb (0x3a2616));
    canvas.rect (7, 76, 10, 16, rgb (0x5c6468)); canvas.rect (8, 81, 8, 10, rgb (0x3a2012)); canvas.rect (6, 74, 12, 2, rgb (0xb08040));
    for (int k = 0; k < 9; ++k) canvas.set (8 + (k * 5) % 8, 82 + k, rgb (0x7a4a28));
    for (int k = 0; k < 2; ++k) { const int cy = 86 - k * 6; canvas.rect (22, cy, 9, 6, rgb (k ? 0xd8d2c8 : 0xe8e2d8)); canvas.rect (31, cy + 1, 2, 3, rgb (0xb8b0a4)); canvas.rect (22, cy + 5, 9, 1, rgb (0xb8b0a4)); }

    // the counter: its top, then a front of planks with two drawers
    canvas.rect (0, top, sw, 9, rgb (0x5a3a22));
    for (int x = 0; x < sw; x += 3) canvas.set (x, top + 2 + (x * 7 % 5), rgb (0x4a2e1a));
    canvas.rect (0, top, sw, 1, rgb (0x7a5232));
    canvas.rect (0, top + 9, sw, sh - top - 9, rgb (0x33200f));
    canvas.rect (0, top + 9, sw, 2, rgb (0x1e130a));
    for (int k = 0; k < 2; ++k)
    {
        const int dx = 8 + k * 68;
        canvas.rect (dx, top + 14, 60, 17, rgb (0x4a2e1a)); canvas.rect (dx, top + 14, 60, 1, rgb (0x6a4428)); canvas.rect (dx, top + 30, 60, 1, rgb (0x241509));
        canvas.rect (dx + 25, top + 21, 10, 3, rgb (0xc8944a)); canvas.rect (dx + 25, top + 23, 10, 1, rgb (0x8a6a3a));
    }

    Moved px { canvas };

    // drip tray and base
    px.rect (58, 112, 72, 4, rgb (0x3a3d42));
    for (int x = 60; x < 128; x += 3) px.set (x, 113, rgb (0x1e2024));
    px.rect (58, 112, 72, 1, rgb (0x6a6e76));

    // the column and the head
    px.rect (78, 30, 36, 50, rgb (0x7a7f88));
    px.rect (78, 30, 4, 50, rgb (0xa6abb4));
    px.rect (110, 30, 4, 50, rgb (0x5a5e66));
    for (int y = 0; y < 14; ++y)   // the dome on top
    {
        const int half = (int) std::lround (std::sqrt (std::max (0.0f, 18.0f * 18.0f - (float) ((14 - y) * (14 - y)) * 1.6f)));
        px.rect (96 - half, 16 + y, half * 2, 1, mixc (0xe0b060, 0x9a6a2a, (float) y / 14.0f));
    }
    px.rect (78, 29, 36, 2, rgb (0xc8944a));

    // the band lamps on the front: low, mid, high
    for (int i = 0; i < 3; ++i)
    {
        const int lx = 84 + i * 10, ly = 60;
        const float k = lamp[i];
        const uint32_t on = k >= 0.0f ? mixc (0x3a2a18, 0xffc060, k) : mixc (0x3a2a18, 0xff5a3a, -k);
        px.rect (lx - 1, ly - 1, 6, 6, rgb (0x2a2c30));
        px.rect (lx, ly, 4, 4, on);
        if (std::abs (k) > 0.3f) px.set (lx + 1, ly + 1, rgb (0xfff4e0));
    }
    if (haveView && view.solo > 0)
    {
        const int lx = 84 + (view.solo - 1) * 10;
        px.rect (lx - 1, 66, 6, 1, rgb (0xfff4e0));   // a mark under the soloed band
    }

    // the group head and the portafilter
    px.rect (82, 80, 28, 7, rgb (0x4a4e56));
    px.rect (84, 86, 24, 3, rgb (0x2e3036));
    px.rect (44, 86, 40, 3, rgb (0x1a1410));
    px.rect (40, 85, 6, 5, rgb (0x2a1e16));
    px.rect (kSpoutX - 3, 89, 2, 2, rgb (0x2e3036));
    px.rect (kSpoutX + 2, 89, 2, 2, rgb (0x2e3036));

    // the pipe and the gauge
    px.rect (114, 46, kGaugeX - kGaugeR - 114, 3, rgb (0x8a6a3a));
    disc (px, kGaugeX, kGaugeY, kGaugeR + 1, rgb (0xb08040));
    disc (px, kGaugeX, kGaugeY, kGaugeR - 1, rgb (0xf0e8d8));
    for (int t = 0; t <= 8; ++t)
    {
        const float a = juce::MathConstants<float>::pi * (1.25f - 1.5f * (float) t / 8.0f);
        px.set (kGaugeX + (int) std::lround (std::cos (a) * (kGaugeR - 3)), kGaugeY - (int) std::lround (std::sin (a) * (kGaugeR - 3)),
                t >= 6 ? rgb (0xc04030) : rgb (0x3a2a1a));
    }
    {
        const float a = juce::MathConstants<float>::pi * (1.25f - 1.5f * needle);
        line (px, (float) kGaugeX, (float) kGaugeY, kGaugeX + std::cos (a) * (kGaugeR - 4), kGaugeY - std::sin (a) * (kGaugeR - 4), 1, rgb (0xc02a1a));
        px.rect (kGaugeX - 1, kGaugeY - 1, 2, 2, rgb (0x2a1a10));
    }

    // the cup, its crema and the stream: the coffee's colour is Roast
    const float roast = param (pRoast) * 0.01f;
    auto roasted = [roast] (uint32_t c) { return roast > 0.0f ? mixc (c, 0x140a06, roast * 0.7f) : mixc (c, 0xe8c088, -roast * 0.6f); };
    if (emptying <= 0.0f || fill > 0.05f)
    {
        px.rect (kCupX, kCupY, kCupW, kCupH, rgb (0xe8e2d8));
        px.rect (kCupX + kCupW, kCupY + 3, 4, 2, rgb (0xe8e2d8));
        px.rect (kCupX + kCupW + 2, kCupY + 3, 2, 7, rgb (0xe8e2d8));
        px.rect (kCupX + kCupW, kCupY + 8, 4, 2, rgb (0xe8e2d8));
        px.rect (kCupX + 2, kCupY, kCupW - 4, kCupH - 2, rgb (0x2a1a10));
        const int depth = kCupH - 3, lvl = (int) std::lround (juce::jlimit (0.0f, 1.0f, fill) * (float) depth);
        if (lvl > 0)
        {
            const int top = kCupY + kCupH - 2 - lvl;
            px.rect (kCupX + 2, top, kCupW - 4, lvl, roasted (0x4a2a16));
            const int crema = std::min (lvl, 1 + (int) std::lround (shownPull * 3.0f));   // more Pull, thicker crema
            px.rect (kCupX + 2, top, kCupW - 4, crema, roasted (mixc (0x9a6a3a, 0xd8a868, shownPull)));
            for (int x = kCupX + 3; x < kCupX + kCupW - 3; x += 4) px.set (x + ((int) (time * 3.0) % 3), top, rgb (0xf0c890));
        }
        px.rect (kCupX, kCupY + kCupH - 1, kCupW, 1, rgb (0xb8b0a4));
    }
    if (flow > 0.04f && emptying <= 0.0f)
    {
        const int surface = kCupY + kCupH - 2 - (int) std::lround (juce::jlimit (0.0f, 1.0f, fill) * (float) (kCupH - 3));
        const int w = flow > 0.6f ? 2 : 1;
        for (int y = kSpoutY + 1; y < surface; ++y)
            if (flow > 0.25f || ((y + (int) (time * 40.0)) % 3) != 0)   // a thin stream breaks into drops
                px.rect (kSpoutX - w / 2, y, w, 1, roasted (mixc (0x5a3218, 0xb07a40, flow)));
    }
    // steam over a busy cup
    if (flow > 0.5f && fill > 0.2f)
        for (int i = 0; i < 6; ++i)
        {
            const float ph = (float) std::fmod (time * 0.7 + i * 0.37, 1.0);
            const int sx = kCupX + 6 + (i % 3) * 5 + (int) std::lround (std::sin (time * 3.0 + i) * 2.0);
            px.blend (sx, kCupY - 2 - (int) (ph * 18.0f), juce::Colour (0xffe8e0d8), 0.5f * (1.0f - ph) * flow);
        }

    // the lever
    {
        const float a = leverAngle (shownPull);
        const float ex = kPivotX + std::cos (a) * kLeverLen, ey = kPivotY - std::sin (a) * kLeverLen;
        line (px, (float) kPivotX, (float) kPivotY, ex, ey, 3, rgb (0x9aa0a8));
        line (px, (float) kPivotX, (float) kPivotY - 1.0f, ex, ey - 1.0f, 1, rgb (0xd0d6de));
        disc (px, (int) std::lround (ex + std::cos (a) * 4.0f), (int) std::lround (ey - std::sin (a) * 4.0f), 4, rgb (0x6a3a1a));
        px.set ((int) std::lround (ex + std::cos (a) * 4.0f) - 1, (int) std::lround (ey - std::sin (a) * 4.0f) - 2, rgb (0xb07040));
        disc (px, kPivotX, kPivotY, 3, rgb (0x5a5e66));
        px.set (kPivotX, kPivotY, rgb (0xd0d6de));
    }

    // words
    const int pullPct = (int) std::lround (param (pPull));
    if (haveView && view.shot > 0.05f) canvas.text ("PULLING A SHOT", 5, 4, rgb (0xffd08a));
    else canvas.text ("PULL " + juce::String (pullPct) + "%", 5, 4, rgb (0xd9a45c));
    if (param (pDelta) > 0.5f) canvas.text ("DELTA", 5, 15, rgb (0xff8a50));
    else if (haveView && view.solo > 0) canvas.text ("SOLO " + juce::String (kBands[juce::jlimit (0, 2, view.solo - 1)]), 5, 15, rgb (0xffd08a));
}

//==============================================================================
namespace cremaui
{
    using namespace sk::rite;

    // One parameter held by the mouse.
    struct Held
    {
        sk::SkProcessorBase& proc;
        juce::RangedAudioParameter* par = nullptr;
        void begin (int i) { end(); par = proc.state->getParameter (proc.info (i).id); if (par != nullptr) par->beginChangeGesture(); }
        void set (float v) { if (par != nullptr) par->setValueNotifyingHost (par->convertTo0to1 (v)); }
        void end() { if (par != nullptr) par->endChangeGesture(); par = nullptr; }
        ~Held() { end(); }
    };

    // The whole range of hearing, cut in three: drag the two lines. Each band takes the colour of what it is doing.
    class SplitStrip : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit SplitStrip (sk::SkProcessorBase& p) : proc (p), held { p }
        {
            sk::help::setTipTitle (*this, "Where the bands meet");
            setTooltip ("Drag a line to move where two bands meet (Low Split 40 to 400 Hz, High Split 1 to 8 kHz). Double-click a line for its default.");
        }
        void show (const float* g)
        {
            const juce::String k = juce::String (proc.getParam (pXLo)) + "," + juce::String (proc.getParam (pXHi)) + "," + juce::String (proc.getParam (pSolo)) + "," + juce::String (g[0], 1) + "," + juce::String (g[1], 1) + "," + juce::String (g[2], 1);
            if (k == shown) return;
            shown = k; for (int i = 0; i < 3; ++i) gain[i] = g[i];
            repaint();
        }
        void paint (juce::Graphics& g) override
        {
            const auto& P = pal();
            const auto b = getLocalBounds().toFloat().reduced (1.0f);
            const float x[4] = { b.getX(), xOf (proc.getParam (pXLo)), xOf (proc.getParam (pXHi)), b.getRight() };
            const int solo = (int) std::lround (proc.getParam (pSolo));
            const auto box = sk::gm::cut (b, 7.0f);
            g.setColour (P.panel.withAlpha (0.9f)); g.fillPath (box);
            for (int i = 0; i < 3; ++i)
            {
                const auto r = juce::Rectangle<float> (x[i], b.getY(), x[i + 1] - x[i], b.getHeight()).reduced (1.5f, 1.5f);
                const float k = juce::jlimit (0.0f, 1.0f, std::abs (gain[i]) / 12.0f);
                const bool on = solo == 0 || solo == i + 1;
                g.setColour ((gain[i] >= 0.0f ? liftColour() : pressColour()).withAlpha (on ? 0.05f + 0.30f * k : 0.0f)); g.fillRect (r);
                g.setColour (on ? P.ink : P.dim.withMultipliedAlpha (0.6f)); g.setFont (cinzel (13.0f).withExtraKerningFactor (0.12f));
                g.drawText (kBands[i], r.withHeight (24.0f), juce::Justification::centred, false);
            }
            g.setColour (P.dim.withMultipliedAlpha (0.8f)); g.setFont (mono (9.5f, 0.0f));
            for (float f : { 100.0f, 1000.0f, 10000.0f })   // a small scale at the bottom
                g.fillRect (xOf (f), b.getBottom() - 5.0f, 1.0f, 4.0f);
            g.setColour (sk::gm::gold (0.6f)); g.strokePath (box, juce::PathStrokeType (1.1f));
            for (int i = 0; i < 2; ++i)
            {
                const bool hot = hover == i || grip == i;
                const float hx = x[i + 1];
                if (hot) glow (g, { hx, b.getCentreY() }, 16.0f, P.glow, 0.5f);
                g.setColour (hot ? P.accent2 : P.accent); g.fillRect (hx - 1.0f, b.getY(), 2.0f, b.getHeight());
                juce::Path d; d.addQuadrilateral (hx, b.getCentreY() - 6.0f, hx + 5.0f, b.getCentreY(), hx, b.getCentreY() + 6.0f, hx - 5.0f, b.getCentreY()); g.fillPath (d);
                g.setColour (hot ? P.ink : P.dim); g.setFont (mono (10.5f, 0.0f));
                g.drawText (hz (proc.getParam (i == 0 ? pXLo : pXHi)), juce::Rectangle<float> (hx + 9.0f, b.getBottom() - 18.0f, 60.0f, 14.0f), juce::Justification::centredLeft, false);
            }
        }
        void mouseMove (const juce::MouseEvent& e) override { setHover (near (e.position.x)); }
        void mouseExit (const juce::MouseEvent&) override { setHover (-1); }
        void mouseDown (const juce::MouseEvent& e) override { grip = near (e.position.x); if (grip >= 0) held.begin (grip == 0 ? pXLo : pXHi); }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (grip < 0) return;
            const auto& in = proc.info (grip == 0 ? pXLo : pXHi);
            held.set (juce::jlimit (in.lo, in.hi, 20.0f * std::pow (1000.0f, juce::jlimit (0.0f, 1.0f, (e.position.x - 1.0f) / juce::jmax (1.0f, (float) getWidth() - 2.0f)))));
            repaint();
        }
        void mouseUp (const juce::MouseEvent& e) override { held.end(); grip = -1; setHover (near (e.position.x)); repaint(); }
        void mouseDoubleClick (const juce::MouseEvent& e) override { const int i = near (e.position.x); if (i >= 0) { held.end(); grip = -1; const int q = i == 0 ? pXLo : pXHi; sk::rite::wide::setOnce (proc, q, proc.info (q).def); repaint(); } }
    private:
        float xOf (float f) const { return 1.0f + ((float) getWidth() - 2.0f) * std::log10 (juce::jlimit (20.0f, 20000.0f, f) / 20.0f) / 3.0f; }
        int near (float x) const
        {
            const float a = std::abs (x - xOf (proc.getParam (pXLo))), b = std::abs (x - xOf (proc.getParam (pXHi)));
            return juce::jmin (a, b) > 14.0f ? -1 : (a <= b ? 0 : 1);
        }
        void setHover (int h) { if (h == hover) return; hover = h; setMouseCursor (h >= 0 ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor); repaint(); }
        sk::SkProcessorBase& proc;
        Held held;
        juce::String shown;
        float gain[3] = {};
        int hover = -1, grip = -1;
    };

    // A band's meter: its level, the Up and Down lines (drag them), and what the band is doing.
    class BandMeter : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        BandMeter (sk::SkProcessorBase& p, int b) : proc (p), held { p }, band (b)
        {
            sk::help::setTipTitle (*this, juce::String (kBands[b]) + " band");
            setTooltip ("The wide bar is the band's level going in. Drag the red line: louder than that is pressed (Down). Drag the amber line: quieter than that is lifted (Up). "
                        "The dotted line is Floor. The thin bar is the change now, up for lifted, down for pressed. Double-click a line for its default.");
        }
        void show (float lv, float g, float off)   // off: how far Follow Level has moved the lines; they stand still here and the level is drawn against them
        {
            lv = juce::jlimit (-80.0f, 0.0f, lv);
            const juce::String k = juce::String ((int) std::lround (lv * 3.0f)) + "," + juce::String (g, 1) + "," + juce::String (up()) + "," + juce::String (down()) + "," + juce::String (proc.getParam (pFloor)) + "," + juce::String (off, 1);
            if (k == shown) return;
            shown = k; floorOff = -0.5f * off; level = lv; gain = std::abs (g) < 0.05f ? 0.0f : g;
            repaint();
        }
        void paint (juce::Graphics& g) override
        {
            const auto& P = pal();
            const float y0 = yOf (0.0f), y1 = yOf (-80.0f);
            const juce::Rectangle<float> well (2.0f, y0, 22.0f, y1 - y0), thin (29.0f, y0, 6.0f, y1 - y0);
            const float yd = yOf (down()), yu = yOf (lineUp());
            g.setColour (P.bg); g.fillRect (well); g.fillRect (thin);
            g.setColour (pressColour().withAlpha (0.16f)); g.fillRect (well.withBottom (yd));
            g.setColour (liftColour().withAlpha (0.13f)); g.fillRect (well.withTop (yu));
            if (level > -79.9f) { g.setColour (P.accent.withAlpha (0.8f)); g.fillRect (well.withTop (yOf (level)).reduced (4.0f, 0.0f)); }
            const float mid = thin.getCentreY(), h = juce::jlimit (-1.0f, 1.0f, gain / 24.0f) * thin.getHeight() * 0.5f;
            g.setColour (gain >= 0.0f ? liftColour() : pressColour()); g.fillRect (juce::Rectangle<float> (thin.getX(), juce::jmin (mid, mid - h), thin.getWidth(), std::abs (h)));
            g.setColour (P.line); g.drawRect (well, 1.0f); g.drawRect (thin, 1.0f); g.fillRect (thin.getX() - 2.0f, mid - 0.5f, thin.getWidth() + 4.0f, 1.0f);
            { const float yf = yOf (proc.getParam (pFloor) + floorOff); g.setColour (P.dim); for (float x = well.getX(); x < well.getRight(); x += 4.0f) g.fillRect (x, yf, 2.0f, 1.0f); }
            // the two lines, their names' values pushed apart when they meet
            const float push = juce::jmax (0.0f, 13.0f - (yu - yd)) * 0.5f;
            handle (g, yd, yd - push, pressColour(), down(), hover == 1 || grip == 1);
            handle (g, yu, yu + push, liftColour(), lineUp(), hover == 0 || grip == 0);
            g.setColour (std::abs (gain) < 0.05f ? P.dim : (gain > 0.0f ? liftColour() : pressColour()));
            g.setFont (mono (11.0f, 0.0f));
            g.drawText ((gain >= 0.05f ? "+" : "") + juce::String (gain, 1) + " dB", juce::Rectangle<float> (0.0f, (float) getHeight() - 15.0f, (float) getWidth(), 14.0f), juce::Justification::centredLeft, false);
        }
        void mouseMove (const juce::MouseEvent& e) override { setHover (near (e.position.y)); }
        void mouseExit (const juce::MouseEvent&) override { setHover (-1); }
        void mouseDown (const juce::MouseEvent& e) override { grip = near (e.position.y); if (grip >= 0) held.begin (par (grip)); }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (grip < 0) return;
            const auto& in = proc.info (par (grip));
            float v = std::round (-80.0f * (e.position.y - kTop) / span() * 2.0f) / 2.0f;
            v = grip == 0 ? juce::jmin (v, down()) : juce::jmax (v, lineUp());   // the lines never cross
            held.set (juce::jlimit (in.lo, in.hi, v));
            repaint();
        }
        void mouseUp (const juce::MouseEvent& e) override { held.end(); grip = -1; setHover (near (e.position.y)); repaint(); }
        void mouseDoubleClick (const juce::MouseEvent& e) override { const int i = near (e.position.y); if (i >= 0) { held.end(); grip = -1; sk::rite::wide::setOnce (proc, par (i), proc.info (par (i)).def); repaint(); } }
    private:
        static constexpr float kTop = 7.0f;
        float span() const { return (float) getHeight() - 30.0f; }
        float yOf (float db) const { return kTop + span() * juce::jlimit (0.0f, 1.0f, -db / 80.0f); }
        int par (int which) const { return (which == 0 ? pLoUpLine : pLoDownLine) + band; }
        float up() const { return proc.getParam (par (0)); }
        float down() const { return proc.getParam (par (1)); }
        float lineUp() const { return juce::jmin (up(), down()); }   // as the engine reads it
        int near (float y) const
        {
            const float a = std::abs (y - yOf (lineUp())), b = std::abs (y - yOf (down()));
            if (juce::jmin (a, b) > 11.0f) return -1;
            return a == b ? (y > yOf (down()) ? 0 : 1) : (a < b ? 0 : 1);
        }
        void setHover (int h) { if (h == hover) return; hover = h; setMouseCursor (h >= 0 ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor); repaint(); }
        void handle (juce::Graphics& g, float y, float ty, juce::Colour c, float v, bool hot) const
        {
            g.setColour (c); g.fillRect (0.0f, y - (hot ? 1.5f : 1.0f), 40.0f, hot ? 3.0f : 2.0f);
            juce::Path t; t.addTriangle (40.0f, y, 47.0f, y - 4.5f, 47.0f, y + 4.5f); g.fillPath (t);
            g.setColour (hot ? pal().ink : c); g.setFont (mono (10.5f, 0.0f));
            g.drawText (juce::String (v, std::abs (v - std::round (v)) > 0.01f ? 1 : 0), juce::Rectangle<float> (50.0f, ty - 7.0f, 34.0f, 14.0f), juce::Justification::centredLeft, false);
        }
        sk::SkProcessorBase& proc;
        Held held;
        int band, hover = -1, grip = -1;
        juce::String shown;
        float level = -80.0f, gain = 0.0f, floorOff = 0.0f;
    };
}

//==============================================================================
namespace
{
    constexpr int kBandX = 320, kBandY = 124, kBandW = 174, kBandH = 284, kBandGap = 9;
    juce::Rectangle<int> bandR (int i) { return { kBandX + i * (kBandW + kBandGap), kBandY, kBandW, kBandH }; }
    const juce::Rectangle<int> kSceneR { 20, 124, 288, 394 }, kDialsR { 320, 418, 540, 100 };

    sk::rite::Spec cremaSpec()
    {
        auto s = sk::rite::wide::spec ("Crema", kAbout, drawMark, "lifts the quiet, presses the loud");
        s.gearTip = "Light mode, Stereo Link and Ceiling";
        return s;
    }
}

CremaEditor::CremaEditor (CremaProcessor& p) : Editor (p, cremaSpec()), typed (p), scene (p), undo (p)
{
    enableLightMode ([] { cremaPalette(); });
    addAndMakeVisible (scene);
    split = std::make_unique<cremaui::SplitStrip> (p);
    addAndMakeVisible (*split);
    for (int i = 0; i < 3; ++i)
    {
        meters[(size_t) i] = std::make_unique<cremaui::BandMeter> (p, i);
        addAndMakeVisible (*meters[(size_t) i]);
        auto& b = solos[(size_t) i];
        b = std::make_unique<sk::rite::RiteButton> ("SOLO");
        b->setTooltip (p.paramHelp (pSolo));
        b->onClick = [this, i] { typed.setParamFromUi (pSolo, (int) std::lround (typed.getParam (pSolo)) == i + 1 ? 0.0f : (float) (i + 1)); tick(); };
        addAndMakeVisible (*b);
        bandDials.push_back (node (pLoUp + i, "Up share", 0.0f));
        bandDials.push_back (node (pLoDown + i, "Down share", 0.0f));
        bandDials.push_back (node (pLoLevel + i, "Level", 0.0f));
    }
    static const struct { int param; const char* label; } d[8] = { { pPull, "Pull" }, { pUp, "Up" }, { pDown, "Down" }, { pTime, "Time" }, { pRoast, "Roast" }, { pInput, "Input" }, { pFloor, "Floor" }, { pOutput, "Output" } };
    for (auto& x : d) dials.push_back (node (x.param, x.label, 0.0f));

    auto flip = [this, &p] (const char* text, int param)
    {
        auto* b = button (text, [this, param] { typed.setParamFromUi (param, typed.getParam (param) > 0.5f ? 0.0f : 1.0f); tick(); });
        b->setTooltip (p.paramHelp (param));
        return b;
    };
    shotButton = flip ("PULL A SHOT", pShot);
    matchButton = flip ("LEVEL MATCH", pMatch);
    followButton = flip ("FOLLOW LEVEL", pFollow);
    deltaButton = flip ("DELTA", pDelta);

    setting (pLink, "Stereo link");
    setting (pCeiling, "Ceiling");
    undo.place (*this);
    addMouseListener (this, true);   // to know when you touched something (for Undo)
    setWantsKeyboardFocus (true);
    scene.polled = [this]
    {
        const auto& v = scene.currentView();
        split->show (v.gainDb);
        for (int i = 0; i < 3; ++i) meters[(size_t) i]->show (scene.hasView() ? v.inDb[i] - v.lineOff : -80.0f, v.gainDb[i], v.lineOff);
    };
    ready = true;
    resized();
    tick();
}

CremaEditor::~CremaEditor() { scene.polled = nullptr; removeMouseListener (this); }

void CremaEditor::resized()
{
    Editor::resized();
    if (! ready) return;   // (the base window lays out before Crema's own parts are there)
    split->setBounds (20, 72, 840, 44);
    scene.setBounds (kSceneR);
    for (int i = 0; i < 3; ++i)
    {
        const auto r = bandR (i);
        meters[(size_t) i]->setBounds (r.getX() + 10, r.getY() + 32, 82, r.getHeight() - 38);
        solos[(size_t) i]->setBounds (r.getRight() - 62, r.getY() + 4, 56, 21);
        for (int k = 0; k < 3; ++k) bandDials[(size_t) (i * 3 + k)]->setBounds (r.getRight() - 82, r.getY() + 29 + k * 84, 78, 84);
    }
    for (int i = 0; i < 8; ++i) dials[(size_t) i]->setBounds (kDialsR.getX() + kDialsR.getWidth() * (2 * i + 1) / 16 - 33, kDialsR.getY() + 10, 66, 84);
    shotButton->setBounds (20, 528, 288, 36);
    matchButton->setBounds (320, 528, 174, 36);
    followButton->setBounds (503, 528, 174, 36);
    deltaButton->setBounds (686, 528, 174, 36);
}

void CremaEditor::paint (juce::Graphics& g)
{
    Editor::paint (g);
    for (int i = 0; i < 3; ++i) sk::rite::wide::plate (g, bandR (i).toFloat(), kBands[i]);
    sk::rite::wide::plate (g, kDialsR.toFloat(), {});
    const auto& P = sk::rite::pal();
    // Roast's two ends, beside its dial
    const int rx = kDialsR.getX() + kDialsR.getWidth() * 9 / 16;
    g.setColour (P.dim); g.setFont (sk::gm::italic (10.5f));
    g.drawText ("light", rx - 46, kDialsR.getY() + 5, 30, 12, juce::Justification::centred, false);
    g.drawText ("dark", rx + 16, kDialsR.getY() + 5, 30, 12, juce::Justification::centred, false);
    // what the preset does, while it is as it came
    if (line.isEmpty()) return;
    juce::Path d; const float cx = 27.0f, cy = 582.0f;
    d.addQuadrilateral (cx, cy - 4.0f, cx + 4.0f, cy, cx, cy + 4.0f, cx - 4.0f, cy);
    g.setColour (P.accent); g.fillPath (d);
    g.setColour (P.ink); g.setFont (sk::gm::italic (15.5f));
    g.drawFittedText (line, 38, 571, 820, 22, juce::Justification::centredLeft, 1, 0.8f);
}

void CremaEditor::tick()
{
    if (! ready) return;
    undo.track();
    const bool shot = typed.getParam (pShot) > 0.5f;
    const juce::String t = shot ? "STOP THE SHOT" : "PULL A SHOT";
    if (shotButton->getButtonText() != t) shotButton->setButtonText (t);
    shotButton->setToggleState (shot, juce::dontSendNotification);
    matchButton->setToggleState (typed.getParam (pMatch) > 0.5f, juce::dontSendNotification);
    followButton->setToggleState (typed.getParam (pFollow) > 0.5f, juce::dontSendNotification);
    deltaButton->setToggleState (typed.getParam (pDelta) > 0.5f, juce::dontSendNotification);
    const int idx = typed.getPresetIndex();
    const juce::String l = idx >= 0 && idx < typed.numFactoryPresets() && ! typed.presetIsEdited() ? juce::String (presetLine (idx)) : juce::String();
    if (l != line) { line = l; repaint (18, 568, 844, 28); }
    const int solo = (int) std::lround (typed.getParam (pSolo));
    for (int i = 0; i < 3; ++i) solos[(size_t) i]->setToggleState (solo == i + 1, juce::dontSendNotification);
}

// the line at the foot of the window (the place of the kit's status line belongs to what the preset does)
void CremaEditor::footer (juce::String& left, juce::String& right)
{
    Editor::footer (left, right);   // (right: Stereo, Binaural, 5.1 or 7.1)
    const auto& v = scene.currentView();
    juce::String s = typed.getParam (pMatch) > 0.5f ? "Level match " + juce::String (v.matchDb >= 0.05f ? "+" : "") + juce::String (v.matchDb, 1) + " dB" : juce::String ("Level match off");
    if (typed.getParam (pFollow) > 0.5f && scene.hasView() && v.follow) s << "   .   following peaks at " << juce::String ((int) std::lround (v.followDb)) << " dB";
    if (typed.getParam (pDelta) > 0.5f) s << "   .   delta: only what changes";
    if (const int solo = (int) std::lround (typed.getParam (pSolo)); solo > 0) s << "   .   solo: " << juce::String (kBands[juce::jlimit (0, 2, solo - 1)]).toLowerCase();
    if (typed.getParam (pPull) < 0.5f && typed.getParam (pShot) < 0.5f) s << "   .   Pull is at 0: your sound as it was";
    right = s + "   .   " + right;
}
