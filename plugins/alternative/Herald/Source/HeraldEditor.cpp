#include "HeraldEditor.h"
#include <algorithm>
#include <cmath>

using namespace hrl;

namespace
{
    using PBase = sk::SkProcessorBase;

    void heraldPalette()
    {
        // Grimoire only (kit plugins have no Classic): heraldic gold on dark ink, an azure for the second colour
        skc::grimoireAccent() = { juce::Colour (0xffd9ae4f), juce::Colour (0xfff2d589), juce::Colour (0xff6f9fd0), juce::Colour (0xff1e2230) };
    }

    juce::Colour evenColour()    { return juce::Colour (0xff7fc77a); }   // left as it was (within 1 dB)
    juce::Colour cutColour()     { return juce::Colour (0xff6f9fd0); }   // brought down
    juce::Colour boostColour()   { return juce::Colour (0xffe6a24a); }   // brought up
    juce::Colour limitedColour() { return juce::Colour (0xffd2573f); }   // held by Max boost or Max cut

    juce::Colour statusColour (const LineInfo& li)
    {
        if ((li.flags & (lfBoostLimited | lfCutLimited)) != 0) return limitedColour();
        if (li.gainDb <= -1.0f) return cutColour();
        if (li.gainDb >= 1.0f) return boostColour();
        return evenColour();
    }

    juce::Font captionFont() { return (grimoire::on() ? grimoire::display (13.0f) : skc::title (10.5f)).withExtraKerningFactor (0.16f); }

    void diamond (juce::Graphics& g, float cx, float cy, float r, juce::Colour c, bool lit)
    {
        juce::Path d;
        d.addQuadrilateral (cx, cy - r, cx + r, cy, cx, cy + r, cx - r, cy);
        if (lit) { g.setColour (c.withAlpha (0.25f)); g.fillEllipse (cx - r * 1.7f, cy - r * 1.7f, r * 3.4f, r * 3.4f); g.setColour (c); g.fillPath (d); }
        else { g.setColour (skc::dim.withAlpha (0.55f)); g.strokePath (d, juce::PathStrokeType (1.0f)); }
    }

    juce::String signedDb (float v, int dec = 1)
    {
        const float r = std::round (v * std::pow (10.0f, (float) dec)) / std::pow (10.0f, (float) dec);
        if (dec == 0) return (r > 0.0f ? "+" : "") + juce::String (juce::roundToInt (r));
    return (r > 0.0f ? "+" : "") + juce::String (r == 0.0f ? 0.0f : r, dec);
    }

    juce::String specShort (int i)
    {
        static const char* const n[] = { "Game dialogue -24", "Broadcast dialogue -24", "Streaming dialogue -16", "Cinema dialogue -27", "Custom (Target)" };
        return n[juce::jlimit (0, kNumSpecs - 1, i)];
    }

    // the height of a block for a loudness (px), full = the room for the tallest
    float lufsHeight (float lufs, float full) { return 5.0f + (juce::jlimit (-50.0f, -8.0f, lufs) + 50.0f) / 42.0f * (full - 5.0f); }
}

juce::AudioProcessorEditor* HeraldTraits::createEditor (sk::SkProcessorBase& p)
{
    heraldPalette();
    skc::useSoftSkin();   // the soft skin (SkUI.h)
    return sk::ui::makeEditor<HeraldEditor> (static_cast<HeraldProcessor&> (p));
}

//==============================================================================
void HeraldCharacterList::mouseDown (const juce::MouseEvent& e)
{
    const int n = kNumCharacters;
    const int i = juce::jlimit (0, n - 1, e.y * n / juce::jmax (1, getHeight()));
    float p[kNumParams];
    for (int k = 0; k < kNumParams; ++k) p[k] = proc2.getParam (k);
    FixTarget fx[4];
    const int nf = characterFix (i, p, fx);
    for (int k = 0; k < nf; ++k) proc2.setParamFromUi (fx[k].param, fx[k].value);
    repaint();
}

//==============================================================================
HeraldSpecBox::HeraldSpecBox (sk::SkProcessorBase& p) : proc (p)
{
    setTooltip (p.paramHelp (pSpec));
    proc.state->addParameterListener (proc.info (pSpec).id, this);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

HeraldSpecBox::~HeraldSpecBox() { proc.state->removeParameterListener (proc.info (pSpec).id, this); }

void HeraldSpecBox::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (skc::panel);
    g.fillRoundedRectangle (b, 3.0f);
    g.setColour (hover ? skc::brass : skc::border);
    g.drawRoundedRectangle (b, 3.0f, 1.0f);
    const int s = juce::jlimit (0, kNumSpecs - 1, (int) std::lround (proc.getParam (pSpec)));
    g.setColour (s == kSpecCustom ? skc::dim : skc::text);
    g.setFont (skc::sans (10.5f));
    g.drawFittedText (specShort (s), getLocalBounds().withTrimmedLeft (8).withTrimmedRight (20), juce::Justification::centredLeft, 1, 0.7f);
    const float cx = b.getRight() - 11.0f, cy = b.getCentreY();
    juce::Path t;
    t.addTriangle (cx - 4.0f, cy - 2.0f, cx + 4.0f, cy - 2.0f, cx, cy + 3.0f);
    g.setColour (skc::brass);
    g.fillPath (t);
}

void HeraldSpecBox::mouseDown (const juce::MouseEvent&)
{
    juce::PopupMenu m;
    const int cur = juce::jlimit (0, kNumSpecs - 1, (int) std::lround (proc.getParam (pSpec)));
    for (int i = 0; i < kNumSpecs; ++i) m.addItem (i + 1, specShort (i), true, i == cur);
    juce::Component::SafePointer<HeraldSpecBox> sp (this);
    m.setLookAndFeel (&getLookAndFeel());   // the menu takes the window's look (a menu has none of its own)
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [sp] (int r)
    {
        if (sp != nullptr && r > 0) sp->proc.setParamFromUi (pSpec, (float) (r - 1));
    });
}

void HeraldSpecBox::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    const int cur = (int) std::lround (proc.getParam (pSpec));
    const int next = juce::jlimit (0, kNumSpecs - 1, cur + (w.deltaY > 0.0f ? -1 : 1));
    if (std::abs (w.deltaY) > 0.0f && next != cur) proc.setParamFromUi (pSpec, (float) next);
}

//==============================================================================
HeraldMap::HeraldMap (HeraldProcessor& p) : MapBase (p), typed (p)
{
    for (int i = 0; i < 5; ++i)
    {
        auto b = std::make_unique<sk::ui::TextButton> ("FIX");
        b->onClick = [this, i] { applyFix (i); };
        b->setVisible (false);
        addChildComponent (*b);
        fixButtons.push_back (std::move (b));
    }

    matchBtn.setTooltip ("Set the Target from a line: the line playing now (or the last one heard) stays exactly where it is, and every other line follows it. The Spec becomes Custom.");
    matchBtn.onClick = [this]
    {
        if (! haveView) return;
        matchBase = view.matchSerial;
        awaitMatch = true;
        matchAt = time;
        typed.sendCommand (Dsp::cmdMatchLine);
    };
    addAndMakeVisible (matchBtn);

    clearBtn.setTooltip ("Forget every learned (or scanned) line (click twice); the next pass learns them again. The nudges go with it.");
    clearBtn.onClick = [this]
    {
        if (time - clearArmedAt < 3.0) { clearArmedAt = -10.0; clearMap(); }
        else clearArmedAt = time;
    };
    addAndMakeVisible (clearBtn);

    chip.readyText = "DROP A TAKE";
    chip.busyText = "LEVELING...";
    chip.setTooltip ("Drop an audio file on the plate and Herald levels it line by line with these settings (it follows them). Drag the result onto a track in your DAW. Right-click to save a copy.");
    chip.file = [this] { return renderer.latest(); };
    chip.busy = [this] { return renderer.busy() || renderDirty.load(); };
    chip.onFile = [this] (const juce::File& f) { loadTake (f); };
    addAndMakeVisible (chip);
    lastParams.fill (-1.0e9f);
}

