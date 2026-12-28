#include "GlacierEditor.h"
#include <cmath>

using namespace glacier;

namespace
{
    const juce::Colour kIce (0xff9fd3e6), kWarm (0xffe8b46a), kPale (0xffe9f1f4), kNight (0xff0a0e12);

    void palette()
    {
        // accent, text, dim, ground: ice under a dark sky (the colours of Hailstone, whose place this takes)
        skc::grimoireAccent() = { juce::Colour (0xff86c6de), juce::Colour (0xffe9f1f4), juce::Colour (0xff93a7b0), juce::Colour (0xff0a0e12) };
    }
    bool isAudio (const juce::StringArray& f) { for (auto& x : f) if (sk::render::isAudioFile (x)) return true; return false; }
}

juce::AudioProcessorEditor* GlacierTraits::createEditor (sk::SkProcessorBase& p)
{
    palette();
    skc::useSoftSkin();
    return sk::ui::makeEditor<GlacierEditor> (static_cast<GlacierProcessor&> (p));
}

//==============================================================================
bool GlacierSounds::load (int slot, const juce::File& f, juce::String& error)
{
    if (! sk::render::loadFileToSlot (proc, f, slot, Dsp::kSoundSeconds, error)) return false;
    proc.state->state.setProperty (slot == 0 ? "iceName" : "soundName", f.getFileNameWithoutExtension(), nullptr);
    refresh(); return true;
}
void GlacierSounds::refresh()
{
    std::vector<float> a, m; sk::render::detail::readLatest (proc, a, m, 0);
    size_t off = 0;
    for (int s = 0; s < 2; ++s)
    {
        const size_t len = (size_t) (2 + s * 3) < m.size() ? (size_t) juce::jmax (0.0f, m[(size_t) (2 + s * 3)]) : 0;
        if (off + len <= a.size()) audio[s].assign (a.begin() + (long) off, a.begin() + (long) (off + len)); else audio[s].clear();
        off += len;
    }
    ++version;
    const juce::ScopedLock sl (held->lock);
    held->ice = std::make_shared<const std::vector<float>> (audio[0]);
    held->sound = std::make_shared<const std::vector<float>> (audio[1]);
}
juce::String GlacierSounds::name (int slot) const
{
    if (! has (slot)) return {};
    const auto n = proc.state->state.getProperty (slot == 0 ? "iceName" : "soundName", "").toString();
    return n.isNotEmpty() ? n : juce::String (slot == 0 ? "Your ice" : "Your sound");
}

//==============================================================================
GlacierMap::GlacierMap (GlacierProcessor& p, GlacierSounds& s) : MapBase (p), typed (p), sounds (s)
{
    enableExpand();
    setMouseCursor (juce::MouseCursor::CrosshairCursor);
    rebuild();
}

void GlacierMap::set (int param, float v)
{
    const auto& i = typed.info (param); v = juce::jlimit (i.lo, i.hi, v);
    if (std::abs (typed.getParam (param) - v) > 1.0e-6f) typed.setParamFromUi (param, v);
}

void GlacierMap::rebuild()
{
    shownKind = kind(); shownVersion = sounds.version;
    std::vector<float> built; const std::vector<float>* src = &sounds.audio[0]; double rate = typed.engineSampleRate() > 1000.0 ? typed.engineSampleRate() : 48000.0;
    if (shownKind != iceYours || ! sounds.has (0)) { rate = 24000.0; makeIce (shownKind == iceYours ? (int) iceGlass : shownKind, rate, built); src = &built; }
    sourceSeconds = src->size() / rate;
    peaks.assign (420, 0.0f); float top = 1.0e-6f;
    for (size_t i = 0; i < src->size(); ++i) { auto& q = peaks[juce::jmin (peaks.size() - 1, i * peaks.size() / src->size())]; q = juce::jmax (q, std::abs ((*src)[i])); top = juce::jmax (top, q); }
    for (auto& q : peaks) q = std::sqrt (q / top);      // (quiet tails must be seen: they ring too)
}

void GlacierMap::tick()
{
    if (typed.copyView (view)) haveView = true;
    if (msgTicks > 0) --msgTicks;
    if (haveView)
    {
        // a sound was armed or restored: read it, and an armed ice becomes the Ice
        if (view.memVersion != lastMem) { lastMem = view.memVersion; sounds.refresh(); }
        if (view.captures != lastCaptures) { if (lastCaptures >= 0 && sounds.has (0) && view.captures > lastCaptures && typed.state->state.getProperty ("armed", 0).equals (1)) { typed.state->state.setProperty ("iceName", "Captured", nullptr); set (pIce, (float) iceYours); } lastCaptures = view.captures; }
    }
    if (kind() != shownKind || sounds.version != shownVersion) rebuild();
    repaint();
}

