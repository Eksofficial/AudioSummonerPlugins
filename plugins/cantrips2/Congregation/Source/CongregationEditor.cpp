#include "CongregationEditor.h"
#include <algorithm>
#include <cmath>

using namespace cng;
using sk::rite::kPi;
using sk::rite::kTwoPi;

namespace
{
    void congregationPalette()
    {
        auto& P = sk::rite::pal();
        P.bg = grimoire::col::bg;   // the shared ground (docs/design-system); the rest of this palette stays unique
        P.panel = juce::Colour (0xff1c140d);
        P.line = juce::Colour (0xff453529);
        P.ink = juce::Colour (0xfff3e5c8);
        P.dim = juce::Colour (0xffa59372);
        P.accent = juce::Colour (0xffe6a24a);
        P.accent2 = juce::Colour (0xfffbe9c2);
        P.glow = juce::Colour (0xffffb25a);
        sk::rite::applyLight();   // light mode (SkLight.h), if the person has it on
    }

    // the little hooded flame beside the title
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        juce::Path p;
        p.startNewSubPath (r.getX(), r.getBottom());
        p.quadraticTo (r.getX(), r.getY() + r.getHeight() * 0.1f, r.getCentreX(), r.getY());
        p.quadraticTo (r.getRight(), r.getY() + r.getHeight() * 0.1f, r.getRight(), r.getBottom());
        p.closeSubPath();
        g.setColour (c);
        g.fillPath (p);
        g.setColour (sk::rite::cardOrPal().bg);
        g.fillEllipse (r.getCentreX() - 2.0f, r.getCentreY() - 2.0f, 4.0f, 5.0f);
    }

    const char* const kAbout =
        "Congregation is a cult in a box: up to 32 people, murmuring, whispering and chanting around you, in the key of your score. "
        "Each person has their own voice, breath, place and distance.\n\n"
        "Fervour moves them one by one from a whisper, through a murmur, to a full chant, so it never snaps. Distance sets how far away they are "
        "(near is bright and all around you, far is dull and drowned in the room). Key and Scale choose what they chant; Discord makes them stray. "
        "Cadence is how long one swell of the rite takes; Swell is how deep it goes; Hush quiets them when your track is loud.\n\n"
        "It plays live on the track (your sound passes through), and BIND LOOP renders a seamless loop of the length set in the settings: "
        "the end is faded into the start. Drag it out of the chip into your DAW or game project. Press REROLL for a different congregation; "
        "Lock Randomness keeps one.\n\n"
        "Your voice: drop a recording of a voice on the circle (or LOAD VOICE in the settings) and the congregation sings it. Congregation finds the steadiest stretch of it, "
        "makes a seamless loop of that, and every person sings it on their own note of the key, a little detuned, with a breath of their own. A held vowel, a hum, an \"ah\", "
        "a few seconds of anyone speaking or singing works; a clean take with one steady note works best. Your Voice sets how much of the chant is yours (0 is the invented voices). "
        "The recording is saved with the session, and BIND LOOP renders with it.";
}

juce::AudioProcessorEditor* CongregationTraits::createEditor (sk::SkProcessorBase& p)
{
    congregationPalette();
    return sk::rite::makeEditor<CongregationEditor> (static_cast<CongregationProcessor&> (p));
}

//==============================================================================
void CongregationStage::filesDropped (const juce::StringArray& files, int, int)
{
    dropping = false;
    for (auto& f : files)
        if (sk::render::isAudioFile (f)) { if (onFile) onFile (juce::File (f)); return; }
}

CongregationStage::CongregationStage (CongregationProcessor& p) : Stage (p), typed (p) {}

void CongregationStage::update (float)
{
    if (typed.copyView (view)) haveView = true;
    swellSm += (view.swell - swellSm) * 0.2f;
    levelSm += (view.level - levelSm) * 0.3f;
    for (int i = 0; i < Dsp::kMax; ++i)
    {
        const auto& m = view.m[(size_t) i];
        ampSm[(size_t) i] += (m.amp - ampSm[(size_t) i]) * 0.35f;
        float da = m.az - azSm[(size_t) i];
        while (da > kPi) da -= kTwoPi;
        while (da < -kPi) da += kTwoPi;
        azSm[(size_t) i] += da * 0.15f;
        radSm[(size_t) i] += (m.rad - radSm[(size_t) i]) * 0.15f;
    }
}

