#include "GradientEditor.h"
#include <algorithm>
#include <cmath>

using namespace grd;

namespace
{
    const juce::Colour kAmber (0xffe79a3c), kPale (0xffffe7b8);

    // the ladder's colours, cold to hot
    juce::Colour heat (float x)
    {
        static const juce::Colour c[6] = { juce::Colour (0xff3b4fa8), juce::Colour (0xff6a4fb0), juce::Colour (0xffa8487f), juce::Colour (0xffd9553f), juce::Colour (0xfff0943a), juce::Colour (0xffffdc8a) };
        const float u = juce::jlimit (0.0f, 1.0f, x) * 5.0f; const int i = juce::jmin (4, (int) u);
        return c[i].interpolatedWith (c[i + 1], u - (float) i);
    }

    // a card that is heard: the solid fill and the dark words of a chosen key (its screen is dark in both looks)
    juce::Colour lit() { return juce::Colour (sk::gm::screenTheme().fill); }
    juce::Colour litInk() { return juce::Colour (sk::gm::screenTheme().fillInk); }

    void gradientPalette()
    {
        sk::rite2::slate (kAmber, kPale, juce::Colour (0xffffb45a), juce::Colour (0xff090a10));
    }

    // the mark beside the title: a stair that becomes a slope
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
       #ifdef SK_GRIMOIRE
    {
        const auto m = r.getCentre();
        const auto a = sk::rite::pal().accent, k = sk::gm::ink();
        for (int i = 0; i < 3; ++i) { g.setColour (i == 2 ? a : k); g.fillRoundedRectangle (m.x - 5.5f + 4.5f * (float) i, m.y + 5.5f - 4.0f * (float) (i + 1), 2.0f, 4.0f * (float) (i + 1), 1.0f); }
        return;
    }
       #endif
        g.setColour (c);
        const float x = r.getX(), b = r.getBottom(), w = r.getWidth(), h = r.getHeight();
        juce::Path p;
        p.startNewSubPath (x, b); p.lineTo (x + w * 0.25f, b); p.lineTo (x + w * 0.25f, b - h * 0.28f); p.lineTo (x + w * 0.5f, b - h * 0.28f); p.lineTo (x + w * 0.5f, b - h * 0.5f);
        p.lineTo (x + w, b - h);
        g.strokePath (p, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.fillEllipse (x + w - 2.0f, b - h - 1.0f, 4.0f, 4.0f);
    }

    const char* const kAbout =
        "Gradient turns two to five sounds into a ladder of intensity for a game: an engine from idle to redline, a small fire to a big one, a charge that builds.\n\n"
        "Drop them on the tiles from the lowest to the highest (or arm the input and record). It reads each one's pitch, cuts them all to loops of exactly the same length, lines up every harmonic, levels them, and makes the steps that are missing in between. Then nothing beats, cancels or dips while the game moves from one to the next.\n\n"
        "Turn Intensity, or drag on the ladder. It plays with your DAW, or press PLAY. BEFORE lets you hear the plain files crossfaded, for comparison. Swell, Brighten, Grit and Rise shape what happens on the way up; with a single sound they make the whole ladder.\n\n"
        "Glide is for engines: one pitch curve carries all the loops together. Match moves every layer to one pitch (magic, machines). Keep leaves the pitches alone (fire, wind, crowds).\n\n"
        "DRAG THE LOOPS gives you the set. SAVE SET also writes a text file with the crossfade ranges, their shapes and the pitch curve, to rebuild the blend in Wwise or FMOD.\n\n"
        "If a tile shows a pitch an octave off, set it right in the tile's menu.";

    // decode a file in stereo: the first second of a long one is skipped, silence before the sound too; R stays empty for a mono file
    bool decode (const juce::File& file, double maxSeconds, std::vector<float>& L, std::vector<float>& R, double& rate, float& peak, juce::String& error)
    {
        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (file));
        if (reader == nullptr) { error = "That file isn't an audio format I can read"; return false; }
        rate = reader->sampleRate;
        if (rate < 1000.0 || reader->lengthInSamples < (juce::int64) (0.1 * rate)) { error = "That file is too short"; return false; }
        const auto want = (juce::int64) ((maxSeconds + 1.0) * rate);
        const juce::int64 from = juce::jlimit ((juce::int64) 0, (juce::int64) rate, reader->lengthInSamples - want);
        const int n = (int) juce::jmin (reader->lengthInSamples - from, want), chans = (int) juce::jlimit (1u, 2u, reader->numChannels);
        juce::AudioBuffer<float> buf (2, n);
        buf.clear();
        reader->read (&buf, 0, n, from, true, chans > 1);
        peak = juce::jmax (buf.getMagnitude (0, 0, n), chans > 1 ? buf.getMagnitude (1, 0, n) : 0.0f);
        if (peak < 1.0e-5f) { error = "That file is silent"; return false; }
        auto loud = [&] (int i) { return juce::jmax (std::abs (buf.getSample (0, i)), chans > 1 ? std::abs (buf.getSample (1, i)) : 0.0f) > peak * 0.003f; };
        int a = 0, b = n;
        while (a < n - 1 && ! loud (a)) ++a;
        while (b > a + 1 && ! loud (b - 1)) --b;
        b = juce::jmin (b, a + (int) (maxSeconds * rate));
        if (b - a < (int) (0.1 * rate)) { error = "That file is too short"; return false; }
        L.assign (buf.getReadPointer (0) + a, buf.getReadPointer (0) + b);
        R.clear();
        if (chans > 1 && ! std::equal (L.begin(), L.end(), buf.getReadPointer (1) + a)) R.assign (buf.getReadPointer (1) + a, buf.getReadPointer (1) + b);
        return true;
    }

    // 24-bit stereo, with the loop points in the file
    bool writeLoop (const juce::File& f, const std::vector<float>& L, const std::vector<float>& R, double sr, bool loop)
    {
        f.deleteFile();
        std::unique_ptr<juce::OutputStream> os (f.createOutputStream().release());
        if (os == nullptr) return false;
        juce::StringPairArray meta;
        if (loop)
        {
            meta.set ("MidiUnityNote", "60"); meta.set ("NumSampleLoops", "1"); meta.set ("Loop0Identifier", "0"); meta.set ("Loop0Type", "0");
            meta.set ("Loop0Start", "0"); meta.set ("Loop0End", juce::String ((int) L.size() - 1)); meta.set ("Loop0Fraction", "0"); meta.set ("Loop0PlayCount", "0");
        }
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), sr, 2, 24, meta, 0));
        if (w == nullptr) return false;
        os.release();
        const float* chans[2] = { L.data(), R.data() };
        return w->writeFromFloatArrays (chans, 2, (int) L.size());
    }

    juce::String pitchText (const LayerInfo& l)
    {
        if (l.pitched) return (l.hz < 100 ? juce::String (l.hz, 1) : juce::String (juce::roundToInt (l.hz))) + " Hz";
        return "NOISE";
    }
}