HeraldMap::~HeraldMap() { renderer.stop(); }

void HeraldMap::resized()
{
    MapBase::resized();
    matchBtn.setBounds (662, 124, 92, 24);
    clearBtn.setBounds (758, 124, 92, 24);
    chip.setBounds (662, 182, 188, 26);
    // the fix buttons stand at the right of the verdict lines (four at most: the HOW TO USE line is under them)
    for (int i = 0; i < (int) fixButtons.size(); ++i)
        fixButtons[(size_t) i]->setBounds (514, 130 + std::min (i, 3) * 16, 134, 14);
}

bool HeraldMap::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files) if (sk::render::isAudioFile (f)) return true;
    return false;
}

void HeraldMap::filesDropped (const juce::StringArray& files, int, int)
{
    dropHover = false;
    for (auto& f : files) if (sk::render::isAudioFile (f)) { loadTake (juce::File (f)); return; }
    repaint();
}

void HeraldMap::loadTake (const juce::File& f)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (f));
    if (rd == nullptr || rd->lengthInSamples < 2048 || rd->sampleRate < 8000.0)
    {
        takeError = "Could not read that file"; errorAge = 0.0f; repaint();
        return;
    }
    auto t = std::make_shared<Take>();
    t->sr = rd->sampleRate;
    t->name = f.getFileNameWithoutExtension();
    const juce::int64 cap = (juce::int64) (rd->sampleRate * 600.0);   // ten minutes
    const juce::int64 n = std::min<juce::int64> (rd->lengthInSamples, cap);
    t->cut = rd->lengthInSamples > cap;
    t->seconds = (double) n / rd->sampleRate;
    const int nc = std::min<int> (2, (int) rd->numChannels);
    juce::AudioBuffer<float> buf (nc, (int) n);
    rd->read (&buf, 0, (int) n, 0, true, nc > 1);
    t->ch.resize ((size_t) nc);
    for (int c = 0; c < nc; ++c) t->ch[(size_t) c].assign (buf.getReadPointer (c), buf.getReadPointer (c) + n);
    take = t;
    takeLines = std::make_shared<TakeLines>();
    takeLinesSeen = 0;
    takeShown.clear();
    errorAge = 99.0f;
    haveSelection = false;
    renderDirty.store (true);
    dirtyAt = 0.0;   // render at once
    repaint();
}

void HeraldMap::forgetTake()
{
    renderer.request ([] (juce::File&, const std::atomic<bool>&) { return false; });   // drop a render in flight
    take.reset();
    takeLines.reset();
    takeShown.clear();
    haveSelection = false;
    renderDirty.store (false);
    repaint();
}

void HeraldMap::clearMap()  { typed.sendCommand (Dsp::cmdClearMap); haveSelection = false; }
void HeraldMap::clearNudges() { typed.sendCommand (Dsp::cmdClearNudges); }
void HeraldMap::resetAnalysis() { typed.sendCommand (Dsp::cmdResetAnalysis); }

void HeraldMap::requestRender()
{
    auto t = take;
    auto tl = takeLines;
    if (t == nullptr || tl == nullptr) return;
    std::vector<float> params ((size_t) kNumParams);
    for (int i = 0; i < kNumParams; ++i) params[(size_t) i] = param (i);
    const auto folder = sk::render::renderFolder ("Herald");
    renderer.request ([t, tl, params, folder] (juce::File& out, const std::atomic<bool>& cancel)
    {
        std::vector<std::vector<float>> res;
        std::vector<LineInfo> lines;
        if (! hrl::renderTake (params.data(), t->ch, t->sr, lines, res, &cancel) || cancel.load() || res.empty()) return false;
        const auto& L = res[0];
        const auto& R = res.size() > 1 ? res[1] : res[0];
        const auto f = folder.getChildFile (t->name + " leveled.wav");
        if (! sk::render::writeWav (f, L, R, t->sr)) return false;
        sk::render::pruneRenders (folder, 12);
        {
            const std::lock_guard<std::mutex> lk (tl->m);
            tl->lines = std::move (lines);
        }
        tl->serial.fetch_add (1);
        out = f;
        return true;
    });
}

void HeraldMap::applyFix (int line)
{
    if (line < 0 || line >= verdict.n) return;
    const auto& l = verdict.line[line];
    for (int i = 0; i < l.nFix; ++i)
        proc.setParamFromUi (l.fix[i].param, l.fix[i].value);
}

void HeraldMap::tick()
{
    if (typed.copyView (view)) haveView = true;
    errorAge += 1.0f / 30.0f;

    float p[kNumParams];
    bool changed = false;
    for (int i = 0; i < kNumParams; ++i)
    {
        p[i] = param (i);
        // Mode, Scan and Look-ahead do not change a rendered take's lines (Look-ahead is taken out of it)
        if (p[i] != lastParams[(size_t) i] && i != pMode && i != pScan && i != pLatency) changed = true;
        lastParams[(size_t) i] = p[i];
    }
    if (haveView) verdict = keeper.update (view, p, 1.0 / 30.0);
    else verdict = Verdict();

    if (haveView)
    {
        // the scan pass is over (the transport stopped or jumped): turn Scan off
        if (! haveScanSerial) { lastScanSerial = view.scanPassSerial; haveScanSerial = true; }
        else if (view.scanPassSerial != lastScanSerial)
        {
            lastScanSerial = view.scanPassSerial;
            if (p[pScan] > 0.5f && (int) std::lround (p[pMode]) == kModeScanned) proc.setParamFromUi (pScan, 0.0f);
        }
        // the HOW TO USE line's state
        playFor = view.posValid ? playFor + 1.0 / 30.0 : 0.0;
        if (view.staleCount > lastStale) staleAt = time;
        lastStale = view.staleCount;
        // MATCH LINE: the engine latched a line: write the Target that keeps it where it is
        if (awaitMatch)
        {
            if (view.matchSerial != matchBase)
            {
                awaitMatch = false;
                FixTarget fx[2];
                const int n = matchLineFix (view, p, fx);
                for (int i = 0; i < n; ++i) proc.setParamFromUi (fx[i].param, fx[i].value);
                matchMsg = "Target set to " + juce::String (std::round (view.matchTarget * 2.0f) / 2.0f, 1) + " LUFS from that line";
                matchMsgAt = time;
            }
            else if (time - matchAt > 2.0)
            {
                awaitMatch = false;
                matchMsg = "No line to match yet: play some speech";
                matchMsgAt = time;
            }
        }
    }
    matchBtn.setEnabled (haveView);
    if (lastLatParam >= 0.0f && p[pLatency] != lastLatParam) latChangedAt = time;
    lastLatParam = p[pLatency];
    if (scanRow != nullptr)
    {
        const bool show = (int) std::lround (p[pMode]) == kModeScanned;
        if (scanRow->isVisible() != show) scanRow->setVisible (show);
    }
    {
        const bool armed = time - clearArmedAt < 3.0;
        const juce::String t = armed ? "SURE? CLEAR" : "CLEAR MAP";
        if (clearBtn.getButtonText() != t) clearBtn.setButtonText (t);
    }

    // the take's lines come back from the render thread
    if (takeLines != nullptr && takeLines->serial.load() != takeLinesSeen)
    {
        takeLinesSeen = takeLines->serial.load();
        const std::lock_guard<std::mutex> lk (takeLines->m);
        takeShown = takeLines->lines;
    }

    // the rendered take follows the settings: a quiet 0.6 s after the last change, render again
    if (take != nullptr)
    {
        if (changed && ! renderDirty.load()) { renderDirty.store (true); dirtyAt = time + 0.6; }
        else if (changed) dirtyAt = time + 0.6;
        if (renderDirty.load() && time >= dirtyAt) { renderDirty.store (false); requestRender(); }
        chip.readyText = "DRAG LEVELED TAKE";
    }
    else chip.readyText = "DROP A TAKE";

    for (int i = 0; i < (int) fixButtons.size(); ++i)
    {
        const bool on = i < verdict.n && i < 4 && verdict.line[i].nFix > 0;
        if (fixButtons[(size_t) i]->isVisible() != on) fixButtons[(size_t) i]->setVisible (on);
        if (on) fixButtons[(size_t) i]->setButtonText (verdict.line[i].fixLabel);
    }
}

