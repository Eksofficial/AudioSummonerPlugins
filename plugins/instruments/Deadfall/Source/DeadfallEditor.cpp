#include "DeadfallEditor.h"
#include "DeadfallAssets.h"
#include <cmath>

using namespace dfl;
using sk::rite::glow;

namespace
{
    constexpr float kPiF = sk::rite::kPi, kTwoPi = sk::rite::kTwoPi;
    const juce::Colour kWater (0xffafe4fa), kChip (0xffb2aac8), kInkLine (0xff171222), kSpark (0xffffc46e);

    void deadfallPalette()
    {
        auto& P = sk::rite::pal();
        P.bg = juce::Colour (0xff120d18);
        P.panel = juce::Colour (0xff231a33);
        P.line = juce::Colour (0xff3d3450);
        P.ink = juce::Colour (0xffefe6d4);
        P.dim = juce::Colour (0xffa297b8);
        P.accent = juce::Colour (0xff4fcab4);
        P.accent2 = juce::Colour (0xfff3e6cb);
        P.glow = juce::Colour (0xff4fcab4);
       #ifdef SK_GRIMOIRE
        sk::rite::grimoirePalette (P.accent, P.glow);   // the grimoire look: its greys round the machine's own colour
       #endif
    }

    // the mark beside the title: the weight on its line over the floor
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        const auto m = r.getCentre();
        g.setColour (c);
        g.drawLine (m.x, r.getY() - 1.0f, m.x, m.y - 2.0f, 1.4f);
        juce::Path w; w.addQuadrilateral (m.x - 3.5f, m.y - 2.5f, m.x + 3.5f, m.y - 2.5f, m.x + 6.5f, m.y + 6.0f, m.x - 6.5f, m.y + 6.0f);
        g.fillPath (w);
        g.setColour (sk::rite::pal().accent);
        g.drawLine (m.x - 8.5f, m.y + 9.5f, m.x + 8.5f, m.y + 9.5f, 1.6f);
    }

    const char* const kAbout =
        "Deadfall is one heavy weight on a spring. Every sound comes from how it moves.\n\n"
        "The hammer strikes it and the weight's swing is the note: a tuned kick, an 808, a bell or a slam. The two side magnets brake the swing (Decay). The ring magnet shoves it as it moves (Growl; tap the ring for another of its four kinds). The top magnet can hold the weight and drop it so that it lands a beat later (Fall), on stone, water, an iron plate or a drum skin (Over). Hang changes what is on the spring.\n\n"
        "The parts work by hand too. Press or slide across the stone keys, pull the hammer back and let go, tap the weight or drag it and let go, slide the magnets, raise the floor or the ring. Drag the weight up to the top magnet and it stays there until it falls. The wheel over the keys changes the octave.\n\n"
        "Notes play it, one machine or four (Voices). With one, Glide slides to a key pressed over another. Hold keeps the note alive while the key is down. Takes makes every hit a little different, always the same, or eight in turn.\n\n"
        "A pattern has up to 32 steps on every row. Right-click a step for its chance, repeats and more; A to D are four patterns; drag MIDI into your project. Right-drag a dial to let every hit move it a little by chance.\n\n"
        "Muster shows every machine of the project (Deadfall, Caltrop, Springald, Testudo, Palisade): they start together, change patterns together, and can duck, shake or stop each other.\n\n"
        "Click the chip to render takes of this sound, then drag them into your project: stereo, 5.1 or 7.1. On a surround track the rubble and the yard come from all round, and the LFE send feeds the sub.\n\n"
        "The steps at the bottom play it as a pattern, in time with your project or from the Play button. The slider under a step is its velocity. A weight that falls lands on its step. A preset brings its own pattern into the letter on show: Edit, Undo gives you yours back and keeps the sound.";

    juce::String num (int i) { return juce::String (i).paddedLeft ('0', 2); }
    juce::String noteName (int n) { return juce::MidiMessage::getMidiNoteName (n, true, true, 3); }
    const char* const kGrowlWords[4] = { "pushed from below", "between two magnets", "switched on and off", "torn in two" };
    const char* const kShortHang[6] = { "Iron", "Bell", "Bone", "Glass", "Two", "Three" };
    float easeTo (float dt, float rate) { return 1.0f - std::exp (-dt * rate); }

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

juce::AudioProcessorEditor* DeadfallTraits::createEditor (sk::SkProcessorBase& p)
{
    deadfallPalette();
    return sk::rite::makeEditor<DeadfallEditor> (static_cast<DeadfallProcessor&> (p));
}