juce::Rectangle<float> GlacierMap::keyRect (int i) const
{
    const float w = 86.0f; return { (float) getWidth() - 44.0f - (w + 6.0f) * (float) (3 - i), 7.0f, w, 21.0f };
}

void GlacierMap::paint (juce::Graphics& g)
{
    beginClip (g);
    const auto r = slab();
    const float start = typed.getParam (pStart) * 0.01f, len = juce::jmin (typed.getParam (pLength) * 0.01f, 1.0f - start), melt = typed.getParam (pMelt) * 0.01f;
    const bool rev = typed.getParam (pReverse) > 0.5f, frozen = typed.getParam (pFreeze) > 0.5f;
    const float x0 = r.getX() + start * r.getWidth(), x1 = x0 + len * r.getWidth(), mid = r.getCentreY();

    // the block of ice
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff17222c), 0, r.getY(), kNight, 0, r.getBottom(), false)); g.fillRoundedRectangle (r, 6.0f);
    g.setGradientFill (juce::ColourGradient (kIce.withAlpha (0.20f), x0, r.getY(), kIce.withAlpha (0.05f), x1, r.getBottom(), false)); g.fillRect (x0, r.getY(), x1 - x0, r.getHeight());
    for (size_t i = 0; i < peaks.size(); ++i)
    {
        const float u = (float) i / (float) peaks.size(), x = r.getX() + u * r.getWidth(); const bool in = x >= x0 && x <= x1;
        float h = peaks[i] * r.getHeight() * 0.44f;
        if (in && melt > 0.001f) { const float v = len > 0 ? (x - x0) / (x1 - x0) : 0.0f; h *= std::exp (-melt * 3.0f * (rev ? 1.0f - v : v)); }
        h = juce::jmax (0.5f, h);
        g.setColour (in ? kIce.withAlpha (0.85f) : juce::Colour (0xff93a7b0).withAlpha (0.25f)); g.fillRect (x, mid - h, r.getWidth() / (float) peaks.size() * 0.8f, h * 2.0f);
    }
    g.setColour (kPale.withAlpha (0.55f)); g.fillRect (x0, r.getY(), 1.0f, r.getHeight()); g.fillRect (x1 - 1.0f, r.getY(), 1.0f, r.getHeight());
    {   // which way it is played
        juce::Path a; const float y = r.getBottom() - 10.0f, from = rev ? x1 - 8.0f : x0 + 8.0f, to = rev ? juce::jmax (x0 + 8.0f, x1 - 38.0f) : juce::jmin (x1 - 8.0f, x0 + 38.0f);
        a.addArrow ({ from, y, to, y }, 1.2f, 7.0f, 7.0f); g.setColour (kPale.withAlpha (0.7f)); g.fillPath (a);
    }
    g.setColour (juce::Colour (0xff93a7b0).withAlpha (0.45f)); g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);

    // the frozen moment (on the slab it lies where it lies in the sound)
    const float moment = frozen && haveView ? view.moment : typed.getParam (pMoment) * 0.01f;
    const float mx = x0 + (rev ? 1.0f - moment : moment) * (x1 - x0);
    g.setColour (kWarm.withAlpha (frozen ? 0.95f : 0.35f)); g.fillRect (mx - 1.0f, r.getY(), 2.0f, r.getHeight());
    juce::Path d; d.addQuadrilateral (mx, r.getY() + 2.0f, mx + 6.0f, r.getY() + 9.0f, mx, r.getY() + 16.0f, mx - 6.0f, r.getY() + 9.0f); g.fillPath (d);
    if (frozen) { const float glow = haveView ? juce::jlimit (0.0f, 1.0f, view.freeze) : 0.0f; g.setGradientFill (juce::ColourGradient (kWarm.withAlpha (0.22f * glow), mx, mid, kWarm.withAlpha (0.0f), mx + 60.0f, mid, true)); g.fillRect (r); }

    // the title line and the keys
    const juce::String title = kind() == iceYours ? (sounds.has (0) ? sounds.name (0) : juce::String ("Glass (drop a sound to make your own ice)")) : juce::String (params()[pIce].choices[kind()]);
    g.setColour (kPale); g.setFont (skc::title (15.0f)); g.drawText (title, juce::Rectangle<float> (16.0f, 7.0f, keyRect (0).getX() - 24.0f, 21.0f), juce::Justification::centredLeft, true);
    const bool arm = haveView && (view.armed || view.recording), playing = haveView && view.playing;
    const char* const names[3] = { "Load ice", arm ? (view.recording ? "Listening" : "Armed") : "Arm ice", playing ? "Stop" : "Play" };
    for (int i = 0; i < 3; ++i)
    {
        const auto k = keyRect (i); const bool on = (i == 1 && arm) || (i == 2 && playing), over = k.contains (hover);
        g.setColour (on ? kIce.withAlpha (0.25f) : juce::Colour (0xff10171d)); g.fillRoundedRectangle (k, 3.0f);
        g.setColour (over || on ? kIce : juce::Colour (0xff93a7b0).withAlpha (0.6f)); g.drawRoundedRectangle (k.reduced (0.5f), 3.0f, 1.0f);
        g.setColour (kPale.withAlpha (i == 2 && ! sounds.has (1) ? 0.45f : 1.0f)); g.setFont (skc::sans (12.0f)); g.drawText (names[i], k, juce::Justification::centred, false);
    }
    if (haveView && view.recording) { g.setColour (kWarm); g.fillRect (r.getX(), r.getBottom() - 3.0f, r.getWidth() * view.progress, 3.0f); }

    juce::String foot = msgTicks > 0 ? msg : juce::String();
    if (foot.isEmpty()) foot = juce::String (sourceSeconds * len * typed.getParam (pStretch) * 0.01f > Dsp::kSoundSeconds ? Dsp::kSoundSeconds : sourceSeconds * len * typed.getParam (pStretch) * 0.01f, 2) + " s of ice. Drag across it to cut a piece; drag the amber mark to choose the frozen moment.";
    g.setColour (juce::Colour (0xff93a7b0)); g.setFont (skc::sans (11.5f)); g.drawFittedText (foot, juce::Rectangle<int> (14, getHeight() - 24, getWidth() - 28, 18), juce::Justification::centred, 1, 0.8f);

    if (dropping)
    {
        const auto a = getLocalBounds().toFloat().reduced (6.0f); const auto lf = a.withWidth (a.getWidth() * 0.5f - 3.0f), rt = a.withTrimmedLeft (a.getWidth() * 0.5f + 3.0f);
        for (int i = 0; i < 2; ++i)
        {
            const auto q = i == 0 ? lf : rt; const bool on = q.contains ((float) dropX, q.getCentreY());
            g.setColour (kNight.withAlpha (0.93f)); g.fillRoundedRectangle (q, 6.0f); g.setColour (on ? kIce : juce::Colour (0xff93a7b0)); g.drawRoundedRectangle (q.reduced (1.0f), 6.0f, on ? 2.5f : 1.0f);
            g.setColour (kPale); g.setFont (skc::title (17.0f)); g.drawText (i == 0 ? "MAKE IT THE ICE" : "SEND IT IN", q.withTrimmedBottom (q.getHeight() * 0.42f), juce::Justification::centredBottom, false);
            g.setColour (juce::Colour (0xff93a7b0)); g.setFont (skc::sans (12.5f)); g.drawText (i == 0 ? "your input rings inside it" : "for Play and for exporting variations", q.withTrimmedTop (q.getHeight() * 0.6f), juce::Justification::centredTop, false);
        }
    }
    endClip (g);
}

