#include "SpringaldEditor.h"
#include "SpringaldAssets.h"
#include <cmath>

using namespace spr;
using sk::rite::glow;

namespace
{
    constexpr float kTwoPi = sk::rite::kTwoPi, kRingY = 264.5f, kRingR = 227.8f;

    void springaldPalette()
    {
        auto& P = sk::rite::pal();
        P.bg = juce::Colour (0xff120d18);
        P.panel = juce::Colour (0xff33203a);
        P.line = juce::Colour (0xff3d3450);
        P.ink = juce::Colour (0xffefe6d4);
        P.dim = juce::Colour (0xffa297b8);
        P.accent = juce::Colour (0xfff2788c);
        P.accent2 = juce::Colour (0xfff3e6cb);
        P.glow = juce::Colour (0xfff2788c);
       #ifdef SK_GRIMOIRE
        sk::rite::grimoirePalette (P.accent, P.glow);   // the grimoire look: its greys round the machine's own colour
       #endif
    }

    // the mark beside the title: a drawn bow and its bolt
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
       #ifdef SK_GRIMOIRE
    {
        const auto m = r.getCentre();
        const auto a = sk::rite::pal().accent, k = sk::gm::ink();
        juce::Path bow; bow.startNewSubPath (m.x - 7.5f, m.y + 0.5f); bow.quadraticTo (m.x, m.y - 9.0f, m.x + 7.5f, m.y + 0.5f); g.setColour (a); g.strokePath (bow, juce::PathStrokeType (1.6f));
        g.setColour (k); g.drawLine (m.x, m.y - 5.0f, m.x, m.y + 7.5f, 1.4f); juce::Path head; head.addTriangle (m.x, m.y - 8.5f, m.x - 2.8f, m.y - 3.8f, m.x + 2.8f, m.y - 3.8f); g.fillPath (head);
        return;
    }
       #endif
        const auto m = r.getCentre(); g.setColour (c);
        g.drawLine (m.x, m.y + 9.5f, m.x, m.y - 8.0f, 1.6f); g.drawLine (m.x - 3.4f, m.y - 4.6f, m.x, m.y - 9.0f, 1.6f); g.drawLine (m.x + 3.4f, m.y - 4.6f, m.x, m.y - 9.0f, 1.6f);
        juce::Path b; b.startNewSubPath (m.x - 9.0f, m.y + 3.5f); b.quadraticTo (m.x, m.y - 8.0f, m.x + 9.0f, m.y + 3.5f); g.strokePath (b, juce::PathStrokeType (1.6f));
        g.setColour (sk::rite::pal().accent); g.drawLine (m.x - 9.0f, m.y + 3.5f, m.x + 9.0f, m.y + 3.5f, 1.2f);
    }

    const char* const kAbout =
        "Springald is a bolt thrower with four strings that shoots notes at a target.\n\n"
        "The strings are drawn back and let go, and the note sounds while its bolt is in the air: Range is its length, from 60 ms to as long as you hold the key. If there is something to hit (Lands), it stops dead with the knock of the bolt going in. String picks the kind of sound: six strings, five circuits or a wavetable, and Chord loads one bolt for each string.\n\n"
        "The target is the pattern. Each column is a step, and higher is a higher note; the red rows are the key. Click to put a bolt there, click it again to pull it out, drag to draw a tune, right-drag to clear. The steps under the buttons are the same pattern, with a slider for how hard each one is shot.\n\n"
        "The parts work by hand too. Pull the strings back and let go. The red handles of the windlass are Draw, the bar of nails is Buzz, and the twisted ropes are Twist. The quivers change the chord, and the frame of the target what the bolts land in.\n\n"
        "Notes play it, up to four at a time, or one that slides (Glide). The pitch wheel bends two semitones and the mod wheel opens the filter.\n\n"
        "The row under the buttons: an envelope for each shot that you send to a dial (a second dial and its rise are under the gear), and Attack. For a wavetable of your own, choose Your own in String or drop a file on the window: a wavetable file, a single cycle, or any tone.\n\n"
        "A preset brings its own pattern into the letter on show: Edit, Undo gives you yours back and keeps the sound. A pattern has up to 32 steps on every row. Right-click a step for its chance, repeats and more; A to D are four patterns; drag MIDI into your project. Right-drag a dial to let every hit move it a little by chance.\n\n"
        "Muster shows every machine of the project (Deadfall, Caltrop, Springald, Testudo, Palisade): they start together, change patterns together, and can duck, shake or stop each other.\n\n"
        "Click the chip to render the pattern as a loop, or takes of one shot, and drag them into your project: stereo, 5.1 or 7.1.";

    juce::String num (int i) { return juce::String (i).paddedLeft ('0', 2); }
    juce::String noteName (int n) { return juce::MidiMessage::getMidiNoteName (n, true, true, 3); }
    juce::String flightText (double v) { const double t = rangeSec (v * 0.01); return v * 0.01 > kHeld ? juce::String ("Held") : t < 1.0 ? juce::String (juce::roundToInt (t * 1000.0)) + " ms" : juce::String (t, 1) + " s"; }
    juce::String hertzText (double v, int filter) { const double f = 55.0 * std::pow (2.0, v * 0.01 * kOctaves[juce::jlimit (0, 2, filter)]); return f < 1000.0 ? juce::String (juce::roundToInt (f)) + " Hz" : juce::String (f / 1000.0, 1) + " k"; }
    juce::String spotText (double v, int kind)
    {
        const auto pc = juce::String (juce::roundToInt (v)) + " %";
        switch (kind)
        {
            case sinew:  return v < 3.0 ? juce::String ("Saw") : pc;
            case skein:  { static const char* const r[9] = { "1:0.5", "1:1", "1:1.5", "1:2", "1:3", "1:3.5", "1:5", "1:7", "1:11" }; return r[juce::jlimit (0, 8, (int) std::floor (v * 0.08 + 0.5))]; }
            case throat: { static const char* const w[5] = { "Oo", "Oh", "Ah", "Eh", "Ee" }; return w[juce::jlimit (0, 4, juce::roundToInt (v * 0.04))]; }
            case glass:  return v < 6.0 ? juce::String ("Chime") : v > 94.0 ? juce::String ("Bar") : pc;
            case hardsync: return "x" + juce::String (std::pow (2.0, 0.032 * v), 1);
            case fmRow:  return spotText (v, skein);
            default:     return pc;
        }
    }
    const char* const kShortLand[5] = { "Never", "Straw", "Oak", "Iron", "Bell" };
    float easeTo (float dt, float rate) { return 1.0f - std::exp (-dt * rate); }
    float mix (float a, float b, float u) { return a + (b - a) * u; }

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

juce::AudioProcessorEditor* SpringaldTraits::createEditor (sk::SkProcessorBase& p)
{
    springaldPalette();
    return sk::rite::makeEditor<SpringaldEditor> (static_cast<SpringaldProcessor&> (p));
}

