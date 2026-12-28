#include "ExorcistEditor.h"
#include <algorithm>
#include <cmath>

using namespace exo;

namespace
{

    void exorcistPalette()
    {
        // Grimoire only (kit plugins have no Classic): candle gold on soot, a cool bone for the second colour
        skc::grimoireAccent() = { juce::Colour (0xffd2a85a), juce::Colour (0xfff0d28c), juce::Colour (0xff8fb3a8), juce::Colour (0xff2a2314) };
    }

    // one colour per haunting (the hum and the hiss are the ember of the plugin's accent)
    juce::Colour kindColour (int k)
    {
        switch (k)
        {
            case kClicks:   return juce::Colour (0xffe0594a);   // red
            case kBreaths:  return juce::Colour (0xff6cc47c);   // green
            case kHarshS:   return juce::Colour (0xffa57ad8);   // violet
            case kPlosives: return juce::Colour (0xff5aa8d6);   // blue
            case kRoom:     return juce::Colour (0xff59b8b0);   // teal
            default:        return skc::brass;                  // hum, hiss
        }
    }

    juce::Font captionFont() { return (grimoire::on() ? grimoire::display (13.0f) : skc::title (10.5f)).withExtraKerningFactor (0.16f); }
    juce::Colour cleanColour() { return juce::Colour (0xff7fc77a); }

    void diamond (juce::Graphics& g, float cx, float cy, float r, juce::Colour c, bool lit)
    {
        juce::Path d;
        d.addQuadrilateral (cx, cy - r, cx + r, cy, cx, cy + r, cx - r, cy);
        if (lit) { g.setColour (c.withAlpha (0.25f)); g.fillEllipse (cx - r * 1.7f, cy - r * 1.7f, r * 3.4f, r * 3.4f); g.setColour (c); g.fillPath (d); }
        else { g.setColour (skc::dim.withAlpha (0.55f)); g.strokePath (d, juce::PathStrokeType (1.0f)); }
    }
}

juce::AudioProcessorEditor* ExorcistTraits::createEditor (sk::SkProcessorBase& p)
{
    exorcistPalette();
    skc::useSoftSkin();   // the soft skin (SkUI.h)
    return sk::ui::makeEditor<ExorcistEditor> (static_cast<ExorcistProcessor&> (p));
}

//==============================================================================
ExorcistMap::ExorcistMap (ExorcistProcessor& p) : MapBase (p), typed (p)
{
    for (int i = 0; i < 5; ++i)
    {
        auto b = std::make_unique<sk::ui::TextButton> ("FIX");
        b->onClick = [this, i] { applyFix (i); };
        b->setVisible (false);
        addChildComponent (*b);
        fixButtons.push_back (std::move (b));
    }
    chip.readyText = "DROP A TAKE";
    chip.busyText = "CLEANING...";
    chip.setTooltip ("Drop an audio file on the plate and Exorcist renders it clean with these settings (it follows them). Drag the result onto a track in your DAW. Right-click to save a copy.");
    // only the take in the window, and only once it is rendered with the settings of now
    chip.file = [this]
    {
        if (take == nullptr || renderer.busy() || renderDirty.load()) return juce::File();
        const juce::ScopedLock sl (rendered->lock);
        return rendered->current == take->id ? rendered->file : juce::File();
    };
    chip.onDragged = [this] (const juce::File& f) { const juce::ScopedLock sl (rendered->lock); rendered->kept.addIfNotAlreadyThere (f.getFullPathName()); };
    chip.busy = [this] { return renderer.busy() || renderDirty.load(); };
    chip.onFile = [this] (const juce::File& f) { loadTake (f); };
    addAndMakeVisible (chip);
    lastParams.fill (-1.0e9f);
}

ExorcistMap::~ExorcistMap()
{
    renderer.stop();
    const juce::ScopedLock sl (rendered->lock);
    rendered->drop();   // a clean file nobody took
}

void ExorcistMap::resized()
{
    MapBase::resized();
    chip.setBounds (654, 182, 192, 24);
    // the five fix buttons stand at the right of the verdict lines (x 520 to 636)
    for (int i = 0; i < (int) fixButtons.size(); ++i)
        fixButtons[(size_t) i]->setBounds (508, 122 + i * 17, 128, 15);
}

bool ExorcistMap::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files) if (sk::render::isAudioFile (f)) return true;
    return false;
}

void ExorcistMap::filesDropped (const juce::StringArray& files, int, int)
{
    dropHover = false;
    for (auto& f : files) if (sk::render::isAudioFile (f)) { loadTake (juce::File (f)); return; }
    repaint();
}