juce::AudioProcessorEditor* GradientTraits::createEditor (sk::SkProcessorBase& p)
{
    gradientPalette();
    return sk::rite2::makeEditor<GradientEditor> (static_cast<GradientProcessor&> (p));
}

//==============================================================================
GradientStage::GradientStage (GradientProcessor& p) : typed (p)
{
    ladder.gain.assign ((size_t) Player::kMaxLoops, 0.0);
    setTooltip ("Drop your sounds on the tiles, lowest first. The solid tile is the layer you hear, and its bar shows how much of the sound it is. Drag on the ladder to move the Intensity; drag a tile to change the order; its dots open a menu.");
}

void GradientStage::filesDropped (const juce::StringArray& files, int x, int y)
{
    dropping = false;
    juce::StringArray audio;
    for (auto& f : files) if (sk::render::isAudioFile (f)) audio.add (f);
    if (! audio.isEmpty() && onFiles) onFiles (tileAt ({ (float) x, (float) y }), audio);
}

void GradientStage::toIntensity (float x, bool begin)
{
    auto* p = typed.state->getParameter (kParams[pIntensity].id);
    if (p == nullptr) return;
    if (begin) p->beginChangeGesture();
    p->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, (x - plot().getX()) / plot().getWidth()));
}
void GradientStage::mouseDown (const juce::MouseEvent& e)
{
    held = tileAt (e.position); moving = false; grab = e.position; scrubbing = false;
    if (held >= 0)
    {
        const bool full = view.length[(size_t) held] > 0;
        if (e.mods.isPopupMenu() || (dots (held).contains (e.position))) { const int k = held; held = -1; if (onMenu) onMenu (k); }
        else if (! full) { const int k = held; held = -1; if (onBrowse) onBrowse (k); }
    }
    else if (e.position.y < 200.0f && ! e.mods.isPopupMenu()) { scrubbing = true; toIntensity (e.position.x, true); }
}
void GradientStage::mouseDrag (const juce::MouseEvent& e)
{
    if (scrubbing) toIntensity (e.position.x, false);
    else if (held >= 0) { if (e.position.getDistanceFrom (grab) > 6.0f) moving = true; grab = moving ? e.position : grab; }
}
void GradientStage::mouseUp (const juce::MouseEvent& e)
{
    if (scrubbing) { if (auto* p = typed.state->getParameter (kParams[pIntensity].id)) p->endChangeGesture(); }
    else if (held >= 0)
    {
        const int to = tileAt (e.position);
        if (moving) { if (to >= 0 && to != held && onMove) onMove (held, to); }
        else if (set != nullptr)
            for (auto& l : set->loops) if (l.layer == held && l.between <= 0) { typed.setParamFromUi (pIntensity, (float) (l.x * 100.0)); break; }   // a click goes to that layer
    }
    scrubbing = moving = false; held = -1;
}
void GradientStage::mouseMove (const juce::MouseEvent& e)
{
    hover = tileAt (e.position);
    setMouseCursor (hover >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::LeftRightResizeCursor);
}

// the spectrum along the ladder, one column for each step of the Intensity
void GradientStage::buildPicture()
{
    constexpr int W = 149, H = 92;
    picture = juce::Image (juce::Image::ARGB, W, H, true);
    if (set == nullptr || set->loops.empty()) return;
    const int n = (int) set->loops.size();
    juce::Random r (5);
    juce::Image::BitmapData d (picture, juce::Image::BitmapData::writeOnly);
    for (int x = 0; x < W; ++x)
    {
        const double u = (double) x / (W - 1);
        int i = 0; while (i < n - 2 && u > set->loops[(size_t) i + 1].x) ++i;
        double a = 1, b = 0;
        const auto& A = set->loops[(size_t) i]; const auto& B = set->loops[(size_t) juce::jmin (n - 1, i + 1)];
        if (n > 1) ladder.fade (*set, i, (u - A.x) / juce::jmax (1.0e-9, B.x - A.x), a, b);
        const float pa = (float) (a * a / (a * a + b * b)), lift = 0.62f + 0.38f * (float) u;
        const auto hot = heat ((float) u);
        for (int y = 0; y < H; ++y)
        {
            const float band = (float) (H - 1 - y) / (float) (H - 1) * (kBands - 1); const int k = juce::jmin (kBands - 2, (int) band); const float f = band - (float) k;
            auto at = [&] (const Loop& l) { return l.bands[(size_t) k] + (l.bands[(size_t) k + 1] - l.bands[(size_t) k]) * f; };
            float v = (at (A) * pa + at (B) * (1.0f - pa)) * lift;
            v = juce::jlimit (0.0f, 1.0f, v * v * 1.15f + 0.05f * (r.nextFloat() - 0.5f));
            d.setPixelColour (x, y, (v < 0.7f ? hot.withMultipliedBrightness (0.35f + 0.9f * v) : hot.interpolatedWith (juce::Colour (0xfffff6e0), (v - 0.7f) * 1.6f)).withAlpha (juce::jlimit (0.0f, 1.0f, v * 1.25f)));
        }
    }
}

