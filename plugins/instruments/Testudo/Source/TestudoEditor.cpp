#include "TestudoEditor.h"
#include "TestudoAssets.h"
#include <cmath>

using namespace tst;
using sk::rite::glow;

namespace
{
    constexpr float kPiF = sk::rite::kPi, kTwoPi = sk::rite::kTwoPi;

    void testudoPalette()
    {
        auto& P = sk::rite::pal();
        P.bg = juce::Colour (0xff120d18);
        P.panel = juce::Colour (0xff231a33);
        P.line = juce::Colour (0xff3d3450);
        P.ink = juce::Colour (0xffefe6d4);
        P.dim = juce::Colour (0xffa297b8);
        P.accent = juce::Colour (0xffeab04e);
        P.accent2 = juce::Colour (0xfff3e6cb);
        P.glow = juce::Colour (0xffeab04e);
       #ifdef SK_GRIMOIRE
        sk::rite::grimoirePalette (P.accent, P.glow);   // the grimoire look: its greys round the machine's own colour
       #endif
    }

    // the mark beside the title: a tortoise shell on its legs
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
       #ifdef SK_GRIMOIRE
    {
        const auto m = r.getCentre();
        const auto a = sk::rite::pal().accent, k = sk::gm::ink();
        juce::ignoreUnused (k); for (auto d : { juce::Point<float> (0.0f, -4.6f), juce::Point<float> (4.6f, 0.0f), juce::Point<float> (0.0f, 4.6f), juce::Point<float> (-4.6f, 0.0f) }) sk::gm::diamond (g, m + d, 3.4f, a);
        return;
    }
       #endif
        const auto m = r.getCentre().translated (0.0f, 4.0f); g.setColour (c); juce::Path p; p.addCentredArc (m.x, m.y, 11.0f, 11.0f, 0.0f, -0.5f * kPiF, 0.5f * kPiF, true); p.closeSubPath();
        p.startNewSubPath (m.x - 4.0f, m.y - 10.2f); p.lineTo (m.x - 4.0f, m.y - 5.0f); p.lineTo (m.x, m.y - 2.0f); p.lineTo (m.x + 4.0f, m.y - 5.0f); p.lineTo (m.x + 4.0f, m.y - 10.2f); p.startNewSubPath (m.x, m.y - 2.0f); p.lineTo (m.x, m.y);
        p.startNewSubPath (m.x - 8.0f, m.y + 1.0f); p.lineTo (m.x - 8.0f, m.y + 4.0f); p.startNewSubPath (m.x + 8.0f, m.y + 1.0f); p.lineTo (m.x + 8.0f, m.y + 4.0f); g.strokePath (p, juce::PathStrokeType (1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (sk::rite::pal().accent); g.fillEllipse (juce::Rectangle<float> (4.0f, 4.0f).withCentre (m.translated (0.0f, -7.2f)));
    }

    const char* const kAbout =
        "Testudo is a wall of five shields and the hands that strike it, for claps, toms and cymbals.\n\n"
        "Wall changes what a shield is made of. Palms clap, hide makes toms, bronze makes cymbals, and oak, iron and shell go further. With changes what strikes it. Each shield can be different, so one window can hold a clap, three toms and a crash.\n\n"
        "The five dials on the left belong to the shields. Knobs says whether they turn all five or only the one you struck last. Hands goes from one to twelve. Spread to the right is a crowd that lands together; to the left the hands come in order and grow louder, for flams and rolls. The dials on the right are for the whole wall.\n\n"
        "The roof is the other half of the instrument. Tap it and it falls, and everything stops, the yard too. Pull it down and hold it, or let Shut drop it after each hit. The next hit throws it open.\n\n"
        "Keys 36 to 40 strike the shields from left to right. 41 drops the roof, 42 holds it shut, and 43 to 47 strike with one hand only. From key 48 up each shield has an octave of its own, the largest first. The mod wheel pulls the roof down.\n\n"
        "The steps at the bottom play it as a pattern, in time with your project or from the Play button. Swell keeps the hands going while a key is held, or until the next step: growing, steady or fading. A step you switch on gets the shield you struck last, and the slider under it is its strength. Shift-click a step to drop the roof there. The Edit menu has each preset's own pattern. A preset brings its own pattern into the letter on show: Edit, Undo gives you yours back and keeps the sound.\n\n"
        "A pattern has up to 32 steps on every row. Right-click a step for its chance, repeats and more; A to D are four patterns; drag MIDI into your project. Right-drag a dial to let every hit move it a little by chance.\n\n"
        "Muster shows every machine of the project (Deadfall, Caltrop, Springald, Testudo, Palisade): they start together, change patterns together, and can duck, shake or stop each other.\n\n"
        "Click the chip to render takes of the shield you struck last, then drag them into your project: stereo, 5.1 or 7.1.";

    juce::String num (int i) { return juce::String (i).paddedLeft ('0', 2); }
    float easeTo (float dt, float rate) { return 1.0f - std::exp (-dt * rate); }
    juce::String msText (double ms) { return ms < 9.95 ? juce::String (ms, 1) : juce::String (juce::roundToInt (ms)); }
    bool isPlate (int wall) { return wall == bronze || wall == iron; }

    // one way of a triangle filter: for each pixel of the result, which source pixels it takes and how much of each
    struct Taps { std::vector<int> first; std::vector<int> count; std::vector<float> w; int most = 0; };
    Taps tapsFor (int out0, int outN, float r, float offset, int inN)
    {
        Taps t; const float reach = juce::jmax (1.0f, 1.0f / r); t.most = (int) std::ceil (reach * 2.0f) + 2; t.first.resize ((size_t) outN); t.count.resize ((size_t) outN); t.w.assign ((size_t) (outN * t.most), 0.0f);
        for (int i = 0; i < outN; ++i)
        {
            const float c = ((float) (out0 + i) + 0.5f) / r - offset - 0.5f; const int a = juce::jmax (0, (int) std::ceil (c - reach)), b = juce::jmin (inN - 1, (int) std::floor (c + reach));
            float sum = 0.0f; for (int k = (int) std::ceil (c - reach); k <= (int) std::floor (c + reach); ++k) sum += juce::jmax (0.0f, 1.0f - std::abs ((float) k - c) / reach);
            t.first[(size_t) i] = a; t.count[(size_t) i] = juce::jlimit (0, t.most, b - a + 1);
            for (int k = 0; k < t.count[(size_t) i]; ++k) t.w[(size_t) (i * t.most + k)] = juce::jmax (0.0f, 1.0f - std::abs ((float) (a + k) - c) / reach) / juce::jmax (1.0e-6f, sum);   // (what lies outside the picture is clear)
        }
        return t;
    }

    // part of a sheet, scaled by r into an image that lines up with the grid of the whole picture
    juce::Image scaled (const juce::Image::BitmapData& in, int x, int y, int w, int h, float r, int ox, int oy, int& dx, int& dy)
    {
        dx = (int) std::floor ((float) ox * r - 1.0f); dy = (int) std::floor ((float) oy * r - 1.0f);
        const int W = (int) std::ceil ((float) (ox + w) * r + 1.0f) - dx, H = (int) std::ceil ((float) (oy + h) * r + 1.0f) - dy;
        juce::Image out (juce::Image::ARGB, W, H, true, juce::SoftwareImageType());
        const auto tx = tapsFor (dx, W, r, (float) ox, w), ty = tapsFor (dy, H, r, (float) oy, h);
        std::vector<float> mid ((size_t) (W * h * 4), 0.0f);
        for (int j = 0; j < h; ++j)
        {
            const auto* line = in.getLinePointer (y + j) + x * in.pixelStride;
            for (int i = 0; i < W; ++i)
            {
                float s[4] = { 0, 0, 0, 0 }; const float* wt = &tx.w[(size_t) (i * tx.most)]; const auto* p = line + tx.first[(size_t) i] * in.pixelStride;
                for (int k = 0; k < tx.count[(size_t) i]; ++k, p += in.pixelStride) for (int c = 0; c < 4; ++c) s[c] += wt[k] * (float) p[c];
                for (int c = 0; c < 4; ++c) mid[(size_t) ((j * W + i) * 4 + c)] = s[c];
            }
        }
        juce::Image::BitmapData o (out, juce::Image::BitmapData::writeOnly);
        std::vector<float> row ((size_t) (W * 4));
        for (int j = 0; j < H; ++j)
        {
            std::fill (row.begin(), row.end(), 0.0f); const float* wt = &ty.w[(size_t) (j * ty.most)];
            for (int k = 0; k < ty.count[(size_t) j]; ++k) { const float* m = &mid[(size_t) ((ty.first[(size_t) j] + k) * W * 4)]; for (int i = 0; i < W * 4; ++i) row[(size_t) i] += wt[k] * m[i]; }
            auto* d = o.getLinePointer (j); for (int i = 0; i < W; ++i, d += o.pixelStride) for (int c = 0; c < 4; ++c) d[c] = (juce::uint8) juce::jlimit (0, 255, juce::roundToInt (row[(size_t) (i * 4 + c)]));
        }
        return out;
    }
}

juce::AudioProcessorEditor* TestudoTraits::createEditor (sk::SkProcessorBase& p)
{
    testudoPalette();
    return sk::rite::makeEditor<TestudoEditor> (static_cast<TestudoProcessor&> (p));
}

//==============================================================================
void TestudoSprites::build (float pixelsPerUnit)
{
    px = pixelsPerUnit; parts.clear();
    const float r = px / art::kPx;
    for (int s = 0; s < art::kNumSheets; ++s)
    {
        int size = 0; const char* data = TestudoAssets::getNamedResource (("testudo_" + juce::String (s) + "_png").toRawUTF8(), size);
        if (data == nullptr) continue;
        const auto sheet = juce::SoftwareImageType().convert (juce::ImageFileFormat::loadFrom (data, (size_t) size)).convertedToFormat (juce::Image::ARGB);
        if (! sheet.isValid()) continue;
        const juce::Image::BitmapData in (sheet, juce::Image::BitmapData::readOnly);
        for (const auto& q : art::kSprites)
            if (q.sheet == s)
            {
                Part p; int dx = 0, dy = 0; p.image = scaled (in, q.x, q.y, q.w, q.h, r, q.ox, q.oy, dx, dy);
                p.x = dx; p.y = dy; parts[q.name] = std::move (p);
            }
    }
}

const TestudoSprites::Part* TestudoSprites::find (const std::string& name) const
{
    const auto it = parts.find (name);
    return it == parts.end() ? nullptr : &it->second;
}

//==============================================================================
TestudoStage::TestudoStage (TestudoProcessor& p, TestudoEditor& e) : Stage (p), typed (p), ed (e)
{
    setOpaque (true);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    const auto& t = p.engineForUi().motionTrace(); evAt = t.evAt.load(); roof = t.roof.load(); wasShut = roof < 0.2f;
    // a trough of coals behind the shields: they glow with the shield in front of them
    for (int i = 0; i < 34; ++i) coals.push_back ({ -3.6f + 7.2f * ((float) i + 0.5f) / 34.0f, 0.9f + (i % 2 ? 0.16f : -0.16f), (3.0f + (float) (i * 7 % 5) * 0.4f) * 0.87f });
    clock.startTimerHz (60);
}

TestudoStage::~TestudoStage()
{
    clock.stopTimer();
    if (held.kind == roofPart && moved > 4.0f) typed.postEvent (Dsp::evLetGo);
}

void TestudoStage::strike (int i, float velocity) { typed.postEvent (Dsp::evStrike, (float) i, velocity, 0.0f); }

//------------------------------------------------------------------------------ what the engine did since the last frame
void TestudoStage::readTrace()
{
    const auto& t = typed.engineForUi().motionTrace(); const auto ev = t.evAt.load (std::memory_order_acquire); const auto rl = std::memory_order_relaxed; const bool move = sk::motion::on();
    if (ev - evAt > 64) evAt = ev - juce::jmin<std::uint32_t> (ev, 16);
    for (; evAt != ev; ++evAt)
    {
        const auto q = evAt % Trace::kEvents; const float v = t.evValue[q].load (rl);
        if (t.evKind[q].load (rl) != evLand) continue;
        static const int order[3] = { 1, 0, 2 };
        const int i = juce::jlimit (0, kShields - 1, t.evShield[q].load (rl)), h = t.evHand[q].load (rl), n = handsOf (i), w = wallOf (i);
        auto& a = arms[(size_t) (i * 3 + (n == 1 ? 1 : n == 2 ? (h % 2) * 2 : order[h % 3]))]; a.u = 0.0f; a.hold = 0.045f; a.v = 0.0f;
        if (! move) continue;
        const auto& c = art::kPlace[i]; rec[(size_t) i] = juce::jmax (rec[(size_t) i], 0.35f + 0.65f * v); shake = juce::jmax (shake, v * 0.22f);
        burst (isPlate (w) ? 5 : 3, c.x + (rng.nextFloat() - 0.5f) * 0.5f, c.y - 0.15f, c.z, v, isPlate (w)); if (ripples.size() > 12) ripples.erase (ripples.begin()); ripples.push_back ({ i, 1.0f, v });
    }
    roof = t.roof.load (rl); wet = juce::jmax (t.wet.load (rl), wet * 0.9f); if (wet < 0.002f) wet = 0.0f;
    for (size_t i = 0; i < env.size(); ++i) { env[i] = juce::jmax (t.env[i].load (rl), env[i] * 0.8f); if (env[i] < 0.004f) env[i] = 0.0f; }
    if (roof < 0.12f && ! wasShut) { wasShut = true; if (move) { shake = juce::jmax (shake, 0.55f); for (int i = 0; i < 26; ++i) { const float u = rng.nextFloat() * 2.0f - 1.0f; burst (1, u * 4.6f, art::kFront - 0.1f + u * u * 0.5f, art::kRoof, 0.4f, false); } } }
    if (roof > 0.5f) wasShut = false;
}

void TestudoStage::burst (int n, float x, float y, float z, float v, bool hot)
{
    for (int i = 0; i < n && sparks.size() < 160; ++i)
    {
        const float a = rng.nextFloat() * kTwoPi, s = (1.0f + rng.nextFloat() * 3.0f) * (0.35f + v);
        sparks.push_back ({ x, y, z, std::sin (a) * s, -std::abs (std::cos (a)) * s * 0.8f, (1.0f + rng.nextFloat() * 3.0f) * (0.4f + v), 1.0f, hot });
    }
}

//------------------------------------------------------------------------------ sixty times a second while something moves
void TestudoStage::frameTick()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    const float dt = juce::jlimit (0.004f, 0.05f, lastMs > 0.0 ? (float) (now - lastMs) * 0.001f : 0.016f); lastMs = now;
    time += dt; update (dt);
}

