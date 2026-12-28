#include "MasqueradeEditor.h"
#include <algorithm>
#include <cmath>
#include <cstring>

using namespace mum;

namespace
{
    using PBase = sk::SkProcessorBase;

    void masqueradePalette()
    {
        // Grimoire only (kit plugins have no Classic): terracotta on dark plum-brown, a sea green for the second colour
        skc::grimoireAccent() = { juce::Colour (0xffe08c62), juce::Colour (0xfff5b896), juce::Colour (0xff6fb3a8), juce::Colour (0xff241c1e) };
    }

    juce::Colour voicedColour()   { return skc::brass; }                    // voiced speech
    juce::Colour unvoicedColour() { return juce::Colour (0xff6fb3a8); }     // S, T, breath
    juce::Colour goodColour()     { return juce::Colour (0xff7fc77a); }
    juce::Colour noteColour()     { return juce::Colour (0xffe6c24a); }
    juce::Colour fixColour()      { return juce::Colour (0xffd2573f); }

    juce::Font captionFont() { return (grimoire::on() ? grimoire::display (13.0f) : skc::title (10.5f)).withExtraKerningFactor (0.16f); }

    void diamond (juce::Graphics& g, float cx, float cy, float r, juce::Colour c)
    {
        juce::Path d;
        d.addQuadrilateral (cx, cy - r, cx + r, cy, cx, cy + r, cx - r, cy);
        g.setColour (c.withAlpha (0.25f));
        g.fillEllipse (cx - r * 1.7f, cy - r * 1.7f, r * 3.4f, r * 3.4f);
        g.setColour (c);
        g.fillPath (d);
    }

    juce::String signedNum (float v, int dec)
    {
        const float k = std::pow (10.0f, (float) dec);
        const float r = std::round (v * k) / k;
        return (r > 0.0f ? "+" : "") + juce::String (r == 0.0f ? 0.0f : r, dec);
    }

    juce::uint64 mixHash (juce::uint64 h, const void* data, size_t n)
    {
        auto* b = static_cast<const unsigned char*> (data);
        for (size_t i = 0; i < n; ++i) { h ^= b[i]; h *= 1099511628211ull; }
        return h;
    }

    bool writeMono (const juce::File& f, const std::vector<float>& x, double sr)
    {
        f.getParentDirectory().createDirectory();
        f.deleteFile();
        std::unique_ptr<juce::OutputStream> os (f.createOutputStream().release());
        if (os == nullptr) return false;
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), sr, 1, 24, {}, 0));
        if (w == nullptr) return false;
        os.release();   // the writer owns the stream now
        const float* chans[1] = { x.data() };
        return w->writeFromFloatArrays (chans, 1, (int) x.size());
    }

    // where a frame's pitch sits in the strip: semitones from the reference, +-9 st over the strip's half height
    float contourY (float f0, float ref, float mid, float half)
    {
        const float st = 12.0f * std::log2 (std::max (1.0f, f0) / std::max (20.0f, ref));
        return mid - juce::jlimit (-1.0f, 1.0f, st / 9.0f) * half;
    }
}

const char* MasqueradeMap::about()
{
    return "Masquerade turns one voice actor into many characters, for BACKGROUND and MINOR characters: barks, crowds, guards, villagers, "
           "merchants, goblins, ogres. It is not made for hero close-ups: a shifted voice keeps a trace of processing (a little phasiness on "
           "long vowels), believable within about 4 semitones and 15 % formant, and plainly processed beyond that (wanted for monsters).";
}

juce::AudioProcessorEditor* MasqueradeTraits::createEditor (sk::SkProcessorBase& p)
{
    masqueradePalette();
    skc::useSoftSkin();   // the soft skin (SkUI.h)
    return sk::ui::makeEditor<MasqueradeEditor> (static_cast<MasqueradeProcessor&> (p));
}

//==============================================================================
void MasqueradeCharacterList::mouseDown (const juce::MouseEvent& e)
{
    const int cols = 2, rows = (kNumCharacters + cols - 1) / cols;
    const int cx = juce::jlimit (0, cols - 1, e.x * cols / juce::jmax (1, getWidth()));
    const int cy = juce::jlimit (0, rows - 1, e.y * rows / juce::jmax (1, getHeight()));
    const int i = cy * cols + cx;
    if (i >= kNumCharacters) return;
    FixTarget fx[kCharacterFixCount];
    const int nf = characterFix (i, fx);
    for (int k = 0; k < nf; ++k) proc2.setParamFromUi (fx[k].param, fx[k].value);
    repaint();
}

//==============================================================================
void MasqueradeRenderButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    const auto b = getLocalBounds().toFloat().reduced (0.5f);
    const bool busy = progress >= 0.0f;
    if (busy)
    {
        g.setColour (skc::bg.withAlpha (0.6f));
        g.fillRoundedRectangle (b, 2.0f);
        g.setColour (skc::brass.withAlpha (0.45f));
        g.fillRoundedRectangle (b.withWidth (std::max (4.0f, b.getWidth() * juce::jlimit (0.0f, 1.0f, progress))), 2.0f);
    }
    else if (down) { g.setColour (skc::alert); g.fillRoundedRectangle (b, 2.0f); }
    else if (over) { g.setColour (skc::brass.withAlpha (0.18f)); g.fillRoundedRectangle (b, 2.0f); }
    g.setColour (skc::brass);
    g.drawRoundedRectangle (b, 2.0f, 1.0f);
    g.setColour (down && ! busy ? skc::bg : skc::text);
    g.setFont (grimoire::on() ? grimoire::display (12.5f) : skc::sans (11.0f, true));
    g.drawFittedText (busy ? "RENDERING " + juce::String (juce::roundToInt (progress * 100.0f)) + " %" : getButtonText(), b.toNearestInt(),
                      juce::Justification::centred, 1, 0.8f);
}

void MasqueradeDice::paintButton (juce::Graphics& g, bool over, bool down)
{
    const auto b = getLocalBounds().toFloat().reduced (1.5f);
    if (over || down) { g.setColour (skc::brass.withAlpha (down ? 0.3f : 0.15f)); g.fillRoundedRectangle (b, 3.0f); }
    g.setColour (skc::brass);
    g.drawRoundedRectangle (b, 3.0f, 1.2f);
    const float cx = b.getCentreX(), cy = b.getCentreY(), d = b.getWidth() * 0.22f, r = 1.7f;
    for (auto p : { juce::Point<float> (-d, -d), juce::Point<float> (d, -d), juce::Point<float> (0, 0), juce::Point<float> (-d, d), juce::Point<float> (d, d) })
        g.fillEllipse (cx + p.x - r, cy + p.y - r, 2.0f * r, 2.0f * r);
}

void MasqueradeGear::paintButton (juce::Graphics& g, bool over, bool down)
{
    const auto c = getLocalBounds().toFloat().getCentre();
    g.setColour (down ? skc::text : (over ? skc::text.withAlpha (0.9f) : skc::brass));
    for (int i = 0; i < 8; ++i)
    {
        const float a = (float) i / 8.0f * juce::MathConstants<float>::twoPi;
        g.drawLine (c.x + 6.0f * std::sin (a), c.y - 6.0f * std::cos (a), c.x + 9.0f * std::sin (a), c.y - 9.0f * std::cos (a), 2.4f);
    }
    g.drawEllipse (c.x - 6.0f, c.y - 6.0f, 12.0f, 12.0f, 1.6f);
    g.drawEllipse (c.x - 2.5f, c.y - 2.5f, 5.0f, 5.0f, 1.2f);
}

//==============================================================================
struct MasqueradeMap::Session
{
    juce::CriticalSection lock;
    juce::StringArray written, kept;
    std::vector<juce::File> files;
    std::vector<TakeInfo> infos;
    std::shared_ptr<const LineReport> report;
    std::atomic<juce::uint32> reportSerial { 0 }, takesSerial { 0 };
    std::atomic<int> done { 0 }, total { 0 };
    juce::String error;
};

MasqueradeMap::MasqueradeMap (MasqueradeProcessor& p) : MapBase (p), typed (p), session (std::make_shared<Session>())
{
    for (int i = 0; i < 6; ++i)
    {
        auto b = std::make_unique<sk::ui::TextButton> ("FIX");
        b->onClick = [this, i] { applyFix (i); };
        b->setVisible (false);
        addChildComponent (*b);
        fixButtons.push_back (std::move (b));
    }

    armBtn.setTooltip ("Arm, then say or play the line on the track: it is recorded as your line (up to 8 seconds) and the takes follow. Click again to cancel.");
    armBtn.onClick = [this] { armInput(); };
    addAndMakeVisible (armBtn);

    dropBtn.setTooltip ("Drop an audio file here or anywhere on the plate (or click to choose one): it becomes your line. Any length up to 8 seconds is kept.");
    dropBtn.onFile = [this] (const juce::File& f) { loadLine (f); };
    dropBtn.onClick = [this] { browse(); };
    addAndMakeVisible (dropBtn);

    dice.setTooltip ("Roll a new Seed: a fresh set of takes. The same Seed always gives the same takes.");
    dice.onClick = [this] { rollSeed(); };
    addAndMakeVisible (dice);

    renderBtn.setTooltip ("Make the takes now. They also follow every change by themselves, a moment after you stop moving a control (in Takes mode).");
    renderBtn.onClick = [this] { if (hasLine()) { requestRender (true); } else { status = "Drop or record a line first"; statusAt = time; } };
    addAndMakeVisible (renderBtn);

    lastParams.fill (-1.0e9f);
}