//==============================================================================
// THE LINES: what is drawn, where
void HeraldMap::buildBlocks()
{
    blocks.clear();
    src = Src::none;
    shownLines = 0;
    const float pad = 6.0f;
    const float x0 = strip.getX() + pad, w = strip.getWidth() - 2.0f * pad;

    auto addTimed = [&] (const LineInfo* L, int n, int64_t t0, int64_t t1, double sr)
    {
        const double span = (double) std::max<int64_t> (t1 - t0, (int64_t) sr);
        const float scale = (float) ((double) w / span);
        extent0 = t0; extent1 = t0 + (int64_t) span; extentSr = sr;
        for (int i = 0; i < n; ++i)
        {
            Block b;
            b.li = L[i];
            const float x = x0 + (float) ((double) (L[i].start - t0) * scale);
            b.r = { x, strip.getY(), std::max (2.0f, (float) L[i].length * scale), strip.getHeight() };
            blocks.push_back (b);
        }
    };

    if (take != nullptr && ! takeShown.empty())
    {
        src = Src::take;
        addTimed (takeShown.data(), (int) takeShown.size(), 0, (int64_t) take->ch[0].size(), take->sr);
    }
    else if (haveView && viewUsesMap (view))
    {
        src = Src::map;
        int64_t t0 = view.map[0].start, t1 = view.map[0].start;
        for (int i = 0; i < view.mapCount; ++i)
        {
            t0 = std::min<int64_t> (t0, view.map[i].start);
            t1 = std::max<int64_t> (t1, view.map[i].start + view.map[i].length);
        }
        for (int i = 0; i < view.coverCount; ++i) { t0 = std::min (t0, view.cover[i][0]); t1 = std::max (t1, view.cover[i][1]); }
        addTimed (view.map, view.mapCount, t0, t1, view.mapSampleRate > 0.0 ? view.mapSampleRate : 48000.0);
    }
    else if (haveView && view.recentCount > 0)
    {
        // live lines: newest at the right edge, side by side (a live line has no position)
        src = Src::live;
        const int n = view.recentCount;
        double sec = 0.0;
        const double sr = std::max (8000.0, typed.getSampleRate());
        for (int i = 0; i < n; ++i) sec += (double) view.recent[(view.recentHead - n + i) & (kRecent - 1)].length / sr;
        const float gap = 4.0f;
        // 60 px a second at most; fewer lines fit by shrinking the scale
        const float pxs = (float) std::min (60.0, (double) (w - gap * (float) n) / std::max (0.5, sec));
        float x = x0 + w;
        std::vector<Block> rev;
        for (int i = n - 1; i >= 0; --i)
        {
            Block b;
            b.li = view.recent[(view.recentHead - n + i) & (kRecent - 1)];
            const float bw = std::max (3.0f, (float) ((double) b.li.length / sr) * pxs);
            x -= bw;
            b.r = { x, strip.getY(), bw, strip.getHeight() };
            x -= gap;
            rev.push_back (b);
        }
        for (int i = (int) rev.size() - 1; i >= 0; --i) blocks.push_back (rev[(size_t) i]);
    }
    shownLines = (int) blocks.size();

    // a nudge sent and not yet in the view: the block follows it at once
    for (auto& b : blocks)
    {
        const float d = pendingFor (b.li);
        if (d != 0.0f) { b.li.gainDb += d; b.li.outLufs += d; b.li.nudgeDb += d; }
    }
}

float HeraldMap::pendingFor (const LineInfo& li) const
{
    if (src == Src::map && li.id == pendId && time - pendAt < 1.5 && std::abs (li.nudgeDb - pendNudge) > 0.05f)
        return pendNudge - li.nudgeDb;
    return 0.0f;
}

int HeraldMap::blockAt (juce::Point<float> p) const
{
    if (! strip.contains (p)) return -1;
    int best = -1;
    float bd = 1.0e9f;
    for (int i = 0; i < (int) blocks.size(); ++i)
    {
        const auto& r = blocks[(size_t) i].r;
        const float cx = r.getCentreX(), hw = std::max (r.getWidth(), 6.0f) * 0.5f + 1.0f;
        const float d = std::abs (p.x - cx);
        if (d <= hw && d < bd) { bd = d; best = i; }
    }
    return best;
}

void HeraldMap::postNudge (uint32_t id, float nudge)
{
    nudge = juce::jlimit (-6.0f, 6.0f, std::round (nudge * 10.0f) / 10.0f);
    pendId = id; pendNudge = nudge; pendAt = time;
    typed.postEvent (Dsp::evNudge, (float) id, nudge);
}

void HeraldMap::mouseMove (const juce::MouseEvent& e)
{
    hoverIdx = blockAt (e.position);
    setMouseCursor (hoverIdx >= 0 && src == Src::map ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor);
}

void HeraldMap::mouseDown (const juce::MouseEvent& e)
{
    if (! strip.contains (e.position)) return;
    const int idx = blockAt (e.position);
    if (e.mods.isPopupMenu()) { showMenu (idx); return; }
    haveSelection = idx >= 0;
    if (idx >= 0)
    {
        const auto& li = blocks[(size_t) idx].li;
        selectedId = li.id;
        if (src == Src::map) { dragging = true; dragY0 = e.position.y; dragNudge0 = li.nudgeDb; }
    }
}

void HeraldMap::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging || ! haveSelection) return;
    const float n = juce::jlimit (-6.0f, 6.0f, std::round ((dragNudge0 + (dragY0 - e.position.y) * 0.15f) * 10.0f) / 10.0f);
    if (std::abs (n - pendNudge) > 0.01f || pendId != selectedId) postNudge (selectedId, n);
    else pendAt = time;
}

void HeraldMap::mouseUp (const juce::MouseEvent&) { dragging = false; }

void HeraldMap::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int idx = blockAt (e.position);
    if (idx >= 0 && src == Src::map) { selectedId = blocks[(size_t) idx].li.id; haveSelection = true; postNudge (selectedId, 0.0f); }
}

void HeraldMap::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const int idx = blockAt (e.position);
    if (idx < 0 || src != Src::map || w.deltaY == 0.0f) { MapBase::mouseWheelMove (e, w); return; }
    const auto& li = blocks[(size_t) idx].li;
    float step = std::round (w.deltaY * 30.0f) / 10.0f;   // 0.3 dB for a small wheel step
    if (step == 0.0f) step = w.deltaY > 0.0f ? 0.1f : -0.1f;
    selectedId = li.id; haveSelection = true;
    postNudge (li.id, li.nudgeDb + step);
}

void HeraldMap::showMenu (int idx)
{
    juce::PopupMenu m;
    const bool onMap = src == Src::map && idx >= 0;
    const uint32_t id = idx >= 0 ? blocks[(size_t) idx].li.id : 0;
    const float nudge = idx >= 0 ? blocks[(size_t) idx].li.nudgeDb : 0.0f;
    if (onMap) m.addItem (1, "Delete this line (it is not speech)");
    if (onMap && std::abs (nudge) > 0.05f) m.addItem (2, "Reset this line's nudge");
    if (src == Src::map) m.addItem (3, "Clear all nudges");
    if (haveView && view.mapCount > 0) m.addItem (4, "Clear the map");
    if (take != nullptr) m.addItem (5, "Forget the dropped take");
    if (m.getNumItems() == 0) return;
    juce::Component::SafePointer<HeraldMap> sp (this);
    m.setLookAndFeel (&getLookAndFeel());   // the menu takes the window's look (a menu has none of its own)
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [sp, id] (int r)
    {
        if (sp == nullptr) return;
        switch (r)
        {
            case 1: sp->typed.postEvent (Dsp::evDeleteLine, (float) id); sp->haveSelection = false; break;
            case 2: sp->postNudge (id, 0.0f); break;
            case 3: sp->clearNudges(); break;
            case 4: sp->clearMap(); break;
            case 5: sp->forgetTake(); break;
            default: break;
        }
    });
}