void CongregationStage::draw (juce::Graphics& g)
{
    using namespace sk::rite;
    const auto& P = sk::rite::cardOrPal();
    const auto c = centre();
    const float t = (float) time;
    const int n = haveView ? juce::jlimit (1, Dsp::kMax, view.members) : juce::jlimit (1, Dsp::kMax, juce::roundToInt (param (pFaithful)));

    // the distance rings
    for (float r : { 36.0f, 88.0f, 140.0f })
    {
        g.setColour (P.line.withAlpha (0.35f));
        g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 0.8f);
    }

    // the breath of the rite
    {
        const float r = 44.0f + 80.0f * swellSm;
        arc (g, c, r, 0.0f, kTwoPi, P.accent.withAlpha (0.10f + 0.25f * swellSm), 6.0f);
        arc (g, c, r, 0.0f, kTwoPi, P.accent.withAlpha (0.35f + 0.4f * swellSm), 1.0f);
    }

    // the cadence: a hand sweeping the outer ring, with a trail
    {
        const float cyc = haveView ? view.cycle : 0.0f;
        const float a = cyc * kTwoPi;
        const float R = kRing + 22.0f;
        for (int i = 0; i < 18; ++i)
        {
            const float f = (float) i / 18.0f;
            arc (g, c, R, a - 0.9f * (f + 0.055f), a - 0.9f * f, P.accent.withAlpha (0.55f * (1.0f - f)), 3.0f);
        }
        glow (g, onCircle (c, R, a), 12.0f, P.glow, 0.8f);
        g.setColour (P.accent2);
        const auto tip = onCircle (c, R, a);
        g.fillEllipse (tip.x - 3.0f, tip.y - 3.0f, 6.0f, 6.0f);
    }

    // the faithful, where the engine really puts them: the top is in front of you
    for (int i = 0; i < n; ++i)
    {
        const auto& m = view.m[(size_t) i];
        const float rpix = 36.0f + 104.0f * radSm[(size_t) i];
        const float sway = std::sin (t * 1.1f + (float) i * 1.7f) * 1.3f;
        auto p = onCircle (c, rpix, azSm[(size_t) i]);
        p.x += sway;
        const float s = 1.0f - 0.32f * radSm[(size_t) i];
        const float amp = juce::jlimit (0.0f, 1.0f, ampSm[(size_t) i]);
        const juce::Colour mouth = m.wC > 0.5f ? P.accent2 : (m.wM > 0.4f ? P.accent : juce::Colour (0xffcdd6ff));

        glow (g, { p.x, p.y + 6.0f * s }, 14.0f * s, P.glow, 0.10f + 0.5f * amp);
        juce::Path hood;
        hood.startNewSubPath (p.x - 5.5f * s, p.y + 7.0f * s);
        hood.quadraticTo (p.x - 5.5f * s, p.y - 9.0f * s, p.x, p.y - 10.0f * s);
        hood.quadraticTo (p.x + 5.5f * s, p.y - 9.0f * s, p.x + 5.5f * s, p.y + 7.0f * s);
        hood.closeSubPath();
        g.setColour (juce::Colour (0xff0a0705));
        g.fillPath (hood);
        g.setColour (P.line.interpolatedWith (P.accent, amp * 0.6f));
        g.strokePath (hood, juce::PathStrokeType (1.0f));
        g.setColour (mouth.withAlpha (0.25f + 0.75f * amp));
        g.fillEllipse (p.x - 1.5f * s, p.y - 4.0f * s, 3.0f * s, 3.4f * s + 2.0f * amp * s);
        // the candle at their feet
        const float flick = 0.7f + 0.3f * std::sin (t * 9.0f + (float) i * 2.3f);
        g.setColour (P.accent2.withAlpha (0.5f + 0.5f * flick));
        g.fillEllipse (p.x - 1.3f * s, p.y + 8.0f * s, 2.6f * s, 3.4f * s);
    }

    // you, at the middle
    {
        const float r = 8.0f;
        glow (g, c, 30.0f, P.glow, 0.25f + 0.4f * levelSm);
        g.setColour (P.bg);
        g.fillEllipse (c.x - r - 2.0f, c.y - r - 2.0f, (r + 2.0f) * 2.0f, (r + 2.0f) * 2.0f);
        g.setColour (P.accent2.withAlpha (0.9f));
        g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 1.4f);
        juce::Path tri;
        tri.addTriangle (c.x, c.y - 5.0f, c.x - 4.5f, c.y + 3.0f, c.x + 4.5f, c.y + 3.0f);
        g.setColour (P.accent.withAlpha (0.9f));
        g.strokePath (tri, juce::PathStrokeType (1.0f));
    }

    // your voice, drawn round your heart: a ring of its peaks, lit while it sings
    if (! wave.empty())
    {
        const float amt = haveView ? view.voiceAmt : 1.0f;
        const bool busy = haveView && view.analysing;
        const int N = 72;
        for (int i = 0; i < N; ++i)
        {
            const float a = kTwoPi * (float) i / (float) N;
            const float pk = wave[(size_t) ((i * (int) wave.size()) / N)];
            const float len = 2.0f + 9.0f * pk;
            const auto p0 = onCircle (c, 17.0f, a), p1 = onCircle (c, 17.0f + len, a);
            const float pulse = busy ? 0.5f + 0.5f * std::sin (t * 8.0f - (float) i * 0.3f) : 1.0f;
            g.setColour (P.accent2.withAlpha ((0.25f + 0.55f * amt) * pulse));
            g.drawLine (p0.x, p0.y, p1.x, p1.y, 1.1f);
        }
    }

    if (dropping)
    {
        g.setColour (P.accent.withAlpha (0.18f));
        g.fillEllipse (c.x - 150.0f, c.y - 150.0f, 300.0f, 300.0f);
        g.setColour (P.accent2);
        g.setFont (cinzel (13.0f).withExtraKerningFactor (0.2f));
        g.drawText ("DROP A VOICE FOR THEM TO SING", juce::Rectangle<float> (c.x - 150.0f, c.y + 34.0f, 300.0f, 20.0f), juce::Justification::centred, false);
    }
}