//==============================================================================
void SpringaldSprites::build (float pixelsPerUnit)
{
    px = pixelsPerUnit; parts.clear();
    const float r = px / art::kPx;
    for (int s = 0; s < art::kNumSheets; ++s)
    {
        int size = 0; const char* data = SpringaldAssets::getNamedResource (("springald_" + juce::String (s) + "_png").toRawUTF8(), size);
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

const SpringaldSprites::Part* SpringaldSprites::find (const juce::String& name) const
{
    const auto it = parts.find (name.toStdString());
    return it == parts.end() ? nullptr : &it->second;
}

//==============================================================================
SpringaldStage::SpringaldStage (SpringaldProcessor& p, SpringaldEditor& e) : Stage (p), typed (p), ed (e)
{
    setOpaque (true);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    shotAt = p.engineForUi().shots().at.load();
    for (int i = 0; i < sk::steps::kMax; ++i) if (pat().on[i].load()) { lastRow = pat().row[i].load(); break; }
    lastNote = pat().note.load() + sk::steps::rowSemitones (pat().scale.load(), lastRow);
    drawn = claw = drawTo();
    clock.startTimerHz (60);
}

SpringaldStage::~SpringaldStage()
{
    clock.stopTimer();
    if (offNote >= 0) typed.postEvent (Dsp::evOff, (float) offNote);
}

void SpringaldStage::shoot (int note, float velocity, int step)
{
    if (offNote >= 0) typed.postEvent (Dsp::evOff, (float) offNote);
    lastNote = note; typed.postEvent (Dsp::evShoot, (float) note, velocity, (float) step); offNote = note; offIn = 42;
}
void SpringaldStage::rootNote() { lastRow = 0; lastNote = pat().note.load(); }
void SpringaldStage::again (float velocity) { if (! running()) shoot (pat().note.load() + sk::steps::rowSemitones (pat().scale.load(), lastRow), velocity, -1); }

float SpringaldStage::rowOf (int note) const
{
    const int d = note - pat().note.load(), o = (int) std::floor ((float) d / 12.0f), q = d - o * 12; const auto& s = sk::steps::scaleAt (pat().scale.load());
    int i = 0; while (i < 6 && s.note[i + 1] <= q) ++i;
    const int next = i < 6 ? s.note[i + 1] : 12; return (float) (o * 7 + i) + (float) (q - s.note[i]) / (float) (next - s.note[i]);
}

SpringaldStage::Bow SpringaldStage::bowAt (float q)
{
    const float a = mix (art::kArmLoose, art::kArmDrawn, q), x = art::kSkein[0] + art::kArm * std::cos (a), y = art::kSkein[1] + art::kArm * std::sin (a);
    const float x0 = art::kSkein[0] + art::kArm * std::cos (art::kArmLoose), H = std::hypot (x0, 0.32f);
    return { x, y, y - std::sqrt (juce::jmax (0.0f, H * H - x * x)) };
}

//------------------------------------------------------------------------------ what the engine did since the last frame
void SpringaldStage::readShots()
{
    const auto& t = typed.engineForUi().shots(); const auto now = t.at.load (std::memory_order_acquire); const bool full = sk::motion::on();
    if (now - shotAt > 32) shotAt = now - juce::jmin<std::uint32_t> (now, 8);            // (the window was closed, or the host slept)
    for (; shotAt != now; ++shotAt)
    {
        const auto q = shotAt % Trace::kEvents; const int kind = t.kind[q].load (std::memory_order_relaxed), n = t.note[q].load (std::memory_order_relaxed), step = t.step[q].load (std::memory_order_relaxed);
        const float v = t.vel[q].load (std::memory_order_relaxed), T = t.flight[q].load (std::memory_order_relaxed);
        if (kind == 0)
        {
            const int lands = choice (pLands, 5); if (step < 0) { liveCol = (liveCol + 3) % columns(); lastNote = n; } const int col = step < 0 ? liveCol : juce::jmin (step, columns() - 1);
            drawn = juce::jmax (drawn, 0.6f + 0.4f * v); drawnV = 0.0f; phase = loosed; quiet = 0.0f; if (full) { recoilV -= 5.0f * v; shake = juce::jmax (shake, v * 0.25f); }
            aim = aimTo = juce::jlimit (0.0f, 1.0f, (rowOf (n) + 1.0f) / 15.0f); if (! full) aimTo = aim; burst (0.0f, 1.35f, 2.05f, 5, v, 2);
            if (fly.size() > 24) fly.erase (fly.begin(), fly.begin() + 8);
            const auto& ch = chord();
            for (int i = 0; i < ch.n; ++i) if (i == 0 || ch.note[i] != 0) fly.push_back ({ colX ((float) col), rowZ (juce::jlimit (-1.0f, 15.3f, rowOf (n + ch.note[i]))), lands ? juce::jlimit (0.05f, 4.0f, T > 0.0f ? T : 9.0f) : 0.1f, 0.0f, i, v, step, lands });
        }
        else for (auto& f : fly) if (f.lands) f.t = juce::jmax (f.t, f.T);
    }
}

void SpringaldStage::burst (float x, float y, float z, int n, float v, int look)
{
    if (! sk::motion::on()) return;
    for (int i = 0; i < n && bits.size() < 140; ++i)
    {
        const float a = rng.nextFloat() * kTwoPi, s = (1.0f + rng.nextFloat() * 3.0f) * (0.35f + v);
        bits.push_back ({ x, y, z, std::sin (a) * s, look == 2 ? -rng.nextFloat() * 1.5f : -std::abs (std::cos (a)) * s * 0.7f, (1.0f + rng.nextFloat() * 3.0f) * (0.4f + v), 1.0f, look });
    }
}

//------------------------------------------------------------------------------ sixty times a second while something moves
void SpringaldStage::frameTick()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    const float dt = juce::jlimit (0.004f, 0.05f, lastMs > 0.0 ? (float) (now - lastMs) * 0.001f : 0.016f); lastMs = now;
    time += dt; update (dt);
}

void SpringaldStage::update (float dt)
{
    if (offIn > 0 && --offIn == 0 && held.kind != board) { typed.postEvent (Dsp::evOff, (float) offNote); offNote = -1; }
    float top = 0.0f; if (typed.copyView (view)) for (int k = 0; k < 4; ++k) swing[(size_t) k] = juce::jmax (view.string[k], swing[(size_t) k] * 0.8f); else for (auto& q : swing) q *= std::exp (-dt * 6.0f);
    for (auto& q : swing) { if (q < 0.002f) q = 0.0f; top = juce::jmax (top, q); } energy = top;
    readShots(); const bool full = sk::motion::on();
    if (settle > 0 && --settle == 0) dirty = true;
    const int look = choice (pLands, 5) + 8 * columns(); if (look != boardSeen) { if (boardSeen >= 0) dirty = true; boardSeen = look; }

    // the machine's own state: loosed, the claw goes out for the strings, the windlass brings them back
    const bool busy = top > 0.02f || ! fly.empty(); quiet = busy ? 0.0f : quiet + dt; const float D = drawTo(); float turn = 0.0f; const float wasDrawn = drawn, wasClaw = claw, wasWheel = wheel;
    switch (phase)
    {
        case byHand:  drawn = claw = mix (drawn, pull < 0.0f ? D : 0.15f + 0.85f * pull, easeTo (dt, 30.0f)); turn = 2.0f; break;
        case loosed:  drawnV += (-drawn * 5200.0f - drawnV * 60.0f) * dt; drawn += drawnV * dt; if (drawn < -0.12f) { drawn = -0.12f; drawnV *= -0.3f; } drawn = juce::jmin (1.0f, drawn); if (std::abs (drawn) < 0.002f && std::abs (drawnV) < 0.5f) drawn = drawnV = 0.0f; if (quiet > 0.16f) phase = fetch; break;
        case fetch:   drawn = mix (drawn, 0.0f, easeTo (dt, 30.0f)); claw -= dt * 7.0f; turn = -14.0f; if (claw <= 0.02f) { claw = 0.0f; phase = winding; } break;
        case winding: claw = drawn = juce::jmin (D, claw + dt * 4.2f); turn = 9.0f; if (drawn >= D - 0.001f) phase = cocked; break;
        default:      drawn = mix (drawn, D, easeTo (dt, 14.0f)); if (std::abs (drawn - D) > 0.01f) turn = 6.0f; else drawn = D; claw = drawn; break;
    }
    const int kind = choice (pString, kNumStringNames); if (kind >= sinew && kind != glass && busy && phase == loosed) turn = 5.0f;
    wheelV += (turn - wheelV) * easeTo (dt, 14.0f); if (std::abs (wheelV) < 0.02f) wheelV = 0.0f; if (full) wheel = std::fmod (std::fmod (wheel + wheelV * dt, kTwoPi * 0.25f) + kTwoPi * 0.25f, kTwoPi * 0.25f);
    const float wasAim = aim; aim += (aimTo - aim) * easeTo (dt, 30.0f);
    recoilV += (-recoil * 260.0f - recoilV * 17.0f) * dt; recoil += recoilV * dt; if (std::abs (recoil) + std::abs (recoilV) < 0.004f) recoil = recoilV = 0.0f;
    shake *= std::exp (-dt * 9.0f); if (shake < 0.05f) shake = 0.0f;
    float glows = 0.0f; for (auto& q : hitGlow) { q *= std::exp (-dt * 7.0f); if (q < 0.01f) q = 0.0f; glows += q; } glowV *= std::exp (-dt * 5.0f); if (glowV < 0.02f) glowV = 0.0f; tagT = juce::jmax (0.0f, tagT - dt);

    // the bolts in the air: as slow as the note is long
    for (size_t i = fly.size(); i-- > 0;)
    {
        auto& f = fly[i]; f.t += dt; if (f.t < f.T) continue;
        static const juce::Colour C[5] = { juce::Colour (0xfffff0dc), juce::Colour (0xffffe18c), juce::Colour (0xffffbe82), juce::Colour (0xffbed7ff), juce::Colour (0xffffcd6e) };
        if (f.step >= 0) hitGlow[(size_t) juce::jlimit (0, 31, f.step)] = 1.0f; else { if (stuck.size() > 20) stuck.erase (stuck.begin()); stuck.push_back ({ f.x, f.z, 1.0f, f.k }); }
        if (f.k == 0) { glowV = f.lands ? f.v : 0.25f; glowX = f.x; glowZ = f.z; glowC = C[f.lands]; if (f.lands) { if (full) shake = juce::jmax (shake, f.v * 0.3f); burst (f.x, art::kBoard[0] - 0.1f, f.z, 4 + (int) (8.0f * f.v), f.v * 0.6f, f.lands > 2 ? 1 : 0); } }
        fly.erase (fly.begin() + (std::ptrdiff_t) i);
    }
    for (size_t i = stuck.size(); i-- > 0;) { stuck[i].life -= dt * 0.9f; if (stuck[i].life <= 0.0f) stuck.erase (stuck.begin() + (std::ptrdiff_t) i); }
    for (size_t i = bits.size(); i-- > 0;) { auto& q = bits[i]; q.vz -= 11.0f * dt; q.x += q.vx * dt; q.y += q.vy * dt; q.z += q.vz * dt; q.life -= dt * 3.0f; if (q.life <= 0.0f) { bits[i] = bits.back(); bits.pop_back(); } }

    // still: nothing is drawn, so an idle window costs nothing
    juce::int64 sum = pat().now.load() + 2; auto add = [&sum] (int v) { sum = sum * 1099511628211ll + v; };
    for (int i : { pDraw, pBuzz, pTwist, pString, pChord, pLands }) add (juce::roundToInt (param (i) * 10.0f)); add (pat().note); add (pat().scale); for (int i = 0; i < columns(); ++i) add (pat().on[i] + 2 * pat().row[i]);
    add (hoverBoard ? 1 + hover.a + 64 * hover.b : 0);
    const bool moving = top > 0.0f || ! fly.empty() || ! stuck.empty() || ! bits.empty() || shake + glows + glowV + tagT > 0.0f || std::abs (drawn - wasDrawn) + std::abs (claw - wasClaw) + std::abs (wheel - wasWheel) + std::abs (aim - wasAim) > 0.0004f || ! juce::exactlyEqual (recoil, 0.0f) || sum != lastSum;
    lastSum = sum;
    if (moving || dirty || ! quietShown) { frameDt = dt; stale = true; quietShown = ! moving; repaint(); }
}

//------------------------------------------------------------------------------ drawing
juce::Rectangle<float> SpringaldStage::partBounds (const juce::String& name, float dx, float dy) const
{
    for (const auto& q : art::kSprites)
        if (name == q.name)
        {
            const float f = kU / art::kPx;
            return { ((float) q.ox - art::kW * 0.5f) * f + kX + dx, ((float) q.oy - art::kH * 0.5f) * f + kY + dy, (float) q.w * f, (float) q.h * f };
        }
    return {};
}

void SpringaldStage::put (juce::Graphics& g, const juce::String& name, float dx, float dy)
{
    if (const auto* p = sprites.find (name))
    {
        const float r = sprites.scale() / art::kPx, ox = (kX - (float) kArea.getX()) * physNow - art::kW * 0.5f * r, oy = (kY - (float) kArea.getY()) * physNow - art::kH * 0.5f * r;
        g.drawImageAt (p->image, juce::roundToInt (ox) + p->x + juce::roundToInt (dx * physNow) + shift.x, juce::roundToInt (oy) + p->y + juce::roundToInt (dy * physNow) + shift.y);
    }
}

// a part whose own place is the middle of the picture (a bolt, the claw, the bar of nails)
void SpringaldStage::putAt (juce::Graphics& g, const juce::String& name, float x, float y, float z, float turn, float alpha)
{
    const auto p = at3 (x, y, z); if (alpha < 0.999f) g.setOpacity (alpha);
    if (std::abs (turn) < 0.004f) put (g, name, p.x - kX, p.y - kY - art::kCz * kU);
    else { juce::Graphics::ScopedSaveState s (g); g.addTransform (juce::AffineTransform::rotation (turn, (p.x - (float) kArea.getX()) * physNow + (float) shift.x, (p.y - (float) kArea.getY()) * physNow + (float) shift.y)); put (g, name, p.x - kX, p.y - kY - art::kCz * kU); }
    if (alpha < 0.999f) g.setOpacity (1.0f);
}

void SpringaldStage::drawTarget (juce::Graphics& g) const
{
    const int n = columns(); const float hw = art::kBoard[2];
    auto area = [&] (float c0, float r0, float c1, float r1, juce::Colour c)
    {
        auto x = [&] (float q) { return -hw + q / (float) n * 2.0f * hw; }; auto z = [] (float r) { return kFoot + r / (float) kRows * kHigh; };
        juce::Path p; p.startNewSubPath (onBoard (x (c0), z (r0))); p.lineTo (onBoard (x (c1), z (r0))); p.lineTo (onBoard (x (c1), z (r1))); p.lineTo (onBoard (x (c0), z (r1))); p.closeSubPath(); g.setColour (c); g.fillPath (p);
    };
    if (choice (pLands, 5) == 0) area (0.0f, (art::kBoard[1] - kFoot) / kHigh * (float) kRows, (float) n, (art::kBoard[1] + art::kBoard[3] - kFoot) / kHigh * (float) kRows, juce::Colour (0x1affd696));   // (a cloth: something to aim at)
    for (int k = 0; k < n / 4; k += 2) area ((float) k * 4.0f, 0.0f, (float) k * 4.0f + 4.0f, (float) kRows, juce::Colour (0x173c1e32));
    for (int r : { 0, 7, 14 }) area (0.0f, (float) r, (float) n, (float) r + 1.0f, juce::Colour (0x6bb23046));      // the key
    for (int r : { 4, 11 }) area (0.0f, (float) r, (float) n, (float) r + 1.0f, juce::Colour (0x24b23046));         // the fifth
    g.setColour (juce::Colour (0x66281628));
    for (int c = 0; c < n; ++c) for (int r = 0; r < kRows; ++r) g.fillEllipse (juce::Rectangle<float> (1.9f, 1.9f).withCentre (onBoard (colX ((float) c), rowZ ((float) r))));
}

void SpringaldStage::paint (juce::Graphics& g)
{
    const float phys = juce::jmax (0.5f, g.getInternalContext().getPhysicalPixelScaleFactor());
    if (! backdrop.isValid() || dirty || (std::abs (phys - physNow) > 0.001f && std::abs (phys - wantPhys) > 0.001f))
    {
        if (! backdrop.isValid() || dirty)
        {
            // the window's own background behind the machine, and the target
            if (std::abs (phys - physNow) > 0.001f || sprites.scale() <= 0.0f) { physNow = phys; sprites.build (kU * phys); }
            wantPhys = phys; dirty = false; settle = 0; shift = {};
            const int w = (int) std::ceil ((float) kArea.getWidth() * phys), h = (int) std::ceil ((float) kArea.getHeight() * phys);
            const auto world = juce::AffineTransform::translation ((float) -kArea.getX(), (float) -kArea.getY()).scaled (phys);
            plain = juce::Image (juce::Image::RGB, w, h, true, juce::SoftwareImageType()); { juce::Graphics b (plain); b.addTransform (world); ed.paint (b); }
            still = juce::Image (juce::Image::ARGB, w, h, true, juce::SoftwareImageType());
            { juce::Graphics b (still); put (b, "base"); put (b, "board" + juce::String (choice (pLands, 5))); put (b, "bframe"); b.addTransform (world); drawTarget (b); }
            backdrop = plain.createCopy(); { juce::Graphics b (backdrop); b.drawImageAt (still, 0, 0); }
            frame = juce::Image (juce::Image::RGB, w, h, false, juce::SoftwareImageType()); stale = true;
        }
        else { wantPhys = phys; settle = 15; }                 // the window is being resized: the pictures are made again when it stops
    }
    if (stale) { const double t0 = juce::Time::getMillisecondCounterHiRes(); render (physNow); stale = false; const float ms = (float) (juce::Time::getMillisecondCounterHiRes() - t0); msAvg = msAvg <= 0.0f ? ms : msAvg + (ms - msAvg) * 0.05f; }
    g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality);
    g.drawImageTransformed (frame, juce::AffineTransform::scale (1.0f / physNow));
}