void GradientStage::update()
{
    time += 1.0 / 30.0;
    const auto p = typed.values();
    const double was = view.x;
    if (typed.copyView (view)) haveView = true;
    if (view.steps != lastSteps) { lastSteps = view.steps; stale = 0; }
    else if (++stale > 15) { view.x = was + (p[pIntensity] / 100.0 - was) * 0.3; view.playing = false; }   // no audio is running: show where the Intensity stands
    for (int i = 0; i < kLayers; ++i) view.length[(size_t) i] = typed.layerLength (i);
    if (typed.settled()) marksFor = typed.soundsVersion();   // (asked before the set is fetched)
    set = typed.latestSet();
    ladder.params (p.data());
    juce::uint64 k = set != nullptr ? set->key : 0;
    k = k * 31u + (juce::uint64) std::lround (p[pOverlap]) * 7u + (juce::uint64) std::lround (p[pLaw]) + 1u;
    if (set != nullptr && ! set->loops.empty()) ladder.fit (*set);
    if (k != pictureKey) { pictureKey = k; buildPicture(); }

    // which layers are heard; none while the set is still made of other sounds than the tiles show
    heard = {};
    if (haveView && set != nullptr && ! set->loops.empty() && marksFor == typed.soundsVersion()) heard = heardAt (*set, ladder, view.x, view.before > 0.5f);
    for (int i = 0; i < kLayers; ++i) if (view.length[(size_t) i] == 0 || p[(size_t) (pMute1 + i)] > 0.5f || (view.recState != 0 && view.recSlot == i)) heard.layer[(size_t) i] = 0.0f;
    marks.next (heard.layer, view.playing);

    const float lvl = haveView && view.playing ? juce::jlimit (0.0f, 1.0f, view.level * 2.2f) : 0.0f, x = (float) view.x;
    glow += (lvl - glow) * 0.35f;
    const auto r = plot();
    int births = (int) (glow * (1.0f + 6.0f * x) + rnd.nextFloat());
    for (auto& s : sparks)
    {
        if (s.life <= 0.0f)
        {
            if (births <= 0 || glow < 0.03f) continue;
            --births;
            s = { r.getX() + x * r.getWidth() + 4.0f * (rnd.nextFloat() - 0.5f), r.getBottom() - rnd.nextFloat() * r.getHeight() * 0.8f, (rnd.nextFloat() - 0.5f) * (0.8f + 3.2f * x), -(0.4f + rnd.nextFloat() * (0.6f + 2.2f * x)), 1.0f, 1.0f + rnd.nextFloat() * (0.8f + 1.4f * x) };
        }
        s.x += s.vx; s.y += s.vy; s.vx *= 0.96f; s.life -= 0.035f;
        if (s.y < r.getY() + 2.0f || s.x < r.getX() + 2.0f || s.x > r.getRight() - 2.0f) s.life = 0.0f;
    }
}