void ExorcistMap::loadTake (const juce::File& f)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (f));
    if (rd == nullptr || rd->lengthInSamples < 2048 || rd->sampleRate < 8000.0 || rd->numChannels < 1 || rd->numChannels > 8)
    {
        takeError = rd == nullptr ? "Could not read that file" : (rd->numChannels > 8 ? "More than 8 channels" : (rd->sampleRate < 8000.0 ? "Sample rate under 8 kHz" : "That file is too short"));
        errorAge = 0.0f; repaint();
        return;
    }
    auto t = std::make_shared<Take>();
    t->sr = rd->sampleRate;
    t->name = f.getFileNameWithoutExtension();
    t->id = ++takeCount;
    // ten minutes, less for many channels at a high rate (240 million samples in all, about 1 GB)
    const juce::int64 cap = std::min<juce::int64> ((juce::int64) (rd->sampleRate * 600.0), 240000000 / (juce::int64) rd->numChannels);
    const juce::int64 n = std::min<juce::int64> (rd->lengthInSamples, cap);
    t->seconds = (double) n / rd->sampleRate;
    t->fullSeconds = (double) rd->lengthInSamples / rd->sampleRate;
    const int nc = (int) rd->numChannels;                             // the file's own channels, in its own order
    t->layout = rd->getChannelLayout();
    t->ch.assign ((size_t) nc, std::vector<float> ((size_t) n));
    std::vector<float*> to;
    for (auto& c : t->ch) to.push_back (c.data());
    if (! rd->read (to.data(), nc, 0, (int) n)) { takeError = "Could not read that file"; errorAge = 0.0f; repaint(); return; }
    { const juce::ScopedLock sl (rendered->lock); rendered->drop(); rendered->current = t->id; rendered->failed = false; }
    take = t;
    errorAge = 99.0f;
    renderDirty.store (true);
    dirtyAt = 0.0;   // render at once
    repaint();
}

void ExorcistMap::forgetTake()
{
    renderer.request ([] (juce::File&, const std::atomic<bool>&) { return false; });   // drop a render in flight
    take.reset();
    { const juce::ScopedLock sl (rendered->lock); rendered->drop(); rendered->current = 0; }
    renderDirty.store (false);
    repaint();
}

namespace
{
    // 24-bit WAV with the channels (and the speaker layout) of the file that came in
    bool writeTake (const juce::File& f, const std::vector<std::vector<float>>& ch, const juce::AudioChannelSet& layout, double sr)
    {
        std::unique_ptr<juce::OutputStream> os (f.createOutputStream().release());
        if (os == nullptr) return false;
        juce::WavAudioFormat wav;
        const int nc = (int) ch.size();
        std::unique_ptr<juce::AudioFormatWriter> w (nc > 2 && layout.size() == nc && ! layout.isDiscreteLayout()
                                                        ? wav.createWriterFor (os.get(), sr, layout, 24, {}, 0)
                                                        : wav.createWriterFor (os.get(), sr, (unsigned int) nc, 24, {}, 0));
        if (w == nullptr) return false;
        os.release();   // the writer owns the stream now
        std::vector<const float*> p;
        for (const auto& c : ch) p.push_back (c.data());
        return w->writeFromFloatArrays (p.data(), nc, (int) ch[0].size()) && w->flush();
    }
}

void ExorcistMap::requestRender()
{
    auto t = take;
    if (t == nullptr) return;
    std::vector<float> params ((size_t) kNumParams);
    for (int i = 0; i < kNumParams; ++i) params[(size_t) i] = param (i);
    const bool removed = params[(size_t) pListen] > 0.5f;
    const auto folder = sk::render::renderFolder ("Exorcist");
    const bool licensed = proc.licensed.load();
    auto res = rendered;
    renderer.request ([t, params, removed, folder, licensed, res] (juce::File& out, const std::atomic<bool>& cancel)
    {
        std::vector<std::vector<float>> clean;
        if (! exo::renderTake (params.data(), t->ch, t->sr, removed, clean, &cancel) || cancel.load()) return false;
        if (! licensed)   // as on a track: 5 seconds of silence in every 50
        {
            sk::lic::Nag nag;
            nag.prepare (t->sr);
            for (size_t i = 0; i < clean[0].size(); ++i) { const float g = nag.next (false); if (g < 1.0f) for (auto& c : clean) c[i] *= g; }
        }
        folder.createDirectory();
        const auto f = folder.getNonexistentChildFile (juce::File::createLegalFileName (t->name) + (removed ? " removed" : " clean"), ".wav");
        const bool ok = writeTake (f, clean, t->layout, t->sr);
        const juce::ScopedLock sl (res->lock);
        if (cancel.load() || res->current != t->id) { f.deleteFile(); return false; }   // another take came meanwhile
        res->failed = ! ok;
        if (! ok) { f.deleteFile(); return false; }
        res->drop();                                                                      // the last try, unless it went to the DAW
        res->file = out = f;
        return true;
    });
}

void ExorcistMap::applyFix (int line)
{
    if (line < 0 || line >= verdict.n) return;
    const auto& l = verdict.line[line];
    for (int i = 0; i < l.nFix; ++i)
        proc.setParamFromUi (l.fix[i].param, l.fix[i].value);
}

