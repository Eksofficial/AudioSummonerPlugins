#include "CanopyEditor.h"
#include "SkCard.h"
#include <algorithm>
#include <cmath>
#include <functional>

using namespace cny;

// Canopy 2.0: the wide Hand (frame 3), laid out like Changeling: the band display on the plate, the Source list and the speaker lights on its
// left, the Centre, Surround and Room dials on its right, four cards under it. (The engine and the parameters are unchanged.)

namespace
{
    constexpr float kMX = 176.0f, kMW = 364.0f, kMH = 206.0f;   // the band display's place on the plate (x, width, height)

    void canopyPalette()
    {
        skc::grimoireAccent() = { juce::Colour (0xff93b552), juce::Colour (0xffb4d870), juce::Colour (0xffc9a46a), juce::Colour (0xffb4d870) };   // accent, accent hi, second, glow
    }

    juce::Font captionFont() { return (grimoire::on() ? grimoire::display (13.0f) : skc::title (10.5f)).withExtraKerningFactor (0.1f); }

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

    inline juce::Colour moss()  { return juce::Colour (0xff93b552); }
    inline juce::Colour mossHi() { return juce::Colour (0xffb4d870); }
    inline juce::Colour gold()  { return juce::Colour (0xffd29a4a); }
    inline juce::Colour blood() { return juce::Colour (0xffd05a4a); }

    float FX (float f) { return (std::log10 (f) - std::log10 (30.0f)) / (std::log10 (14000.0f) - std::log10 (30.0f)) * kMW; }
    float XF (float x) { return std::pow (10.0f, std::log10 (30.0f) + juce::jlimit (0.0f, 1.0f, x / kMW) * (std::log10 (14000.0f) - std::log10 (30.0f))); }
    float DB (float d) { return juce::jlimit (24.0f, kMH - 26.0f, 24.0f + (-d - 12.0f) / 38.0f * (kMH - 56.0f)); }
    float dbOf (float a) { return 20.0f * std::log10 (juce::jmax (1.0e-4f, a)); }
    float hpR (float f, float fc) { return 1.0f / std::sqrt (1.0f + std::pow (fc / f, 4.0f)); }
    float lpR (float f, float fc, float n) { return 1.0f / std::sqrt (1.0f + std::pow (f / fc, n)); }
}

juce::AudioProcessorEditor* CanopyTraits::createEditor (sk::SkProcessorBase& p)
{
    canopyPalette();
    skc::useSoftSkin();   // the soft skin (SkUI.h)
    return sk::ui::makeEditor<CanopyEditor> (static_cast<CanopyProcessor&> (p));
}

//==============================================================================
CanopyMap::CanopyMap (CanopyProcessor& p) : MapBase (p), typed (p), glowImg (juce::Image::ARGB, (int) kMW, (int) kMH, true)
{
    juce::Random rnd (4242);
    for (int i = 0; i < 70; ++i) { tex[i] = 0.5f + 0.5f * rnd.nextFloat(); ph[i] = rnd.nextFloat() * 6.28f; }
}

void CanopyMap::tick()
{
    if (typed.copyView (view)) haveView = true;
    for (int b = 0; b < 4; ++b)
    {
        const float db = haveView ? 20.0f * std::log10 (juce::jmax (1.0e-5f, view.bandIn[b] / 3.0f)) : -90.0f;
        bandDb[b] += (juce::jmax (-90.0f, db) - bandDb[b]) * 0.2f;
    }
    for (int i = 0; i < 8; ++i)
    {
        const float t = haveView ? juce::jlimit (0.0f, 1.0f, std::sqrt (view.ch[i]) * 1.1f) : 0.0f;
        lampSm[i] += (t - lampSm[i]) * (t > lampSm[i] ? 0.5f : 0.12f);
    }
    auto sm = [] (float& s, float t) { s += (t - s) * 0.15f; };
    sm (lfe, lampSm[3]); sm (centre, lampSm[2]); sm (sur, 0.5f * (lampSm[4] + lampSm[5])); sm (amb, haveView ? juce::jlimit (0.0f, 1.0f, view.ambient * 2.0f) : 0.0f);
}

