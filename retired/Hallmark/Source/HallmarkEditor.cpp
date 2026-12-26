#include "HallmarkEditor.h"
#include <algorithm>
#include <cmath>

using namespace hlm;
using sk::rite::kPi;
using sk::rite::kTwoPi;

namespace
{
    // an old black card: cream text, verdigris for what is live, worn gold for the border (as Bell of Silence)
    const juce::Colour kGold (0xffb9a56b);
    constexpr float kCardW = 520.0f, kCardH = 420.0f;

    void hallmarkPalette()
    {
        auto& P = sk::rite::pal();
        P.bg = juce::Colour (0xff0b0b09);
        P.panel = juce::Colour (0xff15160f);
        P.line = juce::Colour (0xff4b4730);
        P.ink = juce::Colour (0xfff0e3c4);
        P.dim = juce::Colour (0xffa39a7c);
        P.accent = juce::Colour (0xffc9a24a);
        P.accent2 = juce::Colour (0xfff0e3c4);
        P.glow = juce::Colour (0xffe0b84a);
        sk::rite::applyLight();   // light mode (SkLight.h), if the person has it on
    }

    // the little mark beside the title: a seal with a bar through it
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        g.setColour (c);
        g.drawEllipse (r.reduced (1.0f), 1.4f);
        g.drawLine (r.getX() + 4.0f, r.getCentreY(), r.getRight() - 4.0f, r.getCentreY(), 1.4f);
        g.drawLine (r.getX() + 5.0f, r.getY() + 5.0f, r.getX() + 5.0f, r.getBottom() - 5.0f, 1.4f);
        g.drawLine (r.getRight() - 5.0f, r.getY() + 5.0f, r.getRight() - 5.0f, r.getBottom() - 5.0f, 1.4f);
    }

    const char* const kAbout =
        "Hallmark is the export guard: put it last on the master and every sound leaves at the same standard, a fixed peak and never quieter than its loudness floor.\n\n"
        "AUTO EXPORT (the default): there is nothing to press. The sound is held back for the look-ahead (3, 6 or 12 s; your DAW compensates the latency, REAPER too), while Hallmark listens to it ahead of its own output and sets the gain from everything heard so far. "
        "A sound shorter than the look-ahead is known whole before its first sample leaves, so every file of a render is set by itself, one after the other. The floor is Mix Target + 3 LU, never quieter than -16 MM; "
        "the sound is first brought up to the Peak, and lifted further, through a limiter, only if that leaves it under the floor. Push adds loudness above that: stop where it starts to sound squashed.\n\n"
        "AUTO OFF: the manual way. Press MEASURE, play the sound once, and the pass ends when the transport stops; play it once or twice more until it says SEALED. No delay.\n\n"
        "It cannot set your render dialog: render at 96 kHz, 24 bit, no dither, and leave Normalize on at -1 dBFS peak (it then changes nothing). 1 to 8 channels (mono, stereo, 5.1, 7.1).\n\n"
        "On the card: the outer ring is the loudness (gold is the floor, green where it is aiming), the inner ring the peak. When the sound is on standard the seal is stamped.";

    const char* verdictWord (int v)
    {
        switch (v)
        {
            case vMeasuring: return "LISTENING";
            case vAgain:     return "PLAY AGAIN";
            case vQuiet:     return "TOO QUIET";
            case vSquashed:  return "SQUASHED";
            case vOk:        return "SEALED";
            default:         return "READY";
        }
    }
    juce::Colour verdictColour (int v)
    {
        switch (v)
        {
            case vMeasuring: return juce::Colour (0xff9fd0ff);
            case vAgain:     return juce::Colour (0xffffe08a);
            case vQuiet: case vSquashed: return juce::Colour (0xffff8a50);
            case vOk:        return juce::Colour (0xffe9c56a);
            default:         return juce::Colour (0xffa39a7c);
        }
    }
    juce::String num (float v, int dp = 1) { return v < -100.0f ? juce::String ("--") : juce::String (v, dp); }
    // a level in dB to the seal's sweep (210 degrees either side of the top, 270 in all)
    float sweep (float db, float lo, float hi)
    {
        const float u = juce::jlimit (0.0f, 1.0f, (db - lo) / (hi - lo));
        return -0.75f * kPi + u * 1.5f * kPi;
    }
}

juce::AudioProcessorEditor* HallmarkTraits::createEditor (sk::SkProcessorBase& p)
{
    hallmarkPalette();
    return sk::rite::makeEditor<HallmarkEditor> (static_cast<HallmarkProcessor&> (p));
}

//==============================================================================
void HallmarkStage::update (float dt)
{
    haveView = typed.copyView (view) || haveView;
    if (! haveView) return;
    pulse += dt;
    liveSm += (view.liveMM - liveSm) * std::min (1.0f, dt * 12.0f);
    if (lastVerdict != view.verdict)
    {
        if (view.verdict == vOk && lastVerdict >= 0) stamp = 1.0f;   // the seal is struck
        lastVerdict = view.verdict;
    }
    stamp = std::max (0.0f, stamp - dt * 1.4f);
    sealSm += ((view.verdict == vOk ? 1.0f : 0.0f) - sealSm) * std::min (1.0f, dt * 4.0f);
}