void ExorcistMap::tick()
{
    if (typed.copyView (view)) haveView = true;
    errorAge += 1.0f / 30.0f;

    float p[kNumParams];
    bool changed = false;
    for (int i = 0; i < kNumParams; ++i)
    {
        p[i] = param (i);
        if (p[i] != lastParams[(size_t) i]) changed = true;
        lastParams[(size_t) i] = p[i];
    }
    if (haveView) verdict = keeper.update (view, p, 1.0 / 30.0);
    else verdict = exo::Verdict();

    // a key entered since the last render: the dropped take is rendered again, without the silences
    const bool lic = proc.licensed.load();
    if (lic != lastLicensed) { lastLicensed = lic; changed = true; }
    {
        const juce::ScopedLock sl (rendered->lock);
        if (rendered->failed) { rendered->failed = false; takeError = "Could not write the clean file"; errorAge = 0.0f; }
    }
    if (hasNote() != noteShown) { noteShown = hasNote(); if (onNote) onNote(); repaint(); }

    // the rendered take follows the settings: a quiet half second after the last change, render again
    if (take != nullptr)
    {
        if (changed && ! renderDirty.load()) { renderDirty.store (true); dirtyAt = time + 0.6; }
        else if (changed) dirtyAt = time + 0.6;
        if (renderDirty.load() && time >= dirtyAt) { renderDirty.store (false); requestRender(); }
        chip.readyText = "DRAG CLEAN TAKE";
        if (param (pListen) > 0.5f) chip.readyText = "DRAG WHAT I TOOK";
    }
    else chip.readyText = "DROP A TAKE";

    for (int i = 0; i < (int) fixButtons.size(); ++i)
    {
        const bool on = i < verdict.n && verdict.line[i].nFix > 0;
        if (fixButtons[(size_t) i]->isVisible() != on) fixButtons[(size_t) i]->setVisible (on);
        if (on) fixButtons[(size_t) i]->setButtonText (verdict.line[i].fixLabel);
    }
}

//==============================================================================
void ExorcistMap::paint (juce::Graphics& g)
{
    beginClip (g);
    grid (g, 30.0f, 0.03f);
    paintHears (g);

    // THE TAKE
    g.setColour (skc::brass);
    g.setFont (captionFont());
    g.drawText ("THE TAKE", 222, 6, 120, 18, juce::Justification::centredLeft, false);
    {
        const float secs = haveView && view.colSeconds > 0.0f ? view.colSeconds * (float) kCols : 25.0f;
        // key to the marks
        struct Key { int kind; const char* t; };
        static const Key keys[] = { { kClicks, "click" }, { kBreaths, "breath" }, { kHarshS, "harsh S" }, { kPlosives, "pop" } };
        g.setFont (skc::sans (9.0f));
        float x = 640.0f;
        for (int i = 3; i >= 0; --i)
        {
            const float w = (float) juce::String (keys[i].t).length() * 5.6f + 6.0f;
            x -= w;
            g.setColour (skc::dim);
            g.drawText (keys[i].t, juce::Rectangle<float> (x, 8.0f, w, 14.0f), juce::Justification::centredLeft, false);
            x -= 8.0f;
            g.setColour (kindColour (keys[i].kind));
            g.fillEllipse (x, 12.5f, 5.5f, 5.5f);
            x -= 8.0f;
        }
        g.setColour (skc::dim);
        g.setFont (skc::sans (9.0f));
        g.drawText ("last " + juce::String (juce::roundToInt (secs)) + " s", juce::Rectangle<float> (300.0f, 8.0f, juce::jmax (40.0f, x - 304.0f), 14.0f), juce::Justification::centredRight, false);
    }
    paintTake (g, { 218.0f, 24.0f, 422.0f, 68.0f });
    paintVerdict (g);

    // the right column: VOICE (the list stands on top of it), the take
    g.setColour (skc::brass);
    g.setFont (captionFont());
    g.drawText ("VOICE", 658, 6, 120, 18, juce::Justification::centredLeft, false);
    if (hasNote())   // CLEAR stands at the right of this line
    {
        const bool err = errorAge < kErrorSeconds;
        g.setColour (err ? skc::rust : skc::dim);
        g.setFont (skc::sans (9.5f));
        if (err) g.drawFittedText (takeError, { 656, 166, 132, 14 }, juce::Justification::centredLeft, 1, 0.75f);
        else
        {
            auto mmss = [] (double t) { const int s = (int) t; return juce::String (s / 60) + ":" + juce::String (s % 60).paddedLeft ('0', 2); };
            const bool cut = take->fullSeconds > take->seconds + 0.5;
            const auto len = mmss (take->seconds) + (cut ? " of " + mmss (take->fullSeconds) : juce::String());
            const int lw = cut ? 70 : 30;
            g.setColour (cut ? skc::rust : skc::dim);
            g.drawFittedText (len, { 788 - lw, 166, lw, 14 }, juce::Justification::centredRight, 1, 0.75f);
            g.setColour (skc::dim);
            g.drawText (take->name, 656, 166, 128 - lw, 14, juce::Justification::centredLeft, true);
        }
    }

    if (dropHover)
    {
        g.setColour (skc::alert.withAlpha (0.8f));
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (3.0f), 8.0f, 2.0f);
        g.setColour (skc::bg.withAlpha (0.7f));
        g.fillRoundedRectangle (300.0f, 80.0f, 260.0f, 36.0f, 6.0f);
        g.setColour (skc::text);
        g.setFont (skc::sans (11.0f, true));
        g.drawText ("Drop the take: it is rendered clean", 300, 80, 260, 36, juce::Justification::centred, false);
    }
    endClip (g);
}