float CanopyMap::bandAt (float f) const
{
    static const float c[4] = { std::log10 (60.0f), std::log10 (400.0f), std::log10 (2000.0f), std::log10 (10000.0f) };
    const float lf = std::log10 (f);
    if (lf <= c[0]) return bandDb[0];
    if (lf >= c[3]) return bandDb[3];
    for (int k = 0; k < 3; ++k)
        if (lf < c[k + 1]) { const float u = (lf - c[k]) / (c[k + 1] - c[k]), s = u * u * (3.0f - 2.0f * u); return bandDb[k] * (1.0f - s) + bandDb[k + 1] * s; }
    return bandDb[3];
}
float CanopyMap::lpFreq() const { return 9500.0f - 5500.0f * param (pRearDark) / 100.0f - 1500.0f * param (pDepth) / 100.0f; }
float CanopyMap::surDb (float f) const { return -22.0f + dbOf (hpR (f, param (pSurHp)) * lpR (f, lpFreq(), 2.0f) * juce::jmax (0.05f, juce::jmin (1.2f, param (pSurround) / 200.0f))) + param (pLevel) * 0.5f; }
float CanopyMap::lfeDb (float f) const { return -20.0f + dbOf (lpR (f, param (pCross), 8.0f) * juce::jmax (0.05f, param (pBass) / 100.0f * 1.4f + 0.15f)) + param (pLevel) * 0.5f; }

template <class Fn> void CanopyMap::strokeCurve (juce::Graphics& g, Fn fn, juce::Colour c, float th)
{
    std::vector<juce::Point<float>> pts;
    for (int i = 0; i <= 60; ++i) { const float f = 30.0f * std::pow (14000.0f / 30.0f, (float) i / 60.0f); pts.push_back ({ FX (f), DB (fn (f)) }); }
    juce::Path p; p.startNewSubPath (pts[0]);
    for (size_t i = 0; i + 1 < pts.size(); ++i)
    {
        const auto p0 = pts[i == 0 ? 0 : i - 1], p1 = pts[i], p2 = pts[i + 1], p3 = pts[std::min (pts.size() - 1, i + 2)];
        p.cubicTo (p1 + (p2 - p0) / 6.0f, p2 - (p3 - p1) / 6.0f, p2);
    }
    g.setColour (c); g.strokePath (p, juce::PathStrokeType (th));
}

void CanopyMap::updateNodes()
{
    const float hpF = param (pSurHp), xo = param (pCross), lpF = lpFreq();
    nodes = { { pSurHp, hpF, DB (surDb (hpF)), gold() }, { pCross, xo, DB (lfeDb (xo)), skc::dim.brighter (0.2f) }, { pRearDark, lpF, DB (surDb (lpF)), blood() } };
}

int CanopyMap::nodeAt (juce::Point<float> p)
{
    updateNodes(); int best = -1; float bd = 14.0f;
    for (size_t i = 0; i < nodes.size(); ++i) { const float dd = std::hypot (FX (nodes[i].f) - p.x, nodes[i].y - p.y); if (dd < bd) { bd = dd; best = (int) i; } }
    return best;
}