MasqueradeMap::~MasqueradeMap()
{
    renderer.stop();
    analyser.stop();
    const juce::ScopedLock sl (session->lock);
    for (auto& path : session->written)
        if (! session->kept.contains (path)) juce::File (path).deleteFile();
}

void MasqueradeMap::resized()
{
    MapBase::resized();
    armBtn.setBounds (662, 54, 92, 24);
    dropBtn.setBounds (758, 54, 92, 24);
    dice.setBounds (826, 100, 24, 24);
    renderBtn.setBounds (662, 130, 188, 28);
}

bool MasqueradeMap::isInterestedInFileDrag (const juce::StringArray& files_)
{
    for (auto& f : files_) if (sk::render::isAudioFile (f)) return true;
    return false;
}

void MasqueradeMap::filesDropped (const juce::StringArray& files_, int, int)
{
    dropHover = false;
    for (auto& f : files_) if (sk::render::isAudioFile (f)) { loadLine (juce::File (f)); return; }
    repaint();
}

//==============================================================================
void MasqueradeMap::loadLine (const juce::File& f)
{
    juce::String err;
    lineGen.fetch_add (1);
    if (! sk::render::loadFileToSlot (typed, f, 0, Dsp::kSourceSeconds, err))
    {
        status = err.isNotEmpty() ? err : juce::String ("Could not read that file");
        statusAt = time;
        repaint();
        return;
    }
    typed.state->state.setProperty ("lineName", f.getFileNameWithoutExtension(), nullptr);
    lineName = f.getFileNameWithoutExtension();
    pendingPlay = true;
    refreshLine();
    repaint();
}

void MasqueradeMap::browse()
{
    chooser = std::make_unique<juce::FileChooser> ("Choose a voice line", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3;*.m4a");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [this] (const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (f != juce::File()) loadLine (f);
        });
}

void MasqueradeMap::forgetLine()
{
    lineGen.fetch_add (1);
    const double rate = typed.engineSampleRate() > 1000.0 ? typed.engineSampleRate() : 48000.0;
    std::vector<float> meta { (float) rate, (float) Dsp::SLOTS };
    for (int s = 0; s < Dsp::SLOTS; ++s) { meta.push_back (0.0f); meta.push_back (0.0f); meta.push_back (0.0f); }
    typed.loadMemory ({}, std::move (meta));
    typed.state->state.setProperty ("lineName", "", nullptr);
    lineName = {};
    {
        const juce::ScopedLock sl (session->lock);
        session->files.clear(); session->infos.clear(); session->report.reset();
    }
    infos.clear(); files.clear(); report.reset(); rendered = false; dirty = false; selected = -1;
    lineSeconds = 0.0; lineStamp = 0;
    typed.sendCommand (cmdStop);
    repaint();
}

void MasqueradeMap::clearTakes()
{
    lineGen.fetch_add (1);
    std::vector<float> a, m;
    typed.readMemory (a, m);
    const double rate = typed.engineSampleRate() > 1000.0 ? typed.engineSampleRate() : 48000.0;
    std::vector<float> na, nm { m.size() >= 1 && m[0] > 1000.0f ? m[0] : (float) rate, (float) Dsp::SLOTS };
    const bool have = m.size() >= 5 && m[2] > 0.0f;
    if (have) { na.assign (a.begin(), a.begin() + (long) juce::jmin ((size_t) m[2], a.size())); nm.push_back (m[2]); nm.push_back (m[3]); nm.push_back (m[4]); }
    else { nm.push_back (0.0f); nm.push_back (0.0f); nm.push_back (0.0f); }
    for (int s = 1; s < Dsp::SLOTS; ++s) { nm.push_back (0.0f); nm.push_back (0.0f); nm.push_back (0.0f); }
    typed.loadMemory (std::move (na), std::move (nm));
    {
        const juce::ScopedLock sl (session->lock);
        session->files.clear(); session->infos.clear();
        session->takesSerial.fetch_add (1);
    }
    typed.sendCommand (cmdStop);
    rendered = false; dirty = false; selected = -1;
}

void MasqueradeMap::rollSeed()
{
    const int v = 1 + juce::Random::getSystemRandom().nextInt (9999);
    proc.setParamFromUi (pSeed, (float) v);
    pendingPlay = true;
}

void MasqueradeMap::renderNow() { if (hasLine()) requestRender (true); }

//==============================================================================
// The line in memory slot 0: its length, a fingerprint (our own writes of the takes never look like a change), and the report
void MasqueradeMap::refreshLine()
{
    std::vector<float> a, m;
    typed.readMemory (a, m);
    const bool has = m.size() >= 5 && m[2] > 64.0f;
    lineSeconds = has && m[0] > 0.0f ? (double) m[2] / (double) m[0] : 0.0;
    if (lineName.isEmpty() && has) lineName = typed.state->state.getProperty ("lineName", "").toString();
    juce::uint64 h = 1469598103934665603ull;
    if (has)
    {
        const int len = (int) m[2];
        h = mixHash (h, &len, sizeof len);
        const int step = juce::jmax (1, len / 256);
        for (int i = 0; i < len && (size_t) i < a.size(); i += step) { const float f = a[(size_t) i]; h = mixHash (h, &f, sizeof f); }
    }
    else h = 0;
    if (h != lineStamp)
    {
        const bool first = lineStamp == 0 && ! initialised;
        initialised = true;
        lineStamp = h;
        if (has)
        {
            requestAnalysis();
            // a saved session that already holds its takes keeps them; anything else makes them now
            if (! (first && view.takesInMemory > 0)) { dirty = true; dirtyAt = time; }
        }
        else
        {
            const juce::ScopedLock sl (session->lock);
            session->report.reset();
            session->reportSerial.fetch_add (1);
        }
    }
}

void MasqueradeMap::requestAnalysis()
{
    std::vector<float> a, m;
    typed.readMemory (a, m);
    if (! (m.size() >= 5 && m[2] > 64.0f)) return;
    const size_t len = juce::jmin ((size_t) m[2], a.size());
    std::vector<float> src (a.begin(), a.begin() + (long) len);
    const double rate = m[0] > 1000.0f ? (double) m[0] : 48000.0;
    auto sess = session;
    analyser.request ([src = std::move (src), rate, sess] (juce::File&, const std::atomic<bool>& cancel)
    {
        auto rep = std::make_shared<LineReport>();
        if (! analyseLine (src.data(), (int) src.size(), rate, *rep) || cancel.load()) return false;
        const juce::ScopedLock sl (sess->lock);
        sess->report = rep;
        sess->reportSerial.fetch_add (1);
        return true;
    });
}

void MasqueradeMap::requestRender (bool playFirst)
{
    std::vector<float> a, m;
    typed.readMemory (a, m);
    if (! (m.size() >= 5 && m[2] > 64.0f)) return;
    const size_t len = juce::jmin ((size_t) m[2], a.size());
    std::vector<float> src (a.begin(), a.begin() + (long) len);
    const float srcPeak = m[3], srcFlag = m[4];
    const double rate = m[0] > 1000.0f ? (double) m[0] : 48000.0;
    std::vector<float> params ((size_t) kNumParams);
    for (int i = 0; i < kNumParams; ++i) params[(size_t) i] = param (i);
    const auto folder = sk::render::renderFolder ("Masquerade");
    const auto base = juce::File::createLegalFileName ("Masquerade - " + juce::String (kCharacterNames[juce::jlimit (0, kNumCharacters - 1, juce::roundToInt (params[(size_t) pCharacter]))])
                                                       + " - " + juce::Time::getCurrentTime().formatted ("%H%M%S") + "-" + juce::String (++renderCount));
    const juce::uint64 gen = lineGen.load();
    auto sess = session;
    auto* procPtr = &typed;
    auto* genPtr = &lineGen;
    if (playFirst) pendingPlay = true;
    dirty = false;
    sess->total.store (juce::jlimit (1, kMaxTakes, juce::roundToInt (params[(size_t) pTakes])));
    sess->done.store (0);
    renderer.request ([params = std::move (params), src = std::move (src), srcPeak, srcFlag, rate, folder, base, sess, procPtr, gen, genPtr]
                      (juce::File& out, const std::atomic<bool>& cancel)
    {
        std::vector<std::vector<float>> in (1, src);
        auto rep = std::make_shared<LineReport>();
        if (! analyseLine (src.data(), (int) src.size(), rate, *rep) || cancel.load()) return false;
        const int nT = juce::jlimit (1, kMaxTakes, juce::roundToInt (params[(size_t) pTakes]));
        std::vector<std::vector<float>> audio ((size_t) nT);
        std::vector<TakeInfo> infos ((size_t) nT);
        sess->total.store (nT);
        for (int i = 0; i < nT; ++i)
        {
            std::vector<std::vector<float>> o;
            if (! renderTake (params.data(), i + 1, in, rate, o, &infos[(size_t) i], rep.get(), &cancel) || cancel.load() || o.empty()) return false;
            audio[(size_t) i] = std::move (o[0]);
            sess->done.store (i + 1);
        }
        std::vector<juce::File> files;
        for (int i = 0; i < nT; ++i)
        {
            files.push_back (folder.getChildFile (base + " - take " + juce::String (i + 1) + " - " + juce::String (infos[(size_t) i].seconds, 1) + "s.wav"));
            if (! writeMono (files.back(), audio[(size_t) i], rate)) return false;
        }
        if (cancel.load() || genPtr->load() != gen) return false;   // the line changed while the takes were being made

        // into the engine's memory: the line (slot 0) and the takes, so they can be auditioned and saved with the session
        {
            std::vector<float> na = src, nm { (float) rate, (float) Dsp::SLOTS };
            nm.push_back ((float) src.size()); nm.push_back (srcPeak); nm.push_back (srcFlag);
            for (int s = 0; s < kMaxTakes; ++s)
            {
                if (s < nT)
                {
                    float pk = 0.0f;
                    for (float v : audio[(size_t) s]) pk = juce::jmax (pk, std::abs (v));
                    nm.push_back ((float) audio[(size_t) s].size()); nm.push_back (pk); nm.push_back (1.0f);
                    na.insert (na.end(), audio[(size_t) s].begin(), audio[(size_t) s].end());
                }
                else { nm.push_back (0.0f); nm.push_back (0.0f); nm.push_back (0.0f); }
            }
            procPtr->loadMemory (std::move (na), std::move (nm));
        }
        out = files.empty() ? juce::File() : files[0];
        const juce::ScopedLock sl (sess->lock);
        for (auto& f : files) sess->written.add (f.getFullPathName());
        sess->files = files;
        sess->infos = infos;
        sess->report = rep;
        sess->reportSerial.fetch_add (1);
        sess->takesSerial.fetch_add (1);
        while (sess->written.size() > kMaxTakes * 3)
        {
            const auto old = sess->written[0];
            if (! sess->kept.contains (old)) juce::File (old).deleteFile();
            sess->written.remove (0);
        }
        return true;
    });
}

