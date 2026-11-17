#include "HallmarkEditor.h"

using namespace hlm;
using sk::cantrip::rgb;

namespace
{
    void hallmarkPalette()
    {
        auto& P = sk::cantrip::pal();
        P.panel = juce::Colour (0xff15130f); P.edge = juce::Colour (0xff4a4130); P.gold = juce::Colour (0xffd9b45a);
        P.ink = juce::Colour (0xffece6d6); P.dim = juce::Colour (0xff9a917b); P.well = juce::Colour (0xff0b0a08);
        P.btn = juce::Colour (0xff8a6a24); P.btnInk = juce::Colour (0xfffff4d6);
    }

    // a value in dB to an x on a bar from x0 to x1 covering lo..hi
    int xOf (float db, float lo, float hi, int x0, int x1)
    {
        return x0 + (int) std::lround (juce::jlimit (0.0f, 1.0f, (db - lo) / (hi - lo)) * (float) (x1 - x0));
    }

    juce::String num (float v, int dp = 1) { return v < -100.0f ? juce::String ("--") : juce::String (v, dp); }

    const char* verdictText (int v)
    {
        switch (v)
        {
            case vMeasuring: return "LISTENING: PLAY THE SOUND";
            case vAgain:     return "PLAY IT AGAIN TO CHECK";
            case vQuiet:     return "TOO QUIET: UNDER THE FLOOR";
            case vSquashed:  return "SQUASHED: PSR TOO LOW";
            case vOk:        return "SEALED: ON STANDARD";
            default:         return "PRESS MEASURE, PLAY ONCE";
        }
    }
    uint32_t verdictColour (int v)
    {
        switch (v)
        {
            case vMeasuring: return 0x9fd0ff;
            case vAgain:     return 0xffe08a;
            case vQuiet: case vSquashed: return 0xff8a50;
            case vOk:        return 0x9fe08a;
            default:         return 0x9a917b;
        }
    }
}

juce::AudioProcessorEditor* HallmarkTraits::createEditor (sk::SkProcessorBase& p)
{
    hallmarkPalette();
    return sk::cantrip::makeEditor<HallmarkEditor> (static_cast<HallmarkProcessor&> (p));
}

//==============================================================================
void HallmarkScene::update (float dt)
{
    haveView = typed.copyView (view) || haveView;
    pulse += dt;
    if (haveView) liveSmooth += (view.liveMM - liveSmooth) * std::min (1.0f, dt * 12.0f);
}

