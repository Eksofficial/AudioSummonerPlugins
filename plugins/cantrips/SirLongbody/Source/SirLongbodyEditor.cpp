#include "SirLongbodyEditor.h"

using namespace slb;
using sk::cantrip::rgb;

namespace
{
    void hallPalette()
    {
        auto& P = sk::cantrip::pal();
        P.panel = juce::Colour (0xff1b140d); P.edge = juce::Colour (0xff5a4527); P.gold = juce::Colour (0xffd9a441);
        P.ink = juce::Colour (0xfff3e7cc); P.dim = juce::Colour (0xffa8977a); P.well = juce::Colour (0xff0f0b07);
        P.btn = juce::Colour (0xff9b4a22); P.btnInk = juce::Colour (0xfffff3dc);
    }
}

// Both channels into memory in one go (left in slot 0, right in slot 1). One
// call, because a load only reaches the engine on its next audio block.
void slb::setStereoSound (SirLongbodyProcessor& proc, const std::vector<float>& L, const std::vector<float>& R, double rate, float peak)
{
    std::vector<float> audio, meta { (float) rate, 2.0f };
    const bool has = ! L.empty();
    for (const auto* ch : { &L, &R })
    {
        audio.insert (audio.end(), ch->begin(), ch->end());
        meta.insert (meta.end(), { (float) ch->size(), has ? peak : 0.0f, has ? 1.0f : 0.0f });
    }
    proc.loadMemory (std::move (audio), std::move (meta));
}

juce::AudioProcessorEditor* SirLongbodyTraits::createEditor (sk::SkProcessorBase& p)
{
    hallPalette();
    return sk::cantrip::makeEditor<SirLongbodyEditor> (static_cast<SirLongbodyProcessor&> (p));
}

//==============================================================================
LongbodyScene::LongbodyScene (SirLongbodyProcessor& p) : Scene (p), typed (p)
{
    setRepaintsOnMouseActivity (false);
}

void LongbodyScene::update (float dt)
{
    typed.copyView (view);
    msgT -= dt;
}

void LongbodyScene::render (sk::cantrip::Pix& px)
{
    slb::art::State s;
    s.stretch = param (pStretch);
    s.smear = param (pSmear) / 100.0f;
    s.wag = param (pWag) / 100.0f;
    s.attacks = param (pAttacks) / 100.0f;
    s.hasSound = view.hasSound;
    s.playing = view.playing;
    s.waiting = view.waiting;
    s.armed = view.armed;
    s.recording = view.recording;
    s.ready = view.ready;
    s.progress = view.progress;
    s.recProgress = view.recProgress;
    s.level = view.level;
    s.seconds = view.seconds;
    s.outSeconds = view.outSeconds;
    s.dragging = dragging;
    s.hoverForge = hoverForge;
    s.hoverRod = hoverRod;
    s.time = time;
    s.peaks = peaks.empty() ? nullptr : peaks.data();
    s.nPeaks = (int) peaks.size();
    slb::art::draw (px, s);

    if (msgT > 0.0f)   // a short message over the status scroll
    {
        const int w = msg.length() * 6 - 1;
        px.rect (14, 110, slb::art::W - 28, 11, 0xffe0cf9f);
        px.text (msg, (slb::art::W - w) / 2, 112, rgb (0x7a1f2a), 0u);
    }
}

void LongbodyScene::setStretch (float s) { typed.setParamFromUi (pStretch, juce::jlimit (0.25f, 8.0f, s)); }

void LongbodyScene::sceneMove (juce::Point<float> p)
{
    hoverRod = slb::art::rodBox (param (pStretch)).has (p.x, p.y);
    hoverForge = ! hoverRod && slb::art::forgeBox().has (p.x, p.y);
}

void LongbodyScene::sceneDown (juce::Point<float> p, const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) return;
    const float st = param (pStretch);
    if (slb::art::forgeBox().has (p.x, p.y))
    {
        if (view.hasSound) { typed.sendCommand (cmdPlay); if (onListen) onListen(); }
        else say ("NOTHING TO PLAY YET");
        return;
    }
    if (slb::art::rodBox (st).has (p.x, p.y))
    {
        dragging = true;
        grabDx = p.x - (float) slb::art::rodX (st);
        startX = p.x;
        startLog = std::log2 (st);
    }
}