void GlacierMap::mouseDown (const juce::MouseEvent& e)
{
    const auto p = e.position; grab = gNone; hover = p;
    if (keyRect (0).contains (p)) { openFile (0); return; }
    if (keyRect (1).contains (p)) { typed.state->state.setProperty ("armed", 1, nullptr); typed.sendCommand (Dsp::cmdArmIce); return; }
    if (keyRect (2).contains (p)) { if (sounds.has (1)) typed.sendCommand (haveView && view.playing ? Dsp::cmdStop : Dsp::cmdPlay); else say ("Nothing to play yet: drop a sound on the right half of the ice, or load one on the SOUND page."); return; }
    const auto r = slab(); if (! r.contains (p)) return;
    const float start = typed.getParam (pStart) * 0.01f, len = juce::jmin (typed.getParam (pLength) * 0.01f, 1.0f - start), m = typed.getParam (pMoment) * 0.01f;
    const float mx = r.getX() + (start + (typed.getParam (pReverse) > 0.5f ? 1.0f - m : m) * len) * r.getWidth();
    if (std::abs (p.x - mx) < 8.0f) grab = gMoment; else { grab = gCut; downAt = juce::jlimit (0.0f, 1.0f, (p.x - r.getX()) / r.getWidth()); }
}
void GlacierMap::mouseDrag (const juce::MouseEvent& e)
{
    const auto r = slab(); const float u = juce::jlimit (0.0f, 1.0f, (e.position.x - r.getX()) / r.getWidth());
    if (grab == gCut && e.getDistanceFromDragStart() > 3)
    {
        const float a = juce::jmin (u, downAt), b = juce::jmax (u, downAt);
        set (pStart, juce::jmin (95.0f, a * 100.0f)); set (pLength, juce::jlimit (1.0f, 100.0f, (b - a) * 100.0f));
    }
    else if (grab == gMoment)
    {
        const float start = typed.getParam (pStart) * 0.01f, len = juce::jmax (0.01f, juce::jmin (typed.getParam (pLength) * 0.01f, 1.0f - start));
        const float v = juce::jlimit (0.0f, 1.0f, (u - start) / len); set (pMoment, 100.0f * (typed.getParam (pReverse) > 0.5f ? 1.0f - v : v));
    }
}
juce::String GlacierMap::getTooltip()
{
    if (keyRect (0).contains (hover)) return "Choose a recording to ring inside.";
    if (keyRect (1).contains (hover)) return "Records the next sound on the track as your ice.";
    if (keyRect (2).contains (hover)) return "Sends the loaded sound through the ice.";
    return "The sound your input rings inside. The lit piece is in use.";
}
bool GlacierMap::isInterestedInFileDrag (const juce::StringArray& f) { return isAudio (f); }
bool GlacierMap::take (int slot, const juce::File& f)
{
    juce::String err;
    if (! sounds.load (slot, f, err)) { say (err); return false; }
    if (slot == 0) { typed.state->state.setProperty ("armed", 0, nullptr); set (pIce, (float) iceYours); say (sounds.name (0) + " is the ice now."); }
    else say (sounds.name (1) + " is ready: press Play.");
    return true;
}
void GlacierMap::openFile (int slot)
{
    chooser = std::make_unique<juce::FileChooser> (slot == 0 ? "A sound to ring inside" : "A sound to send in", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3;*.m4a");
    juce::Component::SafePointer<GlacierMap> me (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [me, slot] (const juce::FileChooser& fc) { if (me != nullptr && fc.getResult() != juce::File()) me->take (slot, fc.getResult()); });
}
void GlacierMap::filesDropped (const juce::StringArray& f, int x, int)
{
    dropping = false;
    for (auto& q : f) if (sk::render::isAudioFile (q)) { take (x < getWidth() / 2 ? 0 : 1, juce::File (q)); break; }
    repaint();
}

//==============================================================================
class GlacierEditor::SoundBox : public juce::Component, public juce::FileDragAndDropTarget, public juce::SettableTooltipClient
{
public:
    explicit SoundBox (GlacierEditor& e) : ed (e) { setTooltip ("A sound to send through the ice: drop a file here, or click to choose one."); }
    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (0.5f); g.setColour (juce::Colour (0xff10171d)); g.fillRoundedRectangle (b, 4.0f); g.setColour (drag || isMouseOver() ? kIce : skc::line); g.drawRoundedRectangle (b, 4.0f, drag ? 2.0f : 1.0f);
        const auto w = b.reduced (10.0f, 24.0f); const auto& a = ed.sounds.audio[1];
        if (! a.empty())
        {
            g.setColour (kIce);
            for (int i = 0; i < 100; ++i) { const size_t from = a.size() * (size_t) i / 100, to = a.size() * (size_t) (i + 1) / 100; float pk = 0; for (size_t k = from; k < to; ++k) pk = juce::jmax (pk, std::abs (a[k])); const float h = juce::jmax (0.6f, juce::jmin (1.0f, pk) * w.getHeight() * 0.5f); g.fillRect (w.getX() + w.getWidth() * (float) i / 100.0f, w.getCentreY() - h, juce::jmax (1.0f, w.getWidth() / 140.0f), 2 * h); }
        }
        g.setColour (kPale); g.setFont (skc::sans (12.5f)); g.drawFittedText (a.empty() ? juce::String ("Drop a sound here, or click to choose one") : ed.sounds.name (1), a.empty() ? b.reduced (10.0f).toNearestInt() : b.withHeight (22.0f).reduced (10.0f, 0.0f).toNearestInt(), juce::Justification::centred, 2, 0.8f);
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseUp (const juce::MouseEvent&) override { ed.map.openFile (1); }
    bool isInterestedInFileDrag (const juce::StringArray& f) override { return isAudio (f); }
    void fileDragEnter (const juce::StringArray&, int, int) override { drag = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { drag = false; repaint(); }
    void filesDropped (const juce::StringArray& f, int, int) override { drag = false; for (auto& q : f) if (sk::render::isAudioFile (q)) { ed.map.take (1, juce::File (q)); break; } repaint(); }
private:
    GlacierEditor& ed; bool drag = false;
};

class GlacierEditor::ExportBox : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit ExportBox (GlacierEditor& e) : ed (e) { setMouseCursor (juce::MouseCursor::DraggingHandCursor); setTooltip ("Eight variations of your sound through these settings, each a little different, stereo, 24 bit. Drag one tile, or the key under them for all eight, into the DAW or a folder."); }
    void paint (juce::Graphics& g) override
    {
        const bool has = ed.sounds.has (1);
        const auto files = has ? ed.renders.files() : std::vector<juce::File>(); const bool busy = has && ed.renders.busy();
        for (int i = 0; i <= 8; ++i)
        {
            const auto r = tile (i); const bool ready = i < 8 ? (size_t) i < files.size() : ! files.empty(), over = r.contains (getMouseXYRelative().toFloat());
            g.setColour (juce::Colour (0xff10171d)); g.fillRoundedRectangle (r, 4.0f); g.setColour (ready && over ? kIce : skc::line); g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f); g.setColour (kPale.withAlpha (ready ? 1.0f : 0.5f));
            if (i == 8) { g.setFont (skc::title (14.0f)); g.drawFittedText (! has ? "LOAD OR ARM A SOUND FIRST" : busy && ! ready ? "FREEZING ..." : "DRAG ALL EIGHT", r.toNearestInt(), juce::Justification::centred, 1, 0.8f); continue; }
            g.setFont (skc::title (18.0f)); g.drawText (juce::String (i + 1), r, juce::Justification::centred, false);
        }
    }
    void mouseMove (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (going || e.getDistanceFromDragStart() < 6) return; const auto files = ed.sounds.has (1) ? ed.renders.files() : std::vector<juce::File>(); std::vector<juce::File> pick; const auto p = e.getMouseDownPosition().toFloat();
        for (int i = 0; i < (int) files.size() && i < 8; ++i) if (tile (8).contains (p) || tile (i).contains (p)) pick.push_back (files[(size_t) i]);
        juce::StringArray paths; for (auto& f : pick) if (f.existsAsFile()) paths.add (f.getFullPathName()); if (paths.isEmpty()) return;
        ed.renders.keep (pick); going = true; juce::Component::SafePointer<ExportBox> me (this); juce::DragAndDropContainer::performExternalDragDropOfFiles (paths, false, this, [me] { if (me != nullptr) me->going = false; });
    }
    void mouseUp (const juce::MouseEvent&) override { going = false; }
private:
    juce::Rectangle<float> tile (int i) const { const float gap = 6.0f, w = ((float) getWidth() - 3 * gap) / 4.0f, h = ((float) getHeight() - 40.0f - 2 * gap) / 2.0f; if (i == 8) return { 0.0f, (float) getHeight() - 38.0f, (float) getWidth(), 38.0f }; return { (w + gap) * (float) (i % 4), (h + gap) * (float) (i / 4), w, h }; }
    GlacierEditor& ed; bool going = false;
};