// WHAT IT HEARS: a lit or dim diamond, the name, what was found and what is still there
void ExorcistMap::paintHears (juce::Graphics& g)
{
    g.setColour (skc::brass);
    g.setFont (captionFont());
    g.drawText ("WHAT IT HEARS", 18, 6, 190, 18, juce::Justification::centredLeft, false);
    g.setColour (skc::dim);
    g.setFont (skc::sans (8.5f, true).withExtraKerningFactor (0.1f));
    g.drawText ("FOUND", 112, 22, 54, 14, juce::Justification::centredRight, false);
    g.drawText ("LEFT", 168, 22, 40, 14, juce::Justification::centredRight, false);

    for (int k = 0; k < kNumKinds; ++k)
    {
        const float y = 38.0f + (float) k * 24.0f;
        const bool listening = ! haveView || view.seconds < VerdictRules::readySeconds;
        const bool found = haveView && foundRaw (view, k);
        juce::String f = "-", r = "-";
        const bool left = haveView && keeper.isBad (k);   // the same word as the verdict
        if (haveView)
        {
            const auto& h = view.heard[k];
            switch (k)
            {
                case kHum:
                    if (found) { f = juce::String (view.humBase) + " Hz"; r = juce::String (juce::roundToInt (std::max (0.0f, view.humRemainDb))) + " dB"; }
                    break;
                case kHiss:
                    if (found || view.floorInDb > -90.0f)
                    {
                        f = juce::String (juce::roundToInt (view.floorInDb));
                        r = juce::String (juce::roundToInt (view.floorOutDb));
                    }
                    break;
                case kRoom:
                    if (found) { f = juce::String (view.rtIn, 1) + " s"; r = juce::String (view.rtOut, 1) + " s"; }
                    break;
                default:
                    if (h.count > 0) { f = juce::String (h.count); r = juce::String (h.remain); }
                    break;
            }
        }
        const auto c = kindColour (k);
        diamond (g, 24.0f, y + 10.0f, 4.5f, c, found);
        g.setColour (found ? skc::text : skc::dim);
        g.setFont (skc::sans (11.0f));
        g.drawFittedText (kKindNames[k], { 36, (int) y, 90, 20 }, juce::Justification::centredLeft, 1, 0.75f);
        g.setFont (skc::sans (10.5f));
        g.setColour (found || f != "-" ? skc::text : skc::dim);
        g.drawFittedText (f, { 112, (int) y, 54, 20 }, juce::Justification::centredRight, 1, 0.7f);
        g.setColour (listening ? skc::dim : (left ? skc::rust : (found ? cleanColour() : skc::dim)));
        g.drawFittedText (r, { 168, (int) y, 40, 20 }, juce::Justification::centredRight, 1, 0.7f);
        g.setColour (skc::line.withAlpha (0.35f));
        g.fillRect (36.0f, y + 21.5f, 172.0f, 1.0f);
    }
}

// THE TAKE: the level in (dim) and out (bright), the floor, a mark per haunting; marks dim once the haunting is removed
void ExorcistMap::paintTake (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setColour (skc::bg.withAlpha (0.55f));
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (skc::line.withAlpha (0.6f));
    g.drawRoundedRectangle (r, 3.0f, 1.0f);

    const int n = haveView ? juce::jlimit (0, kCols, view.colCount) : 0;
    if (n < 2)
    {
        g.setColour (skc::dim);
        g.setFont (grimoire::on() ? grimoire::italic (12.5f) : skc::sans (10.5f));
        g.drawFittedText ("Play your take: the picture fills as Exorcist listens.\nOr drop an audio file here to render it clean.", r.toNearestInt().reduced (10, 4),
                          juce::Justification::centred, 3, 0.8f);
        return;
    }
    g.saveState();
    g.reduceClipRegion (r.toNearestInt());
    const float cw = r.getWidth() / (float) kCols;
    const float top = r.getY() + 14.0f, bot = r.getBottom() - 6.0f;   // the lanes for the marks stand above the level
    auto yOf = [&] (float db) { return bot - (juce::jlimit (-90.0f, -6.0f, db) + 90.0f) / 84.0f * (bot - top); };
    auto colAt = [&] (int t) -> const Column& { return view.col[(view.colHead - n + t) & (kCols - 1)]; };
    auto xOf = [&] (int t) { return r.getRight() - (float) (n - t) * cw; };

    juce::Path inP, outP;
    inP.startNewSubPath (xOf (0), bot);
    outP.startNewSubPath (xOf (0), bot);
    for (int t = 0; t < n; ++t)
    {
        inP.lineTo (xOf (t), yOf (colAt (t).inDb));
        outP.lineTo (xOf (t), yOf (colAt (t).outDb));
    }
    inP.lineTo (xOf (n - 1), bot); inP.closeSubPath();
    outP.lineTo (xOf (n - 1), bot); outP.closeSubPath();
    g.setColour (skc::dim.withAlpha (0.28f));
    g.fillPath (inP);
    g.setColour (skc::brass.withAlpha (0.55f));
    g.fillPath (outP);
    g.setColour (skc::spark.withAlpha (0.7f));
    g.strokePath (outP, juce::PathStrokeType (0.8f));

    // the noise floor
    juce::Path fl;
    for (int t = 0; t < n; ++t) { const float y = yOf (colAt (t).floorDb); if (t == 0) fl.startNewSubPath (xOf (t), y); else fl.lineTo (xOf (t), y); }
    const float dashes[] = { 3.0f, 3.0f };
    juce::Path dashed;
    juce::PathStrokeType (1.0f).createDashedStroke (dashed, fl, dashes, 2);
    g.setColour (skc::brass);
    g.fillPath (dashed);

    // marks: clicks, breaths, harsh S and pops each have a lane; hum and hiss tint the foot; dim = found and gone
    static const int lanes[] = { kClicks, kBreaths, kHarshS, kPlosives };
    for (int t = 0; t < n; ++t)
    {
        const auto& c = colAt (t);
        if (c.marks == 0) continue;
        const float x = xOf (t) + cw * 0.5f;
        for (int li = 0; li < 4; ++li)
        {
            const int k = lanes[li];
            const bool found = (c.marks >> k) & 1, still = (c.marks >> (8 + k)) & 1;
            if (! found && ! still) continue;
            const float y = r.getY() + 5.0f + (float) li * 3.2f;
            g.setColour (kindColour (k).withAlpha (still ? 1.0f : 0.3f));
            g.fillRect (x - 1.0f, y - 1.4f, juce::jmax (2.0f, cw + 1.0f), still ? 3.0f : 2.0f);
            if (still)
            {
                g.setColour (kindColour (k).withAlpha (0.45f));
                g.fillRect (x - 0.4f, y, 0.8f, bot - y);
            }
        }
        for (int k : { (int) kHum, (int) kHiss, (int) kRoom })
        {
            const bool found = (c.marks >> k) & 1, still = (c.marks >> (8 + k)) & 1;
            if (! found && ! still) continue;
            g.setColour (kindColour (k).withAlpha (still ? 0.9f : 0.28f));
            g.fillRect (xOf (t), r.getBottom() - (k == kRoom ? 2.0f : (k == kHiss ? 4.0f : 6.0f)), cw + 0.5f, 1.8f);
        }
    }
    g.restoreState();
}