void CongregationStage::stageDown (juce::Point<float> p, const juce::MouseEvent&)
{
    const auto c = centre();
    if (std::hypot (p.x - c.x, p.y - c.y) < 150.0f)
    {
        dragging = true;
        startY = p.y;
        dragBegin (pFervour);
    }
}

void CongregationStage::stageDrag (juce::Point<float> p, const juce::MouseEvent&)
{
    if (dragging) dragSet (dragStartValue - (p.y - startY) / 2.2f);
}

void CongregationStage::stageWheel (juce::Point<float>, const juce::MouseWheelDetails& w)
{
    setParam (pFaithful, param (pFaithful) + (w.deltaY > 0.0f ? 1.0f : (w.deltaY < 0.0f ? -1.0f : 0.0f)));
}

//==============================================================================
LoopRender::~LoopRender()
{
    renderer.stop();
    const juce::ScopedLock sl (session->lock);
    for (auto& path : session->written)
        if (! session->kept.contains (path)) juce::File (path).deleteFile();
}

std::vector<juce::File> LoopRender::files() const
{
    const juce::ScopedLock sl (session->lock);
    return session->latest;
}

void LoopRender::keep (const std::vector<juce::File>& f)
{
    const juce::ScopedLock sl (session->lock);
    for (auto& x : f) session->kept.addIfNotAlreadyThere (x.getFullPathName());
}