void MasqueradeMap::applyFix (int line)
{
    if (line < 0 || line >= verdict.n) return;
    const auto& l = verdict.line[line];
    for (int i = 0; i < l.nFix; ++i)
        proc.setParamFromUi (l.fix[i].param, l.fix[i].value);
}

bool MasqueradeMap::takePlayable (int i) const
{
    return haveView && i >= 0 && i < kMaxTakes && view.takeSeconds[(size_t) i] > 0.01f;
}

//==============================================================================
void MasqueradeMap::tick()
{
    if (typed.copyView (view)) haveView = true;

    float p[kNumParams];
    bool changed = false;
    for (int i = 0; i < kNumParams; ++i)
    {
        p[i] = param (i);
        // Mode, Live Take and the Character label do not change a take
        if (p[i] != lastParams[(size_t) i] && i != pMode && i != pLiveTake && i != pCharacter && lastParams[(size_t) i] > -1.0e8f) changed = true;
        lastParams[(size_t) i] = p[i];
    }

    if (haveView)
    {
        if (view.memVersion != lastMem) { lastMem = view.memVersion; refreshLine(); }
        if (lastCaptures >= 0 && view.captures != lastCaptures)
        {
            lineGen.fetch_add (1);
            lineName = "Recorded from input";
            typed.state->state.setProperty ("lineName", lineName, nullptr);
            pendingPlay = true;
            status = "Line recorded"; statusAt = time;
        }
        lastCaptures = view.captures;
        armBtn.setToggleState (view.armed || view.recording, juce::dontSendNotification);
        const juce::String t = view.recording ? "RECORDING" : (view.armed ? "ARMED..." : "ARM INPUT");
        if (armBtn.getButtonText() != t) armBtn.setButtonText (t);
    }

    // what the render and analysis threads made
    {
        const juce::ScopedLock sl (session->lock);
        if (session->reportSerial.load() != reportSerialSeen) { reportSerialSeen = session->reportSerial.load(); report = session->report; }
        if (session->takesSerial.load() != takesSerialSeen)
        {
            takesSerialSeen = session->takesSerial.load();
            infos = session->infos;
            files = session->files;
            rendered = ! infos.empty();
        }
    }

    // the takes follow the settings: a quiet 0.6 s after the last change, make them again (Takes mode; Live waits)
    if (hasLine())
    {
        if (changed) { dirty = true; dirtyAt = time + 0.6; }
        if (dirty && time >= dirtyAt && p[pMode] < 0.5f) requestRender (false);
    }
    const int done = renderer.doneCount();
    if (done != lastDone)
    {
        lastDone = done;
        if (pendingPlay && ! infos.empty()) { pendingPlay = false; selected = 0; typed.sendCommand (cmdTake0); }
    }
    if (renderer.busy())
        renderBtn.progress = juce::jlimit (0.0f, 0.99f, (float) session->done.load() / (float) juce::jmax (1, session->total.load()));
    else renderBtn.progress = -1.0f;

    verdict = mum::verdict (report.get(), p);
    layoutVerdict();
}

void MasqueradeMap::layoutVerdict()
{
    const int rows = verdictRows();
    const float top = verdictTop() + 3.0f;
    for (int i = 0; i < (int) fixButtons.size(); ++i)
    {
        const bool lastRow = verdict.n > rows && i == rows - 1;
        const bool on = i < rows && i < verdict.n && verdict.line[i].nFix > 0 && ! lastRow;
        auto& b = *fixButtons[(size_t) i];
        if (b.isVisible() != on) b.setVisible (on);
        if (on)
        {
            b.setButtonText (verdict.line[i].fixLabel);
            b.setBounds (534, (int) (top + (float) i * kVerdictRow + 2.0f), 114, (int) kVerdictRow - 4);
        }
    }
}

int MasqueradeMap::cardRows() const { return juce::roundToInt (param (pTakes)) > 8 ? 2 : 1; }
float MasqueradeMap::verdictTop() const { return 152.0f; }   // (2.0.0: always under the Live Take row, which stood on the verdict when there was one row of takes)
int MasqueradeMap::verdictRows() const { return juce::jmax (1, (int) ((207.0f - (verdictTop() + 3.0f)) / kVerdictRow)); }

juce::Rectangle<float> MasqueradeMap::cardRect (int i) const
{
    const int rows = cardRows();
    const float w = (410.0f - 7.0f * 3.0f) / 8.0f, h = rows == 1 ? 36.0f : 30.0f;
    return { 238.0f + (float) (i % 8) * (w + 3.0f), 82.0f + (float) (i / 8) * (h + 3.0f), w, h };
}

int MasqueradeMap::cardAt (juce::Point<float> p) const
{
    const int n = juce::jlimit (1, kMaxTakes, juce::roundToInt (param (pTakes)));
    for (int i = 0; i < n; ++i) if (cardRect (i).contains (p)) return i;
    return -1;
}

//==============================================================================
void MasqueradeMap::mouseMove (const juce::MouseEvent& e)
{
    lastMouse = e.position;
    hoverCard = cardAt (e.position);
    hoverStrip = stripRect().contains (e.position);
    setMouseCursor (hoverCard >= 0 || (hoverStrip && hasLine()) ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void MasqueradeMap::mouseDown (const juce::MouseEvent& e)
{
    const int i = cardAt (e.position);
    if (e.mods.isPopupMenu()) { showCardMenu (i); return; }
    if (i >= 0)
    {
        selected = i;
        dragCard = i;
        if (takePlayable (i)) typed.sendCommand (cmdTake0 + i);
        else { status = "That take is not made yet: wait for the render"; statusAt = time; }
    }
    else if (stripRect().contains (e.position) && hasLine())
    {
        if (haveView && view.playing && view.playSlot == 0) typed.sendCommand (cmdStop);
        else typed.sendCommand (cmdPlaySource);
    }
}

void MasqueradeMap::mouseDrag (const juce::MouseEvent& e)
{
    if (dragCard < 0 || e.mods.isPopupMenu() || e.getDistanceFromDragStart() < 6) return;
    const int i = dragCard;
    dragCard = -1;
    if (i >= (int) files.size() || ! files[(size_t) i].existsAsFile()) { status = "That take has no file yet"; statusAt = time; return; }
    const auto f = files[(size_t) i];
    {
        const juce::ScopedLock sl (session->lock);
        session->kept.addIfNotAlreadyThere (f.getFullPathName());
    }
    juce::DragAndDropContainer::performExternalDragDropOfFiles (juce::StringArray (f.getFullPathName()), false, this);
}

void MasqueradeMap::showCardMenu (int i)
{
    juce::PopupMenu m;
    const bool have = i >= 0 && i < (int) files.size() && files[(size_t) i].existsAsFile();
    if (i >= 0)
    {
        m.addItem (1, "Play take " + juce::String (i + 1), takePlayable (i));
        m.addItem (2, "Save take " + juce::String (i + 1) + " as...", have);
        m.addItem (3, "Use take " + juce::String (i + 1) + " as the Live Take");
    }
    m.addItem (4, "Show the renders folder", ! files.empty());
    m.addItem (5, "Stop");
    juce::Component::SafePointer<MasqueradeMap> sp (this);
    m.setLookAndFeel (&getLookAndFeel());   // the menu takes the window's look (a menu has none of its own)
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [sp, i, have] (int r)
    {
        if (sp == nullptr || r == 0) return;
        switch (r)
        {
            case 1: sp->selected = i; sp->typed.sendCommand (cmdTake0 + i); break;
            case 2:
                if (have)
                {
                    const auto f = sp->files[(size_t) i];
                    sp->chooser = std::make_unique<juce::FileChooser> ("Save the take", juce::File::getSpecialLocation (juce::File::userDesktopDirectory)
                                                                           .getChildFile (f.getFileName()), "*.wav");
                    sp->chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                        [f] (const juce::FileChooser& fc)
                        {
                            const auto dest = fc.getResult();
                            if (dest != juce::File()) f.copyFileTo (dest.withFileExtension ("wav"));
                        });
                }
                break;
            case 3: sp->proc.setParamFromUi (pLiveTake, (float) (i + 1)); break;
            case 4: if (! sp->files.empty()) sp->files[0].getParentDirectory().revealToUser(); break;
            case 5: sp->typed.sendCommand (cmdStop); break;
            default: break;
        }
    });
}