void TestudoStage::update (float dt)
{
    typed.copyView (view); const float roofWas = roof; readTrace();
    if (settle > 0 && --settle == 0) dirty = true;
    shake *= std::exp (-dt * 9.0f); if (shake < 0.02f) shake = 0.0f;
    tagT = juce::jmax (0.0f, tagT - dt);

    float moves = std::abs (roof - roofWas);
    for (int i = 0; i < kShields; ++i)
    {
        const int n = handsOf (i); auto& r = rec[(size_t) i]; r *= std::exp (-dt * (isPlate (wallOf (i)) ? 5.0f : 11.0f)); if (r < 0.01f) r = 0.0f;
        for (int j = 0; j < 3; ++j)
        {   // an arm that is used waits a little closer; it is down for a moment when it lands, then thrown back
            auto& a = arms[(size_t) (i * 3 + j)]; const float was = a.u, rest = n > 2 || (n == 1 ? j == 1 : j != 1) ? 0.9f : 1.0f;
            if (a.hold > 0.0f) { a.hold -= dt; a.u = 0.0f; moves += 1.0f; }
            else { a.v += (rest - a.u) * 170.0f * dt; a.v *= std::exp (-dt * 13.0f); a.u = juce::jlimit (0.0f, 1.0f, a.u + a.v * dt); if (std::abs (rest - a.u) < 0.004f && std::abs (a.v) < 0.05f) { a.u = rest; a.v = 0.0f; } }
            moves += std::abs (a.u - was);
        }
        moves += r;
    }
    for (auto& c : coals)
    {
        float e = 0.0f; for (int i = 0; i < kShields; ++i) e += env[(size_t) i] * juce::jmax (0.0f, 1.0f - std::abs (c.x - art::kPlace[i].x) / 1.5f);
        e = juce::jlimit (0.0f, 1.0f, e * 1.5f * (0.75f + 0.25f * std::sin ((float) time * 13.0f + c.x * 5.0f))); c.v += (e - c.v) * easeTo (dt, e > c.v ? 60.0f : 9.0f); if (c.v < 0.01f) c.v = 0.0f; moves += c.v;
    }
    for (size_t i = ripples.size(); i-- > 0;) { ripples[i].life -= dt * 4.5f; if (ripples[i].life <= 0.0f) ripples.erase (ripples.begin() + (long) i); }
    for (size_t i = sparks.size(); i-- > 0;) { auto& q = sparks[i]; q.vz -= 11.0f * dt; q.x += q.vx * dt; q.y += q.vy * dt; q.z += q.vz * dt; q.life -= dt * 3.0f; if (q.life <= 0.0f) { sparks[i] = sparks.back(); sparks.pop_back(); } }

    // still: nothing is drawn, so an idle window costs nothing
    float sum = (float) ed.chosen() + (ed.one() ? 7.0f : 0.0f); for (int i = 0; i < kShields; ++i) sum = sum * 1.7f + (float) (wallOf (i) * 12 + handsOf (i)) + 60.0f * param (at (i, oWith));
    const bool moving = moves > 0.0005f || shake + tagT + wet > 0.0f || ! ripples.empty() || ! sparks.empty() || ! juce::exactlyEqual (sum, lastSum);
    lastSum = sum;
    if (moving || dirty || ! quietShown) { stale = true; quietShown = ! moving; if (dirty) repaint(); else repaint (0, 50, kArea.getWidth(), kArea.getHeight() - 50); }
}