void SpringaldStage::drawStrings (juce::Graphics& g, bool front)
{
    static const juce::Colour C[kNumStringNames] = { juce::Colour (0xfff0d9a0), juce::Colour (0xffdfe6f5), juce::Colour (0xfff2b189), juce::Colour (0xffe8b45e), juce::Colour (0xfff29aa8), juce::Colour (0xffb4ecf5), juce::Colour (0xffffb04a), juce::Colour (0xffff7a5c), juce::Colour (0xff7fe0ff), juce::Colour (0xff6fc2ff), juce::Colour (0xffa9f0e4),
        juce::Colour (0xffffd36e), juce::Colour (0xffe6b8ff), juce::Colour (0xffb8e986), juce::Colour (0xffff8f8f), juce::Colour (0xffc9d2e8), juce::Colour (0xff9dffb0), juce::Colour (0xffd0b0ff) };
    const auto b = bowAt (drawn); if ((mix (b.ny, b.ty, 1.0f / b.tx) < art::kSkein[1]) != front) return;                // (they pass the posts on one side or the other)
    const int n = chord().n; const float zN = phase == loosed || phase == fetch ? art::kSkein[2] : zAt (b.ny); const bool full = sk::motion::on(); const auto& P = sk::rite::screenPal(); const auto col = C[choice (pString, kNumStringNames)];
    for (int k = 0; k < 4; ++k)
    {
        const float dz = ((float) k - 1.5f) * 0.17f; const auto p0 = at3 (-b.tx, b.ty, art::kSkein[2] + dz), p1 = at3 (b.tx, b.ty, art::kSkein[2] + dz), m = at3 (0.0f, b.ny, zN + dz);
        const float a = full && drawn < 0.25f ? juce::jmin (6.0f, swing[(size_t) k] * 13.0f) : 0.0f;
        auto line = [&] (float o, float w, juce::Colour c)
        {
            juce::Path p; p.startNewSubPath (p0);
            if (drawn < 0.12f) p.cubicTo (mix (p0.x, m.x, 0.6f), mix (p0.y, m.y, 0.6f) + o, mix (p1.x, m.x, 0.6f), mix (p1.y, m.y, 0.6f) + o, p1.x, p1.y);
            else { p.quadraticTo (mix (p0.x, m.x, 0.5f), mix (p0.y, m.y, 0.5f) + o * 0.6f, m.x, m.y); p.quadraticTo (mix (p1.x, m.x, 0.5f), mix (p1.y, m.y, 0.5f) - o * 0.6f, p1.x, p1.y); }
            g.setColour (c); g.strokePath (p, juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        };
        if (k >= n) { line (0.0f, 1.05f, juce::Colour (0x8c1e1422)); continue; }                                         // not loaded
        if (a > 0.35f) { glow (g, m, 52.0f, P.glow, juce::jmin (0.25f, a * 0.035f)); for (float o : { a, -a, a * 0.5f }) line (o, 1.4f, col.withAlpha (0.28f)); }
        const float o = a * std::sin ((float) time * (90.0f + 13.0f * (float) k)); line (o, 3.1f, juce::Colour (0xe6140c18)); line (o, 1.65f, col);
    }
}

void SpringaldStage::render (float phys)
{
    frameDt = 0.0f; const bool full = sk::motion::on(); const float sh = full ? shake * shake * 8.0f * phys : 0.0f;
    shift = { juce::roundToInt (std::sin ((float) time * 90.0f) * sh), juce::roundToInt (std::cos ((float) time * 110.0f) * sh) };
    {   // start from the still picture
        const auto& src = shift.isOrigin() ? backdrop : plain;
        const juce::Image::BitmapData a (src, juce::Image::BitmapData::readOnly); juce::Image::BitmapData b (frame, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < b.height; ++y) std::memcpy (b.getLinePointer (y), a.getLinePointer (y), (size_t) (b.width * b.pixelStride));
    }
    juce::Graphics g (frame);
    g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
    const auto world = juce::AffineTransform::translation ((float) -kArea.getX(), (float) -kArea.getY()).scaled (phys).translated ((float) shift.x, (float) shift.y);
    auto draw2 = [&] (auto&& fn) { juce::Graphics::ScopedSaveState s (g); g.addTransform (world); fn(); };
    const auto& P = sk::rite::screenPal(); const float B = art::kBoard[0], hw = art::kBoard[2];

    if (shift.isOrigin()) { draw2 ([&] { ed.drawRunes (g, kArea.toFloat()); }); if (energy > 0.0f) g.drawImageAt (still, 0, 0); }      // (the runes are behind the target)
    else { draw2 ([&] { ed.drawRunes (g, kArea.toFloat()); }); g.drawImageAt (still, shift.x, shift.y); }

    // the target: the column being played, the light where a bolt went in, the bolts of the pattern
    auto& p = pat(); const int n = columns(), len = juce::jlimit (1, n, p.length.load()), now = p.now.load();
    draw2 ([&]
    {
        auto quad = [] (float x0, float z0, float x1, float z1) { juce::Path q; q.startNewSubPath (onBoard (x0, z0)); q.lineTo (onBoard (x1, z0)); q.lineTo (onBoard (x1, z1)); q.lineTo (onBoard (x0, z1)); q.closeSubPath(); return q; };
        if (len < n) { g.setColour (P.bg.withAlpha (0.45f)); g.fillPath (quad (colX ((float) len - 0.5f), kFoot, hw, kFoot + kHigh)); }
        if (now >= 0) { g.setColour (juce::Colour (0x42ffebc8)); g.fillPath (quad (colX ((float) now - 0.5f), kFoot, colX ((float) now + 0.5f), kFoot + kHigh)); }
        if (glowV > 0.0f) { juce::Graphics::ScopedSaveState s (g); g.reduceClipRegion (quad (-hw, art::kBoard[1], hw, art::kBoard[1] + art::kBoard[3])); glow (g, onBoard (glowX, glowZ), 52.0f + 70.0f * (1.0f - glowV), glowC, glowV * 0.55f); }
        if (hoverBoard && held.kind == nothing) { const auto r = juce::Rectangle<float> (14.0f, 9.8f).withCentre (onBoard (colX ((float) hover.a), rowZ ((float) hover.b))); g.setColour (P.bg); g.drawEllipse (r, 3.0f); g.setColour (P.accent); g.drawEllipse (r, 1.6f); }
    });
    auto peg = [&] (float x, float z, int k, float a, float turn)
    {
        draw2 ([&] { const auto c = onBoard (x, z); g.setColour (juce::Colour (0xff1e0e1a).withAlpha (0.4f * a)); g.fillEllipse (juce::Rectangle<float> (7.0f, 4.5f).withCentre (c.translated (1.7f, 0.9f))); });
        g.setColour (juce::Colours::black); putAt (g, "bolt" + juce::String (k), x, B - 0.82f, z, turn, a);
    };
    const auto& ch = chord();
    for (int r = kRows - 1; r >= 0; --r)
        for (int c = 0; c < len; ++c)
        {
            if (! p.on[c].load() || p.row[c].load() != r) continue;
            const float gl = hitGlow[(size_t) c], turn = full ? gl * std::sin ((float) time * 70.0f) * 0.16f : 0.0f, x = colX ((float) c); const int note = p.noteOf (c);
            for (int k = ch.n; --k > 0;) if (ch.note[k] != 0) peg (x, rowZ (juce::jlimit (0.0f, 15.3f, rowOf (note + ch.note[k]))), k, 0.5f + 0.5f * gl, turn);
            if (gl > 0.03f) draw2 ([&] { glow (g, onBoard (x, rowZ ((float) r)), 17.0f, juce::Colour (0xffffc896), gl * 0.8f); });
            peg (x, rowZ ((float) r), 0, 1.0f, turn);
        }
    for (const auto& q : stuck) peg (q.x, q.z, q.k, juce::jmin (1.0f, q.life * 2.5f), full ? juce::jmax (0.0f, q.life - 0.7f) * std::sin ((float) time * 70.0f) * 0.5f : 0.0f);

    // the machine, the far parts first; it kicks back with each shot
    const auto wasShift = shift; const auto kick = at3 (0.0f, recoil, 0.0f) - at3 (0.0f, 0.0f, 0.0f); shift += { juce::roundToInt (kick.x * phys), juce::roundToInt (kick.y * phys) };
    const auto worldM = juce::AffineTransform::translation ((float) -kArea.getX(), (float) -kArea.getY()).scaled (phys).translated ((float) shift.x, (float) shift.y);
    auto drawM = [&] (auto&& fn) { juce::Graphics::ScopedSaveState s (g); g.addTransform (worldM); fn(); };
    const int tw = juce::jlimit (0, art::kTwistFrames - 1, juce::roundToInt (param (pTwist) * 0.01f * (float) (art::kTwistFrames - 1))); const auto arm = num (juce::jlimit (0, art::kArmFrames - 1, juce::roundToInt (drawn * (float) (art::kArmFrames - 1)))), rope = juce::String (tw);
    g.setColour (juce::Colours::black);
    put (g, "rods"); putAt (g, "bar", 0.0f, barY(), 0.0f); drawM ([&] { drawStrings (g, false); }); g.setColour (juce::Colours::black);
    put (g, "wheelsR"); put (g, "cart"); put (g, "wheelsL"); put (g, "bowB"); put (g, "stock_" + juce::String (juce::jlimit (0, art::kStockFrames - 1, juce::roundToInt (aim * (float) (art::kStockFrames - 1))))); put (g, "bowR");
    for (const char* s : { "L", "R" }) { put (g, juce::String ("arm") + s + "_" + arm); put (g, juce::String ("sk") + s + "_" + rope); }
    put (g, "bowP");
    const auto cb = bowAt (claw); const float zc = zAt (cb.ny);
    if (phase != loosed) putAt (g, "bolt0", 0.0f, cb.ny + 0.1f, zc - 0.1f);
    drawM ([&]
    {   // the rope from the claw to the windlass
        const auto a = at3 (0.0f, cb.ny - 0.3f, zc), b = at3 (0.0f, art::kWindlass[1], art::kWindlass[2] + 0.2f); juce::Path q; q.startNewSubPath (a); q.quadraticTo ((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f + (phase == fetch ? 5.2f : 0.0f), b.x, b.y);
        g.setColour (juce::Colour (0xe61e121c)); g.strokePath (q, juce::PathStrokeType (3.5f)); g.setColour (juce::Colour (0xffd8b886)); g.strokePath (q, juce::PathStrokeType (1.9f));
        drawStrings (g, true);
    });
    g.setColour (juce::Colours::black);
    putAt (g, "nut", 0.0f, cb.ny, zc); put (g, "bowT"); put (g, "capL_" + rope); put (g, "capR_" + rope); put (g, "cheek");
    put (g, "wl_" + juce::String (juce::jlimit (0, art::kWindlassFrames - 1, (int) (wheel / (kTwoPi * 0.25f) * (float) art::kWindlassFrames))));
    shift = wasShift;

    // the bolts in the air
    for (const auto& f : fly)
    {
        const float q = juce::jlimit (0.0f, 1.0f, f.t / f.T), x = mix (0.0f, f.x, q), y = mix (1.3f, B - 0.82f, q), z = mix (zAt (1.3f) - 0.05f, f.z, q) + std::sin (q * kTwoPi * 0.5f) * 0.35f * juce::jmin (1.0f, f.T);
        if (full) draw2 ([&] { const auto a = at3 (x, y, z), b = at3 (mix (0.0f, x, 0.82f), mix (1.3f, y, 0.82f), mix (2.0f, z, 0.82f)); g.setColour (juce::Colour (0xffffe1be).withAlpha (0.4f * (1.0f - q))); g.drawLine (a.x, a.y, b.x, b.y, 1.2f); if (f.lands && f.T > 0.15f) glow (g, a, 12.0f, P.glow, 0.35f * juce::jmin (1.0f, energy * 3.0f)); });
        g.setColour (juce::Colours::black); putAt (g, "bolt" + juce::String (f.k), x, y, z);
    }
    draw2 ([&]
    {
        for (const auto& q : bits)
        {
            const auto c = at3 (q.x, q.y, q.z);
            if (q.look == 1) { g.setColour (juce::Colour::fromRGB (255, (juce::uint8) juce::jlimit (0.0f, 255.0f, 60.0f + 190.0f * q.life), 110).withAlpha (juce::jlimit (0.0f, 1.0f, q.life))); g.drawLine (c.x, c.y, c.x - q.vx * 1.7f, c.y + q.vz * 1.7f, 1.4f); }
            else { const float r = q.look == 2 ? 2.3f - q.life * 0.9f : 1.5f; g.setColour ((q.look == 2 ? juce::Colour (0xfff0e1c8).withAlpha (q.life * 0.4f) : juce::Colour (0xffebcd8c).withAlpha (q.life * 0.8f))); g.fillEllipse (juce::Rectangle<float> (2.0f * r, 2.0f * r).withCentre (c)); }
        }
        if (tagT > 0.0f)
        {
            const auto f = sk::rite::cinzel (12.0f), fv = sk::rite::mono (11.0f, 0.0f); const auto nm = tagName.toUpperCase();
            const float wn = f.getStringWidthFloat (nm), wv = tagValue.isEmpty() ? 0.0f : fv.getStringWidthFloat (tagValue) + 8.0f, w = wn + wv + 18.0f;
            const juce::Rectangle<float> r (juce::jlimit ((float) kArea.getX() + 4.0f, (float) kArea.getRight() - w - 4.0f, tagAt.x - w * 0.5f), juce::jlimit ((float) kArea.getY() + 4.0f, (float) kArea.getBottom() - 30.0f, tagAt.y - 40.0f), w, 22.0f);
            const float al = juce::jmin (1.0f, tagT * 5.0f); g.setColour (P.bg.withAlpha (0.95f * al)); g.fillRoundedRectangle (r, 3.0f); g.setColour (P.accent.withAlpha (al)); g.drawRoundedRectangle (r, 3.0f, 1.2f);
            g.setColour (P.ink.withAlpha (al)); g.setFont (f); g.drawText (nm, r.withTrimmedLeft (9.0f), juce::Justification::centredLeft, false); g.setColour (P.accent.withAlpha (al)); g.setFont (fv); g.drawText (tagValue, r.withTrimmedRight (9.0f), juce::Justification::centredRight, false);
        }
    });
}

//------------------------------------------------------------------------------ hands
SpringaldStage::Hit SpringaldStage::hitAt (juce::Point<float> p) const
{
    auto nearStrings = [&] (float reach)
    {
        const auto b = bowAt (drawn); const auto l = at3 (-b.tx, b.ty, art::kSkein[2]), r = at3 (b.tx, b.ty, art::kSkein[2]), m = at3 (0.0f, b.ny, art::kSkein[2]); if (p.x <= l.x || p.x >= r.x) return false;
        const float y = p.x < m.x ? mix (l.y, m.y, (p.x - l.x) / (m.x - l.x)) : mix (m.y, r.y, (p.x - m.x) / (r.x - m.x)); return std::abs (p.y - y) < reach;
    };
    if (drawn > 0.2f && nearStrings (8.0f)) return { strings };
    for (const char* s : { "L", "R" }) if (partBounds (juce::String ("sk") + s + "_0").expanded (4.0f).contains (p) || partBounds (juce::String ("cap") + s + "_0").expanded (3.0f).contains (p)) return { ropes };
    if (partBounds ("wl_0").expanded (4.0f).contains (p)) return { windlass };
    if (nearStrings (19.0f) || partBounds ("stock_3").expanded (3.0f).contains (p)) return { strings };
    for (int s = -1; s <= 1; s += 2) if (p.getDistanceFrom (at3 ((float) s * 3.58f, -2.25f, 1.3f)) < 31.0f) return { quiver, s };
    { const auto o = at3 (0.0f, barY(), 0.0f); if (partBounds ("bar", o.x - kX, o.y - kY - art::kCz * kU).expanded (3.0f).contains (p)) return { nails }; }
    const float x = ((p.x - kX) / kU + art::kBoard[0] * kSin) / kCos, z = ((kY - p.y) / kU + art::kCz - (x * kSin + art::kBoard[0] * kCos) * 0.5f) / kC30, hw = art::kBoard[2]; const int n = columns();
    const int c = (int) std::floor ((x + hw) / (2.0f * hw) * (float) n), r = (int) std::floor ((z - kFoot) / kHigh * (float) kRows);
    if (c >= 0 && c < n && r >= 0 && r < kRows) return { board, c, r };
    if (std::abs (x) < 4.0f && z > 1.0f && z < 7.7f) return { frameEdge };
    return {};
}

bool SpringaldStage::hitTest (int x, int y) { return held.kind != nothing || hitAt (juce::Point<int> (x, y).toFloat() + kArea.getPosition().toFloat()).kind != nothing; }

void SpringaldStage::say (Hit h, juce::Point<float> p)
{
    auto show = [this] (int i) { tagName = kParams[i].name; tagValue = skc::formatValue (proc.info (i), param (i)); };
    switch (h.kind)
    {
        case board:     tagName = "Step " + juce::String (h.a + 1); tagValue = noteName (juce::jlimit (0, 127, pat().note.load() + sk::steps::rowSemitones (pat().scale.load(), h.b))); break;
        case frameEdge: show (pLands); break;
        case strings:   tagName = "Strings"; tagValue = held.kind == strings ? juce::String (juce::roundToInt (pulled * 100.0f)) + " %" : juce::String ("pull and let go"); break;
        case windlass:  show (pDraw); break;
        case nails:     show (pBuzz); break;
        case ropes:     show (pTwist); break;
        case quiver:    show (pChord); break;
        default:        return;
    }
    tagAt = p; tagT = 1.3f;
}

void SpringaldStage::putBolt (int c, int r)
{
    auto& p = pat(); if (c >= p.length.load()) p.length.store (juce::jlimit (1, sk::steps::kMax, c + 1));      // (past the end of a shorter pattern: it grows)
    p.row[c].store ((std::uint8_t) r); p.on[c].store (1); lastRow = r; if (! running()) shoot (p.noteOf (c), (float) p.velocity[c].load() / 127.0f, c);
}

void SpringaldStage::stageDown (juce::Point<float> lp, const juce::MouseEvent& e)
{
    const auto p = lp + kArea.getPosition().toFloat(); held = hitAt (p); from = last = p; moved = 0.0f; takeOut = wiping = false;
    const int dial = held.kind == windlass ? (int) pDraw : held.kind == nails ? (int) pBuzz : held.kind == ropes ? (int) pTwist : -1;
    if (e.mods.isPopupMenu() && held.kind != board) { if (dial >= 0) resetParam (dial); say (held, p); held = {}; return; }
    switch (held.kind)
    {
        case board:
            ed.strip.beginEdit();
            if (e.mods.isPopupMenu()) { wiping = true; pat().on[held.a].store (0); }
            else if (pat().on[held.a].load() && pat().row[held.a].load() == held.b && held.a < pat().length.load()) { takeOut = true; pat().on[held.a].store (0); }
            else putBolt (held.a, held.b);
            break;
        case frameEdge: case quiver: break;                    // (their lists open when the mouse is let go)
        case strings:   pull = 0.5f; pulled = 0.6f; phase = byHand; break;
        default:        if (dial >= 0) dragBegin (dial); break;
    }
    say (held, p);
}

void SpringaldStage::stageDrag (juce::Point<float> lp, const juce::MouseEvent&)
{
    const auto p = lp + kArea.getPosition().toFloat(), d = p - last; last = p; moved += std::abs (d.x) + std::abs (d.y);
    auto turn = [this] (int i, float amount) { dragSet (juce::jlimit (0.0f, 100.0f, param (i) + amount * 100.0f)); };
    switch (held.kind)
    {
        case board:
        {
            const auto h = hitAt (p); const float x = ((p.x - kX) / kU + art::kBoard[0] * kSin) / kCos, z = ((kY - p.y) / kU + art::kCz - (x * kSin + art::kBoard[0] * kCos) * 0.5f) / kC30; const int n = columns(); juce::ignoreUnused (h);
            const int c = juce::jlimit (0, n - 1, (int) std::floor ((x + art::kBoard[2]) / (2.0f * art::kBoard[2]) * (float) n)), r = juce::jlimit (0, kRows - 1, (int) std::floor ((z - kFoot) / kHigh * (float) kRows));
            if (c == held.a && r == held.b) break;
            const int c0 = held.a, r0 = held.b; held.a = c; held.b = r; if (takeOut) break;
            if (wiping) { for (int i = juce::jmin (c0, c); i <= juce::jmax (c0, c); ++i) pat().on[i].store (0); break; }
            for (int i = c0 + (c > c0 ? 1 : -1); c != c0 && i != c; i += c > c0 ? 1 : -1) { const float u = (float) (i - c0) / (float) (c - c0); if (i < pat().length.load()) { pat().row[i].store ((std::uint8_t) juce::roundToInt (mix ((float) r0, (float) r, u))); pat().on[i].store (1); } }   // (a fast stroke leaves no gaps)
            putBolt (c, r); break;
        }
        case strings:  pull = juce::jlimit (0.1f, 1.0f, 0.5f + (p.y - from.y) / 78.0f); pulled = juce::jlimit (0.25f, 1.0f, 0.25f + 0.75f * pull); break;
        case windlass: turn (pDraw, (d.y + d.x) / 140.0f); wheelV = d.x + d.y > 0.0f ? 6.0f : -6.0f; phase = cocked; drawn = claw = drawTo(); break;
        case nails:    turn (pBuzz, (d.x - d.y) / 140.0f); break;
        case ropes:    turn (pTwist, (d.x - d.y) / 140.0f); break;
        default:       return;
    }
    say (held, p);
}

void SpringaldStage::stageUp (juce::Point<float>, const juce::MouseEvent&)
{
    const auto was = held; held = {};
    switch (was.kind)
    {
        case board:    ed.strip.endEdit(); offIn = juce::jmin (offIn > 0 ? offIn : 6, 6); break;
        case strings:  drawn = claw = juce::jmax (0.3f, pull); pull = -1.0f; phase = cocked; again (pulled); break;
        case windlass: case nails: case ropes: dragEnd(); if (moved > 3.0f) again(); break;
        case frameEdge: if (moved < 6.0f) ed.openLands(); break;
        case quiver:    if (moved < 6.0f) ed.openChords(); break;
        default: break;
    }
}

void SpringaldStage::stageMove (juce::Point<float> lp)
{
    const auto p = lp + kArea.getPosition().toFloat(); const auto h = hitAt (p); hoverBoard = h.kind == board;
    setMouseCursor (h.kind == windlass || h.kind == nails || h.kind == ropes ? juce::MouseCursor::UpDownResizeCursor : h.kind == strings ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::PointingHandCursor);
    if (! (h == hover)) { hover = h; say (h, p); }
}

void SpringaldStage::stageWheel (juce::Point<float> lp, const juce::MouseWheelDetails& w)
{
    const auto p = lp + kArea.getPosition().toFloat(); const auto h = hitAt (p); const float d = w.isReversed ? -w.deltaY : w.deltaY;
    const int i = h.kind == windlass ? (int) pDraw : h.kind == nails ? (int) pBuzz : h.kind == ropes ? (int) pTwist : -1;
    if (i < 0 || std::abs (d) < 0.001f) return;
    if (auto* q = proc.state->getParameter (proc.info (i).id)) { q->beginChangeGesture(); q->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, q->getValue() + (d > 0.0f ? 0.03f : -0.03f))); q->endChangeGesture(); }
    say (h, p);
}