//==============================================================================
void HeraldMap::paint (juce::Graphics& g)
{
    beginClip (g);
    grid (g, 30.0f, 0.03f);

    // CHARACTER and ANCHOR (the list and the box stand on top)
    g.setColour (skc::brass);
    g.setFont (captionFont());
    g.drawText ("CHARACTER", 14, 6, 156, 18, juce::Justification::centredLeft, false);
    g.drawText ("ANCHOR", 14, 140, 156, 18, juce::Justification::centredLeft, false);
    {
        float p[kNumParams];
        for (int i = 0; i < kNumParams; ++i) p[i] = param (i);
        const float tgt = haveView ? view.targetDb : effectiveTarget (p);
        g.setColour (skc::dim);
        g.setFont (skc::sans (9.5f));
        g.drawFittedText ("lines aim at " + juce::String (tgt, 1) + " LUFS", { 14, 186, 156, 18 }, juce::Justification::centredLeft, 1, 0.7f);
    }

    paintLines (g);
    paintVerdict (g);
    paintHowTo (g);
    paintRight (g);

    if (dropHover)
    {
        g.setColour (skc::alert.withAlpha (0.8f));
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (3.0f), 8.0f, 2.0f);
        g.setColour (skc::bg.withAlpha (0.7f));
        g.fillRoundedRectangle (300.0f, 80.0f, 260.0f, 36.0f, 6.0f);
        g.setColour (skc::text);
        g.setFont (skc::sans (11.0f, true));
        g.drawText ("Drop the take: it is leveled line by line", 300, 80, 260, 36, juce::Justification::centred, false);
    }
    endClip (g);
}