void HallmarkStage::draw (juce::Graphics& g)
{
    using namespace sk::rite;
    if (! built)
    {
        built = true;
        card = sk::card::makeCard ((int) kCardW, (int) kCardH, sk::rite::cardOrPal().bg, kGold);
    }
    const auto& P = sk::rite::cardOrPal();
    g.drawImageTransformed (card, juce::AffineTransform::scale (0.5f));

    const auto c = centre();
    const hlm::Dsp::View v = haveView ? view : hlm::Dsp::View {};
    const float lvl = juce::jlimit (0.0f, 1.0f, (liveSm + 40.0f) / 40.0f);

    // the breath behind the seal: verdigris while it listens, gold when it is sealed
    glow (g, c, 150.0f, juce::Colour (0xff8fd0a4), (0.05f + 0.16f * lvl) * (1.0f - sealSm));
    glow (g, c, 150.0f + 30.0f * stamp, P.glow, 0.12f * sealSm + 0.35f * stamp);

    // the seal's disc and its rings
    g.setColour (P.panel.withAlpha (0.9f));
    g.fillEllipse (c.x - 100.0f, c.y - 100.0f, 200.0f, 200.0f);
    tickRing (g, c, 100.0f, 72, 3.0f, P.line.withAlpha (0.8f), 0.0f, 6, 1.0f);
    g.setColour (P.line);
    g.drawEllipse (c.x - 96.0f, c.y - 96.0f, 192.0f, 192.0f, 1.2f);
    g.setColour (P.line.withAlpha (0.7f));
    g.drawEllipse (c.x - 52.0f, c.y - 52.0f, 104.0f, 104.0f, 1.0f);

    const float a0 = -0.75f * kPi, a1 = 0.75f * kPi;
    // the outer ring: Momentary Max
    const float mLo = -30.0f, mHi = 0.0f, rM = 82.0f;
    arc (g, c, rM, a0, a1, P.line.withAlpha (0.55f), 6.0f);
    if (liveSm > -100.0f) arc (g, c, rM, a0, sweep (liveSm, mLo, mHi), juce::Colour (0xff77ad88).withAlpha (0.8f), 6.0f);
    auto tick = [&] (float db, juce::Colour col, float len, float w, float r)
    {
        const float a = sweep (db, mLo, mHi);
        g.setColour (col);
        g.drawLine (juce::Line<float> (onCircle (c, r - len, a), onCircle (c, r + len, a)), w);
    };
    tick (v.mix, P.ink, 8.0f, 1.6f, rM);
    tick (v.floorMM, juce::Colour (0xffe0b84a), 9.0f, 2.2f, rM);
    if (v.measured) tick (v.targetMM, juce::Colour (0xff7fe08a), 7.0f, 1.6f, rM);
    if (v.outMM > -100.0f) tick (v.outMM, juce::Colour (0xff9fd0ff), 6.0f, 2.4f, rM);
    {
        const auto p16 = onCircle (c, rM + 12.0f, sweep (-16.0f, mLo, mHi));
        g.setColour (juce::Colour (0xffff6a50)); g.fillEllipse (p16.x - 2.0f, p16.y - 2.0f, 4.0f, 4.0f);
    }

    // the inner ring: the peak against the Peak line
    const float pLo = -12.0f, pHi = 0.0f, rP = 62.0f;
    arc (g, c, rP, a0, a1, P.line.withAlpha (0.5f), 4.0f);
    if (v.outPk > -100.0f)
        arc (g, c, rP, a0, sweep (v.outPk, pLo, pHi), v.outPk > v.ceiling + 0.05f ? juce::Colour (0xffff6a50) : juce::Colour (0xffb5ad8a), 4.0f);
    {
        const float a = sweep (v.ceiling, pLo, pHi);
        g.setColour (juce::Colour (0xffe0b84a));
        g.drawLine (juce::Line<float> (onCircle (c, rP - 7.0f, a), onCircle (c, rP + 7.0f, a)), 2.0f);
    }
    if (v.grDb < -0.1f)   // the limiter at work: a notch on the inner ring
        arc (g, c, rP - 8.0f, a0, a0 + std::min (1.5f * kPi, -v.grDb / 12.0f * 1.5f * kPi), juce::Colour (0xffff8a50).withAlpha (0.8f), 2.5f);

    // the middle: the verdict, the numbers, the stamp
    const auto vc = verdictColour (v.verdict);
    g.setColour (vc);
    g.setFont (cinzel (15.0f).withExtraKerningFactor (0.2f));
    g.drawText (verdictWord (v.verdict), juce::Rectangle<float> (c.x - 56.0f, c.y - 18.0f, 112.0f, 20.0f), juce::Justification::centred, false);
    g.setColour (P.ink);
    g.setFont (mono (10.0f));
    g.drawText ("MM " + num (v.outMM) + "   PK " + num (v.outPk), juce::Rectangle<float> (c.x - 56.0f, c.y + 6.0f, 112.0f, 14.0f), juce::Justification::centred, false);
    if (v.outPk > -100.0f && v.outMM > -100.0f)
    {
        const float psr = v.outPk - v.outMM;
        g.setColour (psr < v.minPsr ? juce::Colour (0xffff8a50) : P.dim);
        g.drawText ("PSR " + juce::String (psr, 1), juce::Rectangle<float> (c.x - 56.0f, c.y + 21.0f, 112.0f, 14.0f), juce::Justification::centred, false);
    }
    if (stamp > 0.0f || sealSm > 0.5f)   // the stamped ring
    {
        g.setColour (P.glow.withAlpha (0.35f * sealSm + 0.6f * stamp));
        g.drawEllipse (c.x - 47.0f, c.y - 47.0f, 94.0f, 94.0f, 2.0f);
    }

    // under the seal: the gain, the floor, the sample rate
    g.setFont (mono (10.0f));
    g.setColour (juce::Colour (0xffe0b84a));
    g.drawText ("GAIN " + (v.gainDb >= 0.0f ? juce::String ("+") : juce::String()) + juce::String (v.gainDb, 1) + " DB    FLOOR " + juce::String (v.floorMM, 1) + " MM",
                juce::Rectangle<float> (c.x - 130.0f, c.y + 108.0f, 260.0f, 14.0f), juce::Justification::centred, false);
    g.setColour (haveView && v.sr != 96000 ? juce::Colour (0xffff8a50) : P.dim);
    g.drawText (haveView ? (v.sr != 96000 ? juce::String (v.sr) + " HZ: WANT 96000" : juce::String ("96000 HZ")) + "   " + juce::String (v.channels) + " CH" : juce::String(),
                juce::Rectangle<float> (c.x - 130.0f, c.y + 124.0f, 260.0f, 14.0f), juce::Justification::centred, false);
    if (v.armed && std::fmod (pulse, 1.0f) < 0.5f)
    {
        g.setColour (juce::Colour (0xffff6a50));
        g.fillEllipse (c.x - 4.0f, c.y - 34.0f, 8.0f, 8.0f);
    }
}

