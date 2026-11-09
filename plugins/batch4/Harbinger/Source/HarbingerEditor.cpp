#include "HarbingerEditor.h"
#include <algorithm>
#include <cmath>

using namespace hrb;
using sk::rite::kPi;
using sk::rite::kTwoPi;

namespace
{
    void harbingerPalette()
    {
        auto& P = sk::rite::pal();
        P.bg = juce::Colour (0xff0b0a0c);
        P.panel = juce::Colour (0xff17141a);
        P.line = juce::Colour (0xff3a3038);
        P.ink = juce::Colour (0xfff2ebe4);
        P.dim = juce::Colour (0xff9a8c90);
        P.accent = juce::Colour (0xffe8793a);
        P.accent2 = juce::Colour (0xffffd6a8);
        P.glow = juce::Colour (0xffff9a52);
    }

    // the mark beside the title: a ring with a rising stroke and an impact star
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        g.setColour (c);
        g.drawEllipse (r.reduced (2.0f), 2.0f);
        const auto m = r.getCentre();
        juce::Path p;
        p.startNewSubPath (m.x - 6.0f, m.y + 5.0f);
        p.lineTo (m.x - 1.0f, m.y + 1.0f);
        p.lineTo (m.x + 2.0f, m.y - 1.0f);
        g.strokePath (p, juce::PathStrokeType (1.8f));
        for (int i = 0; i < 6; ++i)
        {
            const float a = kTwoPi * (float) i / 6.0f;
            g.drawLine (m.x + 3.0f + std::sin (a) * 1.5f, m.y - 2.0f - std::cos (a) * 1.5f, m.x + 3.0f + std::sin (a) * 4.5f, m.y - 2.0f - std::cos (a) * 4.5f, 1.2f);
        }
    }

    const char* const kAbout =
        "Harbinger designs the rise and the impact of a trailer, a game or a film: one sound, Build, then a short silent gap, then the Hit, then its Tail. "
        "Choose a Character, set the Length (seconds, or bars of the host tempo) and the hit lands exactly there.\n\n"
        "The build is made of layers, each one placed in the room by itself: a noise sweep that orbits you and tightens as it speeds up; an endless Shepard rise "
        "that starts wide in the surrounds and narrows to the front; a reverse swell (the hit's own reverb, reversed, wide and different in every speaker); "
        "ticks and thumps that quicken and travel back to front; a sub swell (front left / right and LFE only); a metal scrape. "
        "The gap cuts the build, pulls in a short reverse wash, and goes silent for the last few milliseconds, which is what makes the hit feel like a hit.\n\n"
        "The hit is a pitch-dropping sub boom (front and LFE), a crack that is front-weighted with a brief surround pressure burst, a stone / metal / drum / glass body "
        "with every mode in its own place, and a tail that has a different reverb line in every speaker and opens wide. Spread says how wide and active the surround is.\n\n"
        "ARM INPUT, or drop a file on the ring, to layer your own sound into the hit. AUDITION plays it on the track (double-click the ring too). "
        "The whole thing is also rendered to a file in the background, in the layout of the track (or the File format you choose): drag it from the chip into your DAW or game project. "
        "Stereo, binaural, 5.1 and 7.1 are composed separately, not copied, and the stereo fold-down stays strong.";

    const char* const kLayerHint[kLayers] = { "orbit", "rise", "swell", "ticks", "sub", "scrape", "inhale", "boom", "crack", "body", "tail", "yours" };
}

juce::AudioProcessorEditor* HarbingerTraits::createEditor (sk::SkProcessorBase& p)
{
    harbingerPalette();
    return sk::rite::makeEditor<HarbingerEditor> (static_cast<HarbingerProcessor&> (p));
}

//==============================================================================
HarbingerRenders::~HarbingerRenders()
{
    renderer.stop();
    const juce::ScopedLock sl (session->lock);
    for (auto& path : session->written)
        if (! session->kept.contains (path)) juce::File (path).deleteFile();
}