//==============================================================================
GlacierEditor::GlacierEditor (GlacierProcessor& p)
    : Editor (p, { "Glac", "ier", "your sound, inside another",
                   "GLACIER", "THE SOUND IN THE ICE", { "ICE", "SOUND" }, sk::ui::Emblem::comet, 3, "BOOK III", 3, 6 }),
      typed (p), sounds (p), map (p, sounds),
      renders (p, "Glacier", [held = sounds.held, &p] (const sk::rite::ExportSet<GlacierProcessor>::Snapshot& s, const std::atomic<bool>& cancel, sk::rite::ExportSet<GlacierProcessor>::Out& out)
      {
          std::shared_ptr<const std::vector<float>> ice, snd; { const juce::ScopedLock sl (held->lock); ice = held->ice; snd = held->sound; }
          if (snd == nullptr || snd->empty() || ice == nullptr) return false;
          const int base = (int) (p.currentSeed() % 9999u) + 1;
          for (int k = 0; k < 8; ++k) { const int seed = sk::rite::variationSeed (base, k); std::vector<float> L, R; if (! renderVariation (s.params, (unsigned) seed, s.rate, *ice, *snd, L, R, &cancel)) return false; out.L.push_back (std::move (L)); out.R.push_back (std::move (R)); out.labels.push_back (juce::String (k + 1).paddedLeft ('0', 2) + " seed " + juce::String (seed)); }
          return true;
      })
{
    setMap (map); setTightRows();
    sounds.refresh();

    wideCard (0, "THE ICE", "the sound you ring inside");
    dial (0, pStretch, "Stretch"); choices (0, pIce, 2, 21); toggle (0, pReverse, "Reverse");
    wideCard (0, "THE CUT", "which piece of it");
    dial (0, pLength, "Length"); row (0, pStart, "Start"); row (0, pMelt, "Melt"); row (0, pWidth, "Width");
    wideCard (0, "FREEZE", "hold one moment");
    dMoment = dial (0, pMoment, "Moment"); toggle (0, pFreeze, "Freeze"); rDrift = row (0, pDrift, "Drift");
    wideCard (0, "THE SHIFT", "slide every frequency");
    dial (0, pShift, "Shift"); choices (0, pMode, 2, 24); row (0, pRange, "Range"); row (0, pSplit, "Split");
    wideCard (0, "THE CURRENT", "round and round");
    dial (0, pCurrent, "Current"); row (0, pTide, "Tide"); row (0, pTone, "Tone"); row (0, pLowCut, "Low cut");
    wideCard (0, "THE OUTPUT", "dry, ice, level");
    dial (0, pMix, "Mix"); row (0, pDuck, "Duck"); row (0, pDistance, "Distance"); row (0, pOutput, "Output");

    wideCard (1, "SEND IT IN", "a sound of your own", {}, 2);
    { auto b = std::make_unique<SoundBox> (*this); soundBox = custom (1, std::move (b), 130); }
    button (1, "PLAY", [this] { typed.sendCommand (Dsp::cmdPlay); })->setTooltip ("Sends the sound through the ice.");
    button (1, "ARM INPUT", [this] { typed.state->state.setProperty ("armed", 0, nullptr); typed.sendCommand (Dsp::cmdArmSound); })->setTooltip ("Records the next sound on the track as the sound to send in.");
    wideCard (1, "EIGHT VARIATIONS", "no two the same", {}, 3);
    { auto b = std::make_unique<ExportBox> (*this); exportBox = custom (1, std::move (b), 200); }
    wideCard (1, "LISTENING", "and the rest");
    toggle (1, proc.headphonesParam(), "Headphones"); row (1, proc.lfeParam(), "LFE send"); toggle (1, proc.lockParam(), "Lock"); row (1, pCeiling, "Ceiling");
    button (1, "RE-ROLL", [this] { typed.reroll(); })->setTooltip ("Another seed: Freeze wanders differently, and the variations change.");

    enableLightMode();
    finish();
}