void GradientStage::drawLadder (juce::Graphics& g)
{
    using sk::rite::mono;
    using sk::rite::cinzel;
    const auto& P = sk::rite::screenOrPal();
    const auto r = plot();
    const juce::Rectangle<float> pic = r.withTrimmedTop (16.0f).withTrimmedBottom (13.0f);
    const bool has = set != nullptr && ! set->loops.empty();
    bool any = false; for (int n : view.length) any = any || n > 0;
    const float before = haveView ? view.before : 0.0f;

    g.setColour (juce::Colour (0xff06070c)); g.fillRoundedRectangle (r, 6.0f);
    g.saveState();
    { juce::Path c; c.addRoundedRectangle (r, 6.0f); g.reduceClipRegion (c); }
    if (has)
    {
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.setOpacity (1.0f - 0.65f * before);
        g.drawImage (picture, pic);
        g.setOpacity (1.0f);
        const int n = (int) set->loops.size();
        // the crossfades: each loop's share, as a curve along the foot of the picture
        for (int i = 0; i < n; ++i)
        {
            const auto& l = set->loops[(size_t) i];
            juce::Path c; bool started = false;
            const double x0 = i > 0 ? set->loops[(size_t) i - 1].x : l.x, x1 = i + 1 < n ? set->loops[(size_t) i + 1].x : l.x;
            for (int k = 0; k <= 48; ++k)
            {
                const double x = x0 + (x1 - x0) * k / 48.0; double a = 1, b = 0;
                float v;
                if (x < l.x) { ladder.fade (*set, i - 1, (x - x0) / juce::jmax (1.0e-9, l.x - x0), a, b); v = (float) b; }
                else if (i + 1 < n) { ladder.fade (*set, i, (x - l.x) / juce::jmax (1.0e-9, x1 - l.x), a, b); v = (float) a; }
                else v = 1.0f;
                const juce::Point<float> pt (pic.getX() + (float) x * pic.getWidth(), pic.getBottom() - 2.0f - 46.0f * v);
                if (! started) { c.startNewSubPath (pt); started = true; } else c.lineTo (pt);
            }
            const bool made = l.between > 0;
            const float w = juce::jlimit (0.0f, 1.0f, 6.0f * (i == heard.loop ? heard.low : heard.loop >= 0 && i == heard.loop + 1 ? 1.0f - heard.low : 0.0f));   // heard now
            const auto col = heat ((float) l.x).brighter (0.5f).interpolatedWith (lit(), w);
            juce::Path area (c); area.lineTo (pic.getX() + (float) x1 * pic.getWidth(), pic.getBottom()); area.lineTo (pic.getX() + (float) x0 * pic.getWidth(), pic.getBottom()); area.closeSubPath();
            g.setColour (juce::Colour (0xff06070c).withAlpha (0.20f)); g.fillPath (area);
            const float a0 = made ? 0.45f : 0.95f, w0 = made ? 0.9f : 1.5f;
            g.setColour (col.withAlpha ((a0 + (0.95f - a0) * w) * (1.0f - 0.7f * before)));
            g.strokePath (c, juce::PathStrokeType (w0 + (2.2f - w0) * w));
        }
        // the pitch curve
        if (set->anyPitch && before < 0.5f)
        {
            double lo = 1.0e9, hi = 0;
            for (int k = 0; k <= 60; ++k) { const double v = ladder.rate (*set, k / 60.0); lo = juce::jmin (lo, v); hi = juce::jmax (hi, v); }
            if (hi > lo * 1.005)
            {
                const double span = juce::jmax (0.6, std::log2 (hi / lo));
                for (int k = 0; k <= 60; ++k)
                {
                    const float y = pic.getY() + 58.0f - 48.0f * (float) (std::log2 (ladder.rate (*set, k / 60.0) / lo) / span);
                    g.setColour (juce::Colour (0xffe9f2ff).withAlpha (0.75f)); g.fillEllipse (pic.getX() + pic.getWidth() * (float) k / 60.0f - 0.9f, y - 0.9f, 1.8f, 1.8f);
                }
            }
        }
        // a mark for each loop
        for (auto& l : set->loops)
        {
            const float x = juce::jlimit (r.getX() + 6.0f, r.getRight() - 6.0f, pic.getX() + (float) l.x * pic.getWidth()), y = r.getBottom() - 6.5f;
            g.setColour (heat ((float) l.x).brighter (0.3f));
            if (l.between > 0) g.drawEllipse (x - 2.0f, y - 2.0f, 4.0f, 4.0f, 1.0f);
            else { juce::Path q; q.addQuadrilateral (x, y - 4.0f, x + 4.0f, y, x, y + 4.0f, x - 4.0f, y); g.fillPath (q); }
        }
        // the layers that are heard: lit like their cards, with their number (of two marks of one sound, the nearer one)
        for (int k = 0; k < kLayers; ++k)
        {
            const float edge = marks.edge[(size_t) k], solid = marks.solid[(size_t) k];
            if (edge < 0.02f) continue;
            const Loop* at = nullptr;
            for (auto& l : set->loops) if (l.layer == k && l.between <= 0 && (at == nullptr || std::abs (l.x - view.x) < std::abs (at->x - view.x))) at = &l;
            if (at == nullptr) continue;
            const juce::Point<float> c (juce::jlimit (r.getX() + 9.0f, r.getRight() - 9.0f, pic.getX() + (float) at->x * pic.getWidth()), r.getBottom() - 7.1f);
            const juce::Colour dark (0xff06070c);
            g.setColour (dark.withAlpha (edge)); g.fillPath (sk::gm::diamondPath (c, 7.4f));
            g.setColour (lit().withAlpha (solid)); g.fillPath (sk::gm::diamondPath (c, 7.4f));
            g.setColour (lit().withAlpha (edge)); g.strokePath (sk::gm::diamondPath (c, 6.8f), juce::PathStrokeType (1.2f));
            g.setColour (lit().interpolatedWith (litInk(), solid).withAlpha (edge)); g.setFont (mono (8.1f, 0.0f));
            g.drawText (juce::String (k + 1), juce::Rectangle<float> (12.0f, 12.0f).withCentre (c), juce::Justification::centred, false);
        }
        // the playhead
        const float x = pic.getX() + (float) view.x * pic.getWidth();
        const auto hot = heat ((float) view.x).brighter (0.6f);
        g.setGradientFill (juce::ColourGradient (hot.withAlpha (0.14f + 0.5f * glow), x, 0.0f, hot.withAlpha (0.0f), x + 22.0f + 16.0f * glow, 0.0f, false)); g.fillRect (x, pic.getY(), 40.0f, pic.getHeight());
        g.setGradientFill (juce::ColourGradient (hot.withAlpha (0.14f + 0.5f * glow), x, 0.0f, hot.withAlpha (0.0f), x - 22.0f - 16.0f * glow, 0.0f, false)); g.fillRect (x - 40.0f, pic.getY(), 40.0f, pic.getHeight());
        g.setColour (juce::Colours::white.withAlpha (0.9f)); g.fillRect (x - 0.75f, pic.getY(), 1.5f, pic.getHeight());
        for (auto& s : sparks) if (s.life > 0.0f) { g.setColour (hot.withAlpha (s.life * 0.9f)); g.fillEllipse (s.x, s.y, s.size, s.size); }
    }
    // the line on top: where it is, what is heard there
    g.setFont (mono (9.5f, 0.03f));
    g.setColour (P.ink);
    const auto top = r.withHeight (16.0f).reduced (7.0f, 0.0f);
    if (has)
    {
        juce::String s = juce::String (juce::roundToInt (view.x * 100.0)) + " %";
        int i = 0; const int n = (int) set->loops.size(); while (i < n - 1 && view.x > 0.5 * (set->loops[(size_t) i].x + set->loops[(size_t) i + 1].x)) ++i;
        if (before < 0.5f && set->loops[(size_t) i].hz > 0) s << "   " << juce::String ((set->mode == modeKeep ? set->loops[(size_t) i].hz : set->refHz * set->rateAt (view.x)) * std::pow (2.0, ladder.rise * view.x / 12.0), 1) << " Hz";
        g.drawText (s, top, juce::Justification::centredLeft, false);
        g.setColour (before > 0.5f ? juce::Colour (0xffff8f7a) : P.dim);
        g.drawText (before > 0.5f ? "BEFORE: THE PLAIN FILES" : juce::String (n) + " LOOPS OF " + juce::String (set->length / set->sr, 1) + " S", top, juce::Justification::centredRight, false);
    }
    else if (! any)
    {
        // an empty ladder: faint steps, and what to do
        for (int k = 0; k < 5; ++k)
        {
            const float h = 24.0f + 27.0f * (float) k;
            const juce::Rectangle<float> b (r.getX() + 8.0f + 57.0f * (float) k, r.getBottom() - 8.0f - h, 54.0f, h);
            const auto c = heat ((float) k / 4.0f);
            g.setGradientFill (juce::ColourGradient (c.withAlpha (0.42f + 0.06f * std::sin ((float) time * 1.4f + (float) k)), 0.0f, b.getY(), c.withAlpha (0.04f), 0.0f, b.getBottom(), false));
            g.fillRect (b); g.setColour (c.withAlpha (0.8f)); g.fillRect (b.withHeight (1.2f));
        }
        g.setColour (P.ink); g.setFont (cinzel (13.0f).withExtraKerningFactor (0.14f));
        g.drawText ("DROP 2 TO 5 SOUNDS", r.withTrimmedLeft (14.0f).withTrimmedTop (16.0f).withHeight (20.0f), juce::Justification::centredLeft, false);
        g.setColour (P.dim); g.setFont (mono (9.5f));
        g.drawText ("the lowest intensity first", r.withTrimmedLeft (14.0f).withTrimmedTop (36.0f).withHeight (14.0f), juce::Justification::centredLeft, false);
    }
    if (any && ! typed.settled())
    {
        const juce::Rectangle<float> bar (r.getX() + 1.0f, r.getY() + 15.0f, r.getWidth() - 2.0f, 2.0f);
        g.setColour (P.line); g.fillRect (bar);
        g.setColour (kAmber); g.fillRect (bar.withWidth (bar.getWidth() * juce::jlimit (0.02f, 1.0f, typed.progress())));
        if (! has) { g.setColour (P.ink); g.setFont (cinzel (12.0f).withExtraKerningFactor (0.14f)); g.drawText ("LISTENING TO YOUR SOUNDS", r, juce::Justification::centred, false); }
    }
    else if (any && ! has) { g.setColour (P.dim); g.setFont (cinzel (12.0f).withExtraKerningFactor (0.14f)); g.drawText ("EVERY LAYER IS MUTED", r, juce::Justification::centred, false); }
    g.restoreState();
    g.setColour (P.line); g.drawRoundedRectangle (r, 6.0f, 1.0f);
}

