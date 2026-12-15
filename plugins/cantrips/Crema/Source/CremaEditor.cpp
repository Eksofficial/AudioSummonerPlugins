#include "CremaEditor.h"

using namespace crm;
using sk::cantrip::rgb;

namespace
{
    void cremaPalette()
    {
        auto& P = sk::cantrip::pal();
        P.panel = juce::Colour (0xff1c1410); P.edge = juce::Colour (0xff5a4030); P.gold = juce::Colour (0xffd9a45c);
        P.ink = juce::Colour (0xfff2e8dc); P.dim = juce::Colour (0xffa08c78); P.well = juce::Colour (0xff100b08);
        P.btn = juce::Colour (0xff8a5a32); P.btnInk = juce::Colour (0xfffff4e6);
    }

    uint32_t mixc (uint32_t a, uint32_t b, float t)
    {
        t = juce::jlimit (0.0f, 1.0f, t);
        auto ch = [&] (int s) { return (uint32_t) std::lround ((float) ((a >> s) & 255u) * (1.0f - t) + (float) ((b >> s) & 255u) * t); };
        return 0xff000000u | (ch (16) << 16) | (ch (8) << 8) | ch (0);
    }

    void line (sk::cantrip::Pix& px, float x0, float y0, float x1, float y1, int thick, uint32_t c)
    {
        const int n = (int) std::ceil (std::max (std::abs (x1 - x0), std::abs (y1 - y0))) + 1;
        for (int i = 0; i <= n; ++i)
        {
            const float t = (float) i / (float) n;
            const int x = (int) std::lround (x0 + (x1 - x0) * t), y = (int) std::lround (y0 + (y1 - y0) * t);
            px.rect (x - thick / 2, y - thick / 2, thick, thick, c);
        }
    }

    void disc (sk::cantrip::Pix& px, int cx, int cy, int r, uint32_t c)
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
    return sk::cantrip::makeEditor<CremaEditor> (static_cast<CremaProcessor&> (p));
}

//==============================================================================
CremaScene::CremaScene (CremaProcessor& p) : Scene (p), typed (p) {}

float CremaScene::leverAngle (float pull) const
{
    return kUpAngle + (kDownAngle - kUpAngle) * juce::jlimit (0.0f, 1.0f, pull);
}

float CremaScene::pullFromPoint (juce::Point<float> p) const
{
    const float a = std::atan2 ((float) kPivotY - p.y, std::max (4.0f, p.x - (float) kPivotX));
    return juce::jlimit (0.0f, 1.0f, (kUpAngle - a) / (kUpAngle - kDownAngle));
}

void CremaScene::sceneDown (juce::Point<float> p, const juce::MouseEvent&)
{
    // the lever: anywhere right of the pivot and above the group head
    if (p.x > (float) kPivotX + 6.0f && p.y < 82.0f && p.x < (float) kPivotX + kLeverLen + 14.0f)
    {
        dragging = true;
        typed.setParamFromUi (pPull, std::round (pullFromPoint (p) * 100.0f));
    }
}

void CremaScene::sceneDrag (juce::Point<float> p, const juce::MouseEvent&)
{
    if (dragging) typed.setParamFromUi (pPull, std::round (pullFromPoint (p) * 100.0f));
}

void CremaScene::sceneUp (juce::Point<float>, const juce::MouseEvent&) { dragging = false; }