void LoopRender::request()
{
    std::vector<float> params ((size_t) proc.numParams());
    for (int i = 0; i < proc.numParams(); ++i) params[(size_t) i] = proc.getParam (i);
    const unsigned int sd = proc.currentSeed();
    const double rate = proc.engineSampleRate() > 1000.0 ? proc.engineSampleRate() : 48000.0;
    const double loopSec = kLoopSeconds[juce::jlimit (0, 3, juce::roundToInt (params[(size_t) pLoop]))];
    const int pi = proc.getPresetIndex();
    const juce::String label = juce::isPositiveAndBelow (pi, proc.numPresets()) && ! proc.presetIsEdited() ? proc.presetName (pi) : juce::String ("Custom");
    std::vector<float> voiceAudio, voiceMeta;
    proc.readMemory (voiceAudio, voiceMeta);
    const auto folder = sk::render::renderFolder ("Congregation");
    const auto name = juce::File::createLegalFileName ("Congregation - " + label + " - " + kKeys[juce::jlimit (0, 11, juce::roundToInt (params[(size_t) pKey]))] + " "
                                                        + kScales[juce::jlimit (0, 4, juce::roundToInt (params[(size_t) pScale]))] + " - " + juce::String ((int) loopSec) + "s loop - "
                                                        + juce::Time::getCurrentTime().formatted ("%H%M%S") + "-" + juce::String (++renderCount));
    auto sess = session;
    renderer.request ([params, sd, rate, loopSec, folder, name, sess, voiceAudio, voiceMeta] (juce::File& out, const std::atomic<bool>& cancel)
    {
        auto d = std::make_unique<Dsp>();
        d->prepare (rate);
        d->regenerate (sd);
        d->setOutput (sk::OutMode::stereo, 0.0);
        if (voiceMeta.size() >= 5 && voiceMeta[2] > 0.0f) d->setVoice (voiceAudio, voiceMeta);   // your voice sings in the loop
        auto p = params;
        p[(size_t) pDry] = 0.0f;
        p[(size_t) pReact] = 0.0f;
        p[(size_t) pFollow] = 0.0f;   // a loop has no input to follow
        d->setParams (p.data());
        double o[8];

        // let the congregation settle, and the limiter's lookahead pass, before the loop starts
        const int warm = (int) (8.0 * rate) + d->getLatencySamples();
        for (int i = 0; i < warm; ++i)
        {
            if ((i & 4095) == 0 && cancel.load()) return false;
            d->process (0.0, 0.0, o);
        }
        const int N = (int) (loopSec * rate), X = juce::jmin ((int) (4.0 * rate), N / 3), total = N + X;
        std::vector<float> L ((size_t) total), R ((size_t) total);
        for (int i = 0; i < total; ++i)
        {
            if ((i & 4095) == 0 && cancel.load()) return false;
            d->process (0.0, 0.0, o);
            L[(size_t) i] = (float) o[0]; R[(size_t) i] = (float) o[1];
        }
        // seamless: the first X samples are faded into the extra X samples that follow the end
        std::vector<float> oL ((size_t) N), oR ((size_t) N);
        for (int i = 0; i < N; ++i)
        {
            if (i < X)
            {
                const double u = ((double) i + 0.5) / (double) X;
                const float gin = (float) std::sin (u * juce::MathConstants<double>::halfPi), gout = (float) std::cos (u * juce::MathConstants<double>::halfPi);
                oL[(size_t) i] = L[(size_t) i] * gin + L[(size_t) (N + i)] * gout;
                oR[(size_t) i] = R[(size_t) i] * gin + R[(size_t) (N + i)] * gout;
            }
            else { oL[(size_t) i] = L[(size_t) i]; oR[(size_t) i] = R[(size_t) i]; }
        }
        out = folder.getChildFile (name + ".wav");
        if (! sk::render::writeWav (out, oL, oR, rate)) return false;
        const juce::ScopedLock sl (sess->lock);
        sess->written.add (out.getFullPathName());
        sess->latest = { out };
        while (sess->written.size() > 3)
        {
            const auto old = sess->written[0];
            if (! sess->kept.contains (old)) juce::File (old).deleteFile();
            sess->written.remove (0);
        }
        return true;
    });
}