void GradientStage::drawTile (juce::Graphics& g, int k)
{
    using sk::rite::mono;
    using sk::rite::cinzel;
    const auto& P = sk::rite::screenOrPal();
    auto r = tile (k);
    const bool full = view.length[(size_t) k] > 0, muted = param (pMute1 + k) > 0.5f, rec = haveView && view.recState != 0 && view.recSlot == k;
    const bool target = (dropping && dropAt == k) || (moving && held != k && tileAt (grab) == k);
    // its colour is its place on the ladder
    float at = (float) k / (float) (kLayers - 1); bool placed = false;
    if (set != nullptr) for (auto& l : set->loops) if (l.layer == k && l.between <= 0) { at = (float) l.x; placed = true; if (set->order.size() > 1) break; }
    if (set != nullptr && set->order.size() == 1 && placed) at = 0.5f;
    const auto col = heat (at);
    if (moving && held == k) r = r.translated (juce::jlimit (-r.getX(), 314.0f - r.getRight(), grab.x - r.getCentreX()), 0.0f);

    // what is heard of it: the outline, the bar, and the solid fill (0..1 each, eased)
    const bool plain = rec || target || ! full;
    const float edge = plain ? 0.0f : marks.edge[(size_t) k], solid = plain ? 0.0f : marks.solid[(size_t) k], share = marks.bar[(size_t) k];
    const float strong = marks.lead < 0 ? 1.0f : 0.8f + 0.2f * edge;     // the words of the others step back
    auto words = [solid, strong] (juce::Colour c, float a = 1.0f, float onLit = 1.0f) { return c.interpolatedWith (litInk().withAlpha (onLit), solid).withMultipliedAlpha (a * strong); };
    const auto card = r.withTop (r.getY() - 4.0f * solid).expanded (solid, 0.0f);

    g.setColour (juce::Colour (0xff0f1119)); g.fillRoundedRectangle (card, 5.0f);
    if (full && ! muted) { g.setGradientFill (juce::ColourGradient (col.withAlpha (0.10f + 0.28f * edge), 0.0f, r.getY(), col.withAlpha (0.03f), 0.0f, r.getBottom(), false)); g.fillRoundedRectangle (card, 5.0f); }
    if (solid > 0.0f) { g.setColour (lit().withAlpha (solid)); g.fillRoundedRectangle (card, 5.0f); }
    g.setColour (rec ? juce::Colour (0xffff5a4a) : target ? kAmber : full ? col.withAlpha (muted ? 0.25f : 0.5f).interpolatedWith (lit(), edge) : (hover == k ? P.line.brighter (0.4f) : P.line));
    g.drawRoundedRectangle (card.reduced (0.5f), 5.0f, target || rec ? 1.8f : 1.0f + (view.playing ? 0.4f : 0.9f) * edge);
    // the number and the menu's dots
    g.setColour (full ? col.brighter (0.8f).interpolatedWith (P.ink, edge).interpolatedWith (litInk(), solid) : P.dim); g.setFont (cinzel (10.5f));
    g.drawText (juce::String (k + 1), r.reduced (6.0f, 2.0f).withHeight (12.0f), juce::Justification::centredLeft, false);
    g.setColour ((hover == k ? P.ink : P.dim).interpolatedWith (litInk(), solid));
    for (int i = 0; i < 3; ++i) g.fillEllipse (r.getRight() - 15.0f + 4.0f * (float) i, r.getY() + 7.5f, 1.9f, 1.9f);

    const auto body = r.withTrimmedTop (15.0f).reduced (3.0f, 1.0f);
    if (rec)
    {
        g.setColour (juce::Colour (0xffff5a4a).withAlpha (view.recState == 1 ? 0.6f + 0.4f * std::sin ((float) time * 6.0f) : 1.0f));
        g.setFont (mono (9.5f)); g.drawText (view.recState == 1 ? "ARMED" : "REC", body.withHeight (20.0f), juce::Justification::centred, false);
        g.setColour (P.dim); g.setFont (mono (8.5f)); g.drawFittedText (view.recState == 1 ? "make your sound" : juce::String (view.recProgress * (float) Dsp::kMaxSeconds, 1) + " s", body.withTrimmedTop (20.0f).toNearestInt(), juce::Justification::centredTop, 2);
        return;
    }
    if (! full)
    {
        g.setColour (P.dim.withAlpha (hover == k ? 1.0f : 0.8f)); g.setFont (mono (8.5f));
        g.drawFittedText (k == 0 ? "lowest\ndrop / click" : "drop / click", body.toNearestInt(), juce::Justification::centred, 2);
        return;
    }
    // the foot: its colour, or the bar for how much of the sound it is
    if (! muted)
    {
        const juce::Rectangle<float> foot (r.getX() + 5.0f, r.getBottom() - 5.0f, r.getWidth() - 10.0f, 3.0f);
        const float bar = view.playing ? edge : 0.0f;
        g.setColour (col.withAlpha (0.55f * (1.0f - bar))); g.fillRect (foot.reduced (0.0f, 1.0f));
        g.setColour (words (P.ink).withAlpha (0.22f * bar)); g.fillRoundedRectangle (foot, 1.5f);
        if (share > 0.005f) { g.setColour (words (lit()).withAlpha (bar)); g.fillRoundedRectangle (foot.withWidth (juce::jmax (3.0f, foot.getWidth() * share)), 1.5f); }
    }
    const auto name = typed.layerName (k);
    g.setColour (words (P.ink, muted ? 0.65f : 1.0f)); g.setFont (mono (8.5f, 0.0f));
    g.drawFittedText (name.isNotEmpty() ? name.replaceCharacter ('_', ' ') : "Layer " + juce::String (k + 1), body.withHeight (22.0f).toNearestInt(), juce::Justification::centred, 2, 0.8f);
    g.setFont (mono (9.0f, 0.0f));
    if (muted) { g.setColour (P.dim); g.drawText ("MUTED", body.withTrimmedTop (22.5f).withHeight (12.0f), juce::Justification::centred, false); }
    else if (set != nullptr && set->layers[(size_t) k].used)
    {
        g.setColour (words (col.brighter (0.7f)));
        g.drawText (pitchText (set->layers[(size_t) k]), body.withTrimmedTop (22.5f).withHeight (12.0f), juce::Justification::centred, false);
        const float lv = param (pLevel1 + k);
        g.setColour (words (P.dim, 1.0f, 0.8f)); g.setFont (mono (8.0f, 0.0f));
        g.drawText (std::abs (lv) > 0.05f ? (lv > 0 ? "+" : "") + juce::String (lv, 1) + " dB" : juce::String (set->layers[(size_t) k].seconds, 1) + " s", body.withTrimmedTop (33.8f).withHeight (11.0f), juce::Justification::centred, false);
    }
}

