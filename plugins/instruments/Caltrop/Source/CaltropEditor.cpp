#include "CaltropEditor.h"
#include "CaltropSources.h"
#include "CaltropAssets.h"
#include <cmath>

using namespace clt;
using sk::rite::glow;

namespace
{
    constexpr float kPiF = sk::rite::kPi, kTwoPi = sk::rite::kTwoPi;
    const juce::Colour kShade (0xff140c1c), kGutLine (0xffcaa56a);

    void caltropPalette()
    {
        auto& P = sk::rite::pal();
        P.bg = juce::Colour (0xff120d18);
        P.panel = juce::Colour (0xff231a33);
        P.line = juce::Colour (0xff3d3450);
        P.ink = juce::Colour (0xffefe6d4);
        P.dim = juce::Colour (0xffa297b8);
        P.accent = juce::Colour (0xff6db8f2);
        P.accent2 = juce::Colour (0xfff3e6cb);
        P.glow = juce::Colour (0xff6db8f2);
       #ifdef SK_GRIMOIRE
        sk::rite::grimoirePalette (P.accent, P.glow);   // the grimoire look: its greys round the machine's own colour
       #endif
    }

    // the mark beside the title: a caltrop, three spikes and a fourth towards you
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
       #ifdef SK_GRIMOIRE
    {
        const auto m = r.getCentre();
        const auto a = sk::rite::pal().accent, k = sk::gm::ink();
        g.setColour (a); for (float t : { 0.0f, 2.094f, 4.189f }) g.drawLine ({ m, { m.x + 7.2f * std::sin (t), m.y - 7.2f * std::cos (t) } }, 1.7f);
        g.setColour (k); g.fillEllipse (m.x - 2.2f, m.y - 2.2f, 4.4f, 4.4f);
        return;
    }
       #endif
        const auto m = r.getCentre().translated (0.0f, 1.5f); g.setColour (c);
        for (float a : { 0.0f, 0.36f * kTwoPi, 0.64f * kTwoPi })
        {
            juce::Path p; p.addTriangle (sk::rite::onCircle (m, 11.0f, a), sk::rite::onCircle (m, 2.6f, a + 0.25f * kTwoPi), sk::rite::onCircle (m, 2.6f, a - 0.25f * kTwoPi)); g.fillPath (p);
        }
        g.setColour (sk::rite::pal().accent); g.fillEllipse (juce::Rectangle<float> (6.0f, 6.0f).withCentre (m));
    }

    const char* const kAbout =
        "Caltrop is one small machine: something to strike, loose things lying on it, and a lid on a press above them.\n\n"
        "The lid is the whole of open and closed. Shut, it pins the loose things and stills the metal. Open, both ring. Pull the lever or the lid while it rings, and you hear it move. Under changes what is struck, Loose what lies on it: gut strings make a snare, a bare bronze plate makes a hat, and there is a lot between them.\n\n"
        "The parts work by hand. The four shields strike it shut, half open and open, and the last one stamps the lid down. Hit the drum itself anywhere from the middle to the edge. Pull a stick back and let go. Tap the wheel for the list of rolls and drag it for the speed.\n\n"
        "Keys 36 to 47 are pads, with 38 and 46 open, 42 shut, 44 the foot and 37 the rim, as on most drum maps. From key 48 up there is an octave each of shut, half open and open, tuned by the key. The mod wheel opens the lid and a foot pedal shuts it. A ratchet or a shake goes on for as long as the key is down, in time with your project.\n\n"
        "The steps at the bottom play it as a pattern, in time with your project or from the Play button. The slider under a step is its velocity. Shift-click a step for a ring: it plays open where the row is shut, and shut where it is open. A preset brings its own pattern into the letter on show: Edit, Undo gives you yours back and keeps the sound.\n\n"
        "The row under the buttons comes after the machine: a hex with one dial (Ring, Comb, Shards, Rust) and a low cut that can peak. In Under, the circuits (Analog, Slap, FM, Noise, Nine, XOR, Grains) stand under the same lid: Tip is their brightness, Spot their character.\n\n"
        "A pattern has up to 32 steps on every row. Right-click a step for its chance, repeats and more; A to D are four patterns; drag MIDI into your project. Right-drag a dial to let every hit move it a little by chance.\n\n"
        "Muster shows every machine of the project (Deadfall, Caltrop, Springald, Testudo, Palisade): they start together, change patterns together, and can duck, shake or stop each other.\n\n"
        "Click the chip to render takes of this sound, then drag them into your project: stereo, 5.1 or 7.1. The knobs under the gear shape the press, the body, the rattle and the yard.";

    juce::String num (int i) { return juce::String (i).paddedLeft ('0', 2); }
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
    // the size of each band the coals show: a plain 2048-point transform (Blackman window). kFft and the window stand outside the
    // function because the Windows compiler does not let a lambda use a function's own constant without capturing it
    constexpr int kFft = 2048;
    std::array<float, kFft> blackman()
    {
        std::array<float, kFft> w {};
        for (int i = 0; i < kFft; ++i) { const double a = 2.0 * juce::MathConstants<double>::pi * i / kFft; w[(size_t) i] = (float) (0.42 - 0.5 * std::cos (a) + 0.08 * std::cos (2.0 * a)); }
        return w;
    }
    void transform (const float* in, float* mag)
    {
        constexpr int N = kFft; static const std::array<float, kFft> t = blackman();
        static std::array<float, N> re, im;                                // (message thread only)
        for (int i = 0, j = 0; i < N; ++i) { re[(size_t) j] = in[i] * t[(size_t) i]; im[(size_t) j] = 0.0f; int b = N >> 1; while (b > 0 && (j & b)) { j ^= b; b >>= 1; } j |= b; }
        for (int len = 2; len <= N; len <<= 1)
        {
            const double a = -2.0 * juce::MathConstants<double>::pi / len; const float wr = (float) std::cos (a), wi = (float) std::sin (a);
            for (int i = 0; i < N; i += len)
            {
                float cr = 1.0f, ci = 0.0f;
                for (int k = 0; k < len / 2; ++k)
                {
                    const auto p = (size_t) (i + k), q = p + (size_t) (len / 2); const float xr = re[q] * cr - im[q] * ci, xi = re[q] * ci + im[q] * cr;
                    re[q] = re[p] - xr; im[q] = im[p] - xi; re[p] += xr; im[p] += xi; const float n = cr * wr - ci * wi; ci = cr * wi + ci * wr; cr = n;
                }
            }
        }
        for (int i = 0; i < N / 2; ++i) mag[i] = std::hypot (re[(size_t) i], im[(size_t) i]) / (float) N;
    }
    float jump (float z) { return 0.95f * (1.0f - std::exp (-juce::jmax (0.0f, z) / 9.0f)); }   // how high a loose thing is drawn
    constexpr int kLidOf[kNumUnder] = { 0, 1, 2, 3, 0, 2, 2, 2, 2, 2, 2, 2, 2 };   // (the circuits stand on the iron's plate, under its lid)
    constexpr juce::uint32 kVoltCol[kNumVolts] = { 0xffff9a4a, 0xfff2c14a, 0xff6ed4ff, 0xffd8e4ee, 0xffc9b46a, 0xff7ff0a0, 0xffc79bff };
}

juce::AudioProcessorEditor* CaltropTraits::createEditor (sk::SkProcessorBase& p)
{
    caltropPalette();
    return sk::rite::makeEditor<CaltropEditor> (static_cast<CaltropProcessor&> (p));
}