// the verdict: a headline and up to five plain lines (the fix buttons are components to the right)
void ExorcistMap::paintVerdict (juce::Graphics& g)
{
    const int st = verdict.state;
    const juce::Colour hc = st == vAllClean ? cleanColour() : (st == vHaunted ? skc::rust : (st == vRemain ? juce::Colour (0xffe6a24a) : skc::dim));
    g.setColour (hc);
    g.setFont (grimoire::on() ? grimoire::display (17.0f) : skc::title (13.5f));
    g.drawText (verdict.headline, 222, 94, 280, 24, juce::Justification::centredLeft, false);
    if (st >= 0)
    {
        g.setColour (skc::dim);
        g.setFont (skc::sans (9.5f));
        g.drawText (juce::String (verdict.found) + " found, " + juce::String (verdict.remaining) + " left", 480, 98, 156, 16, juce::Justification::centredRight, false);
    }
    else
    {
        g.setColour (skc::dim);
        g.setFont (grimoire::on() ? grimoire::italic (12.0f) : skc::sans (10.0f));
        g.drawText ("it needs about 3 seconds of your take", 420, 98, 216, 16, juce::Justification::centredRight, false);
    }
    g.setColour (skc::line.withAlpha (0.6f));
    g.fillRect (222.0f, 119.0f, 414.0f, 1.0f);

    if (st == vAllClean || st == vListening) return;
    for (int i = 0; i < verdict.n; ++i)
    {
        const auto& l = verdict.line[i];
        const float y = 122.0f + (float) i * 17.0f;
        diamond (g, 229.0f, y + 8.0f, 3.6f, kindColour (l.kind), true);
        g.setColour (skc::text);
        g.setFont (skc::sans (10.5f));
        const int w = l.nFix > 0 ? 268 : 400;
        g.drawFittedText (l.text, { 240, (int) y, w, 16 }, juce::Justification::centredLeft, 1, 0.72f);
    }
}