void CremaScene::update (float dt)
{
    haveView = typed.copyView (view) || haveView;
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

void CremaScene::render (sk::cantrip::Pix& px)
{
    // wall and counter
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
            px.set (x, y, mixc (0x16100c, 0x2a1d15, (float) y / (float) H));
    for (int y = 10; y < 112; y += 12)   // tiles
        for (int x = 0; x < W; ++x) px.set (x, y, rgb (0x201610));
    for (int x = 0; x < W; x += 16)
        for (int y = 0; y < 112; ++y) px.set (x + ((y / 12) % 2) * 8, y, rgb (0x201610));
    px.rect (0, 116, W, H - 116, rgb (0x5a3a22));
    for (int x = 0; x < W; x += 3) px.set (x, 118 + (x * 7 % 5), rgb (0x4a2e1a));
    px.rect (0, 116, W, 1, rgb (0x7a5232));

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

    // the cup, its crema and the stream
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
            px.rect (kCupX + 2, top, kCupW - 4, lvl, rgb (0x4a2a16));
            const int crema = std::min (lvl, 1 + (int) std::lround (shownPull * 3.0f));   // more Pull, thicker crema
            px.rect (kCupX + 2, top, kCupW - 4, crema, mixc (0x9a6a3a, 0xd8a868, shownPull));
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
                px.rect (kSpoutX - w / 2, y, w, 1, mixc (0x5a3218, 0xb07a40, flow));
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
    if (haveView && view.shot > 0.05f) px.text ("PULLING A SHOT", 6, 4, rgb (0xffd08a));
    else px.text ("PULL " + juce::String (pullPct) + "%", 6, 4, rgb (0xd9a45c));
    if (param (pDelta) > 0.5f) px.text ("DELTA", W - 36, 4, rgb (0xff8a50));
    else if (haveView && view.solo > 0)
    {
        static const char* names[3] = { "SOLO LOW", "SOLO MID", "SOLO HIGH" };
        const juce::String s (names[juce::jlimit (0, 2, view.solo - 1)]);
        px.text (s, W - 6 - s.length() * 6, 4, rgb (0xffd08a));
    }
}

//==============================================================================
CremaEditor::CremaEditor (CremaProcessor& p)
    : Editor (p, { "Crema", sk::ui::Emblem::flame,
                   "Three-band upward and downward compression, the loud-and-close sound, with a Pull that brews it into your sound. "
                   "Your sound is split into low, mid and high; in each band Down presses what is loud and Up lifts what is quiet, so detail "
                   "comes forward and the tail fills in. Pull is how much of that crema is in the output: 0 is your sound as it was, 100 all crema. "
                   "Time is how quickly it grabs and lets go. PULL A SHOT takes Pull to 100% for as long as it is on (automate it for a moment of "
                   "full crema). Level match keeps the result about as loud as your sound, so Pull changes the texture, not the level. "
                   "Drag the lever to set Pull. The gauge is how hard it is working, the lamps are the bands (amber lifting, red pressing), "
                   "and the cup fills with what comes out." }),
      typed (p), scene (p)
{
    setScene (scene);
    bar (pPull);
    bar (pUp);
    bar (pDown);
    bar (pTime);
    shotButton = &button ("PULL A SHOT", [this] { typed.setParamFromUi (pShot, typed.getParam (pShot) > 0.5f ? 0.0f : 1.0f); });
    settingPage ("I Bands");
    setting (pLoLevel);
    setting (pMidLevel);
    setting (pHiLevel);
    setting (pXLo);
    setting (pXHi);
    setting (pSolo);
    settingPage ("II Shape");
    setting (pLoUp);
    setting (pMidUp);
    setting (pHiUp);
    setting (pLoDown);
    setting (pMidDown);
    setting (pHiDown);
    settingPage ("III Feel");
    setting (pInput);
    setting (pFloor);
    setting (pLink);
    setting (pMatch);
    setting (pDelta);
    setting (pOutput);
    setting (pCeiling);
    outputSettings();
}

void CremaEditor::footer (juce::String& left, juce::String& right)
{
    Editor::footer (left, right);
    if (shotButton != nullptr)
    {
        const juce::String t = typed.getParam (pShot) > 0.5f ? "STOP THE SHOT" : "PULL A SHOT";
        if (shotButton->getButtonText() != t) { shotButton->setButtonText (t); shotButton->repaint(); }
    }
    Dsp::View v;
    if (typed.copyView (v))
    {
        auto band = [] (const char* name, float g) { return juce::String (name) + " " + (g >= 0.05f ? "+" : "") + juce::String (g, 1); };
        left = band ("LO", v.gainDb[0]) + "  " + band ("MID", v.gainDb[1]) + "  " + band ("HI", v.gainDb[2]);
        right = typed.getParam (pMatch) > 0.5f ? "Match " + juce::String (v.matchDb >= 0.05f ? "+" : "") + juce::String (v.matchDb, 1) + " dB" : juce::String ("Match off");
    }
}