// four layers added the way a canvas 'lighter' blend adds them: the overlaps burn to yellow and white
void CanopyMap::drawGlow()
{
    const float H = kMH, base = H - 12.0f, topMax = H - 74.0f;
    auto P = [this] (int i) { return param (i); };
    const float wob = 1.0f + (float) std::sin (time * 0.8) * P (pMovement) / 400.0f, aa = 1.0f;
    auto lv = [] (float v) { return 0.8f + 0.2f * juce::jlimit (0.0f, 1.0f, std::sqrt (v) * 1.2f); };   // the audio breathes the heights by up to 20 %
    struct Layer { float r, g, b, mu, sg, A, alpha; } L[4] = {
        { 111, 174, 154, std::log10 (P (pCross) * 0.6f), 0.2f, (P (pBass) > 0.5f ? 0.18f + P (pBass) / 100.0f * 0.75f : 0.02f) * wob * lv (lfe), 0.85f * aa },
        { 192, 80, 63, std::log10 (750.0f), 0.3f + P (pPunch) / 900.0f, (P (pCentre) / 100.0f * juce::jmin (1.5f, P (pFront) / 100.0f) * 0.85f + 0.06f) * lv (centre), 0.8f * aa },
        { 147, 181, 82, std::log10 (2800.0f - P (pDepth) * 8.0f), 0.34f + P (pDecorr) / 700.0f, (juce::jmin (1.2f, P (pSurround) / 200.0f * 1.5f) * 0.8f * wob + 0.04f) * lv (sur), 0.72f * aa },
        { 201, 164, 106, std::log10 (1100.0f), 0.5f + P (pRoomSize) / 400.0f, (P (pRoom) > 0.5f ? P (pRoom) / 100.0f * 0.7f * (0.6f + P (pRoomDecay) / 6.0f) : 0.0f) * lv (amb), 0.6f * aa } };
    float top[4];
    for (int k = 0; k < 4; ++k) top[k] = L[k].A * topMax;
    juce::Image::BitmapData bd (glowImg, juce::Image::BitmapData::readWrite);
    const float fMin = std::log10 (30.0f), fMax = std::log10 (14000.0f);
    auto grad = [] (float t) { return t < 0.6f ? 0.93f + (0.53f - 0.93f) * (t / 0.6f) : 0.53f + (0.07f - 0.53f) * ((t - 0.6f) / 0.4f); };
    float yc[4];
    const int W = (int) kMW, Hh = (int) kMH;
    for (int x = 0; x < W; ++x)
    {
        const float lx = fMin + (float) x / kMW * (fMax - fMin);
        for (int k = 0; k < 4; ++k) { const float z = (lx - L[k].mu) / L[k].sg; yc[k] = base - top[k] * std::exp (-0.5f * z * z); }
        for (int y = 0; y < Hh; ++y)
        {
            float r = 0.0f, g2 = 0.0f, b = 0.0f, a = 0.0f;
            if ((float) y < base)
                for (int k = 0; k < 4; ++k)
                    if ((float) y >= yc[k] && top[k] > 1.0f)
                    {
                        const float al = grad (juce::jlimit (0.0f, 1.0f, ((float) y - (base - top[k])) / top[k])) * L[k].alpha;
                        r += L[k].r * al; g2 += L[k].g * al; b += L[k].b * al; a += al * 255.0f;
                    }
            auto* px = (juce::PixelARGB*) (bd.getLinePointer (y) + (size_t) x * (size_t) bd.pixelStride);
            px->setARGB ((juce::uint8) juce::jmin (255, (int) a), (juce::uint8) juce::jmin (255, (int) r), (juce::uint8) juce::jmin (255, (int) g2), (juce::uint8) juce::jmin (255, (int) b));
        }
    }
}