void GradientStage::paint (juce::Graphics& g)
{
    sk::rite2::drawWell (g, getLocalBounds().toFloat());
    drawLadder (g);
    for (int k = 0; k < kLayers; ++k) if (! (moving && held == k)) drawTile (g, k);
    if (moving && held >= 0) drawTile (g, held);
}

//==============================================================================
GradientExport::~GradientExport()
{
    renderer.stop();
    const juce::ScopedLock sl (session->lock);
    for (auto& path : session->written) if (! session->kept.contains (path)) juce::File (path).deleteRecursively();
}

// the set is called after its lowest layer
juce::String GradientExport::baseName() const
{
    juce::String n;
    if (const auto s = proc.latestSet(); s != nullptr && ! s->order.empty()) n = proc.layerName (s->order[0]);
    n = juce::File::createLegalFileName (n).replaceCharacters (" .", "__").substring (0, 40);
    return n.isNotEmpty() ? n : juce::String ("Gradient");
}

void GradientExport::poll (const std::shared_ptr<const Set>& set)
{
    const auto p = proc.values();
    juce::uint64 h = 1469598103934665603ull;
    auto mix = [&h] (juce::uint64 v) { h = (h ^ v) * 1099511628211ull; h ^= h >> 31; };
    mix (set != nullptr ? set->key : 0);
    for (int i : { (int) pRise, (int) pSwell, (int) pEven, (int) pOverlap, (int) pLaw, (int) pOutput, (int) pSweep, (int) pSweepFile, (int) pLevel1, (int) pLevel2, (int) pLevel3, (int) pLevel4, (int) pLevel5 }) mix ((juce::uint64) (juce::int64) std::lround (p[(size_t) i] * 100.0f));
    mix ((juce::uint64) baseName().hashCode64());
    if (h != last) { last = h; dirty = true; quiet = 0; }
    else ++quiet;
    if (! dirty || quiet < 24 || ! proc.settled()) return;             // most of a second after the last change
    dirty = false;
    if (set == nullptr || set->loops.empty()) { const juce::ScopedLock sl (session->lock); session->latest.clear(); return; }

    auto sess = session;
    const auto base = baseName();
    const auto dir = sk::render::renderFolder ("Gradient").getChildFile (base + "_" + juce::Time::getCurrentTime().formatted ("%m%d_%H%M%S") + "_" + juce::String (++count));
    renderer.request ([set, p, sess, base, dir] (juce::File& outFile, const std::atomic<bool>& cancel)
    {
        Ladder ld; ld.gain.assign ((size_t) Player::kMaxLoops, 0.0); ld.params (p.data()); ld.fit (*set);
        if (! dir.createDirectory()) return false;
        std::vector<juce::File> files; std::vector<std::string> names;
        std::vector<float> L, R;
        bool ok = true;
        for (int i = 0; ok && i < (int) set->loops.size(); ++i)
        {
            renderLoop (*set, ld, i, L, R);
            files.push_back (dir.getChildFile (base + "_" + juce::String (loopName (set->loops[(size_t) i])) + ".wav"));
            names.push_back (files.back().getFileName().toStdString());
            ok = ! cancel.load() && writeLoop (files.back(), L, R, set->sr, true);
        }
        juce::String sweep;
        if (ok && p[pSweepFile] > 0.5f)
        {
            const double secs = p[pSweep] > 0.25f ? juce::jmax (4.0f, p[pSweep]) : 12.0;
            files.push_back (dir.getChildFile (base + "_Sweep.wav")); sweep = files.back().getFileName();
            ok = renderSweep (*set, ld, secs, L, R, &cancel) && writeLoop (files.back(), L, R, set->sr, false);
        }
        ok = ok && dir.getChildFile (base + "_Blend.txt").replaceWithText (juce::String (notes (*set, ld, base.toStdString(), names, sweep.toStdString())), false, false, nullptr);
        if (! ok) { dir.deleteRecursively(); return false; }
        outFile = files[0];
        const juce::ScopedLock sl (sess->lock);
        sess->latest = files;
        sess->written.add (dir.getFullPathName());
        while (sess->written.size() > 2)
        {
            if (! sess->kept.contains (sess->written[0])) juce::File (sess->written[0]).deleteRecursively();
            sess->written.remove (0);
        }
        return true;
    });
}

int GradientExport::copyTo (const juce::File& dir)
{
    const auto from = folder();
    int n = 0;
    if (from != juce::File()) for (auto& f : from.findChildFiles (juce::File::findFiles, false)) if (f.copyFileTo (dir.getChildFile (f.getFileName()))) ++n;
    return n;
}