void HeraldMap::paintLines (juce::Graphics& g)
{
    buildBlocks();

    // ---- header: the name, then the line under the mouse or selected, else the key
    g.setColour (skc::brass);
    g.setFont (captionFont());
    g.drawText ("THE LINES", 178, 4, 90, 18, juce::Justification::centredLeft, false);

    int shown = -1;
    if (hoverIdx >= 0 && hoverIdx < (int) blocks.size()) shown = hoverIdx;
    else if (haveSelection)
        for (int i = 0; i < (int) blocks.size(); ++i) if (blocks[(size_t) i].li.id == selectedId) shown = i;
    if (shown >= 0)
    {
        const auto& li = blocks[(size_t) shown].li;
        juce::String t = "LINE " + juce::String (shown + 1) + (li.type == ltWhisper ? "  whisper" : "  voice")
                         + "   " + juce::String (li.lufs, 1) + " > " + juce::String (li.outLufs, 1) + " LUFS   " + signedDb (li.gainDb) + " dB";
        if (std::abs (li.nudgeDb) > 0.05f) t += "  (nudge " + signedDb (li.nudgeDb) + ")";
        if ((li.flags & lfBoostLimited) != 0) t += "  Max boost reached";
        if ((li.flags & lfCutLimited) != 0) t += "  Max cut reached";
        g.setColour (skc::text);
        g.setFont (skc::sans (10.0f));
        g.drawFittedText (t, { 268, 5, 380, 16 }, juce::Justification::centredRight, 1, 0.7f);
    }
    else
    {
        struct Key { juce::Colour c; const char* t; };
        const Key keys[] = { { evenColour(), "even" }, { cutColour(), "cut" }, { boostColour(), "boost" }, { limitedColour(), "limited" } };
        g.setFont (skc::sans (9.0f));
        float x = 648.0f;
        {
            const float ww = 44.0f;
            x -= ww;
            g.setColour (skc::dim);
            g.drawText ("whisper", juce::Rectangle<float> (x, 6.0f, ww, 14.0f), juce::Justification::centredLeft, false);
            x -= 9.0f;
            g.setColour (skc::text.withAlpha (0.7f));
            for (int k = 0; k < 4; ++k) g.fillRect (x + 1.0f + (float) k * 2.0f, 9.0f, 1.0f, 8.0f);
            x -= 10.0f;
        }
        for (int i = 3; i >= 0; --i)
        {
            const float ww = (float) juce::String (keys[i].t).length() * 5.6f + 6.0f;
            x -= ww;
            g.setColour (skc::dim);
            g.drawText (keys[i].t, juce::Rectangle<float> (x, 6.0f, ww, 14.0f), juce::Justification::centredLeft, false);
            x -= 8.0f;
            g.setColour (keys[i].c);
            g.fillEllipse (x, 10.5f, 5.5f, 5.5f);
            x -= 8.0f;
        }
        if (haveView && (view.scanning || view.learning))
        {
            // Scanned: recording a pass; Auto: learning (riding live) or playing the learned lines (exact)
            const bool exact = view.learning && view.usingMap;
            g.setColour (exact ? evenColour() : limitedColour().withAlpha (0.6f + 0.4f * std::sin ((float) time * 6.0f)));
            g.fillEllipse (276.0f, 10.0f, 7.0f, 7.0f);
            g.setColour (skc::text);
            g.setFont (skc::sans (9.5f, true));
            g.drawText (view.scanning ? "SCANNING" : (exact ? "EXACT" : "LEARNING"), 287, 6, 70, 14, juce::Justification::centredLeft, false);
        }
        else if (src == Src::take && take != nullptr)
        {
            g.setColour (skc::dim);
            g.setFont (skc::sans (9.5f));
            g.drawFittedText ("the dropped take", { 270, 6, 110, 14 }, juce::Justification::centredLeft, 1, 0.7f);
        }
    }

    // ---- the strip
    const auto S = strip;
    g.setColour (skc::bg.withAlpha (0.55f));
    g.fillRoundedRectangle (S, 3.0f);
    g.setColour (skc::line.withAlpha (0.6f));
    g.drawRoundedRectangle (S, 3.0f, 1.0f);

    if (src == Src::none)
    {
        g.setColour (skc::dim);
        g.setFont (grimoire::on() ? grimoire::italic (12.5f) : skc::sans (10.5f));
        juce::String msg;
        const int md = haveView ? view.mode : (int) std::lround (param (pMode));
        if (md == kModeScanned)
            msg = haveView && view.scanning ? "Scanning: the lines appear as they are heard." : "Scanned: turn SCAN on and play the region once.\nThe lines stay on the map. Or drop a take on the plate.";
        else if (md == kModeAuto)
            msg = "Press play: each line is levelled live and remembered here.\nThe next time it plays, it is exact. Or drop a take on the plate.";
        else
            msg = "Play the dialogue: each line appears here once its first words are heard.\nOr drop an audio file on the plate to level it.";
        g.drawFittedText (msg, S.toNearestInt().reduced (14, 6), juce::Justification::centred, 3, 0.8f);
        return;
    }

    g.saveState();
    g.reduceClipRegion (S.toNearestInt());
    const float top = S.getY() + 13.0f, base = S.getBottom() - 14.0f, full = base - top;
    auto yOf = [&] (float lufs) { return base - lufsHeight (lufs, full); };

    // what is scanned (the map): a strip along the foot
    if (src == Src::map)
    {
        const double span = (double) std::max<int64_t> (extent1 - extent0, 1);
        const float x0 = S.getX() + 6.0f, w = S.getWidth() - 12.0f;
        for (int i = 0; i < view.coverCount; ++i)
        {
            const float xa = x0 + (float) ((double) (view.cover[i][0] - extent0) / span) * w;
            const float xb = x0 + (float) ((double) (view.cover[i][1] - extent0) / span) * w;
            g.setColour (skc::brass.withAlpha (0.35f));
            g.fillRect (xa, S.getBottom() - 3.0f, std::max (2.0f, xb - xa), 2.0f);
        }
    }

    // the target, dashed
    {
        float p[kNumParams];
        for (int i = 0; i < kNumParams; ++i) p[i] = param (i);
        const float tgt = haveView ? view.targetDb : effectiveTarget (p);
        const float ty = yOf (tgt);
        const float dashes[] = { 4.0f, 3.0f };
        juce::Path d;
        d.startNewSubPath (S.getX() + 3.0f, ty);
        d.lineTo (S.getRight() - 3.0f, ty);
        juce::Path dd;
        juce::PathStrokeType (1.0f).createDashedStroke (dd, d, dashes, 2);
        g.setColour (skc::brass.withAlpha (0.8f));
        g.fillPath (dd);
        g.setFont (skc::sans (8.0f));
        g.setColour (skc::brass.withAlpha (0.9f));
        g.drawText ("target", juce::Rectangle<float> (S.getX() + 3.0f, ty - 11.0f, 40.0f, 10.0f), juce::Justification::centredLeft, false);
    }

    // the current line
    int cur = -1;
    if (src == Src::live && haveView && view.inLine && ! blocks.empty()) cur = (int) blocks.size() - 1;
    if (src == Src::map && haveView && view.posValid && view.playPos >= 0)
        for (int i = 0; i < (int) blocks.size(); ++i)
            if (view.playPos >= blocks[(size_t) i].li.start && view.playPos < blocks[(size_t) i].li.start + blocks[(size_t) i].li.length) cur = i;

    for (int i = 0; i < (int) blocks.size(); ++i)
    {
        const auto& b = blocks[(size_t) i];
        const auto& li = b.li;
        if (b.r.getRight() < S.getX() - 2.0f || b.r.getX() > S.getRight() + 2.0f) continue;
        const auto c = statusColour (li);
        const float h = lufsHeight (li.outLufs, full);
        const float hIn = lufsHeight (li.lufs, full);
        const juce::Rectangle<float> r (b.r.getX(), base - h, b.r.getWidth(), h);
        const bool sel = haveSelection && li.id == selectedId;
        const bool isCur = i == cur;

        if (isCur)
        {
            const float pulse = 0.5f + 0.5f * std::sin ((float) time * 5.0f);
            g.setColour (c.withAlpha (0.12f + 0.12f * pulse));
            g.fillRoundedRectangle (r.expanded (3.0f, 3.0f), 3.0f);
        }
        // brighter = louder
        const float bright = juce::jlimit (0.0f, 1.0f, h / full);
        g.setColour (c.withAlpha (0.28f + 0.5f * bright));
        g.fillRect (r);
        g.setColour (c.withAlpha (0.95f));
        g.fillRect (r.getX(), r.getY(), r.getWidth(), 1.5f);
        if (li.type == ltWhisper)   // a whisper wears stripes
        {
            g.setColour (skc::bg.withAlpha (0.45f));
            for (float x = r.getX() + 1.0f; x < r.getRight() - 0.5f; x += 3.0f) g.fillRect (x, r.getY() + 2.0f, 1.0f, r.getHeight() - 2.0f);
        }
        if (sel || isCur)
        {
            g.setColour ((sel ? skc::spark : c).withAlpha (0.95f));
            g.drawRect (r.expanded (sel ? 1.0f : 0.0f), 1.0f);
        }

        // where it was: a tick at the input loudness, joined to the block's top by a thin line
        if (std::abs (hIn - h) > 1.5f)
        {
            const float cx = r.getCentreX();
            g.setColour (skc::text.withAlpha (0.45f));
            g.fillRect (cx - 0.5f, std::min (base - hIn, r.getY()), 1.0f, std::abs (hIn - h));
            g.fillRect (r.getX(), base - hIn, r.getWidth(), 1.0f);
        }
        // a nudge: a small diamond on the foot
        if (std::abs (li.nudgeDb) > 0.05f && r.getWidth() >= 5.0f)
            diamond (g, r.getCentreX(), base - 5.0f, 2.4f, skc::spark, true);

        // the numbers: the loudness out above, the gain under
        const float tw = std::max (r.getWidth(), 6.0f);
        if (tw >= 18.0f)
        {
            g.setFont (skc::sans (8.5f));
            g.setColour (sel || isCur ? skc::text : skc::dim);
            g.drawFittedText (tw >= 32.0f ? juce::String (li.outLufs, 1) : juce::String (juce::roundToInt (li.outLufs)),
                              juce::Rectangle<float> (r.getCentreX() - tw * 0.5f - 3.0f, S.getY() + 1.0f, tw + 6.0f, 11.0f).toNearestInt(), juce::Justification::centred, 1, 0.7f);
            g.setColour (c);
            g.drawFittedText (signedDb (li.gainDb, tw >= 32.0f ? 1 : 0),
                              juce::Rectangle<float> (r.getCentreX() - tw * 0.5f - 3.0f, S.getBottom() - 13.0f, tw + 6.0f, 11.0f).toNearestInt(), juce::Justification::centred, 1, 0.7f);
        }
        if (li.type == ltWhisper && h > 16.0f && r.getWidth() >= 11.0f)
        {
            g.setColour (skc::text.withAlpha (0.9f));
            g.setFont (skc::sans (8.5f, true));
            g.drawText ("w", r.withTrimmedTop (3.0f).withHeight (11.0f).toNearestInt(), juce::Justification::centred, false);
        }
    }

    // the playhead
    if (src == Src::map && haveView && view.posValid && view.playPos >= extent0 && view.playPos <= extent1)
    {
        const double span = (double) std::max<int64_t> (extent1 - extent0, 1);
        const float x = S.getX() + 6.0f + (float) ((double) (view.playPos - extent0) / span) * (S.getWidth() - 12.0f);
        g.setColour (skc::spark.withAlpha (0.9f));
        g.fillRect (x - 0.5f, S.getY() + 1.0f, 1.0f, S.getHeight() - 2.0f);
        juce::Path t;
        t.addTriangle (x - 3.5f, S.getY() + 1.0f, x + 3.5f, S.getY() + 1.0f, x, S.getY() + 6.0f);
        g.fillPath (t);
    }
    else if (src == Src::live && haveView)
    {
        // now: the right edge, bright while a line is open
        const float x = S.getRight() - 2.5f;
        g.setColour (skc::spark.withAlpha (view.inLine ? 0.9f : 0.35f));
        g.fillRect (x - 0.5f, S.getY() + 3.0f, 1.0f, S.getHeight() - 6.0f);
    }
    g.restoreState();
}

// the verdict: a headline and up to five plain lines (the fix buttons are components to the right)
void HeraldMap::paintVerdict (juce::Graphics& g)
{
    const int st = verdict.state;
    const juce::Colour hc = st == vAllEven ? evenColour() : (st == vLinesOff ? skc::rust : (st == vNotes ? juce::Colour (0xffe6a24a) : skc::dim));
    g.setColour (hc);
    g.setFont (grimoire::on() ? grimoire::display (17.0f) : skc::title (13.5f));
    g.drawText (verdict.headline, 178, 104, 300, 22, juce::Justification::centredLeft, false);
    g.setFont (skc::sans (9.5f));
    g.setColour (skc::dim);
    if (st >= 0)
    {
        const int total = linesFound();
        g.drawText (juce::String (total) + (total == 1 ? " line read" : " lines read") + (haveView && viewUsesMap (view) ? (view.mode == kModeAuto ? ", learned" : ", from the map") : ", live"),
                    470, 108, 178, 16, juce::Justification::centredRight, false);
    }
    else
    {
        g.setFont (grimoire::on() ? grimoire::italic (12.0f) : skc::sans (10.0f));
        g.drawText ("it needs three lines", 440, 108, 208, 16, juce::Justification::centredRight, false);
    }
    g.setColour (skc::line.withAlpha (0.6f));
    g.fillRect (178.0f, 127.0f, 470.0f, 1.0f);

    if (st == vAllEven || st == vListening) return;
    for (int i = 0; i < std::min (verdict.n, 4); ++i)
    {
        const auto& l = verdict.line[i];
        const float y = 129.0f + (float) i * 16.0f;
        const juce::Colour ic = l.issue == kQuiet ? boostColour() : (l.issue == kLoud ? cutColour() : (l.issue == kNoiseLift ? limitedColour() : skc::brass));
        diamond (g, 185.0f, y + 8.0f, 3.4f, ic, true);
        g.setColour (skc::text);
        g.setFont (skc::sans (10.5f));
        const int w = l.nFix > 0 ? 316 : 450;
        g.drawFittedText (l.text, { 196, (int) y, w, 16 }, juce::Justification::centredLeft, 1, 0.72f);
    }
}