//------------------------------------------------------------------------------ drawing
juce::Rectangle<float> TestudoStage::partBounds (const std::string& name, float dx, float dy) const
{
    for (const auto& q : art::kSprites)
        if (name == q.name)
        {
            const float f = kU / art::kPx;
            return { ((float) q.ox - art::kW * 0.5f) * f + kX + dx, ((float) q.oy - art::kH * 0.5f) * f + kY + dy, (float) q.w * f, (float) q.h * f };
        }
    return {};
}

void TestudoStage::put (juce::Graphics& g, const std::string& name, float dx, float dy)
{
    if (const auto* p = sprites.find (name))
    {
        const float r = sprites.scale() / art::kPx, ox = (kX - (float) kArea.getX()) * physNow - art::kW * 0.5f * r, oy = (kY - (float) kArea.getY()) * physNow - art::kH * 0.5f * r;
        g.drawImageAt (p->image, juce::roundToInt (ox) + p->x + juce::roundToInt (dx * physNow) + shift.x, juce::roundToInt (oy) + p->y + juce::roundToInt (dy * physNow) + shift.y);
    }
}

juce::Point<float> TestudoStage::beside (int i, int j)
{
    const auto& c = art::kPlace[i]; const float d = (float) (j - 1) * c.r * 0.62f, a = std::cos (c.turn) * d, b = std::sin (c.turn) * d; return { (a * kCos - b * kSin) * kU, -(a * kSin + b * kCos) * 0.5f * kU };
}

void TestudoStage::paint (juce::Graphics& g)
{
    const float phys = juce::jmax (0.5f, g.getInternalContext().getPhysicalPixelScaleFactor());
    if (! backdrop.isValid() || dirty || (std::abs (phys - physNow) > 0.001f && std::abs (phys - wantPhys) > 0.001f))
    {
        if (! backdrop.isValid() || dirty)
        {
            // the window's own background behind the machine, and the deck that never moves
            if (std::abs (phys - physNow) > 0.001f || sprites.scale() <= 0.0f) { physNow = phys; sprites.build (kU * phys); }
            wantPhys = phys; dirty = false; settle = 0;
            const int w = (int) std::ceil ((float) kArea.getWidth() * phys), h = (int) std::ceil ((float) kArea.getHeight() * phys);
            plain = juce::Image (juce::Image::RGB, w, h, true, juce::SoftwareImageType());
            { juce::Graphics b (plain); b.addTransform (juce::AffineTransform::translation ((float) -kArea.getX(), (float) -kArea.getY()).scaled (phys)); ed.paint (b); }
            backdrop = plain.createCopy(); shift = {};
            { juce::Graphics b (backdrop); put (b, "base"); }
            frame = juce::Image (juce::Image::RGB, w, h, false, juce::SoftwareImageType()); stale = true;
        }
        else { wantPhys = phys; settle = 15; }                 // the window is being resized: the pictures are made again when it stops
    }
    if (stale) { const double t0 = juce::Time::getMillisecondCounterHiRes(); render (physNow); stale = false; const float ms = (float) (juce::Time::getMillisecondCounterHiRes() - t0); msAvg = msAvg <= 0.0f ? ms : msAvg + (ms - msAvg) * 0.05f; }
    g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality);
    g.drawImageTransformed (frame, juce::AffineTransform::scale (1.0f / physNow));
}