void CanopyMap::paint (juce::Graphics& g)
{
    beginClip (g);
    {   // the card (the soft skin's plate is a textured screen, SkUI.h)
        static juce::Image card;
        if (! card.isValid()) card = sk::card::makeCard (860, 212, juce::Colour (0xff0d120a), juce::Colour (0xff6f8a3a), 4417u);
        if (! skc::softPlate) g.drawImageTransformed (card, juce::AffineTransform::scale (0.5f));
    }
    const auto accent = skc::brass, light = skc::text, dim = skc::dim;
    const float t = (float) time;

    g.setColour (accent);   // the card's title
    g.setFont (captionFont());
    g.drawText ("THE SOURCE", juce::Rectangle<float> (16.0f, 6.0f, 130.0f, 16.0f), juce::Justification::centredLeft, false);
    g.drawText ("THE CANOPY", juce::Rectangle<float> (kMX, 4.0f, kMW, 16.0f), juce::Justification::centred, false);

    // the band display, in its own frame
    g.saveState();
    g.addTransform (juce::AffineTransform::translation (kMX, 4.0f));
    g.reduceClipRegion (0, 0, (int) kMW, (int) kMH);
    {
        static const float fl[8] = { 50, 100, 250, 500, 1000, 2500, 5000, 10000 };
        static const char* ft[8] = { "50", "100", "250", "500", "1K", "2.5K", "5K", "10K" };
        g.setFont (skc::sans (8.5f));
        for (int i = 0; i < 8; ++i)
        {
            const float x = FX (fl[i]);
            g.setColour (dim); g.drawText (ft[i], juce::Rectangle<float> (x - 18.0f, 16.0f, 36.0f, 11.0f), juce::Justification::centred, false);
            g.setColour (skc::border.brighter (0.3f).withAlpha (0.6f));
            for (float y = 30.0f; y < kMH - 12.0f; y += 6.0f) g.fillRect (x - 0.5f, y, 1.0f, 2.0f);
        }
        static const struct { float f; const char* t; } splits[3] = { { 180.0f, "180" }, { 900.0f, "900" }, { 4500.0f, "4500" } };
        for (const auto& s : splits)
        {
            g.setColour (moss().withAlpha (0.5f));
            for (float y = 42.0f; y < kMH - 12.0f; y += 7.0f) g.fillRect (FX (s.f) - 0.5f, y, 1.0f, 3.0f);
            g.setColour (moss().withAlpha (0.8f)); g.setFont (skc::sans (9.0f));
            g.drawText (s.t, juce::Rectangle<float> (FX (s.f) + 4.0f, 40.0f, 50.0f, 12.0f), juce::Justification::centredLeft, false);
        }
        const float bw = kMW / 70.0f;   // the silhouette of the sound
        g.setColour (dim.withAlpha (0.2f));
        for (int i = 0; i < 70; ++i)
        {
            const float f = 30.0f * std::pow (14000.0f / 30.0f, (float) i / 70.0f);
            const float y = DB (bandAt (f) - 4.0f - 8.0f * (1.0f - tex[i]) + 1.5f * std::sin (t * 4.0f + ph[i]));
            if (y < kMH - 27.0f) g.fillRect ((float) i * bw, y, bw * 0.7f, kMH - 12.0f - y);
        }
        drawGlow();
        g.setColour (juce::Colours::black);   // (an image is drawn with the current colour's alpha)
        g.drawImageAt (glowImg, 0, 0);
        strokeCurve (g, [this] (float f) { return surDb (f); }, light, 1.3f);
        strokeCurve (g, [this] (float f) { return lfeDb (f); }, juce::Colour (0xff6fae9a), 1.3f);
        updateNodes();
        for (const auto& n : nodes)
        {
            juce::Path d; d.addRectangle (-4.5f, -4.5f, 9.0f, 9.0f);
            d.applyTransform (juce::AffineTransform::rotation (juce::MathConstants<float>::pi * 0.25f).translated (FX (n.f), n.y));
            g.setColour (n.col); g.fillPath (d); g.setColour (light); g.strokePath (d, juce::PathStrokeType (1.0f));
        }
    }
    g.restoreState();

    // the eight speaker lights, under the Source list
    static const struct { const char* n; float x, y; int ch; } lamp[8] = { { "L", 30, 146, 0 }, { "C", 76, 136, 2 }, { "R", 122, 146, 1 }, { "Ls", 18, 168, 4 }, { "Rs", 134, 168, 5 }, { "Lsr", 40, 192, 6 }, { "Rsr", 112, 192, 7 }, { "LFE", 76, 178, 3 } };
    for (const auto& l : lamp)
    {
        const bool here = ! haveView || l.ch < 2 || (view.surroundBus && (l.ch < 6 || view.rears));
        const float v = lampSm[l.ch];
        if (here && v > 0.02f) glow (g, { l.x, l.y }, 11.0f, mossHi(), 0.45f * v);
        g.setColour (here ? juce::Colour (0xff4f6a2e).interpolatedWith (juce::Colour (0xffe2f4b4), v) : skc::border);
        g.fillEllipse (l.x - 4.5f, l.y - 4.5f, 9.0f, 9.0f);
        g.setColour (dim.withAlpha (here ? 0.9f : 0.45f)); g.setFont (skc::sans (8.0f));
        g.drawText (l.n, juce::Rectangle<float> (l.x - 15.0f, l.y + 4.0f, 30.0f, 10.0f), juce::Justification::centred, false);
    }
    endClip (g);
}