//==============================================================================
void SpringaldEditor::Runes::timerCallback()
{
    // (only the runes are drawn again, and only while there is sound)
    const float lv = juce::jmin (1.0f, std::sqrt (proc.envAgo (0.0f, true)) * 1.7f), was = level;
    level += (lv - level) * (lv > level ? 0.6f : 0.12f); if (level < 0.004f) level = 0.0f;
    if (level > 0.0f || was > 0.0f)
        for (int i = 0; i < 24; ++i) { const float a = kTwoPi * ((float) i + 0.5f) / 24.0f; const auto c = sk::rite::onCircle ({ 280.0f, kRingY }, kRingR, a); repaint (juce::Rectangle<float> (26.0f, 26.0f).withCentre (c).toNearestInt()); }
}

void SpringaldEditor::drawRunes (juce::Graphics& g, juce::Rectangle<float> area) const
{
    const auto& P = sk::rite::pal(); const float level = runes.level, lead = level * 24.0f;
    for (int i = 0; i < 24; ++i)
    {
        const float a = kTwoPi * ((float) i + 0.5f) / 24.0f; const auto c = sk::rite::onCircle ({ 280.0f, kRingY }, kRingR, a);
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
SpringaldEditor::SpringaldEditor (SpringaldProcessor& p)
    : Editor (p, { "Springald", kAbout, drawMark, 560, kHeight, {}, {}, false, 0, "a siege bow that plays bass", true, kStripY }), strip (p, p.engineForUi().pattern()), typed (p), runes (p, *this), stage (p, *this)
{
    setStage (stage);
    addAndMakeVisible (runes); runes.toBack();
    addAndMakeVisible (strip); strip.noteName = noteName; strip.markName = "Accent"; strip.midiEdit = spr::midiEdit;
    strip.ownPattern = [this] { showOff (typed.engineForUi().pattern(), presetNow()); };
    for (int i = 0; i < kNumPresets; ++i) strip.patternNames.add (presets()[(size_t) i].name);
    strip.patternOf = [this] (int i) { showOff (typed.engineForUi().pattern(), i); };

    // two pages of ten dials round the machine, where the rites have theirs
    auto place = [this] (int side, int row, int i, const char* label) { static constexpr float x[2][5] = { { 73, 52, 43, 43, 50 }, { 487, 508, 517, 517, 510 } }, y[5] = { 104, 183, 263, 343, 423 }; auto* d = node (i, label, 0.0f); d->setBounds (juce::roundToInt (x[side][row]) - 42, juce::roundToInt (y[row]) - 33, 84, 84); return d; };
    onPage = { place (0, 0, pDraw, "Draw"), place (0, 1, pSpot, "Spot"), place (0, 2, pBuzz, "Buzz"), place (0, 3, pTwist, "Twist"), place (0, 4, pRange, "Range"),
               place (1, 0, pBright, "Bright"), place (1, 1, pBite, "Bite"), place (1, 2, pSwoop, "Swoop"), place (1, 3, pDrive, "Drive"), place (1, 4, pYard, "Yard"),
               place (0, 0, pLow, "Low note"), place (0, 1, pDrift, "Drift"), place (0, 2, pWidth, "Width"), place (0, 3, pKnock, "Knock"), place (0, 4, pHit, "Landing"),
               place (1, 0, pEnvRise, "Env rise"), place (1, 1, pEnvAmt2, "Depth 2"), place (1, 2, pYardTime, "Yard length"), place (1, 3, pVelocity, "Velocity"), place (1, 4, pTune, "Tune") };
    onPage[4]->valueFn = flightText; onPage[5]->valueFn = [this] (double v) { return hertzText (v, juce::roundToInt (typed.getParam (pFilter))); };

    auto pick = [this] (std::unique_ptr<sk::rite::Pick>& q, int i, const char* title) { q = std::make_unique<sk::rite::Pick> (typed, i, title); q->setTooltip (spr::help (i)); addAndMakeVisible (*q); q->onPick = [this] { relabel(); stage.again(); }; };
    pick (stringB, pString, "String"); pick (chordB, pChord, "Chord"); pick (landsB, pLands, "Lands"); pick (envB, pEnvTo, "Env"); envB->lit = true;
    stringB->group = [] (int i) { return juce::String (i == 0 ? "Strings" : i == sCircuits ? "Circuits" : i == sTables ? "Wavetables" : ""); };
    stringB->wheelStops = [this] (int i) { return i != sOwn || typed.engineForUi().hasOwn(); };
    stringB->onPick = [this] { const int now = juce::roundToInt (typed.getParam (pString)); const bool ask = now == sOwn && (stringWas == sOwn || ! typed.engineForUi().hasOwn()); stringWas = now; relabel(); if (ask) chooseWaves(); else stage.again(); };
    envB->onPick = [this] { if (typed.getParam (pEnvTo) > 0.5f && std::abs (typed.getParam (pEnvAmt)) < 0.5f) typed.setParamFromUi (pEnvAmt, 40.0f); relabel(); stage.again(); };
    auto bar = [this] (std::unique_ptr<sk::rite::Bar>& q, int i, const char* title) { q = std::make_unique<sk::rite::Bar> (typed, i, title); q->setTooltip (spr::help (i)); addAndMakeVisible (*q); q->onRelease = [this] { stage.again(); }; };
    pick (filterB, pFilter, "Filter"); pick (envB2, pEnvTo2, "Env also"); envB2->lit = true;
    envB2->onPick = [this] { if (typed.getParam (pEnvTo2) > 0.5f && std::abs (typed.getParam (pEnvAmt2)) < 0.5f) typed.setParamFromUi (pEnvAmt2, 40.0f); relabel(); stage.again(); };
    bar (glideBar, pGlide, "Glide"); addAndMakeVisible (tabs);
    pictures = std::make_unique<sk::rite::Sources> ("What the bow is strung with", sources(), drawString, [this] { return juce::roundToInt (typed.getParam (pString)); }, [this] (int i) { stringB->choose (i); });
    stringB->opener = [this] { pictures->toggle (*this, { 18, 56, W - 36, stageRect.getBottom() - 56 }); }; stringB->picture = drawString;
    bar (envAmt, pEnvAmt, "Depth"); bar (envFall, pEnvFall, "Fall"); bar (attack, pAttack, "Attack");
    cast = button ("Cast lots", [this] { castLots(); }); cast->setTooltip ("A new machine: the strings, what they shoot at and the knobs, drawn by lot and kept musical. The pattern stays. Undo brings the last one back.");
    for (int i : { pString, pChord, pLands, pEnvTo, pEnvAmt, pEnvFall, pAttack, pFilter, pEnvTo2, pGlide }) claimMain (i);

    for (int i : { pTakes, pVary }) setting (i);
    whatB = settingButton ("", [this] { sk::rite::openList (*whatB, { "The pattern, as a loop", "Takes of one shot" }, option ("renderWhat", 0), [this] (int i) { setOption ("renderWhat", i); }); });
    takesB = settingButton ("", [this] { const int n = option ("renderTakes", 8); sk::rite::openList (*takesB, { "1 take", "4 takes", "8 takes", "16 takes" }, n == 1 ? 0 : n == 4 ? 1 : n == 8 ? 2 : 3, [this] (int i) { static const int k[4] = { 1, 4, 8, 16 }; setOption ("renderTakes", k[i & 3]); }); });
    formatB = settingButton ("", [this] { sk::rite::openList (*formatB, { "The track's own", "Stereo", "5.1", "7.1" }, option ("renderFormat", 0), [this] (int i) { setOption ("renderFormat", i); }); });
    whatB->setTooltip ("What the chip renders: the pattern as a loop that joins up with itself, or takes of the last note you played.");
    takesB->setTooltip ("How many takes of one shot the chip renders: 1, 4, 8 or 16."); formatB->setTooltip ("What the files are rendered in: the track's own format, stereo, 5.1 or 7.1.");
    setting (pVolume);
    setting (p.lfeParam(), "LFE send"); outputSettings();
    settingsPage();
    for (int i = 0; i < kNumDials; ++i) { setting (pRandom + i); for (const auto& k : nodes) if (k->param() == kDials[i]) k->scatter = pRandom + i; }
    listChoices();

    door.open (p, *this, { 18, 56, W - 36, 514 }, typed.engineForUi().pattern(), strip);
    addAndMakeVisible (chip);
    chip.files = [o = out] { std::lock_guard<std::mutex> g (o->m); return o->files; };
    chip.busy = [this] { return renderer.busy(); };
    chip.onDragged = [o = out] (const std::vector<juce::File>& f) { std::lock_guard<std::mutex> g (o->m); for (auto& q : f) o->kept.addIfNotAlreadyThere (q.getFullPathName()); };
    chip.onClick = [this] { renderFiles(); };
    chip.setTooltip ("Click to render the pattern as a loop, or takes of one shot (which, how many and in what format is under the gear). Then drag this into your project. Right-click to save copies or open the folder.");
    relabel(); showPage (0); resized();
   #ifdef SK_GRIMOIRE
    cast->gmFramed = true; chip.gmPrimary = true;
    enableLightMode ([this] { springaldPalette(); stage.relight(); });
   #endif
}

SpringaldEditor::~SpringaldEditor()
{
    renderer.stop();
    std::lock_guard<std::mutex> g (out->m);
    for (auto& f : out->written) if (! out->kept.contains (f)) juce::File (f).deleteFile();
}

void SpringaldEditor::resized()
{
    stageR = stageRect;                                       // (the machine, the panels and the buttons stay where a Rite has them)
    Editor::resized();
    strip.setBounds (18, kStripY, W - 36, sk::steps::Strip::kHeight);
    stage.setBounds (SpringaldStage::kArea); runes.setBounds (getLocalBounds());
    if (cast != nullptr && attack != nullptr)
    {
        auto at = [] (int i, int y, int h) { return juce::Rectangle<int> (18 + i * 133, y, 125, h); }; const int y0 = stageRect.getBottom() + 8, y1 = y0 + 38, y2 = y1 + 41;
        filterB->setBounds (18, y0, 118, 31); glideBar->setBounds (140, y0, 124, 31); envB2->setBounds (268, y0, 158, 31); tabs.setBounds (430, y0, W - 18 - 430, 31);
        stringB->setBounds (at (0, y1, 36)); chordB->setBounds (at (1, y1, 36)); landsB->setBounds (at (2, y1, 36)); cast->setBounds (at (3, y1, 36));
        envB->setBounds (at (0, y2, 28)); envAmt->setBounds (at (1, y2, 28)); envFall->setBounds (at (2, y2, 28)); attack->setBounds (at (3, y2, 28));
    }
    chip.setBounds (W - 18 - 186, H - 76, 186, 28); door.setBounds (W - 18 - 186 - 92, H - 76, 86, 28);
}

void SpringaldEditor::paint (juce::Graphics& g)
{
    Editor::paint (g);
   #ifdef SK_GRIMOIRE
    return;   // (the rings: SkRite.h groundArt)
   #endif
    // the ritual ring, wide enough to stand round the target; it passes behind the title and the buttons
    juce::Graphics::ScopedSaveState s (g); g.reduceClipRegion (6, 54, W - 12, 440);
    const auto& P = sk::rite::pal(); const juce::Point<float> c (280.0f, kRingY);
    glow (g, c, 240.0f, P.glow, 0.05f);
    g.setColour (P.line.withAlpha (0.8f)); g.drawEllipse (c.x - 219.0f, c.y - 219.0f, 438.0f, 438.0f, 1.0f);
    g.setColour (P.line.withAlpha (0.55f)); g.drawEllipse (c.x - 236.5f, c.y - 236.5f, 473.0f, 473.0f, 1.0f);
    sk::rite::tickRing (g, c, kRingR, 72, 3.4f, P.line.withAlpha (0.7f), 0.0f, 6, 1.0f);
}

void SpringaldEditor::chooseWaves()
{
    chooser = std::make_unique<juce::FileChooser> ("A wavetable file, a single cycle, or any tone", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe = juce::Component::SafePointer<SpringaldEditor> (this)] (const juce::FileChooser& c) { if (safe != nullptr && c.getResult().existsAsFile()) safe->loadWaves (c.getResult()); });
}

bool SpringaldEditor::loadWaves (const juce::File& f)
{
    juce::AudioFormatManager fm; fm.registerBasicFormats(); std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (f)); OwnWaves::Cycles c;
    if (r != nullptr && r->lengthInSamples > 0)
    {
        const int n = (int) juce::jmin<juce::int64> (r->lengthInSamples, 1 << 20), ch = juce::jlimit (1, 2, (int) r->numChannels); juce::AudioBuffer<float> b (ch, n); r->read (&b, 0, n, 0, true, ch > 1);
        std::vector<float> x ((size_t) n); for (int i = 0; i < n; ++i) { float v = 0.0f; for (int k = 0; k < ch; ++k) v += b.getSample (k, i); x[(size_t) i] = v / (float) ch; } c = OwnWaves::cut (x, r->sampleRate);
    }
    noteAt = juce::Time::getMillisecondCounter(); if (c.empty()) { waveNote = "That file could not be used"; return false; }
    typed.engineForUi().setOwn (c); waveNote = "Loaded " + f.getFileNameWithoutExtension(); typed.setParamFromUi (pString, (float) sOwn); stringWas = sOwn; typed.updateHostDisplay (juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged (true));
    relabel(); stage.again(); return true;
}