//==============================================================================
void ExorcistGear::paintButton (juce::Graphics& g, bool over, bool down)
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
    using PBase = sk::SkProcessorBase;

    float nrm (PBase& p, int idx)
    {
        const auto& in = p.info (idx);
        return juce::jlimit (0.0f, 1.0f, (p.getParam (idx) - in.lo) / (in.hi - in.lo));
    }
    float hsh (int i, float seed) { const float v = std::sin ((float) i * 12.9898f + seed) * 43758.5453f; return v - std::floor (v); }

    // The small pictures at the top of the cards (viewBox 150 x 46). Each follows every parameter on its card;
    // deterministic (a fixed hash, no random state).
    void drawArt (int which, juce::Graphics& g, juce::Rectangle<float> box, PBase& p)
    {
        const float s = box.getHeight() / 46.0f;
        g.addTransform (juce::AffineTransform::scale (s).translated (box.getCentreX() - 75.0f * s, box.getY()));
        const auto gld = skc::brass, dimC = skc::dim;
        const float dashes[] = { 3.0f, 3.0f };

        switch (which)
        {
            case 0:   // the hum: the mains and its harmonics as a comb; Depth cuts the notched ones, the rest stand
            {
                const float depth = nrm (p, pHumDepth);
                const int nh = juce::jlimit (1, 8, juce::roundToInt (p.getParam (pHumHarmonics)));
                const int mains = juce::roundToInt (p.getParam (pHumMains));
                for (int k = 0; k < 8; ++k)
                {
                    const float x = 14.0f + (float) k * 17.0f, h0 = 32.0f * (1.0f - 0.1f * (float) k);
                    if (k < nh)
                    {
                        const float h = h0 * (1.0f - 0.94f * depth);
                        g.setColour (dimC.withAlpha (0.45f));
                        g.drawDashedLine (juce::Line<float> (x, 44.0f, x, 44.0f - h0), dashes, 2, 1.0f);
                        g.setColour (gld);
                        g.drawLine (x, 44.0f, x, 44.0f - juce::jmax (1.5f, h), 2.4f);
                        g.setColour (skc::spark.withAlpha (depth > 0.05f ? 0.9f : 0.0f));
                        g.fillEllipse (x - 2.0f, 42.0f - 0.0f, 4.0f, 4.0f);
                    }
                    else
                    {
                        g.setColour (dimC.withAlpha (0.8f));
                        g.drawLine (x, 44.0f, x, 44.0f - h0, 2.0f);
                    }
                }
                g.setColour (skc::dim);
                g.setFont (skc::sans (8.5f, true));
                g.drawText (mains == 0 ? "AUTO" : (mains == 1 ? "50 Hz" : "60 Hz"), juce::Rectangle<float> (80.0f, 0.0f, 46.0f, 11.0f), juce::Justification::centredRight, false);
                break;
            }
            case 1:   // the hiss: grain along the foot; Reduce and Floor wear it down, Keep air lets the top shimmer stay
            {
                const float red = nrm (p, pHissReduce), fl = nrm (p, pHissFloor), air = nrm (p, pKeepAir);
                const float f = red * (0.25f + 0.75f * fl);
                juce::Path v;
                for (float x = 10.0f; x <= 140.0f; x += 2.0f)
                {
                    const float y = 30.0f - 17.0f * std::exp (-std::pow ((x - 52.0f) / 26.0f, 2.0f)) - 5.0f * std::exp (-std::pow ((x - 95.0f) / 14.0f, 2.0f));
                    if (x == 10.0f) v.startNewSubPath (x, y); else v.lineTo (x, y);
                }
                g.setColour (gld);
                g.strokePath (v, juce::PathStrokeType (1.3f));
                for (int i = 0; i < 44; ++i)
                {
                    const float x = 10.0f + 3.0f * (float) i;
                    const float keep = x > 100.0f ? 1.0f - f * (1.0f - air) : 1.0f - f;
                    const float h = 3.0f + 9.0f * hsh (i, 4.0f);
                    g.setColour ((x > 100.0f ? skc::spark : dimC).withAlpha (0.75f));
                    g.fillRect (x, 44.0f - juce::jmax (0.6f, h * keep), 1.6f, juce::jmax (0.6f, h * keep));
                }
                g.setColour (skc::spark.withAlpha (0.1f + 0.35f * air));
                g.fillRoundedRectangle (104.0f, 6.0f, 36.0f, 6.0f, 3.0f);
                break;
            }
            case 2:   // the breath: a voiced phrase, a breath after it (Reduce shrinks it, Natural leaves a trace), clicks that Mouth clicks removes
            {
                const float red = nrm (p, pBreathReduce), mc = nrm (p, pMouthClicks);
                const bool nat = p.getParam (pBreathNatural) > 0.5f;
                for (int i = 0; i < 12; ++i)
                {
                    const float h = 5.0f + 15.0f * hsh (i, 2.0f);
                    g.setColour (gld.withAlpha (0.8f));
                    g.fillRect (10.0f + 3.2f * (float) i, 36.0f - h * 0.5f, 2.2f, h);
                }
                const float full = 12.0f, h = full * (1.0f - 0.95f * red) + (nat ? 1.8f * red : 0.0f);
                g.setColour (kindColour (kBreaths).withAlpha (0.25f));
                g.drawDashedLine (juce::Line<float> (52.0f, 36.0f - full * 0.5f, 100.0f, 36.0f - full * 0.5f), dashes, 2, 1.0f);
                for (int i = 0; i < 16; ++i)
                {
                    const float hh = h * (0.5f + 0.5f * hsh (i, 7.0f));
                    g.setColour (kindColour (kBreaths).withAlpha (0.85f));
                    g.fillRect (52.0f + 3.0f * (float) i, 36.0f - hh * 0.5f, 2.0f, juce::jmax (1.0f, hh));
                }
                for (int i = 0; i < 3; ++i)
                {
                    const float x = 110.0f + 14.0f * (float) i, hh = 22.0f * (1.0f - 0.95f * mc);
                    g.setColour (kindColour (kClicks).withAlpha (0.25f));
                    g.drawLine (x, 36.0f, x, 14.0f, 1.0f);
                    g.setColour (kindColour (kClicks));
                    g.drawLine (x, 36.0f, x, 36.0f - juce::jmax (1.0f, hh), 1.8f);
                }
                g.setColour (skc::line);
                g.drawLine (8.0f, 36.5f, 142.0f, 36.5f, 1.0f);
                break;
            }
            case 3:   // the teeth: a plosive hump low and a harsh S peak high; each shrinks with its amount
            {
                const float es = nrm (p, pDeEss), pl = nrm (p, pDePlosive);
                auto curve = [&] (float amount, auto shape, juce::Colour c)
                {
                    juce::Path orig, now;
                    for (float x = 8.0f; x <= 142.0f; x += 2.0f)
                    {
                        const float a = shape (x);
                        const float y0 = 44.0f - a, y1 = 44.0f - a * (1.0f - 0.85f * amount);
                        if (x == 8.0f) { orig.startNewSubPath (x, y0); now.startNewSubPath (x, y1); } else { orig.lineTo (x, y0); now.lineTo (x, y1); }
                    }
                    juce::Path d;
                    juce::PathStrokeType (1.0f).createDashedStroke (d, orig, dashes, 2);
                    g.setColour (c.withAlpha (0.4f));
                    g.fillPath (d);
                    g.setColour (c);
                    g.strokePath (now, juce::PathStrokeType (1.6f));
                };
                auto base = [] (float x) { return 6.0f + 6.0f * std::exp (-std::pow ((x - 70.0f) / 40.0f, 2.0f)); };
                curve (pl, [&] (float x) { return base (x) + 26.0f * std::exp (-std::pow ((x - 24.0f) / 11.0f, 2.0f)); }, kindColour (kPlosives));
                curve (es, [&] (float x) { return base (x) + 24.0f * std::exp (-std::pow ((x - 112.0f) / 10.0f, 2.0f)); }, kindColour (kHarshS));
                g.setColour (skc::line);
                g.drawLine (8.0f, 44.5f, 142.0f, 44.5f, 1.0f);
                break;
            }
            case 4:   // the room: a hit and its tail; Reduce shortens the tail, Early also takes the first reflections
            {
                const float red = nrm (p, pRoomReduce);
                const bool early = juce::roundToInt (p.getParam (pRoomMode)) == 1;
                g.setColour (skc::spark);
                g.fillRect (12.0f, 8.0f, 3.0f, 36.0f);
                const float L = 60.0f * (1.0f - 0.8f * red);
                for (int i = 0; i < 30; ++i)
                {
                    const float x = 22.0f + 4.0f * (float) i, t = x - 22.0f;
                    const float orig = 28.0f * std::exp (-t / 60.0f) * (0.6f + 0.4f * hsh (i, 5.0f));
                    const bool isEarly = t < 24.0f;
                    const float h = isEarly && ! early ? orig : orig * std::exp (-t / 60.0f * (60.0f / L - 1.0f)) * (isEarly ? 1.0f - 0.8f * red : 1.0f);
                    g.setColour (kindColour (kRoom).withAlpha (0.2f));
                    g.fillRect (x, 44.0f - orig, 2.2f, orig);
                    g.setColour (kindColour (kRoom).withAlpha (isEarly ? 1.0f : 0.8f));
                    g.fillRect (x, 44.0f - juce::jmax (0.6f, h), 2.2f, juce::jmax (0.6f, h));
                }
                g.setColour (skc::dim);
                g.setFont (skc::sans (8.5f, true));
                g.drawText (early ? "EARLY" : "TAIL", juce::Rectangle<float> (80.0f, 0.0f, 46.0f, 11.0f), juce::Justification::centredRight, false);
                break;
            }
            default:  // the voice: levels evened out, lifted by Output, held under the Ceiling
            {
                const float ev = nrm (p, pEvenOut), ce = nrm (p, pCeiling);
                const float outG = std::pow (10.0f, p.getParam (pOutput) / 20.0f);
                const float lid = 36.0f * (0.35f + 0.65f * ce);
                float mean = 0.0f;
                for (int i = 0; i < 12; ++i) mean += 8.0f + 24.0f * hsh (i, 9.0f);
                mean /= 12.0f;
                for (int i = 0; i < 12; ++i)
                {
                    const float h0 = 8.0f + 24.0f * hsh (i, 9.0f);
                    float h = (mean + (h0 - mean) * (1.0f - 0.85f * ev)) * outG;
                    const bool clipped = h > lid;
                    h = juce::jmin (h, lid);
                    g.setColour (dimC.withAlpha (0.3f));
                    g.fillRect (12.0f + 10.5f * (float) i, 44.0f - h0, 7.0f, 1.0f);
                    g.setColour (gld);
                    g.fillRect (12.0f + 10.5f * (float) i, 44.0f - h, 7.0f, h);
                    if (clipped) { g.setColour (skc::rust); g.fillRect (12.0f + 10.5f * (float) i, 44.0f - h, 7.0f, 2.0f); }
                }
                g.setColour (skc::rust.withAlpha (0.8f));
                g.drawDashedLine (juce::Line<float> (6.0f, 44.0f - lid, 144.0f, 44.0f - lid), dashes, 2, 1.0f);
                break;
            }
        }
    }

    // The gear's pop-up: the analysis commands and the dropped take.
    class SettingsPanel : public juce::Component
    {
    public:
        SettingsPanel (sk::SkProcessorBase& p, std::function<void()> forget, bool haveTake) : proc (p)
        {
            relearn.setTooltip ("Learn the noise afresh: use it when the room or the mic changed, on a stretch of the take with only noise (no voice).");
            relearn.onClick = [this] { proc.sendCommand (Dsp::cmdRelearnNoise); };
            reset.setTooltip ("Count from now: the counts, the take picture and the verdict start again.");
            reset.onClick = [this] { proc.sendCommand (Dsp::cmdResetAnalysis); };
            forgetBtn.setTooltip ("Forget the dropped take and its render.");
            forgetBtn.onClick = std::move (forget);
            forgetBtn.setEnabled (haveTake);
            int y = 30;
            for (auto* b : { &relearn, &reset, &forgetBtn })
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
        sk::SkProcessorBase& proc;
        sk::ui::TextButton relearn { "RELEARN NOISE" }, reset { "RESET ANALYSIS" }, forgetBtn { "FORGET DROPPED TAKE" };
    };
}