void TestudoStage::render (float phys)
{
    const bool calm = ! sk::motion::on();
    const float sh = calm ? 0.0f : shake * shake * 4.0f * phys, now = (float) time;
    shift = { juce::roundToInt (std::sin (now * 90.0f) * sh), juce::roundToInt (std::cos (now * 110.0f) * sh) };
    {   // start from the still picture
        const auto& src = shift.isOrigin() ? backdrop : plain;
        const juce::Image::BitmapData a (src, juce::Image::BitmapData::readOnly); juce::Image::BitmapData b (frame, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < b.height; ++y) std::memcpy (b.getLinePointer (y), a.getLinePointer (y), (size_t) (b.width * b.pixelStride));
    }
    juce::Graphics g (frame);
    g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
    if (! shift.isOrigin()) put (g, "base");
    const auto world = juce::AffineTransform::translation ((float) -kArea.getX(), (float) -kArea.getY()).scaled (phys).translated ((float) shift.x, (float) shift.y);
    auto draw2 = [&] (auto&& fn) { juce::Graphics::ScopedSaveState s (g); g.addTransform (world); fn(); };
    const auto& P = sk::rite::screenPal(); const int sel = ed.chosen(); const auto rf = roofName(); auto two = [] (int n) { return (n < 10 ? "0" : "") + std::to_string (n); };

    // the hall behind the shields: its coals glow with the shield in front of them, and the walls with what is left in the yard
    draw2 ([&]
    {
        ed.drawRunes (g, kArea.toFloat());
        const float lit = juce::jlimit (0.0f, 1.0f, wet * 2.2f) * roof;
        if (lit > 0.02f) { juce::Graphics::ScopedSaveState s (g); const float x = sx (0.0f, 1.4f), y = sy (0.0f, 1.4f, 2.5f); g.addTransform (juce::AffineTransform::scale (1.0f, 0.34f, x, y).rotated (-0.115f, x, y)); glow (g, { x, y }, 165.0f, juce::Colour (0xffff8232), lit * 0.42f); }
        for (const auto& c : coals)
        {
            const juce::Point<float> q { sx (c.x, c.y), sy (c.x, c.y, art::kDeck + 0.36f) }; g.setColour (juce::Colour (0xff2b2333)); g.fillEllipse (q.x - c.size * 1.3f, q.y - c.size * 0.85f, c.size * 2.6f, c.size * 1.7f);
            if (c.v > 0.02f)
            {
                glow (g, q, 7.0f + 11.0f * c.v, juce::Colour (0xffff7832), c.v * 0.8f);
                g.setColour (juce::Colour::fromFloatRGBA (1.0f, 0.51f + 0.43f * c.v, 0.27f + 0.47f * c.v * c.v, 0.25f + 0.75f * c.v)); g.fillEllipse (q.x - c.size * 1.15f, q.y - c.size * 0.8f, c.size * 2.3f, c.size * 1.6f);
            }
        }
    });
    put (g, "prop_" + two (juce::jmin (roofFrame(), 10))); put (g, "rack");
    for (int i = kShields - 1; i >= 0; --i)
    {   // a struck shield gives way and swings back
        const auto& c = art::kPlace[i]; const int w = wallOf (i); const float r = rec[(size_t) i], a = calm ? 0.0f : r * (isPlate (w) ? std::cos (now * 45.0f) * 0.055f : 0.09f * std::abs (std::cos (now * 60.0f)));
        const float dx = (-c.nx * a * kCos + c.ny * a * kSin) * kU, dy = ((c.nx * kSin + c.ny * kCos) * 0.5f + c.nz * kC30) * a * kU;
        put (g, "sh" + std::to_string (w) + "_" + std::to_string (i), dx, dy);
        draw2 ([&]
        {
            const juce::Point<float> m { sx (c.x, c.y) + dx, sy (c.x, c.y, c.z) + dy }; const float e = juce::jlimit (0.0f, 0.6f, env[(size_t) i] * 0.9f);
            if (e > 0.02f) glow (g, m, c.r * kU * 1.05f, w == shell ? juce::Colour (0xffb4dc5a) : juce::Colour (0xffffb45a), e * 0.55f);
            if (i == sel) { const auto b = partBounds ("sh1_" + std::to_string (i)); juce::Path p; p.addCentredArc (m.x, m.y, b.getWidth() * 0.5f + 2.6f, b.getHeight() * 0.5f + 2.6f, 0.0f, -0.38f * kPiF, 0.38f * kPiF, true); g.setColour (P.accent2.withAlpha (ed.one() ? 0.95f : 0.5f)); g.strokePath (p, juce::PathStrokeType (ed.one() ? 2.0f : 1.4f)); }
        });
    }
    draw2 ([&] { for (const auto& r : ripples) { const auto& c = art::kPlace[r.i]; const float q = (1.0f - r.life) * c.r * kU * 0.95f; g.setColour (juce::Colour (0xfffff0d2).withAlpha (juce::jlimit (0.0f, 1.0f, r.life * 0.55f * r.v))); g.drawEllipse (sx (c.x, c.y) - q * 0.9f, sy (c.x, c.y, c.z) - q, 1.8f * q, 2.0f * q, 1.4f); } });
    put (g, rf); put (g, "hinge");
    for (int i = kShields - 1; i >= 0; --i)
    {
        const int by = juce::jlimit (0, kNumWith - 1, juce::roundToInt (param (at (i, oWith)))); const std::string n = "arm" + std::to_string (by) + "_" + std::to_string (i) + "_";
        for (int j = 0; j < 3; ++j) { const auto d = beside (i, j); put (g, n + std::to_string (juce::jlimit (0, art::kArms - 1, juce::roundToInt (arms[(size_t) (i * 3 + j)].u * (float) (art::kArms - 1)))), d.x, d.y); }
    }
    draw2 ([&]
    {
        for (const auto& q : sparks)
        {
            const float x = sx (q.x, q.y), y = sy (q.x, q.y, q.z);
            if (! q.hot) { g.setColour (juce::Colour (0xfff0e4cd).withAlpha (juce::jlimit (0.0f, 1.0f, q.life * 0.7f))); g.fillEllipse (x - 1.6f, y - 1.6f, 3.2f, 3.2f); }
            else { g.setColour (juce::Colour::fromFloatRGBA (1.0f, juce::jlimit (0.0f, 1.0f, 0.24f + 0.74f * q.life), 0.43f, juce::jlimit (0.0f, 1.0f, q.life))); g.drawLine (x, y, x - q.vx * 1.7f, y + q.vz * 1.7f, 1.4f); }
        }
    });
    if (tagT > 0.0f)
        draw2 ([&]
        {
            const auto f = sk::rite::cinzel (12.0f), fv = sk::rite::mono (11.0f, 0.0f); const auto nm = tagName.toUpperCase();
            const float wn = f.getStringWidthFloat (nm), wv = tagValue.isEmpty() ? 0.0f : fv.getStringWidthFloat (tagValue) + 8.0f, w = wn + wv + 18.0f;
            const juce::Rectangle<float> r (juce::jlimit ((float) kArea.getX() + 4.0f, (float) kArea.getRight() - w - 4.0f, tagAt.x - w * 0.5f), juce::jlimit ((float) kArea.getY() + 4.0f, (float) kArea.getBottom() - 30.0f, tagAt.y - 40.0f), w, 22.0f);
            const float al = juce::jmin (1.0f, tagT * 5.0f); g.setColour (P.bg.withAlpha (0.95f * al)); g.fillRoundedRectangle (r, 3.0f); g.setColour (P.accent.withAlpha (al)); g.drawRoundedRectangle (r, 3.0f, 1.2f);
            g.setColour (P.ink.withAlpha (al)); g.setFont (f); g.drawText (nm, r.withTrimmedLeft (9.0f), juce::Justification::centredLeft, false); g.setColour (P.accent.withAlpha (al)); g.setFont (fv); g.drawText (tagValue, r.withTrimmedRight (9.0f), juce::Justification::centredRight, false);
        });
}

//------------------------------------------------------------------------------ hands
TestudoStage::Hit TestudoStage::hitAt (juce::Point<float> p) const
{
    for (int i = 0; i < kShields; ++i)
    {
        const auto b = partBounds ("sh1_" + std::to_string (i)); const float d = std::hypot ((p.x - b.getCentreX()) / b.getWidth(), (p.y - b.getCentreY()) / b.getHeight()) * 2.0f;
        if (d < 1.04f) return { shield, i, juce::jlimit (0.35f, 1.0f, 1.02f - 0.6f * d) };
    }
    for (int i = 0; i < kShields; ++i) for (int j = 0; j < 3; ++j) { const auto d = beside (i, j); if (partBounds ("arm0_" + std::to_string (i) + "_" + std::to_string (art::kArms - 1), d.x, d.y).expanded (3.5f).contains (p)) return { hand, i }; }
    {   // the roof lies across its picture from the lower left to the upper right
        const auto b = partBounds (roofName()); const float t = (p.x - b.getX()) / b.getWidth(), u = 2.0f * t - 1.0f, slope = (b.getBottom() - 35.0f) + (b.getY() + 54.0f - b.getBottom() + 35.0f) * t, mid = b.getCentreY() + (slope - b.getCentreY()) * 0.45f;
        if (std::abs (u) < 0.98f && std::abs (p.y - mid) < b.getHeight() * 0.40f * std::sqrt (1.0f - u * u * 0.75f)) return { roofPart, 0 };
    }
    return {};
}

bool TestudoStage::hitTest (int x, int y) { return held.kind != nothing || hitAt (juce::Point<int> (x, y).toFloat() + kArea.getPosition().toFloat()).kind != nothing; }

void TestudoStage::say (Hit h, juce::Point<float> p)
{
    switch (h.kind)
    {
        case shield:   tagName = "Shield " + juce::String (h.index + 1); tagValue = kWallNames[wallOf (h.index)]; break;
        case hand:     tagName = "Hands"; tagValue = juce::String (handsOf (h.index)); break;
        case roofPart: tagName = "Roof"; tagValue = roof < 0.1f ? "shut" : "pull it down"; break;
        default:       return;
    }
    tagAt = p; tagT = 1.3f;
}