void SpringaldEditor::showPage (int to)
{
    page = juce::jlimit (0, 1, to); for (size_t i = 0; i < onPage.size(); ++i) if (onPage[i] != nullptr) onPage[i]->setVisible ((i < 10) == (page == 0));
    tabs.repaint(); relabel();
}

void SpringaldEditor::Tabs::paint (juce::Graphics& g)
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

void SpringaldEditor::relabel()
{
    for (auto* q : { stringB.get(), chordB.get(), landsB.get(), envB.get(), filterB.get(), envB2.get() }) if (q != nullptr) q->poll();
    for (auto* q : { envAmt.get(), envFall.get(), attack.get(), glideBar.get() }) if (q != nullptr) q->poll();
    if (onPage[0] != nullptr && envB2 != nullptr)
    {
        const int s = juce::roundToInt (typed.getParam (pString));
        if (s != namedFor)
        {   // Spot takes the name and the units it has on this string
            namedFor = s; auto* d = onPage[1]; const auto m = spotMeaning (s); const juce::String t (m.name);
            d->labelFn = [t] { return t; }; d->setTooltip (m.help); d->valueFn = [s] (double v) { return s == fmBell ? "x " + juce::String (1.41 + 3.1 * v * v / 10000.0, 2) : spotText (v, s); }; d->repaint();
        }
        // what does nothing as things stand is greyed (SpringaldMachine.h)
        auto grey = [] (sk::rite::Node* d, bool off, const char* why) { d->setAlpha (off ? 0.4f : 1.0f); const juce::String t = juce::String (spr::help (d->param())) + (off ? why : ""); if (d->getTooltip() != t) d->setTooltip (t); };
        const bool one = typed.getParam (pChord) < 0.5f; const int to1 = juce::roundToInt (typed.getParam (pEnvTo)), to2 = juce::roundToInt (typed.getParam (pEnvTo2));
        grey (onPage[11], one, " Does nothing with one string: choose a Chord.");
        grey (onPage[12], one && s != supersaw && to1 != toWidth && to2 != toWidth, " Does nothing with one string: choose a Chord.");
        grey (onPage[14], typed.getParam (pLands) < 0.5f, " Does nothing while Lands is Never.");
        grey (onPage[15], to1 == toNone && to2 == toNone, " Does nothing while the envelope moves nothing.");
        grey (onPage[16], to2 == toNone, " Does nothing until Env also names a dial.");
        grey (onPage[17], typed.getParam (pYard) < 0.5f && typed.getParam (pRandom + 9) <= 0.0f, " Does nothing while Yard is at 0.");
    }
    if (envFall != nullptr) { const bool on = typed.getParam (pEnvTo) > 0.5f; envAmt->setEnabled (on); envFall->setEnabled (on || typed.getParam (pEnvTo2) > 0.5f); }
    stringWas = juce::roundToInt (typed.getParam (pString));
    static const char* const f[4] = { "Track", "Stereo", "5.1", "7.1" }; const int n = option ("renderTakes", 8);
    if (whatB != nullptr)   whatB->setButtonText (option ("renderWhat", 0) == 0 ? "Render: Pattern" : "Render: Takes");
    if (takesB != nullptr)  takesB->setButtonText ("Takes: " + juce::String (n));
    if (formatB != nullptr) formatB->setButtonText ("Files: " + juce::String (f[juce::jlimit (0, 3, option ("renderFormat", 0))]));
    bool have = false; { std::lock_guard<std::mutex> g (out->m); have = ! out->files.empty(); }
    const bool same = have && renderedHash == soundHash(), loop = wantsLoop();
    chip.busyText = "Rendering"; chip.readyText = ! have ? (loop ? juce::String ("Render the pattern") : "Render " + juce::String (n) + (n == 1 ? " take" : " takes")) : same ? juce::String (loop ? "Drag the pattern" : "Drag the takes") : juce::String ("Render again");
}