// Drag the brass slider on the rod: one octave of stretch is 26 pixels. It clicks onto 0.25x, 0.5x, 1x, 2x, 4x, 8x
// when close; Shift for fine (no clicking, a fifth of the speed).
void LongbodyScene::sceneDrag (juce::Point<float> p, const juce::MouseEvent& e)
{
    if (! dragging) return;
    float st;
    if (e.mods.isShiftDown())
        st = std::exp2 (startLog + (p.x - startX) / 26.0f * 0.2f);
    else
    {
        st = slb::art::stretchForLen ((p.x - grabDx) - (float) slb::art::rodStart());
        const float nearest = std::exp2 (std::round (std::log2 (st)));
        if (std::abs (st / nearest - 1.0f) < 0.03f) st = nearest;
    }
    setStretch (st);
}

void LongbodyScene::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const float step = e.mods.isShiftDown() ? 1.0f / 60.0f : 1.0f / 12.0f;
    const float dir = (w.deltaY != 0.0f ? w.deltaY : w.deltaX) > 0.0f ? 1.0f : -1.0f;
    setStretch (std::exp2 (std::log2 (param (pStretch)) + dir * step));
}

bool LongbodyScene::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files) if (sk::render::isAudioFile (f)) return true;
    return false;
}

void LongbodyScene::filesDropped (const juce::StringArray& files, int, int)
{
    for (auto& f : files)
        if (sk::render::isAudioFile (f)) { if (onFile) onFile (juce::File (f)); return; }
}

//==============================================================================
void LongbodyChip::paint (juce::Graphics& g)
{
    const auto& P = sk::cantrip::pal();
    const bool have = hasSound && hasSound();
    const bool isBusy = busy && busy();
    const bool ready = have && file && file().existsAsFile();
    g.fillAll (P.well);
    g.setColour (isMouseButtonDown() || (isMouseOver() && ready) ? P.ink : P.gold.withAlpha (ready ? 1.0f : 0.5f));
    g.drawRect (getLocalBounds(), 2);
    // a little scroll
    g.setColour (P.gold.withAlpha (ready ? 1.0f : 0.4f));
    g.fillRect (8, 5, 3, 12); g.fillRect (19, 5, 3, 12);
    g.setColour (P.ink.withAlpha (ready ? 0.9f : 0.35f));
    g.fillRect (11, 7, 8, 8);
    const juce::String t = ! have ? "NO SOUND" : (isBusy && ! ready ? "STRETCHING..." : "DRAG TO DAW");
    sk::cantrip::drawText (g, t, 30, 4, 2, ready ? P.ink : P.dim);
    if (isBusy && ready)
    {
        const float a = (float) (juce::Time::getMillisecondCounter() % 1000) / 1000.0f;
        g.setColour (P.gold.withAlpha (0.4f + 0.4f * std::sin (a * juce::MathConstants<float>::twoPi)));
        g.fillRect (getWidth() - 9, getHeight() / 2 - 2, 4, 4);
    }
}

//==============================================================================
SirLongbodyEditor::SirLongbodyEditor (SirLongbodyProcessor& p)
    : Editor (p, { "Sir Longbody", sk::ui::Emblem::dog,
                   "Stretch any sound without changing its pitch. Press ARM INPUT and play your track: the next sound is recorded (stereo, up to "
                   "30 s; it stops after a silence or when you press it again). Or drop a file on the hall. Sir Longbody the dachshund knight is as long as your sound: "
                   "the tailor mice measure him. Drag the brass slider on the rod to make him longer or shorter, from 0.25x to 8x (Shift: fine, or scroll). Click the forge to listen, then drag the scroll into your DAW. "
                   "Attacks (drum hits, plucks, consonants) keep their own speed, so only what is held between them is stretched. Keep Attacks sets how often the smith strikes. Smear (sparks, steam and fog) turns a "
                   "clean stretch ghostly, Wag (the tail sweeping and helmets falling) wobbles the speed and sways the sound left and right. Turn any of them while it plays and you hear it change.", true }),
      typed (p), scene (p)
{
    setScene (scene);
    bar (pStretch);
    bar (pSmear);
    bar (pWag);
    armButton = &button ("ARM INPUT", [this] { typed.sendCommand (cmdArm); });
    placeUnder (chip);
    setting (pAttacks);
    setting (pVoice);
    setting (pSilence, "Silence Stop");
    setting (pLevel);
    setting (pDry);
    setting (pCeiling);
    outputSettings();
    settingButton ("FORGET", [this] { forget(); });
    settingButton ("LOAD FILE", [this] { browse(); });

    scene.onFile = [this] (const juce::File& f)
    {
        juce::String err;
        if (! loadFile (f, err)) scene.say (err.toUpperCase().substring (0, 36), 3.5f);
    };
    scene.onListen = [this] { quietTicks = 99; };   // he was asked to play: don't wait for the settings to settle
    chip.hasSound = [this] { return scene.view.hasSound; };
    chip.file = [this] { return scene.view.hasSound && ! dirty && ! renderer.busy() ? renderer.latest() : juce::File(); };   // only the current version
    chip.busy = [this] { return renderer.busy() || dirty; };
    chip.onDragged = [this] (const juce::File& f) { const juce::ScopedLock sl (session->lock); session->kept.addIfNotAlreadyThere (f.getFullPathName()); };
    refreshPeaks();
}