void TestudoStage::stageDown (juce::Point<float> lp, const juce::MouseEvent& e)
{
    const auto p = lp + kArea.getPosition().toFloat(); held = hitAt (p); from = last = p; moved = 0.0f;
    if (e.mods.isPopupMenu() && held.kind != nothing)
    {
        if (held.kind == hand) { ed.choose (held.index); ed.turn (oHands, 1.0f - param (at (held.index, oHands))); } else if (held.kind == roofPart) resetParam (pShut); else resetParam (at (held.index, oTune));
        say (held, p); held = {}; return;
    }
    switch (held.kind)
    {
        case shield:   ed.choose (held.index); typed.postEvent (Dsp::evPress, (float) held.index, held.v, 0.0f); break;
        case hand:     ed.choose (held.index); handFrom = 0.0f; break;
        case roofPart: roofFrom = roof; break;
        default: break;
    }
    say (held, p);
}

void TestudoStage::stageDrag (juce::Point<float> lp, const juce::MouseEvent&)
{
    const auto p = lp + kArea.getPosition().toFloat(), d = p - last; last = p; moved += std::abs (d.x) + std::abs (d.y);
    switch (held.kind)
    {
        case shield: { const auto h = hitAt (p); if (h.kind == shield && h.index != held.index) { held = h; ed.choose (h.index); typed.postEvent (Dsp::evRelease); typed.postEvent (Dsp::evPress, (float) h.index, h.v, 0.0f); } break; }
        case hand:
            if (moved > 4.0f) { handFrom += (d.x - d.y) / 12.0f; const int by = (int) handFrom; if (by != 0) { handFrom -= (float) by; ed.turn (oHands, (float) by); } }
            break;
        case roofPart: if (moved > 4.0f) typed.postEvent (Dsp::evHold, juce::jlimit (0.0f, 1.0f, roofFrom - (p.y - from.y) / 61.0f)); break;
        default: break;
    }
    say (held, p);
}

void TestudoStage::stageUp (juce::Point<float>, const juce::MouseEvent&)
{
    const auto was = held; held = {};
    if (was.kind == shield) typed.postEvent (Dsp::evRelease);
    if (was.kind == hand) strike (was.index);
    if (was.kind == roofPart) typed.postEvent (moved > 4.0f ? Dsp::evLetGo : Dsp::evDrop);
}

void TestudoStage::stageMove (juce::Point<float> lp)
{
    const auto p = lp + kArea.getPosition().toFloat(); const auto h = hitAt (p);
    setMouseCursor (h.kind == roofPart || h.kind == hand ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::PointingHandCursor);
    if (! (h == hover)) { hover = h; if (h.kind != shield) say (h, p); }
}

void TestudoStage::stageWheel (juce::Point<float> lp, const juce::MouseWheelDetails& w)
{
    const auto p = lp + kArea.getPosition().toFloat(); const auto h = hitAt (p); const float d = w.isReversed ? -w.deltaY : w.deltaY; if (std::abs (d) < 0.001f || held.kind != nothing || h.kind == nothing) return;
    const auto now = juce::Time::getMillisecondCounter(); if (now - lastWheel < 90) return; lastWheel = now; const float by = d > 0.0f ? 1.0f : -1.0f;
    if (h.kind == roofPart) { typed.setParamFromUi (pShut, juce::jlimit (0.0f, 100.0f, param (pShut) - 4.0f * by)); tagName = "Shut"; const double t = shutSec (param (pShut) * 0.01); tagValue = t > 0.0 ? juce::String (juce::roundToInt (t * 1000.0)) + " ms" : juce::String ("never"); tagAt = p; tagT = 1.3f; return; }
    ed.choose (h.index); ed.turn (h.kind == hand ? (int) oHands : (int) oTune, by); say (h, p);
    if (h.kind == shield) { tagName = "Tune"; tagValue = skc::formatValue (proc.info (at (h.index, oTune)), param (at (h.index, oTune))); }
}

//==============================================================================
void TestudoEditor::Runes::timerCallback()
{
    // (only the runes are drawn again, and only while there is sound)
    const float lv = juce::jmin (1.0f, std::sqrt (proc.envAgo (0.0f, true)) * 1.7f), was = level;
    level += (lv - level) * (lv > level ? 0.6f : 0.12f); if (level < 0.004f) level = 0.0f;
    if (level > 0.0f || was > 0.0f)
        for (int i = 0; i < 24; ++i) { const float a = kTwoPi * ((float) i + 0.5f) / 24.0f; const auto c = sk::rite::onCircle ({ 280.0f, 269.6f }, 237.4f, a); repaint (juce::Rectangle<float> (26.0f, 26.0f).withCentre (c).toNearestInt()); }
}

void TestudoEditor::drawRunes (juce::Graphics& g, juce::Rectangle<float> area) const
{
    const auto& P = sk::rite::pal(); const float level = runes.level, lead = level * 24.0f;
    for (int i = 0; i < 24; ++i)
    {
        const float a = kTwoPi * ((float) i + 0.5f) / 24.0f; const auto c = sk::rite::onCircle ({ 280.0f, 269.6f }, 237.4f, a);
        if (c.y < 60.0f || c.y > 484.0f || ! area.intersects (juce::Rectangle<float> (26.0f, 26.0f).withCentre (c))) continue;      // (behind the title or the buttons)
        bool covered = false;
        for (const auto& k : nodes) { const auto d = k->getBounds().toFloat(); if (c.getDistanceFrom ({ d.getCentreX(), d.getY() + 33.0f }) < 42.0f || d.withTrimmedTop (60.0f).contains (c)) covered = true; }
        if (covered) continue;
        const float on = juce::jlimit (0.0f, 1.0f, lead - (float) i + 0.5f), head = level > 0.02f ? juce::jlimit (0.0f, 1.0f, 1.0f - std::abs (lead - 0.5f - (float) i) * 0.7f) : 0.0f;
        if (head > 0.2f) glow (g, c, 13.0f, P.glow, 0.28f * head);
        g.setColour ((on > 0.3f ? P.accent2 : P.accent).withAlpha (juce::jlimit (0.0f, 1.0f, 0.34f + 0.4f * on + 0.26f * head)));
       #ifdef SK_GRIMOIRE
        if (i % 3 == 1) sk::gm::hollowDiamond (g, c, 4.6f + 1.4f * head, sk::gm::gold (0.45f + 0.45f * on), juce::Colours::transparentBlack);
        else sk::gm::diamond (g, c, 2.6f + 1.4f * head, (on > 0.3f ? P.accent : sk::gm::gold()).withAlpha (juce::jlimit (0.0f, 1.0f, 0.45f + 0.4f * on + 0.15f * head)));
        juce::ignoreUnused (a);
       #else
        sk::rite::drawRuneGlyph (g, c, 5.0f + 1.4f * head, i, a);
       #endif
    }
}