void SpringaldEditor::castLots()
{
    sk::roll::Rng r ((std::uint64_t) juce::Random::getSystemRandom().nextInt64()); sk::roll::Lots v; spr::lots (r, v);
    for (const auto& q : v) typed.setParamFromUi (q.first, q.second);
    relabel(); stage.again();
}

juce::uint64 SpringaldEditor::soundHash() const
{
    juce::uint64 h = 1469598103934665603ull; auto mixIn = [&h] (float v) { juce::uint32 b; std::memcpy (&b, &v, 4); h = (h ^ b) * 1099511628211ull; };
    for (int i = 0; i < kNumParams; ++i) mixIn (typed.getParam (i));
    if (juce::roundToInt (typed.getParam (pString)) == sOwn) for (auto v : typed.engineForUi().ownCycles()) mixIn ((float) v);
    mixIn ((float) option ("renderFormat", 0)); if (wantsLoop()) { mixIn ((float) typed.hostBpm.load()); for (char c : typed.engineForUi().pattern().save()) mixIn ((float) c); } else { mixIn ((float) option ("renderTakes", 8)); mixIn ((float) stage.lastNote); } return h;
}

void SpringaldEditor::renderFiles()
{
    render::Job j; j.params.resize ((size_t) kNumParams); for (int i = 0; i < kNumParams; ++i) j.params[(size_t) i] = typed.getParam (i);
    const int f = option ("renderFormat", 0), mode = typed.getOutputMode(); const bool loop = wantsLoop();
    j.format = f == 0 ? (mode == 3 ? 2 : mode == 2 ? 1 : 0) : f - 1; j.takes = loop ? 1 : juce::jlimit (1, 16, option ("renderTakes", 8)); j.note = stage.lastNote; j.hold = typed.getParam (pRange) * 0.01f > (float) kHeld ? 1.4 : 0.0;
    j.sr = typed.engineSampleRate() > 1000.0 ? typed.engineSampleRate() : 48000.0; j.bpm = typed.hostBpm.load(); j.lfe = typed.getParam (typed.lfeParam()) * 0.01; j.seed = typed.currentSeed(); if (juce::roundToInt (typed.getParam (pString)) == sOwn) j.own = typed.engineForUi().ownCycles(); if (loop) j.pattern = typed.engineForUi().pattern().save();
    renderedHash = soundHash();
    const auto folder = sk::render::renderFolder ("Springald"); const int idx = typed.getPresetIndex();
    const auto what = loop ? juce::String (juce::roundToInt (j.bpm)) + " BPM" : noteName (j.note);
    const auto base = juce::File::createLegalFileName ("Springald - " + (juce::isPositiveAndBelow (idx, typed.numPresets()) ? typed.presetName (idx) : juce::String ("Custom")) + " " + what + " - " + juce::Time::getCurrentTime().formatted ("%H%M%S") + "-" + juce::String (++renderNo));
    renderer.request ([j, loop, folder, base, o = out] (juce::File& first, const std::atomic<bool>& cancel)
    {
        std::vector<juce::File> files; auto undo = [&files] { for (auto& w : files) w.deleteFile(); return false; };
        folder.createDirectory();
        for (int k = 0; k < j.takes; ++k)
        {
            const auto a = loop ? render::loop (j, &cancel) : render::take (j, k, &cancel); if (a.empty() || cancel.load()) return undo();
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

void SpringaldEditor::tick()
{
    for (const auto& k : nodes) k->pollScatter();
    // the settings and the about page stand in front of the machine
    { auto* over = getComponentAt (juce::Point<int> (280, 300)); const bool front = over != nullptr && over != this && over != &stage && ! stage.isParentOf (over); if (stage.isVisible() == front) stage.setVisible (! front); }
    // another preset, or a project: the pattern came with it, key and all; an empty one takes the preset's key and scale
    const int idx = typed.getPresetIndex();
    if (const int loads = typed.presetLoads(); idx != presetSeen || loads != loadsSeen)
    {
        if (presetSeen != -2) { auto& p = typed.engineForUi().pattern(); if (p.empty() && idx >= 0 && idx < kNumPresets) { p.scale.store (presetTune (idx).scale); strip.suggestKey (presetTune (idx).key); } stage.rootNote(); }
        presetSeen = idx; loadsSeen = loads;
    }
    relabel(); chip.repaint();
}

void SpringaldEditor::status (juce::String& s)
{
    if (waveNote.isNotEmpty() && juce::Time::getMillisecondCounter() - noteAt < 4000) { s = waveNote; return; }
    s = typed.engineForUi().pattern().empty() ? "Click the target, or press Play" : "Pull the strings and let go";
}

void SpringaldEditor::footer (juce::String& left, juce::String& right)
{
    Editor::footer (left, right);
    left << "   .   " << noteName (stage.lastNote);
}