//==============================================================================
GradientEditor::GradientEditor (GradientProcessor& p)
    : Editor (p, { "Gradient", kAbout, drawMark, "one smooth ramp from a few sounds" }), typed (p), stage (p), out (p)
{
    using sk::rite2::Icon;
    setStage (stage);

    // the cells: what grows on the way up (left), how it moves (right)
    cell (false, 0, pSwell, "Swell", Icon::gain);
    cell (false, 1, pBrighten, "Brighten", Icon::lowcut);
    cell (false, 2, pGrit, "Grit", Icon::noise);
    cell (true, 0, pRise, "Rise", Icon::wave);
    cell (true, 1, pInertia, "Inertia", Icon::clock);
    cell (true, 2, pLength, "Length", Icon::width);

    knob (0, pSteps, "New steps");
    knob (1, pIntensity, "Intensity");
    knob (2, pOverlap, "Overlap");

    segments ({ { "Glide", Icon::none }, { "Match", Icon::none }, { "Keep", Icon::none } }).bindChoice (p, pMode);
    playPill = &actionPill ("Play", [this] { return stage.view.playing; },
                            [this] { if ((stage.set != nullptr && ! stage.set->loops.empty()) || stage.view.playing) typed.sendCommand (cmdPlay); else say ("Nothing to play yet: drop your sounds on the tiles"); },
                            "Plays the ladder. It also plays with your DAW, unless you turn that off under the gear.");
    pill (pBefore, "Before");

    footRow (0, pSweep, "Auto sweep").valueFn = [] (double v) { return v < 0.25 ? juce::String ("Off") : juce::String (v, 1) + " s"; };
    addAndMakeVisible (chip); addAndMakeVisible (saveButton); addAndMakeVisible (armButton);
    chip.setBounds (30, 554, 250, 30); saveButton.setBounds (288, 554, 117, 30); armButton.setBounds (413, 554, 117, 30);
    chip.readyText = "DRAG THE LOOPS";
    chip.busyText = "MAKING THE FILES...";
    chip.files = [this] { return out.files(); };
    chip.busy = [this] { return firstEmpty() != 0 && out.busy(); };
    chip.onDragged = [this] (const std::vector<juce::File>&) { out.keep(); };
    chip.setTooltip ("Drag the whole set out: every loop, all the same length, numbered by intensity, and the sweep. Right-click for the folder.");
    saveButton.setTooltip ("Save the set to a folder, with a text file for Wwise and FMOD: crossfade ranges and shapes, and the pitch curve.");
    saveButton.onClick = [this] { saveSet(); };
    armButton.setTooltip ("Records the next sound on the track into the first empty layer. Press again to end it (it also ends by itself when it goes quiet).");
    armButton.onClick = [this]
    {
        if (stage.view.recState != 0) { arm (stage.view.recSlot); return; }
        const int k = firstEmpty();
        if (k < 0) say ("All five layers are full: arm one from its own menu"); else arm (k);
    };

    stage.onFiles = [this] (int at, const juce::StringArray& f) { load (at, f); };
    stage.onBrowse = [this] (int k) { browse (k); };
    stage.onMenu = [this] (int k) { menu (k); };
    stage.onMove = [this] (int a, int b) { move (a, b); };

    for (auto [param, label] : { std::pair<int, const char*> { pMatchTo, "Match to" }, { pBody, "Keep body" }, { pLock, "Phase lock" }, { pLaw, "Fade law" }, { pEven, "Even out" }, { pDrift, "Drift" },
                                 { pJoin, "Loop join" }, { pFollow, "Follow transport" }, { pSweepFile, "Export a sweep" }, { pOutput, "Output" } })
        setting (param, label);
    settingButton ("LOAD FILES", [this] { browse (juce::jmax (0, firstEmpty())); });
    settingButton ("CLEAR ALL", [this]
    {
        std::vector<sk::render::SlotLoad> none;
        for (int i = 0; i < Dsp::SLOTS; ++i) none.push_back ({ i, {}, typed.engineSampleRate(), 0.0f });
        for (int i = 0; i < kLayers; ++i) { typed.setLayerName (i, ""); for (int q : { (int) pLevel1, (int) pRead1, (int) pMute1 }) typed.setParamFromUi (q + i, 0.0f); }
        sk::render::setMemorySlots (typed, none);
        typed.soundsChanged();
    });
    settingsPage ("Layers");
    for (int i = 0; i < kLayers; ++i) setting (pLevel1 + i, "Layer " + juce::String (i + 1) + " level");
    for (int i = 0; i < kLayers; ++i) setting (pRead1 + i, "Layer " + juce::String (i + 1) + " pitch");
    for (int i = 0; i < kLayers; ++i) setting (pMute1 + i, "Layer " + juce::String (i + 1) + " mute");
    enableLightMode (gradientPalette);
}

// All the files at once (loading them one by one can keep only the last): into the tile they were dropped on and the ones after it.
// Dropped on the ladder, they fill the empty tiles.
void GradientEditor::load (int at, const juce::StringArray& files)
{
    std::vector<int> into;
    if (at >= 0) for (int k = at; k < kLayers; ++k) into.push_back (k);
    else
    {
        for (int k = 0; k < kLayers; ++k) if (stage.view.length[(size_t) k] == 0) into.push_back (k);
        if (into.empty()) { say ("All five layers are full: drop it on the tile it should replace"); return; }
    }
    std::vector<sk::render::SlotLoad> loads;
    juce::String err;
    size_t next = 0;
    for (auto& path : files)
    {
        if (next >= into.size()) { err = "Five layers at most: the rest was left out"; break; }
        const juce::File f (path);
        std::vector<float> L, R; double rate = 48000.0; float peak = 0.0f;
        if (! decode (f, Dsp::kMaxSeconds, L, R, rate, peak, err)) continue;
        const int k = into[next++];
        typed.setLayerName (k, f.getFileNameWithoutExtension());
        for (int q : { (int) pLevel1, (int) pRead1, (int) pMute1 }) typed.setParamFromUi (q + k, 0.0f);   // a new sound starts clean
        loads.push_back ({ 2 * k, std::move (L), rate, peak });
        loads.push_back ({ 2 * k + 1, std::move (R), rate, peak });
    }
    if (! loads.empty())
    {
        sk::render::setMemorySlots (typed, loads);
        typed.soundsChanged();
        const int n = (int) loads.size() / 2;
        say (err.isNotEmpty() ? err : juce::String (n) + (n == 1 ? " sound in" : " sounds in"));
    }
    else if (err.isNotEmpty()) say (err);
}

void GradientEditor::browse (int at)
{
    chooser = std::make_unique<juce::FileChooser> ("Choose one or more sounds, the lowest intensity first", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3;*.m4a");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectMultipleItems,
        [this, at] (const juce::FileChooser& fc)
        {
            juce::StringArray files;
            for (auto& f : fc.getResults()) files.add (f.getFullPathName());
            if (! files.isEmpty()) load (at, files);
        });
}

void GradientEditor::clear (int k)
{
    typed.setLayerName (k, "");
    for (int q : { (int) pLevel1, (int) pRead1, (int) pMute1 }) typed.setParamFromUi (q + k, 0.0f);
    sk::render::setMemorySlots (typed, { { 2 * k, {}, typed.engineSampleRate(), 0.0f }, { 2 * k + 1, {}, typed.engineSampleRate(), 0.0f } });
    typed.soundsChanged();
}

// Moves a layer to another place; the ones in between step aside. Sound, name, level, pitch reading and mute go together.
void GradientEditor::move (int from, int to)
{
    std::vector<float> a, m;
    typed.readLatestMemory (a, m);
    if (m.size() < (size_t) (2 + 3 * Dsp::SLOTS)) return;
    struct One { std::vector<float> s[2]; float peak = 0; juce::String name; float v[3] = {}; };
    std::vector<One> all ((size_t) kLayers);
    size_t off = 0;
    for (int i = 0; i < kLayers; ++i)
    {
        auto& o = all[(size_t) i];
        for (int c = 0; c < 2; ++c)
        {
            const size_t len = (size_t) juce::jmax (0.0f, m[(size_t) (2 + (2 * i + c) * 3)]);
            if (off + len > a.size()) return;
            o.s[c].assign (a.begin() + (long) off, a.begin() + (long) (off + len)); off += len;
        }
        o.peak = m[(size_t) (2 + 2 * i * 3 + 1)]; o.name = typed.layerName (i);
        o.v[0] = typed.getParam (pLevel1 + i); o.v[1] = typed.getParam (pRead1 + i); o.v[2] = typed.getParam (pMute1 + i);
    }
    auto one = std::move (all[(size_t) from]);
    all.erase (all.begin() + from);
    all.insert (all.begin() + to, std::move (one));
    std::vector<sk::render::SlotLoad> loads;
    for (int i = 0; i < kLayers; ++i)
    {
        auto& o = all[(size_t) i];
        for (int c = 0; c < 2; ++c) loads.push_back ({ 2 * i + c, std::move (o.s[c]), (double) m[0], o.peak });
        typed.setLayerName (i, o.name);
        typed.setParamFromUi (pLevel1 + i, o.v[0]); typed.setParamFromUi (pRead1 + i, o.v[1]); typed.setParamFromUi (pMute1 + i, o.v[2]);
    }
    sk::render::setMemorySlots (typed, loads);
    typed.soundsChanged();
}