//==============================================================================
TestudoEditor::TestudoEditor (TestudoProcessor& p)
    : Editor (p, { "Testudo", kAbout, drawMark, 560, kHeight, {}, {}, false, 0, "a legion clapping its shields", true, kStripY }), typed (p), runes (p, *this), stage (p, *this), strip (p, p.engineForUi().pattern())
{
    setStage (stage);
    addAndMakeVisible (runes); runes.toBack(); sel = presetShield (juce::jmax (0, p.getPresetIndex())); single = option ("oneShield", 0) != 0;

    // ten dials round the machine, where the rites have theirs. The five on the left are there once for each shield; the chosen one's are shown
    auto place = [this] (int i, const char* label, float cx, float cy) { auto* d = node (i, label, 0.0f); d->setBounds (juce::roundToInt (cx) - 42, juce::roundToInt (cy) - 33, 84, 84); return d; };
    for (int s = 0; s < kShields; ++s)
    {
        auto& d = dials[(size_t) s]; d[oHands] = place (at (s, oHands), "Hands", 73, 104); d[oSpread] = place (at (s, oSpread), "Spread", 52, 183); d[oTune] = place (at (s, oTune), "Tune", 43, 263); d[oBend] = place (at (s, oBend), "Bend", 43, 343); d[oRing] = place (at (s, oRing), "Ring", 50, 423);
        d[oSpread]->valueFn = [this, s] (double v) { if (get (s, oHands) < 2) return juce::String ("One"); const auto q = spreadOf (v * 0.01); return msText (q.ms) + (q.crowd ? " ms" : " each"); };
        d[oBend]->labelFn = [this, s] { return juce::String (isPlate (get (s, oWall)) ? "Wash" : "Bend"); };
        for (int w = oHands; w < kNumOne; ++w) { d[(size_t) w]->onDragStart = [this, s, w] { follow (s, w, 0); }; d[(size_t) w]->onValueChange = [this, s, w] { follow (s, w, 1); }; d[(size_t) w]->onDragEnd = [this, s, w] { follow (s, w, 2); }; }
        claimMain (at (s, oWall)); claimMain (at (s, oWith));
    }
    auto* spot = place (pSpot, "Spot", 487, 104); auto* smooth = place (pSmooth, "Smooth", 508, 183); auto* drive = place (pDrive, "Drive", 517, 263); auto* yard = place (pYard, "Yard", 517, 343); auto* shut = place (pShut, "Shut", 510, 423);
    onPage = { spot, smooth, drive, yard, shut, place (pYardTime, "Yard length", 487, 104), place (pWidth, "Width", 508, 183), place (pVelocity, "Velocity", 517, 263) };
    spot->valueFn = [] (double v) { return v < 10.0 ? juce::String ("Middle") : v > 92.0 ? juce::String ("Edge") : juce::String (juce::roundToInt (v)) + " %"; };
    shut->valueFn = [] (double v) { const double t = shutSec (v * 0.01); return t <= 0.0 ? juce::String ("Never") : t < 1.0 ? juce::String (juce::roundToInt (t * 1000.0)) + " ms" : juce::String (t, 1) + " s"; };

    auto names = [] (const char* const* n, int count) { juce::StringArray a; for (int i = 0; i < count; ++i) a.add (n[i]); return a; };
    auto own = [this] (std::unique_ptr<sk::rite::Pick>& q, int what, const char* title, juce::StringArray list)
    {
        q = std::make_unique<sk::rite::Pick> (typed, title, list, [this, what] { return get (sel, what); }, [this, what] (int v) { pick (what, v); }); q->setTooltip (tst::help (what)); addAndMakeVisible (*q);
        q->show = [this, what, list] (int v) { return single || same (what) ? list[v] : juce::String ("Mixed"); };
    };
    own (wall, oWall, "Wall", names (kWallNames, kNumWalls)); own (with, oWith, "With", names (kWithNames, kNumWith));
    knobs = std::make_unique<sk::rite::Pick> (typed, "Knobs", juce::StringArray { "All five", "Shield 1", "Shield 2", "Shield 3", "Shield 4", "Shield 5" }, [this] { return single ? sel + 1 : 0; },
                                              [this] (int i) { single = i > 0; setOption ("oneShield", single ? 1 : 0); if (i > 0) { choose (i - 1); stage.strike (i - 1); } relabel(); });
    knobs->setTooltip ("What the dials on the left, Wall and With work: all five shields, or only one."); knobs->lit = true; addAndMakeVisible (*knobs);
    swell = std::make_unique<sk::rite::Pick> (typed, pSwell, "Swell"); swell->setTooltip (tst::help (pSwell)); swell->lit = true; swell->onPick = [this] { relabel(); hearSwell(); }; addAndMakeVisible (*swell);
    over = std::make_unique<sk::rite::Bar> (typed, pSwellTime, "Time"); over->setTooltip (tst::help (pSwellTime)); over->onRelease = [this] { hearSwell(); }; addAndMakeVisible (*over);
    speed = std::make_unique<sk::rite::Bar> (typed, pSwellSpeed, "Speed"); speed->setTooltip (tst::help (pSwellSpeed)); speed->onRelease = [this] { hearSwell(); }; addAndMakeVisible (*speed);
    for (int i : { pSwell, pSwellTime, pSwellSpeed }) claimMain (i);
    wallPictures = std::make_unique<sk::rite::Sources> ("What the shield is", wallSources(), drawWall, [this] { return get (sel, oWall); }, [this] (int i) { wall->choose (i); });
    withPictures = std::make_unique<sk::rite::Sources> ("What strikes it", withSources(), drawWith, [this] { return get (sel, oWith); }, [this] (int i) { with->choose (i); });
    wall->opener = [this] { withPictures->setVisible (false); wallPictures->toggle (*this, { 18, 56, W - 36, stageRect.getBottom() - 56 }); }; wall->picture = drawWall;
    with->opener = [this] { wallPictures->setVisible (false); withPictures->toggle (*this, { 18, 56, W - 36, stageRect.getBottom() - 56 }); }; with->picture = drawWith;
    addAndMakeVisible (tabs);
    cast = button ("Cast lots", [this] { castLots(); });
    cast->setTooltip ("A new wall: the shields, the hands and the knobs, drawn by lot and kept musical. The pattern stays. Undo brings the last one back.");

    takesB = settingButton ("", [this] { const int n = option ("renderTakes", 8); sk::rite::openList (*takesB, { "1 take", "4 takes", "8 takes", "16 takes" }, n == 1 ? 0 : n == 4 ? 1 : n == 8 ? 2 : 3, [this] (int i) { static const int k[4] = { 1, 4, 8, 16 }; setOption ("renderTakes", k[i & 3]); }); });
    formatB = settingButton ("", [this] { sk::rite::openList (*formatB, { "The track's own", "Stereo", "5.1", "7.1" }, option ("renderFormat", 0), [this] (int i) { setOption ("renderFormat", i); }); });
    takesB->setTooltip ("How many takes the chip renders: 1, 4, 8 or 16."); formatB->setTooltip ("What the takes are rendered in: the track's own format, stereo, 5.1 or 7.1.");
    for (int i : { pTakes, pVary, pVolume }) setting (i);
    setting (p.lfeParam(), "LFE send"); outputSettings();
    settingsPage();
    for (int i = 0; i < kNumDials; ++i) { setting (pRandom + i); for (const auto& k : nodes) for (int s = 0; s < kShields; ++s) if (k->param() == (i < 5 ? at (s, kDials[i]) : kDials[i])) k->scatter = pRandom + i; }
    listChoices();

    addAndMakeVisible (strip); strip.markName = "Roof"; strip.voiceName = "Shield"; strip.midiMark = 41; strip.pen = sel; strip.onPen = [this] (int i) { choose (i); stage.strike (i); };
    strip.ownPattern = [this] { showOff (typed.engineForUi().pattern(), juce::jlimit (0, kNumPresets - 1, typed.getPresetIndex())); };
    for (int i = 0; i < kNumPresets; ++i) strip.patternNames.add (presets()[(size_t) i].name);
    strip.patternOf = [this] (int i) { showOff (typed.engineForUi().pattern(), i); };
    strip.drawMark = [] (juce::Graphics& g, juce::Rectangle<float> r, bool, float a)
    {   // the roof, in the corner of the step
        const juce::Point<float> c { r.getRight() - 6.5f, r.getY() + 6.0f }; juce::Path p; p.addCentredArc (c.x, c.y, 5.0f, 5.0f, 0.0f, -0.5f * kPiF, 0.5f * kPiF, true); p.closeSubPath();
        g.setColour (juce::Colour (0xffa9c06c).withAlpha (a)); g.fillPath (p); g.setColour (sk::rite::screenPal().bg.withAlpha (a)); g.strokePath (p, juce::PathStrokeType (1.0f));
    };

    door.open (p, *this, { 18, 56, W - 36, 514 }, typed.engineForUi().pattern(), strip);
    addAndMakeVisible (chip);
    chip.files = [o = out] { std::lock_guard<std::mutex> g (o->m); return o->files; };
    chip.busy = [this] { return renderer.busy(); };
    chip.onDragged = [o = out] (const std::vector<juce::File>& f) { std::lock_guard<std::mutex> g (o->m); for (auto& q : f) o->kept.addIfNotAlreadyThere (q.getFullPathName()); };
    chip.onClick = [this] { renderTakes(); };
    chip.setTooltip ("Click to render takes of the shield you struck last (how many and in what format is under the gear). Then drag this into your project. Right-click to save copies or open the folder.");
    relabel(); showPage (0); resized();
   #ifdef SK_GRIMOIRE
    cast->gmFramed = true; chip.gmPrimary = true;
    enableLightMode ([this] { testudoPalette(); stage.relight(); });
   #endif
}

