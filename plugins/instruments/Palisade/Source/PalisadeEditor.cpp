#include "PalisadeEditor.h"
#include "PalisadeAssets.h"
#include <algorithm>
#include <cmath>

using namespace pal;
using sk::rite::glow;

namespace
{
    constexpr float kPiF = sk::rite::kPi, kTwoPi = sk::rite::kTwoPi;

    void palisadePalette()
    {
        auto& P = sk::rite::pal();
        P.bg = juce::Colour (0xff120d18);
        P.panel = juce::Colour (0xff231a33);
        P.line = juce::Colour (0xff3d3450);
        P.ink = juce::Colour (0xffefe6d4);
        P.dim = juce::Colour (0xffa297b8);
        P.accent = juce::Colour (0xff9cc65a);
        P.accent2 = juce::Colour (0xffe6f0c4);
        P.glow = juce::Colour (0xff9cc65a);
    }

    // the mark beside the title: three pointed stakes and a stone above them
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        const auto m = r.getCentre().translated (0.0f, 2.0f); g.setColour (c); juce::Path p;
        for (int i = -1; i < 2; ++i) { const float x = m.x + 7.0f * (float) i, t = m.y - 2.0f - (i == 1 ? 4.0f : i == 0 ? 1.0f : -1.0f); p.startNewSubPath (x - 2.4f, m.y + 9.0f); p.lineTo (x - 2.4f, t); p.lineTo (x, t - 4.0f); p.lineTo (x + 2.4f, t); p.lineTo (x + 2.4f, m.y + 9.0f); }
        p.startNewSubPath (m.x - 11.5f, m.y + 5.0f); p.lineTo (m.x + 11.5f, m.y + 5.0f); g.strokePath (p, juce::PathStrokeType (1.6f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
        g.setColour (sk::rite::pal().accent); g.fillEllipse (juce::Rectangle<float> (4.6f, 4.6f).withCentre (m.translated (-4.0f, -9.5f)));
    }

    const char* const kAbout =
        "Palisade is a row of eight stakes for tuned hand percussion, and stones that jump along them.\n\n"
        "Stake changes what a stake is made of: hide for congas, bongos, tabla and talking drums; wood for blocks, claves and log drums; iron for cowbells, agogo and bells; bamboo for tubes and clay jars; a tongue for kalimba and tongue drums; a circuit for electronic ones. Struck by gives it a hand, a stick or a mallet. Each stake can be different.\n\n"
        "Strike a stake in the middle for an open stroke, at the rim for a slap, or with Shift for a mute. Hold it and drag down to press the skin: the note bends up, as on a tabla. Pull its post up or down to tune it, or choose a scale and all eight follow from the lowest one.\n\n"
        "The dials on the left belong to the stakes: Knobs says whether they turn all eight or only the one you struck last. Those on the right are for the whole row. Rail joins the stakes, so that those sharing a note hum along with each other.\n\n"
        "The stones are the other half of the instrument. Click the basket and they fall on the chosen stake, or drag one on to any stake. Path says where they jump, Bounce how long they live, and Snap makes them land on your project's grid without changing how hard they fall. Click the basket again to catch them.\n\n"
        "Keys 36 to 43 strike the stakes from left to right, 24 to 31 slap them, 12 to 19 mute them and 0 to 7 play the bass stroke. For the stake struck last, 44 mutes and 45 is the bass; 46 drops the stones and 47 catches them. From key 48 up you play that stake as a melody. The mod wheel, the pitch wheel upwards and aftertouch press the skins.\n\n"
        "The steps at the bottom play it as a pattern, in time with your project or from the Play button. Right-click a step for its stroke, chance and repeats. Shift-click a step to drop the stones there. A pattern has up to 32 steps on every row; A to D are four patterns; drag MIDI into your project. The Edit menu has each preset's own pattern. Right-drag a dial to let every hit move it a little by chance.\n\n"
        "Muster shows every machine of the project (Deadfall, Caltrop, Springald, Testudo, Palisade): they start together, change patterns together, and can duck, shake or stop each other.\n\n"
        "Click the chip to render takes of the stake you struck last, or of a whole fall of stones (under the gear), then drag them into your project: stereo, 5.1 or 7.1.";

    struct Scale { const char* name; int n; std::array<int, 8> step; };
    constexpr Scale kScales[] = { { "Free", 0, {} }, { "Major pentatonic", 5, { 0, 2, 4, 7, 9 } }, { "Minor pentatonic", 5, { 0, 3, 5, 7, 10 } }, { "Major", 7, { 0, 2, 4, 5, 7, 9, 11 } }, { "Minor", 7, { 0, 2, 3, 5, 7, 8, 10 } }, { "Dorian", 7, { 0, 2, 3, 5, 7, 9, 10 } },
                                  { "Hijaz", 7, { 0, 1, 4, 5, 7, 8, 10 } }, { "Hirajoshi", 5, { 0, 2, 3, 7, 8 } }, { "In", 5, { 0, 1, 5, 7, 8 } }, { "Whole tones", 6, { 0, 2, 4, 6, 8, 10 } }, { "Fourths", 1, { 0 } }, { "Half steps", 1, { 0 } } };
    constexpr int kNumScales = (int) (sizeof (kScales) / sizeof (kScales[0]));
    int degree (int scale, int i) { const auto& s = kScales[scale]; return scale == kNumScales - 2 ? 5 * i : scale == kNumScales - 1 ? i : 12 * (i / s.n) + s.step[(size_t) (i % s.n)]; }
    juce::String noteOf (int n) { return juce::MidiMessage::getMidiNoteName (n, true, true, 3); }
    juce::String noteText (double tune) { const int n = juce::roundToInt (tune), c = juce::roundToInt ((tune - n) * 100.0); return noteOf (n) + (c == 0 ? juce::String() : (c > 0 ? " +" : " ") + juce::String (c)); }

    juce::String num (int i) { return juce::String (i).paddedLeft ('0', 2); }
    float easeTo (float dt, float rate) { return 1.0f - std::exp (-dt * rate); }
    juce::String msText (double ms) { return ms < 9.95 ? juce::String (ms, 1) : juce::String (juce::roundToInt (ms)); }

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

juce::AudioProcessorEditor* PalisadeTraits::createEditor (sk::SkProcessorBase& p)
{
    palisadePalette();
    return sk::rite::makeEditor<PalisadeEditor> (static_cast<PalisadeProcessor&> (p));
}

//==============================================================================
void PalisadeSprites::build (float pixelsPerUnit)
{
    px = pixelsPerUnit; parts.clear();
    const float r = px / art::kPx;
    for (int s = 0; s < art::kNumSheets; ++s)
    {
        int size = 0; const char* data = PalisadeAssets::getNamedResource (("palisade_" + juce::String (s) + "_png").toRawUTF8(), size);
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

const PalisadeSprites::Part* PalisadeSprites::find (const std::string& name) const
{
    const auto it = parts.find (name);
    return it == parts.end() ? nullptr : &it->second;
}

//==============================================================================
PalisadeStage::PalisadeStage (PalisadeProcessor& p, PalisadeEditor& e) : Stage (p), typed (p), ed (e)
{
    setOpaque (true);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    evAt = p.engineForUi().motionTrace().evAt.load(); for (int i = 0; i < kStakes; ++i) tall[(size_t) i] = tunedTo (i);
    clock.startTimerHz (60);
}

PalisadeStage::~PalisadeStage()
{
    clock.stopTimer();
    if (held.kind == head) typed.postEvent (Dsp::evLetGo, (float) held.index);
}

//------------------------------------------------------------------------------ what the engine did since the last frame
void PalisadeStage::readTrace()
{
    const auto& t = typed.engineForUi().motionTrace(); const auto ev = t.evAt.load (std::memory_order_acquire); const auto rl = std::memory_order_relaxed; const bool move = sk::motion::on();
    if (ev - evAt > 64) evAt = ev - juce::jmin<std::uint32_t> (ev, 16);
    for (; evAt != ev; ++evAt)
    {
        const auto q = evAt % Trace::kEvents; const float v = t.evValue[q].load (rl); const int i = juce::jlimit (0, kStakes - 1, t.evStake[q].load (rl)); const bool stone = t.evBy[q].load (rl) == Dsp::kByStone;
        if (! stone) { auto& a = arms[(size_t) i]; a.u = 0.0f; a.hold = 0.05f; a.v = 0.0f; }
        if (! move) continue;
        static constexpr juce::uint32 kDust[kNumMaterials] = { 0xfff0e0c0, 0xffd8a468, 0xffffd890, 0xffe4d880, 0xffd8e0f4, 0xff9cfff0 };
        rec[(size_t) i] = juce::jmax (rec[(size_t) i], 0.3f + 0.7f * v); shake = juce::jmax (shake, v * 0.16f); burst (stone ? 5 : 3, art::kStakeX[i], 0.0f, highOf (i), v, kDust[matOf (i)]);
    }
    wet = juce::jmax (t.wet.load (rl), wet * 0.9f); if (wet < 0.002f) wet = 0.0f;
    for (size_t i = 0; i < env.size(); ++i) { env[i] = juce::jmax (juce::jmin (1.0f, 2.4f * std::sqrt (t.env[i].load (rl))), env[i] * 0.8f); if (env[i] < 0.02f) env[i] = 0.0f; const float to = t.press[i].load (rl); bent[i] += (to - bent[i]) * 0.4f; if (std::abs (to - bent[i]) < 0.004f) bent[i] = to; }
    for (int k = 0; k < Stones::kMost; ++k)
    {
        const auto q = (size_t) k; up[q] = t.on[q].load (rl) != 0; if (! up[q]) continue;
        const int a = juce::jlimit (0, kStakes - 1, t.from[q].load (rl)), b = juce::jlimit (0, kStakes - 1, t.to[q].load (rl)); const float u = t.gone[q].load (rl), hi = 0.25f + 2.3f * juce::jmin (1.0f, t.high[q].load (rl) / 0.8f), x = art::kStakeX[a] + (art::kStakeX[b] - art::kStakeX[a]) * u, z = highOf (a) + (highOf (b) - highOf (a)) * u + hi * 4.0f * u * (1.0f - u) + 0.2f;
        stoneAt[q] = { sx (x, 0.0f), juce::jmax ((float) kArea.getY() + 16.0f, sy (x, 0.0f, z)) };
    }
}

void PalisadeStage::burst (int n, float x, float y, float z, float v, juce::uint32 colour)
{
    for (int i = 0; i < n && sparks.size() < 160; ++i)
    {
        const float a = rng.nextFloat() * kTwoPi, s = (1.0f + rng.nextFloat() * 2.0f) * (0.3f + v);
        sparks.push_back ({ x + std::sin (a) * 0.25f, y - std::cos (a) * 0.25f, z, std::sin (a) * s, -std::cos (a) * s, (1.0f + rng.nextFloat() * 2.4f) * (0.4f + v), 1.0f, colour });
    }
}

//------------------------------------------------------------------------------ sixty times a second while something moves
void PalisadeStage::frameTick()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    const float dt = juce::jlimit (0.004f, 0.05f, lastMs > 0.0 ? (float) (now - lastMs) * 0.001f : 0.016f); lastMs = now;
    time += dt; update (dt);
}

void PalisadeStage::update (float dt)
{
    typed.copyView (view); const auto was = bent; readTrace();
    if (settle > 0 && --settle == 0) dirty = true;
    shake *= std::exp (-dt * 9.0f); if (shake < 0.02f) shake = 0.0f;
    tagT = juce::jmax (0.0f, tagT - dt);

    float moves = flying() || carried ? 1.0f : 0.0f;
    for (size_t i = 0; i < (size_t) kStakes; ++i)
    {
        auto& r = rec[i]; r *= std::exp (-dt * 9.0f); if (r < 0.01f) r = 0.0f;
        const float to = tunedTo ((int) i), t0 = tall[i]; tall[i] += (to - tall[i]) * (sk::motion::on() ? easeTo (dt, 14.0f) : 1.0f); if (std::abs (to - tall[i]) < 0.004f) tall[i] = to;
        auto& a = arms[i]; const float a0 = a.u;
        if (a.hold > 0.0f) { a.hold -= dt; a.u = 0.0f; moves += 1.0f; }
        else { a.v += (1.0f - a.u) * 190.0f * dt; a.v *= std::exp (-dt * 14.0f); a.u = juce::jlimit (0.0f, 1.0f, a.u + a.v * dt); if (std::abs (1.0f - a.u) < 0.004f && std::abs (a.v) < 0.05f) { a.u = 1.0f; a.v = 0.0f; } }
        moves += r + env[i] + std::abs (tall[i] - t0) + std::abs (a.u - a0) + std::abs (bent[i] - was[i]);
    }
    for (size_t i = sparks.size(); i-- > 0;) { auto& q = sparks[i]; q.vz -= 11.0f * dt; q.x += q.vx * dt; q.y += q.vy * dt; q.z += q.vz * dt; q.life -= dt * 3.0f; if (q.life <= 0.0f) { sparks[i] = sparks.back(); sparks.pop_back(); } }

    // still: nothing is drawn, so an idle window costs nothing
    float sum = (float) ed.chosen() + (ed.one() ? 9.0f : 0.0f); for (int i = 0; i < kStakes; ++i) sum = sum * 1.31f + (float) (matOf (i) * 7) + 3.0f * param (at (i, oWith)) + 0.37f * param (at (i, oTune));
    const bool moving = moves > 0.0005f || shake + tagT + wet > 0.0f || ! sparks.empty() || ! juce::exactlyEqual (sum, lastSum);
    lastSum = sum;
    if (moving || dirty || ! quietShown) { stale = true; quietShown = ! moving; repaint(); }
}

//------------------------------------------------------------------------------ drawing
juce::Rectangle<float> PalisadeStage::partBounds (const std::string& name, float dx, float dy) const
{
    for (const auto& q : art::kSprites)
        if (name == q.name)
        {
            const float f = kU / art::kPx;
            return { ((float) q.ox - art::kW * 0.5f) * f + kX + dx, ((float) q.oy - art::kH * 0.5f) * f + kY + dy, (float) q.w * f, (float) q.h * f };
        }
    return {};
}

void PalisadeStage::put (juce::Graphics& g, const std::string& name, float dx, float dy)
{
    if (const auto* p = sprites.find (name))
    {
        const float r = sprites.scale() / art::kPx, ox = (kX - (float) kArea.getX()) * physNow - art::kW * 0.5f * r, oy = (kY - (float) kArea.getY()) * physNow - art::kH * 0.5f * r;
        g.drawImageAt (p->image, juce::roundToInt (ox) + p->x + juce::roundToInt (dx * physNow) + shift.x, juce::roundToInt (oy) + p->y + juce::roundToInt (dy * physNow) + shift.y);
    }
}

void PalisadeStage::paint (juce::Graphics& g)
{
    const float phys = juce::jmax (0.5f, g.getInternalContext().getPhysicalPixelScaleFactor());
    if (! backdrop.isValid() || dirty || (std::abs (phys - physNow) > 0.001f && std::abs (phys - wantPhys) > 0.001f))
    {
        if (! backdrop.isValid() || dirty)
        {
            // the window's own background behind the machine, and the wall that never moves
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

void PalisadeStage::render (float phys)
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
    const auto& P = sk::rite::pal(); const int sel = ed.chosen();

    draw2 ([&]
    {
        ed.drawRunes (g, kArea.toFloat());
        const float lit = juce::jlimit (0.0f, 1.0f, wet * 2.2f);
        if (lit > 0.02f) { juce::Graphics::ScopedSaveState s (g); const float x = sx (0.0f, 1.4f), y = sy (0.0f, 1.4f, 3.2f); g.addTransform (juce::AffineTransform::scale (1.0f, 0.42f, x, y).rotated (-0.115f, x, y)); glow (g, { x, y }, 170.0f, juce::Colour (0xffffa850), lit * 0.36f); }
    });
    for (int i = kStakes - 1; i >= 0; --i)
    {   // a struck stake dips and comes back; the foot of its post is behind the board
        const float x = art::kStakeX[i], r = rec[(size_t) i], z = highOf (i) - (calm ? 0.0f : 0.13f * r * std::abs (std::cos (now * 38.0f))), dx = sx (x, 0.0f) - kX, dy = sy (x, 0.0f, z) - (kY + art::kCz * kU); const std::string n = std::to_string (matOf (i)) + "_" + std::to_string (sizeOf (i));
        {
            juce::Graphics::ScopedSaveState s (g); g.reduceClipRegion (0, 0, frame.getWidth(), juce::roundToInt ((sy (x, art::kBoard, 1.0f) - (float) kArea.getY()) * phys) + shift.y);
            put (g, "st" + n, dx, dy);
        }
        const float e = env[(size_t) i], R = art::kRad[sizeOf (i)] * kU; const juce::Point<float> m { sx (x, 0.0f), sy (x, 0.0f, z) };
        draw2 ([&]
        {
            static constexpr juce::uint32 kLight[kNumMaterials] = { 0xffffc070, 0xffffb050, 0xffffe0a0, 0xffd8f070, 0xffe0e8ff, 0xff70ffe8 };
            if (e > 0.02f) glow (g, m.translated (0.0f, matOf (i) == circuit ? R * 0.6f : 0.0f), R * 1.5f, juce::Colour (kLight[matOf (i)]), e * (matOf (i) == circuit ? 0.8f : 0.45f));
            if (i == sel) { juce::Path p; p.addCentredArc (m.x, m.y, R * 1.12f + 2.0f, R * 0.56f + 2.6f, 0.0f, 0.55f * kPiF, 1.45f * kPiF, true); g.setColour (P.accent2.withAlpha (ed.one() ? 0.95f : 0.6f)); g.strokePath (p, juce::PathStrokeType (ed.one() ? 2.2f : 1.5f)); }
        });
        put (g, "arm" + std::to_string (juce::jlimit (0, kNumWith - 1, juce::roundToInt (param (at (i, oWith))))) + "_" + std::to_string (juce::jlimit (0, art::kArms - 1, juce::roundToInt (arms[(size_t) i].u * (float) (art::kArms - 1)))), dx, dy);
    }
    put (g, "front"); put (g, "basket");
    draw2 ([&]
    {   // the notes, on the shields of the board
        g.setFont (sk::rite::mono (9.5f, 0.0f));
        for (int i = 0; i < kStakes; ++i)
        {
            const float x = sx (art::kStakeX[i], art::kBoard - 0.2f), y = sy (art::kStakeX[i], art::kBoard - 0.2f, 1.0f); juce::Graphics::ScopedSaveState s (g); g.addTransform (juce::AffineTransform::rotation (-0.115f, x, y)); const bool on = i == sel;
            g.setColour ((on ? P.accent : P.ink.withAlpha (0.75f)).interpolatedWith (juce::Colours::white, 0.6f * env[(size_t) i])); g.drawText (noteOf (juce::roundToInt (param (at (i, oTune)))), juce::Rectangle<float> (26.0f, 12.0f).withCentre ({ x, y - 0.5f }), juce::Justification::centred, false);
        }
    });
    auto stone = [&] (juce::Point<float> p, int turn) { put (g, "stone_" + std::to_string (((turn % art::kTurns) + art::kTurns) % art::kTurns), p.x - kX, p.y - (kY + art::kCz * kU)); };
    for (int k = 0; k < Stones::kMost; ++k) if (up[(size_t) k]) { const auto p = stoneAt[(size_t) k]; draw2 ([&] { glow (g, p, 15.0f, juce::Colour (0xffc8d8a0), 0.25f); }); stone (p, calm ? k : (int) (now * 14.0f) + 2 * k); }
    if (carried) stone (last, 0);
    draw2 ([&] { for (const auto& q : sparks) { const float x = sx (q.x, q.y), y = sy (q.x, q.y, q.z); g.setColour (juce::Colour (q.colour).withAlpha (juce::jlimit (0.0f, 1.0f, q.life * 0.85f))); g.fillEllipse (x - 1.4f, y - 1.4f, 2.8f, 2.8f); } });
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
PalisadeStage::Hit PalisadeStage::hitAt (juce::Point<float> p) const
{
    if (partBounds ("basket").expanded (3.0f).contains (p)) return { basket, 0 };
    for (int i = 0; i < kStakes; ++i)
    {
        const auto c = headAt (i); const float R = art::kRad[sizeOf (i)] * kU, dx = (p.x - c.x) / R, dy = p.y - c.y, d = std::hypot (dx, dy / (R * 0.5f)), foot = sy (art::kStakeX[i], art::kBoard, art::kBoardTop);
        if (d < 1.1f || (std::abs (dx) < 1.0f && dy > 0.0f && dy < 27.0f && p.y < foot)) return { head, i, juce::jlimit (0.4f, 1.0f, 1.0f - 0.25f * juce::jmin (d, 1.0f)), d > 0.66f && dy < R * 0.5f ? pal::slap : pal::open };
        if (std::abs (dx) < 0.55f && dy >= 27.0f && p.y < foot) return { post, i };
    }
    return {};
}

bool PalisadeStage::hitTest (int x, int y) { return held.kind != nothing || hitAt (juce::Point<int> (x, y).toFloat() + kArea.getPosition().toFloat()).kind != nothing; }

void PalisadeStage::say (Hit h, juce::Point<float> p)
{
    switch (h.kind)
    {
        case head:   tagName = "Stake " + juce::String (h.index + 1); tagValue = kMatNames[matOf (h.index)]; break;
        case post:   tagName = "Tune"; tagValue = skc::formatValue (proc.info (at (h.index, oTune)), param (at (h.index, oTune))); tagValue = noteOf (juce::roundToInt (param (at (h.index, oTune)))); break;
        case basket: tagName = "Stones"; tagValue = flying() ? juce::String ("click to catch them") : juce::String ("click, or drag one on to a stake"); break;
        default:     return;
    }
    tagAt = p; tagT = 1.3f;
}

void PalisadeStage::stageDown (juce::Point<float> lp, const juce::MouseEvent& e)
{
    const auto p = lp + kArea.getPosition().toFloat(); held = hitAt (p); from = last = p; moved = 0.0f; carried = false;
    if (e.mods.isPopupMenu() && held.kind != nothing) { if (held.kind == basket) resetParam (pStones); else resetParam (at (held.index, oTune)); say (held, p); held = {}; return; }
    if (held.kind == head) { ed.choose (held.index); strike (held.index, held.v, e.mods.isShiftDown() ? mute : held.stroke); }
    if (held.kind == post) { ed.choose (held.index); tuneFrom = param (at (held.index, oTune)); }
    say (held, p);
}

void PalisadeStage::stageDrag (juce::Point<float> lp, const juce::MouseEvent& e)
{
    const auto p = lp + kArea.getPosition().toFloat(), d = p - last; last = p; moved += std::abs (d.x) + std::abs (d.y);
    switch (held.kind)
    {
        case head:
        {   // sideways to the next stake, or down to press the skin
            const auto h = hitAt (p); if (h.kind == head && h.index != held.index) { typed.postEvent (Dsp::evLetGo, (float) held.index); held = h; from = p; ed.choose (h.index); strike (h.index, h.v, e.mods.isShiftDown() ? mute : h.stroke); say (held, p); break; }
            const float press = juce::jlimit (0.0f, 1.0f, (p.y - from.y - 3.0f) / 60.0f); typed.postEvent (Dsp::evPress, (float) held.index, press); say (held, p); if (press > 0.0f) { tagName = "Press"; tagValue = "+" + juce::String (press * param (pPress), 1) + " st"; } break;
        }
        case post: { const float semis = (from.y - p.y) / (2.0f * kC30 * kU / 66.0f) * (e.mods.isShiftDown() ? 0.1f : 1.0f), v = juce::jlimit (kParams[oTune].lo, kParams[oTune].hi, tuneFrom + semis); typed.setParamFromUi (at (held.index, oTune), e.mods.isShiftDown() ? v : std::round (v)); say (held, p); break; }
        case basket: if (moved > 5.0f) { carried = true; const auto h = hitAt (p); tagName = "Stones"; tagValue = h.kind == head || h.kind == post ? "Stake " + juce::String (h.index + 1) : juce::String ("drop it on a stake"); tagAt = p; tagT = 0.6f; } break;
        default: break;
    }
}

void PalisadeStage::stageUp (juce::Point<float> lp, const juce::MouseEvent&)
{
    const auto was = held; held = {};
    if (was.kind == head) typed.postEvent (Dsp::evLetGo, (float) was.index);
    if (was.kind == post && moved < 3.0f) strike (was.index);
    if (was.kind == basket)
    {
        if (carried) { const auto h = hitAt (lp + kArea.getPosition().toFloat()); if (h.kind == head || h.kind == post) { ed.choose (h.index); typed.postEvent (Dsp::evStone, (float) h.index, 1.0f); } }
        else if (flying()) typed.postEvent (Dsp::evCatch); else typed.postEvent (Dsp::evStone, (float) ed.chosen(), 1.0f);
    }
    carried = false;
}

void PalisadeStage::stageMove (juce::Point<float> lp)
{
    const auto p = lp + kArea.getPosition().toFloat(); const auto h = hitAt (p);
    setMouseCursor (h.kind == post ? juce::MouseCursor::UpDownResizeCursor : h.kind == basket ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::PointingHandCursor);
    if (! (h == hover)) { hover = h; if (h.kind != head) say (h, p); }
}

void PalisadeStage::stageWheel (juce::Point<float> lp, const juce::MouseWheelDetails& w)
{
    const auto p = lp + kArea.getPosition().toFloat(); const auto h = hitAt (p); const float d = w.isReversed ? -w.deltaY : w.deltaY; if (std::abs (d) < 0.001f || held.kind != nothing || h.kind == nothing) return;
    const auto now = juce::Time::getMillisecondCounter(); if (now - lastWheel < 90) return; lastWheel = now; const float by = d > 0.0f ? 1.0f : -1.0f;
    if (h.kind == basket) { typed.setParamFromUi (pStones, juce::jlimit (0.0f, 3.0f, param (pStones) + by)); tagName = "Stones"; tagValue = kStoneNames[juce::jlimit (0, 3, juce::roundToInt (param (pStones)))]; tagAt = p; tagT = 1.3f; return; }
    ed.choose (h.index); typed.setParamFromUi (at (h.index, oTune), juce::jlimit (kParams[oTune].lo, kParams[oTune].hi, param (at (h.index, oTune)) + by)); say ({ post, h.index }, p);
}

//==============================================================================
void PalisadeEditor::Runes::timerCallback()
{
    // (only the runes are drawn again, and only while there is sound)
    const float lv = juce::jmin (1.0f, std::sqrt (proc.envAgo (0.0f, true)) * 1.7f), was = level;
    level += (lv - level) * (lv > level ? 0.6f : 0.12f); if (level < 0.004f) level = 0.0f;
    if (level > 0.0f || was > 0.0f)
        for (int i = 0; i < 24; ++i) { const float a = kTwoPi * ((float) i + 0.5f) / 24.0f; const auto c = sk::rite::onCircle ({ 280.0f, 269.6f }, 237.4f, a); repaint (juce::Rectangle<float> (26.0f, 26.0f).withCentre (c).toNearestInt()); }
}

void PalisadeEditor::drawRunes (juce::Graphics& g, juce::Rectangle<float> area) const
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
        sk::rite::drawRuneGlyph (g, c, 5.0f + 1.4f * head, i, a);
    }
}

//==============================================================================
PalisadeEditor::PalisadeEditor (PalisadeProcessor& p)
    : Editor (p, { "Palisade", kAbout, drawMark, 560, kHeight }), typed (p), runes (p, *this), stage (p, *this), strip (p, p.engineForUi().pattern())
{
    setStage (stage);
    addAndMakeVisible (runes); runes.toBack(); sel = presetStake (juce::jmax (0, p.getPresetIndex())); single = option ("oneStake", 0) != 0;

    // ten dials round the machine, where the rites have theirs. The five on the left are there once for each stake; the chosen one's are shown
    auto place = [this] (int i, const char* label, float cx, float cy) { auto* d = node (i, label, 0.0f); d->setBounds (juce::roundToInt (cx) - 42, juce::roundToInt (cy) - 33, 84, 84); return d; };
    for (int s = 0; s < kStakes; ++s)
    {
        auto& d = dials[(size_t) s]; d[oTune] = place (at (s, oTune), "Tune", 73, 104); d[oRing] = place (at (s, oRing), "Ring", 52, 183); d[oSpot] = place (at (s, oSpot), "Spot", 43, 263); d[oShape] = place (at (s, oShape), "Shape", 43, 343); d[oLevel] = place (at (s, oLevel), "Level", 50, 423);
        d[oTune]->valueFn = [] (double v) { return noteText (v); };
        d[oRing]->valueFn = [this, s] (double v) { const double t = ringOf (juce::jlimit (0, kNumMaterials - 1, get (s, oMat)), v * 0.01); return t < 1.0 ? msText (t * 1000.0) + " ms" : juce::String (t, 1) + " s"; };
        d[oSpot]->valueFn = [] (double v) { const int q = juce::roundToInt (v); return q == 50 ? juce::String ("Its own") : q < 4 ? juce::String ("Middle") : q > 96 ? juce::String ("Edge") : juce::String (q) + " %"; };
        d[oShape]->labelFn = [this, s] { static const char* const n[] = { "Tabla", "Bar", "Bell", "Jar", "Drum", "Shape" }; return juce::String (n[juce::jlimit (0, kNumMaterials - 1, get (s, oMat))]); };
        for (int w = oTune; w < kNumOne; ++w) { d[(size_t) w]->onDragStart = [this, s, w] { follow (s, w, 0); }; d[(size_t) w]->onValueChange = [this, s, w] { follow (s, w, 1); }; d[(size_t) w]->onDragEnd = [this, s, w] { follow (s, w, 2); }; }
        claimMain (at (s, oMat)); claimMain (at (s, oWith));
    }
    auto* bounce = place (pBounce, "Bounce", 487, 104); auto* rail = place (pRail, "Rail", 508, 183); auto* buzz = place (pBuzz, "Buzz", 517, 263); auto* drive = place (pDrive, "Drive", 517, 343); auto* yard = place (pYard, "Yard", 510, 423);
    // the second page: how the row and its stones are played on the left, the finish on the right
    onPage = { bounce, rail, buzz, drive, yard, place (pPace, "Throw", 73, 104), place (pPress, "Press range", 52, 183), place (pBody, "Body", 43, 263), place (pVelocity, "Velocity", 43, 343), place (pYardTime, "Yard length", 487, 104), place (pWidth, "Width", 508, 183) };
    bounce->valueFn = [] (double v) { return v > 99.5 ? juce::String ("Forever") : juce::String (juce::roundToInt (v)) + " %"; };

    auto names = [] (const char* const* n, int count) { juce::StringArray a; for (int i = 0; i < count; ++i) a.add (n[i]); return a; };
    auto own = [this] (std::unique_ptr<sk::rite::Pick>& q, int what, const char* title, juce::StringArray list)
    {
        q = std::make_unique<sk::rite::Pick> (typed, title, list, [this, what] { return get (sel, what); }, [this, what] (int v) { pick (what, v); }); q->setTooltip (pal::help (what)); addAndMakeVisible (*q);
        q->show = [this, what, list] (int v) { return single || same (what) ? list[v] : list[v] + " +"; };
    };
    own (mat, oMat, "Stake", names (kMatNames, kNumMaterials)); own (with, oWith, "Struck by", names (kWithNames, kNumWith));
    knobs = std::make_unique<sk::rite::Pick> (typed, "Knobs", juce::StringArray { "All eight", "Stake 1", "Stake 2", "Stake 3", "Stake 4", "Stake 5", "Stake 6", "Stake 7", "Stake 8" }, [this] { return single ? sel + 1 : 0; },
                                              [this] (int i) { single = i > 0; setOption ("oneStake", single ? 1 : 0); if (i > 0) { choose (i - 1); stage.strike (i - 1); } relabel(); });
    knobs->setTooltip ("What the dials on the left, Stake and Struck by work: all eight stakes, or only one."); knobs->lit = true; addAndMakeVisible (*knobs);
    auto shared = [this] (std::unique_ptr<sk::rite::Pick>& q, int param, const char* title) { q = std::make_unique<sk::rite::Pick> (typed, param, title); q->setTooltip (pal::help (param)); q->onPick = [this] { relabel(); }; addAndMakeVisible (*q); claimMain (param); };
    shared (stones, pStones, "Stones"); shared (path, pPath, "Path"); shared (snap, pSnap, "Snap");
    { juce::StringArray l; for (const auto& s : kScales) l.add (s.name); scale = std::make_unique<sk::rite::Pick> (typed, "Scale", l, [this] { return scaleNow(); }, [this] (int i) { tuneTo (i); }); }
    scale->setTooltip ("Tunes all eight stakes to a scale, from the lowest one up. It says Free when they stand in none of these."); addAndMakeVisible (*scale);
    falls = std::make_unique<sk::rite::Pick> (typed, pThrow, "Stones fall"); falls->setTooltip (pal::help (pThrow)); falls->onPick = [this] { relabel(); }; addAndMakeVisible (*falls); claimMain (pThrow);
    matPictures = std::make_unique<sk::rite::Sources> ("What the stake is", matSources(), drawMat, [this] { return get (sel, oMat); }, [this] (int i) { mat->choose (i); });
    withPictures = std::make_unique<sk::rite::Sources> ("What strikes it", withSources(), drawWith, [this] { return get (sel, oWith); }, [this] (int i) { with->choose (i); });
    mat->opener = [this] { withPictures->setVisible (false); matPictures->toggle (*this, { 18, 56, W - 36, stageRect.getBottom() - 56 }); }; mat->picture = drawMat;
    with->opener = [this] { matPictures->setVisible (false); withPictures->toggle (*this, { 18, 56, W - 36, stageRect.getBottom() - 56 }); }; with->picture = drawWith;
    addAndMakeVisible (tabs);
    cast = button ("Cast lots", [this] { castLots(); });
    cast->setTooltip ("A new row: the stakes, their notes, the knobs and the stones, drawn by lot and kept musical. The pattern stays. Undo brings the last one back.");

    takesB = settingButton ("", [this] { const int n = option ("renderTakes", 8); sk::rite::openList (*takesB, { "1 take", "4 takes", "8 takes", "16 takes" }, n == 1 ? 0 : n == 4 ? 1 : n == 8 ? 2 : 3, [this] (int i) { static const int k[4] = { 1, 4, 8, 16 }; setOption ("renderTakes", k[i & 3]); }); });
    formatB = settingButton ("", [this] { sk::rite::openList (*formatB, { "The track's own", "Stereo", "5.1", "7.1" }, option ("renderFormat", 0), [this] (int i) { setOption ("renderFormat", i); }); });
    whatB = settingButton ("", [this] { sk::rite::openList (*whatB, { "One hit", "The stones" }, option ("renderStones", 0), [this] (int i) { setOption ("renderStones", i); }); });
    takesB->setTooltip ("How many takes the chip renders: 1, 4, 8 or 16."); formatB->setTooltip ("What the takes are rendered in: the track's own format, stereo, 5.1 or 7.1."); whatB->setTooltip ("What a take is: one hit on the stake you struck last, or a whole fall of stones that starts there.");
    for (int i : { pTakes, pVary, pVolume }) setting (i);
    setting (p.lfeParam(), "LFE send"); outputSettings();
    settingsPage();
    for (int i = 0; i < kNumDials; ++i) { setting (pRandom + i); for (const auto& k : nodes) for (int s = 0; s < kStakes; ++s) if (k->param() == (i < 5 ? at (s, kDials[i]) : kDials[i])) k->scatter = pRandom + i; }
    listChoices();

    addAndMakeVisible (strip); strip.markName = "Drop the stones"; strip.voiceName = "Stake"; strip.midiMark = 46; strip.pen = sel; strip.onPen = [this] (int i) { choose (i); stage.strike (i); };
    strip.strokeNames = [] (int i) { return juce::String (kStrokeNames[juce::jlimit (0, kNumStrokes - 1, i)]); }; strip.voiceNames = [this] (int i) { return juce::String (kMatNames[juce::jlimit (0, kNumMaterials - 1, get (i, oMat))]) + ", " + noteText (typed.getParam (at (i, oTune))); };
    strip.midiEdit = [] (sk::steps::Hit& h) { h.note = keyFor (h.lane, h.stroke); };
    strip.ownPattern = [this] { showOff (typed.engineForUi().pattern(), juce::jlimit (0, kNumPresets - 1, typed.getPresetIndex())); };
    for (int i = 0; i < kNumPresets; ++i) strip.patternNames.add (presets()[(size_t) i].name);
    strip.patternOf = [this] (int i) { showOff (typed.engineForUi().pattern(), i); };
    strip.drawMark = [] (juce::Graphics& g, juce::Rectangle<float> r, bool, float a)
    {   // a stone, in the corner of the step
        const auto q = juce::Rectangle<float> (7.0f, 6.0f).withCentre ({ r.getRight() - 5.5f, r.getY() + 5.0f }); g.setColour (juce::Colour (0xffcfcad8).withAlpha (a)); g.fillEllipse (q); g.setColour (sk::rite::pal().bg.withAlpha (a)); g.drawEllipse (q, 1.0f);
    };

    door.open (p, *this, { 18, 56, W - 36, 514 }, typed.engineForUi().pattern(), strip);
    addAndMakeVisible (chip);
    chip.files = [o = out] { std::lock_guard<std::mutex> g (o->m); return o->files; };
    chip.busy = [this] { return renderer.busy(); };
    chip.onDragged = [o = out] (const std::vector<juce::File>& f) { std::lock_guard<std::mutex> g (o->m); for (auto& q : f) o->kept.addIfNotAlreadyThere (q.getFullPathName()); };
    chip.onClick = [this] { renderTakes(); };
    chip.setTooltip ("Click to render takes of the stake you struck last (how many and in what format is under the gear). Then drag this into your project. Right-click to save copies or open the folder.");
    relabel(); showPage (0); resized();
}

PalisadeEditor::~PalisadeEditor()
{
    renderer.stop();
    std::lock_guard<std::mutex> g (out->m);
    for (auto& f : out->written) if (! out->kept.contains (f)) juce::File (f).deleteFile();
}

void PalisadeEditor::resized()
{
    stageR = stageRect;                                       // (the machine, the panels and the buttons stay where a Rite has them)
    Editor::resized();
    strip.setBounds (18, kStripY, W - 36, sk::steps::Strip::kHeight);
    stage.setBounds (PalisadeStage::kArea); runes.setBounds (getLocalBounds());
    if (cast != nullptr && scale != nullptr)
    {
        tabs.setBounds (18, stageRect.getBottom() + 8, W - 36, 31); falls->setBounds (8, 404, 108, 36); const int y1 = stageRect.getBottom() + 46, y2 = y1 + 41; auto at = [] (int i, int y, int h) { return juce::Rectangle<int> (18 + i * 133, y, 125, h); };
        mat->setBounds (at (0, y1, 36)); with->setBounds (at (1, y1, 36)); knobs->setBounds (at (2, y1, 36)); cast->setBounds (at (3, y1, 36)); stones->setBounds (at (0, y2, 28)); path->setBounds (at (1, y2, 28)); snap->setBounds (at (2, y2, 28)); scale->setBounds (at (3, y2, 28));
    }
    chip.setBounds (W - 18 - 186, H - 76, 186, 28); door.setBounds (W - 18 - 186 - 92, H - 76, 86, 28);
}

void PalisadeEditor::paint (juce::Graphics& g)
{
    Editor::paint (g);
    // the ritual ring, wide enough to stand round the wall; it passes behind the title and the buttons
    juce::Graphics::ScopedSaveState s (g); g.reduceClipRegion (6, 54, W - 12, 440);
    const auto& P = sk::rite::pal(); const juce::Point<float> c (280.0f, 269.6f);
    glow (g, c, 240.0f, P.glow, 0.05f);
    g.setColour (P.line.withAlpha (0.8f)); g.drawEllipse (c.x - 228.7f, c.y - 228.7f, 457.4f, 457.4f, 1.0f);
    g.setColour (P.line.withAlpha (0.55f)); g.drawEllipse (c.x - 246.0f, c.y - 246.0f, 492.0f, 492.0f, 1.0f);
    sk::rite::tickRing (g, c, 235.7f, 72, 3.4f, P.line.withAlpha (0.7f), 0.0f, 6, 1.0f);
}

//------------------------------------------------------------------------------ one stake or all eight
void PalisadeEditor::showPage (int to)
{
    page = juce::jlimit (0, 1, to); for (size_t i = 0; i < onPage.size(); ++i) if (onPage[i] != nullptr) onPage[i]->setVisible ((i < 5) == (page == 0));
    if (falls != nullptr) falls->setVisible (page == 1);
    tabs.repaint(); relabel();
}

void PalisadeEditor::Tabs::paint (juce::Graphics& g)
{
    const auto& P = sk::rite::pal(); const int over = isMouseOver() ? at (getMouseXYRelative()) : -1;
    for (int i = 0; i < 10; ++i)
    {
        const bool stake = i < 8, on = stake ? ed.sel == i : ed.page == i - 8; const auto r = place (i).toFloat().reduced (1.0f);
        g.setColour (on ? P.accent.withAlpha (0.18f) : P.bg.withAlpha (0.9f)); g.fillRoundedRectangle (r, 4.0f); g.setColour (on || over == i ? P.accent : P.line); g.drawRoundedRectangle (r, 4.0f, on ? 1.7f : 1.1f);
        g.setColour (on || over == i ? P.ink : P.dim);
        if (! stake) { g.setFont (sk::rite::cinzel (10.0f).withExtraKerningFactor (0.08f)); g.drawFittedText (i == 8 ? "SOUND" : "DETAIL", r.toNearestInt(), juce::Justification::centred, 1, 0.8f); continue; }
        drawMat (g, ed.get (i, oMat), r.withWidth (r.getHeight() - 4.0f).reduced (2.0f).translated (1.0f, 2.0f), on || over == i ? P.ink : P.dim, on ? P.accent : P.accent.withAlpha (0.6f));
        g.setColour (on || over == i ? P.ink : P.dim); g.setFont (sk::rite::cinzel (12.0f)); g.drawText (juce::String (i + 1), r.withTrimmedLeft (r.getWidth() - 17.0f).withTrimmedRight (2.0f), juce::Justification::centred, false);
    }
}
void PalisadeEditor::Tabs::mouseUp (const juce::MouseEvent& e)
{
    const int i = at (e.getPosition()); if (i < 0) return;
    if (i >= 8) { ed.showPage (i - 8); return; }
    ed.choose (i); ed.stage.strike (i); repaint();
}
juce::String PalisadeEditor::Tabs::getTooltip()
{
    const int i = at (getMouseXYRelative());
    if (i < 0) return {};
    if (i < 8) return "Stake " + juce::String (i + 1) + ", " + kMatNames[juce::jlimit (0, kNumMaterials - 1, ed.get (i, oMat))] + ". The stake's dials and the next step belong to it.";
    return i == 8 ? juce::String ("The main dials: the stake on the left, the whole row on the right.") : juce::String ("The finer settings for the whole row: how it is played on the left, the finish on the right.");
}

void PalisadeEditor::choose (int i) { i = juce::jlimit (0, kStakes - 1, i); if (i == sel) return; sel = i; strip.pen = i; strip.repaint(); relabel(); }

void PalisadeEditor::turn (int what, float by, bool)
{
    const auto& q = kParams[what]; for (int i = 0; i < kStakes; ++i) if (! single || i == sel) setOne (i, what, juce::jlimit (q.lo, q.hi, typed.getParam (at (i, what)) + by));
    relabel();
}

// phase 0 the drag begins, 1 the dial moves, 2 the drag ends. The others move by the same amount, so stakes that differ go on differing
void PalisadeEditor::follow (int s, int what, int phase)
{
    auto param = [this, what] (int i) { return typed.state->getParameter (kParams[at (i, what)].id); };
    if (phase == 0)
    {
        if (single || s != sel || following) return;
        following = true; for (int i = 0; i < kStakes; ++i) { start[(size_t) i] = typed.getParam (at (i, what)); if (i != s) if (auto* q = param (i)) q->beginChangeGesture(); }
    }
    else if (following && s == sel)
    {
        if (phase == 1) { const auto& k = kParams[at (s, what)]; const float by = (float) dials[(size_t) s][(size_t) what]->getValue() - start[(size_t) s]; for (int i = 0; i < kStakes; ++i) if (i != s) if (auto* q = param (i)) q->setValueNotifyingHost (q->convertTo0to1 (juce::jlimit (k.lo, k.hi, start[(size_t) i] + by))); }
        else { following = false; for (int i = 0; i < kStakes; ++i) if (i != s) if (auto* q = param (i)) q->endChangeGesture(); }
    }
}

//------------------------------------------------------------------------------ the scales
int PalisadeEditor::scaleNow() const
{
    std::array<float, kStakes> t; for (int i = 0; i < kStakes; ++i) t[(size_t) i] = typed.getParam (at (i, oTune)); std::sort (t.begin(), t.end());
    for (int s = 1; s < kNumScales; ++s) { bool all = true; for (int i = 0; i < kStakes; ++i) all = all && std::abs (t[(size_t) i] - t[0] - (float) degree (s, i)) < 0.02f; if (all) return s; }
    return 0;
}

void PalisadeEditor::tuneTo (int s)
{
    if (s <= 0 || s >= kNumScales) return;
    std::array<int, kStakes> order; for (int i = 0; i < kStakes; ++i) order[(size_t) i] = i; std::stable_sort (order.begin(), order.end(), [this] (int a, int b) { return typed.getParam (at (a, oTune)) < typed.getParam (at (b, oTune)); });
    const float root = juce::jmin (std::round (typed.getParam (at (order[0], oTune))), kParams[oTune].hi - (float) degree (s, kStakes - 1)); for (int i = 0; i < kStakes; ++i) setOne (order[(size_t) i], oTune, root + (float) degree (s, i));
    relabel(); stage.strike (sel);
}

void PalisadeEditor::pick (int what, int v)
{
    for (int i = 0; i < kStakes; ++i)
    {
        if (single && i != sel) continue;
        setOne (i, what, (float) v);
        if (what == oMat) setOne (i, oWith, (float) (v == wood || v == iron || v == bamboo ? byStick : byHand));      // (what usually strikes it)
    }
    relabel(); stage.strike (sel);
}

void PalisadeEditor::relabel()
{
    for (auto* q : { mat.get(), with.get(), knobs.get(), stones.get(), path.get(), snap.get(), scale.get(), falls.get() }) if (q != nullptr) q->poll();
    { int h = sel; for (int i = 0; i < kStakes; ++i) h = h * 7 + get (i, oMat); if (h != painted) { painted = h; tabs.repaint(); } }
    if (falls != nullptr && onPage[0] != nullptr)
    {   // what does nothing as things stand is greyed
        auto grey = [] (sk::rite::Node* d, bool off, const char* why) { d->setAlpha (off ? 0.4f : 1.0f); const juce::String t = juce::String (pal::help (d->param())) + (off ? why : ""); if (d->getTooltip() != t) d->setTooltip (t); };
        const bool still = typed.getParam (pStones) < 0.5f; if (falls->isEnabled() == still) falls->setEnabled (! still);
        grey (onPage[0], still, " Does nothing while there are no stones."); grey (onPage[5], still, " Does nothing while there are no stones.");
        grey (onPage[9], typed.getParam (pYard) < 0.5f && typed.getParam (pRandom + 9) <= 0.0f, " Does nothing while Yard is at 0.");
    }
    if (mat != nullptr) { const bool m = ! single && (! same (oMat) || ! same (oWith)); if (m || mixed) { mat->repaint(); with->repaint(); } mixed = m; }      // (the other stakes can change under the same name)
    const bool none = typed.getParam (pStones) < 0.5f; for (auto* q : { path.get(), snap.get() }) if (q != nullptr && q->isEnabled() == none) { q->setEnabled (! none); q->repaint(); }
    for (int s = 0; s < kStakes; ++s) for (int w = oTune; w < kNumOne; ++w) if (auto* d = dials[(size_t) s][(size_t) w]) if (d->isVisible() != (s == sel && page == 0)) d->setVisible (s == sel && page == 0);
    static const char* const f[4] = { "Track", "Stereo", "5.1", "7.1" }; const int n = option ("renderTakes", 8);
    if (takesB != nullptr)  takesB->setButtonText ("Takes: " + juce::String (n));
    if (formatB != nullptr) formatB->setButtonText ("Files: " + juce::String (f[juce::jlimit (0, 3, option ("renderFormat", 0))]));
    if (whatB != nullptr)   whatB->setButtonText (option ("renderStones", 0) != 0 ? "Of: The stones" : "Of: One hit");
    bool have = false; { std::lock_guard<std::mutex> g (out->m); have = ! out->files.empty(); }
    const bool again = have && renderedHash == soundHash();
    chip.busyText = "Rendering"; chip.readyText = ! have ? "Render " + juce::String (n) + (n == 1 ? " take" : " takes") : again ? "Drag the takes" : "Render again";
}

void PalisadeEditor::castLots()
{
    auto& r = juce::Random::getSystemRandom(); auto R = [&r] { return r.nextFloat(); }; auto chance = [&R] (float p) { return R() < p; };
    static constexpr float kLow[kNumMaterials] = { 43, 55, 62, 52, 55, 48 }, kLoud[kNumMaterials] = { 0, 0, -6, -3, -2, -4 }; const bool mixedRow = chance (0.6f); const int one = r.nextInt (kNumMaterials), sc = 1 + r.nextInt (8); const float root = 42.0f + (float) r.nextInt (10), shape = R(), ring = 35.0f + 35.0f * R();
    for (int i = 0; i < kStakes; ++i)
    {
        const int m = mixedRow ? (i < 3 && chance (0.6f) ? (int) hide : r.nextInt (kNumMaterials)) : one; float t = (mixedRow ? root : kLow[m] + (float) (r.nextInt (5))) + (float) degree (sc, i); if (mixedRow) while (t < kLow[m]) t += 12.0f;
        const float v[kNumOne] = { (float) m, m == wood || m == iron || m == bamboo ? (chance (0.75f) ? (float) byStick : (float) byMallet) : chance (0.75f) ? (float) byHand : (float) byMallet, juce::jmin (t, 100.0f), juce::jlimit (0.0f, 100.0f, ring + 20.0f * R() - 10.0f), 25.0f + 50.0f * R(), mixedRow ? (chance (0.6f) ? 0.0f : 100.0f * R()) : 100.0f * shape, kLoud[m] - 3.0f * R() };
        for (int k = 0; k < kNumOne; ++k) setOne (i, k, v[k]);
    }
    const float v[][2] = { { pBounce, 40.0f + 48.0f * R() }, { pRail, 80.0f * R() }, { pBuzz, chance (0.3f) ? 60.0f * R() : 0.0f }, { pDrive, 40.0f * R() }, { pYard, 55.0f * R() }, { pYardTime, 0.4f + 1.6f * R() }, { pStones, 1.0f + (float) r.nextInt (3) }, { pPath, (float) r.nextInt (kNumPaths) }, { pSnap, chance (0.35f) ? 0.0f : 2.0f + (float) r.nextInt (4) }, { pPace, 0.25f + 0.45f * R() }, { pVary, 5.0f + 35.0f * R() }, { pVolume, -2.5f } };
    for (const auto& q : v) typed.setParamFromUi ((int) q[0], q[1]);
    relabel(); stage.strike (sel);
}

juce::uint64 PalisadeEditor::soundHash() const
{
    juce::uint64 h = 1469598103934665603ull; auto mix = [&h] (float v) { juce::uint32 b; std::memcpy (&b, &v, 4); h = (h ^ b) * 1099511628211ull; };
    for (int i = 0; i < kNumParams; ++i) mix (typed.getParam (i));
    mix ((float) option ("renderTakes", 8)); mix ((float) option ("renderFormat", 0)); mix ((float) option ("renderStones", 0)); mix ((float) sel); return h;
}

void PalisadeEditor::renderTakes()
{
    render::Job j; j.params.resize ((size_t) kNumParams); for (int i = 0; i < kNumParams; ++i) j.params[(size_t) i] = typed.getParam (i);
    const int f = option ("renderFormat", 0), mode = typed.getOutputMode();
    j.format = f == 0 ? (mode == 3 ? 2 : mode == 2 ? 1 : 0) : f - 1; j.takes = juce::jlimit (1, 16, option ("renderTakes", 8)); j.stake = sel; j.stones = option ("renderStones", 0) != 0;
    j.sr = typed.engineSampleRate() > 1000.0 ? typed.engineSampleRate() : 48000.0; j.bpm = typed.hostBpm.load(); j.lfe = typed.getParam (typed.lfeParam()) * 0.01; j.seed = typed.currentSeed();
    renderedHash = soundHash();
    const auto folder = sk::render::renderFolder ("Palisade"); const int idx = typed.getPresetIndex();
    const auto base = juce::File::createLegalFileName ("Palisade - " + (juce::isPositiveAndBelow (idx, typed.numPresets()) ? typed.presetName (idx) : juce::String ("Custom")) + " " + "Stake " + juce::String (sel + 1) + " " + (j.stones ? "Stones" : kMatNames[juce::jlimit (0, kNumMaterials - 1, get (sel, oMat))]) + " - " + juce::Time::getCurrentTime().formatted ("%H%M%S") + "-" + juce::String (++renderNo));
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

void PalisadeEditor::tick()
{
    for (const auto& k : nodes) k->pollScatter();
    // the settings and the about page stand in front of the machine
    { auto* over_ = getComponentAt (juce::Point<int> (280, 300)); const bool front = over_ != nullptr && over_ != this && over_ != &stage && ! stage.isParentOf (over_); if (stage.isVisible() == front) stage.setVisible (! front); }
    const int idx = typed.getPresetIndex();
    if (idx != presetSeen) { if (presetSeen != -2 && idx >= 0 && idx < kNumPresets) choose (presetStake (idx)); presetSeen = idx; }
    relabel(); chip.repaint();
}

void PalisadeEditor::status (juce::String& s)
{
s = stage.flying() ? juce::String ("Click the basket to catch the stones") : single ? "The left dials turn stake " + juce::String (sel + 1) + " only" : juce::String ("Click the basket to drop the stones");
}

void PalisadeEditor::footer (juce::String& left, juce::String& right)
{
    Editor::footer (left, right);
    left << "   .   Stake " << (sel + 1);
}