void HeraldMap::paintRight (juce::Graphics& g)
{
    g.setColour (skc::brass);
    g.setFont (captionFont());
    g.drawText ("MODE", 662, 6, 100, 18, juce::Justification::centredLeft, false);
    g.drawText ("DELAY", 662, 78, 60, 18, juce::Justification::centredLeft, false);

    const int md = (int) std::lround (param (pMode));
    g.setFont (skc::sans (9.0f));
    g.setColour (skc::dim);
    g.drawFittedText ("your DAW compensates it", { 712, 80, 138, 14 }, juce::Justification::centredRight, 1, 0.7f);
    if (md != kModeScanned)   // the Scan toggle stands here in Scanned
        g.drawFittedText (md == kModeAuto ? "learns each line as the DAW plays" : "levels from the delay, remembers nothing",
                          { 662, 52, 188, 22 }, juce::Justification::centredLeft, 1, 0.7f);

    g.setFont (skc::sans (9.5f));
    if (take != nullptr)
    {
        g.setColour (skc::dim);
        const int m = (int) take->seconds / 60, s = (int) take->seconds % 60;
        g.drawFittedText (take->name + "  " + juce::String (m) + ":" + juce::String (s).paddedLeft ('0', 2) + (take->cut ? " (first 10 min)" : ""),
                          { 662, 152, 188, 14 }, juce::Justification::centredLeft, 1, 0.7f);
    }
    else if (errorAge < 4.0f)
    {
        g.setColour (skc::rust);
        g.drawText (takeError, 662, 152, 188, 14, juce::Justification::centredLeft, false);
    }
    else if (time - matchMsgAt < 6.0 && matchMsg.isNotEmpty())
    {
        g.setColour (skc::text);
        g.drawFittedText (matchMsg, { 662, 152, 188, 28 }, juce::Justification::topLeft, 2, 0.8f);
    }
    else if (haveView)
    {
        g.setColour (skc::dim);
        juce::String t;
        if (view.mode == kModeAuto)
            t = view.mapCount > 0 ? juce::String (view.mapCount) + (view.mapCount == 1 ? " line learned" : " lines learned") + (view.mapFull ? " (full)" : "") : "nothing learned yet";
        else if (view.mode == kModeScanned)
            t = view.mapCount > 0 ? juce::String (view.mapCount) + " lines on the map" + (view.mapFull ? " (full)" : "") : "the map is empty";
        else t = "riding live";
        g.drawFittedText (t, { 662, 152, 188, 14 }, juce::Justification::centredLeft, 1, 0.7f);
    }
}

// HOW TO USE: one plain line that follows the situation
juce::String HeraldMap::howTo() const
{
    if (take != nullptr) return "Drag the leveled take from the chip onto a track; it follows the settings.";
    if (! haveView) return "Press play: Herald levels each line live and remembers it.";
    const juce::String lat = "Latency " + juce::String (juce::roundToInt (view.latencyMs)) + " ms is compensated by your DAW: the track stays in sync.";
    if (time - latChangedAt < 6.0) return lat;
    const int n = view.mapCount;
    const juce::String lines = juce::String (n) + (n == 1 ? " line" : " lines");
    if (view.mode == kModeAuto)
    {
        if (time - staleAt < 5.0) return "The audio changed under some lines: riding them live and learning them again.";
        if (view.posValid)
        {
            if (n == 0 && view.recentCount == 0) return playFor > 3.0 ? "Nothing heard yet, play some dialogue." : "Listening: each line is levelled live and remembered.";
            if (view.usingMap) return "Playing the learned lines: exact, the same as a bounce will be.";
            return "Learning: levelled live now, exact the next time it plays (" + lines + " learned).";
        }
        if (n > 0) return std::fmod (time, 12.0) < 6.0 ? "Learned " + lines + ": next pass is exact, and a bounce uses them too." : lat;
        if (view.recentCount > 0) return "No transport: levelled live only. Press play in the DAW and it remembers the lines.";
        return "Press play: Herald levels each line live and remembers it.";
    }
    if (view.mode == kModeLive)
        return "Live: each line is levelled from the delay and nothing is remembered. Auto also replays lines exactly.";
    if (view.scanning) return "Scanning: play the region once, then stop the transport.";
    if (n == 0) return "Scanned: turn Scan on and play the region once.";
    if (view.posValid && ! view.covered) return "This part is not scanned: Live rides it. Scan it to make it exact.";
    return "Scanned: " + lines + " play from the map, exactly.";
}

void HeraldMap::paintHowTo (juce::Graphics& g)
{
    g.setColour (skc::brass);
    g.setFont (skc::sans (8.5f, true));
    g.drawText ("HOW TO USE", 178, 195, 66, 14, juce::Justification::centredLeft, false);
    g.setColour (skc::text);
    g.setFont (skc::sans (10.0f));
    g.drawFittedText (howTo(), { 246, 195, 402, 14 }, juce::Justification::centredLeft, 1, 0.75f);
}