void HallmarkScene::render (sk::cantrip::Pix& px)
{
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
        {
            const float t = (float) y / (float) H;
            px.set (x, y, rgb ((uint32_t) (0x0d0b09 + ((int) (t * 10.0f) << 16) + ((int) (t * 8.0f) << 8) + (int) (t * 4.0f))));
        }

    const hlm::Dsp::View v = haveView ? view : hlm::Dsp::View {};
    const int x0 = 28, x1 = 214;

    // the seal
    {
        const bool ok = v.verdict == vOk;
        const int cx = 202, cy = 16, rr = 11;
        for (int y = -rr; y <= rr; ++y)
            for (int x = -rr; x <= rr; ++x)
            {
                const int d2 = x * x + y * y;
                if (d2 > rr * rr) continue;
                const bool ring = d2 >= (rr - 2) * (rr - 2);
                if (ok) px.set (cx + x, cy + y, rgb (ring ? 0xffe08a : (d2 < 9 ? 0xffe9a8 : 0xc9962e)));
                else if (ring && ((x + y) & 2)) px.set (cx + x, cy + y, rgb (0x4a4130));
            }
        if (ok) px.text ("OK", cx - 5, cy - 3, rgb (0x4a3300));
    }

    px.text (verdictText (v.verdict), 6, 6, rgb (verdictColour (v.verdict)));
    if (v.armed && std::fmod (pulse, 1.0f) < 0.5f) px.rect (6, 18, 4, 4, rgb (0xff6a50));

    // --- MM ---
    const float mLo = -30.0f, mHi = 0.0f;
    px.text ("MM", 6, 31, rgb (0x9a917b));
    px.rect (x0, 29, x1 - x0, 11, rgb (0x0b0a08));
    px.rect (xOf (v.floorMM, mLo, mHi, x0, x1), 29, x1 - xOf (v.floorMM, mLo, mHi, x0, x1), 11, rgb (0x1a1710));   // the allowed side
    {
        const int xl = xOf (liveSmooth, mLo, mHi, x0, x1);
        if (liveSmooth > -100.0f) px.rect (x0, 31, xl - x0, 7, rgb (0x4f6f8f));
        if (v.outMM > -100.0f) px.rect (xOf (v.outMM, mLo, mHi, x0, x1), 29, 2, 11, rgb (0x9fd0ff));
        for (int x = x0; x <= x1; x += 3) px.set (x, 40, rgb (0x3a2a2a));
        const int x16 = xOf (-16.0f, mLo, mHi, x0, x1);
        for (int y = 29; y < 41; y += 2) px.set (x16, y, rgb (0xff6a50));
        px.rect (xOf (v.mix, mLo, mHi, x0, x1), 27, 1, 15, rgb (0xffffff));
        px.rect (xOf (v.floorMM, mLo, mHi, x0, x1), 27, 1, 15, rgb (0xe0b84a));
        if (v.measured) px.rect (xOf (v.targetMM, mLo, mHi, x0, x1), 27, 1, 15, rgb (0x7fe08a));
    }

    // --- PEAK ---
    const float pLo = -12.0f, pHi = 0.0f;
    px.text ("PK", 6, 55, rgb (0x9a917b));
    px.rect (x0, 53, x1 - x0, 11, rgb (0x0b0a08));
    if (v.outPk > -100.0f) px.rect (x0, 55, xOf (v.outPk, pLo, pHi, x0, x1) - x0, 7, v.outPk > v.ceiling + 0.05f ? rgb (0xff6a50) : rgb (0x8f8a6f));
    px.rect (xOf (v.ceiling, pLo, pHi, x0, x1), 51, 1, 15, rgb (0xe0b84a));

    // --- PSR ---
    const float rHi = 20.0f;
    px.text ("PSR", 4, 79, rgb (0x9a917b));
    px.rect (x0 + 4, 77, x1 - x0 - 4, 11, rgb (0x0b0a08));
    px.rect (xOf (8.0f, 0.0f, rHi, x0 + 4, x1), 77, xOf (15.0f, 0.0f, rHi, x0 + 4, x1) - xOf (8.0f, 0.0f, rHi, x0 + 4, x1), 11, rgb (0x182a1a));
    if (v.outPk > -100.0f && v.outMM > -100.0f)
    {
        const float psr = v.outPk - v.outMM;
        px.rect (x0 + 4, 79, xOf (psr, 0.0f, rHi, x0 + 4, x1) - (x0 + 4), 7, psr < v.minPsr ? rgb (0xff8a50) : rgb (0x7fa06a));
        px.text (num (psr), x1 - 22, 90, rgb (0xece6d6));
    }
    px.rect (xOf (v.minPsr, 0.0f, rHi, x0 + 4, x1), 75, 1, 15, rgb (0xff6a50));

    // --- numbers ---
    px.text ("GAIN " + juce::String (v.gainDb, 1) + " DB", 6, 90, rgb (0xe0b84a));
    px.text ("PASS " + juce::String (v.passes), 100, 90, rgb (0x9a917b));
    px.text ("MM " + num (v.outMM) + "  PK " + num (v.outPk), 6, 104, rgb (0xece6d6));
    px.text ("FLOOR " + juce::String (v.floorMM, 1), 6, 116, rgb (0xe0b84a));
    if (haveView && v.sr != 96000) px.text ((juce::String (v.sr) + " HZ: WANT 96000").toUpperCase(), 100, 116, rgb (0xff8a50));
    else if (haveView) px.text ("96000 HZ", 100, 116, rgb (0x9fe08a));
    if (v.grDb < -0.1f) px.text ("GR " + juce::String (-v.grDb, 1), 170, 104, rgb (0xff8a50));
    if (param (pOriginal) > 0.5f) px.text ("HEARING THE ORIGINAL", 50, 104, rgb (0xff8a50));
}

//==============================================================================
HallmarkEditor::HallmarkEditor (HallmarkProcessor& p)
    : Editor (p, { "Hallmark", sk::ui::Emblem::gem,
                   "The export guard: put it last on the master and every sound leaves at the same standard. "
                   "Set the Mix Target (the sound's Momentary Max in the game mix), press MEASURE and play the sound once; the pass ends when the transport stops "
                   "(or press the button again). It then raises the sound to the Peak, and further, through a limiter, if that leaves it under the floor "
                   "(Mix + 3 LU, never quieter than -16 MM). Play it once or twice more until it says SEALED: the number it shows is of the real output. "
                   "Push adds loudness above the minimum: stop where it starts to sound squashed. "
                   "It cannot set your render dialog: render at 96 kHz, 24 bit, no dither, and leave Normalize on at -1 dBFS peak (it then changes nothing). "
                   "Do not arm it while you render. 1 to 8 channels (mono, stereo, 5.1, 7.1)." }),
      typed (p), scene (p)
{
    setScene (scene);
    bar (pMix);
    bar (pPush);
    bar (pCeiling);
    button ("MEASURE", [this] { typed.sendCommand (0); });
    settingPage ("Check");
    setting (pMinPsr);
    setting (pOriginal);
    settingButton ("CLEAR MEASUREMENT", [this] { typed.sendCommand (1); });
}

void HallmarkEditor::tick()
{
    Dsp::View v;
    if (typed.copyView (v) && v.armed != lastArmed)
    {
        lastArmed = v.armed;
        button (v.armed ? "FINISH PASS" : "MEASURE", [this] { typed.sendCommand (0); });
    }
}

void HallmarkEditor::footer (juce::String& left, juce::String& right)
{
    Editor::footer (left, right);
    Dsp::View v;
    if (typed.copyView (v))
    {
        left = "Floor " + juce::String (v.floorMM, 1) + " MM   Peak " + juce::String (v.ceiling, 1);
        right = juce::String (v.channels) + (v.channels == 1 ? " ch" : " ch") + (v.sr != 96000 ? "  " + juce::String (v.sr) + " Hz" : juce::String());
    }
}