//==============================================================================
void CaltropSprites::build (float pixelsPerUnit)
{
    px = pixelsPerUnit; parts.clear();
    const float r = px / art::kPx;
    for (int s = 0; s < art::kNumSheets; ++s)
    {
        int size = 0; const char* data = CaltropAssets::getNamedResource (("caltrop_" + juce::String (s) + "_png").toRawUTF8(), size);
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

const CaltropSprites::Part* CaltropSprites::find (const juce::String& name) const
{
    const auto it = parts.find (name.toStdString());
    return it == parts.end() ? nullptr : &it->second;
}

//==============================================================================
CaltropStage::CaltropStage (CaltropProcessor& p, CaltropEditor& e) : Stage (p), typed (p), ed (e)
{
    setOpaque (true);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    followPattern(); spectrum.assign (1024, 0.0f);
    const auto& t = p.engineForUi().motionTrace(); evAt = t.evAt.load(); lid = lidShown = t.lid.load();

    // a trough of coals round the drum: each glows with its own band of the sound, low at the front and high at the back
    for (int i = 0; i < 48; ++i)
    {
        const float a = ((float) i + 0.5f) / 48.0f * kTwoPi, s = std::round (a / (kPiF * 0.25f)) * kPiF * 0.25f, r = 3.42f * std::cos (kPiF / 8.0f) / std::cos (a - s);
        coals.push_back ({ r * std::sin (a), -r * std::cos (a), i < 24 ? i : 47 - i, (3.0f + (float) (i * 7 % 5) * 0.35f) * 0.87f });
    }
    for (int i = 0; i < 26; ++i) { const float a = (float) i * 2.39996f, r = 0.28f + 1.62f * std::sqrt (((float) i + 0.5f) / 26.0f); things.push_back ({ r * std::cos (a), r * std::sin (a), i % 4, i % 16, rng.nextFloat() * 7.0f }); }
    static const juce::uint32 tones[3] = { 0xffc9964f, 0xff8a5f34, 0xffe0b878 };
    for (int i = 0; i < 150; ++i) { const float a = (float) i * 2.39996f, r = 1.95f * std::sqrt (((float) i + 0.5f) / 150.0f); grains.push_back ({ r * std::cos (a), r * std::sin (a), i * 7 % 16, (0.8f + rng.nextFloat() * 1.1f) * 0.87f, juce::Colour (tones[i % 3]) }); }
    auto behind = [] (const auto& a, const auto& b) { return a.y > b.y; };                          // (what is further away is drawn first)
    std::sort (coals.begin(), coals.end(), behind); std::sort (things.begin(), things.end(), behind); std::sort (grains.begin(), grains.end(), behind);
    clock.startTimerHz (60);
}

CaltropStage::~CaltropStage()
{
    clock.stopTimer();
    if (held.kind == arm || held.kind == lidPart) typed.postEvent (Dsp::evLidGo);
    if (held.kind == pad || wheelOn || offIn > 0) typed.postEvent (Dsp::evOff);
}

// a window opened, a preset or a project: the pad is the pattern's, and the preset's own while there is no pattern
void CaltropStage::followPattern()
{
    const auto& pat = typed.engineForUi().pattern(); lastPad = presetExtra (typed.getPresetIndex()).pad;
    if (! pat.empty()) for (int i = 0; i < 4; ++i) if (keyOf (i) == pat.note.load()) lastPad = i;
}

void CaltropStage::strike (int i, float velocity, bool oneStick)
{
    if (i < 3 && ed.row() == 0) lastPad = i;
    padV[(size_t) juce::jlimit (0, 3, i)] = 2.0f;
    typed.postEvent (Dsp::evStrike, (float) i, velocity, oneStick ? 1.0f : 0.0f);
}

void CaltropStage::strikeAndLeave (float velocity)
{
    strike (padNow(), velocity); offIn = choice (pRoll) > 3 ? 54 : 12;
}

int CaltropStage::padNow() const
{
    const int r = ed.row(); const int k = r > 0 ? typed.engineForUi().pattern().laneKey[r].load() : -1; return k < 0 ? lastPad : juce::jlimit (0, 2, padOf (k).how);
}
float CaltropStage::param (int i) const { return ed.val (i); }
void CaltropStage::setValue (int i, float v) { ed.setVal (i, v); }
void CaltropStage::resetValue (int i) { if (ed.row() == 0 || CaltropEditor::isGlobal (i)) resetParam (i); else ed.setVal (i, proc.info (i).def); }
void CaltropStage::dragBegin (int i) { if (ed.row() == 0) Stage::dragBegin (i); else dragging = i; }
void CaltropStage::dragSet (float v) { if (dragging >= 0) ed.setVal (dragging, v); else Stage::dragSet (v); }
void CaltropStage::dragEnd() { if (dragging >= 0) dragging = -1; else Stage::dragEnd(); }

//------------------------------------------------------------------------------ what the engine did since the last frame
void CaltropStage::readTrace()
{
    const auto& t = typed.engineForUi().motionTrace(); const auto ev = t.evAt.load (std::memory_order_acquire);
    if (ev - evAt > 32) evAt = ev - juce::jmin<std::uint32_t> (ev, 8);
    for (; evAt != ev; ++evAt)
    {
        const auto q = evAt % Trace::kEvents; const float v = t.evValue[q].load (std::memory_order_relaxed);
        if (t.evKind[q].load (std::memory_order_relaxed) == evLand)
        {
            const int s = t.evStick[q].load (std::memory_order_relaxed) & 1; auto& a = sticks[(size_t) s]; a.u = 0.0f; a.hold = 0.034f; a.v = 2.0f + 5.0f * v;
            if (sk::motion::on()) { burst (3 + (int) (9.0f * v), art::kTipX[s], art::kTipY[s], v); if (ripples.size() > 5) ripples.erase (ripples.begin()); ripples.push_back ({ 1.0f, v }); shake = juce::jmax (shake, v * 0.35f); }
            if (choice (pRoll) > 0) wheelV = juce::jmax (wheelV, 5.0f);
        }
        else if (sk::motion::on()) shake = juce::jmax (shake, 0.4f * v);
    }
    const auto rl = std::memory_order_relaxed;
    lid = t.lid.load (rl); struck = t.struck.load (rl); rattle = juce::jmax (t.rattle.load (rl), rattle * 0.8f); shaking = t.shaking.load (rl); for (size_t i = 0; i < height.size(); ++i) height[i] = t.thing[i].load (rl);
}

void CaltropStage::listen (float dt)
{
    const auto& t = typed.engineForUi().motionTrace(); const auto now = t.at.load (std::memory_order_acquire);
    float in[2048], mag[1024], peak = 0.0f; const bool fresh = now != heardAt; heardAt = now;
    if (fresh) { for (int i = 0; i < 2048; ++i) { in[i] = t.sound[(now - 2048u + (std::uint32_t) i) % Trace::kSound].load (std::memory_order_relaxed); peak = juce::jmax (peak, std::abs (in[i])); } }
    energy = juce::jmax (peak, energy * 0.8f); if (energy < 0.0005f) energy = 0.0f;
    if (energy > 0.0f) { if (peak > 0.0f) transform (in, mag); else std::fill (mag, mag + 1024, 0.0f); for (size_t i = 0; i < 1024; ++i) spectrum[i] = 0.55f * spectrum[i] + 0.45f * mag[i]; }
    else std::fill (spectrum.begin(), spectrum.end(), 0.0f);
    const float hz = (float) (typed.engineSampleRate() > 1000.0 ? typed.engineSampleRate() : 48000.0) / 2048.0f; auto edge = [] (float b) { return 120.0f * std::pow (130.0f, b / 23.0f); };
    for (int b = 0; b < 24; ++b)
    {
        const int a = juce::jmax (1, (int) (edge ((float) b - 0.5f) / hz)), z = juce::jmax (a + 1, (int) (edge ((float) b + 0.5f) / hz)); float m = 0.0f; for (int i = a; i < z && i < 1024; ++i) m = juce::jmax (m, spectrum[(size_t) i]);
        bands[(size_t) b] = m > 1.0e-6f ? std::pow (juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (m) + 80.8f) / 45.3f), 1.3f) : 0.0f;
    }
    for (auto& c : coals) { const float e = bands[(size_t) c.band]; c.v += (e - c.v) * easeTo (dt, e > c.v ? 60.0f : 9.0f); if (c.v < 0.01f) c.v = 0.0f; }
}

void CaltropStage::burst (int n, float x, float y, float v)
{
    for (int i = 0; i < n && sparks.size() < 140; ++i)
    {
        const float a = rng.nextFloat() * kTwoPi, s = (1.5f + rng.nextFloat() * 4.0f) * (0.35f + v);
        sparks.push_back ({ x, y, art::kSkin + 0.1f, std::sin (a) * s, -std::cos (a) * s * 0.6f, (1.4f + rng.nextFloat() * 4.0f) * (0.4f + v), 1.0f });
    }
}

//------------------------------------------------------------------------------ sixty times a second while something moves
void CaltropStage::frameTick()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    const float dt = juce::jlimit (0.004f, 0.05f, lastMs > 0.0 ? (float) (now - lastMs) * 0.001f : 0.016f); lastMs = now;
    time += dt; update (dt);
}