void CanopyMap::mouseMove (const juce::MouseEvent& e)
{
    if (active < 0) setMouseCursor (nodeAt ({ e.position.x - kMX, e.position.y - 4.0f }) >= 0 ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
}
void CanopyMap::mouseDown (const juce::MouseEvent& e)
{
    const int n = nodeAt ({ e.position.x - kMX, e.position.y - 4.0f });
    if (n < 0) return;
    active = n;
    dragBegin (nodes[(size_t) n].param, -1);
}
void CanopyMap::mouseDrag (const juce::MouseEvent& e)
{
    if (active < 0) return;
    const float f = XF (e.position.x - kMX);
    if (active == 0) dragSet (pSurHp, juce::jlimit (60.0f, 400.0f, f));
    else if (active == 1) dragSet (pCross, juce::jlimit (40.0f, 140.0f, f));
    else dragSet (pRearDark, (9500.0f - 1500.0f * param (pDepth) / 100.0f - juce::jlimit (3500.0f, 9500.0f, f)) / 5500.0f * 100.0f);
}
void CanopyMap::mouseUp (const juce::MouseEvent&) { if (active >= 0) dragEnd(); active = -1; }
void CanopyMap::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int n = nodeAt ({ e.position.x - kMX, e.position.y - 4.0f });
    if (n >= 0) resetParams ({ nodes[(size_t) n].param });
}

//==============================================================================
CanopyEditor::CanopyEditor (CanopyProcessor& p)
    : Editor (p, { "Can", "opy", "stereo to 5.1 and 7.1",
                   "CANOPY", "UPMIXER", { "UPMIX" }, sk::ui::Emblem::leaf, 3, "BOOK IV", 4, 4 }),
      typed (p), map (p)
{
    setMap (map);   // the plate (860 x 212): the band display in the middle

    // ---- the plate: the Source list on the left, the three ring dials on the right
    {
        auto cg = std::make_unique<sk::ui::ChoiceGrid> (proc, pSource, 1);
        cg->setListStyle (true);
        plate (std::move (cg), { 12, 24, 150, 24 * 4 });
    }
    plate (std::make_unique<sk::ui::Knob> (proc, pCentre, "Centre"), { 546, 8, 92, 96 });
    plate (std::make_unique<sk::ui::Knob> (proc, pSurround, "Surround"), { 640, 8, 92, 96 });
    plate (std::make_unique<sk::ui::Knob> (proc, pRoom, "Room"), { 734, 8, 92, 96 });
    plate (std::make_unique<sk::ui::Knob> (proc, pBass, "Bass"), { 546, 108, 92, 96 });
    plate (std::make_unique<sk::ui::Knob> (proc, pDepth, "Depth"), { 640, 108, 92, 96 });
    plate (std::make_unique<sk::ui::Knob> (proc, pLevel, "Level"), { 734, 108, 92, 96 });

    // ---- the four cards
    wideCard (0, "I THE CENTRE", "dialogue to the middle");
    row (0, pFront, "Front");
    row (0, pPunch, "Punch");
    row (0, pFrontTake, "Take From Front");

    wideCard (0, "II THE SURROUND", "what goes behind you");
    row (0, pDecorr, "Decorrelation");
    row (0, pMovement, "Movement");
    row (0, pSurHp, "Surround Low-cut");
    row (0, pRearDark, "Rear Darkness");

    wideCard (0, "III THE ROOM", "the space round you");
    row (0, pRoomSize, "Room Size");
    row (0, pRoomDecay, "Room Decay");

    wideCard (0, "IV THE LOW END", "the LFE");
    row (0, pCross, "Bass Crossover");

    finish();
}

void CanopyEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    if (map.hasView())
    {
        const auto& v = map.currentView();
        labels.add ("TRACK");  values.add (! v.surroundBus ? "NO 5.1 / 7.1" : (v.rears ? "7.1" : "5.1"));
        labels.add ("IN");     values.add (juce::String (v.source == 0 ? "STEREO" : (v.source == 1 ? "QUAD" : "MONO")));
    }
    rightLabel = "SOURCE";
    rightValue = fmt (pSource);
}