//==============================================================================
ExorcistEditor::ExorcistEditor (ExorcistProcessor& p)
    : Editor (p, { "Exo", "rcist", "voice and sound, cleansed of its hauntings",
                   "EXORCIST", "VOICE AND SFX CLEANUP", { "CLEANSE" }, sk::ui::Emblem::ghost, 3, "BOOK IV", 4, 6 }),
      map (p)
{
    setMap (map);
    setTightRows();   // the last card holds a dial and three rows

    // ---- the plate: the voice type list, Listen, the gear (the rest is the map's own painting)
    {
        auto cg = std::make_unique<sk::ui::ChoiceGrid> (proc, pVoiceType, 1);
        cg->setListStyle (true);
        plate (std::move (cg), { 650, 22, 176, 122 });
    }
    plate (std::make_unique<sk::ui::ToggleRow> (proc, pListen, "Listen: what I removed"), { 656, 146, 188, 18 });
    {
        // CLEAR: forget what it has heard (counts, take picture, verdict) and the dropped take with its render
        auto cb = std::make_unique<sk::ui::TextButton> ("CLEAR");
        cb->setTooltip ("Start again: clears what Exorcist has heard (the counts, the take picture and the verdict) and forgets a dropped take and its render. Your settings stay.");
        cb->onClick = [this] { proc.sendCommand (Dsp::cmdResetAnalysis); map.forgetTake(); };
        clear = plate (std::move (cb), { 656, 164, 188, 18 });
        map.onNote = [this] { placeClear(); };
    }
    {
        auto gb = std::make_unique<ExorcistGear>();
        gb->onClick = [this] { openSettings(); };
        gear = plate (std::move (gb), { 830, 5, 22, 22 });
    }

    auto art = [this] (int which)
    {
        return std::function<void (juce::Graphics&, juce::Rectangle<float>)> ([this, which] (juce::Graphics& g, juce::Rectangle<float> box)
                                                                               { drawArt (which, g, box, proc); });
    };

    // ---- the row of six cards
    wideCard (0, "THE HUM", "mains and its harmonics", art (0));
    dial (0, pHumDepth, "Hum depth", 46);
    row (0, pHumMains);
    row (0, pHumHarmonics, "Harmonics");

    wideCard (0, "THE HISS", "the noise floor", art (1));
    dial (0, pHissReduce, "Hiss reduce", 46);
    row (0, pHissFloor);
    row (0, pKeepAir);

    wideCard (0, "THE BREATH", "breaths and clicks", art (2));
    dial (0, pBreathReduce, "Breath reduce", 46);
    row (0, pMouthClicks, "Clicks");
    toggle (0, pBreathNatural);

    wideCard (0, "THE TEETH", "harsh S and pops", art (3));
    dial (0, pDeEss, "De-ess", 46);
    dial (0, pDePlosive, "De-plosive", 46);

    wideCard (0, "THE ROOM", "the tail of the room", art (4));
    dial (0, pRoomReduce, "Room reduce", 46);
    choices (0, pRoomMode, 2);

    wideCard (0, "THE VOICE", "level, and out", art (5));
    dial (0, pStrength, "Strength", 46);
    row (0, pEvenOut, "Even-out");
    row (0, pOutput);
    row (0, pCeiling);

    enableLightMode();   // the light mode key (SkLight.h)
    finish();
}

// CLEAR gives up the left of its line while the dropped file's name (or what went wrong with it) stands there
void ExorcistEditor::placeClear()
{
    if (clear != nullptr) clear->setBounds (map.hasNote() ? 794 : 656, 164, map.hasNote() ? 50 : 188, 18);
}

void ExorcistEditor::openSettings()
{
    if (gear != nullptr)
        popup.open (std::make_unique<SettingsPanel> (proc, [this] { map.forgetTake(); }, map.hasTake()), getLocalArea (gear, gear->getLocalBounds()), this);
}

void ExorcistEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    const double sr = proc.getSampleRate();
    const double ms = sr > 0.0 ? 1000.0 * proc.getLatencySamples() / sr : 0.0;
    labels.add ("LATENCY");   values.add (juce::String (ms, 1) + " ms");
    const auto& v = map.currentView();
    labels.add ("FLOOR");
    values.add (map.hasView() && v.floorInDb > -100.0f ? juce::String (juce::roundToInt (v.floorInDb)) + " > " + juce::String (juce::roundToInt (v.floorOutDb)) + " dB" : juce::String ("-"));
    rightLabel = "VOICE";
    rightValue = fmt (pVoiceType);
}