//==============================================================================
CongregationEditor::CongregationEditor (CongregationProcessor& p)
    : Editor (p, { "Congregation", kAbout, drawMark, 0, 0, {}, {}, false, 0, "hooded voices, chanting around you", 280.0f, 272.0f, 196.0f }), typed (p), stage (p), loop (p), sound (p, cng::Dsp::kMaxSeconds)
{
    setStage (stage);
    sk::rite::dialsOnCard() = true;
    enableLightMode (congregationPalette);   // the Light mode row, first in the settings

    // nine dials on the ring, 40 degrees apart
    static const struct { int param; const char* label; } dials[9] = {
        { pFaithful, "Faithful" }, { pFervour, "Fervour" }, { pDistance, "Distance" }, { pDiscord, "Discord" }, { pKey, "Key" },
        { pScale, "Scale" }, { pVowel, "Vowel" }, { pCadence, "Cadence" }, { pSwell, "Swell" } };
    for (int i = 0; i < 9; ++i) nodes9[(size_t) i] = node (dials[i].param, dials[i].label, 40.0f * (float) i);

    button ("REROLL", [this] { typed.reroll(); })->setTooltip ("A different congregation: new voices, places and rhythms.");
    bindButton = button ("BIND LOOP", [this] { loop.request(); msg = "Binding a loop..."; msgTicks = 20; });
    bindButton->setTooltip ("Render a seamless loop of the length set in the settings, to drag out.");

    chip.readyText = "DRAG THE LOOP";
    chip.busyText = "BINDING LOOP...";
    chip.files = [this] { return loop.files(); };
    chip.busy = [this] { return loop.busy(); };
    chip.onDragged = [this] (const std::vector<juce::File>& f) { loop.keep (f); };
    chip.setTooltip ("Drag the rendered loop into your DAW or game project. Right-click to save a copy.");
    setDragSet (chip);

    loopButton = settingButton ("", [this]
    {
        const int next = (juce::jlimit (0, 3, (int) std::lround (typed.getParam (pLoop))) + 1) % 4;
        typed.setParamFromUi (pLoop, (float) next);
        loopButton->setButtonText ("Loop: " + juce::String (kLoops[next]));
    });
    loopButton->setButtonText ("Loop: " + juce::String (kLoops[juce::jlimit (0, 3, (int) std::lround (typed.getParam (pLoop)))]));
    loopButton->setTooltip ("Length of the loop BIND LOOP renders. Click to cycle 8, 16, 32, 64 s.");
    stage.onFile = [this] (const juce::File& f)
    {
        juce::String err;
        if (sound.load (f, err)) { msg = "Your voice: " + f.getFileNameWithoutExtension(); stage.wave = sound.wave(); }
        else msg = err;
        msgTicks = 40;
    };
    settingButton ("LOAD VOICE", [this] { sound.browse ([this] (const juce::String& e) { if (e.isNotEmpty()) { msg = e; msgTicks = 40; } else { msg = "Your voice: " + sound.soundName(); msgTicks = 40; } stage.wave = sound.wave(); }); })
        ->setTooltip ("Choose a recording of a voice for the congregation to sing (you can also drop it on the circle).");
    settingButton ("FORGET VOICE", [this] { sound.forget(); stage.wave = sound.wave(); })->setTooltip ("Go back to the invented voices.");
    setting (pVoice, "Your voice");
    setting (pFollow, "Follow input");
    setting (pReact, "Hush");
    setting (pDry, "Dry");
    setting (pLevel, "Level");
    setting (pCeiling, "Ceiling");
    outputSettings();
}

void CongregationEditor::tick()
{
    bindButton->busy = loop.busy();
    bindButton->repaint();
    // (1.14.0) the Loop button follows the parameter, so a preset, undo or automation shows what BIND LOOP will render
    const int loopNow = juce::jlimit (0, 3, (int) std::lround (typed.getParam (pLoop)));
    if (loopNow != shownLoop) { shownLoop = loopNow; loopButton->setButtonText ("Loop: " + juce::String (kLoops[loopNow])); }
    if (stage.haveView)
    {
        const auto& v = stage.view;
        if (sound.poll (v.memVersion)) stage.wave = sound.wave();
        // the dials glow with the part of the rite they shape
        nodes9[1]->lit = v.level;                        // fervour
        nodes9[8]->lit = v.swell;                        // swell
        nodes9[7]->lit = v.cycle < 0.5f ? v.cycle * 2.0f : 2.0f - v.cycle * 2.0f;   // cadence
        for (auto* n : { nodes9[1], nodes9[7], nodes9[8] }) n->repaint();
    }
    if (loop.doneCount() != lastDone) { lastDone = loop.doneCount(); msg = "Loop bound: drag it out"; msgTicks = 40; }
    if (msgTicks > 0) --msgTicks;
}

void CongregationEditor::status (juce::String& s)
{
    if (msgTicks > 0 && msg.isNotEmpty()) { s = msg; return; }
    const int key = juce::jlimit (0, 11, (int) std::lround (typed.getParam (pKey)));
    const int scale = juce::jlimit (0, 4, (int) std::lround (typed.getParam (pScale)));
    const float f = typed.getParam (pFervour) * 0.01f;
    const auto list = loop.files();
    s = juce::String (kKeys[key]) + " " + kScales[scale] + "   .   " + (f < 0.25f ? "whispering" : (f < 0.6f ? "murmuring" : "chanting")) + "   .   "
        + juce::String ((int) std::lround (typed.getParam (pFaithful))) + " faithful   .   " + kLoops[juce::jlimit (0, 3, (int) std::lround (typed.getParam (pLoop)))] + " loop"
        + (list.empty() ? "" : "   .   ready")
        + (sound.hasSound() ? "   .   voice: " + sound.soundName() + (stage.haveView && stage.view.analysing ? " (listening...)" : "") : juce::String());
}