void CaltropStage::update (float dt)
{
    if (offIn > 0 && --offIn == 0) typed.postEvent (Dsp::evOff);
    typed.copyView (view); readTrace(); listen (dt);
    if (settle > 0 && --settle == 0) dirty = true;

    const float lidWas = lidShown; lidShown += (lid - lidShown) * easeTo (dt, 45.0f); if (std::abs (lid - lidShown) < 0.0005f) lidShown = lid;
    shake *= std::exp (-dt * 9.0f); if (shake < 0.02f) shake = 0.0f;
    tagT = juce::jmax (0.0f, tagT - dt);

    // the sticks: down for a moment when they land, thrown back, then waiting above the drum; lower while a roll runs
    float moves = std::abs (lidShown - lidWas);
    for (auto& a : sticks)
    {
        const float was = a.u;
        if (a.pull >= 0.0f) a.u += (a.pull - a.u) * easeTo (dt, 25.0f);
        else if (a.hold > 0.0f) { a.hold -= dt; a.u = 0.0f; moves += 1.0f; }
        else { const float to = view.rolling ? 0.28f : 0.52f; a.v += (to - a.u) * 260.0f * dt; a.v *= std::exp (-dt * 14.0f); a.u = juce::jlimit (0.0f, 1.0f, a.u + a.v * dt); if (std::abs (to - a.u) < 0.004f && std::abs (a.v) < 0.05f) { a.u = to; a.v = 0.0f; } }
        moves += std::abs (a.u - was);
    }
    // the wheel turns while a roll runs, a tooth for every blow
    const float speed = view.rolling ? (float) kRates[juce::jlimit (0, 7, choice (pRate))] * 0.9f : 0.0f; wheelV += (speed - wheelV) * easeTo (dt, 6.0f); if (wheelV < 0.05f) wheelV = 0.0f; else wheelA = std::fmod (wheelA + wheelV * dt * 28.0f, 90.0f);
    for (int i = 0; i < 4; ++i) { const float to = i == padDown ? 2.0f : 0.0f, d = to - padV[(size_t) i]; padV[(size_t) i] = std::abs (d) < 0.02f ? to : padV[(size_t) i] + d * easeTo (dt, to > 0.0f ? 60.0f : 13.0f); moves += std::abs (d); }
    for (size_t i = ripples.size(); i-- > 0;) { ripples[i].life -= dt * 4.5f; if (ripples[i].life <= 0.0f) ripples.erase (ripples.begin() + (long) i); }
    for (size_t i = sparks.size(); i-- > 0;) { auto& q = sparks[i]; q.vz -= 11.0f * dt; q.x += q.vx * dt; q.y += q.vy * dt; q.z += q.vz * dt; q.life -= dt * 3.0f; if (q.life <= 0.0f) { sparks[i] = sparks.back(); sparks.pop_back(); } }
    float glowing = 0.0f; for (const auto& c : coals) glowing += c.v;

    // still: nothing is drawn, so an idle window costs nothing
    float sum = (float) padNow() + 7.0f * (float) ed.row(); for (int i : { pUnder, pThings, pLoose, pRoll, pRate, pGap }) sum = sum * 1.7f + param (i);
    const bool moving = view.awake != 0 || energy > 0.0f || moves > 0.0005f || shake + tagT + wheelV + glowing > 0.0f || ! ripples.empty() || ! sparks.empty() || ! juce::exactlyEqual (sum, lastSum);
    lastSum = sum;
    if (moving || dirty || ! quietShown)
    {
        frameDt = dt; stale = true; quietShown = ! moving;
        // (two pieces, so that the dials beside the machine are not drawn again)
        repaint (juce::Rectangle<int> (125 - kArea.getX(), 0, 310, 140)); repaint (juce::Rectangle<int> (0, 100, kArea.getWidth(), kArea.getHeight() - 100));
        if (dirty) repaint();
    }
}

//------------------------------------------------------------------------------ drawing
juce::Rectangle<float> CaltropStage::partBounds (const juce::String& name, float dx, float dy) const
{
    for (const auto& q : art::kSprites)
        if (name == q.name)
        {
            const float f = kU / art::kPx;
            return { ((float) q.ox - art::kW * 0.5f) * f + kX + dx, ((float) q.oy - art::kH * 0.5f) * f + kY + dy, (float) q.w * f, (float) q.h * f };
        }
    return {};
}

void CaltropStage::put (juce::Graphics& g, const juce::String& name, float dx, float dy)
{
    if (const auto* p = sprites.find (name))
    {
        const float r = sprites.scale() / art::kPx, ox = (kX - (float) kArea.getX()) * physNow - art::kW * 0.5f * r, oy = (kY - (float) kArea.getY()) * physNow - art::kH * 0.5f * r;
        g.drawImageAt (p->image, juce::roundToInt (ox) + p->x + juce::roundToInt (dx * physNow) + shift.x, juce::roundToInt (oy) + p->y + juce::roundToInt (dy * physNow) + shift.y);
    }
}

void CaltropStage::paint (juce::Graphics& g)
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