juce::String MasqueradeMap::getTooltip()
{
    const int c = cardAt (lastMouse);
    if (c >= 0)
    {
        float p[kNumParams];
        for (int k = 0; k < kNumParams; ++k) p[k] = param (k);
        const auto s = takeSettings (p, c + 1);
        return "Take " + juce::String (c + 1) + ": pitch " + signedNum (s.pitchSt, 1) + " st, formants " + signedNum (s.formantPct, 1) + " %, rate x" + juce::String (s.rate, 2)
               + ", breath " + juce::String (juce::roundToInt (s.breath)) + ", tone " + signedNum (s.tone, 0)
               + ". Click to hear it, drag it onto a track in your DAW as a WAV, right-click for more.";
    }
    if (stripRect().contains (lastMouse))
        return "THE LINE: your voice line (the waveform, gold where voiced, green where it is S, T or breath), with its pitch as a line. The dashed line is where the pitch ends up. Click to hear the line, again to stop.";
    if (lastMouse.x < 232.0f) return about();
    if (lastMouse.y > verdictTop() && lastMouse.x < 654.0f && lastMouse.x > 232.0f)
        return "The verdict reads your line and the settings and says in plain words what will sound processed. A fix button moves the control into the believable range.";
    return {};
}

//==============================================================================
void MasqueradeMap::paint (juce::Graphics& g)
{
    beginClip (g);
    grid (g, 30.0f, 0.03f);

    g.setColour (skc::brass);
    g.setFont (captionFont());
    g.drawText ("CHARACTER", 14, 6, 156, 18, juce::Justification::centredLeft, false);
    g.setColour (skc::dim);
    g.setFont (grimoire::on() ? grimoire::italic (12.0f) : skc::sans (9.5f));
    g.drawFittedText ("for background and minor characters", { 14, 193, 214, 16 }, juce::Justification::centredLeft, 1, 0.8f);

    paintHeader (g);
    paintStrip (g);
    paintTakes (g);
    paintVerdict (g);
    paintRight (g);

    if (dropHover)
    {
        g.setColour (skc::alert.withAlpha (0.8f));
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (3.0f), 8.0f, 2.0f);
        g.setColour (skc::bg.withAlpha (0.8f));
        g.fillRoundedRectangle (300.0f, 80.0f, 260.0f, 36.0f, 6.0f);
        g.setColour (skc::text);
        g.setFont (skc::sans (11.0f, true));
        g.drawText ("Drop the line: it becomes the voice", 300, 80, 260, 36, juce::Justification::centred, false);
    }
    endClip (g);
}

void MasqueradeMap::paintHeader (juce::Graphics& g)
{
    g.setColour (skc::brass);
    g.setFont (captionFont());
    g.drawText ("THE LINE", 238, 4, 84, 18, juce::Justification::centredLeft, false);

    // the line's name and what was found in it
    juce::String t;
    if (hasLine())
    {
        t = (lineName.isNotEmpty() ? lineName : juce::String ("your line")) + "  " + juce::String (lineSeconds, 1) + " s";
        if (report != nullptr && report->medianF0 > 0.0f) t += "  " + juce::String (juce::roundToInt (report->medianF0)) + " Hz";
    }
    g.setColour (skc::dim);
    g.setFont (skc::sans (9.5f));
    g.drawFittedText (t, { 322, 6, 140, 14 }, juce::Justification::centredLeft, 1, 0.7f);

    // the verdict's headline
    juce::String head = verdict.headline;
    juce::Colour hc = skc::dim;
    const bool live = param (pMode) > 0.5f;
    if (verdict.state < 0 && live) { head = "LIVE INSERT"; hc = unvoicedColour(); }
    else if (verdict.state == 0) hc = head.startsWithIgnoreCase ("A CREATURE") ? noteColour() : goodColour();
    else if (verdict.state == 1) hc = fixColour();
    else if (verdict.state == 2) hc = noteColour();
    g.setColour (hc);
    g.setFont (grimoire::on() ? grimoire::display (15.0f) : skc::title (12.0f));
    g.drawFittedText (head, { 466, 3, 184, 20 }, juce::Justification::centredRight, 1, 0.75f);
}

void MasqueradeMap::paintStrip (juce::Graphics& g)
{
    const auto S = stripRect();
    g.setColour (skc::bg.withAlpha (0.55f));
    g.fillRoundedRectangle (S, 3.0f);
    g.setColour (skc::line.withAlpha (0.6f));
    g.drawRoundedRectangle (S, 3.0f, 1.0f);

    const bool live = param (pMode) > 0.5f;
    const float pitchSt = param (pPitch), inton = param (pIntonation) / 100.0f;
    const float mid = S.getCentreY(), half = S.getHeight() * 0.5f - 3.0f;
    const auto inner = S.reduced (4.0f, 0.0f);

    g.saveState();
    g.reduceClipRegion (S.toNearestInt());

    const bool showLive = live && haveView && (view.live || view.levelDb > -100.0f);
    if (showLive)
    {
        // the track now: its level, its pitch and what the character makes of it
        const int n = Dsp::kHist;
        float ref = 0.0f; int cnt = 0;
        std::array<float, Dsp::kHist> tmp {};
        for (int i = 0; i < n; ++i) if (view.histF0[(size_t) i] > 0.0f) tmp[(size_t) cnt++] = view.histF0[(size_t) i];
        if (cnt > 0) { std::sort (tmp.begin(), tmp.begin() + cnt); ref = tmp[(size_t) (cnt / 2)]; }
        if (ref <= 0.0f) ref = 130.0f;
        const float bw = inner.getWidth() / (float) n;
        for (int i = 0; i < n; ++i)
        {
            const float lv = juce::jlimit (0.0f, 1.0f, (view.histLevel[(size_t) i] + 60.0f) / 55.0f);
            const auto c = view.histCls[(size_t) i] == fcUnvoiced ? unvoicedColour() : voicedColour();
            g.setColour (c.withAlpha (0.18f + 0.3f * lv));
            const float h = lv * half;
            g.fillRect (inner.getX() + (float) i * bw, mid - h, std::max (1.0f, bw - 0.3f), 2.0f * h);
        }
        juce::Path pin, pout;
        bool a = false, b = false;
        for (int i = 0; i < n; ++i)
        {
            const float x = inner.getX() + ((float) i + 0.5f) * bw;
            const float f = view.histF0[(size_t) i];
            if (f > 0.0f)
            {
                const float y = contourY (f, ref, mid, half);
                if (a) pin.lineTo (x, y); else { pin.startNewSubPath (x, y); a = true; }
                const float y2 = contourY (f * std::pow (2.0f, view.histPitch[(size_t) i] / 12.0f), ref, mid, half);
                if (b) pout.lineTo (x, y2); else { pout.startNewSubPath (x, y2); b = true; }
            }
            else { a = b = false; }
        }
        g.setColour (skc::text.withAlpha (0.85f));
        g.strokePath (pin, juce::PathStrokeType (1.2f));
        g.setColour (unvoicedColour());
        g.strokePath (pout, juce::PathStrokeType (1.4f));
        g.setColour (skc::dim);
        g.setFont (skc::sans (8.5f));
        g.drawText (view.neutral ? "live: passed through unchanged" : "live: white = the track, green = the character", S.toNearestInt().reduced (6, 2), juce::Justification::bottomLeft, false);
    }
    else if (report != nullptr && report->ok)
    {
        const auto& R = *report;
        const float ref = R.medianF0 > 0.0f ? R.medianF0 : 130.0f;
        const float bw = inner.getWidth() / (float) kWaveBins;
        for (int b = 0; b < kWaveBins; ++b)
        {
            const double t = (b + 0.5) / (double) kWaveBins * R.seconds;
            const int fr = juce::jlimit (0, juce::jmax (0, R.nFrames - 1), (int) (t / std::max (1.0e-6, R.hopSeconds)));
            const int cls = fr < (int) R.cls.size() ? R.cls[(size_t) fr] : (int) fcQuiet;
            const auto c = cls == fcUnvoiced ? unvoicedColour() : (cls == fcQuiet ? skc::dim : voicedColour());
            const float h = std::max (0.6f, R.wave[(size_t) b] * half);
            g.setColour (c.withAlpha (cls == fcQuiet ? 0.35f : 0.5f));
            g.fillRect (inner.getX() + (float) b * bw, mid - h, std::max (1.0f, bw - 0.25f), 2.0f * h);
        }
        // the median, then the pitch as it is (bright) and as it will be (dashed)
        g.setColour (skc::dim.withAlpha (0.3f));
        g.fillRect (S.getX() + 2.0f, mid, S.getWidth() - 4.0f, 1.0f);
        juce::Path orig, after;
        bool a = false, b2 = false;
        for (int i = 0; i < R.nFrames && i < (int) R.f0.size(); ++i)
        {
            const float x = inner.getX() + (float) ((i + 0.5) * R.hopSeconds / std::max (1.0e-6, R.seconds)) * inner.getWidth();
            const float f = R.f0[(size_t) i];
            if (f > 0.0f)
            {
                const float y = contourY (f, ref, mid, half);
                if (a) orig.lineTo (x, y); else { orig.startNewSubPath (x, y); a = true; }
                const float st = pitchSt + juce::jlimit (-7.0f, 7.0f, 12.0f * (inton - 1.0f) * std::log2 (f / ref));
                const float y2 = contourY (f * std::pow (2.0f, st / 12.0f), ref, mid, half);
                if (b2) after.lineTo (x, y2); else { after.startNewSubPath (x, y2); b2 = true; }
            }
            else { a = b2 = false; }
        }
        g.setColour (skc::text.withAlpha (0.9f));
        g.strokePath (orig, juce::PathStrokeType (1.2f));
        if (pitchSt != 0.0f || inton != 1.0f)
        {
            juce::Path dashed;
            const float dashes[] = { 3.0f, 2.5f };
            juce::PathStrokeType (1.4f).createDashedStroke (dashed, after, dashes, 2);
            g.setColour (unvoicedColour());
            g.fillPath (dashed);
        }
        // the playhead
        if (haveView && view.playing && view.playSlot == 0)
        {
            const float x = inner.getX() + view.playPos * inner.getWidth();
            g.setColour (skc::spark.withAlpha (0.9f));
            g.fillRect (x - 0.5f, S.getY() + 1.0f, 1.0f, S.getHeight() - 2.0f);
        }
    }
    else
    {
        g.setColour (skc::dim);
        g.setFont (grimoire::on() ? grimoire::italic (12.5f) : skc::sans (10.5f));
        const juce::String msg = haveView && view.recording ? juce::String ("Recording the line...")
                               : (haveView && view.armed ? juce::String ("Armed: say the line, or play it on the track")
                                                         : (hasLine() ? juce::String ("Listening to the line...")
                                                                      : juce::String ("Drop a voice line on the plate, or ARM INPUT and say it.")));
        g.drawFittedText (msg, S.toNearestInt().reduced (10, 4), juce::Justification::centred, 2, 0.8f);
    }
    g.restoreState();
}