juce::uint64 HarbingerRenders::hash (int autoMode, double bpm) const
{
    juce::uint64 h = 1469598103934665603ull;
    auto mixIn = [&h] (const void* data, size_t n)
    {
        auto* b = static_cast<const unsigned char*> (data);
        for (size_t i = 0; i < n; ++i) { h ^= b[i]; h *= 1099511628211ull; }
    };
    for (int i = 0; i < proc.numParams(); ++i) { const float v = proc.getParam (i); mixIn (&v, sizeof v); }
    const unsigned int sd = proc.currentSeed();
    mixIn (&sd, sizeof sd);
    const double r = proc.engineSampleRate();
    mixIn (&r, sizeof r);
    mixIn (&autoMode, sizeof autoMode);
    const double b = proc.getParam (pLenMode) > 0.5f ? std::round (bpm * 100.0) : 0.0;   // the tempo only matters in bars
    mixIn (&b, sizeof b);
    return h;
}

void HarbingerRenders::poll (bool soundChanged, int autoMode, double bpm)
{
    if (soundChanged) dirty = true;
    const auto h = hash (autoMode, bpm);
    if (h != lastHash) { lastHash = h; dirty = true; quiet = 0; }
    else ++quiet;
    if (dirty && quiet > 4)
    {
        dirty = false;
        request (autoMode, bpm);
    }
}

void HarbingerRenders::request (int autoMode, double bpm)
{
    struct Snap { std::vector<float> params, audio, meta; unsigned int seed = 1; double rate = 48000.0; };
    auto snap = std::make_shared<Snap>();
    proc.readMemory (snap->audio, snap->meta);
    snap->params.resize ((size_t) proc.numParams());
    for (int i = 0; i < proc.numParams(); ++i) snap->params[(size_t) i] = proc.getParam (i);
    snap->seed = proc.currentSeed();
    snap->rate = proc.engineSampleRate() > 1000.0 ? proc.engineSampleRate() : 48000.0;
    const int pi = proc.getPresetIndex();
    const juce::String label = juce::isPositiveAndBelow (pi, proc.numPresets()) && ! proc.presetIsEdited() ? proc.presetName (pi) : juce::String ("Custom");
    const auto folder = sk::render::renderFolder ("Harbinger");
    const auto base = juce::File::createLegalFileName ("Harbinger - " + label + " - " + juce::Time::getCurrentTime().formatted ("%H%M%S") + "-" + juce::String (++renderCount));
    auto sess = session;
    renderer.request ([snap, folder, base, sess, autoMode, bpm] (juce::File& out, const std::atomic<bool>& cancel)
    {
        RenderOut ro;
        if (! renderFile (snap->params, snap->seed, snap->rate, autoMode, bpm, snap->audio, snap->meta, &cancel, ro) || ro.ch.empty()) return false;
        const int nCh = (int) ro.ch.size();
        const auto file = folder.getChildFile (base + " - " + (nCh == 8 ? "7.1" : (nCh == 6 ? "5.1" : (ro.mode == sk::OutMode::binaural ? "Binaural" : "Stereo"))) + ".wav");
        file.getParentDirectory().createDirectory();
        file.deleteFile();
        std::unique_ptr<juce::OutputStream> os (file.createOutputStream().release());
        if (os == nullptr) return false;
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), snap->rate, (unsigned int) nCh, 24, {}, 0));
        if (w == nullptr) return false;
        os.release();   // the writer owns the stream now
        std::vector<const float*> chans;
        for (auto& c : ro.ch) chans.push_back (c.data());
        if (! w->writeFromFloatArrays (chans.data(), nCh, (int) ro.ch[0].size())) return false;
        w.reset();
        out = file;
        const juce::ScopedLock sl (sess->lock);
        sess->written.add (file.getFullPathName());
        sess->latest = { file };
        sess->channels = nCh;
        while (sess->written.size() > 4)
        {
            const auto old = sess->written[0];
            if (! sess->kept.contains (old)) juce::File (old).deleteFile();
            sess->written.remove (0);
        }
        return true;
    });
}

//==============================================================================
HarbingerStage::HarbingerStage (HarbingerProcessor& p) : Stage (p), typed (p) {}