SirLongbodyEditor::~SirLongbodyEditor()
{
    renderer.stop();
    const juce::ScopedLock sl (session->lock);
    for (auto& path : session->written)
        if (! session->kept.contains (path)) juce::File (path).deleteFile();
}

juce::String SirLongbodyEditor::soundName() const
{
    const auto n = typed.state->state.getProperty ("soundName", "").toString();
    return n.isNotEmpty() ? n : juce::String ("Recorded");
}

// A stereo file into the two slots, kept exactly as it is (no trimming, so it lines up again in your DAW).
bool SirLongbodyEditor::loadFile (const juce::File& file, juce::String& error)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (file));
    if (reader == nullptr) { error = "Can't read that file"; return false; }
    if (reader->sampleRate < 1000.0 || reader->lengthInSamples < 16) { error = "That file is empty"; return false; }
    const int n = (int) juce::jmin (reader->lengthInSamples, (juce::int64) (Dsp::kMaxSeconds * reader->sampleRate));
    const int chans = (int) juce::jlimit (1u, 2u, reader->numChannels);
    juce::AudioBuffer<float> buf (2, n);
    buf.clear();
    reader->read (&buf, 0, n, 0, true, chans > 1);
    if (chans == 1) buf.copyFrom (1, 0, buf, 0, 0, n);
    std::vector<float> L (buf.getReadPointer (0), buf.getReadPointer (0) + n), R (buf.getReadPointer (1), buf.getReadPointer (1) + n);
    const float peak = juce::jmax (buf.getMagnitude (0, 0, n), buf.getMagnitude (1, 0, n));
    if (peak < 1.0e-5f) { error = "That file is silent"; return false; }
    setStereoSound (typed, L, R, reader->sampleRate, peak);
    typed.state->state.setProperty ("soundName", file.getFileNameWithoutExtension(), nullptr);
    if (reader->lengthInSamples > n) scene.say ("CUT TO THE FIRST 30 S", 3.0f);
    dirty = true;
    return true;
}

void SirLongbodyEditor::forget()
{
    setStereoSound (typed, {}, {}, typed.engineSampleRate() > 1000.0 ? typed.engineSampleRate() : 48000.0, 0.0f);
    typed.state->state.setProperty ("soundName", "", nullptr);
    dirty = true;
}

void SirLongbodyEditor::browse()
{
    chooser = std::make_unique<juce::FileChooser> ("Choose a sound", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3;*.m4a");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [this] (const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (f == juce::File()) return;
            juce::String err;
            if (! loadFile (f, err)) scene.say (err.toUpperCase().substring (0, 36), 3.5f);
        });
}

void SirLongbodyEditor::refreshPeaks()
{
    std::vector<float> a, m;
    typed.readMemory (a, m);
    scene.peaks.clear();
    if (m.size() < 5 || m[2] < 1.0f) return;
    const int len = juce::jmin ((int) m[2], (int) a.size());
    const int lenR = m.size() >= 8 ? juce::jmin ((int) m[5], (int) a.size() - len) : 0;
    const int bins = 216;
    scene.peaks.assign ((size_t) bins, 0.0f);
    float pk = 1.0e-6f;
    for (int b = 0; b < bins; ++b)
    {
        const int s0 = (int) ((juce::int64) b * len / bins), s1 = juce::jmax (s0 + 1, (int) ((juce::int64) (b + 1) * len / bins));
        float v = 0.0f;
        for (int i = s0; i < s1 && i < len; ++i)
        {
            v = juce::jmax (v, std::abs (a[(size_t) i]));
            if (i < lenR) v = juce::jmax (v, std::abs (a[(size_t) (len + i)]));
        }
        scene.peaks[(size_t) b] = v;
        pk = juce::jmax (pk, v);
    }
    for (auto& v : scene.peaks) v = std::sqrt (v / pk);
}