//==============================================================================
void HeraldGear::paintButton (juce::Graphics& g, bool over, bool down)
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
    void drawArt (int which, juce::Graphics& g, juce::Rectangle<float> box, PBase& p, const View* v)
    {
        const float s = box.getHeight() / 46.0f;
        g.addTransform (juce::AffineTransform::scale (s).translated (box.getCentreX() - 75.0f * s, box.getY()));
        g.addTransform (juce::AffineTransform::scale (0.86f, 0.86f, 75.0f, 23.0f));   // keep the drawing and its labels inside the card's picture
        const auto gld = skc::brass, dimC = skc::dim;
        const float dashes[] = { 3.0f, 3.0f };
        float P[kNumParams];
        for (int i = 0; i < kNumParams; ++i) P[i] = p.getParam (i);

        switch (which)
        {
            case 0:   // THE TARGET: a loudness scale; the speech going in (dim) and out (bright) against the target
            {
                const float tgt = v != nullptr ? v->targetDb : effectiveTarget (P);
                auto xOf = [] (float l) { return 12.0f + (juce::jlimit (-40.0f, -10.0f, l) + 40.0f) / 30.0f * 126.0f; };
                const bool live = v != nullptr && v->inSpeechLufs > -69.0f;
                const float in = live ? v->inSpeechLufs : tgt - 7.0f, out = live && v->outSpeechLufs > -69.0f ? v->outSpeechLufs : tgt;
                g.setColour (skc::bg.withAlpha (0.5f));
                g.fillRect (12.0f, 9.0f, 126.0f, 8.0f);
                g.fillRect (12.0f, 21.0f, 126.0f, 8.0f);
                g.setColour (dimC.withAlpha (live ? 0.8f : 0.35f));
                g.fillRect (12.0f, 9.0f, xOf (in) - 12.0f, 8.0f);
                g.setColour (gld.withAlpha (live ? 1.0f : 0.5f));
                g.fillRect (12.0f, 21.0f, xOf (out) - 12.0f, 8.0f);
                g.setFont (skc::sans (7.5f, true));
                g.setColour (dimC);
                g.drawText ("IN", juce::Rectangle<float> (14.0f, 9.0f, 20.0f, 8.0f), juce::Justification::centredLeft, false);
                g.setColour (skc::bg);
                g.drawText ("OUT", juce::Rectangle<float> (14.0f, 21.0f, 24.0f, 8.0f), juce::Justification::centredLeft, false);
                for (int l = -40; l <= -10; l += 10)
                {
                    g.setColour (skc::line);
                    g.fillRect (xOf ((float) l) - 0.5f, 31.0f, 1.0f, 3.0f);
                    g.setColour (dimC);
                    g.setFont (skc::sans (7.5f));
                    g.drawText (juce::String (l), juce::Rectangle<float> (xOf ((float) l) - 10.0f, 35.0f, 20.0f, 10.0f), juce::Justification::centred, false);
                }
                const float tx = xOf (tgt);
                g.setColour (skc::spark);
                g.drawDashedLine (juce::Line<float> (tx, 5.0f, tx, 32.0f), dashes, 2, 1.2f);
                juce::Path d;
                d.addTriangle (tx - 3.0f, 0.0f, tx + 3.0f, 0.0f, tx, 5.0f);
                g.fillPath (d);
                break;
            }
            case 1:   // THE PERFORMANCE: a whisper, a normal line and a shout: levelled, but Keep leaves them their distance
            {
                const float keep = nrm (p, pKeep), lvl = nrm (p, pLevel);
                const float orig[3] = { 6.0f, 19.0f, 38.0f };       // the recording: mic distance and gain differ line to line
                const float acting[3] = { -9.0f, 0.0f, 11.0f };     // the acting
                const float tgtH = 24.0f;
                g.setColour (skc::spark.withAlpha (0.55f));
                g.drawDashedLine (juce::Line<float> (8.0f, 44.0f - tgtH, 142.0f, 44.0f - tgtH), dashes, 2, 1.0f);
                for (int i = 0; i < 3; ++i)
                {
                    const float after = tgtH + keep * acting[i];
                    const float h = orig[i] + (after - orig[i]) * lvl;
                    const float x = 22.0f + 40.0f * (float) i;
                    g.setColour (dimC.withAlpha (0.55f));
                    g.drawRect (x, 44.0f - orig[i], 22.0f, orig[i], 1.0f);
                    g.setColour (gld.withAlpha (0.9f));
                    g.fillRect (x + 3.0f, 44.0f - h, 16.0f, h);
                }
                g.setColour (dimC);
                g.setFont (skc::sans (7.5f, true));
                g.drawText ("whisper    normal    shout", juce::Rectangle<float> (10.0f, 0.0f, 130.0f, 9.0f), juce::Justification::centred, false);
                g.setColour (skc::line);
                g.drawLine (8.0f, 44.5f, 142.0f, 44.5f, 1.0f);
                break;
            }
            case 2:   // THE RIDE: a line's words as a waveform; Ride evens them within Ride Range
            {
                const float r = nrm (p, pRide), range = p.getParam (pRideRange) * 1.6f;
                const int n = 32;
                float env[n], sm[n];
                float mean = 0.0f;
                for (int i = 0; i < n; ++i) { env[i] = 5.0f + 24.0f * (0.35f + 0.65f * std::abs (std::sin ((float) i * 0.45f + 0.6f))) * (0.7f + 0.3f * hsh (i, 3.0f)); mean += env[i]; }
                mean /= (float) n;
                for (int i = 0; i < n; ++i)
                {
                    float a = 0.0f; int c = 0;
                    for (int k = -2; k <= 2; ++k) if (i + k >= 0 && i + k < n) { a += env[i + k]; ++c; }
                    sm[i] = a / (float) c;
                }
                g.setColour (skc::spark.withAlpha (0.1f));
                g.fillRect (8.0f, 24.0f - mean * 0.5f - range * 0.5f, 134.0f, range);
                for (int i = 0; i < n; ++i)
                {
                    const float x = 9.0f + 4.1f * (float) i;
                    const float after = env[i] + juce::jlimit (-range, range, -r * (sm[i] - mean));
                    g.setColour (dimC.withAlpha (0.55f));
                    g.drawRect (x, 24.0f - env[i] * 0.5f, 2.6f, env[i], 0.8f);
                    g.setColour (gld);
                    g.fillRect (x, 24.0f - after * 0.5f, 2.6f, after);
                }
                g.setColour (skc::line);
                g.drawLine (8.0f, 24.0f, 142.0f, 24.0f, 0.6f);
                break;
            }
            case 3:   // THE LIMITS: the gain window from Max cut to Max boost, Pause lift under it, the gain now as a dot
            {
                const float cut = p.getParam (pMaxCut), boost = p.getParam (pMaxBoost), lift = p.getParam (pPauseLift);
                auto xOf = [] (float db) { return 75.0f + db * 2.8f; };
                g.setColour (skc::bg.withAlpha (0.55f));
                g.fillRect (xOf (-24.0f), 17.0f, 134.4f, 11.0f);
                g.setColour (gld.withAlpha (0.75f));
                g.fillRect (xOf (-cut), 17.0f, (cut + boost) * 2.8f, 11.0f);
                g.setColour (skc::spark);
                g.fillRect (74.5f, 13.0f, 1.0f, 19.0f);
                g.setFont (skc::sans (7.5f, true));
                g.setColour (dimC);
                g.drawText ("CUT", juce::Rectangle<float> (8.0f, 4.0f, 30.0f, 9.0f), juce::Justification::centredLeft, false);
                g.drawText ("BOOST", juce::Rectangle<float> (112.0f, 4.0f, 30.0f, 9.0f), juce::Justification::centredRight, false);
                g.setColour (skc::text);
                g.drawText ("-" + juce::String (cut, cut == std::floor (cut) ? 0 : 1), juce::Rectangle<float> (xOf (-cut) - 10.0f, 29.0f, 20.0f, 9.0f), juce::Justification::centred, false);
                g.drawText ("+" + juce::String (boost, boost == std::floor (boost) ? 0 : 1), juce::Rectangle<float> (xOf (boost) - 10.0f, 29.0f, 20.0f, 9.0f), juce::Justification::centred, false);
                if (lift > 0.05f)
                {
                    g.setColour (cutColour());
                    g.fillRect (75.0f, 40.0f, lift * 2.8f, 3.0f);
                    g.setFont (skc::sans (7.5f));
                    g.drawText ("pause +" + juce::String (lift, 1), juce::Rectangle<float> (75.0f + lift * 2.8f + 3.0f, 37.0f, 50.0f, 9.0f), juce::Justification::centredLeft, false);
                }
                else { g.setColour (dimC); g.setFont (skc::sans (7.5f)); g.drawText ("pause 0", juce::Rectangle<float> (78.0f, 37.0f, 50.0f, 9.0f), juce::Justification::centredLeft, false); }
                if (v != nullptr && v->inLine)
                {
                    const float gx = xOf (juce::jlimit (-24.0f, 24.0f, v->gainDb));
                    g.setColour (skc::spark);
                    g.fillEllipse (gx - 3.0f, 22.5f - 3.0f, 6.0f, 6.0f);
                }
                break;
            }
            case 4:   // THE LINES: words and pauses; a pause as long as Line gap ends a line
            {
                const float gap = p.getParam (pLineGap);
                const float words[] = { 0.5f, 0.4f, 0.6f, 0.3f, 0.5f, 0.45f, 0.5f };
                const float pauses[] = { 0.25f, 0.9f, 0.3f, 1.4f, 0.4f, 0.7f };
                const float pxs = 24.0f;
                float x = 8.0f;
                int line = 0;
                float lineStart = x;
                for (int i = 0; i < 7; ++i)
                {
                    const float w = words[i] * pxs;
                    g.setColour (gld.withAlpha (line % 2 == 0 ? 0.95f : 0.6f));
                    for (float k = 0.0f; k < w - 1.0f; k += 2.4f) g.fillRect (x + k, 24.0f - (4.0f + 9.0f * hsh (i * 7 + (int) k, 1.0f)), 1.6f, 2.0f * (4.0f + 9.0f * hsh (i * 7 + (int) k, 1.0f)));
                    x += w;
                    if (i < 6)
                    {
                        const bool ends = pauses[i] >= gap;
                        const float pw = pauses[i] * pxs;
                        if (ends)
                        {
                            g.setColour (gld.withAlpha (0.85f));
                            g.fillRect (lineStart, 38.0f, x - lineStart, 1.6f);
                            g.setColour (skc::spark.withAlpha (0.6f));
                            g.drawDashedLine (juce::Line<float> (x + pw * 0.5f, 6.0f, x + pw * 0.5f, 36.0f), dashes, 2, 0.8f);
                            lineStart = x + pw;
                            ++line;
                        }
                        x += pw;
                    }
                }
                g.setColour (gld.withAlpha (0.85f));
                g.fillRect (lineStart, 38.0f, std::min (x, 144.0f) - lineStart, 1.6f);
                g.setColour (dimC);
                g.setFont (skc::sans (7.5f, true));
                g.drawText (juce::String (line + 1) + (line == 0 ? " line" : " lines"), juce::Rectangle<float> (100.0f, 0.0f, 44.0f, 9.0f), juce::Justification::centredRight, false);
                break;
            }
            default:  // THE VOICE OUT: the lines at their level, lifted by Output, held under the Ceiling; the limiter's work hangs from the lid
            {
                const float ce = nrm (p, pCeiling);
                const float outG = std::pow (10.0f, p.getParam (pOutput) / 20.0f);
                const float lid = 36.0f * (0.35f + 0.65f * ce);
                for (int i = 0; i < 12; ++i)
                {
                    const float h0 = 20.0f + 6.0f * hsh (i, 9.0f);
                    float h = h0 * outG;
                    const bool clipped = h > lid;
                    h = std::min (h, lid);
                    g.setColour (dimC.withAlpha (0.4f));
                    g.fillRect (10.0f + 9.0f * (float) i, 44.0f - h0, 6.0f, 1.0f);
                    g.setColour (gld);
                    g.fillRect (10.0f + 9.0f * (float) i, 44.0f - h, 6.0f, h);
                    if (clipped) { g.setColour (skc::rust); g.fillRect (10.0f + 9.0f * (float) i, 44.0f - h, 6.0f, 2.0f); }
                }
                g.setColour (skc::rust.withAlpha (0.8f));
                g.drawDashedLine (juce::Line<float> (6.0f, 44.0f - lid, 144.0f, 44.0f - lid), dashes, 2, 1.0f);
                if (v != nullptr && v->limitDb > 0.05f)
                {
                    g.setColour (skc::rust);
                    g.fillRect (134.0f, 44.0f - lid, 8.0f, std::min (30.0f, v->limitDb * 4.0f));
                }
                break;
            }
        }
    }

    // The gear's pop-up: the map and analysis commands and the dropped take.
    class SettingsPanel : public juce::Component
    {
    public:
        SettingsPanel (std::function<void()> clearMap, std::function<void()> clearNudges, std::function<void()> reset,
                       std::function<void()> forget, bool haveTake)
        {
            clearBtn.setTooltip ("Forget every learned (or scanned) line; the next pass learns them again.");
            clearBtn.onClick = std::move (clearMap);
            nudgeBtn.setTooltip ("Take every hand nudge off the learned lines (the gains return to what Herald chose).");
            nudgeBtn.onClick = std::move (clearNudges);
            resetBtn.setTooltip ("Count from now: the live lines, the dialogue meters and the verdict start again.");
            resetBtn.onClick = std::move (reset);
            forgetBtn.setTooltip ("Forget the dropped take and its render.");
            forgetBtn.onClick = std::move (forget);
            forgetBtn.setEnabled (haveTake);
            int y = 30;
            for (auto* b : { &clearBtn, &nudgeBtn, &resetBtn, &forgetBtn })
            {
                b->setBounds (14, y, 252, 26);
                addAndMakeVisible (*b);
                y += 32;
            }
            setSize (280, y + 6);
        }

        void paint (juce::Graphics& g) override
        {
            g.fillAll (skc::panel);
            g.setColour (skc::brass);
            g.setFont (captionFont());
            g.drawText ("MORE", 14, 8, 252, 16, juce::Justification::centredLeft, false);
        }

    private:
        sk::ui::TextButton clearBtn { "CLEAR MAP" }, nudgeBtn { "CLEAR NUDGES" }, resetBtn { "RESET ANALYSIS" }, forgetBtn { "FORGET DROPPED TAKE" };
    };
}