void MasqueradeMap::paintTakes (juce::Graphics& g)
{
    g.setColour (skc::brass);
    g.setFont (captionFont());
    g.drawText ("THE TAKES", 238, 64, 100, 18, juce::Justification::centredLeft, false);

    float P[kNumParams];
    for (int i = 0; i < kNumParams; ++i) P[i] = param (i);
    const int n = juce::jlimit (1, kMaxTakes, juce::roundToInt (P[pTakes]));
    const bool busy = renderer.busy() || dirty;
    const int liveTake = juce::roundToInt (P[pLiveTake]);

    g.setColour (skc::dim);
    g.setFont (skc::sans (9.0f));
    g.drawFittedText (hasLine() ? juce::String (n) + (n == 1 ? " take" : " takes") + ": click to hear, drag to your DAW" : juce::String ("no line yet"),
                      { 340, 66, 308, 14 }, juce::Justification::centredRight, 1, 0.7f);

    for (int i = 0; i < n; ++i)
    {
        const auto r = cardRect (i);
        const bool have = takePlayable (i);
        const bool sel = selected == i;
        const bool hot = hoverCard == i;
        const bool playing = haveView && view.playing && view.playSlot == i + 1;
        const bool fresh = rendered && have && ! busy;
        g.setColour (sel ? skc::brass.withAlpha (0.2f) : skc::panel.withAlpha (have ? 0.95f : 0.45f));
        g.fillRoundedRectangle (r, 2.5f);
        if (i < (int) infos.size())   // the take's waveform, faint behind the numbers
        {
            const auto& pk = infos[(size_t) i].peaks;
            g.setColour ((playing ? skc::spark : skc::brass).withAlpha (sel ? 0.3f : 0.2f));
            for (size_t b = 0; b < pk.size(); ++b)
            {
                const float h = 0.5f + 2.5f * std::min (1.0f, pk[b] * 1.2f);
                const float x = r.getX() + 2.0f + (r.getWidth() - 4.0f) * (float) b / (float) pk.size();
                g.fillRect (x, r.getBottom() - 4.0f - h, std::max (0.8f, (r.getWidth() - 4.0f) / (float) pk.size() - 0.2f), 2.0f * h);
            }
        }
        g.setColour (playing ? skc::spark : (sel ? skc::brass : (hot ? skc::text.withAlpha (0.8f) : skc::line.withAlpha (have ? 1.0f : 0.5f))));
        g.drawRoundedRectangle (r, 2.5f, playing || sel ? 1.6f : 1.0f);
        if (playing)
        {
            const float x = r.getX() + 2.0f + (r.getWidth() - 4.0f) * view.playPos;
            g.setColour (skc::spark);
            g.fillRect (x - 0.5f, r.getY() + 2.0f, 1.0f, r.getHeight() - 4.0f);
        }

        // the numbers: pitch, formants, rate (a take that is not made yet shows its settings dim)
        const auto s = takeSettings (P, i + 1);
        const bool tall = r.getHeight() > 33.0f;
        const juce::Colour tc = fresh || have ? skc::text : skc::dim;
        g.setColour (tc);
        const auto in = r.reduced (3.0f, 1.0f);
        if (tall)
        {
            g.setFont (skc::sans (9.0f, true));
            g.drawFittedText (signedNum (s.pitchSt, 1) + " st", in.withHeight (12.0f).withTrimmedRight (9.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
            g.setColour (tc.withAlpha (0.85f));
            g.setFont (skc::sans (8.5f));
            g.drawFittedText ("F " + signedNum (s.formantPct, 0) + " %", in.withTrimmedTop (11.0f).withHeight (11.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
            g.drawFittedText ("x" + juce::String (s.rate, 2), in.withTrimmedTop (22.0f).withHeight (11.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
        }
        else
        {
            g.setFont (skc::sans (8.5f, true));
            g.drawFittedText (signedNum (s.pitchSt, 1) + " st", in.withHeight (12.0f).withTrimmedRight (9.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
            g.setColour (tc.withAlpha (0.85f));
            g.setFont (skc::sans (8.0f));
            g.drawFittedText (signedNum (s.formantPct, 0) + "% x" + juce::String (s.rate, 2), in.withTrimmedTop (13.0f).withHeight (12.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.65f);
        }
        g.setColour (skc::dim);
        g.setFont (skc::sans (7.5f));
        g.drawText (juce::String (i + 1), r.withTrimmedLeft (r.getWidth() - 12.0f).withHeight (11.0f).toNearestInt(), juce::Justification::centredRight, false);
        if (liveTake == i + 1) diamond (g, r.getRight() - 6.0f, r.getBottom() - 6.0f, 2.6f, unvoicedColour());
    }
}

void MasqueradeMap::paintVerdict (juce::Graphics& g)
{
    const float top = verdictTop();
    g.setColour (skc::line.withAlpha (0.6f));
    g.fillRect (238.0f, top, 410.0f, 1.0f);

    const bool live = param (pMode) > 0.5f;
    const int rows = verdictRows();
    if (verdict.state < 0)
    {
        g.setColour (skc::dim);
        g.setFont (grimoire::on() ? grimoire::italic (12.0f) : skc::sans (10.0f));
        g.drawFittedText (live ? "The character is applied to the track as it plays (latency about 56 ms). Takes you play sit on top."
                               : "Drop a line (or arm the input and say it): Masquerade reads it and says whether the character will hold up.",
                          { 244, (int) top + 4, 398, (int) (rows * kVerdictRow) }, juce::Justification::centredLeft, 3, 0.8f);
        return;
    }
    if (verdict.n == 0)
    {
        g.setColour (skc::dim);
        g.setFont (grimoire::on() ? grimoire::italic (12.0f) : skc::sans (10.0f));
        g.drawFittedText ("Nothing to fix: at these settings the voice, the formants and the S sounds hold up for a background character.",
                          { 244, (int) top + 4, 398, (int) (2 * kVerdictRow) }, juce::Justification::topLeft, 2, 0.8f);
        return;
    }
    for (int i = 0; i < rows && i < verdict.n; ++i)
    {
        const auto& l = verdict.line[i];
        const float y = top + 3.0f + (float) i * kVerdictRow;
        const bool more = verdict.n > rows && i == rows - 1;
        if (more)
        {
            g.setColour (skc::dim);
            g.setFont (skc::sans (9.5f));
            g.drawText ("and " + juce::String (verdict.n - rows + 1) + " more: fix the first ones", 258, (int) y, 380, (int) kVerdictRow, juce::Justification::centredLeft, false);
            break;
        }
        diamond (g, 247.0f, y + kVerdictRow * 0.5f, 3.2f, l.note ? noteColour() : fixColour());
        g.setColour (skc::text);
        g.setFont (skc::sans (9.0f));
        const int w = l.nFix > 0 ? 268 : 384;
        g.drawFittedText (l.text, { 258, (int) y, w, (int) kVerdictRow }, juce::Justification::centredLeft, 2, 0.8f);
    }
}

void MasqueradeMap::paintRight (juce::Graphics& g)
{
    g.setColour (skc::brass);
    g.setFont (captionFont());
    g.drawText ("MODE", 662, 6, 100, 18, juce::Justification::centredLeft, false);

    // the line under the buttons
    g.setFont (skc::sans (9.5f));
    juce::String t;
    juce::Colour tc = skc::dim;
    if (haveView && view.recording) { t = "recording the line  " + juce::String (juce::roundToInt (view.recProgress * 100.0f)) + " %"; tc = skc::text; }
    else if (haveView && view.armed) { t = "armed: say the line"; tc = skc::text; }
    else if (hasLine()) t = (lineName.isNotEmpty() ? lineName : juce::String ("your line")) + "  " + juce::String (lineSeconds, 1) + " s";
    else t = "no line yet";
    g.setColour (tc);
    g.drawFittedText (t, { 662, 82, 188, 14 }, juce::Justification::centredLeft, 1, 0.7f);

    // takes and seed
    g.setColour (skc::text);
    g.setFont (grimoire::on() ? grimoire::display (13.0f) : skc::sans (10.5f, true));
    g.drawFittedText (juce::String (juce::roundToInt (param (pTakes))) + " TAKES   SEED " + juce::String (juce::roundToInt (param (pSeed))),
                      { 662, 100, 160, 24 }, juce::Justification::centredLeft, 1, 0.7f);

    // the render's state
    const auto box = juce::Rectangle<int> (662, 162, 188, 44);
    g.setFont (skc::sans (9.5f));
    if (time - statusAt < 6.0 && status.isNotEmpty())
    {
        g.setColour (skc::text);
        g.drawFittedText (status, box, juce::Justification::topLeft, 3, 0.8f);
    }
    else if (renderer.busy())
    {
        g.setColour (skc::text);
        g.drawFittedText ("making take " + juce::String (juce::jmin (session->total.load(), session->done.load() + 1)) + " of " + juce::String (session->total.load()),
                          box, juce::Justification::topLeft, 3, 0.8f);
    }
    else if (dirty && hasLine())
    {
        g.setColour (skc::dim);
        g.drawFittedText (param (pMode) > 0.5f ? "Live mode: the takes wait until you press RENDER TAKES" : "the takes follow your change in a moment",
                          box, juce::Justification::topLeft, 3, 0.8f);
    }
    else if (! infos.empty())
    {
        double secs = 0.0;
        for (auto& i : infos) secs = std::max (secs, i.seconds);
        g.setColour (skc::dim);
        g.drawFittedText (juce::String ((int) infos.size()) + (infos.size() == 1 ? " take" : " takes") + " ready, up to " + juce::String (secs, 1) + " s each. Takes are matched to your line's loudness.",
                          box, juce::Justification::topLeft, 3, 0.8f);
    }
    else
    {
        g.setColour (skc::dim);
        g.drawFittedText (hasLine() ? "press RENDER TAKES" : "the takes appear once there is a line", box, juce::Justification::topLeft, 3, 0.8f);
    }
}

//==============================================================================
namespace
{
    float nrm (PBase& p, int idx)
    {
        const auto& in = p.info (idx);
        return juce::jlimit (0.0f, 1.0f, (p.getParam (idx) - in.lo) / (in.hi - in.lo));
    }
    float hsh (int i, float seed) { const float v = std::sin ((float) i * 12.9898f + seed) * 43758.5453f; return v - std::floor (v); }

    // The small pictures at the top of the cards (viewBox 150 x 46). Each follows every parameter on its card
    // (and the live numbers where there are some); deterministic (a fixed hash, no random state).
    void drawArt (int which, juce::Graphics& g, juce::Rectangle<float> box, PBase& p, const Dsp::View* v, const LineReport* rep)
    {
        const float s = box.getHeight() / 46.0f;
        g.addTransform (juce::AffineTransform::scale (s).translated (box.getCentreX() - 75.0f * s, box.getY()));
        g.addTransform (juce::AffineTransform::scale (0.86f, 0.86f, 75.0f, 23.0f));
        const auto gld = skc::brass, dimC = skc::dim, teal = unvoicedColour();
        float P[kNumParams];
        for (int i = 0; i < kNumParams; ++i) P[i] = p.getParam (i);

        switch (which)
        {
            case 0:   // THE VOICE: the vowel envelope (it moves with Formant), the harmonics under it (they move with Pitch)
            {
                const float pitch = P[pPitch], form = P[pFormant];
                float env[kEnvPoints];
                for (int i = 0; i < kEnvPoints; ++i)
                {
                    if (rep != nullptr && rep->ok) env[i] = rep->envDb[(size_t) i];
                    else
                    {
                        const float lf = std::log (envPointHz (i));
                        float e = -22.0f;
                        for (float fc : { 700.0f, 1220.0f, 2600.0f })
                        { const float d = (lf - std::log (fc)) / 0.16f; e = std::max (e, -3.0f * (fc / 700.0f) - 24.0f * d * d * 0.25f - 4.0f * (fc > 2000.0f)); }
                        env[i] = e;
                    }
                }
                auto at = [&] (float idx)
                {
                    const float c = juce::jlimit (0.0f, (float) kEnvPoints - 1.001f, idx);
                    const int i0 = (int) c; const float f = c - (float) i0;
                    return env[i0] * (1.0f - f) + env[i0 + 1] * f;
                };
                auto xOf = [] (float i) { return 8.0f + i / (float) (kEnvPoints - 1) * 134.0f; };
                auto yOf = [] (float db) { return 35.0f - (juce::jlimit (-50.0f, 0.0f, db) + 50.0f) / 50.0f * 25.0f; };
                const float F = 1.0f + form / 100.0f;
                const float shift = std::log (F) / std::log (kEnvHiHz / kEnvLoHz) * (float) (kEnvPoints - 1);
                juce::Path a, b, fill;
                for (int i = 0; i < kEnvPoints; ++i)
                {
                    const float x = xOf ((float) i);
                    if (i == 0) a.startNewSubPath (x, yOf (env[i])); else a.lineTo (x, yOf (env[i]));
                    const float y2 = yOf (at ((float) i - shift));
                    if (i == 0) { b.startNewSubPath (x, y2); fill.startNewSubPath (x, 36.0f); fill.lineTo (x, y2); }
                    else { b.lineTo (x, y2); fill.lineTo (x, y2); }
                }
                fill.lineTo (xOf ((float) kEnvPoints - 1), 36.0f);
                fill.closeSubPath();
                g.setColour (gld.withAlpha (0.18f));
                g.fillPath (fill);
                g.setColour (dimC.withAlpha (0.7f));
                g.strokePath (a, juce::PathStrokeType (0.9f));
                g.setColour (gld);
                g.strokePath (b, juce::PathStrokeType (1.4f));
                // harmonics: the line's (dim) and the character's (bright), on the same log axis
                const float f0 = rep != nullptr && rep->ok && rep->medianF0 > 0.0f ? rep->medianF0 : 120.0f;
                const float f1 = f0 * std::pow (2.0f, pitch / 12.0f);
                for (int k = 1; k < 80; ++k)
                {
                    for (int w = 0; w < 2; ++w)
                    {
                        const float hz = (w == 0 ? f0 : f1) * (float) k;
                        if (hz < kEnvLoHz || hz > kEnvHiHz) continue;
                        const float x = 8.0f + std::log (hz / kEnvLoHz) / std::log (kEnvHiHz / kEnvLoHz) * 134.0f;
                        g.setColour (w == 0 ? dimC.withAlpha (0.6f) : teal);
                        g.fillRect (x - 0.4f, w == 0 ? 37.5f : 40.5f, 0.8f, 3.5f);
                    }
                }
                g.setFont (skc::sans (7.5f, true));
                g.setColour (teal);
                g.drawText (signedNum (pitch, 1) + " st", juce::Rectangle<float> (6.0f, 0.0f, 60.0f, 9.0f), juce::Justification::centredLeft, false);
                g.setColour (gld);
                g.drawText ("formants " + signedNum (form, 0) + " %", juce::Rectangle<float> (62.0f, 0.0f, 72.0f, 9.0f), juce::Justification::centredRight, false);
                break;
            }
            case 1:   // THE PACE: syllables stretched or squeezed (vowels more than consonants), the pitch melody scaled
            {
                const float rate = P[pRate], inton = P[pIntonation] / 100.0f * (P[pTrack] > 0.5f ? 1.0f : 0.15f);
                const float glideAmt = P[pTrack] > 0.5f ? P[pGlide] / 100.0f : 0.0f;
                const float vow[] = { 15.0f, 10.0f, 17.0f, 12.0f, 14.0f }, con[] = { 5.0f, 4.0f, 6.0f, 4.0f };
                const float sv = 1.0f / rate, su = 1.0f + 0.3f * (sv - 1.0f);
                float x0 = 8.0f, x1 = 8.0f;
                const float melody[] = { 0.5f, -0.7f, 0.9f, -0.2f, 0.6f };
                juce::Path mel;
                for (int i = 0; i < 5; ++i)
                {
                    g.setColour (dimC.withAlpha (0.6f));
                    g.drawRect (x0, 17.0f, vow[i], 7.0f, 0.8f);
                    const float w = vow[i] * sv;
                    g.setColour (gld);
                    g.fillRect (x1, 27.0f, std::min (w, 142.0f - x1), 8.0f);
                    const float mv = melody[i] * (1.0f - 0.7f * glideAmt) + (i > 0 ? melody[i - 1] * 0.7f * glideAmt : 0.0f);   // Glide rounds the jumps off
                    const float cy = 10.0f - mv * inton * 4.5f;
                    const float cx = x1 + w * 0.5f;
                    if (i == 0) mel.startNewSubPath (cx, cy); else mel.lineTo (cx, cy);
                    x0 += vow[i]; x1 += w;
                    if (i < 4)
                    {
                        g.setColour (dimC.withAlpha (0.6f)); g.fillRect (x0, 19.0f, con[i], 3.0f);
                        g.setColour (teal);                  g.fillRect (x1, 30.0f, con[i] * su, 3.0f);
                        x0 += con[i]; x1 += con[i] * su;
                    }
                }
                g.setColour (dimC.withAlpha (0.4f));
                g.drawLine (8.0f, 10.0f, 142.0f, 10.0f, 0.6f);
                g.setColour (teal);
                g.strokePath (mel, juce::PathStrokeType (1.3f));
                g.setFont (skc::sans (7.5f, true));
                g.setColour (gld);
                g.drawText ("x" + juce::String (rate, 2), juce::Rectangle<float> (100.0f, 37.0f, 42.0f, 9.0f), juce::Justification::centredRight, false);
                g.setColour (dimC);
                g.drawText ("melody " + juce::String (juce::roundToInt (inton * 100.0f)) + " %", juce::Rectangle<float> (6.0f, 37.0f, 80.0f, 9.0f), juce::Justification::centredLeft, false);
                break;
            }
            case 2:   // THE BREATH: harmonics (Tone tilts them), breath noise between them
            {
                const float b = nrm (p, pBreath), tone = P[pTone] / 100.0f;
                const int nb = 13;
                for (int k = 1; k <= nb; ++k)
                {
                    const float hz = 150.0f * (float) k;
                    float a = 1.0f / std::pow ((float) k, 0.75f);
                    a *= std::pow (10.0f, tone * 4.0f * std::log2 (hz / 1000.0f) / 20.0f);
                    const float sh = juce::jlimit (0.0f, 1.0f, (hz - 300.0f) / 1700.0f);
                    a *= 1.0f - 0.6f * b * sh;
                    const float h = juce::jlimit (1.5f, 31.0f, a * 30.0f);
                    const float x = 10.0f + 10.0f * (float) (k - 1);
                    g.setColour (gld.withAlpha (0.9f));
                    g.fillRect (x, 38.0f - h, 3.0f, h);
                }
                const int dots = (int) (b * 90.0f);
                for (int i = 0; i < dots; ++i)
                {
                    const float x = 8.0f + 134.0f * hsh (i, 2.0f);
                    const float top = 38.0f - 26.0f * (1.0f - 0.55f * (x - 8.0f) / 134.0f) * (0.4f + 0.6f * hsh (i, 5.0f));
                    g.setColour (teal.withAlpha (0.8f));
                    g.fillRect (x, std::max (6.0f, top), 1.4f, 1.4f);
                }
                if (P[pSibilance] != 0.0f || P[pPlosive] != 0.0f)   // S (hiss) and P (burst) marks, as tall as their setting
                {
                    const float sv = P[pSibilance] / 100.0f, pv = P[pPlosive] / 100.0f;
                    g.setColour (teal);
                    for (int i = 0; i < 6; ++i) g.fillRect (112.0f + 3.0f * (float) i, 20.0f - std::max (1.0f, 9.0f * (1.0f + 0.6f * sv)) * (0.5f + 0.5f * hsh (i, 7.0f)), 1.4f, std::max (1.0f, 9.0f * (1.0f + 0.6f * sv)) * (0.5f + 0.5f * hsh (i, 7.0f)));
                    g.setColour (gld);
                    g.fillRect (131.0f, 20.0f - std::max (1.0f, 10.0f * (1.0f + 0.6f * pv)), 4.0f, std::max (1.0f, 10.0f * (1.0f + 0.6f * pv)));
                }
                g.setColour (skc::line);
                g.drawLine (8.0f, 38.5f, 142.0f, 38.5f, 1.0f);
                g.setFont (skc::sans (7.5f, true));
                g.setColour (teal);
                g.drawText ("breath " + juce::String (juce::roundToInt (b * 100.0f)) + " %", juce::Rectangle<float> (6.0f, 39.0f, 70.0f, 8.0f), juce::Justification::centredLeft, false);
                g.setColour (gld);
                g.drawText ("tone " + signedNum (tone * 100.0f, 0), juce::Rectangle<float> (80.0f, 39.0f, 62.0f, 8.0f), juce::Justification::centredRight, false);
                break;
            }
            case 3:   // THE WOBBLE: a pitch line that wanders (Drift), beats that miss their place (Jitter), the S that follows (S Follow)
            {
                const float drift = nrm (p, pDrift), jit = nrm (p, pJitter), sf = nrm (p, pSFollow);
                g.setColour (dimC.withAlpha (0.5f));
                g.drawLine (8.0f, 16.0f, 142.0f, 16.0f, 0.7f);
                juce::Path w;
                for (int i = 0; i <= 134; ++i)
                {
                    const float x = 8.0f + (float) i;
                    const float y = 16.0f - drift * 9.0f * (0.6f * std::sin (x * 0.045f + 1.0f) + 0.3f * std::sin (x * 0.11f + 2.0f) + 0.1f * std::sin (x * 0.26f));
                    if (i == 0) w.startNewSubPath (x, y); else w.lineTo (x, y);
                }
                g.setColour (gld);
                g.strokePath (w, juce::PathStrokeType (1.4f));
                for (int i = 0; i < 9; ++i)
                {
                    const float x = 14.0f + 15.0f * (float) i;
                    g.setColour (dimC.withAlpha (0.55f));
                    g.fillRect (x - 0.5f, 28.0f, 1.0f, 5.0f);
                    const float dx = (hsh (i, 7.0f) - 0.5f) * 2.0f * jit * 6.0f;
                    g.setColour (teal);
                    g.fillRect (x + dx - 0.7f, 33.0f, 1.4f, 7.0f);
                }
                g.setFont (skc::sans (7.5f, true));
                g.setColour (gld);
                g.drawText ("S follows " + juce::String (juce::roundToInt (sf * 100.0f)) + " %", juce::Rectangle<float> (6.0f, 0.0f, 80.0f, 9.0f), juce::Justification::centredLeft, false);
                g.setColour (skc::bg.withAlpha (0.5f));
                g.fillRect (92.0f, 3.0f, 50.0f, 4.0f);
                g.setColour (teal);
                g.fillRect (92.0f, 3.0f, 50.0f * sf, 4.0f);
                break;
            }
            case 4:   // THE CROWD: each take as a dot (pitch across, formants up), the character in the middle
            {
                const int n = juce::jlimit (1, kMaxTakes, juce::roundToInt (P[pTakes]));
                auto pos = [] (const TakeSettings& t) { return juce::Point<float> (75.0f + juce::jlimit (-13.0f, 13.0f, t.pitchSt) * 4.9f, 23.0f - juce::jlimit (-32.0f, 32.0f, t.formantPct) * 0.6f); };
                const auto c = pos (takeSettings (P, 0));
                g.setColour (skc::line);
                g.drawLine (8.0f, 23.0f, 142.0f, 23.0f, 0.6f);
                g.drawLine (75.0f, 4.0f, 75.0f, 42.0f, 0.6f);
                for (int i = 1; i <= n; ++i)
                {
                    const auto q = pos (takeSettings (P, i));
                    g.setColour (gld.withAlpha (0.35f));
                    g.drawLine (c.x, c.y, q.x, q.y, 0.8f);
                    g.setColour (v != nullptr && v->playing && v->playSlot == i ? skc::spark : gld);
                    g.fillEllipse (q.x - 2.3f, q.y - 2.3f, 4.6f, 4.6f);
                }
                g.setColour (teal);
                g.drawEllipse (c.x - 4.0f, c.y - 4.0f, 8.0f, 8.0f, 1.3f);
                g.setFont (skc::sans (7.5f, true));
                g.setColour (dimC);
                g.drawText ("pitch >", juce::Rectangle<float> (100.0f, 36.0f, 42.0f, 9.0f), juce::Justification::centredRight, false);
                g.drawText ("formant ^", juce::Rectangle<float> (6.0f, 0.0f, 50.0f, 9.0f), juce::Justification::centredLeft, false);
                break;
            }
            default:  // THE OUT: the line at its level, Output lifts it, the Ceiling holds it; the limiter hangs from the lid
            {
                const float ce = nrm (p, pCeiling);
                const float outG = std::pow (10.0f, P[pOutput] / 20.0f);
                const float lid = 34.0f * (0.35f + 0.65f * ce);
                for (int i = 0; i < 12; ++i)
                {
                    const float h0 = 18.0f + 7.0f * hsh (i, 9.0f);
                    float h = h0 * outG;
                    const bool clipped = h > lid;
                    h = std::min (h, lid);
                    g.setColour (dimC.withAlpha (0.4f));
                    g.fillRect (10.0f + 9.0f * (float) i, 42.0f - h0, 6.0f, 1.0f);
                    g.setColour (gld);
                    g.fillRect (10.0f + 9.0f * (float) i, 42.0f - h, 6.0f, h);
                    if (clipped) { g.setColour (skc::rust); g.fillRect (10.0f + 9.0f * (float) i, 42.0f - h, 6.0f, 2.0f); }
                }
                const float dashes[] = { 3.0f, 3.0f };
                g.setColour (skc::rust.withAlpha (0.8f));
                g.drawDashedLine (juce::Line<float> (6.0f, 42.0f - lid, 144.0f, 42.0f - lid), dashes, 2, 1.0f);
                if (v != nullptr && v->limitDb > 0.05f)
                {
                    g.setColour (skc::rust);
                    g.fillRect (134.0f, 42.0f - lid, 8.0f, std::min (28.0f, v->limitDb * 4.0f));
                }
                g.setFont (skc::sans (7.5f, true));
                g.setColour (teal);
                g.drawText (P[pMatch] > 0.5f ? "matched" : "not matched", juce::Rectangle<float> (6.0f, 0.0f, 60.0f, 9.0f), juce::Justification::centredLeft, false);
                const int lt = juce::roundToInt (P[pLiveTake]);
                g.setColour (gld);
                g.drawText (P[pMode] > 0.5f ? (lt > 0 ? "live: take " + juce::String (lt) : juce::String ("live: character")) : juce::String ("takes"),
                            juce::Rectangle<float> (64.0f, 0.0f, 72.0f, 9.0f), juce::Justification::centredRight, false);
                break;
            }
        }
    }

    // The gear's pop-up: stop, reset live, clear the takes, forget the line, open a file, and what Masquerade is for.
    class SettingsPanel : public juce::Component
    {
    public:
        SettingsPanel (std::function<void()> stop, std::function<void()> resetLive, std::function<void()> clearTakes,
                       std::function<void()> forget, std::function<void()> open)
        {
            stopBtn.setTooltip ("Stop whatever is playing (a take or the line).");
            stopBtn.onClick = std::move (stop);
            resetBtn.setTooltip ("Restart the live trackers (pitch average, loudness correction). Use it after a jump in the track.");
            resetBtn.onClick = std::move (resetLive);
            clearBtn.setTooltip ("Forget the rendered takes (the line stays). Press RENDER TAKES to make them again.");
            clearBtn.onClick = std::move (clearTakes);
            forgetBtn.setTooltip ("Forget the line and the takes.");
            forgetBtn.onClick = std::move (forget);
            openBtn.setTooltip ("Choose an audio file to be the line.");
            openBtn.onClick = std::move (open);
            int y = 30;
            for (auto* b : { &stopBtn, &resetBtn, &clearBtn, &forgetBtn, &openBtn })
            {
                b->setBounds (14, y, 252, 26);
                addAndMakeVisible (*b);
                y += 32;
            }
            aboutTop = y + 4;
            setSize (280, y + 4 + 112);
        }

        void paint (juce::Graphics& g) override
        {
            g.fillAll (skc::panel);
            g.setColour (skc::brass);
            g.setFont (captionFont());
            g.drawText ("MORE", 14, 8, 252, 16, juce::Justification::centredLeft, false);
            g.setColour (skc::dim);
            g.setFont (grimoire::on() ? grimoire::italic (12.0f) : skc::sans (9.5f));
            g.drawFittedText (MasqueradeMap::about(), { 14, aboutTop, 252, 106 }, juce::Justification::topLeft, 8, 0.8f);
        }

    private:
        int aboutTop = 0;
        sk::ui::TextButton stopBtn { "STOP PLAYBACK" }, resetBtn { "RESET LIVE" }, clearBtn { "CLEAR TAKES" }, forgetBtn { "FORGET LINE" }, openBtn { "OPEN A FILE..." };
    };
}

//==============================================================================
MasqueradeEditor::MasqueradeEditor (MasqueradeProcessor& p)
    : Editor (p, { "Masque", "rade", "one voice, many mouths",
                   "MASQUERADE", "NPC VOICES", { "VARY" }, sk::ui::Emblem::hat, 3, "BOOK IV", 4, 7 }),
      map (p)
{
    setMap (map);

    // ---- the plate: the character list, mode and the gear (the rest is the map's own painting and buttons)
    plate (std::make_unique<MasqueradeCharacterList> (proc), { 14, 24, 214, 168 });
    plate (std::make_unique<sk::ui::ChoiceGrid> (proc, pMode, 2), { 662, 24, 188, 24 });
    plate (std::make_unique<sk::ui::Row> (proc, pLiveTake, "Live Take"), { 244, 128, 250, 24 });   // with Mode: which take Live mode plays
    {
        auto gb = std::make_unique<MasqueradeGear>();
        gb->setTooltip ("Stop, reset the live trackers, clear the takes, forget the line, open a file, and what Masquerade is for.");
        gb->onClick = [this] { openSettings(); };
        gear = plate (std::move (gb), { 830, 5, 22, 22 });
    }

    auto art = [this] (int which)
    {
        return std::function<void (juce::Graphics&, juce::Rectangle<float>)> ([this, which] (juce::Graphics& g, juce::Rectangle<float> box)
                                                                               { drawArt (which, g, box, proc, map.hasView() ? &map.currentView() : nullptr, map.currentReport()); });
    };

    // ---- the row of six cards
    wideCard (0, "THE VOICE", "pitch and throat", art (0));
    dial (0, pPitch, "Pitch", 46);
    row (0, pFormant);

    wideCard (0, "THE PACE", "speed and melody", art (1));
    dial (0, pRate, "Rate", 46);
    row (0, pIntonation);
    row (0, pGlide, "Glide");
    toggle (0, pTrack, "Track");

    wideCard (0, "THE BREATH", "air and colour", art (2));
    dial (0, pBreath, "Breath", 46);
    row (0, pTone);
    row (0, pSibilance, "Sibilance");
    row (0, pPlosive, "Plosives");

    wideCard (0, "THE WOBBLE", "what is never exact", art (3));
    dial (0, pJitter, "Jitter", 46);
    row (0, pDrift, "Drift");
    row (0, pSFollow);
    row (0, pSteady, "Steady");

    wideCard (0, "THE CROWD", "many from one", art (4));
    dial (0, pVariation, "Variation", 46);
    row (0, pSeed);
    row (0, pTakes);

    wideCard (0, "THE MOOD", "how it feels");   // no picture: five rows from the top
    row (0, pEmotion, "Intensity");
    row (0, pEmPanic, "Panic");
    row (0, pEmInjured, "Injured");
    row (0, pEmTired, "Tired");
    row (0, pEmHostile, "Hostile");

    wideCard (0, "THE OUT", "level and ceiling", art (5));
    dial (0, pOutput, "Output", 46);
    row (0, pCeiling);
    toggle (0, pMatch, "Match");

    enableLightMode();   // the light mode key (SkLight.h)
    finish();
}

void MasqueradeEditor::openSettings()
{
    if (gear != nullptr)
        juce::CallOutBox::launchAsynchronously (std::make_unique<SettingsPanel> ([this] { map.stop(); }, [this] { map.resetLive(); },
                                                                                [this] { map.clearTakes(); }, [this] { map.forgetLine(); },
                                                                                [this] { map.browse(); }),
                                                getLocalArea (gear, gear->getLocalBounds()), this);
}

void MasqueradeEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    const double sr = proc.getSampleRate();
    const double ms = sr > 0.0 ? 1000.0 * proc.getLatencySamples() / sr : 0.0;
    labels.add ("LATENCY");   values.add (juce::String (juce::roundToInt ((float) ms)) + " ms");
    labels.add ("MODE");      values.add (fmt (pMode));
    labels.add ("TAKES");     values.add (map.hasLine() ? juce::String (map.takesReady()) + " ready" : juce::String ("-"));
    rightLabel = "CHARACTER";
    rightValue = fmt (pCharacter);
}