//==============================================================================
void DeadfallSprites::build (float pixelsPerUnit)
{
    px = pixelsPerUnit; parts.clear();
    const float r = px / art::kPx;
    for (int s = 0; s < art::kNumSheets; ++s)
    {
        int size = 0; const char* data = DeadfallAssets::getNamedResource (("deadfall_" + juce::String (s) + "_png").toRawUTF8(), size);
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

const DeadfallSprites::Part* DeadfallSprites::find (const juce::String& name) const
{
    const auto it = parts.find (name.toStdString());
    return it == parts.end() ? nullptr : &it->second;
}

//==============================================================================
DeadfallStage::DeadfallStage (DeadfallProcessor& p, DeadfallEditor& e) : Stage (p), typed (p), ed (e)
{
    setOpaque (true);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    wave.assign (2400, 0.0f);
    followPattern();
    octave = juce::jlimit (0, 5, (int) p.state->state.getProperty ("octave", 0));
    const auto& t = p.engineForUi().motionTrace(); at = t.at.load(); evAt = t.evAt.load();
    clock.startTimerHz (60);
}

DeadfallStage::~DeadfallStage()
{
    clock.stopTimer();
    if (held.kind == weight && dragging) typed.postEvent (Dsp::evLetGo);
    if (held.kind == key || offIn > 0) typed.postEvent (Dsp::evOff, (float) (held.kind == key ? 24 + 12 * octave + keyDown : offNote));
}

// a window opened, a preset or a project: the key is the pattern's, and the preset's own while there is no pattern
void DeadfallStage::followPattern()
{
    const auto& pat = typed.engineForUi().pattern();
    lastNote = pat.empty() ? presetExtra (typed.getPresetIndex()).note : pat.note.load();
}

int DeadfallStage::irons() const { const int h = juce::roundToInt (param (pHang)); return h == 4 ? 2 : h == 5 ? 3 : 1; }

float DeadfallStage::decayPos() const
{
    return juce::jlimit (0.0f, 1.0f, std::log (juce::jmax (0.12f, param (pDecay)) / 0.12f) / std::log (4.0f / 0.12f));
}

void DeadfallStage::strike (float velocity, int note)
{
    lastNote = note;
    typed.postEvent (Dsp::evStrike, (float) note, velocity);
}

void DeadfallStage::strikeAndLeave (float velocity)
{
    if (offIn > 0) typed.postEvent (Dsp::evOff, (float) offNote);
    strike (velocity, lastNote);
    offNote = lastNote; offIn = param (pHold) > 0.5f ? 84 : 12;
}

//------------------------------------------------------------------------------ what the engine did since the last frame
void DeadfallStage::readTrace()
{
    const auto& t = typed.engineForUi().motionTrace();
    const auto now = t.at.load (std::memory_order_acquire), ev = t.evAt.load (std::memory_order_acquire);
    if (now - at > (std::uint32_t) Trace::kSteps / 2) at = now - juce::jmin<std::uint32_t> (now, 200);          // (the window was closed, or the host slept)
    if (ev - evAt > 32) evAt = ev - juce::jmin<std::uint32_t> (ev, 8);
    for (; evAt != ev; ++evAt)
    {
        const auto q = evAt % Trace::kEvents; const int kind = t.evKind[q].load (std::memory_order_relaxed); const float v = t.evValue[q].load (std::memory_order_relaxed);
        if (kind == 0)
        {
            landed = false; started = true; hitStep = t.evStep[q].load (std::memory_order_relaxed); nUps = 0; waveOn = 1.0f; keyFlash = -1;
            const int go = juce::roundToInt (param (pLetGo));
            if (go == 0 || go == 2) { hamA = 0.0f; hamV = 60.0f; if (sk::motion::on()) burst (sparks, 14, -0.75f, 4.4f, v, false); }
            const int k = view.note - 24 - 12 * octave; if (k >= 0 && k < 13) { keyFlash = k; keyFlashT = 0.14f; }
        }
        else if (kind == 2)
        {
            if (view.motion == falling) landed = true;
            const bool big = v > 0.25f, wet = juce::roundToInt (param (pOver)) == water;
            if (big) { shake = juce::jmin (1.0f, v * 1.2f); boom = 1.0f; }
            flash = juce::jmax (flash, juce::jmin (1.0f, v * 1.4f));
            if (sk::motion::on())
            {
                if (wet) burst (drops, big ? 40 : 9, 0.0f, floorTop(), juce::jmin (1.0f, v), true);
                else if (juce::roundToInt (param (pOver)) != skin) burst (dust, big ? 30 : 5, 0.0f, floorTop(), juce::jmin (1.0f, v), true);
                if (juce::roundToInt (param (pHang)) == glass && big) burst (drops, 26, 0.0f, floorTop() + 0.4f, 1.0f, true);
            }
        }
        else if (kind == 3) { landed = false; waveOn = 1.0f; }
    }
    float peak = 0.0f;
    for (; at != now; ++at)
    {
        const auto q = at % Trace::kSteps; const float x = t.x[0][q].load (std::memory_order_relaxed), w = t.wave[q].load (std::memory_order_relaxed);
        if (lastX < 0.0f && x >= 0.0f) { if (nUps == 4) { std::rotate (ups.begin(), ups.begin() + 1, ups.end()); --nUps; } ups[(size_t) nUps++] = at; }
        speed = std::abs (x - lastX); lastX = x; peak = juce::jmax (peak, std::abs (w));
        if (waveOn > 0.003f) { wave[(size_t) waveAt] = w; waveAt = (waveAt + 1) % (int) wave.size(); }
    }
    waveOn = juce::jmax (peak, waveOn * 0.97f); energy = juce::jmax (peak, energy * 0.8f); if (energy < 0.0005f) energy = 0.0f;
}

// where each weight is drawn (z above its place at rest)
void DeadfallStage::shown (float dt, float* z)
{
    const auto& t = typed.engineForUi().motionTrace(); const int n = irons();
    auto pos = [&t] (std::uint32_t step, int c) { return t.x[c][step % Trace::kSteps].load (std::memory_order_relaxed); };
    const std::uint32_t end = at > 0 ? at - 1 : 0;
    if (view.motion == grabbed) { for (int q = 0; q < n; ++q) z[q] = -pos (end, q) * kSw; lifted = 0.0f; return; }
    if (view.motion == dfl::held || view.motion == falling)
    {
        const float rest = floorTop() - footRest(), u = juce::jlimit (0.0f, 1.0f, -pos (end, 0) / juce::jmax (0.01f, view.height)), go = rest + (topLift() - rest) * (juce::roundToInt (param (pLetGo)) == 4 ? u * 0.55f : u);
        lifted += (go - lifted) * (view.motion == dfl::held ? easeTo (dt, 14.0f) : 1.0f);
        z[0] = z[1] = z[2] = lifted; return;
    }
    if (view.motion == 4) { liftV = juce::jmin (1.0f, liftV + dt * 1.5f); lifted = topLift() * liftV * liftV; }
    else { liftV = 0.0f; lifted *= std::exp (-dt * 9.0f); if (std::abs (lifted) < 0.002f) lifted = 0.0f; }
    double step = end;
    if (slow && started)
    {
        if (slowHit != hitStep) { slowHit = hitStep; slowT = 0.0f; }
        slowT += dt; step = hitStep + (double) slowT * Dsp::kStepRate / 8.0;
    }
    else
    {
        phase = std::fmod (phase + dt * 5.2f, 1.0f);
        if (nUps >= 2) { const auto a = ups[(size_t) nUps - 2], b = ups[(size_t) nUps - 1]; if (end - b < 4 * (b - a)) step = a + (double) (b - a) * phase; }
    }
    step = juce::jlimit ((double) (end > Trace::kSteps - 64u ? end - (Trace::kSteps - 64u) : 0u), (double) end, step);
    const auto a = (std::uint32_t) step; const float f = (float) (step - a);
    for (int q = 0; q < n; ++q) z[q] = lifted - juce::jlimit (-1.6f, 1.8f, pos (a, q) * (1.0f - f) + pos (juce::jmin (a + 1, end), q) * f) * kSw;
}

void DeadfallStage::burst (std::vector<Bit>& to, int n, float x, float z, float v, bool isDust)
{
    for (int i = 0; i < n && to.size() < 160; ++i)
    {
        const float a = rng.nextFloat() * kTwoPi, s = (isDust ? 1.4f + rng.nextFloat() * 3.0f : 2.0f + rng.nextFloat() * 5.0f) * (0.4f + v);
        to.push_back ({ x + (isDust ? 1.1f * std::sin (a) : 0.0f), isDust ? -1.1f * std::cos (a) : -0.4f, z, std::sin (a) * s, -std::cos (a) * s * 0.6f,
                        (isDust ? 1.4f + rng.nextFloat() * 3.8f : rng.nextFloat() * 5.0f) * (0.4f + v), 1.0f, isDust ? 1.4f + rng.nextFloat() * 3.3f : 1.4f });
    }
}

//------------------------------------------------------------------------------ sixty times a second while something moves
void DeadfallStage::frameTick()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    const float dt = juce::jlimit (0.004f, 0.05f, lastMs > 0.0 ? (float) (now - lastMs) * 0.001f : 0.016f); lastMs = now;
    time += dt; update (dt);
}

void DeadfallStage::update (float dt)
{
    if (offIn > 0 && --offIn == 0) typed.postEvent (Dsp::evOff, (float) offNote);
    if (typed.copyView (view)) haveView = true;
    const auto before = at; readTrace();
    if (settle > 0 && --settle == 0) dirty = true;

    // the hammer: drawn back while the weight is up, ready beside it otherwise
    const bool up = view.motion == dfl::held || view.motion == 4 || view.motion == grabbed || (view.motion == falling && ! landed);
    const float want = up ? 18.0f : 7.0f, wasA = hamA;
    if (hamPull >= 0.0f) hamA += (7.0f + hamPull * 11.0f - hamA) * easeTo (dt, 25.0f);
    else { hamV += (want - hamA) * 420.0f * dt; hamV *= std::exp (-dt * 13.0f); hamA = juce::jlimit (0.0f, 18.0f, hamA + hamV * dt); if (std::abs (want - hamA) < 0.05f && std::abs (hamV) < 0.5f) { hamA = want; hamV = 0.0f; } }

    shake *= std::exp (-dt * 7.0f); if (shake < 0.02f) shake = 0.0f;
    flash *= std::exp (-dt * 6.0f); if (flash < 0.02f) flash = 0.0f;
    boom = juce::jmax (0.0f, boom - dt * 1.4f); tagT = juce::jmax (0.0f, tagT - dt); keyFlashT = juce::jmax (0.0f, keyFlashT - dt);
    const float go = param (pLetGo) > 0.5f ? (view.motion == dfl::held ? 0.35f + 0.6f * juce::jmin (1.0f, view.hum * 1.5f) : view.motion == 4 ? 0.3f + 0.6f * liftV : 0.16f) : 0.0f;
    const float wasGlow = glowUp; glowUp += (go - glowUp) * easeTo (dt, 12.0f);
    float keys = 0.0f;
    for (int i = 0; i < 13; ++i) { const float w = i == keyDown || (i == keyFlash && keyFlashT > 0.0f) ? 2.0f : 0.0f, d = w - keyV[(size_t) i]; keyV[(size_t) i] = std::abs (d) < 0.02f ? w : keyV[(size_t) i] + d * easeTo (dt, w > 0.0f ? 60.0f : 14.0f); keys += std::abs (d); }
    auto fly = [dt] (std::vector<Bit>& b, float fade, bool sinks)
    {
        for (size_t i = b.size(); i-- > 0;)
        {
            auto& q = b[i]; q.vz -= 11.0f * dt; q.x += q.vx * dt; q.y += q.vy * dt; q.z += q.vz * dt; q.life -= dt * fade;
            if (q.life <= 0.0f || (sinks && q.z < art::kDeck)) { b[i] = b.back(); b.pop_back(); continue; }
            if (q.z < art::kDeck) { q.z = art::kDeck; q.vz *= -0.3f; q.vx *= 0.5f; q.vy *= 0.5f; }
        }
    };
    fly (dust, 1.1f, false); fly (drops, 1.3f, true); fly (sparks, 3.2f, false);

    // still: nothing is drawn, so an idle window costs nothing
    float sum = 0.0f; for (int i : { pFloor, pGrowl, pDecay, pHang, pOver, pLetGo, pGrowlKind, pHold }) sum = sum * 1.7f + param (i);
    static_assert (kNumParams > pGrowlKind, "");
    const bool moving = (before != at && energy > 0.0f) || view.motion != 0 || shake + flash + boom + tagT + keys > 0.0f || std::abs (hamA - wasA) > 0.001f || std::abs (glowUp - wasGlow) > 0.002f
                      || ! dust.empty() || ! drops.empty() || ! sparks.empty() || std::abs (lifted) > 0.0f || (param (pGrowl) > 1.0f && energy > 0.0f) || sum != lastSum || (slow && started && slowT < 6.0f);
    lastSum = sum;
    if (moving || dirty || ! quietShown)
    {
        frameDt = dt; stale = true; quietShown = ! moving;
        // (two pieces, so that the dials beside the frame are not drawn again)
        repaint (juce::Rectangle<int> (145 - kArea.getX(), 0, 270, 180)); repaint (juce::Rectangle<int> (0, 172, kArea.getWidth(), kArea.getHeight() - 172));
        if (dirty) repaint();
    }
}

//------------------------------------------------------------------------------ drawing
juce::Rectangle<float> DeadfallStage::partBounds (const juce::String& name, float dx, float dy) const
{
    for (const auto& q : art::kSprites)
        if (name == q.name)
        {
            const float f = kU / art::kPx;
            return { ((float) q.ox - art::kW * 0.5f) * f + kX + dx, ((float) q.oy - art::kH * 0.5f) * f + kY + dy, (float) q.w * f, (float) q.h * f };
        }
    return {};
}

void DeadfallStage::put (juce::Graphics& g, const juce::String& name, float dx, float dy)
{
    if (const auto* p = sprites.find (name))
    {
        const float r = sprites.scale() / art::kPx, ox = (kX - (float) kArea.getX()) * physNow - art::kW * 0.5f * r, oy = (kY - (float) kArea.getY()) * physNow - art::kH * 0.5f * r;
        g.drawImageAt (p->image, juce::roundToInt (ox) + p->x + juce::roundToInt (dx * physNow) + shift.x, juce::roundToInt (oy) + p->y + juce::roundToInt (dy * physNow) + shift.y);
    }
}

void DeadfallStage::paint (juce::Graphics& g)
{
    const float phys = juce::jmax (0.5f, g.getInternalContext().getPhysicalPixelScaleFactor());
    if (! backdrop.isValid() || dirty || (std::abs (phys - physNow) > 0.001f && std::abs (phys - wantPhys) > 0.001f))
    {
        if (! backdrop.isValid() || dirty)
        {
            // the window's own background behind the machine, and the tower that never moves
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

void DeadfallStage::render (float phys)
{
    const float dt = frameDt; frameDt = 0.0f; const bool calm = ! sk::motion::on();
    const float sh = calm ? 0.0f : shake * shake * 4.0f * phys;
    shift = { juce::roundToInt (std::sin ((float) time * 90.0f) * sh), juce::roundToInt (std::cos ((float) time * 110.0f) * sh) };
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
    const auto& P = sk::rite::screenPal(); const float zp = -kU * 0.8660254f;

    draw2 ([&] { ed.drawRunes (g, kArea.toFloat()); });

    // the wave, cut into the ring
    draw2 ([&]
    {
        const int RN = (int) wave.size(), N = 1200; const float B0 = kPiF * 0.98f; juce::Path p; const float r0 = 3.56f;
        if (started)
            for (int c = 0; c < 10; ++c)
            {
                p.clear(); bool begun = false;
                for (int i = c * N / 10; i <= (c + 1) * N / 10 && i < N; ++i)
                {
                    const int a = ((waveAt - 1 - 2 * i) % RN + RN) % RN, b = (a + RN - 1) % RN; const float v = std::abs (wave[(size_t) a]) > std::abs (wave[(size_t) b]) ? wave[(size_t) a] : wave[(size_t) b];
                    const auto q = polar (r0 + 0.5f * juce::jlimit (-1.0f, 1.0f, v), B0 - (float) i / (float) N * 1.93f * kPiF, art::kDeck + 0.03f);
                    if (! begun) { p.startNewSubPath (q); begun = true; } else p.lineTo (q);
                }
                const float age = (float) c / 10.0f; g.setColour (juce::Colour::fromFloatRGBA (1.0f, 0.59f - 0.16f * age, 0.35f - 0.12f * age, 1.0f - age * 0.72f)); g.strokePath (p, juce::PathStrokeType (1.45f));
            }
        if (energy > 0.01f) glow (g, polar (r0 + 0.5f * juce::jlimit (-1.0f, 1.0f, wave[(size_t) ((waveAt + RN - 1) % RN)]), B0, art::kDeck + 0.03f), 14.0f, juce::Colour (0xffffbe82), 0.9f);
        if (boom > 0.0f)
        {
            const float r = 1.6f + (1.0f - boom) * 3.2f; const auto c = polar (0.0f, 0.0f, art::kDeck + 0.05f);
            g.setColour ((juce::roundToInt (param (pOver)) == water ? juce::Colour (0xff82c8f0) : juce::Colour (0xffffb26e)).withAlpha (boom * 0.8f)); g.drawEllipse (c.x - r * kU, c.y - r * kU * 0.5f, 2.0f * r * kU, r * kU, 0.9f + 4.3f * boom);
        }
    });

    put (g, "frameB");
    const auto rg = num (juce::roundToInt (param (pGrowl) * 0.08f)); const float fl = floorTop(), floorY = sy (0.0f, fl); const int gd = juce::roundToInt (param (pOver)), hang = juce::roundToInt (param (pHang)), n = irons();
    put (g, "ringB_" + rg);
    { const float u = (fl - art::kFloorLow) / (art::kWeightFoot - art::kFloorLow); const int fr = juce::roundToInt (juce::jlimit (0.0f, 1.0f, u) * 8.0f); put (g, "slab" + juce::String (gd) + "_" + num (fr)); }
    float z[3] = { 0, 0, 0 }; shown (dt, z);
    top = sy (0.0f, art::kWeightTop + z[0]); foot = sy (0.0f, footRest() + z[n - 1]);
    draw2 ([&]
    {
        if (gd == water && energy > 0.01f) for (int k = 0; k < 3; ++k) { const float e = std::fmod ((float) time / 1.5f + (float) k / 3.0f, 1.0f), r = e * 1.12f * kU; g.setColour (juce::Colour (0xffc8ebfa).withAlpha (juce::jmin (1.0f, 0.12f + energy * 0.8f) * (1.0f - e))); g.drawEllipse (kX - r, floorY + 1.7f - r * 0.5f, 2.0f * r, r, 1.0f); }
        if (gd == skin && energy > 0.03f) for (int k = 1; k < 4; ++k) { const float r = (float) k * 0.32f * kU, yy = floorY + std::sin ((float) time * 50.0f + (float) k) * energy * 2.6f; g.setColour (juce::Colour (0xff784628).withAlpha (juce::jmin (1.0f, energy * 0.6f))); g.drawEllipse (kX - r, yy - r * 0.5f, 2.0f * r, r, 1.0f); }
        if (flash > 0.02f) { juce::Graphics::ScopedSaveState s (g); g.addTransform (juce::AffineTransform::scale (1.0f, 0.5f, kX, floorY)); glow (g, { kX, floorY }, 64.0f, gd == water ? juce::Colour (0xff8cd2fa) : juce::Colour (0xffffa055), flash); }
        const float hgt = juce::jlimit (0.0f, 1.0f, (footRest() + z[n - 1] - fl) / 3.0f), r = (0.92f - 0.25f * hgt) * kU; g.setColour (juce::Colour (0xff0c0816).withAlpha (0.5f - 0.32f * hgt)); g.fillEllipse (kX - r, floorY - r * 0.5f, 2.0f * r, r);
    });

    if (n == 1) put (g, "weight" + juce::String (juce::jlimit (0, 3, hang)), 0.0f, zp * z[0]);
    else for (int q = n - 1; q >= 0; --q) { put (g, "small", 0.0f, zp * (z[q] - (float) q * kIron)); if (q > 0) put (g, "link", 0.0f, zp * (z[q - 1] - (float) (q - 1) * kIron)); }
    {   // the spring: the nearest of 37 pictures, stretched the last little way so that it always meets its two cups
        const float L = juce::jlimit (0.3f, 4.3f, art::kSpringRest - z[0]); const int f = juce::roundToInt ((L - 0.3f) / 4.0f * 36.0f); const float sL = 0.3f + 4.0f * (float) f / 36.0f;
        juce::Graphics::ScopedSaveState s (g); const float y0 = (sy (0.0f, art::kMagnet - 0.09f) - (float) kArea.getY()) * phys + (float) shift.y;
        if (std::abs (L / sL - 1.0f) > 0.002f) g.addTransform (juce::AffineTransform::scale (1.0f, L / sL, 0.0f, y0));
        put (g, "spring_" + num (f));
    }
    if (n == 1) put (g, "cupF", 0.0f, zp * z[0]);
    put (g, "crown");
    draw2 ([&]
    {
        if (glowUp > 0.01f)
        {
            glow (g, { kX, sy (0.0f, 7.75f) }, 71.0f, juce::Colour (0xff64e1cd), glowUp * 0.55f);
            if (view.motion == dfl::held || view.motion == 4)
            {
                g.setColour (juce::Colour (0xff96f5e1).withAlpha (juce::jmin (1.0f, glowUp * 0.8f)));
                for (int i = -3; i <= 3; ++i) if (i != 0) { const float w = (float) i * 8.7f, a = sy (0.0f, art::kMagnet), b = top + 21.0f, j = calm ? 0.0f : std::sin ((float) time * 20.0f + (float) i) * 2.6f; juce::Path p; p.startNewSubPath (kX + w * 0.8f, a); p.quadraticTo (kX + w * 2.4f + j, (a + b) * 0.5f, kX + w * 1.2f, b); g.strokePath (p, juce::PathStrokeType (1.0f)); }
            }
        }
    });
    put (g, "ringF_" + rg);
    const float gp = gap();
    draw2 ([&]
    {
        const float gr = param (pGrowl) * 0.01f;
        if (gr > 0.02f && energy > 0.005f)
            for (int k = 0; k < 3; ++k) { const float e = std::fmod ((float) time / 0.7f + (float) k / 3.0f, 1.0f), r = (1.5f - e * 0.3f) * kU, y = sy (0.0f, art::kDeck + 0.5f + 1.02f * gr + e * 0.8f); g.setColour ((juce::roundToInt (param (pGrowlKind)) == 3 ? juce::Colour (0xffff7896) : juce::Colour (0xffaabeff)).withAlpha (juce::jmin (0.8f, 0.12f + energy * 0.9f) * gr * (1.0f - e))); g.drawEllipse (kX - r, y - r * 0.5f, 2.0f * r, r, 1.2f); }
    });
    put (g, "brakeL", -gp, gp * 0.115f); put (g, "brakeR", gp, -gp * 0.115f);
    draw2 ([&]
    {
        const float hl = param (pHold) * 0.01f * juce::jmin (1.0f, energy * 2.0f), a = juce::jmax (juce::jlimit (0.0f, 1.0f, speed * 9.0f) * (1.0f - decayPos() * 0.8f) * juce::jmin (1.0f, energy * 6.0f), hl);
        if (a > 0.02f)
        {
            g.setColour ((hl > 0.1f ? juce::Colour (0xffffbe78) : juce::Colour (0xff82f0d7)).withAlpha (juce::jmin (1.0f, a)));
            for (int s = -1; s <= 1; s += 2) for (int i = -1; i <= 1; ++i) { const float f = (float) s, y = sy (0.0f, 3.8f) - f * 5.2f + (float) i * 11.3f, j = calm ? 0.0f : std::sin ((float) time * 30.0f + (float) (i * 2 + s)) * 4.3f * hl; juce::Path p; p.startNewSubPath (sx (f * 0.95f), y); p.quadraticTo (sx (f * 1.1f) + f * gp * 0.5f, y + (float) i * 6.0f + j, sx (f * 1.15f) + f * gp, y); g.strokePath (p, juce::PathStrokeType (1.2f + hl)); }
        }
    });
    put (g, "hammer_" + num (juce::roundToInt (hamA)));
    put (g, "frameF");
    draw2 ([&]
    {
        for (const auto& q : dust) { const float x = sx (q.x), y = sy (q.y, q.z), s = q.size; juce::Path p; p.addQuadrilateral (x - s, y, x, y - s, x + s, y + s * 0.3f, x, y + s * 0.8f); g.setColour (kChip.withAlpha (juce::jmin (1.0f, q.life * 1.6f))); g.fillPath (p); g.setColour (kInkLine.withAlpha (juce::jmax (0.0f, q.life))); g.strokePath (p, juce::PathStrokeType (0.7f)); }
        for (const auto& q : drops) { g.setColour (kWater.withAlpha (juce::jlimit (0.0f, 1.0f, q.life))); g.fillEllipse (sx (q.x) - q.size * 0.5f, sy (q.y, q.z) - q.size * 0.85f, q.size, q.size * 1.7f); }
        for (const auto& q : sparks) { const float x = sx (q.x), y = sy (q.y, q.z); g.setColour (kSpark.withAlpha (juce::jlimit (0.0f, 1.0f, q.life))); g.drawLine (x, y, x - q.vx * 1.7f, y + q.vz * 1.7f, 1.5f); }
    });
    {   // the keys, the far ones first
        std::array<int, 13> order; for (int i = 0; i < 13; ++i) order[(size_t) i] = i;
        std::sort (order.begin(), order.end(), [] (int a, int b) { const float x = std::abs (art::kKeys[a].angle), y = std::abs (art::kKeys[b].angle); return x > y || (juce::exactlyEqual (x, y) && a < b); });
        for (int i : order) { const int note = art::kKeys[i].note; put (g, "key" + num (note) + "_" + juce::String (juce::roundToInt (keyV[(size_t) note]))); }
    }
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
DeadfallStage::Hit DeadfallStage::hitAt (juce::Point<float> p) const
{
    for (int black = 1; black >= 0; --black)
        for (const auto& k : art::kKeys)
            if (k.black == (black == 1) && partBounds ("key" + num (k.note) + "_0").expanded (black ? 3.0f : 1.0f).contains (p)) return { key, k.note };
    if (std::abs (p.x - kX) < 40.0f && p.y > top - 7.0f && p.y < foot + 7.0f) return { weight, 0 };
    if (partBounds ("hammer_" + num (juce::roundToInt (hamA))).expanded (4.0f).contains (p) && p.y < sy (0.0f, 4.1f)) return { hammer, 0 };
    for (int s = -1; s <= 1; s += 2) if (partBounds (s < 0 ? "brakeL" : "brakeR", (float) s * gap(), -(float) s * gap() * 0.115f).expanded (4.0f).contains (p)) return { brake, s };
    if (std::hypot ((p.x - kX) / 49.0f, (p.y - sy (0.0f, floorTop())) / 24.0f) < 1.0f) return { floorPart, 0 };
    if (std::abs (p.x - kX) < 70.0f && std::abs (p.y - sy (-0.6f, 2.0f + param (pGrowl) * 0.01f)) < 40.0f) return { ring, 0 };
    if (std::hypot (p.x - kX, p.y - sy (0.0f, 7.9f)) < 42.0f) return { crown, 0 };
    return {};
}

bool DeadfallStage::hitTest (int x, int y) { return held.kind != nothing || hitAt (juce::Point<int> (x, y).toFloat() + kArea.getPosition().toFloat()).kind != nothing; }

void DeadfallStage::say (Hit h, juce::Point<float> p)
{
    auto show = [this] (const juce::String& a, int i) { tagName = a; tagValue = skc::formatValue (proc.info (i), param (i)); };
    switch (h.kind)
    {
        case key:       tagName = "Note"; tagValue = noteName (24 + 12 * octave + h.index); break;
        case weight:    show ("Weight", pHang); break;
        case hammer:    tagName = "Hammer"; tagValue = held.kind == hammer ? juce::String (juce::roundToInt (pulled * 100.0f)) + " %" : juce::String(); break;
        case brake:     show ("Decay", pDecay); break;
        case floorPart: show (kOverNames[juce::jlimit (0, 3, juce::roundToInt (param (pOver)))], pFloor); if (param (pFloor) < 2.0f) tagValue = "Off"; break;
        case ring:      show (juce::String ("Growl, ") + kGrowlWords[juce::jlimit (0, 3, juce::roundToInt (param (pGrowlKind)))], pGrowl); break;
        case crown:     show ("Fall", pLetGo); break;
        default:        return;
    }
    tagAt = p; tagT = 1.3f;
}

void DeadfallStage::stageDown (juce::Point<float> lp, const juce::MouseEvent& e)
{
    const auto p = lp + kArea.getPosition().toFloat(); held = hitAt (p); from = last = p; moved = 0.0f; dragging = false;
    if (e.mods.isPopupMenu() && held.kind != nothing)
    {
        const int i = held.kind == brake ? (int) pDecay : held.kind == floorPart ? (int) pFloor : held.kind == ring ? (int) pGrowl : -1;
        if (i >= 0) resetParam (i);
        say (held, p); held = {}; return;
    }
    switch (held.kind)
    {
        case key:       keyDown = held.index; strike (1.0f, 24 + 12 * octave + keyDown); ed.keyPicked (lastNote); break;
        case hammer:    hamPull = 0.0f; pulled = 0.3f; break;
        case brake:     dragBegin (pDecay); break;
        case floorPart: dragBegin (pFloor); break;
        case ring:      dragBegin (pGrowl); break;
        case crown:     break;                                 // (its list opens when the mouse is let go)
        default: break;
    }
    say (held, p);
}

void DeadfallStage::stageDrag (juce::Point<float> lp, const juce::MouseEvent&)
{
    const auto p = lp + kArea.getPosition().toFloat(), d = p - last; last = p; moved += std::abs (d.x) + std::abs (d.y);
    auto turn = [this] (int i, float amount) { const auto& in = proc.info (i); if (auto* q = proc.state->getParameter (in.id)) dragSet (q->convertFrom0to1 (juce::jlimit (0.0f, 1.0f, q->convertTo0to1 (param (i)) + amount))); };
    switch (held.kind)
    {
        case key: { const auto h = hitAt (p); if (h.kind == key && h.index != keyDown) { const int was = keyDown; keyDown = h.index; held = h; strike (1.0f, 24 + 12 * octave + keyDown); ed.keyPicked (lastNote); typed.postEvent (Dsp::evOff, (float) (24 + 12 * octave + was)); } break; }
        case hammer: hamPull = juce::jlimit (0.0f, 1.0f, (from.y - p.y) / 78.0f); pulled = 0.3f + 0.7f * hamPull; break;
        case brake: { const float u = juce::jlimit (0.0f, 1.0f, decayPos() + d.x * (float) held.index / (0.92f * kU)); dragSet (0.12f * std::pow (4.0f / 0.12f, u)); break; }
        case floorPart: turn (pFloor, -d.y / ((footRest() - art::kFloorLow) * kU * 0.8660254f)); break;
        case ring: if (moved > 4.0f) turn (pGrowl, -d.y / 38.0f); break;
        case weight:
            if (moved > 5.0f) { dragging = true; grabZ = juce::jlimit (-(footRest() - floorTop()), topLift(), -(p.y - from.y) / (kU * 0.8660254f)); typed.postEvent (Dsp::evGrab, -grabZ / kSw); }
            break;
        default: break;
    }
    say (held, p);
}

void DeadfallStage::stageUp (juce::Point<float> lp, const juce::MouseEvent&)
{
    const auto was = held; held = {};
    switch (was.kind)
    {
        case key:    typed.postEvent (Dsp::evOff, (float) (24 + 12 * octave + keyDown)); keyDown = -1; break;
        case hammer: { const float v = pulled; hamPull = -1.0f; strikeAndLeave (v); break; }
        case brake: case floorPart: dragEnd(); break;
        case crown:  if (moved < 6.0f) ed.openFall(); break;
        case ring:
            dragEnd();
            if (moved < 5.0f) ed.openGrowl();
            break;
        case weight:
            if (! dragging) { strikeAndLeave(); break; }
            typed.postEvent (Dsp::evLetGo); waveOn = 1.0f; started = true; hitStep = at; nUps = 0;
            if (grabZ > topLift() - 0.35f) { if (param (pLetGo) < 0.5f) setParam (pLetGo, 1.0f); strikeAndLeave(); }      // left on the magnet
            break;
        default: break;
    }
    dragging = false;
}

void DeadfallStage::stageMove (juce::Point<float> lp)
{
    const auto p = lp + kArea.getPosition().toFloat(); const auto h = hitAt (p);
    setMouseCursor (h.kind == brake ? juce::MouseCursor::LeftRightResizeCursor : h.kind == floorPart || h.kind == ring ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::PointingHandCursor);
    if (! (h == hover)) { hover = h; if (h.kind != key) say (h, p); }
}

void DeadfallStage::stageWheel (juce::Point<float> lp, const juce::MouseWheelDetails& w)
{
    const auto p = lp + kArea.getPosition().toFloat(); const auto h = hitAt (p); const float d = w.isReversed ? -w.deltaY : w.deltaY;
    if (h.kind == key && held.kind == nothing && std::abs (d) > 0.02f)
    {
        const auto now = juce::Time::getMillisecondCounter(); if (now - lastWheel < 180) return; lastWheel = now;
        octave = juce::jlimit (0, 5, octave + (d > 0.0f ? 1 : -1)); proc.state->state.setProperty ("octave", octave, nullptr);
        tagName = "Octave"; tagValue = noteName (24 + 12 * octave) + " to " + noteName (36 + 12 * octave); tagAt = p; tagT = 1.6f; return;
    }
    const int i = h.kind == brake ? (int) pDecay : h.kind == floorPart ? (int) pFloor : h.kind == ring ? (int) pGrowl : -1;
    if (i < 0) return;
    if (auto* q = proc.state->getParameter (proc.info (i).id)) { q->beginChangeGesture(); q->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, q->getValue() + (d > 0.0f ? 0.03f : -0.03f))); q->endChangeGesture(); }
    say (h, p);
}

//==============================================================================
void DeadfallEditor::Runes::timerCallback()
{
    // (only the runes are drawn again, and only while there is sound)
    const float lv = juce::jmin (1.0f, std::sqrt (proc.envAgo (0.0f, true)) * 1.7f), was = level;
    level += (lv - level) * (lv > level ? 0.6f : 0.12f); if (level < 0.004f) level = 0.0f;
    if (level > 0.0f || was > 0.0f)
        for (int i = 0; i < 24; ++i) { const float a = kTwoPi * ((float) i + 0.5f) / 24.0f; const auto c = sk::rite::onCircle ({ 280.0f, 269.6f }, 237.4f, a); repaint (juce::Rectangle<float> (26.0f, 26.0f).withCentre (c).toNearestInt()); }
}

void DeadfallEditor::drawRunes (juce::Graphics& g, juce::Rectangle<float> area) const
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
DeadfallEditor::DeadfallEditor (DeadfallProcessor& p)
    : Editor (p, { "Deadfall", kAbout, drawMark, 560, kHeight, {}, {}, false, 0, "a falling weight that drums", true, kStripY }), typed (p), runes (p, *this), stage (p, *this), strip (p, p.engineForUi().pattern())
{
    setStage (stage);
    addAndMakeVisible (runes); runes.toBack();

    addAndMakeVisible (strip); strip.noteName = noteName;
    // the pattern as MIDI: a falling weight's notes start as early as its fall, so that they land on their steps
    {
        auto lead = [this] { float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = typed.getParam (i); return midiLead (v, typed.hostBpm.load()); };
        strip.midiLead = lead; strip.midiEdit = [lead] (sk::steps::Hit& h) { midiEdit (h, lead()); };
        strip.midiTip = "With a falling weight its notes start early, so that they land on their steps: loop it.";
    }
    strip.ownPattern = [this] { showOff (typed.engineForUi().pattern(), juce::jlimit (0, kNumPresets - 1, typed.getPresetIndex())); };
    for (int i = 0; i < kNumPresets; ++i) strip.patternNames.add (presets()[(size_t) i].name);
    strip.patternOf = [this] (int i) { showOff (typed.engineForUi().pattern(), i); };

    // two pages of ten dials round the machine, where the rites have theirs
    auto place = [this] (int side, int row, int i, const char* label) { static constexpr float x[2][5] = { { 94, 57, 43, 43, 50 }, { 466, 503, 517, 517, 510 } }, y[5] = { 106, 183, 263, 343, 423 }; auto* d = node (i, label, 0.0f); d->setBounds (juce::roundToInt (x[side][row]) - 42, juce::roundToInt (y[row]) - 33, 84, 84); return d; };
    onPage = { place (0, 0, pHammer, "Hammer"), place (0, 1, pDrop, "Drop"), place (0, 2, pSpring, "Spring"), place (0, 3, pDecay, "Decay"), place (0, 4, pFloor, "Floor"),
               place (1, 0, pGrowl, "Growl"), place (1, 1, pHold, "Hold"), place (1, 2, pEcho, "Echo"), place (1, 3, pDrive, "Drive"), place (1, 4, pYard, "Yard"),
               place (0, 0, pHeft, "Heft"), place (0, 1, pSettle, "Settle"), place (0, 2, pClick, "Ring"), place (0, 3, pFrame, "Timber"), place (0, 4, pRubble, "Rubble"),
               place (1, 0, pCoils, "Coils"), place (1, 1, pYardTime, "Yard length"), place (1, 2, pWidth, "Width"), place (1, 3, pVelocity, "Velocity"), place (1, 4, pTune, "Tune") };
    onPage[4]->labelFn = [this] { return juce::String (kOverNames[juce::jlimit (0, 3, juce::roundToInt (typed.getParam (pOver)))]); };

    auto pick = [this] (std::unique_ptr<sk::rite::Pick>& q, int i, const char* title) { q = std::make_unique<sk::rite::Pick> (typed, i, title); q->setTooltip (dfl::help (i)); addAndMakeVisible (*q); q->onPick = [this] { relabel(); stage.strikeAndLeave(); }; };
    pick (hang, pHang, "Hang"); pick (over, pOver, "Over"); pick (letGo, pLetGo, "Fall"); pick (growl, pGrowlKind, "Growl"); letGo->lit = true;
    over->onPick = [this] { if (typed.getParam (pFloor) < 30.0f && typed.getParam (pLetGo) < 0.5f) typed.setParamFromUi (pFloor, 74.0f); relabel(); stage.strikeAndLeave(); };
    growl->onPick = [this] { if (typed.getParam (pGrowl) < 30.0f) typed.setParamFromUi (pGrowl, 70.0f); relabel(); stage.strikeAndLeave(); };
    auto bar = [this] (std::unique_ptr<sk::rite::Bar>& q, int i, const char* title) { q = std::make_unique<sk::rite::Bar> (typed, i, title); q->setTooltip (dfl::help (i)); addAndMakeVisible (*q); q->onRelease = [this] { stage.strikeAndLeave(); }; };
    pick (voices, pVoices, ""); voices->show = [] (int i) { return juce::String (i == 0 ? "One voice" : "Four voices"); }; pick (lands, pFallSync, ""); lands->show = [] (int i) { return i == 0 ? juce::String ("Lands free") : "Lands " + juce::String (kFallNames[i]); };
    caught = std::make_unique<sk::rite::Pick> (typed, "", juce::StringArray { "Left moving", "Caught first" }, [this] { return typed.getParam (pCatch) > 0.5f ? 1 : 0; }, [this] (int i) { typed.setParamFromUi (pCatch, (float) i); });
    caught->setTooltip (dfl::help (pCatch)); addAndMakeVisible (*caught); caught->onPick = [this] { relabel(); stage.strikeAndLeave(); };
    hangPictures = std::make_unique<sk::rite::Sources> ("What hangs", hangSources(), drawHang, [this] { return juce::roundToInt (typed.getParam (pHang)); }, [this] (int i) { hang->choose (i); });
    overPictures = std::make_unique<sk::rite::Sources> ("What lies below", overSources(), drawOver, [this] { return juce::roundToInt (typed.getParam (pOver)); }, [this] (int i) { over->choose (i); });
    hang->opener = [this] { overPictures->setVisible (false); hangPictures->toggle (*this, { 18, 56, W - 36, stageRect.getBottom() - 56 }); }; hang->picture = drawHang;
    over->opener = [this] { hangPictures->setVisible (false); overPictures->toggle (*this, { 18, 56, W - 36, stageRect.getBottom() - 56 }); }; over->picture = drawOver;
    bar (fold, pFold, "Fold"); bar (clip, pClip, "Clip"); bar (cut, pLowCut, "Low cut"); cut->show = [] (float v) { return v < 15.5f ? juce::String ("Off") : skc::formatValue (kParams[pLowCut], v); };
    bar (glideBar, pGlide, "Glide"); bar (fallTime, pFallTime, "Free time"); addAndMakeVisible (tabs);
    cast = button ("Cast lots", [this] { castLots(); }); cast->setTooltip ("A new machine: what hangs, what lies below, the magnets and the knobs, drawn by lot and kept musical. Undo brings the last one back.");
    for (int i : { pHang, pOver, pLetGo, pGrowlKind, pFold, pClip, pLowCut, pVoices, pFallSync, pFallTime, pGlide, pCatch }) claimMain (i);

    for (int i : { pTakes, pVary }) setting (i);
    takesB = settingButton ("", [this] { const int n = option ("renderTakes", 8); sk::rite::openList (*takesB, { "1 take", "4 takes", "8 takes", "16 takes" }, n == 1 ? 0 : n == 4 ? 1 : n == 8 ? 2 : 3, [this] (int i) { static const int k[4] = { 1, 4, 8, 16 }; setOption ("renderTakes", k[i & 3]); }); });
    formatB = settingButton ("", [this] { sk::rite::openList (*formatB, { "The track's own", "Stereo", "5.1", "7.1" }, option ("renderFormat", 0), [this] (int i) { setOption ("renderFormat", i); }); });
    watchB = settingButton ("", [this] { sk::rite::openList (*watchB, { "Strobe", "Slow" }, stage.slow ? 1 : 0, [this] (int i) { stage.slow = i == 1; setOption ("watchSlow", stage.slow ? 1 : 0); }); });
    takesB->setTooltip ("How many takes the chip renders: 1, 4, 8 or 16."); formatB->setTooltip ("What the takes are rendered in: the track's own format, stereo, 5.1 or 7.1.");
    watchB->setTooltip ("A kick swings too fast to see. Strobe shows real positions picked so the eye can follow; Slow replays the last hit at an eighth of its speed.");
    stage.slow = option ("watchSlow", 0) != 0;
    setting (pVolume); setting (p.lfeParam(), "LFE send"); outputSettings();
    settingsPage();
    for (int i = 0; i < kNumDials; ++i) { setting (pRandom + i); for (const auto& k : nodes) if (k->param() == kDials[i]) k->scatter = pRandom + i; }
    listChoices();

    door.open (p, *this, { 18, 56, W - 36, 514 }, typed.engineForUi().pattern(), strip);
    addAndMakeVisible (chip);
    chip.files = [o = out] { std::lock_guard<std::mutex> g (o->m); return o->files; };
    chip.busy = [this] { return renderer.busy(); };
    chip.onDragged = [o = out] (const std::vector<juce::File>& f) { std::lock_guard<std::mutex> g (o->m); for (auto& q : f) o->kept.addIfNotAlreadyThere (q.getFullPathName()); };
    chip.onClick = [this] { renderTakes(); };
    chip.setTooltip ("Click to render takes of this sound (how many and in what format is under the gear). Then drag this into your project. Right-click to save copies or open the folder.");
    relabel(); showPage (0); resized();
   #ifdef SK_GRIMOIRE
    cast->gmFramed = true; chip.gmPrimary = true;
    enableLightMode ([this] { deadfallPalette(); stage.relight(); });
   #endif
}

DeadfallEditor::~DeadfallEditor()
{
    renderer.stop();
    std::lock_guard<std::mutex> g (out->m);
    for (auto& f : out->written) if (! out->kept.contains (f)) juce::File (f).deleteFile();
}

void DeadfallEditor::resized()
{
    stageR = stageRect;                                       // (the machine, the panels and the buttons stay where a Rite has them)
    Editor::resized();
    strip.setBounds (18, kStripY, W - 36, sk::steps::Strip::kHeight);
    stage.setBounds (DeadfallStage::kArea); runes.setBounds (getLocalBounds());
    if (cast != nullptr && cut != nullptr)
    {
        auto at = [] (int i, int y, int h) { return juce::Rectangle<int> (18 + i * 133, y, 125, h); }; const int y0 = stageRect.getBottom() + 8, y1 = y0 + 38, y2 = y1 + 41;
        voices->setBounds (18, y0, 96, 31); glideBar->setBounds (118, y0, 84, 31); lands->setBounds (206, y0, 104, 31);
        caught->setBounds (314, y0, 112, 31); fallTime->setBounds (314, y0, 112, 31); tabs.setBounds (430, y0, W - 18 - 430, 31);
        hang->setBounds (at (0, y1, 36)); over->setBounds (at (1, y1, 36)); letGo->setBounds (at (2, y1, 36)); cast->setBounds (at (3, y1, 36));
        growl->setBounds (at (0, y2, 28)); fold->setBounds (at (1, y2, 28)); clip->setBounds (at (2, y2, 28)); cut->setBounds (at (3, y2, 28));
    }
    chip.setBounds (W - 18 - 186, H - 76, 186, 28); door.setBounds (W - 18 - 186 - 92, H - 76, 86, 28);
}

void DeadfallEditor::paint (juce::Graphics& g)
{
    Editor::paint (g);
   #ifdef SK_GRIMOIRE
    return;   // (the rings: SkRite.h groundArt)
   #endif
    // the ritual ring, wide enough to stand round the tower; it passes behind the title and the buttons
    juce::Graphics::ScopedSaveState s (g); g.reduceClipRegion (6, 54, W - 12, 440);
    const auto& P = sk::rite::pal(); const juce::Point<float> c (280.0f, 269.6f);
    glow (g, c, 240.0f, P.glow, 0.05f);
    g.setColour (P.line.withAlpha (0.8f)); g.drawEllipse (c.x - 228.7f, c.y - 228.7f, 457.4f, 457.4f, 1.0f);
    g.setColour (P.line.withAlpha (0.55f)); g.drawEllipse (c.x - 246.0f, c.y - 246.0f, 492.0f, 492.0f, 1.0f);
    sk::rite::tickRing (g, c, 235.7f, 72, 3.4f, P.line.withAlpha (0.7f), 0.0f, 6, 1.0f);
}

void DeadfallEditor::showPage (int to)
{
    page = juce::jlimit (0, 1, to); for (size_t i = 0; i < onPage.size(); ++i) if (onPage[i] != nullptr) onPage[i]->setVisible ((i < 10) == (page == 0));
    tabs.repaint(); relabel();
}

void DeadfallEditor::Tabs::paint (juce::Graphics& g)
{
   #ifdef SK_GRIMOIRE
    {
        const int at = isMouseOver() ? getMouseXYRelative().x * 2 / juce::jmax (1, getWidth()) : -1;
        for (int i = 0; i < 2; ++i)
            sk::gm::tab (g, juce::Rectangle<int> (i * getWidth() / 2, 0, getWidth() / 2, getHeight()).toFloat().reduced (1.0f), i == 0 ? "Sound" : "Detail", ed.page == i, at == i);
        return;
    }
   #endif
    const auto& P = sk::rite::pal(); const int over = isMouseOver() ? getMouseXYRelative().x * 2 / juce::jmax (1, getWidth()) : -1;
    for (int i = 0; i < 2; ++i)
    {
        const bool on = ed.page == i; const auto r = juce::Rectangle<int> (i * getWidth() / 2, 0, getWidth() / 2, getHeight()).toFloat().reduced (1.0f);
        g.setColour (on ? P.accent.withAlpha (0.18f) : P.bg.withAlpha (0.9f)); g.fillRoundedRectangle (r, 4.0f); g.setColour (on || over == i ? P.accent : P.line); g.drawRoundedRectangle (r, 4.0f, on ? 1.7f : 1.1f);
        g.setColour (on || over == i ? P.ink : P.dim); g.setFont (sk::rite::cinzel (10.0f).withExtraKerningFactor (0.08f)); g.drawFittedText (i == 0 ? "SOUND" : "DETAIL", r.toNearestInt(), juce::Justification::centred, 1, 0.8f);
    }
}

void DeadfallEditor::relabel()
{
    for (auto* q : { hang.get(), over.get(), letGo.get(), growl.get(), voices.get(), lands.get(), caught.get() }) if (q != nullptr) q->poll();
    for (auto* q : { fold.get(), clip.get(), cut.get(), glideBar.get(), fallTime.get() }) if (q != nullptr) q->poll();
    if (lands != nullptr && fallTime != nullptr && onPage[0] != nullptr)
    {   // what does nothing as things stand is greyed (DeadfallMachine.h): a falling weight has no hammer and is always caught
        const bool fall = typed.getParam (pLetGo) > 0.5f, floored = typed.getParam (pFloor) >= 2.0f || typed.getParam (pRandom + 4) > 0.0f;
        lands->setEnabled (fall); caught->setVisible (! fall); fallTime->setVisible (fall); fallTime->setEnabled (typed.getParam (pFallSync) < 0.5f);
        glideBar->setEnabled (typed.getParam (pVoices) < 0.5f);
        auto grey = [] (sk::rite::Node* d, bool off, const char* why) { d->setAlpha (off ? 0.4f : 1.0f); const juce::String t = juce::String (dfl::help (d->param())) + (off ? why : ""); if (d->getTooltip() != t) d->setTooltip (t); };
        grey (onPage[0],  fall, " Does nothing while the weight falls: there is no hammer."); grey (onPage[10], fall, " Does nothing while the weight falls: there is no hammer.");
        grey (onPage[15], ! fall, " Does nothing while Fall is Off."); grey (onPage[14], ! fall && ! floored, " Does nothing until the weight can land: raise the floor or choose a Fall.");
        grey (onPage[16], typed.getParam (pYard) < 0.5f && typed.getParam (pRandom + 9) <= 0.0f, " Does nothing while Yard is at 0.");
    }
    static const char* const f[4] = { "Track", "Stereo", "5.1", "7.1" }; const int n = option ("renderTakes", 8);
    if (takesB != nullptr)  takesB->setButtonText ("Takes: " + juce::String (n));
    if (formatB != nullptr) formatB->setButtonText ("Files: " + juce::String (f[juce::jlimit (0, 3, option ("renderFormat", 0))]));
    if (watchB != nullptr)  watchB->setButtonText (stage.slow ? "Watch: Slow" : "Watch: Strobe");
    bool have = false; { std::lock_guard<std::mutex> g (out->m); have = ! out->files.empty(); }
    const bool same = have && renderedHash == soundHash();
    chip.busyText = "Rendering"; chip.readyText = ! have ? "Render " + juce::String (n) + (n == 1 ? " take" : " takes") : same ? "Drag the takes" : "Render again";
}

void DeadfallEditor::castLots()
{
    sk::roll::Rng r ((std::uint64_t) juce::Random::getSystemRandom().nextInt64()); sk::roll::Lots v; dfl::lots (r, v);
    for (const auto& q : v) typed.setParamFromUi (q.first, q.second);
    relabel(); stage.lastNote = 24 + r.nextInt (12); stage.strikeAndLeave();
}

juce::uint64 DeadfallEditor::soundHash() const
{
    juce::uint64 h = 1469598103934665603ull; auto mix = [&h] (float v) { juce::uint32 b; std::memcpy (&b, &v, 4); h = (h ^ b) * 1099511628211ull; };
    for (int i = 0; i < kNumParams; ++i) mix (typed.getParam (i));
    mix ((float) option ("renderTakes", 8)); mix ((float) option ("renderFormat", 0)); mix ((float) stage.lastNote); return h;
}

void DeadfallEditor::renderTakes()
{
    render::Job j; j.params.resize ((size_t) kNumParams); for (int i = 0; i < kNumParams; ++i) j.params[(size_t) i] = typed.getParam (i);
    const int f = option ("renderFormat", 0), mode = typed.getOutputMode();
    j.format = f == 0 ? (mode == 3 ? 2 : mode == 2 ? 1 : 0) : f - 1; j.takes = juce::jlimit (1, 16, option ("renderTakes", 8)); j.note = stage.lastNote; j.hold = typed.getParam (pHold) > 0.5f ? 1.4 : 0.0;
    j.sr = typed.engineSampleRate() > 1000.0 ? typed.engineSampleRate() : 48000.0; j.bpm = typed.hostBpm.load(); j.lfe = typed.getParam (typed.lfeParam()) * 0.01; j.seed = typed.currentSeed();
    renderedHash = soundHash();
    const auto folder = sk::render::renderFolder ("Deadfall"); const int idx = typed.getPresetIndex();
    const auto base = juce::File::createLegalFileName ("Deadfall - " + (juce::isPositiveAndBelow (idx, typed.numPresets()) ? typed.presetName (idx) : juce::String ("Custom")) + " " + noteName (j.note) + " - " + juce::Time::getCurrentTime().formatted ("%H%M%S") + "-" + juce::String (++renderNo));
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

void DeadfallEditor::tick()
{
    for (const auto& k : nodes) k->pollScatter();
    // the settings and the about page stand in front of the machine
    { auto* over_ = getComponentAt (juce::Point<int> (280, 300)); const bool front = over_ != nullptr && over_ != this && over_ != &stage && ! stage.isParentOf (over_); if (stage.isVisible() == front) stage.setVisible (! front); }
    const int idx = typed.getPresetIndex();
    const auto& pat = typed.engineForUi().pattern();
    if (const int loads = typed.presetLoads(); idx != presetSeen || loads != loadsSeen) { if (presetSeen != -2) stage.followPattern(); presetSeen = idx; loadsSeen = loads; }
    // the pattern's key: the last one picked by hand, or the preset's own
    if (pat.keyChosen.load() && ! pat.empty()) stage.lastNote = pat.note.load(); else if (pat.note.load() != stage.lastNote) strip.suggestKey (stage.lastNote);
    relabel(); chip.repaint();
}

void DeadfallEditor::status (juce::String& s)
{
    s = typed.getParam (pGrowl) > 1.5f ? juce::String ("Growl ") + kGrowlWords[juce::jlimit (0, 3, juce::roundToInt (typed.getParam (pGrowlKind)))] : juce::String ("Every part moves by hand");
}

void DeadfallEditor::footer (juce::String& left, juce::String& right)
{
    Editor::footer (left, right);
    left << "   .   " << noteName (stage.lastNote);
}