void HarbingerStage::filesDropped (const juce::StringArray& files, int, int)
{
    dropping = false;
    for (auto& f : files)
        if (sk::render::isAudioFile (f)) { if (onFile) onFile (juce::File (f)); return; }
}

void HarbingerStage::update (float)
{
    if (typed.copyView (view)) haveView = true;
    levelSm += (view.level - levelSm) * 0.3f;
    for (int v = 0; v < sk::MaxV; ++v)
    {
        float m = 0.0f;
        for (int l = 0; l < kLayers; ++l) m = juce::jmax (m, view.layer[l][v]);
        spk[(size_t) v] += (juce::jmin (1.0f, m * 1.8f) - spk[(size_t) v]) * 0.35f;
    }
    // the hit: a flash when the playhead crosses it
    const float total = juce::jmax (0.01f, view.lengthSec + view.tailSec);
    const float hitAt = view.lengthSec / total;
    if (view.playing && lastPlay < hitAt && view.play >= hitAt) hitFlash = 1.0f;
    lastPlay = view.play;
    hitFlash *= 0.93f;
}

void HarbingerStage::draw (juce::Graphics& g)
{
    using namespace sk::rite;
    const auto& P = pal();
    const auto c = centre();
    const float R = 118.0f;
    const float len = param (pLenMode) > 0.5f && haveView ? view.lengthSec : (haveView ? view.lengthSec : param (pSeconds));
    const float gapS = haveView ? view.gapSec : param (pGap);
    const float tailS = haveView ? view.tailSec : param (pTail);
    const float total = juce::jmax (0.01f, len + tailS);
    const float fb = juce::jmax (0.0f, len - gapS) / total, fh = len / total;

    // the clock: build (bright, climbing), gap (dark notch), tail (thin, fading)
    auto seg = [&] (float from, float to, juce::Colour col, float thick, int steps)
    {
        for (int i = 0; i < steps; ++i)
        {
            const float a0 = from + (to - from) * (float) i / (float) steps, a1 = from + (to - from) * (float) (i + 1) / (float) steps;
            const float k = (float) (i + 1) / (float) steps;
            arc (g, c, R, a0 * kTwoPi, a1 * kTwoPi, col.withAlpha (col.getFloatAlpha() * (0.35f + 0.65f * k)), thick * (0.5f + 0.5f * k));
        }
    };
    seg (0.0f, fb, P.accent, 5.0f, 40);
    g.setColour (P.line);
    arc (g, c, R, fb * kTwoPi, fh * kTwoPi, P.line, 1.2f);
    {
        juce::Path p;
        const int steps = 40;
        for (int i = 0; i <= steps; ++i)
        {
            const float k = (float) i / (float) steps;
            const auto q = onCircle (c, R, (fh + (1.0f - fh) * k) * kTwoPi);
            if (i == 0) p.startNewSubPath (q); else p.lineTo (q);
        }
        g.setColour (P.accent2.withAlpha (0.35f));
        g.strokePath (p, juce::PathStrokeType (1.6f));
    }
    // the hit
    {
        const auto h = onCircle (c, R, fh * kTwoPi);
        glow (g, h, 26.0f + 40.0f * hitFlash, P.glow, 0.35f + 0.6f * hitFlash);
        g.setColour (P.accent2);
        for (int i = 0; i < 12; ++i)
        {
            const float a = kTwoPi * (float) i / 12.0f + 0.2f;
            const auto p0 = h + juce::Point<float> (std::sin (a), -std::cos (a)) * 5.0f;
            const auto p1 = h + juce::Point<float> (std::sin (a), -std::cos (a)) * (9.0f + 8.0f * hitFlash + ((i & 1) ? 0.0f : 4.0f));
            g.drawLine (p0.x, p0.y, p1.x, p1.y, 1.3f);
        }
    }
    // building: a spark runs round while the reverse swell is made
    if (haveView && view.prep < 0.999f)
    {
        arc (g, c, R + 22.0f, 0.0f, kTwoPi * view.prep, P.accent.withAlpha (0.8f), 2.0f);
        glow (g, onCircle (c, R + 22.0f, kTwoPi * view.prep), 10.0f, P.glow, 0.8f);
    }
    // the playhead
    if (haveView && view.playing)
    {
        const auto sp = onCircle (c, R, view.play * kTwoPi);
        glow (g, sp, 20.0f, P.glow, 0.85f);
        g.setColour (P.accent2);
        g.fillEllipse (sp.x - 3.5f, sp.y - 3.5f, 7.0f, 7.0f);
    }

    // the speakers, round the middle, lit by what each one plays
    if (haveView)
    {
        const int nv = juce::jlimit (2, sk::MaxV, view.channels);
        for (int v = 0; v < nv; ++v)
        {
            const float az = view.speakerAz[v];
            const bool stereo = view.mode == 0;
            const float a = stereo ? (v == 0 ? -0.6f : 0.6f) : az;
            const float rr = 54.0f + (v >= 8 ? -14.0f : 0.0f);
            const auto p = onCircle (c, rr, a);
            const float k = spk[(size_t) v];
            glow (g, p, 14.0f + 20.0f * k, P.glow, 0.05f + 0.7f * k);
            g.setColour (P.ink.withAlpha (0.35f + 0.65f * k));
            g.fillEllipse (p.x - 3.5f - 3.0f * k, p.y - 3.5f - 3.0f * k, 7.0f + 6.0f * k, 7.0f + 6.0f * k);
        }
        // you, at the middle
        g.setColour (P.dim.withAlpha (0.6f));
        g.fillEllipse (c.x - 3.0f, c.y - 3.0f, 6.0f, 6.0f);
        // the busiest layer, named
        int best = -1; float bv = 0.03f;
        for (int l = 0; l < kLayers; ++l)
        {
            float m = 0.0f; for (int v = 0; v < nv; ++v) m = juce::jmax (m, view.layer[l][v]);
            if (m > bv) { bv = m; best = l; }
        }
        g.setColour (P.accent.withAlpha (0.8f));
        g.setFont (cinzel (9.5f).withExtraKerningFactor (0.25f));
        g.drawText (best >= 0 && view.playing ? juce::String (kLayerHint[best]).toUpperCase() : juce::String(), juce::Rectangle<float> (c.x - 60.0f, c.y + 78.0f, 120.0f, 14.0f), juce::Justification::centred, false);
    }

    // the numbers
    {
        g.setColour (P.ink);
        g.setFont (cinzel (22.0f).withExtraKerningFactor (0.06f));
        g.drawText (juce::String (len, len < 10.0f ? 2 : 1) + " s", juce::Rectangle<float> (c.x - 70.0f, c.y - 128.0f + 4.0f, 140.0f, 26.0f), juce::Justification::centred, false);
        g.setColour (P.dim);
        g.setFont (cinzel (9.5f).withExtraKerningFactor (0.25f));
        juce::String q = "BUILD  .  GAP " + juce::String (gapS, 2) + "  .  HIT  .  TAIL " + juce::String (tailS, 1);
        if (param (pLenMode) > 0.5f) q = juce::String (juce::roundToInt (param (pBars))) + " BARS AT " + juce::String (juce::roundToInt (haveView ? view.bpm : 120.0f)) + " BPM";
        g.drawText (q, juce::Rectangle<float> (c.x - 130.0f, c.y - 100.0f + 2.0f, 260.0f, 14.0f), juce::Justification::centred, false);
        g.setColour (P.accent);
        g.drawText (haveView && view.hasSound && param (pOwn) > 0.5f ? "YOUR SOUND IN THE HIT" : juce::String(), juce::Rectangle<float> (c.x - 100.0f, c.y + 92.0f, 200.0f, 14.0f), juce::Justification::centred, false);
    }

    if (dropping)
    {
        g.setColour (P.accent.withAlpha (0.18f));
        g.fillEllipse (c.x - 150.0f, c.y - 150.0f, 300.0f, 300.0f);
        g.setColour (P.accent2);
        g.setFont (cinzel (13.0f).withExtraKerningFactor (0.2f));
        g.drawText ("DROP TO LAYER IT IN THE HIT", juce::Rectangle<float> (c.x - 150.0f, c.y - 10.0f, 300.0f, 20.0f), juce::Justification::centred, false);
    }
}