void GradientEditor::arm (int k)
{
    // Lock Randomness keeps captured material as it is and restarts the engine on every play, so a take would never land: say so
    if (stage.view.recState == 0 && typed.getParam (typed.lockParam()) > 0.5f) { say ("Lock Randomness is on (in your DAW's parameter list): turn it off to record"); return; }
    typed.postEvent (evArm, (float) k);
}

void GradientEditor::menu (int k)
{
    const bool full = stage.view.length[(size_t) k] > 0;
    const int read = juce::roundToInt (typed.getParam (pRead1 + k));
    juce::PopupMenu m, pitch;
    m.addItem (1, full ? "Replace..." : "Load...");
    m.addItem (2, stage.view.recState != 0 && stage.view.recSlot == k ? "Stop recording" : "Record from the track");
    m.addSeparator();
    for (int i = 0; i < kNumReads; ++i) pitch.addItem (20 + i, kReadNames[i], true, i == read);
    m.addSubMenu ("Pitch", pitch, full);
    m.addItem (3, "Mute", full, typed.getParam (pMute1 + k) > 0.5f);
    m.addItem (4, "Level and pitch of the layers...");
    m.addSeparator();
    m.addItem (5, "Move down the ladder", full && k > 0);
    m.addItem (6, "Move up the ladder", full && k < kLayers - 1);
    m.addItem (7, "Clear", full);
    m.setLookAndFeel (&getLookAndFeel());
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&stage).withMousePosition(), [safe = juce::Component::SafePointer<GradientEditor> (this), k] (int r)
    {
        if (safe == nullptr || r <= 0) return;
        auto& e = *safe;
        if (r == 1) e.browse (k);
        else if (r == 2) e.arm (k);
        else if (r == 3) e.typed.setParamFromUi (pMute1 + k, e.typed.getParam (pMute1 + k) > 0.5f ? 0.0f : 1.0f);
        else if (r == 4) e.openSettingsPage (1);
        else if (r == 5) e.move (k, k - 1);
        else if (r == 6) e.move (k, k + 1);
        else if (r == 7) e.clear (k);
        else if (r >= 20) e.typed.setParamFromUi (pRead1 + k, (float) (r - 20));
    });
}

void GradientEditor::saveSet()
{
    if (out.busy() && out.files().empty()) { say ("Still making the files: a moment"); return; }
    if (out.files().empty()) { say ("Nothing to save yet: drop your sounds on the tiles"); return; }
    chooser = std::make_unique<juce::FileChooser> ("Save the set in a folder", juce::File::getSpecialLocation (juce::File::userDesktopDirectory));
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [this] (const juce::FileChooser& fc)
    {
        const auto dir = fc.getResult();
        if (dir == juce::File()) return;
        const int n = out.copyTo (dir);
        say (n > 0 ? juce::String (n) + " files saved, with the notes for Wwise and FMOD" : juce::String ("The files could not be saved there"));
    });
}

void GradientEditor::tick()
{
    stage.update();
    if (stage.haveView)
    {
        const auto& v = stage.view;
        if (lastCaptures >= 0 && v.captures != lastCaptures)
        {
            typed.setLayerName (v.recSlot, "Take " + juce::String (v.recSlot + 1));
            for (int q : { (int) pLevel1, (int) pRead1, (int) pMute1 }) typed.setParamFromUi (q + v.recSlot, 0.0f);
        }
        lastCaptures = v.captures;
        const juce::String play = v.playing ? "Stop" : "Play", armText = v.recState == 2 ? "End take" : v.recState != 0 ? "Armed" : "Arm input";
        if (playPill->getButtonText() != play) playPill->setButtonText (play);
        if (armButton.getButtonText() != armText) { armButton.setButtonText (armText); armButton.setToggleState (v.recState != 0, juce::dontSendNotification); }
    }
    out.poll (stage.set);
    chip.repaint();
    if (msgTicks > 0) --msgTicks;
}

void GradientEditor::footer (juce::String& left, juce::String& right)
{
    int n = 0; for (int len : stage.view.length) if (len > 0) ++n;
    left = juce::String (n) + (n == 1 ? " LAYER" : " LAYERS");
    if (stage.set != nullptr && ! stage.set->loops.empty()) left << "   .   " << (int) stage.set->loops.size() << " LOOPS";
    right = sk::gm::layout (proc.getTotalNumOutputChannels()) + "   .   no latency";
}

void GradientEditor::status (juce::String& s)
{
    const auto& v = stage.view;
    if (msgTicks > 0 && msg.isNotEmpty()) { s = msg; return; }
    if (v.recState == Recorder::recording) { s = "Recording layer " + juce::String (v.recSlot + 1) + ": it ends when you go quiet, or press End take"; return; }
    if (v.recState == Recorder::armed) { s = "Armed: play the sound for layer " + juce::String (v.recSlot + 1) + " on the track"; return; }
    if (stage.set == nullptr || stage.set->order.empty()) { s = "Drop your sounds on the tiles, the lowest intensity first"; return; }
    if (! typed.settled()) { s = "Building the loops..."; return; }
    if (stage.set->order.size() == 1) { s = "One sound makes a ladder by itself: Swell, Brighten, Grit and Rise do the work"; return; }
    double r = 0; for (double x : stage.set->rho) r += x / (double) stage.set->rho.size();
    s = juce::String ("Neighbours are ") + juce::String (juce::roundToInt (juce::jmax (0.0, r) * 100.0)) + " % alike   .   " + (r > 0.6 ? "near-linear fades" : r < 0.25 ? "equal-power fades" : "fades in between") + "   .   " + (out.busy() ? "making the files..." : "files ready");
}