void SirLongbodyEditor::tick()
{
    const auto& v = scene.view;
    if (armButton != nullptr)
        armButton->setButtonText (v.recording ? "RECORDING" : (v.armed ? "ARMED..." : "ARM INPUT"));

    if (lastCaptures >= 0 && v.captures != lastCaptures) typed.state->state.setProperty ("soundName", "Recorded", nullptr);
    lastCaptures = v.captures;
    if (v.memVersion != lastMem) { lastMem = v.memVersion; refreshPeaks(); dirty = true; }

    // re-render a moment after the last change (at once when he was asked to play)
    juce::uint64 h = 1469598103934665603ull;
    auto mixIn = [&h] (const void* data, size_t n) { auto* b = static_cast<const unsigned char*> (data); for (size_t i = 0; i < n; ++i) { h ^= b[i]; h *= 1099511628211ull; } };
    for (int i = 0; i < kNumParams; ++i) if (i != pDry && i != pSilence) { const float p = typed.getParam (i); mixIn (&p, sizeof p); }   // (Track and Stop After Silence do not change the file)
    const unsigned int sd = typed.currentSeed();
    {   // the settings the head should play: the host's (Summoner Link may move the engine's own values)
        std::vector<float> hp ((size_t) kNumParams);
        for (int i = 0; i < kNumParams; ++i) hp[(size_t) i] = typed.getParam (i);
        if (v.token != 0) RenderBank::get().want (v.token, sd, renderParamsHash (hp.data()));
    }
    mixIn (&sd, sizeof sd);
    mixIn (&lastMem, sizeof lastMem);
    if (h != lastHash) { lastHash = h; dirty = true; quietTicks = 0; }
    else if (quietTicks < 1000) ++quietTicks;
    // while he plays, follow the knobs closely (the engine slides into each new render); otherwise wait for them to settle
    if (dirty && quietTicks >= (v.playing ? 1 : 3) && ! v.recording)
    {
        dirty = false;
        quietTicks = 0;
        if (v.hasSound) requestRender();
    }
    if ((++tickCount % 20) == 0) RenderBank::get().collect();   // old renders nobody is playing any more
    chip.repaint();
}

void SirLongbodyEditor::requestRender()
{
    const unsigned int token = scene.view.token;
    std::vector<float> params ((size_t) kNumParams);
    for (int i = 0; i < kNumParams; ++i) params[(size_t) i] = typed.getParam (i);
    std::vector<float> a, m;
    typed.readMemory (a, m);
    // the engine finds the render by (sound, settings, seed): make sure the memory we read is the sound it calls 'token'
    Dsp::View check;
    if (! typed.copyView (check) || check.token != token || token == 0) { dirty = true; return; }
    const unsigned int sd = typed.currentSeed();
    const double rate = typed.engineSampleRate() > 1000.0 ? typed.engineSampleRate() : 48000.0;
    const float st = params[(size_t) pStretch];
    const juce::String ratio = juce::String (st, 2) + "x";
    const auto folder = sk::render::renderFolder ("Sir Longbody");
    const auto name = juce::File::createLegalFileName ("Sir Longbody - " + soundName() + " - " + ratio + " - "
                                                       + juce::Time::getCurrentTime().formatted ("%H%M%S") + "-" + juce::String (++renderCount));
    auto sess = session;
    renderer.request ([params, a, m, sd, rate, token, folder, name, sess] (juce::File& out, const std::atomic<bool>& cancel)
    {
        const auto r = renderMemory (a, m, params, sd, token, rate, cancel);   // also what the head plays
        if (r == nullptr) return false;
        std::vector<float> fl, fr;
        finishRender (*r, params.data(), fl, fr);   // Level and Ceiling, as the head plays it
        out = folder.getChildFile (name + ".wav");
        if (! sk::render::writeWav (out, fl, fr, r->rate)) return false;
        const juce::ScopedLock sl (sess->lock);
        sess->written.add (out.getFullPathName());
        while (sess->written.size() > 4)
        {
            const auto old = sess->written[0];
            if (! sess->kept.contains (old)) juce::File (old).deleteFile();
            sess->written.remove (0);
        }
        return true;
    });
}

void SirLongbodyEditor::footer (juce::String& left, juce::String& right)
{
    const auto& v = scene.view;
    const float st = typed.getParam (pStretch);
    if (v.hasSound)
        left = soundName() + "  " + juce::String (v.seconds, 1) + " s > " + juce::String (v.seconds * st, 1) + " s";
    else
        left = "No sound yet";
    right = "x" + juce::String (st, 2) + "  " + juce::String (typed.getParam (pSmear), 0) + "% smear";
}