TestudoEditor::~TestudoEditor()
{
    renderer.stop();
    std::lock_guard<std::mutex> g (out->m);
    for (auto& f : out->written) if (! out->kept.contains (f)) juce::File (f).deleteFile();
}

void TestudoEditor::resized()
{
    stageR = stageRect;                                       // (the machine, the panels and the buttons stay where a Rite has them)
    Editor::resized();
    strip.setBounds (18, kStripY, W - 36, sk::steps::Strip::kHeight);
    stage.setBounds (TestudoStage::kArea); runes.setBounds (getLocalBounds());
    if (cast != nullptr && speed != nullptr)
    {
        tabs.setBounds (18, stageRect.getBottom() + 8, W - 36, 31); const int y1 = stageRect.getBottom() + 46, y2 = y1 + 41; auto at = [y1] (int i) { return juce::Rectangle<int> (18 + i * 133, y1, 125, 36); }; auto third = [y2] (int i) { return juce::Rectangle<int> (18 + (i * 532) / 3, y2, 169, 28); };
        wall->setBounds (at (0)); with->setBounds (at (1)); knobs->setBounds (at (2)); cast->setBounds (at (3)); swell->setBounds (third (0)); over->setBounds (third (1)); speed->setBounds (third (2));
    }
    chip.setBounds (W - 18 - 186, H - 76, 186, 28); door.setBounds (W - 18 - 186 - 92, H - 76, 86, 28);
}

void TestudoEditor::paint (juce::Graphics& g)
{
    Editor::paint (g);
   #ifdef SK_GRIMOIRE
    return;   // (the rings: SkRite.h groundArt)
   #endif
    // the ritual ring, wide enough to stand round the wall; it passes behind the title and the buttons
    juce::Graphics::ScopedSaveState s (g); g.reduceClipRegion (6, 54, W - 12, 440);
    const auto& P = sk::rite::pal(); const juce::Point<float> c (280.0f, 269.6f);
    glow (g, c, 240.0f, P.glow, 0.05f);
    g.setColour (P.line.withAlpha (0.8f)); g.drawEllipse (c.x - 228.7f, c.y - 228.7f, 457.4f, 457.4f, 1.0f);
    g.setColour (P.line.withAlpha (0.55f)); g.drawEllipse (c.x - 246.0f, c.y - 246.0f, 492.0f, 492.0f, 1.0f);
    sk::rite::tickRing (g, c, 235.7f, 72, 3.4f, P.line.withAlpha (0.7f), 0.0f, 6, 1.0f);
}

//------------------------------------------------------------------------------ one shield or all five
void TestudoEditor::showPage (int to)
{
    page = juce::jlimit (0, 1, to); for (size_t i = 0; i < onPage.size(); ++i) if (onPage[i] != nullptr) onPage[i]->setVisible ((i < 5) == (page == 0));
    tabs.repaint(); relabel();
}

void TestudoEditor::Tabs::paint (juce::Graphics& g)
{
   #ifdef SK_GRIMOIRE
    {
        const int under = isMouseOver() ? at (getMouseXYRelative()) : -1;
        for (int i = 0; i < 7; ++i)
        {
            const auto r = place (i).toFloat().reduced (1.0f);
            if (i >= 5) { sk::gm::tab (g, r, i == 5 ? "Sound" : "Detail", ed.page == i - 5, under == i); continue; }
            const int made = ed.get (i, oWall);
            sk::gm::tab (g, r, juce::String (i + 1), ed.sel == i, under == i, {}, sk::rite::pal().accent,
                         [made] (juce::Graphics& to, juce::Rectangle<float> area, juce::Colour ink, juce::Colour second) { drawWall (to, made, area, ink, second); });
        }
        return;
    }
   #endif
    const auto& P = sk::rite::pal(); const int over = isMouseOver() ? at (getMouseXYRelative()) : -1;
    for (int i = 0; i < 7; ++i)
    {
        const bool shieldTab = i < 5, on = shieldTab ? ed.sel == i : ed.page == i - 5; const auto r = place (i).toFloat().reduced (1.0f);
        g.setColour (on ? P.accent.withAlpha (0.18f) : P.bg.withAlpha (0.9f)); g.fillRoundedRectangle (r, 4.0f); g.setColour (on || over == i ? P.accent : P.line); g.drawRoundedRectangle (r, 4.0f, on ? 1.7f : 1.1f);
        g.setColour (on || over == i ? P.ink : P.dim);
        if (! shieldTab) { g.setFont (sk::rite::cinzel (10.0f).withExtraKerningFactor (0.08f)); g.drawFittedText (i == 5 ? "SOUND" : "DETAIL", r.toNearestInt(), juce::Justification::centred, 1, 0.8f); continue; }
        drawWall (g, ed.get (i, oWall), r.withWidth (r.getHeight()).reduced (3.0f).translated (7.0f, 0.0f), on || over == i ? P.ink : P.dim, on ? P.accent : P.accent.withAlpha (0.6f));
        g.setColour (on || over == i ? P.ink : P.dim); g.setFont (sk::rite::cinzel (14.0f)); g.drawText (juce::String (i + 1), r.withTrimmedLeft (r.getWidth() - 30.0f), juce::Justification::centred, false);
    }
}
void TestudoEditor::Tabs::mouseUp (const juce::MouseEvent& e)
{
    const int i = at (e.getPosition()); if (i < 0) return;
    if (i >= 5) { ed.showPage (i - 5); return; }
    ed.choose (i); ed.stage.strike (i); repaint();
}
juce::String TestudoEditor::Tabs::getTooltip()
{
    const int i = at (getMouseXYRelative());
    if (i < 0) return {};
    if (i < 5) return "Shield " + juce::String (i + 1) + ", " + kWallNames[juce::jlimit (0, kNumWalls - 1, ed.get (i, oWall))] + ". The dials on the left and the next step belong to it.";
    return i == 5 ? juce::String ("The main dials on the right.") : juce::String ("The finer dials on the right: the yard's length, the width and the velocity.");
}

void TestudoEditor::choose (int i) { i = juce::jlimit (0, kShields - 1, i); if (i == sel) return; sel = i; strip.pen = i; strip.repaint(); relabel(); }

void TestudoEditor::turn (int what, float by, bool)
{
    const auto& q = kParams[what]; for (int i = 0; i < kShields; ++i) if (! single || i == sel) setOne (i, what, juce::jlimit (q.lo, q.hi, typed.getParam (at (i, what)) + by));
    relabel();
}

// phase 0 the drag begins, 1 the dial moves, 2 the drag ends. The others move by the same amount, so shields that differ go on differing
void TestudoEditor::follow (int s, int what, int phase)
{
    auto param = [this, what] (int i) { return typed.state->getParameter (kParams[at (i, what)].id); };
    if (phase == 0)
    {
        if (single || s != sel || following) return;
        following = true; for (int i = 0; i < kShields; ++i) { start[(size_t) i] = typed.getParam (at (i, what)); if (i != s) if (auto* q = param (i)) q->beginChangeGesture(); }
    }
    else if (following && s == sel)
    {
        if (phase == 1) { const auto& k = kParams[at (s, what)]; const float by = (float) dials[(size_t) s][(size_t) what]->getValue() - start[(size_t) s]; for (int i = 0; i < kShields; ++i) if (i != s) if (auto* q = param (i)) q->setValueNotifyingHost (q->convertTo0to1 (juce::jlimit (k.lo, k.hi, start[(size_t) i] + by))); }
        else { following = false; for (int i = 0; i < kShields; ++i) if (i != s) if (auto* q = param (i)) q->endChangeGesture(); }
    }
}