//==============================================================================
HeraldEditor::HeraldEditor (HeraldProcessor& p)
    : Editor (p, { "Her", "ald", "levels each line, keeps the performance",
                   "HERALD", "DIALOGUE RIDER", { "LEVEL" }, sk::ui::Emblem::banner, 3, "BOOK IV", 4, 6 }),
      map (p)
{
    setMap (map);

    // ---- the plate: the character list, the anchor, mode (Auto / Live / Scanned), scan (Scanned only), delay and the gear
    // (the rest is the map's own painting)
    plate (std::make_unique<HeraldCharacterList> (proc), { 14, 24, 156, 112 });
    plate (std::make_unique<HeraldSpecBox> (proc), { 14, 158, 156, 24 });
    plate (std::make_unique<sk::ui::ChoiceGrid> (proc, pMode, 3), { 662, 24, 188, 24 });
    map.setScanRow (plate (std::make_unique<sk::ui::ToggleRow> (proc, pScan, "Scan: record the lines"), { 662, 52, 188, 22 }));
    plate (std::make_unique<sk::ui::ChoiceGrid> (proc, pLatency, 3), { 662, 96, 188, 24 });
    {
        auto gb = std::make_unique<HeraldGear>();
        gb->onClick = [this] { openSettings(); };
        gear = plate (std::move (gb), { 830, 5, 22, 22 });
    }

    auto art = [this] (int which)
    {
        return std::function<void (juce::Graphics&, juce::Rectangle<float>)> ([this, which] (juce::Graphics& g, juce::Rectangle<float> box)
                                                                               { drawArt (which, g, box, proc, map.hasView() ? &map.currentView() : nullptr); });
    };

    // ---- the row of six cards
    wideCard (0, "THE TARGET", "where every line lands", art (0));
    dial (0, pTarget, "Target", 46);
    note (0, "The Anchor and the Character on the plate move it.", 2);

    wideCard (0, "THE ACTING", "the acting stays", art (1));
    dial (0, pKeep, "Keep performance", 62);
    row (0, pLevel);

    wideCard (0, "THE RIDE", "inside a line", art (2));
    dial (0, pRide, "Ride", 62);
    row (0, pRideRange, "Range");

    wideCard (0, "THE LIMITS", "the most it may move", art (3));
    dial (0, pMaxBoost, "Max boost", 46);
    row (0, pMaxCut);
    row (0, pPauseLift);

    wideCard (0, "THE LINES", "where one line ends", art (4));
    dial (0, pLineGap, "Line gap", 46);
    note (0, "A pause this long, with no speech, ends a line.", 2);

    wideCard (0, "THE VOICE OUT", "level, and the ceiling", art (5));
    dial (0, pOutput, "Output", 62);
    row (0, pCeiling);

    enableLightMode();   // the light mode key (SkLight.h)
    finish();
}

void HeraldEditor::openSettings()
{
    if (gear != nullptr)
        juce::CallOutBox::launchAsynchronously (std::make_unique<SettingsPanel> ([this] { map.clearMap(); }, [this] { map.clearNudges(); },
                                                                                [this] { map.resetAnalysis(); }, [this] { map.forgetTake(); },
                                                                                map.hasTake()),
                                                getLocalArea (gear, gear->getLocalBounds()), this);
}

void HeraldEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    const double sr = proc.getSampleRate();
    const double ms = sr > 0.0 ? 1000.0 * proc.getLatencySamples() / sr : 0.0;
    labels.add ("LATENCY");   values.add (juce::String (juce::roundToInt ((float) ms)) + " ms");
    labels.add ("MODE");      values.add (fmt (pMode));
    const auto& vd = map.currentVerdict();
    labels.add ("LINES");
    const int found = map.linesFound();
    values.add (found > 0 ? juce::String (found) + " found" + (vd.state >= 0 ? ", " + juce::String (vd.linesOff) + " off" : juce::String()) : juce::String ("-"));
    rightLabel = "CHARACTER";
    rightValue = fmt (pCharacter);
}