//==============================================================================
HarbingerEditor::HarbingerEditor (HarbingerProcessor& p)
    : Editor (p, { "Harbinger", kAbout, drawMark }), typed (p), stage (p), sound (p, Dsp::kMaxSeconds), set (p)
{
    setStage (stage);

    // six dials on the ring, 60 degrees apart
    static const struct { int param; const char* label; } dials[6] = {
        { pCharacter, "Character" }, { pSeconds, "Length" }, { pIntensity, "Intensity" }, { pWeight, "Weight" }, { pTail, "Tail" }, { pSpread, "Spread" } };
    for (int i = 0; i < 6; ++i) node (dials[i].param, dials[i].label, 60.0f * (float) i);

    armButton = button ("ARM INPUT", [this] { typed.sendCommand (cmdArm); });
    armButton->setTooltip ("Arm, then play something on the track: it is recorded and layered into the hit. Click again to cancel.");
    playButton = button ("AUDITION", [this] { typed.sendCommand (cmdPlay); });
    playButton->setTooltip ("Play the whole rise and hit on the track (again to stop).");

    chip.readyText = "DRAG THE HIT";
    chip.busyText = "COMPOSING...";
    chip.files = [this] { return set.files(); };
    chip.busy = [this] { return set.busy(); };
    chip.onDragged = [this] (const std::vector<juce::File>& f) { set.keep (f); };
    chip.setTooltip ("Drag the rendered rise and hit (stereo, binaural, 5.1 or 7.1, see File format) into your DAW or game project. Right-click to save a copy.");
    setDragSet (chip);

    stage.onFile = [this] (const juce::File& f)
    {
        juce::String err;
        if (sound.load (f, err)) { msg = "Layered: " + f.getFileNameWithoutExtension(); typed.sendCommand (cmdPlay); }
        else msg = err;
        msgTicks = 30;
    };

    setting (pLenMode, "Length unit");
    setting (pBars, "Bars");
    setting (pBright, "Brightness");
    setting (pGap, "Pre-hit gap");
    setting (pOwn, "Own sound");
    setting (pFormat, "File format");
    setting (pFollow, "Start with host");
    setting (pOutput, "Output");
    setting (pCeiling, "Ceiling");
    outputSettings();
    settingButton ("NEW SEED", [this] { typed.reroll(); })->setTooltip ("A different Harbinger: new noise, tones, ticks and tail. Lock Randomness keeps one.");
    settingButton ("LOAD FILE", [this] { sound.browse ([this] (const juce::String& e) { if (e.isNotEmpty()) { msg = e; msgTicks = 30; } }); });
    settingButton ("FORGET SOUND", [this] { sound.forget(); });
}