void TestudoEditor::hearSwell() { typed.postEvent (typed.getParam (pSwell) > 0.5f ? Dsp::evSwell : Dsp::evStrike, (float) sel, 1.0f, 0.0f); }

void TestudoEditor::pick (int what, int v)
{
    for (int i = 0; i < kShields; ++i)
    {
        if (single && i != sel) continue;
        setOne (i, what, (float) v);
        if (what == oWall)
        {   // palms want hands, and most other shields want a stick
            if (v == palms) { setOne (i, oWith, (float) palm); if (get (i, oHands) < 2) setOne (i, oHands, 5.0f); }
            else if (get (i, oWith) == palm && v != shell) setOne (i, oWith, (float) stick);
        }
    }
    relabel(); stage.strike (sel);
}

void TestudoEditor::relabel()
{
    for (auto* q : { wall.get(), with.get(), knobs.get(), swell.get() }) if (q != nullptr) q->poll();
    { int h = sel; for (int i = 0; i < kShields; ++i) h = h * 7 + get (i, oWall); if (h != painted) { painted = h; tabs.repaint(); } }
    if (auto* d = onPage[5])
    {
        const bool off = typed.getParam (pYard) < 0.5f && typed.getParam (pRandom + 8) <= 0.0f; d->setAlpha (off ? 0.4f : 1.0f);
        const juce::String t = juce::String (tst::help (pYardTime)) + (off ? " Does nothing while Yard is at 0." : ""); if (d->getTooltip() != t) d->setTooltip (t);
    }
    if (wall != nullptr) { const bool m = ! single && (! same (oWall) || ! same (oWith)); if (m || mixed) { wall->repaint(); with->repaint(); } mixed = m; }      // (the other shields can change under the same name)
    for (auto* q : { over.get(), speed.get() }) if (q != nullptr) { q->poll(); const bool on = typed.getParam (pSwell) > 0.5f; if (q->isEnabled() != on) { q->setEnabled (on); q->repaint(); } }
    for (int s = 0; s < kShields; ++s)
        for (int w = oHands; w < kNumOne; ++w)
            if (auto* d = dials[(size_t) s][(size_t) w]) { if (d->isVisible() != (s == sel)) d->setVisible (s == sel); const float a = (w == oSpread && get (s, oHands) < 2) || (w == oBend && get (s, oWall) == palms) ? 0.4f : 1.0f; if (! juce::exactlyEqual (d->getAlpha(), a)) d->setAlpha (a); }
    static const char* const f[4] = { "Track", "Stereo", "5.1", "7.1" }; const int n = option ("renderTakes", 8);
    if (takesB != nullptr)  takesB->setButtonText ("Takes: " + juce::String (n));
    if (formatB != nullptr) formatB->setButtonText ("Files: " + juce::String (f[juce::jlimit (0, 3, option ("renderFormat", 0))]));
    bool have = false; { std::lock_guard<std::mutex> g (out->m); have = ! out->files.empty(); }
    const bool again = have && renderedHash == soundHash();
    chip.busyText = "Rendering"; chip.readyText = ! have ? "Render " + juce::String (n) + (n == 1 ? " take" : " takes") : again ? "Drag the takes" : "Render again";
}

void TestudoEditor::castLots()
{
    sk::roll::Rng r ((std::uint64_t) juce::Random::getSystemRandom().nextInt64()); sk::roll::Lots v; tst::lots (r, v);
    for (const auto& q : v) typed.setParamFromUi (q.first, q.second);
    relabel(); stage.strike (sel);
}

juce::uint64 TestudoEditor::soundHash() const
{
    juce::uint64 h = 1469598103934665603ull; auto mix = [&h] (float v) { juce::uint32 b; std::memcpy (&b, &v, 4); h = (h ^ b) * 1099511628211ull; };
    for (int i = 0; i < kNumParams; ++i) mix (typed.getParam (i));
    mix ((float) option ("renderTakes", 8)); mix ((float) option ("renderFormat", 0)); mix ((float) sel); return h;
}

void TestudoEditor::renderTakes()
{
    render::Job j; j.params.resize ((size_t) kNumParams); for (int i = 0; i < kNumParams; ++i) j.params[(size_t) i] = typed.getParam (i);
    const int f = option ("renderFormat", 0), mode = typed.getOutputMode();
    j.format = f == 0 ? (mode == 3 ? 2 : mode == 2 ? 1 : 0) : f - 1; j.takes = juce::jlimit (1, 16, option ("renderTakes", 8)); j.shield = sel;
    j.sr = typed.engineSampleRate() > 1000.0 ? typed.engineSampleRate() : 48000.0; j.bpm = typed.hostBpm.load(); j.lfe = typed.getParam (typed.lfeParam()) * 0.01; j.seed = typed.currentSeed();
    renderedHash = soundHash();
    const auto folder = sk::render::renderFolder ("Testudo"); const int idx = typed.getPresetIndex();
    const auto base = juce::File::createLegalFileName ("Testudo - " + (juce::isPositiveAndBelow (idx, typed.numPresets()) ? typed.presetName (idx) : juce::String ("Custom")) + " " + "Shield " + juce::String (sel + 1) + " " + kWallNames[juce::jlimit (0, kNumWalls - 1, get (sel, oWall))] + " - " + juce::Time::getCurrentTime().formatted ("%H%M%S") + "-" + juce::String (++renderNo));
    renderer.request ([j, folder, base, o = out] (juce::File& first, const std::atomic<bool>& cancel)
    {
        std::vector<juce::File> files; auto undo = [&files] { for (auto& w : files) w.deleteFile(); return false; };
        folder.createDirectory();
        for (int k = 0; k < j.takes; ++k)
        {
            const auto a = render::take (j, k, &cancel); if (a.empty() || cancel.load()) return undo();
            files.push_back (folder.getChildFile (base + (j.takes > 1 ? " - " + num (k + 1) : juce::String()) + ".wav"));
            const auto bytes = render::wavBytes (a, render::channelsOf (j.format), j.sr);
            if (! files.back().replaceWithData (bytes.data(), bytes.size())) return undo();
        }
        first = files[0];
        std::lock_guard<std::mutex> g (o->m);
        for (auto& w : files) o->written.add (w.getFullPathName());
        o->files = files;
        while (o->written.size() > juce::jmax (48, j.takes * 3)) { const auto old = o->written[0]; if (! o->kept.contains (old)) juce::File (old).deleteFile(); o->written.remove (0); }
        return true;
    });
    relabel();
}

void TestudoEditor::tick()
{
    for (const auto& k : nodes) k->pollScatter();
    // the settings and the about page stand in front of the machine
    { auto* over_ = getComponentAt (juce::Point<int> (280, 300)); const bool front = over_ != nullptr && over_ != this && over_ != &stage && ! stage.isParentOf (over_); if (stage.isVisible() == front) stage.setVisible (! front); }
    const int idx = typed.getPresetIndex();
    if (idx != presetSeen) { if (presetSeen != -2 && idx >= 0 && idx < kNumPresets) choose (presetShield (idx)); presetSeen = idx; }
    relabel(); chip.repaint();
}

void TestudoEditor::status (juce::String& s)
{
    s = stage.roofNow() < 0.1f ? "The roof is shut: strike a shield to open it" : single ? "The left dials turn shield " + juce::String (sel + 1) + " only" : juce::String ("Pull the roof down to choke the shields");
}

void TestudoEditor::footer (juce::String& left, juce::String& right)
{
    Editor::footer (left, right);
    left << "   .   Shield " << (sel + 1);
}