void GlacierEditor::tick()
{
    const bool frozen = typed.getParam (pFreeze) > 0.5f;
    if (rDrift != nullptr) rDrift->setAlpha (frozen ? 1.0f : skc::dimmedAlpha (0.4f));
    if (soundBox != nullptr && soundBox->isShowing()) soundBox->repaint();
    // the SOUND page is open when its tiles can be seen
    const bool open = exportBox != nullptr && exportBox->isShowing(); if (! open) { soundPage = false; return; }
    if (! soundPage || sounds.version != lastSounds || typed.currentSeed() != lastSeed) { soundPage = true; lastSounds = sounds.version; lastSeed = typed.currentSeed(); renders.renderNow(); }
    if (sounds.has (1)) renders.poll();
    exportBox->repaint();
}

void GlacierEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    const bool v = map.hasView(); const auto& w = map.current();
    labels.add ("ICE"); values.add (v ? juce::String (w.iceSeconds, 2) + " s" : juce::String ("-"));
    labels.add ("SHIFT"); values.add (v ? juce::String (w.shiftHz, std::abs (w.shiftHz) < 100.0f ? 2 : 0) + " Hz" : juce::String ("-"));
    labels.add ("RING"); values.add (typed.getParam (pFreeze) > 0.5f ? "frozen" : "moving");
    rightLabel = "LIMITER"; rightValue = v ? juce::String (std::abs (w.gr) < 0.05f ? 0.0f : w.gr, 1) + " dB" : juce::String ("0.0 dB");
}