void HarbingerEditor::tick()
{
    if (stage.haveView)
    {
        const auto& v = stage.view;
        const bool changed = sound.poll (v.memVersion);
        if (lastCaptures >= 0 && v.captures != lastCaptures) sound.captured();
        lastCaptures = v.captures;
        set.poll (changed, v.mode, v.bpm);
        armButton->setToggleState (v.armed || v.recording, juce::dontSendNotification);
        armButton->setButtonText (v.recording ? "RECORDING" : (v.armed ? "ARMED..." : "ARM INPUT"));
        playButton->setToggleState (v.playing, juce::dontSendNotification);
        playButton->busy = v.prep < 0.999f;
        playButton->repaint();
    }
    if (msgTicks > 0) --msgTicks;
}

void HarbingerEditor::status (juce::String& s)
{
    if (msgTicks > 0 && msg.isNotEmpty()) { s = msg; return; }
    const auto& v = stage.view;
    if (v.recording) { s = "Recording..."; return; }
    if (v.armed) { s = "Armed: play something on the track"; return; }
    const int n = set.channels();
    const juce::String layout = n == 8 ? "7.1" : (n == 6 ? "5.1" : (n == 2 ? "stereo / binaural" : "..."));
    s = juce::String (set.busy() ? "composing the file..." : "file ready: " + layout) + "   .   " + (sound.hasSound() ? "own sound: " + sound.soundName() : juce::String ("no own sound (optional)"));
}