void CaltropStage::render (float phys)
{
    frameDt = 0.0f; const bool calm = ! sk::motion::on();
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
    auto oval = [&g] (juce::Point<float> c, float r) { g.fillEllipse (c.x - r, c.y - r * 0.5f, 2.0f * r, r); };
    const auto& P = sk::rite::screenPal(); const int un = juce::jlimit (0, kNumUnder - 1, choice (pUnder)), lo = juce::jlimit (0, kNumLoose - 1, choice (pThings)); const float am = param (pLoose) * 0.01f;
    const float h = lift(), dx = shaking * (calm ? 0.9f : 3.5f), skinY = sy (0.0f, art::kSkin), cx = kX + dx;

    draw2 ([&]
    {
        ed.drawRunes (g, kArea.toFloat());
        for (const auto& c : coals)
        {
            const juce::Point<float> q { sx (c.x), sy (c.y, art::kDeck + 0.1f) }; g.setColour (juce::Colour (0xff2b2333)); g.fillEllipse (q.x - c.size * 1.25f, q.y - c.size * 0.85f, c.size * 2.5f, c.size * 1.7f);
            if (c.v > 0.02f)
            {
                glow (g, q, 7.0f + 11.0f * c.v, juce::Colour (0xffff7832), c.v * 0.8f);
                g.setColour (juce::Colour::fromFloatRGBA (1.0f, 0.51f + 0.43f * c.v, 0.27f + 0.47f * c.v * c.v, 0.25f + 0.75f * c.v)); g.fillEllipse (q.x - c.size * 1.15f, q.y - c.size * 0.8f, c.size * 2.3f, c.size * 1.6f);
            }
        }
    });
    put (g, "wheelS"); put (g, "wheel_" + juce::String ((int) (wheelA / 10.0f) % 9));
    put (g, "postR"); put (g, "postL"); put (g, "under" + juce::String (un >= voltFirst ? (int) iron : un), dx);
    draw2 ([&]
    {
        if (un >= voltFirst)
        {   // a circuit: dark glass let into the plate, with the sound itself running round it
            const auto col = juce::Colour (kVoltCol[un - voltFirst]); auto ell = [&] (float r) { return juce::Rectangle<float> (cx - r * kU, skinY - r * kU * 0.5f, 2.0f * r * kU, r * kU); };
            g.setColour (juce::Colour (0xff0b0d14)); g.fillEllipse (ell (1.86f)); g.setColour (juce::Colour (0xff3d4252)); g.drawEllipse (ell (1.86f), 1.6f); g.setColour (col.withAlpha (0.18f)); g.drawEllipse (ell (1.7f), 1.0f); g.drawEllipse (ell (0.62f), 1.0f);
            for (int i = 0; i < 24; ++i) { const float a = kTwoPi * (float) i / 24.0f, c = std::cos (a), s = std::sin (a); g.setColour (col.withAlpha (i % 6 == 0 ? 0.55f : 0.25f)); g.drawLine (cx + c * 1.62f * kU, skinY + s * 0.81f * kU, cx + c * 1.7f * kU, skinY + s * 0.85f * kU, 1.0f); }
            const auto& t = typed.engineForUi().motionTrace(); const auto at = t.at.load (std::memory_order_acquire); const float on = juce::jlimit (0.0f, 1.0f, struck * 1.6f + energy * 0.6f); juce::Path p; constexpr int N = 180;
            for (int i = 0; i <= N; ++i)
            {
                const float edge = juce::jmin (1.0f, (float) juce::jmin (i, N - i) / 14.0f), v = on < 0.004f || at < 2000u ? 0.0f : juce::jlimit (-1.0f, 1.0f, t.sound[(at - 1u - (juce::uint32) i * 5u) % (juce::uint32) clt::Trace::kSound].load (std::memory_order_relaxed) * 1.8f) * edge;
                const float a = kTwoPi * (float) i / (float) N - 1.5708f, r = (1.16f + 0.4f * v) * kU; if (i == 0) p.startNewSubPath (cx + std::cos (a) * r, skinY + std::sin (a) * r * 0.5f); else p.lineTo (cx + std::cos (a) * r, skinY + std::sin (a) * r * 0.5f);
            }
            g.setColour (col.withAlpha (0.10f + 0.22f * on)); g.strokePath (p, juce::PathStrokeType (5.0f)); g.setColour (col.withAlpha (0.55f + 0.45f * on)); g.strokePath (p, juce::PathStrokeType (1.6f));
        }
        const float a = juce::jlimit (0.0f, 0.55f, struck * 0.8f);
        if (a > 0.02f) { juce::Graphics::ScopedSaveState s (g); g.addTransform (juce::AffineTransform::scale (1.0f, 0.5f, cx, skinY)); glow (g, { cx, skinY }, 2.1f * kU, un >= voltFirst ? juce::Colour (kVoltCol[un - voltFirst]) : un == glass ? juce::Colour (0xff78d2ff) : juce::Colour (0xffffb45a), a * 0.9f); }
        for (const auto& r : ripples) { const float q = (1.0f - r.life) * 2.05f * kU; g.setColour ((un == skin ? juce::Colour (0xff964632) : juce::Colour (0xfffff0d2)).withAlpha (juce::jlimit (0.0f, 1.0f, r.life * 0.7f * r.v))); g.drawEllipse (cx - q, skinY - q * 0.5f, 2.0f * q, q, 1.4f); }
        const float u = juce::jlimit (0.0f, 1.0f, h / art::kLift); g.setColour (kShade.withAlpha (0.42f - 0.26f * u)); oval ({ cx, skinY }, (1.44f - 0.1f * u) * kU);
    });

    // the loose things lie where they fell; the engine says how high each one is
    auto roof = [h] (float x, float y) { return std::hypot (x, y) < 1.4f ? h : 9.0f; };
    if (lo == gut) draw2 ([&]
    {
        const int n = juce::jmax (3, juce::roundToInt (9.0f * (0.3f + 0.7f * am)));
        for (int i = 0; i < n; ++i)
        {
            const float o = ((float) i - (float) (n - 1) * 0.5f) * 3.4f / 9.0f, L = std::sqrt (juce::jmax (0.1f, 2.02f * 2.02f - o * o)), b = calm ? 0.0f : juce::jmin (0.35f, jump (height[(size_t) (i % 16)]) * 0.5f);
            const float w = calm ? 0.0f : std::sin (now * 60.0f + (float) i * 2.0f) * juce::jmin (1.0f, rattle * 3.0f) * 2.1f, y0 = skinY - o * 0.5f * kU;
            juce::Path p; p.startNewSubPath (cx - L * kU, y0); p.quadraticTo (cx, y0 - 2.0f * b * kU * kC30 + w, cx + L * kU, y0);
            g.setColour (juce::Colour (0xff281824).withAlpha (0.85f)); g.strokePath (p, juce::PathStrokeType (3.0f)); g.setColour (kGutLine); g.strokePath (p, juce::PathStrokeType (1.5f));
        }
    });
    else if (lo == sand) draw2 ([&]
    {
        const int n = juce::roundToInt (150.0f * (0.25f + 0.75f * am)); int i = 0;
        for (const auto& q : grains) { if (i++ >= n && (float) q.index > 15.0f * am) continue; const float z = juce::jmin (roof (q.x, q.y), jump (height[(size_t) q.index]) * (0.4f + 0.35f * q.size)); g.setColour (q.c); g.fillRect (sx (q.x) + dx - q.size, sy (q.y, art::kSkin + z) - q.size, q.size * 2.0f, q.size * 1.8f); }
    });
    else if (lo != none)
        for (const auto& q : things)
        {
            if ((float) q.index >= 16.0f * (0.25f + 0.75f * am) * (lo == coins ? 0.75f : 1.0f)) continue;
            const float z = juce::jmin (roof (q.x, q.y), jump (height[(size_t) q.index])), x = sx (q.x) + dx + (calm ? 0.0f : std::sin (now * 50.0f + (float) q.index) * juce::jmin (1.0f, rattle) * 1.7f), y = sy (q.y, art::kSkin + z);
            if (z > 0.05f) draw2 ([&] { g.setColour (kShade.withAlpha (0.28f)); oval ({ sx (q.x) + dx, sy (q.y, art::kSkin) }, 4.3f); });
            const int k = (q.kind + (z > 0.06f ? (int) (now / 0.06f + q.turn) : 0)) % 4; put (g, "lz" + juce::String (lo) + "_" + juce::String (k), x - kX, y - kY - art::kCz * kU);
        }

    const float sway = calm || h < 0.1f ? 0.0f : std::sin (now * 50.0f) * juce::jlimit (0.0f, 1.0f, struck) * 0.8f;
    put (g, "lid" + juce::String (kLidOf[un]), dx * 0.4f, -h * kC30 * kU + sway); put (g, "arm_" + num (armFrame())); put (g, "postF");
    for (int s = 0; s < 2; ++s) { const juce::String n (s == 0 ? "L" : "R"); put (g, "stand" + n); put (g, "stick" + n + "_" + num (juce::roundToInt (juce::jlimit (0.0f, 1.0f, sticks[(size_t) s].u) * (float) (art::kSticks - 1)))); }
    put (g, "shB");
    for (int i = 0; i < 4; ++i)
    {
        const float v = padV[(size_t) i]; const auto b = partBounds ("sh" + juce::String (i) + "_1");
        if (v > 0.1f) draw2 ([&] { glow (g, b.getCentre(), 45.0f, P.glow, v * 0.3f); });
        put (g, "sh" + juce::String (i) + "_" + juce::String (juce::jlimit (0, 2, juce::roundToInt (v))));
        if (i == lastPad) draw2 ([&] { const auto r = partBounds ("sh" + juce::String (i) + "_0"); g.setColour (P.accent2); g.fillEllipse (r.getCentreX() - 2.1f, r.getBottom() + 2.3f, 4.2f, 4.2f); });
    }
    draw2 ([&]
    {
        for (const auto& q : sparks)
        {
            const float x = sx (q.x), y = sy (q.y, q.z);
            if (un == skin || un == bone) { g.setColour (juce::Colour (0xfff0e4cd).withAlpha (juce::jlimit (0.0f, 1.0f, q.life * 0.7f))); g.fillEllipse (x - 1.6f, y - 1.6f, 3.2f, 3.2f); }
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
CaltropStage::Hit CaltropStage::hitAt (juce::Point<float> p) const
{
    for (int i = 0; i < 4; ++i) { const auto b = partBounds ("sh" + juce::String (i) + "_0"); if (std::hypot ((p.x - b.getCentreX()) / b.getWidth(), (p.y - b.getCentreY()) / b.getHeight()) < 0.53f) return { pad, i }; }
    for (int s = 0; s < 2; ++s)
    {
        const juce::String n (s == 0 ? "stickL_" : "stickR_"); const auto rest = partBounds (n + "00");
        if (partBounds (n + num (juce::roundToInt (0.5f * (float) (art::kSticks - 1)))).expanded (5.0f).contains (p) && (s == 0 ? p.x < rest.getRight() - 23.0f : p.x > rest.getX() + 23.0f)) return { stick, s };
    }
    {   // the lever runs across its picture from the lower left to the upper right
        const auto b = partBounds ("arm_" + num (armFrame())); const float u = juce::jlimit (0.0f, 1.0f, (p.x - b.getX()) / b.getWidth()), y = b.getBottom() - 14.0f - u * (b.getHeight() - 28.0f);
        if (b.expanded (7.0f).contains (p) && std::abs (p.y - y) < 22.0f && p.x > kX - 26.0f) return { arm, 0 };
    }
    { const auto b = partBounds ("wheel_0"); if (p.getDistanceFrom (b.getCentre()) < 38.0f) return { wheel, 0 }; }
    const float x = (p.x - kX) / kU;
    if (std::hypot (x / 1.42f, (p.y - sy (0.0f, art::kSkin + 0.2f + lift())) / (0.71f * kU)) < 1.0f) return { lidPart, 0 };
    { const float r = std::hypot (x, (p.y - sy (0.0f, art::kSkin)) / (0.5f * kU)); if (r < 2.2f) return { drum, 0, r / 2.15f }; }
    return {};
}

bool CaltropStage::hitTest (int x, int y) { return held.kind != nothing || hitAt (juce::Point<int> (x, y).toFloat() + kArea.getPosition().toFloat()).kind != nothing; }

void CaltropStage::say (Hit h, juce::Point<float> p)
{
    auto show = [this] (const juce::String& a, int i) { tagName = a; tagValue = skc::formatValue (proc.info (i), param (i)); };
    switch (h.kind)
    {
        case pad:     tagName = h.index == 3 ? "Foot" : "Strike"; tagValue = h.index == 3 ? "shuts it" : kPadNames[juce::jlimit (0, 2, h.index)]; break;
        case stick:   tagName = "Stick"; tagValue = held.kind == stick ? juce::String (juce::roundToInt (pulled * 100.0f)) + " %" : juce::String ("pull and let go"); break;
        case arm:     show ("Gap", pGap); if ((held.kind == arm || held.kind == lidPart) && shutByHand) tagValue = "Shut"; break;
        case lidPart: tagName = "Lid"; tagValue = held.kind == lidPart && moved > 4.0f ? (shutByHand ? juce::String ("Shut") : skc::formatValue (proc.info (pGap), param (pGap))) : juce::String ("pull it up or down"); break;
        case wheel:   tagName = "Roll"; tagValue = kRollNames[juce::jlimit (0, kNumRolls - 1, choice (pRoll))]; if (choice (pRoll) > 2) tagValue << "  " << kRateNames[juce::jlimit (0, 7, choice (pRate))]; break;
        case drum:    tagName = kUnderNames[juce::jlimit (0, kNumUnder - 1, choice (pUnder))]; tagValue = h.at < 0.3f ? "middle" : h.at > 0.8f ? "edge" : ""; break;
        default:      return;
    }
    tagAt = p; tagT = 1.3f;
}

void CaltropStage::stageDown (juce::Point<float> lp, const juce::MouseEvent& e)
{
    const auto p = lp + kArea.getPosition().toFloat(); held = hitAt (p); from = last = p; moved = 0.0f;
    if (e.mods.isPopupMenu() && held.kind != nothing)
    {
        if (held.kind == arm || held.kind == lidPart) resetValue (pGap); else if (held.kind == wheel) resetValue (pRate); else if (held.kind == drum) resetValue (pTune);
        say (held, p); held = {}; return;
    }
    switch (held.kind)
    {
        case pad:   padDown = held.index; offIn = 0; strike (padDown, padVelocity (padDown, p.y)); ed.padPicked (padDown); break;
        case stick: sticks[(size_t) held.index].pull = 0.55f; pulled = 0.5f; break;
        case arm: case lidPart: lidFrom = juce::jlimit (0.0f, 2.15f, lidShown); gapFrom = param (pGap); shutByHand = false; dragBegin (pGap); break;
        case wheel: turned = 0.0f; break;
        case drum:  setValue (pSpot, 100.0f * juce::jlimit (0.0f, 1.0f, held.at * 1.02f)); strikeAndLeave(); break;
        default: break;
    }
    say (held, p);
}

void CaltropStage::stageDrag (juce::Point<float> lp, const juce::MouseEvent&)
{
    const auto p = lp + kArea.getPosition().toFloat(), d = p - last; last = p; moved += std::abs (d.x) + std::abs (d.y);
    switch (held.kind)
    {
        case pad: { const auto h = hitAt (p); if (h.kind == pad && h.index != padDown) { typed.postEvent (Dsp::evOff); padDown = h.index; held = h; strike (padDown, padVelocity (padDown, p.y)); ed.padPicked (padDown); } break; }
        case stick: { auto& a = sticks[(size_t) held.index]; a.pull = juce::jlimit (0.1f, 1.0f, 0.55f + (from.y - p.y) / 78.0f); pulled = juce::jlimit (0.3f, 1.0f, 0.3f + 0.7f * a.pull); break; }
        case arm: case lidPart:
            if (moved > 4.0f)
            {
                const float g = juce::jlimit (-1.0f, 2.15f, lidFrom - (p.y - from.y) / (held.kind == arm ? 54.0f : 30.0f)); shutByHand = g <= 0.0f;
                dragSet (g > 0.28f ? juce::jlimit (0.0f, 100.0f, (g - 0.25f) / 0.019f) : gapFrom); typed.postEvent (Dsp::evLid, g);
            }
            break;
        case wheel:
            if (moved > 5.0f)
            {
                if (choice (pRoll) < bounce) setValue (pRoll, (float) ratchet);
                if (! wheelOn) { wheelOn = true; offIn = 0; strike (padNow(), 1.0f); }
                turned += d.x - d.y; const int by = (int) (turned / 20.0f); if (by != 0) { turned -= (float) by * 20.0f; setValue (pRate, (float) juce::jlimit (0, 7, choice (pRate) + by)); }
                wheelV = juce::jmax (wheelV, 9.0f);
            }
            break;
        default: break;
    }
    say (held, p);
}

void CaltropStage::stageUp (juce::Point<float>, const juce::MouseEvent&)
{
    const auto was = held; held = {};
    switch (was.kind)
    {
        case pad:     typed.postEvent (Dsp::evOff); padDown = -1; break;
        case stick:   sticks[(size_t) was.index].pull = -1.0f; strike (padNow(), pulled, true); break;
        case arm: case lidPart:
            dragEnd();
            if (moved > 4.0f) typed.postEvent (Dsp::evLidGo);
            else if (was.kind == lidPart) strike (3, 1.0f);
            else strikeAndLeave();
            break;
        case wheel:
            if (wheelOn) { wheelOn = false; typed.postEvent (Dsp::evOff); }
            else ed.openRolls();
            break;
        default: break;
    }
}

void CaltropStage::stageMove (juce::Point<float> lp)
{
    const auto p = lp + kArea.getPosition().toFloat(); const auto h = hitAt (p);
    setMouseCursor (h.kind == arm || h.kind == lidPart ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::PointingHandCursor);
    if (! (h == hover)) { hover = h; if (h.kind != pad && h.kind != drum) say (h, p); }
}

void CaltropStage::stageWheel (juce::Point<float> lp, const juce::MouseWheelDetails& w)
{
    const auto p = lp + kArea.getPosition().toFloat(); const auto h = hitAt (p); const float d = w.isReversed ? -w.deltaY : w.deltaY; if (std::abs (d) < 0.001f || held.kind != nothing) return;
    if (h.kind == wheel)
    {
        const auto now = juce::Time::getMillisecondCounter(); if (now - lastWheel < 150) return; lastWheel = now;
        setValue (pRate, (float) juce::jlimit (0, 7, choice (pRate) + (d > 0.0f ? 1 : -1))); say (h, p); return;
    }
    const int i = h.kind == arm || h.kind == lidPart ? (int) pGap : h.kind == drum ? (int) pTune : -1; if (i < 0) return;
    if (auto* q = proc.state->getParameter (proc.info (i).id))
    {
        const float to = juce::jlimit (0.0f, 1.0f, i == pTune ? q->convertTo0to1 (std::round (param (i)) + (d > 0.0f ? 1.0f : -1.0f)) : q->convertTo0to1 (param (i)) + (d > 0.0f ? 0.03f : -0.03f));
        setValue (i, q->convertFrom0to1 (to));
    }
    say (h, p); if (i == pTune) { tagName = "Tune"; tagValue = skc::formatValue (proc.info (i), param (i)); } else if (h.kind == lidPart) { tagName = "Gap"; tagValue = skc::formatValue (proc.info (i), param (i)); }
}

//==============================================================================
void CaltropEditor::Runes::timerCallback()
{
    // (only the runes are drawn again, and only while there is sound)
    const float lv = juce::jmin (1.0f, std::sqrt (proc.envAgo (0.0f, true)) * 1.7f), was = level;
    level += (lv - level) * (lv > level ? 0.6f : 0.12f); if (level < 0.004f) level = 0.0f;
    if (level > 0.0f || was > 0.0f)
        for (int i = 0; i < 24; ++i) { const float a = kTwoPi * ((float) i + 0.5f) / 24.0f; const auto c = sk::rite::onCircle ({ 280.0f, 269.6f }, 237.4f, a); repaint (juce::Rectangle<float> (26.0f, 26.0f).withCentre (c).toNearestInt()); }
}

void CaltropEditor::drawRunes (juce::Graphics& g, juce::Rectangle<float> area) const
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
CaltropEditor::CaltropEditor (CaltropProcessor& p)
    : Editor (p, { "Caltrop", kAbout, drawMark, 560, kHeight, {}, {}, false, 0, "iron on a drum skin", true, kStripY }), typed (p), runes (p, *this), stage (p, *this), strip (p, p.engineForUi().pattern())
{
    setStage (stage);
    addAndMakeVisible (runes); runes.toBack();

    // two pages of ten dials round the machine: what is struck on the left, what is done to it on the right (Bend and Wash share a place)
    auto place = [this] (int side, int row, int i, const char* label) { static constexpr float x[2][5] = { { 94, 57, 43, 43, 50 }, { 466, 503, 517, 517, 510 } }, y[5] = { 106, 183, 263, 343, 423 }; auto* d = node (i, label, 0.0f); d->setBounds (juce::roundToInt (x[side][row]) - 42, juce::roundToInt (y[row]) - 33, 84, 84); return d; };
    onPage = { place (0, 0, pTip, "Tip"), place (0, 1, pSpot, "Spot"), place (0, 2, pTune, "Tune"), bend = place (0, 3, pBend, "Bend"), wash = place (0, 3, pWash, "Wash"), place (0, 4, pRing, "Ring"),
               depth = place (1, 0, pHex, "Hex"), place (1, 1, pCut, "Low cut"), place (1, 2, pDrive, "Drive"), place (1, 3, pYard, "Yard"), place (1, 4, pWidth, "Width"),
               loose = place (0, 0, pLoose, "Loose"), place (0, 1, pRattle, "Rattle"), place (0, 2, pBody, "Body"), place (0, 3, pGap, "Gap"), place (0, 4, pPress, "Press"),
               peak = place (1, 0, pReso, "Cut peak"), place (1, 1, pSmooth, "Smooth"), place (1, 2, pYardTime, "Yard length"), place (1, 3, pVelocity, "Velocity"), place (1, 4, p.lfeParam(), "LFE send") };
    onPage[7]->valueFn = [] (double v) { return v < 20.5 ? juce::String ("Off") : v < 1000.0 ? juce::String (juce::roundToInt (v)) + " Hz" : juce::String (v / 1000.0, 1) + " kHz"; };

    auto pick = [this] (std::unique_ptr<sk::rite::Pick>& q, int i, const char* title) { q = std::make_unique<sk::rite::Pick> (typed, i, title); q->setTooltip (clt::help (i)); addAndMakeVisible (*q); q->onPick = [this] { relabel(); stage.strikeAndLeave(); }; };
    pick (under, pUnder, "Under"); pick (things, pThings, "Loose"); pick (roll, pRoll, "Roll"); pick (hex, pHexKind, "Hex"); roll->lit = hex->lit = true;
    pictures = std::make_unique<sk::rite::Sources> ("What is struck", sources(), drawSource, [this] { return juce::roundToInt (val (pUnder)); }, [this] (int i) { under->choose (i); });
    under->opener = [this] { pictures->toggle (*this, { 18, 56, W - 36, stageRect.getBottom() - 56 }); }; under->picture = drawSource;
    things->onPick = [this] { if (val (pThings) > 0.5f && val (pLoose) < 20.0f) setVal (pLoose, 60.0f); relabel(); stage.strikeAndLeave(); };
    hex->onPick = [this] { if (val (pHexKind) > 0.5f && val (pHex) < 1.0f) setVal (pHex, 45.0f); relabel(); stage.strikeAndLeave(); };
    auto bar = [this] (std::unique_ptr<sk::rite::Bar>& q, int i, const char* title) { q = std::make_unique<sk::rite::Bar> (typed, i, title); q->setTooltip (clt::help (i)); addAndMakeVisible (*q); q->onRelease = [this] { stage.strikeAndLeave(); }; };
    pick (rate, pRate, "Speed"); bar (vary, pVary, "Vary"); bar (volume, pVolume, "Level"); addAndMakeVisible (tabs);
    cast = button ("Cast lots", [this] { castLots(); }); cast->setTooltip ("A new machine: what is struck, what lies on it, the roll and the knobs, drawn by lot and kept musical. Undo brings the last one back; on row 2 or 3, right-click its tab.");
    for (int i : { pUnder, pThings, pRoll, pHexKind, pRate, pVary, pVolume }) claimMain (i);

    for (int i : { pTakes, pRow2, pRow3, pRowChannels }) setting (i);
    takesB = settingButton ("", [this] { const int n = option ("renderTakes", 8); sk::rite::openList (*takesB, { "1 take", "4 takes", "8 takes", "16 takes" }, n == 1 ? 0 : n == 4 ? 1 : n == 8 ? 2 : 3, [this] (int i) { static const int k[4] = { 1, 4, 8, 16 }; setOption ("renderTakes", k[i & 3]); }); });
    formatB = settingButton ("", [this] { sk::rite::openList (*formatB, { "The track's own", "Stereo", "5.1", "7.1" }, option ("renderFormat", 0), [this] (int i) { setOption ("renderFormat", i); }); });
    takesB->setTooltip ("How many takes the chip renders: 1, 4, 8 or 16."); formatB->setTooltip ("What the takes are rendered in: the track's own format, stereo, 5.1 or 7.1.");
    outputSettings();
    settingsPage();
    for (int i = 0; i < kNumDials; ++i) { setting (pRandom + i); for (const auto& k : nodes) if (k->param() == kDials[i]) k->scatter = pRandom + i; }
    listChoices();

    addAndMakeVisible (strip); strip.markName = "Open"; strip.voiceName = "Row";
    strip.ownPattern = [this] { showOff (typed.engineForUi().pattern(), juce::jlimit (0, kNumPresets - 1, typed.getPresetIndex())); };
    for (int i = 0; i < kNumPresets; ++i) strip.patternNames.add (presets()[(size_t) i].name);
    strip.patternOf = [this] (int i) { showOff (typed.engineForUi().pattern(), i); };
    strip.voiceNames = [this] (int r) { if (r == 0) return juce::String ("This window"); const int i = typed.engineForUi().rowPreset (r); return i < 0 ? juce::String ("A kept sound") : juce::String (presets()[(size_t) i].name); };
    strip.onPen = [this] (int r) { rowChosen(); if (r > 0) typed.postEvent (Dsp::evRow, (float) r, 0.8f); };
    strip.voiceMenu = [this] (juce::PopupMenu& m)
    {   // rows 2 and 3 have a machine of their own: a preset, or this window's sound as it is now
        if (strip.pen == 0) { m.addSectionHeader ("Choose row 2 or 3 to give it another sound"); return; }
        juce::PopupMenu list; for (int i = 0; i < kNumPresets; ++i) list.addItem (101 + i, juce::String (presets()[(size_t) i].name), true, typed.engineForUi().rowPreset (strip.pen) == i);
        m.addItem (99, "Bring back the sound from before Cast lots", before[(size_t) strip.pen].has); m.addSubMenu ("The sound of row " + juce::String (strip.pen + 1), list); m.addItem (100, "Give it the sound of row 1");
    };
    strip.onVoiceMenu = [this] (int id)
    {
        const int r = strip.pen; if (r <= 0) return;
        if (id == 99)
        {
            const auto b = before[(size_t) r]; if (! b.has) return; before[(size_t) r].has = false;
            if (b.preset >= 0) typed.engineForUi().usePreset (r, b.preset); else typed.engineForUi().keepSound (r, b.v.data(), 0);
            if (b.key >= 0) typed.engineForUi().pattern().laneKey[r].store (b.key);
            typed.updateHostDisplay (juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged (true));
        }
        else if (id == 100) { float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = typed.getParam (i); typed.engineForUi().keepSound (r, v, stage.lastPad); } else typed.engineForUi().usePreset (r, id - 101);
        typed.postEvent (Dsp::evRow, (float) r, 0.8f); strip.repaint();
    };
    // the rows go out on MIDI channels 1 to 3: with "Channels play rows" off, the file would play them all with this window's sound
    strip.midiTip = "Rows 2 and 3 are on channels 2 and 3: dragging it with steps on them switches \"Channels play rows\" on. Keep the channels when your host imports it.";
    strip.beforeMidi = [this]
    {
        const auto& p = typed.engineForUi().pattern(); bool more = false; for (int r = 1; r < 3; ++r) for (int i = 0; i < juce::jmin (sk::steps::kMax, p.length.load()); ++i) more = more || p.plays (sk::steps::Pattern::cell (r, i));
        if (more && typed.getParam (pRowChannels) < 0.5f) typed.setParamFromUi (pRowChannels, 1.0f);
    };
    strip.midiEdit = [this] (sk::steps::Hit& h)
    {   // a marked step is the other key: open where the row is shut, shut where it is open
        if (! h.mark) return;
        const auto k = padOf (h.note); const int how = otherLid (k.how == asItIs ? (int) open : k.how), t = juce::roundToInt (k.tune); h.note = how == open ? (t == 0 ? 38 : 72 + juce::jlimit (0, 24, t)) : (t == 0 ? 42 : 48 + juce::jlimit (0, 11, t));
    };
    strip.noteName = [] (int n) { static const char* const w[6] = { "Shut", "Half", "Open", "Foot", "Rim", "As is" }; const auto k = padOf (n); juce::String s (w[juce::jlimit (0, 5, k.how)]); const int t = juce::roundToInt (k.tune); if (t != 0) s << (t > 0 ? " +" : " ") << t; return s; };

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
    enableLightMode ([this] { caltropPalette(); stage.relight(); });
   #endif
}

CaltropEditor::~CaltropEditor()
{
    renderer.stop(); typed.engineForUi().setFocus (0);
    std::lock_guard<std::mutex> g (out->m);
    for (auto& f : out->written) if (! out->kept.contains (f)) juce::File (f).deleteFile();
}

void CaltropEditor::resized()
{
    stageR = stageRect;                                       // (the machine, the panels and the buttons stay where a Rite has them)
    Editor::resized();
    strip.setBounds (18, kStripY, W - 36, sk::steps::Strip::kHeight);
    stage.setBounds (CaltropStage::kArea); runes.setBounds (getLocalBounds());
    if (cast != nullptr && volume != nullptr)
    {   // the rows and the pages; what the machine is made of; how it is played
        auto at = [] (int i, int y, int h) { return juce::Rectangle<int> (18 + i * 133, y, 125, h); }; const int y0 = stageRect.getBottom() + 8, y1 = y0 + 38, y2 = y1 + 41;
        tabs.setBounds (18, y0, W - 36, 31);
        under->setBounds (at (0, y1, 36)); things->setBounds (at (1, y1, 36)); hex->setBounds (at (2, y1, 36)); cast->setBounds (at (3, y1, 36));
        roll->setBounds (at (0, y2, 28)); rate->setBounds (at (1, y2, 28)); vary->setBounds (at (2, y2, 28)); volume->setBounds (at (3, y2, 28));
    }
    chip.setBounds (W - 18 - 186, H - 76, 186, 28); door.setBounds (W - 18 - 186 - 92, H - 76, 86, 28);
}

void CaltropEditor::paint (juce::Graphics& g)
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

void CaltropEditor::showPage (int to)
{
    page = to; for (size_t i = 0; i < onPage.size(); ++i) if (onPage[i] != nullptr && onPage[i] != bend && onPage[i] != wash) onPage[i]->setVisible ((i < 11) == (page == 0));
    relabel();
}

void CaltropEditor::Tabs::paint (juce::Graphics& g)
{
   #ifdef SK_GRIMOIRE
    {
        const int under = isMouseOver() ? at (getMouseXYRelative()) : -1;
        for (int i = 0; i < 5; ++i)
        {
            const auto r = place (i).toFloat().reduced (1.0f);
            if (i >= 3) { sk::gm::tab (g, r, i == 3 ? "Sound" : "Detail", ed.page == i - 3, under == i); continue; }
            const int un = juce::roundToInt (i == 0 ? ed.typed.getParam (pUnder) : ed.typed.engineForUi().rowValue (i, pUnder)), pre = i == 0 ? ed.typed.getPresetIndex() : ed.typed.engineForUi().rowPreset (i);
            sk::gm::tab (g, r, pre >= 0 && pre < kNumPresets ? juce::String (presets()[(size_t) pre].name) : juce::String (kUnderNames[juce::jlimit (0, kNumUnder - 1, un)]), ed.strip.pen == i, under == i, "ROW " + juce::String (i + 1),
                         sk::rite::pal().accent, [un] (juce::Graphics& to, juce::Rectangle<float> area, juce::Colour ink, juce::Colour second) { drawSource (to, un, area, ink, second); });
        }
        return;
    }
   #endif
    const auto& P = sk::rite::pal(); const int over = isMouseOver() ? at (getMouseXYRelative()) : -1;
    for (int i = 0; i < 5; ++i)
    {
        const bool row = i < 3, on = row ? ed.strip.pen == i : ed.page == i - 3; const auto r = place (i).toFloat().reduced (1.0f);
        g.setColour (on ? P.accent.withAlpha (0.18f) : P.bg.withAlpha (0.9f)); g.fillRoundedRectangle (r, 4.0f); g.setColour (on || over == i ? P.accent : P.line); g.drawRoundedRectangle (r, 4.0f, on ? 1.7f : 1.1f);
        if (! row) { g.setColour (on || over == i ? P.ink : P.dim); g.setFont (sk::rite::cinzel (10.0f).withExtraKerningFactor (0.08f)); g.drawFittedText (i == 3 ? "SOUND" : "DETAIL", r.toNearestInt(), juce::Justification::centred, 1, 0.8f); continue; }
        const int un = juce::roundToInt (i == 0 ? ed.typed.getParam (pUnder) : ed.typed.engineForUi().rowValue (i, pUnder)), pre = i == 0 ? ed.typed.getPresetIndex() : ed.typed.engineForUi().rowPreset (i);
        drawSource (g, un, r.withWidth (r.getHeight()).reduced (4.0f).translated (3.0f, 0.0f), on || over == i ? P.ink : P.dim, on ? P.accent : P.accent.withAlpha (0.6f));
        const auto t = r.withTrimmedLeft (r.getHeight() + 6.0f).withTrimmedRight (5.0f);
        g.setColour (on ? P.accent : P.dim); g.setFont (sk::rite::cinzel (8.0f).withExtraKerningFactor (0.14f)); g.drawText ("ROW " + juce::String (i + 1), t.withHeight (13.0f).translated (0.0f, 2.0f), juce::Justification::centredLeft, false);
        g.setColour (on || over == i ? P.ink : P.accent2.withAlpha (0.8f)); g.setFont (sk::rite::cinzel (10.5f)); g.drawFittedText (pre >= 0 && pre < kNumPresets ? juce::String (presets()[(size_t) pre].name) : juce::String (kUnderNames[juce::jlimit (0, kNumUnder - 1, un)]), t.withTrimmedTop (12.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
    }
}
void CaltropEditor::Tabs::mouseUp (const juce::MouseEvent& e)
{
    const int i = at (e.getPosition()); if (i < 0) return;
    if (i >= 3) { ed.showPage (i - 3); return; }
    ed.strip.pen = i; if (ed.strip.onPen) ed.strip.onPen (i); ed.strip.repaint(); repaint();
    if (! e.mods.isPopupMenu() || i == 0) return;
    juce::PopupMenu m; ed.strip.voiceMenu (m); m.setLookAndFeel (&getLookAndFeel());
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (place (i))),
                     [safe = juce::Component::SafePointer<CaltropEditor> (&ed)] (int r) { if (r > 0 && safe != nullptr) safe->strip.onVoiceMenu (r); });
}
juce::String CaltropEditor::Tabs::getTooltip()
{
    const int i = at (getMouseXYRelative()); return i < 0 ? juce::String() : i < 3 ? "Row " + juce::String (i + 1) + ": the steps, the dials, the lists and your strikes belong to the row that is lit." + (i > 0 ? " Right-click to choose its sound. A preset chosen at the top changes row 1 only." : "") : i == 3 ? juce::String ("The main dials: the source on the left, the effects on the right.") : juce::String ("The finer dials: what lies on the machine and the lid on the left, the finish on the right.");
}

float CaltropEditor::val (int i) const { return row() == 0 || isGlobal (i) ? typed.getParam (i) : typed.engineForUi().rowValue (row(), i); }
void CaltropEditor::setVal (int i, float v)
{
    if (row() == 0 || isGlobal (i)) { typed.setParamFromUi (i, v); return; }
    typed.engineForUi().setRowValue (row(), i, v);
    typed.updateHostDisplay (juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged (true));
}
void CaltropEditor::padPicked (int pad)
{
    if (row() == 0) { strip.chooseKey (clt::keyOf (pad)); return; }
    typed.engineForUi().pattern().laneKey[row()].store (clt::keyOf (pad));
    typed.updateHostDisplay (juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged (true));
}
void CaltropEditor::rowChosen()
{
    shownRow = row(); typed.engineForUi().setFocus (shownRow);
    std::function<float (int)> r; std::function<void (int, float)> w;
    if (shownRow > 0) { r = [this] (int i) { return val (i); }; w = [this] (int i, float v) { setVal (i, v); }; }
    for (auto* d : onPage) if (d != nullptr && ! isGlobal (d->param())) d->retarget (r, w);
    for (auto* q : { under.get(), things.get(), roll.get(), hex.get(), rate.get() }) if (q != nullptr) q->retarget (r, w);
    for (auto* q : { vary.get(), volume.get() }) if (q != nullptr) q->retarget (r, w);
    namedFor = -1; relabel();
}

void CaltropEditor::relabel()
{
    auto name = [this] (int i, int n) { return juce::jlimit (0, n - 1, juce::roundToInt (val (i))); };
    const int un = name (pUnder, kNumUnder), lo = name (pThings, kNumLoose);
    for (auto* q : { under.get(), things.get(), roll.get(), hex.get(), rate.get() }) if (q != nullptr) q->poll();
    for (auto* q : { vary.get(), volume.get() }) if (q != nullptr) q->poll();
    if (rate != nullptr) rate->setEnabled (name (pRoll, kNumRolls) > 1);                       // (a flam and one hit have no speed)
    if (depth != nullptr) depth->setAlpha (val (pHexKind) > 0.5f ? 1.0f : 0.4f);
    if (peak != nullptr)  peak->setAlpha (val (pCut) > 20.5f ? 1.0f : 0.4f);
    if (namedFor != un && onPage[0] != nullptr)
    {   // the source's own dials take the names and the units they have on this source
        namedFor = un;
        for (auto* d : { onPage[0], onPage[1], bend, onPage[5] })
        {
            const int i = d->param(); const auto m = meaning (i, un);
            if (m.name != nullptr) { const juce::String t (m.name); d->labelFn = [t] { return t; }; } else d->labelFn = nullptr;
            if (hasText (i, un)) d->valueFn = [this, i, un] (double v) { return meaningText (i, un, v, val (pTune)); }; else d->valueFn = nullptr;
            d->setTooltip (m.help != nullptr ? m.help : clt::help (i)); d->repaint();
        }
    }
    tabs.repaint();
    if (bend != nullptr && wash != nullptr) { const bool metal = isMetal (un); bend->setVisible (page == 0 && ! metal); wash->setVisible (page == 0 && metal); }
    if (loose != nullptr)  loose->setAlpha (lo == none ? 0.4f : 1.0f);
    static const char* const f[4] = { "Track", "Stereo", "5.1", "7.1" }; const int n = option ("renderTakes", 8);
    if (takesB != nullptr)  takesB->setButtonText ("Takes: " + juce::String (n));
    if (formatB != nullptr) formatB->setButtonText ("Files: " + juce::String (f[juce::jlimit (0, 3, option ("renderFormat", 0))]));
    bool have = false; { std::lock_guard<std::mutex> g (out->m); have = ! out->files.empty(); }
    const bool same = have && renderedHash == soundHash();
    chip.busyText = "Rendering"; chip.readyText = ! have ? "Render " + juce::String (n) + (n == 1 ? " take" : " takes") : same ? "Drag the takes" : "Render again";
}

void CaltropEditor::castLots()
{
    sk::roll::Rng r ((std::uint64_t) juce::Random::getSystemRandom().nextInt64()); sk::roll::Lots v; clt::lots (r, v);
    int un = 0; for (const auto& q : v) if (q.first == pUnder) un = (int) q.second;
    const bool hat = isMetal (un) || un == glass || un == voltFirst + vNine;
    if (row() > 0)
    {
        auto& b = before[(size_t) row()]; b.has = true; b.preset = typed.engineForUi().rowPreset (row()); b.key = typed.engineForUi().pattern().laneKey[row()].load();
        for (int i = 0; i < kNumParams; ++i) b.v[(size_t) i] = typed.engineForUi().rowValue (row(), i);
    }
    for (const auto& q : v) setVal (q.first, q.second);
    relabel(); if (row() == 0) stage.lastPad = hat ? 0 : 2; else padPicked (hat ? 0 : 2);
    stage.strikeAndLeave();
}

juce::uint64 CaltropEditor::soundHash() const
{
    juce::uint64 h = 1469598103934665603ull; auto mix = [&h] (float v) { juce::uint32 b; std::memcpy (&b, &v, 4); h = (h ^ b) * 1099511628211ull; };
    for (int i = 0; i < kNumParams; ++i) mix (val (i));
    mix ((float) option ("renderTakes", 8)); mix ((float) option ("renderFormat", 0)); mix ((float) stage.padNow()); mix ((float) row()); return h;
}

void CaltropEditor::renderTakes()
{
    render::Job j; j.params.resize ((size_t) kNumParams); for (int i = 0; i < kNumParams; ++i) j.params[(size_t) i] = val (i);
    const int f = option ("renderFormat", 0), mode = typed.getOutputMode();
    j.format = f == 0 ? (mode == 3 ? 2 : mode == 2 ? 1 : 0) : f - 1; j.takes = juce::jlimit (1, 16, option ("renderTakes", 8)); j.pad = stage.padNow();
    j.sr = typed.engineSampleRate() > 1000.0 ? typed.engineSampleRate() : 48000.0; j.bpm = typed.hostBpm.load(); j.lfe = typed.getParam (typed.lfeParam()) * 0.01; j.seed = typed.currentSeed(); j.hold = render::holdFor (j.params.data(), j.bpm);
    renderedHash = soundHash();
    const auto folder = sk::render::renderFolder ("Caltrop"); const int idx = row() > 0 ? typed.engineForUi().rowPreset (row()) : typed.getPresetIndex();
    const auto base = juce::File::createLegalFileName ("Caltrop - " + (juce::isPositiveAndBelow (idx, typed.numPresets()) ? typed.presetName (idx) : juce::String ("Custom")) + " " + juce::String (kPadNames[juce::jlimit (0, 3, j.pad)]) + " - " + juce::Time::getCurrentTime().formatted ("%H%M%S") + "-" + juce::String (++renderNo));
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

void CaltropEditor::tick()
{
    if (shownRow != row()) rowChosen();
    for (const auto& k : nodes) { k->sync(); k->pollScatter(); }
    // the settings and the about page stand in front of the machine
    { auto* over_ = getComponentAt (juce::Point<int> (280, 300)); const bool front = over_ != nullptr && over_ != this && over_ != &stage && ! stage.isParentOf (over_); if (stage.isVisible() == front) stage.setVisible (! front); }
    const int idx = typed.getPresetIndex();
    if (const int loads = typed.presetLoads(); idx != presetSeen || loads != loadsSeen) { if (presetSeen != -2) stage.followPattern(); presetSeen = idx; loadsSeen = loads; }
    // the pattern's key: the last shield pressed by hand, or the preset's own
    const auto& pat = typed.engineForUi().pattern(); const int own = row() > 0 ? pat.laneKey[row()].load() : -1, how = padOf (own >= 0 ? own : pat.note.load()).how;
    if (! pat.keyChosen.load() && pat.note.load() != keyOf (stage.lastPad)) strip.suggestKey (keyOf (stage.lastPad));
    strip.markName = otherLid (how) == shut ? "Shut" : "Open";
    relabel(); chip.repaint();
}

void CaltropEditor::status (juce::String& s)
{
    const int r = juce::roundToInt (val (pRoll)), t = juce::roundToInt (val (pThings));
    s = r == shake && t == none ? "Nothing to shake: throw something in with Loose" : t == none ? "Empty: throw something in with Loose" : "Pull the lever while it rings";
}

void CaltropEditor::footer (juce::String& left, juce::String& right)
{
    Editor::footer (left, right);
    left << "   .   " << kPadNames[juce::jlimit (0, 3, stage.lastPad)];
}