//==============================================================================
HallmarkEditor::HallmarkEditor (HallmarkProcessor& p)
    : Editor (p, { "Hallmark", kAbout, drawMark }), typed (p), stage (p)
{
    setStage (stage);
    sk::rite::dialsOnCard() = true;
    enableLightMode (hallmarkPalette);   // the Light mode row, first in the settings

    node (pMix,     "Mix Target",   0.0f);
    node (pPush,    "Push",        72.0f);
    node (pAuto,    "Auto Export", 144.0f);
    node (pMinPsr,  "Squash Alarm", 216.0f);
    node (pCeiling, "Peak",        288.0f);

    measureButton = button ("MEASURE", [this]
    {
        const bool autoOn = typed.getParam (pAuto) > 0.5f;
        typed.sendCommand (autoOn ? 1 : 0);   // Auto: start afresh; manual: arm or finish a pass
    });
    measureButton->setTooltip ("Auto Export is on: this starts afresh (it also does when the transport starts). Auto Export off: press, play the sound once, and the pass ends when the transport stops (or press again).");

    setting (pOriginal, "Hear original");
    settingButton ("CLEAR MEASUREMENT", [this] { typed.sendCommand (1); });
    outputSettings();
}

void HallmarkEditor::tick()
{
    Dsp::View v;
    if (! typed.copyView (v)) return;
    const int shown = v.autoOn ? 2 : (v.armed ? 1 : 0);
    if (shown != lastShown && measureButton != nullptr)
    {
        lastShown = shown;
        measureButton->setButtonText (shown == 2 ? "START AFRESH" : (shown == 1 ? "FINISH PASS" : "MEASURE"));
        measureButton->setToggleState (shown == 1, juce::dontSendNotification);
    }
}

void HallmarkEditor::status (juce::String& s)
{
    Dsp::View v;
    if (! typed.copyView (v)) { s = "Put it last on the master"; return; }
    if (v.autoOn)
    {
        switch (v.verdict)
        {
            case vMeasuring: s = "Listening ahead (" + juce::String (v.autoSecs, 0) + " s)"; break;
            case vQuiet:     s = "Too quiet: under the floor, even with the limiter"; break;
            case vSquashed:  s = "Squashed: the peak is too close to the loudness"; break;
            case vOk:        s = "Sealed: on standard"; break;
            default:         s = "Auto: play or render the sound, nothing to press"; break;
        }
        return;
    }
    switch (v.verdict)
    {
        case vMeasuring: s = "Listening: play the sound once"; break;
        case vAgain:     s = "Play it again to check"; break;
        case vQuiet:     s = "Too quiet: under the floor"; break;
        case vSquashed:  s = "Squashed: PSR too low"; break;
        case vOk:        s = "Sealed: on standard"; break;
        default:         s = "Press MEASURE and play the sound once"; break;
    }
}
