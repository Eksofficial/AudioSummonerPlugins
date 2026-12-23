#include "HarbingerEditor.h"
#include <algorithm>
#include <cmath>

using namespace hrb;
using hrbui::kLane;
using hrbui::kLanes;
using hrbui::kRoom;

namespace
{
    constexpr float kPi = juce::MathConstants<float>::pi;
    constexpr float kTwoPi = juce::MathConstants<float>::twoPi;

    // Harbinger's colours: a deep storm blue over bone. Ember belongs to Warband and its siblings.
    void harbingerPalette()
    {
        // Classic: dark blue-black ink, steel and a storm-blue accent
        skc::classic() = { juce::Colour (0xff090d13), juce::Colour (0xff0f1620), juce::Colour (0xff0b1119), juce::Colour (0xff233042),
                           juce::Colour (0xff2f4058), juce::Colour (0xffdde5ee), juce::Colour (0xff8593a6), juce::Colour (0xff6c98cf),
                           juce::Colour (0xffb4c4d8), juce::Colour (0xffd2694d), juce::Colour (0xff22344d), juce::Colour (0xfff1f5fb),
                           juce::Colour (0xff9fc5f3), juce::Colour (0xff0f1620), juce::Colour (0xff1c3150) };
        // Grimoire: storm blue, with bone white as the second colour
        skc::grimoireAccent() = { juce::Colour (0xff5f8fc4), juce::Colour (0xff9bc0ea), juce::Colour (0xffe9e1cf), juce::Colour (0xff0c1c33) };
    }

    const char* const kMotionShort[] = { "Auto", "Static", "Orbit cw", "Orbit ccw", "Converge", "Diverge", "Front-to-back", "Back-to-front" };

    juce::String degrees (float d) { return juce::String (juce::roundToInt (d)) + juce::String (juce::CharPointer_UTF8 ("\xc2\xb0")); }
    juce::String percent (float p) { return juce::String (juce::roundToInt (p)) + " %"; }

    int roomIndexFor (const Dsp::View& v, int ch)
    {
        if (v.mode == 0) return ch == 0 ? 0 : 2;                      // stereo: left / right
        const float deg = v.speakerAz[ch] * 180.0f / kPi;
        int best = 1; float bd = 1.0e9f;
        for (int k = 0; k < kRoom; ++k)
        {
            float d = std::abs (deg - hrbui::kRoomDeg[k]);
            if (d > 180.0f) d = 360.0f - d;
            if (d < bd) { bd = d; best = k; }
        }
        return best;
    }

    // the room speaker (0..6) nearest an azimuth in radians
    float angDiff (float a, float b)
    {
        float d = std::fmod (a - b, kTwoPi);
        if (d > kPi) d -= kTwoPi;
        if (d < -kPi) d += kTwoPi;
        return std::abs (d);
    }
}

juce::Colour hrbui::laneColour (int lane)
{
    static const juce::uint32 c[kLanes] = { 0xff7fb0e8, 0xffb7a6f0, 0xff8fd6c8, 0xffe8c27a, 0xff6f86d8,
                                            0xffd8a0b8, 0xfff0e6d0, 0xffe88a6a, 0xffa8d878, 0xffc8d4e6 };
    return juce::Colour (c[juce::jlimit (0, kLanes - 1, lane)]);
}

juce::AudioProcessorEditor* HarbingerTraits::createEditor (sk::SkProcessorBase& p)
{
    harbingerPalette();
    skc::useSoftSkin();   // the soft skin (SkUI.h)
    return sk::ui::makeEditor<HarbingerEditor> (static_cast<HarbingerProcessor&> (p));
}

//==============================================================================
HarbingerRenders::~HarbingerRenders()
{
    renderer.stop();
    stemRenderer.stop();
    const juce::ScopedLock sl (session->lock);
    for (auto& path : session->written)
        if (! session->kept.contains (path)) juce::File (path).deleteFile();
    for (auto& path : session->stemWritten)
        if (! session->kept.contains (path)) juce::File (path).deleteFile();
}

namespace
{
    bool writeWavFile (const juce::File& file, double rate, const RenderOut& ro)
    {
        const int nCh = (int) ro.ch.size();
        file.getParentDirectory().createDirectory();
        file.deleteFile();
        std::unique_ptr<juce::OutputStream> os (file.createOutputStream().release());
        if (os == nullptr) return false;
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), rate, (unsigned int) nCh, 24, {}, 0));
        if (w == nullptr) return false;
        os.release();   // the writer owns the stream now
        std::vector<const float*> chans;
        for (auto& c : ro.ch) chans.push_back (c.data());
        if (! w->writeFromFloatArrays (chans.data(), nCh, (int) ro.ch[0].size())) return false;
        w.reset();
        return true;
    }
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
    if (soundChanged) { dirty = true; ++soundGen; }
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
        if (! writeWavFile (file, snap->rate, ro)) return false;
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


bool HarbingerRenders::stemsFresh (int autoMode, double bpm) const
{
    const juce::ScopedLock sl (session->lock);
    return ! session->stems.empty() && session->stemHash == (hash (autoMode, bpm) ^ (0x9e3779b97f4a7c15ull * (juce::uint64) (soundGen + 1)));
}

void HarbingerRenders::requestStems (int autoMode, double bpm)
{
    struct Snap { std::vector<float> params, audio, meta; unsigned int seed = 1; double rate = 48000.0; };
    auto snap = std::make_shared<Snap>();
    proc.readMemory (snap->audio, snap->meta);
    snap->params.resize ((size_t) proc.numParams());
    for (int i = 0; i < proc.numParams(); ++i) snap->params[(size_t) i] = proc.getParam (i);
    // so that the stems add up to the mix: no loudness target, no tail trim, a 0 dB ceiling
    snap->params[(size_t) pLoudTarget] = 0.0f;
    snap->params[(size_t) pTailTrim] = 0.0f;
    snap->params[(size_t) pThick] = 0.0f;
    snap->params[(size_t) pCeiling] = 0.0f;
    snap->seed = proc.currentSeed();
    snap->rate = proc.engineSampleRate() > 1000.0 ? proc.engineSampleRate() : 48000.0;
    const bool hasOwn = snap->meta.size() >= 5 && snap->meta[2] > 0.0f;
    const int pi = proc.getPresetIndex();
    const juce::String label = juce::isPositiveAndBelow (pi, proc.numPresets()) && ! proc.presetIsEdited() ? proc.presetName (pi) : juce::String ("Custom");
    const auto folder = sk::render::renderFolder ("Harbinger");
    const auto base = juce::File::createLegalFileName ("Harbinger stems - " + label + " - " + juce::Time::getCurrentTime().formatted ("%H%M%S") + "-" + juce::String (++stemCount));
    const juce::uint64 h = hash (autoMode, bpm) ^ (0x9e3779b97f4a7c15ull * (juce::uint64) (soundGen + 1));
    auto sess = session;
    stemRenderer.request ([snap, folder, base, sess, autoMode, bpm, hasOwn, h] (juce::File& out, const std::atomic<bool>& cancel)
    {
        auto bit = [] (int l) { return 1u << l; };
        struct Group { const char* name; unsigned int mask; };
        const Group groups[] = {
            { "Build",   bit (LNoise) | bit (LShep) | bit (LRev) | bit (LPulse) | bit (LSub) | bit (LScrape) | bit (LInhale) },
            { "Hit",     bit (LBoom) | bit (LCrack) | bit (LBody) },
            { "Tail",    bit (LTail) },
            { "Synths",  bit (LSyn0) | bit (LSyn1) | bit (LSyn2) | bit (LSyn3) },
            { "Own sound", bit (LOwn) } };
        std::vector<juce::File> made;
        for (auto& gr : groups)
        {
            if (gr.mask == bit (LOwn) && ! hasOwn) continue;
            RenderOut ro;
            if (! renderFile (snap->params, snap->seed, snap->rate, autoMode, bpm, snap->audio, snap->meta, &cancel, ro, gr.mask) || ro.ch.empty()) return false;
            float pk = 0.0f;
            for (auto& c : ro.ch) for (float v : c) pk = std::max (pk, std::abs (v));
            if (pk < 1.0e-5f) continue;                                   // nothing in this group (every Synth off, say)
            const auto file = folder.getChildFile (base + " - " + gr.name + ".wav");
            if (! writeWavFile (file, snap->rate, ro)) return false;
            made.push_back (file);
        }
        if (made.empty()) return false;
        out = made[0];
        const juce::ScopedLock sl (sess->lock);
        for (auto& f : made) sess->stemWritten.add (f.getFullPathName());
        sess->stems = made;
        sess->stemHash = h;
        while (sess->stemWritten.size() > 15)
        {
            const auto old = sess->stemWritten[0];
            if (! sess->kept.contains (old)) juce::File (old).deleteFile();
            sess->stemWritten.remove (0);
        }
        return true;
    });
}

//==============================================================================
void HarbingerSound::refresh()
{
    std::vector<float> a, m;
    proc.readMemory (a, m);
    has = m.size() >= 5 && m[2] > 0.0f;
}

bool HarbingerSound::poll (int engineMemVersion)
{
    if (engineMemVersion == lastEngine) return false;
    lastEngine = engineMemVersion;
    refresh();
    return true;
}

void HarbingerSound::captured()
{
    proc.state->state.setProperty ("soundName", "Recorded from input", nullptr);
    refresh();
}

bool HarbingerSound::load (const juce::File& f, juce::String& error)
{
    if (! sk::render::loadFileToSlot (proc, f, 0, Dsp::kMaxSeconds, error)) return false;
    proc.state->state.setProperty ("soundName", f.getFileNameWithoutExtension(), nullptr);
    refresh();
    return true;
}

void HarbingerSound::forget()
{
    proc.loadMemory ({}, { (float) proc.engineSampleRate(), 1.0f, 0.0f, 0.0f, 0.0f });
    proc.state->state.setProperty ("soundName", "", nullptr);
    refresh();
}

void HarbingerSound::browse (std::function<void (const juce::String&)> done)
{
    chooser = std::make_unique<juce::FileChooser> ("Choose a sound", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3;*.m4a");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [this, done] (const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (f == juce::File()) return;
            juce::String err;
            load (f, err);
            if (done) done (err);
        });
}

juce::String HarbingerSound::soundName() const
{
    const auto n = proc.state->state.getProperty ("soundName", "").toString();
    return has ? (n.isNotEmpty() ? n : juce::String ("Your sound")) : juce::String();
}

//==============================================================================
// The speaker map
//==============================================================================
HarbingerMap::HarbingerMap (HarbingerProcessor& p, hrbui::Selection& s) : MapBase (p), typed (p), sel (s)
{
    setMouseCursor (juce::MouseCursor::NormalCursor);
    for (auto& d : dot) d = {};
    for (auto& t : spk) t = {};
}

juce::Point<float> HarbingerMap::centre() const
{
    // the action column stands over the left edge, the caption on the right
    return { 214.0f, (float) getHeight() * 0.5f + 1.0f };
}

float HarbingerMap::radius() const
{
    return juce::jlimit (40.0f, 80.0f, ((float) getHeight() - 34.0f) * 0.5f);
}

juce::Point<float> HarbingerMap::at (double az, double dist) const
{
    const auto c = centre();
    const float r = radius() * (float) dist;
    return { c.x + r * (float) std::sin (az), c.y - r * (float) std::cos (az) };
}

int HarbingerMap::motionOf (int route) const
{
    const int m = routes.r[route].motion;
    return m != 0 ? m : kRoutePromote[route];
}

juce::Path HarbingerMap::pathOf (int lane, double offset) const
{
    juce::Path p;
    const int r = kLane[lane].route;
    if (r < 0) return p;
    const auto& spec = routes.r[r];
    const double spanScale = 0.15 + 0.85 * pv[(size_t) pSpread] * 0.01;
    const int steps = 36;
    for (int i = 0; i <= steps; ++i)
    {
        const auto pt = routeVoice (spec, motionOf (r), r, (double) i / steps, offset, spanScale);
        const auto q = at (pt.az, pt.dist);
        if (i == 0) p.startNewSubPath (q); else p.lineTo (q);
    }
    return p;
}

void HarbingerMap::routeEnds (int route, juce::Point<float>& s, juce::Point<float>& e) const
{
    const auto& spec = routes.r[route];
    s = at (spec.sAz, spec.sD);
    e = at (spec.eAz, spec.eD);
}

int HarbingerMap::handleAt (juce::Point<float> p) const
{
    const int r = kLane[sel.lane].route;
    if (r < 0) return 0;
    juce::Point<float> s, e;
    routeEnds (r, s, e);
    const float ds = p.getDistanceFrom (s), de = p.getDistanceFrom (e);
    if (ds < 13.0f && ds <= de) return 1;
    if (de < 13.0f) return 2;
    return 0;
}

int HarbingerMap::laneNearPath (juce::Point<float> p) const
{
    int best = -1;
    float bd = 10.0f;
    for (int l = 0; l < kLanes; ++l)
    {
        const int r = kLane[l].route;
        if (r < 0) continue;
        const auto& spec = routes.r[r];
        for (int i = 0; i <= 40; ++i)
        {
            const auto pt = routeAt (spec, motionOf (r), (double) i / 40.0, kRouteDecel[r]);
            const float d = at (pt.az, pt.dist).getDistanceFrom (p);
            if (d < bd) { bd = d; best = l; }
        }
    }
    return best;
}

void HarbingerMap::estimateSpeakers (int lane, bool (&used)[kRoom]) const
{
    for (auto& u : used) u = false;
    const int r = kLane[lane].route;
    if (r < 0) return;
    const auto& spec = routes.r[r];
    const double spanScale = 0.15 + 0.85 * pv[(size_t) pSpread] * 0.01;
    for (int i = 0; i <= 5; ++i)
        for (double off : { -1.0, 0.0, 1.0 })
        {
            const auto pt = routeVoice (spec, motionOf (r), r, (double) i / 5.0, off, spanScale);
            for (int k = 0; k < kRoom; ++k)
                if (pt.dist < 0.35 || angDiff ((float) pt.az, hrbui::kRoomDeg[k] * kPi / 180.0f) < 0.62f) used[k] = true;
        }
}

void HarbingerMap::tick()
{
    for (int i = 0; i < kNumParams; ++i) pv[(size_t) i] = typed.getParam (i);
    routes = routesFromParams (pv.data());
    haveView = typed.copyView (view) || haveView;

    if (haveView)
    {
        const float total = juce::jmax (0.01f, view.lengthSec + view.tailSec);
        const float hitAt = view.lengthSec / total;
        if (view.playing && lastPlay < hitAt && view.play >= hitAt) flash = 1.0f;
        lastPlay = view.play;
    }
    flash *= 0.93f;

    const int nv = haveView ? juce::jlimit (2, sk::MaxV, view.channels) : 2;
    for (int l = 0; l < kLanes; ++l)
    {
        float nl[kRoom] = {};
        if (haveView)
            for (int v = 0; v < nv; ++v)
            {
                const int k = roomIndexFor (view, v);
                nl[k] = juce::jmax (nl[k], juce::jmin (1.0f, view.layer[kLane[l].layer][v] * 3.0f));
            }
        float sum = 0.0f, mx = 0.0f, sx = 0.0f, sy = 0.0f;
        for (int k = 0; k < kRoom; ++k)
        {
            lvl[l][k] += (nl[k] - lvl[l][k]) * 0.35f;
            held[l][k] = juce::jmax (nl[k], held[l][k] * 0.993f);
            const float a = hrbui::kRoomDeg[k] * kPi / 180.0f;
            sum += lvl[l][k]; mx = juce::jmax (mx, lvl[l][k]);
            sx += lvl[l][k] * std::sin (a); sy += lvl[l][k] * std::cos (a);
        }
        dotLvl[l] += (mx - dotLvl[l]) * 0.4f;
        if (sum > 0.02f) dot[l] += (juce::Point<float> (sx / sum, sy / sum) - dot[l]) * 0.35f;
    }
    lfeLvl += ((haveView ? juce::jmin (1.0f, view.ch[3] * 2.5f) : 0.0f) - lfeLvl) * 0.3f;

    // which speakers each lane uses: live once it has played, else from its route
    for (int l = 0; l < kLanes; ++l)
    {
        bool used[kRoom] = {};
        if (kLane[l].route < 0)
        {
            const float w = pv[(size_t) kLane[l].widthParam];
            used[0] = used[2] = true;
            if (w < 50.0f) used[1] = true;
            spk[(size_t) l] = juce::String (used[1] ? "L C R" : "L R") + " LFE";
            continue;
        }
        float peak = 0.0f;
        for (int k = 0; k < kRoom; ++k) peak = juce::jmax (peak, held[l][k]);
        if (peak > 0.04f) for (int k = 0; k < kRoom; ++k) used[k] = held[l][k] > 0.2f * peak;
        else estimateSpeakers (l, used);
        int n = 0;
        juce::String s;
        for (int k = 0; k < kRoom; ++k) if (used[k]) { s << (s.isEmpty() ? "" : " ") << hrbui::kRoomNames[k]; ++n; }
        spk[(size_t) l] = n >= 7 ? juce::String ("all") : s;
    }
}

//------------------------------------------------------------------------------
void HarbingerMap::drawRoom (juce::Graphics& g)
{
    const auto c = centre();
    const float R = radius();

    // rings: the speakers, and halfway / near you
    dashedRing (g, c, R, 0.30f);
    dashedRing (g, c, R * 0.66f, 0.12f);
    dashedRing (g, c, R * 0.33f, 0.10f);
    // spokes to each speaker
    g.setColour (skc::brass.withAlpha (0.10f));
    for (int k = 0; k < kRoom; ++k)
    {
        const float a = hrbui::kRoomDeg[k] * kPi / 180.0f;
        g.drawLine (c.x, c.y, c.x + R * std::sin (a), c.y - R * std::cos (a), 1.0f);
    }

    // the speakers, lit by whatever plays in them
    for (int k = 0; k < kRoom; ++k)
    {
        float lit = 0.0f;
        for (int l = 0; l < kLanes; ++l) lit = juce::jmax (lit, lvl[l][k]);
        const float a = hrbui::kRoomDeg[k] * kPi / 180.0f;
        const juce::Point<float> p (c.x + R * std::sin (a), c.y - R * std::cos (a));
        glow (g, p, 22.0f + 16.0f * lit, skc::brass, 0.05f + 0.55f * lit);
        g.setColour (skc::panel);
        g.fillEllipse (p.x - 11.0f, p.y - 11.0f, 22.0f, 22.0f);
        g.setColour (skc::brass.withAlpha (0.45f + 0.55f * lit));
        g.drawEllipse (p.x - 11.0f, p.y - 11.0f, 22.0f, 22.0f, 1.3f);
        g.setColour (skc::text.withAlpha (0.7f + 0.3f * lit));
        g.setFont (skc::sans (9.5f, true));
        g.drawText (hrbui::kRoomNames[k], juce::Rectangle<float> (p.x - 11.0f, p.y - 7.0f, 22.0f, 14.0f), juce::Justification::centred, false);
    }
    // the LFE, a small square behind you
    {
        const juce::Point<float> p (c.x, c.y + R * 0.46f);
        glow (g, p, 20.0f, skc::brass, 0.45f * lfeLvl);
        g.setColour (skc::panel);
        g.fillRoundedRectangle (p.x - 14.0f, p.y - 8.0f, 28.0f, 16.0f, 3.0f);
        g.setColour (skc::brass.withAlpha (0.45f + 0.55f * lfeLvl));
        g.drawRoundedRectangle (p.x - 14.0f, p.y - 8.0f, 28.0f, 16.0f, 3.0f, 1.2f);
        g.setColour (skc::text.withAlpha (0.7f + 0.3f * lfeLvl));
        g.setFont (skc::sans (8.5f, true));
        g.drawText ("LFE", juce::Rectangle<float> (p.x - 14.0f, p.y - 7.0f, 28.0f, 14.0f), juce::Justification::centred, false);
    }

    // every layer's route; the selected one last and strongest
    const int cur = sel.lane;
    for (int pass = 0; pass < 2; ++pass)
        for (int l = 0; l < kLanes; ++l)
        {
            const bool isSel = l == cur;
            if ((pass == 1) != isSel || kLane[l].route < 0) continue;
            const int r = kLane[l].route;
            const auto col = hrbui::laneColour (l);
            const bool edited = routes.r[r].motion != 0;
            if (isSel)
            {
                // the layer's other voices (Width): the outer tracks, dashed
                for (double off : { -1.0, 1.0 })
                {
                    juce::Path dashed;
                    const float dashes[] = { 3.0f, 4.0f };
                    juce::PathStrokeType (1.0f).createDashedStroke (dashed, pathOf (l, off), dashes, 2);
                    g.setColour (col.withAlpha (0.45f));
                    g.fillPath (dashed);
                }
                g.setColour (col.withAlpha (0.18f));
                g.strokePath (pathOf (l, 0.0), juce::PathStrokeType (7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
            g.setColour (col.withAlpha ((isSel ? 0.95f : (edited ? 0.55f : 0.30f)) * (mixAudible (pv.data(), l) ? 1.0f : 0.35f)));
            g.strokePath (pathOf (l, 0.0), juce::PathStrokeType (isSel ? 2.4f : 1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

    // selected route: START and END handles, with an arrow into the end
    if (kLane[cur].route >= 0)
    {
        const int r = kLane[cur].route;
        const auto col = hrbui::laneColour (cur);
        juce::Point<float> s, e;
        routeEnds (r, s, e);
        const bool autoRoute = routes.r[r].motion == 0;
        const bool isStatic = routes.r[r].motion == mStatic;

        const auto before = routeAt (routes.r[r], motionOf (r), 0.96, kRouteDecel[r]);
        const auto bp = at (before.az, before.dist);
        if (! isStatic && bp.getDistanceFrom (e) > 2.0f)
        {
            const auto dir = (e - bp) / bp.getDistanceFrom (e);
            juce::Path head;
            head.addTriangle (e.x + dir.x * 3.0f, e.y + dir.y * 3.0f,
                              e.x - dir.x * 10.0f - dir.y * 5.0f, e.y - dir.y * 10.0f + dir.x * 5.0f,
                              e.x - dir.x * 10.0f + dir.y * 5.0f, e.y - dir.y * 10.0f - dir.x * 5.0f);
            g.setColour (col.withAlpha (0.8f));
            g.fillPath (head);
        }
        auto handle = [&] (juce::Point<float> p, const char* name, bool filled, bool hot, float alpha)
        {
            glow (g, p, hot ? 24.0f : 16.0f, col, (hot ? 0.5f : 0.25f) * alpha);
            g.setColour (skc::bg);
            g.fillEllipse (p.x - 8.0f, p.y - 8.0f, 16.0f, 16.0f);
            g.setColour (col.withAlpha (alpha));
            if (filled) g.fillEllipse (p.x - 8.0f, p.y - 8.0f, 16.0f, 16.0f);
            else g.drawEllipse (p.x - 7.0f, p.y - 7.0f, 14.0f, 14.0f, 2.0f);
            g.setColour (filled ? skc::bg : col.withAlpha (alpha));
            g.setFont (skc::sans (9.0f, true));
            g.drawText (name, juce::Rectangle<float> (p.x - 8.0f, p.y - 6.0f, 16.0f, 12.0f), juce::Justification::centred, false);
        };
        handle (e, "E", false, hover == 2 || dragHandle == 2, isStatic ? 0.35f : (autoRoute ? 0.7f : 1.0f));
        handle (s, "S", true, hover == 1 || dragHandle == 1, autoRoute ? 0.7f : 1.0f);
    }

    // a dot per layer that is playing, where its sound is
    for (int l = 0; l < kLanes; ++l)
    {
        if (dotLvl[l] < 0.03f) continue;
        const auto col = hrbui::laneColour (l);
        const juce::Point<float> p (c.x + R * dot[l].x, c.y - R * dot[l].y);
        const float rr = 3.0f + 5.0f * dotLvl[l] + (l == sel.lane ? 1.5f : 0.0f);
        glow (g, p, rr * 3.0f, col, 0.45f * dotLvl[l]);
        g.setColour (col);
        g.fillEllipse (p.x - rr, p.y - rr, rr * 2.0f, rr * 2.0f);
        g.setColour (skc::spark.withAlpha (0.7f));
        g.drawEllipse (p.x - rr, p.y - rr, rr * 2.0f, rr * 2.0f, 1.0f);
    }

    // Sub swell / Boom: only the front pair and the LFE
    if (kLane[cur].route < 0)
    {
        const float w = pv[(size_t) kLane[cur].widthParam] * 0.01f;
        const auto col = hrbui::laneColour (cur);
        for (float sgn : { -1.0f, 1.0f })
        {
            const float a = sgn * 0.5236f * w;
            const juce::Point<float> p (c.x + R * std::sin (a), c.y - R * std::cos (a));
            g.setColour (col.withAlpha (0.9f));
            g.drawEllipse (p.x - 15.0f, p.y - 15.0f, 30.0f, 30.0f, 2.0f);
        }
    }

    drawListener (g, c);
}

// A short block on the right of the ring: the chosen layer, what it does, and its two ends (nothing is stacked over the ring).
void HarbingerMap::drawCaption (juce::Graphics& g)
{
    const bool syn = sel.synth >= 0;
    const int cur = sel.lane;
    const int r = kLane[cur].route;
    const int mixI = syn ? kLanes + sel.synth : cur;
    const auto col = hrbui::layerColour (mixI);
    const float x = (float) getWidth() - 100.0f, w = 94.0f;
    float y = 10.0f;
    g.setColour (col);
    g.fillEllipse (x, y + 3.0f, 8.0f, 8.0f);
    auto put = [&] (const juce::String& t, bool strong, float dx = 0.0f)
    {
        g.setColour (strong ? skc::text : skc::dim);
        g.setFont (skc::sans (strong ? 11.0f : 10.0f, strong));
        g.drawText (t, juce::Rectangle<float> (x + dx, y, w - dx, 14.0f), juce::Justification::centredLeft, true);
        y += 15.0f;
    };
    if (syn)
    {
        put ("SYNTH " + juce::String::charToString ((juce::juce_wchar) ('A' + sel.synth)), true, 13.0f);
        put ("angle " + degrees (pv[(size_t) synParam (sel.synth, sfAngle)]), false);
        put ("sound design", false);
        put ("on the big card", false);
        return;
    }
    put (juce::String (kLane[cur].name).toUpperCase(), true, 13.0f);
    if (r < 0)
    {
        put ("front pair + LFE", false);
        put ("width " + percent (pv[(size_t) kLane[cur].widthParam]), false);
        return;
    }
    const auto& spec = routes.r[r];
    put (juce::String (kMotions[spec.motion]).toUpperCase(), true);
    put ("S " + degrees ((float) (spec.sAz * 180.0 / kPi)) + " " + percent ((float) spec.sD * 100.0f), false);
    put ("E " + degrees ((float) (spec.eAz * 180.0 / kPi)) + " " + percent ((float) spec.eD * 100.0f), false);
    put (spk[(size_t) cur], false);
    if (spec.motion == 0) put ("drag S or E", false);
}

void HarbingerMap::paint (juce::Graphics& g)
{
    beginClip (g);
    grid (g, 36.0f, 0.04f);
    drawRoom (g);
    drawCaption (g);
    if (flash > 0.02f)
    {
        g.setColour (skc::spark.withAlpha (0.10f * flash));
        g.fillAll();
    }
    endClip (g);
}

//------------------------------------------------------------------------------
void HarbingerMap::gestureBegin (std::initializer_list<int> ids)
{
    gestureIds.assign (ids);
    for (int i : gestureIds)
        if (auto* p = proc.state->getParameter (proc.info (i).id)) p->beginChangeGesture();
}

void HarbingerMap::gestureEnd()
{
    for (int i : gestureIds)
        if (auto* p = proc.state->getParameter (proc.info (i).id)) p->endChangeGesture();
    gestureIds.clear();
}

void HarbingerMap::mouseMove (const juce::MouseEvent& e)
{
    const int h = handleAt (e.position);
    if (h != hover)
    {
        hover = h;
        setMouseCursor (h != 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    }
}

void HarbingerMap::mouseDown (const juce::MouseEvent& e)
{
    dragHandle = 0;
    if (e.mods.isPopupMenu()) return;
    const int h = handleAt (e.position);
    if (h != 0)
    {
        const int r = kLane[sel.lane].route;
        gestureBegin ({ routeParam (r, fMotion), routeParam (r, h == 1 ? fStartAz : fEndAz), routeParam (r, h == 1 ? fStartDist : fEndDist) });
        if (routes.r[r].motion == 0) dragSet (routeParam (r, fMotion), (float) kRoutePromote[r]);   // taking over an Auto route
        dragHandle = h;
        return;
    }
    const int pl = laneNearPath (e.position);
    if (pl >= 0) sel.set (pl);
}

void HarbingerMap::mouseDrag (const juce::MouseEvent& e)
{
    if (dragHandle == 0) return;
    const int r = kLane[sel.lane].route;
    const auto d = e.position - centre();
    const float len = d.getDistanceFromOrigin();
    float dist = juce::jlimit (0.0f, 1.0f, len / radius());
    if (dist > 0.94f) dist = 1.0f;                              // out at the speakers
    if (len >= 5.0f)
        dragSet (routeParam (r, dragHandle == 1 ? fStartAz : fEndAz), std::round (juce::jlimit (-180.0f, 180.0f, std::atan2 (d.x, -d.y) * 180.0f / kPi)));
    dragSet (routeParam (r, dragHandle == 1 ? fStartDist : fEndDist), std::round (dist * 100.0f));
}

void HarbingerMap::mouseUp (const juce::MouseEvent&)
{
    if (dragHandle != 0) gestureEnd();
    dragHandle = 0;
}

void HarbingerMap::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (! onReset) return;
    if (handleAt (e.position) != 0) { onReset (sel.lane); return; }
    const int pl = laneNearPath (e.position);
    if (pl >= 0) { sel.set (pl); onReset (pl); }
}

//==============================================================================
// Mute / Solo (shared by the timeline, the layer strip and CLEAR)
//==============================================================================
juce::Colour hrbui::layerColour (int i)
{
    return i < kLanes ? laneColour (i) : skc::brass.brighter (0.3f);
}

namespace
{
    bool isOn (HarbingerProcessor& p, int i, int field) { return p.getParam (mixParam (i, field)) > 0.5f; }
}

bool hrbui::soloCounts (HarbingerProcessor& p, int i)
{
    return i < kLanes ? isOn (p, i, mxSolo) : (isOn (p, i, mxSolo) && p.getParam (synParam (i - kLanes, sfSource)) > 0.5f);
}

bool hrbui::anyMixSet (HarbingerProcessor& p)
{
    for (int i = 0; i < kMixLayers; ++i) if (isOn (p, i, mxSolo) || isOn (p, i, mxMute)) return true;
    return false;
}

void hrbui::clearMix (HarbingerProcessor& p)
{
    for (int i = 0; i < kMixLayers; ++i)
        for (int f : { mxMute, mxSolo })
            if (isOn (p, i, f)) p.setParamFromUi (mixParam (i, f), 0.0f);
}

void hrbui::toggleMute (HarbingerProcessor& p, int i, bool clearAll)
{
    if (clearAll) { clearMix (p); return; }
    p.setParamFromUi (mixParam (i, mxMute), isOn (p, i, mxMute) ? 0.0f : 1.0f);
}

void hrbui::toggleSolo (HarbingerProcessor& p, int i, bool clearAll)
{
    if (clearAll) { clearMix (p); return; }
    if (i >= kLanes && p.getParam (synParam (i - kLanes, sfSource)) < 0.5f) return;      // an Off synth has nothing to solo
    p.setParamFromUi (mixParam (i, mxSolo), isOn (p, i, mxSolo) ? 0.0f : 1.0f);
}


//==============================================================================
// Routes (shared by the big card, the map's double-click and the gear)
//==============================================================================
void hrbui::setMotion (HarbingerProcessor& p, int route, int motion)
{
    p.setParamFromUi (routeParam (route, fMotion), (float) motion);
    if (motion == mFrontToBack)      { p.setParamFromUi (routeParam (route, fStartAz), 0.0f);   p.setParamFromUi (routeParam (route, fEndAz), 180.0f); }
    else if (motion == mBackToFront) { p.setParamFromUi (routeParam (route, fStartAz), 180.0f); p.setParamFromUi (routeParam (route, fEndAz), 0.0f); }
}

void hrbui::resetLane (HarbingerProcessor& p, int lane)
{
    const auto& L = kLane[juce::jlimit (0, kLanes - 1, lane)];
    if (L.route >= 0)
        for (int f = 0; f < kRouteFields; ++f)
        {
            const int idx = routeParam (L.route, f);
            p.setParamFromUi (idx, p.info (idx).def);
        }
    else
        p.setParamFromUi (L.widthParam, p.info (L.widthParam).def);
}

void hrbui::resetAll (HarbingerProcessor& p)
{
    for (int i = pRouteFirst; i < pMixFirst; ++i) p.setParamFromUi (i, p.info (i).def);   // (the mixer, Mute / Solo / Level, is not part of the routes)
}

//==============================================================================
// The rise timeline: one thin row per layer across Build / Gap / Hit / Tail (the plate's right half, 450 x 170)
//==============================================================================
namespace
{
    constexpr float kTlHead = 18.0f, kTlFoot = 3.0f, kTlName = 74.0f, kTlRight = 10.0f;
    constexpr float kClearW = 46.0f, kClearFromRight = 98.0f;      // CLEAR sits left of the plate's gear
}

HarbingerTimeline::HarbingerTimeline (HarbingerProcessor& p, HarbingerMap& m, std::shared_ptr<hrbui::Selection> s)
    : typed (p), map (m), keep (s), sel (*s)
{
    sel.addChangeListener (this);
    startTimerHz (24);
    setTooltip ("The rise over time, one row per layer. Clicking a row only CHOOSES that layer: its route shows on the map and its controls open on the big card. Nothing is played or changed. "
                "Double-click a row to reset its route. CLEAR undoes every solo and mute.");
}

HarbingerTimeline::~HarbingerTimeline()
{
    stopTimer();
    sel.removeChangeListener (this);
}

float HarbingerTimeline::rowH() const { return ((float) getHeight() - kTlHead - kTlFoot) / (float) kMixLayers; }

int HarbingerTimeline::rowAt (juce::Point<int> p) const
{
    if ((float) p.y < kTlHead) return -1;
    const int i = (int) std::floor (((float) p.y - kTlHead) / rowH());
    return i < kMixLayers ? i : -1;
}

void HarbingerTimeline::mouseDown (const juce::MouseEvent& e)
{
    const auto pt = e.getPosition();
    if ((float) pt.y < kTlHead)
    {
        const float x = (float) pt.x, cx = (float) getWidth() - kClearFromRight;
        if (x >= cx && x < cx + kClearW && hrbui::anyMixSet (typed)) hrbui::clearMix (typed);     // CLEAR
        return;
    }
    const int i = rowAt (pt);
    if (i >= 0) sel.setIndex (i);
}

void HarbingerTimeline::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int i = rowAt (e.getPosition());
    if (i >= 0 && i < hrbui::kLanes && onReset) onReset (i);
}

void HarbingerTimeline::paint (juce::Graphics& g)
{
    const auto& v = map.current();
    const bool have = map.hasView() && v.lengthSec > 0.0f;
    const float len = have ? v.lengthSec : typed.getParam (pSeconds);
    const float gap = juce::jmin (len * 0.6f, have ? v.gapSec : typed.getParam (pGap));
    const float tail = have ? v.tailSec : typed.getParam (pTail);
    const float Lb = juce::jmax (0.01f, len - gap);
    const auto& cd = kChars[juce::jlimit (0, 5, juce::roundToInt (typed.getParam (pCharacter)))];
    const float weight = typed.getParam (pWeight) * 0.01f;

    std::array<float, kNumParams> pv;
    for (int i = 0; i < kNumParams; ++i) pv[(size_t) i] = typed.getParam (i);
    const bool anySet = hrbui::anyMixSet (typed);

    const auto bounds = getLocalBounds().toFloat();
    g.setColour (skc::mapBg);
    g.fillRoundedRectangle (bounds, 3.0f);

    const float barX = kTlName, W = (float) getWidth(), barW = W - kTlName - kTlRight;
    const float RH = rowH();
    constexpr float fBuild = 0.58f, fHit = 0.62f;
    auto frac = [&] (float t)
    {
        if (t <= Lb) return fBuild * t / Lb;
        if (t <= len) return fBuild + (fHit - fBuild) * (t - Lb) / juce::jmax (1.0e-3f, gap);
        return fHit + (1.0f - fHit) * juce::jmin (1.0f, (t - len) / juce::jmax (0.1f, tail));
    };
    auto X = [&] (float f) { return barX + barW * f; };
    const float yBottom = kTlHead + RH * (float) kMixLayers;

    // header: the sections, and CLEAR
    g.setFont (skc::sans (9.5f, true).withExtraKerningFactor (0.1f));
    {
        const float xh0 = X (fHit);
        const juce::String lenS (len, len < 10.0f ? 1 : 0), tailS (tail, 1);
        auto cap = [&] (float x0, float x1, std::initializer_list<juce::String> options)
        {
            const auto font = g.getCurrentFont();
            juce::String pick = *(options.end() - 1);
            for (const auto& o : options)
                if (juce::GlyphArrangement::getStringWidth (font, o) <= x1 - x0 - 2.0f) { pick = o; break; }
            g.setColour (skc::dim);
            g.drawText (pick, juce::Rectangle<float> (x0, 1.0f, x1 - x0, 16.0f), juce::Justification::centred, true);
        };
        const float clearX = W - kClearFromRight;
        cap (X (0.0f), xh0 - 13.0f, { "BUILD " + lenS + " S  -  CLICK A ROW TO PICK A LAYER", "BUILD " + lenS + " S", "BUILD " + lenS, "BUILD" });
        cap (xh0 + 13.0f, clearX - 4.0f, { "TAIL " + tailS + " S", "TAIL", "T" });
        g.setColour (anySet ? skc::brass : skc::dim.withAlpha (0.4f));
        g.drawText ("CLEAR", juce::Rectangle<float> (clearX, 1.0f, kClearW, 16.0f), juce::Justification::centred, false);
        if (anySet)
        {
            g.setColour (skc::brass.withAlpha (0.6f));
            g.drawRoundedRectangle (juce::Rectangle<float> (clearX + 2.0f, 2.0f, kClearW - 4.0f, 15.0f), 3.0f, 1.0f);
        }
    }
    g.setColour (skc::border);
    g.fillRect (1.0f, kTlHead - 1.0f, W - 2.0f, 1.0f);

    const float mix[kLanes] = { (float) cd.noise, (float) cd.shep, (float) cd.pulse, (float) cd.rev, (float) cd.sub, (float) cd.scrape,
                                (float) cd.boom, (float) cd.crack, (float) cd.body, (float) cd.tail };
    const float revSec = juce::jmin (Lb, 4.0f);
    const float envH = RH - 3.0f;
    for (int i = 0; i < kMixLayers; ++i)
    {
        const bool isSyn = i >= kLanes;
        const int k = i - kLanes;
        const float y0 = kTlHead + RH * (float) i;
        const bool isSel = sel.index() == i;
        const auto col = hrbui::layerColour (i);
        const bool heard = mixAudible (pv.data(), i);
        const bool soloed = mixSoloCounts (pv.data(), i);
        const float dim = heard ? 1.0f : 0.38f;
        const int src = isSyn ? juce::roundToInt (pv[(size_t) synParam (k, sfSource)]) : 1;

        if (soloed)
        {
            g.setColour (skc::brass.withAlpha (0.14f));
            g.fillRect (1.0f, y0, W - 2.0f, RH);
        }
        if (isSel)
        {
            g.setColour (col.withAlpha (0.15f * dim + 0.05f));
            g.fillRect (1.0f, y0, W - 2.0f, RH);
            g.setColour (col.withAlpha (dim));
            g.fillRect (1.0f, y0 + 1.0f, 2.5f, RH - 2.0f);
        }
        else if (i & 1)
        {
            g.setColour (skc::bg.withAlpha (0.3f));
            g.fillRect (1.0f, y0, W - 2.0f, RH);
        }
        if (i == kLanes)
        {
            g.setColour (skc::border);
            g.fillRect (1.0f, y0, W - 2.0f, 1.0f);
        }

        // the layer over time (schematic: how it grows or dies away)
        if (src > 0)
        {
            float fa = 0.0f, fb = fBuild;
            int shape = 0;
            switch (i)
            {
                case 0: shape = 0; break;
                case 1: shape = 1; break;
                case 2: shape = 2; break;
                case 3: shape = 3; fa = fBuild * (1.0f - revSec / Lb); break;
                case 4: shape = 4; break;
                case 5: shape = 5; break;
                case 6: shape = 6; fa = fHit; fb = fHit + (1.0f - fHit) * juce::jmin (1.0f, 1.6f / juce::jmax (0.1f, tail)); break;
                case 7: shape = 7; fa = fHit; fb = fHit + (1.0f - fHit) * juce::jmin (1.0f, 0.3f / juce::jmax (0.1f, tail)); break;
                case 8: shape = 8; fa = fHit; fb = fHit + (1.0f - fHit) * juce::jmin (1.0f, (0.6f + 1.8f * weight) / juce::jmax (0.1f, tail)); break;
                case 9: shape = 9; fa = fHit; fb = 1.0f; break;
                default:
                    if (pv[(size_t) synParam (k, sfWhen)] > 0.5f)
                    {
                        shape = 6; fa = fHit;
                        fb = fHit + (1.0f - fHit) * juce::jmin (1.0f, 1.5f * pv[(size_t) synParam (k, sfTime)] / juce::jmax (0.1f, tail));
                    }
                    else shape = 10;
                    break;
            }
            juce::Path env;
            const int steps = 36;
            const float yb = y0 + RH - 1.5f;
            for (int j = 0; j <= steps; ++j)
            {
                const float s = (float) j / (float) steps;
                float e = 0.0f;
                switch (shape)
                {
                    case 0: e = 0.03f + 0.97f * s * s; break;
                    case 1: e = 0.15f + 0.85f * std::pow (s, 1.1f); break;
                    case 2: e = 0.25f + 0.75f * std::pow (s, 1.3f); break;
                    case 3: e = std::pow (s, 1.1f); break;
                    case 4: e = std::pow (s, 2.2f); break;
                    case 5: e = std::pow (s, 1.5f); break;
                    case 6: e = std::exp (-3.0f * s); break;
                    case 7: e = std::exp (-4.0f * s); break;
                    case 8: e = std::exp (-2.2f * s); break;
                    case 10: e = s * s; break;
                    default: e = (s < 0.08f ? s / 0.08f : std::exp (-1.6f * (s - 0.08f))) * (s > 0.9f ? (1.0f - s) * 10.0f : 1.0f); break;
                }
                const float x = X (fa + (fb - fa) * s), y = yb - envH * juce::jlimit (0.0f, 1.0f, e);
                if (j == 0) { env.startNewSubPath (x, yb); env.lineTo (x, y); } else env.lineTo (x, y);
            }
            env.lineTo (X (fb), yb);
            env.closeSubPath();
            const float m = isSyn ? 0.6f : juce::jlimit (0.12f, 1.0f, mix[i]);
            g.setColour (col.withAlpha ((0.18f + 0.42f * m) * dim));
            g.fillPath (env);
            g.setColour (col.withAlpha ((0.35f + 0.5f * m) * dim));
            g.strokePath (env, juce::PathStrokeType (0.8f));
        }

        // its name (bright while it sounds), a mark when its route is edited
        float live = 0.0f;
        if (have && v.playing)
        {
            float mx = 0.0f;
            const int eng = isSyn ? LSyn0 + k : kLane[i].layer;
            for (int s = 0; s < sk::MaxV; ++s) mx = juce::jmax (mx, v.layer[eng][s]);
            live = juce::jmin (1.0f, mx * 3.0f);
        }
        g.setColour (col.withAlpha (dim));
        g.fillEllipse (6.0f, y0 + RH * 0.5f - 2.5f, 5.0f, 5.0f);
        g.setColour ((isSel ? skc::text : skc::dim).interpolatedWith (skc::text, live).withMultipliedAlpha (heard ? 1.0f : 0.55f));
        g.setFont (skc::sans (9.0f, isSel));
        g.drawText (hrbui::kShort[i], juce::Rectangle<float> (15.0f, y0, kTlName - 18.0f, RH), juce::Justification::centredLeft, true);
        if (! isSyn && kLane[i].route >= 0 && pv[(size_t) routeParam (kLane[i].route, fMotion)] > 0.5f)
        {
            g.setColour (col);
            g.fillEllipse (barX - 6.0f, y0 + RH * 0.5f - 1.75f, 3.5f, 3.5f);
        }
        if (isSyn && src == 0)
        {
            g.setColour (skc::dim.withAlpha (0.7f));
            g.setFont (skc::sans (9.0f));
            g.drawText ("off", juce::Rectangle<float> (barX, y0, 60.0f, RH), juce::Justification::centredLeft, false);
        }
    }

    // the hit
    {
        const float xh = X (fHit);
        const float fl = map.hitFlash();
        g.setColour (skc::spark.withAlpha (0.25f + 0.6f * fl));
        g.fillRect (xh - 0.5f, 15.0f, 1.5f + 1.5f * fl, yBottom - 15.0f);
        g.setFont (skc::sans (9.5f, true));
        g.setColour (skc::spark);
        g.drawText ("HIT", juce::Rectangle<float> (xh - 12.0f, 1.0f, 24.0f, 14.0f), juce::Justification::centred, false);
        if (gap > 0.0f)
        {
            g.setColour (skc::bg.withAlpha (0.55f));
            g.fillRect (X (fBuild), kTlHead, X (fHit) - X (fBuild), yBottom - kTlHead);
        }
    }
    // the playhead
    if (have && v.playing)
    {
        const float t = v.play * (len + tail);
        const float x = X (frac (t));
        g.setColour (skc::brass.withAlpha (0.25f));
        g.fillRect (x - 2.5f, 15.0f, 5.0f, yBottom - 15.0f);
        g.setColour (skc::spark);
        g.fillRect (x - 0.75f, 15.0f, 1.5f, yBottom - 15.0f);
    }
    // building the reverse swell
    if (have && v.prep < 0.999f)
    {
        g.setColour (skc::brass);
        g.fillRect (barX, kTlHead - 1.5f, barW * v.prep, 1.5f);
    }

    g.setColour (skc::border);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 3.0f, 1.0f);
}

//==============================================================================
// The hand: fourteen small cards, one per layer
//==============================================================================
HarbingerHand::HarbingerHand (HarbingerProcessor& p, HarbingerMap& m, std::shared_ptr<hrbui::Selection> s)
    : typed (p), map (m), keep (s), sel (*s)
{
    sel.addChangeListener (this);
    startTimerHz (24);
    setTooltip ("Your layers. Click a card to choose it (it lifts, its route shows on the map and its settings open on the big card). "
                "M mutes it, S solos it (click again to un-solo); shift-click M or S clears every solo and mute. Double-click a card to reset its route.");
}

HarbingerHand::~HarbingerHand()
{
    stopTimer();
    sel.removeChangeListener (this);
}

juce::Rectangle<float> HarbingerHand::chipRect (int i) const
{
    constexpr float gap = 4.0f;
    const float w = ((float) getWidth() - gap * (float) (kMixLayers - 1)) / (float) kMixLayers;
    const bool lifted = sel.index() == i;
    return { (float) i * (w + gap), lifted ? 1.0f : 5.0f, w, lifted ? 33.0f : 30.0f };
}

int HarbingerHand::chipAt (juce::Point<float> p) const
{
    constexpr float gap = 4.0f;
    const float w = ((float) getWidth() - gap * (float) (kMixLayers - 1)) / (float) kMixLayers;
    const int i = (int) std::floor (p.x / (w + gap));
    if (i < 0 || i >= kMixLayers || p.x - (float) i * (w + gap) > w) return -1;
    return i;
}

namespace
{
    juce::Rectangle<float> chipM (juce::Rectangle<float> r) { return { r.getX() + 5.0f, r.getBottom() - 14.0f, 14.0f, 10.0f }; }
    juce::Rectangle<float> chipS (juce::Rectangle<float> r) { return { r.getX() + 21.0f, r.getBottom() - 14.0f, 14.0f, 10.0f }; }
}

void HarbingerHand::mouseDown (const juce::MouseEvent& e)
{
    const int i = chipAt (e.position);
    if (i < 0) return;
    const auto r = chipRect (i);
    const auto pt = e.position;
    if (chipM (r).expanded (2.0f, 3.0f).contains (pt)) { hrbui::toggleMute (typed, i, e.mods.isShiftDown()); return; }
    if (chipS (r).expanded (2.0f, 3.0f).contains (pt)) { hrbui::toggleSolo (typed, i, e.mods.isShiftDown()); return; }
    sel.setIndex (i);
}

void HarbingerHand::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int i = chipAt (e.position);
    if (i < 0 || i >= hrbui::kLanes || ! onReset) return;
    const auto r = chipRect (i);
    if (chipM (r).expanded (2.0f, 3.0f).contains (e.position) || chipS (r).expanded (2.0f, 3.0f).contains (e.position)) return;
    onReset (i);
}

void HarbingerHand::paint (juce::Graphics& g)
{
    std::array<float, kNumParams> pv;
    for (int i = 0; i < kNumParams; ++i) pv[(size_t) i] = typed.getParam (i);
    const auto& v = map.current();
    const bool live = map.hasView() && v.playing;

    for (int pass = 0; pass < 2; ++pass)          // the lifted card last, over its neighbours
        for (int i = 0; i < kMixLayers; ++i)
        {
            const bool isSel = sel.index() == i;
            if ((pass == 1) != isSel) continue;
            const bool isSyn = i >= hrbui::kLanes;
            const int k = i - hrbui::kLanes;
            const int src = isSyn ? juce::roundToInt (pv[(size_t) synParam (k, sfSource)]) : 1;
            const bool heard = mixAudible (pv.data(), i) && src > 0;
            const bool muted = pv[(size_t) mixParam (i, mxMute)] > 0.5f;
            const bool soloed = mixSoloCounts (pv.data(), i);
            const auto col = hrbui::layerColour (i);
            const auto r = chipRect (i);
            const float dim = heard ? 1.0f : 0.5f;

            juce::Path body;
            body.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(), 4.0f);
            if (isSel)
            {
                g.setColour (col.withAlpha (0.25f));
                g.fillRoundedRectangle (r.expanded (2.0f), 6.0f);
            }
            g.setGradientFill (juce::ColourGradient (skc::panel.interpolatedWith (col, isSel ? 0.22f : 0.06f), 0.0f, r.getY(),
                                                     skc::panel.darker (0.3f), 0.0f, r.getBottom(), false));
            g.fillPath (body);
            g.setColour (isSel ? col : skc::border);
            g.strokePath (body, juce::PathStrokeType (isSel ? 1.6f : 1.0f));

            // the layer's colour along the top
            g.setColour (col.withAlpha (dim * (isSel ? 1.0f : 0.75f)));
            g.fillRoundedRectangle (r.getX() + 4.0f, r.getY() + 3.0f, r.getWidth() - 8.0f, 2.5f, 1.2f);

            // its name
            g.setColour ((isSel ? skc::text : skc::dim).withMultipliedAlpha (heard ? 1.0f : 0.6f));
            g.setFont (skc::sans (10.0f, isSel));
            g.drawText (hrbui::kShort[i], juce::Rectangle<float> (r.getX() + 2.0f, r.getY() + 6.5f, r.getWidth() - 4.0f, 12.0f), juce::Justification::centred, true);

            // M and S
            auto mini = [&] (juce::Rectangle<float> b, const char* label, bool on, bool usable)
            {
                g.setColour (on ? skc::brass : skc::bg.withAlpha (usable ? 0.7f : 0.35f));
                g.fillRoundedRectangle (b, 2.0f);
                g.setColour (on ? skc::brass : skc::border.withAlpha (usable ? 1.0f : 0.5f));
                g.drawRoundedRectangle (b.reduced (0.5f), 2.0f, 1.0f);
                g.setColour (on ? skc::bg : skc::dim.withAlpha (usable ? 1.0f : 0.5f));
                g.setFont (skc::sans (8.5f, true));
                g.drawText (label, b, juce::Justification::centred, false);
            };
            mini (chipM (r), "M", muted, true);
            mini (chipS (r), "S", soloed, ! (isSyn && src == 0));

            // what it is playing now (a short bar), or "off"
            const juce::Rectangle<float> bar (r.getX() + 39.0f, r.getBottom() - 12.0f, r.getWidth() - 39.0f - 6.0f, 6.0f);
            if (isSyn && src == 0)
            {
                g.setColour (skc::dim.withAlpha (0.7f));
                g.setFont (skc::sans (8.5f));
                g.drawText ("off", bar.expanded (0.0f, 3.0f), juce::Justification::centredLeft, false);
            }
            else
            {
                float lvl = 0.0f;
                if (live)
                {
                    const int eng = isSyn ? LSyn0 + k : hrbui::kLane[i].layer;
                    for (int s = 0; s < sk::MaxV; ++s) lvl = juce::jmax (lvl, v.layer[eng][s]);
                    lvl = juce::jmin (1.0f, lvl * 3.0f);
                }
                g.setColour (skc::bg.withAlpha (0.8f));
                g.fillRoundedRectangle (bar, 2.0f);
                g.setColour (col.withAlpha (0.9f * dim));
                g.fillRoundedRectangle (bar.withWidth (juce::jmax (0.0f, bar.getWidth() * lvl)), 2.0f);
            }

            // a mark when its route is edited
            if (! isSyn && hrbui::kLane[i].route >= 0 && pv[(size_t) routeParam (hrbui::kLane[i].route, fMotion)] > 0.5f)
            {
                g.setColour (col);
                g.fillEllipse (r.getRight() - 8.0f, r.getY() + 7.0f, 3.5f, 3.5f);
            }
        }
}

//==============================================================================
// STEMS
//==============================================================================
HarbingerStemChip::HarbingerStemChip()
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setTooltip ("STEMS: click to render one file per layer group (Build, Hit, Tail, Synths, and your own sound if one is loaded), "
                "then drag them all into your DAW. They skip the loudness target and the tail trim, so together they add up to the mix. "
                "Right-click to render again or show the folder.");
}

void HarbingerStemChip::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced (1.0f);
    const bool isBusy = busy && busy();
    const bool rdy = ready();
    g.setColour (skc::panel.withAlpha (0.95f));
    g.fillRoundedRectangle (b, 3.0f);
    g.setColour (dragging || isMouseOver() ? skc::alert : skc::brass.withAlpha (rdy ? 1.0f : 0.75f));
    g.drawRoundedRectangle (b, 3.0f, 1.2f);

    // three stacked stems
    const float sx = b.getX() + 8.0f, sy = b.getCentreY() - 7.0f;
    for (int k = 0; k < 3; ++k)
    {
        g.setColour (skc::spark.withAlpha (rdy ? 0.9f - 0.2f * (float) k : 0.4f));
        g.fillRoundedRectangle (sx, sy + 5.0f * (float) k, 16.0f - 3.0f * (float) k, 3.0f, 1.2f);
    }
    g.setColour (rdy ? skc::text : skc::dim);
    g.setFont (skc::sans (10.5f, true));
    const juce::String t = isBusy ? juce::String ("RENDERING...") : (rdy ? juce::String ("DRAG STEMS") : juce::String ("STEMS"));
    g.drawFittedText (t, b.withTrimmedLeft (30.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
    if (isBusy)
    {
        const float a = (float) (juce::Time::getMillisecondCounter() % 1000) / 1000.0f;
        g.setColour (skc::brass.withAlpha (0.4f + 0.4f * std::sin (a * juce::MathConstants<float>::twoPi)));
        g.fillEllipse (b.getRight() - 10.0f, b.getCentreY() - 2.5f, 5.0f, 5.0f);
    }
}

void HarbingerStemChip::mouseDown (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu()) return;
    juce::PopupMenu m;
    m.addItem (1, "Render the stems again", ! (busy && busy()));
    m.addItem (2, "Show renders folder", ready());
    m.setLookAndFeel (&getLookAndFeel());   // the menu takes the window's look (a menu has none of its own)
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
        [safe = juce::Component::SafePointer<HarbingerStemChip> (this)] (int r)
        {
            if (safe == nullptr || r == 0) return;
            if (r == 1 && safe->render) safe->render();
            if (r == 2 && safe->files) { const auto f = safe->files(); if (! f.empty()) f[0].revealToUser(); }
        });
}

void HarbingerStemChip::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.mods.isPopupMenu() || e.getDistanceFromDragStart() < 5 || ! ready()) return;
    const auto list = files();
    juce::StringArray paths;
    for (auto& f : list) if (f.existsAsFile()) paths.add (f.getFullPathName());
    if (paths.isEmpty()) return;
    dragging = true;
    repaint();
    if (onDragged) onDragged (list);
    juce::DragAndDropContainer::performExternalDragDropOfFiles (paths, false, this,
        [safe = juce::Component::SafePointer<HarbingerStemChip> (this)]
        {
            if (safe != nullptr) { safe->dragging = false; safe->repaint(); }
        });
}

void HarbingerStemChip::mouseUp (const juce::MouseEvent& e)
{
    dragging = false;
    if (e.mouseWasClicked() && ! e.mods.isPopupMenu() && ! ready() && ! (busy && busy()) && render) render();
    repaint();
}

//==============================================================================
HarbingerActionBar::HarbingerActionBar (std::function<void()> onAudition, std::function<void()> onArm, std::function<void()> onSeed,
                                        std::function<juce::File()> file, std::function<bool()> busy, std::function<void (const juce::File&)> dragged)
{
    audition.onClick = std::move (onAudition);
    arm.onClick = std::move (onArm);
    seed.onClick = std::move (onSeed);
    audition.setTooltip ("Play the whole rise and hit on the track (again to stop).");
    arm.setTooltip ("Arm, then play something on the track: it is recorded and layered into the hit. Click again to cancel.");
    seed.setTooltip ("A different Harbinger: new noise, tones, ticks and tail. Lock Randomness keeps one.");
    addAndMakeVisible (audition);
    addAndMakeVisible (arm);
    addAndMakeVisible (seed);
    clearSound.onClick = [this] { if (onClearSound) onClearSound(); };
    clearSound.setTooltip ("Remove your own sound (recorded with ARM INPUT, or dropped on the window) from the hit. Dimmed when there is none.");
    addAndMakeVisible (clearSound);
    chip.readyText = "DRAG THE HIT";
    chip.busyText = "COMPOSING...";
    chip.file = std::move (file);
    chip.busy = std::move (busy);
    chip.onDragged = std::move (dragged);
    chip.setTooltip ("Drag the rendered rise and hit (stereo, binaural, 5.1 or 7.1, see File format on the card) into your DAW or game project. Right-click to save a copy.");
    addAndMakeVisible (chip);
    addAndMakeVisible (stems);
}

void HarbingerActionBar::resized()
{
    // one column: AUDITION, ARM INPUT, CLEAR SOUND, NEW SEED, the chip to drag the render out, STEMS
    constexpr int n = 6, gap = 3;
    const int h = (getHeight() - gap * (n - 1)) / n;
    juce::Component* col[n] = { &audition, &arm, &clearSound, &seed, &chip, &stems };
    for (int k = 0; k < n; ++k) col[k]->setBounds (0, k * (h + gap), getWidth(), h);
}

void HarbingerActionBar::update (const Dsp::View& v)
{
    arm.setToggleState (v.armed || v.recording, juce::dontSendNotification);
    const juce::String a = v.recording ? "RECORDING" : (v.armed ? "ARMED..." : "ARM INPUT");
    if (arm.getButtonText() != a) arm.setButtonText (a);
    clearSound.setEnabled (hasSound && hasSound());
    audition.setToggleState (v.playing, juce::dontSendNotification);
    const juce::String p = v.prep < 0.999f && ! v.playing ? "PREPARING..." : (v.playing ? "STOP" : "AUDITION");
    if (audition.getButtonText() != p) audition.setButtonText (p);
}

//==============================================================================
HarbingerPlate::HarbingerPlate (HarbingerProcessor& p, std::shared_ptr<hrbui::Selection> s)
    : map (p, *s), timeline (p, map, s), hand (p, map, s)
{
    addAndMakeVisible (map);
    addAndMakeVisible (timeline);
    addAndMakeVisible (hand);
    auto reset = [&p] (int lane) { hrbui::resetLane (p, lane); };
    map.onReset = reset;
    timeline.onReset = reset;
    hand.onReset = reset;
}

void HarbingerPlate::setActions (std::unique_ptr<HarbingerActionBar> a)
{
    actions = std::move (a);
    addAndMakeVisible (*actions);
    resized();
}

void HarbingerPlate::resized()
{
    map.setBounds (0, 0, 400, 170);
    timeline.setBounds (410, 0, getWidth() - 410, 170);
    hand.setBounds (0, 175, getWidth(), 36);
    if (actions != nullptr) actions->setBounds (8, 6, 108, 158);
}

//==============================================================================
// Small controls of the cards
//==============================================================================
HarbingerPick::HarbingerPick (HarbingerProcessor& p, int param, const juce::String& labelText, std::vector<juce::String> names,
                              std::function<void (int)> onPick, int labelWidth)
    : proc (p), idx (param), label (labelText), labelW (labelWidth)
{
    const auto& in = p.info (param);
    for (int c = 0; c < in.numChoices; ++c)
        box.addItem (c < (int) names.size() ? names[(size_t) c] : juce::String (in.choices[c]), c + 1);
    addAndMakeVisible (box);
    setTooltip (p.paramHelp (param));
    box.setTooltip (getTooltip());
    if (onPick)
    {
        sync();
        box.onChange = [this, onPick] { onPick (box.getSelectedItemIndex()); };
    }
    else if (auto* prm = p.state->getParameter (in.id))
        att = std::make_unique<juce::ComboBoxParameterAttachment> (*prm, box);
}

void HarbingerPick::sync()
{
    const int v = juce::jlimit (0, juce::jmax (0, box.getNumItems() - 1), juce::roundToInt (proc.getParam (idx)));
    if (box.getSelectedItemIndex() != v) box.setSelectedItemIndex (v, juce::dontSendNotification);
}

void HarbingerPick::resized() { box.setBounds (labelW, (getHeight() - 20) / 2, getWidth() - labelW, 20); }

void HarbingerPick::paint (juce::Graphics& g)
{
    g.setFont (skc::sans (11.5f));
    g.setColour (skc::dim);
    g.drawText (skc::tr (label), 0, 0, labelW - 4, getHeight(), juce::Justification::centredLeft, true);
}

HarbingerLengthCell::HarbingerLengthCell (HarbingerProcessor& p)
    : proc (p), seconds (p, pSeconds, "Length"), bars (p, pBars, "Length (bars)")
{
    seconds.setStacked (true);
    bars.setStacked (true);
    addAndMakeVisible (seconds);
    addAndMakeVisible (bars);
    update();
}

void HarbingerLengthCell::resized()
{
    seconds.setBounds (getLocalBounds());
    bars.setBounds (getLocalBounds());
}

void HarbingerLengthCell::update()
{
    const bool inBars = proc.getParam (pLenMode) > 0.5f;
    if (bars.isVisible() != inBars) bars.setVisible (inBars);
    if (seconds.isVisible() == inBars) seconds.setVisible (! inBars);
}

void HarbingerMini::paintButton (juce::Graphics& g, bool over, bool)
{
    const auto b = getLocalBounds().toFloat().reduced (0.5f);
    const auto t = tint.isTransparent() ? skc::brass : tint;
    g.setColour (lit ? t : (over ? skc::panel.brighter (0.1f) : skc::panel));
    g.fillRoundedRectangle (b, 3.0f);
    g.setColour (lit ? t : (over ? skc::dim : skc::border));
    g.drawRoundedRectangle (b, 3.0f, 1.0f);
    g.setColour (lit ? skc::bg : skc::dim);
    g.setFont (skc::sans (9.5f, true));
    g.drawText (getButtonText(), b, juce::Justification::centred, false);
}

//==============================================================================
// The big card
//==============================================================================
namespace
{
    struct LaneParam { int param; const char* label; };
    struct LaneDesign { std::vector<LaneParam> main, more; };

    const LaneDesign& designOf (int lane)
    {
        static const std::array<LaneDesign, kLanes> t =
        {{
            { { { pNoiseColor, "Colour" }, { pNoiseCut1, "Start cutoff" }, { pNoiseCut2, "End cutoff" }, { pNoiseRes, "Resonance" }, { pNoiseDrive, "Drive" } },
              { { pNoiseCurve, "Sweep curve" }, { pNoiseOrbit, "Orbit speed" } } },
            { { { pShepVoices, "Voices" }, { pShepClimb, "Climb" }, { pShepWave, "Waveform" }, { pShepTilt, "Brightness" }, { pShepPartner, "Partner level" } },
              { { pShepSpacing, "Octave spacing" }, { pShepAccel, "Acceleration" }, { pShepInterval, "Partner interval" } } },
            { { { pPulseKind, "Sound" }, { pPulseRate1, "Start rate" }, { pPulseRate2, "End rate" }, { pPulsePitch, "Pitch" }, { pPulseDecay, "Decay" } },
              { { pPulseCurve, "Acceleration" }, { pPulseDrop, "Pitch drop" }, { pPulseDrive, "Drive" } } },
            { { { pRevSize, "Size" }, { pRevDecay, "Decay" }, { pRevLength, "Length" }, { pRevTone, "Tone" }, { pRevThump, "Thump" } },
              { { pRevDamp, "Damping" }, { pRevPitch, "Thump pitch" }, { pRevCurve, "Swell curve" } } },
            { { { pSubF1, "Start pitch" }, { pSubF2, "End pitch" }, { pSubHarm, "Harmonics" }, { pSubShape, "Wave shape" }, { pSubDrive, "Drive" } },
              { { pSubCurve, "Glide curve" }, { pSubRise, "Swell curve" } } },
            { { { pScrapePitch, "Pitch" }, { pScrapeClimb, "Climb" }, { pScrapeGrit, "Grit" }, { pScrapeMetal, "Metal" }, { pScrapeGate, "Chatter" } },
              { { pScrapeSpeed, "Speed" }, { pScrapeRes, "Resonance" }, { pScrapeDrive, "Drive" } } },
            { { { pBoomF1, "Start pitch" }, { pBoomF2, "End pitch" }, { pBoomDecay, "Decay" }, { pBoomClick, "Click" }, { pBoomSat, "Saturation" } },
              { { pBoomDropTime, "Drop time" }, { pBoomHarm, "Harmonics" } } },
            { { { pCrackLen, "Length" }, { pCrackBright, "Brightness" }, { pCrackSnap, "Snap" }, { pCrackBody, "Body" }, { pCrackDrive, "Drive" } },
              { { pCrackColor, "Noise colour" }, { pCrackBurst, "Surround burst" } } },
            { { { pBodyMaterial, "Material" }, { pBodyPitch, "Tuning" }, { pBodyDecay, "Decay" }, { pBodyDamp, "Damping" }, { pBodySoft, "Mallet" } },
              { { pBodyStretch, "Mode stretch" }, { pBodyBlend, "Material mix" }, { pBodyModes, "Modes" } } },
            { { { pTailSize, "Size" }, { pTailDecay, "Decay" }, { pTailDamp, "Damping" }, { pTailPre, "Pre-delay" }, { pTailMod, "Movement" } },
              { { pTailDiffuse, "Diffusion" }, { pTailHpf, "Low cut" }, { pTailBloom, "Bloom time" } } },
        }};
        return t[(size_t) juce::jlimit (0, kLanes - 1, lane)];
    }

    bool isChoiceParam (HarbingerProcessor& p, int idx) { return p.info (idx).numChoices > 0; }
}

template <class C>
C* HarbingerLayerCard::own (Page& pg, std::unique_ptr<C> c)
{
    auto* raw = c.get();
    addChildComponent (*c);
    pg.owned.push_back (std::move (c));
    return raw;
}

HarbingerLayerCard::HarbingerLayerCard (HarbingerProcessor& p, HarbingerMap& m, std::shared_ptr<hrbui::Selection> s)
    : typed (p), map (m), keep (s), sel (*s)
{
    addAndMakeVisible (mute);
    addAndMakeVisible (solo);
    addChildComponent (moreBtn);
    addChildComponent (resetBtn);
    mute.setTooltip ("Silence this layer. Nothing else changes. Shift-click clears every solo and mute.");
    solo.setTooltip ("Hear only the soloed layers (click again to un-solo). Shift-click clears every solo and mute. A Synth whose source is Off cannot be soloed.");
    moreBtn.setTooltip ("Show or hide this layer's less used sound settings.");
    resetBtn.setTooltip ("Put this layer back on its composed route (Motion Auto).");
    mute.onClick = [this] { hrbui::toggleMute (typed, sel.index(), juce::ModifierKeys::currentModifiers.isShiftDown()); update(); };
    solo.onClick = [this] { hrbui::toggleSolo (typed, sel.index(), juce::ModifierKeys::currentModifiers.isShiftDown()); update(); };
    moreBtn.onClick = [this] { showMore = ! showMore; layoutPage(); update(); repaint(); };
    resetBtn.onClick = [this] { hrbui::resetLane (typed, sel.lane); update(); };
    sel.addChangeListener (this);
    apply();
}

HarbingerLayerCard::~HarbingerLayerCard() { sel.removeChangeListener (this); }

int HarbingerLayerCard::heightOf (juce::Component* c) const
{
    if (auto* n = dynamic_cast<sk::ui::Note*> (c)) return n->heightFor ((getWidth() - 12) / 2) + 2;
    return kCell;
}

void HarbingerLayerCard::build (int layer)
{
    auto& pg = pages[(size_t) layer];
    pg.built = true;
    auto row = [&] (int param, const juce::String& label)
    {
        auto r = std::make_unique<sk::ui::Row> (typed, param, label);
        r->setStacked (true);
        return own (pg, std::move (r));
    };
    auto pick = [&] (int param, const juce::String& label, std::vector<juce::String> names = {}, std::function<void (int)> cb = {})
    {
        return own (pg, std::make_unique<HarbingerPick> (typed, param, label, std::move (names), std::move (cb), 56));
    };

    if (layer < hrbui::kLanes)
    {
        const auto& L = kLane[layer];
        pg.left.push_back (row (mixParam (layer, mxLevel), "Level"));
        if (L.route >= 0)
        {
            const int route = L.route;
            pg.motion = pick (routeParam (route, fMotion), "Motion", {}, [this, route] (int mo) { hrbui::setMotion (typed, route, mo); update(); });
            pg.left.push_back (pg.motion);
            for (auto f : { std::make_pair ((int) fStartAz, "Start angle"), std::make_pair ((int) fEndAz, "End angle"),
                            std::make_pair ((int) fStartDist, "Start distance"), std::make_pair ((int) fEndDist, "End distance") })
            {
                auto* r = row (routeParam (route, f.first), f.second);
                pg.left.push_back (r);
                pg.routeRows.push_back (r);
            }
            pg.left.push_back (row (routeParam (route, fWidth), "Width"));
        }
        else
        {
            pg.left.push_back (row (L.widthParam, "Front width"));
            pg.left.push_back (own (pg, std::make_unique<sk::ui::Note> ("Lives in the front left / right and the LFE only; Width narrows the pair toward the centre.")));
        }
        const auto& d = designOf (layer);
        auto add = [&] (const LaneParam& e, std::vector<juce::Component*>& to)
        {
            if (isChoiceParam (typed, e.param)) to.push_back (pick (e.param, e.label));
            else to.push_back (row (e.param, e.label));
        };
        for (auto& e : d.main) add (e, pg.right);
        for (auto& e : d.more) add (e, pg.more);
    }
    else
    {
        const int k = layer - hrbui::kLanes;
        pg.left.push_back (pick (synParam (k, sfSource), "Source", { "Off", "Noise", "Saw", "Square", "Your sound" }));
        pg.left.push_back (pick (synParam (k, sfWhen), "When", { "Build", "Hit" }));
        pg.left.push_back (pick (synParam (k, sfFilter), "Filter"));
        auto* time = row (synParam (k, sfTime), "Time (Hit)");
        pg.left.push_back (time);
        pg.left.push_back (row (synParam (k, sfAngle), "Angle"));
        // (the synth's mixer Level shares its id with its design Level in this build, so there is only one slider until the ids differ)
        if (juce::String (typed.info (mixParam (layer, mxLevel)).id) != juce::String (typed.info (synParam (k, sfLevel)).id))
            pg.left.push_back (row (mixParam (layer, mxLevel), "Mix level"));
        pg.right.push_back (row (synParam (k, sfLevel), "Level"));
        for (auto f : { std::make_pair ((int) sfPitch1, "Pitch start"), std::make_pair ((int) sfPitch2, "Pitch end"), std::make_pair ((int) sfCut1, "Cutoff start"),
                        std::make_pair ((int) sfCut2, "Cutoff end"), std::make_pair ((int) sfRes, "Resonance") })
        {
            auto* r = row (synParam (k, f.first), f.second);
            pg.right.push_back (r);
            pg.synRows.push_back (r);
        }
        pg.synRows.push_back (static_cast<sk::ui::Row*> (time));
    }
}

void HarbingerLayerCard::apply()
{
    const int idx = sel.index();
    if (! pages[(size_t) idx].built) build (idx);
    if (shown >= 0 && shown != idx) for (auto& c : pages[(size_t) shown].owned) c->setVisible (false);
    shown = idx;
    showMore = false;
    layoutPage();
    update();
    repaint();
}

void HarbingerLayerCard::layoutPage()
{
    if (shown < 0) return;
    auto& pg = pages[(size_t) shown];
    const int w = getWidth();
    const int colW = (w - 12) / 2, x2 = colW + 12;
    const int top = kTitleH + 2 + kCaptionH;
    for (auto& c : pg.owned) c->setVisible (false);
    auto place = [&] (const std::vector<juce::Component*>& list, int x)
    {
        int y = top;
        for (auto* c : list)
        {
            const int h = heightOf (c);
            c->setBounds (x, y, colW, h);
            c->setVisible (true);
            y += h;
        }
    };
    place (pg.left, 0);
    place (showMore ? pg.more : pg.right, x2);
    const bool lane = shown < hrbui::kLanes;
    moreBtn.setVisible (! pg.more.empty());
    moreBtn.setButtonText (showMore ? "BASIC" : "MORE");
    moreBtn.setBounds (x2 + colW - 44, kTitleH + 1, 44, 14);
    resetBtn.setVisible (lane);
    resetBtn.setBounds (colW - 44, kTitleH + 1, 44, 14);
    mute.setBounds (w - 40, 3, 18, 17);
    solo.setBounds (w - 20, 3, 18, 17);
}

void HarbingerLayerCard::resized() { layoutPage(); }

void HarbingerLayerCard::update()
{
    if (shown < 0) return;
    auto& pg = pages[(size_t) shown];
    const auto col = hrbui::layerColour (shown);
    mute.tint = solo.tint = col;
    const bool m = typed.getParam (mixParam (shown, mxMute)) > 0.5f, s = typed.getParam (mixParam (shown, mxSolo)) > 0.5f;
    if (mute.lit != m || solo.lit != s) { mute.lit = m; solo.lit = s; mute.repaint(); solo.repaint(); }

    if (shown < hrbui::kLanes)
    {
        const int r = kLane[shown].route;
        if (r >= 0 && pg.routeRows.size() == 4)
        {
            const int mo = juce::roundToInt (typed.getParam (routeParam (r, fMotion)));
            pg.routeRows[0]->setDimmed (mo == mAuto, "pick a Motion");
            pg.routeRows[1]->setDimmed (mo == mAuto || mo == mStatic, mo == mAuto ? "pick a Motion" : "Static: unused");
            pg.routeRows[2]->setDimmed (mo == mAuto, "pick a Motion");
            pg.routeRows[3]->setDimmed (mo == mAuto || mo == mStatic, mo == mAuto ? "pick a Motion" : "Static: unused");
            if (pg.motion != nullptr) pg.motion->sync();
        }
    }
    else if (pg.synRows.size() == 6)
    {
        const int k = shown - hrbui::kLanes;
        const int src = juce::roundToInt (typed.getParam (synParam (k, sfSource)));
        const int flt = juce::roundToInt (typed.getParam (synParam (k, sfFilter)));
        const int when = juce::roundToInt (typed.getParam (synParam (k, sfWhen)));
        const bool pitch = src == 2 || src == 3, filt = src > 0 && flt > 0;
        const bool used[6] = { pitch, pitch, filt, filt, filt, src > 0 && when == 1 };
        for (size_t i = 0; i < 6; ++i) pg.synRows[i]->setDimmed (! used[i]);
    }
    repaint (0, 0, getWidth(), kTitleH + kCaptionH + 4);
}

void HarbingerLayerCard::paint (juce::Graphics& g)
{
    if (shown < 0) return;
    const bool syn = shown >= hrbui::kLanes;
    const auto col = hrbui::layerColour (shown);
    const int w = getWidth(), colW = (w - 12) / 2, x2 = colW + 12;
    const juce::String name = syn ? "SYNTH " + juce::String::charToString ((juce::juce_wchar) ('A' + shown - hrbui::kLanes)) : juce::String (kLane[shown].name).toUpperCase();

    g.setColour (col);
    g.fillEllipse (2.0f, 7.0f, 9.0f, 9.0f);
    const auto f = grimoire::on() ? grimoire::display (15.0f) : skc::title (12.0f);
    g.setFont (f);
    g.setColour (skc::text);
    const float nw = juce::GlyphArrangement::getStringWidth (f, name);
    g.drawText (name, 17, 0, (int) nw + 6, kTitleH, juce::Justification::centredLeft, false);

    juce::String tag;
    if (syn) tag = juce::String (kSynSources[juce::jlimit (0, 4, juce::roundToInt (typed.getParam (synParam (shown - hrbui::kLanes, sfSource))))]);
    else if (kLane[shown].route < 0) tag = "front pair + LFE";
    else tag = typed.getParam (routeParam (kLane[shown].route, fMotion)) > 0.5f ? "your route" : "composed route";
    const float tx = 17.0f + nw + 12.0f, tw = (float) (w - 44) - tx;
    if (tw > 30.0f)
    {
        g.setColour (skc::dim);
        g.setFont (skc::sans (10.0f));
        g.drawText (tag, juce::Rectangle<float> (tx, 0.0f, tw, (float) kTitleH), juce::Justification::centredLeft, true);
    }
    g.setColour (col.withAlpha (0.35f));
    g.fillRect (0, kTitleH - 1, w, 1);

    g.setColour (skc::brass);
    g.setFont (skc::sans (9.5f, true).withExtraKerningFactor (0.14f));
    const juce::String c1 = syn ? "SOURCE" : (kLane[shown].route < 0 ? "LEVEL & WIDTH" : "LEVEL & ROUTE");
    const juce::String c2 = showMore ? "MORE SOUND" : "SOUND";
    g.drawText (c1, 0, kTitleH + 2, colW - 46, kCaptionH, juce::Justification::centredLeft, true);
    g.drawText (c2, x2, kTitleH + 2, colW - 46, kCaptionH, juce::Justification::centredLeft, true);
}

//==============================================================================
// The pictures on the macro cards (viewBox 150 x 46). Deterministic; each reads every parameter on its card.
//==============================================================================
namespace
{
    float n01 (HarbingerProcessor& p, int idx)
    {
        const auto& in = p.info (idx);
        return juce::jlimit (0.0f, 1.0f, (p.getParam (idx) - in.lo) / (in.hi - in.lo));
    }

    void enterArt (juce::Graphics& g, juce::Rectangle<float> box)
    {
        const float s = box.getHeight() / 46.0f;
        g.addTransform (juce::AffineTransform::scale (s).translated (box.getCentreX() - 75.0f * s, box.getY()));
    }

    // THE RISE: Character = the shape of the build, Length unit and Length = the ticks and where the hit lands, Gap = the dark inhale, Intensity = the height
    void drawRiseArt (juce::Graphics& g, juce::Rectangle<float> box, HarbingerProcessor& p)
    {
        enterArt (g, box);
        const auto gold = skc::brass, dimGold = skc::brass.withAlpha (0.45f);
        const int ch = juce::jlimit (0, 5, juce::roundToInt (p.getParam (pCharacter)));
        const bool inBars = p.getParam (pLenMode) > 0.5f;
        const float len01 = inBars ? n01 (p, pBars) : std::sqrt (n01 (p, pSeconds));
        const float gap01 = n01 (p, pGap), inten = n01 (p, pIntensity);
        const float x0 = 8.0f, hx = 52.0f + 78.0f * len01, base = 40.0f;
        const float gw = 14.0f * gap01, xr = hx - gw;
        const float amp = 12.0f + 24.0f * (0.25f + 0.75f * inten);

        g.setColour (dimGold);
        g.drawLine (x0, base, 146.0f, base, 1.0f);
        const int nt = inBars ? juce::roundToInt (p.getParam (pBars)) : juce::jlimit (2, 20, juce::roundToInt (p.getParam (pSeconds)));
        for (int k = 0; k <= nt; ++k)
        {
            const float x = x0 + (hx - x0) * (float) k / (float) nt;
            g.drawLine (x, base, x, base + (inBars ? 4.5f : 2.0f), 1.0f);
        }
        if (gw > 0.5f)
        {
            g.setColour (skc::rust.withAlpha (0.2f));
            g.fillRect (xr, 8.0f, gw, base - 8.0f);
            g.setColour (skc::rust.withAlpha (0.6f));
            g.drawLine (xr, 8.0f, xr, base, 1.0f);
        }
        if (ch == 4)
        {
            g.setColour (gold);
            for (int k = 0; k < 15; ++k)
            {
                const float u = (float) k / 14.0f;
                const float x = x0 + (xr - x0) * (1.0f - std::pow (1.0f - u, 1.7f));
                g.drawLine (x, base, x, base - amp * (0.25f + 0.75f * u), 1.6f);
            }
        }
        else
        {
            juce::Path line, fill;
            fill.startNewSubPath (x0, base);
            for (int i = 0; i <= 48; ++i)
            {
                const float t = (float) i / 48.0f;
                float f = 0.0f;
                switch (ch)
                {
                    case 0: f = std::pow (t, 2.2f); break;
                    case 1: f = std::pow (t, 1.5f) * (1.0f + 0.18f * std::sin (t * 46.0f)); break;
                    case 2: f = std::floor (t * 6.0f + 0.5f) / 6.0f * 0.9f + 0.1f * t; break;
                    case 3: f = std::floor (t * 12.0f) / 12.0f * 0.85f + 0.15f * t * t; break;
                    default: f = std::pow (t, 1.3f); break;
                }
                const float x = x0 + (xr - x0) * t, y = base - amp * juce::jlimit (0.0f, 1.2f, f);
                if (i == 0) line.startNewSubPath (x, y); else line.lineTo (x, y);
                fill.lineTo (x, y);
            }
            fill.lineTo (xr, base);
            fill.closeSubPath();
            g.setColour (gold.withAlpha (0.16f));
            g.fillPath (fill);
            g.setColour (gold);
            g.strokePath (line, juce::PathStrokeType (1.4f));
        }
        // the hit and its tail
        g.setColour (skc::spark);
        g.drawLine (hx, base, hx, base - amp * 1.1f, 1.6f);
        juce::Path tail;
        tail.startNewSubPath (hx, base - amp * 0.8f);
        for (int i = 1; i <= 20; ++i)
        {
            const float t = (float) i / 20.0f;
            tail.lineTo (hx + (146.0f - hx) * t, base - amp * 0.8f * std::exp (-3.0f * t));
        }
        g.setColour (gold.withAlpha (0.7f));
        g.strokePath (tail, juce::PathStrokeType (1.0f));
    }

    // THE HIT: Hit kind = the shape, Weight = the body, Brightness = the rays, Tail = how long it rings, Own sound = the dashed wave
    void drawHitArt (juce::Graphics& g, juce::Rectangle<float> box, HarbingerProcessor& p)
    {
        enterArt (g, box);
        const auto gold = skc::brass, dimGold = skc::brass.withAlpha (0.45f);
        const int hk = juce::jlimit (0, 4, juce::roundToInt (p.getParam (pHitKind)));
        const float weight = n01 (p, pWeight), bright = n01 (p, pBright), tail01 = n01 (p, pTail), own = n01 (p, pOwn);
        const float base = 41.0f;
        const float hx = hk == 4 ? 56.0f : 22.0f;
        static const float peakK[5] = { 34.0f, 38.0f, 16.0f, 20.0f, 38.0f }, widK[5] = { 1.0f, 0.45f, 1.6f, 0.35f, 0.9f };
        const float peak = peakK[hk] * (0.55f + 0.45f * weight);
        const float len = juce::jmin (146.0f - hx, (20.0f + 100.0f * tail01) * widK[hk]);

        g.setColour (dimGold);
        g.drawLine (8.0f, base, 146.0f, base, 1.0f);
        if (hk == 4)
        {
            const float dashes[] = { 3.0f, 3.0f };
            g.setColour (skc::rust.withAlpha (0.7f));
            g.drawDashedLine (juce::Line<float> (10.0f, base - 1.0f, hx - 2.0f, base - 1.0f), dashes, 2, 1.0f);
        }
        // the body: a band under the envelope, thicker with Weight
        g.setColour (gold.withAlpha (0.28f));
        g.fillRect (hx, base - (3.0f + 11.0f * weight), len * 1.1f, 3.0f + 11.0f * weight);
        juce::Path env;
        env.startNewSubPath (hx - 1.0f, base);
        env.lineTo (hx, base - peak);
        for (int i = 1; i <= 40; ++i)
        {
            const float t = (float) i / 40.0f;
            env.lineTo (hx + len * t, base - peak * std::exp (-3.2f * t));
        }
        env.lineTo (hx + len, base);
        env.closeSubPath();
        g.setColour (gold.withAlpha (0.18f));
        g.fillPath (env);
        g.setColour (gold);
        g.strokePath (env, juce::PathStrokeType (1.3f));
        if (hk == 3)       // Stinger: rings high above
            for (int k = 0; k < 3; ++k)
            {
                g.setColour (skc::spark.withAlpha (0.8f - 0.2f * (float) k));
                g.drawLine (hx + 2.0f, 6.0f + 4.0f * (float) k, hx + 2.0f + len * (1.0f - 0.25f * (float) k), 6.0f + 4.0f * (float) k, 1.0f);
            }
        // brightness: rays from the peak
        const int rays = 2 + juce::roundToInt (8.0f * bright);
        for (int k = 0; k < rays; ++k)
        {
            const float a = (-70.0f + 140.0f * (float) k / (float) juce::jmax (1, rays - 1)) * juce::MathConstants<float>::pi / 180.0f;
            const float l = 4.0f + 7.0f * bright;
            const float px = hx, py = base - peak;
            g.setColour (skc::spark.withAlpha (0.25f + 0.6f * bright));
            g.drawLine (px + std::sin (a) * 3.0f, py - std::cos (a) * 3.0f, px + std::sin (a) * (3.0f + l), py - std::cos (a) * (3.0f + l), 1.0f);
        }
        // your own sound: a dashed wave, stronger with the level
        if (own > 0.02f)
        {
            juce::Path w;
            const float x1 = hx + 6.0f, x2 = x1 + 20.0f + 70.0f * own;
            for (int i = 0; i <= 40; ++i)
            {
                const float t = (float) i / 40.0f;
                const float x = x1 + (x2 - x1) * t, y = base - 6.0f - 3.0f * own * std::sin (t * 40.0f) * (1.0f - t);
                if (i == 0) w.startNewSubPath (x, y); else w.lineTo (x, y);
            }
            juce::Path dashed;
            const float dashes[] = { 2.0f, 2.0f };
            juce::PathStrokeType (1.0f).createDashedStroke (dashed, w, dashes, 2);
            g.setColour (skc::text.withAlpha (0.25f + 0.55f * own));
            g.fillPath (dashed);
        }
    }

    // THE SEAL: File format = the speakers, Surround = how far they stand and spread, Output = the bar, Ceiling = the lid, Loudness = the target mark
    void drawSealArt (juce::Graphics& g, juce::Rectangle<float> box, HarbingerProcessor& p)
    {
        enterArt (g, box);
        const auto gold = skc::brass, dimGold = skc::brass.withAlpha (0.45f);
        const int fmt = juce::jlimit (0, 4, juce::roundToInt (p.getParam (pFormat)));
        const int target = juce::jlimit (0, 5, juce::roundToInt (p.getParam (pLoudTarget)));
        const float spread = n01 (p, pSpread), out = n01 (p, pOutput), ceil = n01 (p, pCeiling);
        const float cx = 46.0f, cy = 24.0f, rx = 10.0f + 26.0f * spread, ry = 6.0f + 16.0f * spread;

        g.setColour (dimGold);
        g.drawEllipse (cx - rx, cy - ry, rx * 2.0f, ry * 2.0f, 1.0f);
        g.setColour (skc::text);
        g.fillEllipse (cx - 1.8f, cy - 1.8f, 3.6f, 3.6f);
        auto dot = [&] (float deg, bool lit)
        {
            const float a = deg * juce::MathConstants<float>::pi / 180.0f;
            g.setColour (lit ? skc::spark : gold);
            g.fillEllipse (cx + rx * std::sin (a) - 2.6f, cy - ry * std::cos (a) - 2.6f, 5.2f, 5.2f);
        };
        if (fmt == 2)      // binaural: two ears
        {
            for (float sgn : { -1.0f, 1.0f })
            {
                juce::Path ear;
                ear.addCentredArc (cx + sgn * (4.0f + 4.0f * spread), cy, 3.0f, 5.0f, 0.0f, sgn > 0 ? 0.3f : juce::MathConstants<float>::pi + 0.3f,
                                   sgn > 0 ? juce::MathConstants<float>::pi - 0.3f : juce::MathConstants<float>::twoPi - 0.3f, true);
                g.setColour (skc::spark);
                g.strokePath (ear, juce::PathStrokeType (1.4f));
            }
        }
        else if (fmt == 1) { dot (-30.0f, false); dot (30.0f, false); }
        else
        {
            const bool seven = fmt == 4;
            const float degs5[] = { 0.0f, -30.0f, 30.0f, -110.0f, 110.0f };
            const float degs7[] = { 0.0f, -30.0f, 30.0f, -90.0f, 90.0f, -150.0f, 150.0f };
            if (seven) for (float d : degs7) dot (d, false);
            else for (float d : degs5) dot (d, fmt == 0);
            g.setColour (gold);
            g.fillRect (cx - 3.0f, cy + ry * 0.45f - 2.0f, 6.0f, 4.0f);
        }
        // the meter: output, ceiling lid, loudness target
        const juce::Rectangle<float> m (104.0f, 4.0f, 24.0f, 38.0f);
        g.setColour (skc::bg.withAlpha (0.6f));
        g.fillRect (m);
        g.setColour (skc::border);
        g.drawRect (m, 1.0f);
        const float lidY = m.getBottom() - m.getHeight() * ceil;
        const float outY = m.getBottom() - m.getHeight() * out;
        g.setColour (gold.withAlpha (target > 0 ? 0.25f : 0.8f));
        g.fillRect (juce::Rectangle<float> (m.getX() + 3.0f, juce::jmax (lidY, outY), m.getWidth() - 6.0f, m.getBottom() - juce::jmax (lidY, outY)));
        const float dashes[] = { 2.5f, 2.0f };
        g.setColour (skc::rust);
        g.drawDashedLine (juce::Line<float> (m.getX() - 4.0f, lidY, m.getRight() + 4.0f, lidY), dashes, 2, 1.0f);
        if (target > 0)
        {
            static const float level[6] = { 0.0f, 0.92f, 0.85f, 0.6f, 0.5f, 0.3f };
            const float ty = m.getBottom() - m.getHeight() * level[target];
            juce::Path d;
            d.addQuadrilateral (m.getX() - 6.0f, ty, m.getX() - 2.0f, ty - 3.5f, m.getX() + 2.0f, ty, m.getX() - 2.0f, ty + 3.5f);
            g.setColour (skc::spark);
            g.fillPath (d);
            g.drawLine (m.getX() + 2.0f, ty, m.getRight() - 3.0f, ty, 1.2f);
        }
    }
}

//==============================================================================
void HarbingerGear::paintButton (juce::Graphics& g, bool over, bool down)
{
    const auto c = getLocalBounds().toFloat().getCentre();
    g.setColour (down ? skc::text : (over ? skc::text.withAlpha (0.9f) : skc::brass));
    for (int i = 0; i < 8; ++i)
    {
        const float a = (float) i / 8.0f * juce::MathConstants<float>::twoPi;
        g.drawLine (c.x + 5.0f * std::sin (a), c.y - 5.0f * std::cos (a), c.x + 7.5f * std::sin (a), c.y - 7.5f * std::cos (a), 2.2f);
    }
    g.drawEllipse (c.x - 5.0f, c.y - 5.0f, 10.0f, 10.0f, 1.5f);
    g.drawEllipse (c.x - 2.0f, c.y - 2.0f, 4.0f, 4.0f, 1.1f);
}

namespace
{
    using sk::ui::Row;

    class Caption : public juce::Component
    {
    public:
        explicit Caption (const juce::String& t) : text (t) { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics& g) override
        {
            g.setColour (skc::brass);
            g.setFont (skc::sans (9.5f, true).withExtraKerningFactor (0.14f));
            g.drawText (text, getLocalBounds(), juce::Justification::centredLeft, true);
        }
    private:
        juce::String text;
    };

    // The gear's callout: listening, rendering and the rarely used settings.
    class SettingsPanel : public juce::Component, private juce::Timer
    {
    public:
        SettingsPanel (HarbingerProcessor& p, std::function<void()> onLoad, std::function<void()> onForget, std::function<juce::String()> soundName)
            : proc (p), name (std::move (soundName))
        {
            headphones = std::make_unique<sk::ui::ToggleRow> (p, p.headphonesParam(), "Headphones (Binaural)");
            lfe = std::make_unique<Row> (p, p.lfeParam(), "LFE Send");
            lock = std::make_unique<sk::ui::ToggleRow> (p, p.lockParam(), "Lock Randomness (repeatable)");
            follow = std::make_unique<sk::ui::ToggleRow> (p, pFollow, "Start with host");
            trim = std::make_unique<sk::ui::ToggleRow> (p, pTailTrim, "Trim tail (no dead air)");
            int y = 30;
            for (juce::Component* c : { (juce::Component*) headphones.get(), (juce::Component*) lfe.get(), (juce::Component*) lock.get(),
                                        (juce::Component*) follow.get(), (juce::Component*) trim.get() })
            {
                c->setBounds (14, y, 272, 22);
                addAndMakeVisible (*c);
                y += 26;
            }
            y += 6;
            auto cap = std::make_unique<Caption> ("YOUR SOUND IN THE HIT");
            cap->setBounds (14, y, 272, 16);
            addAndMakeVisible (*cap);
            captions.push_back (std::move (cap));
            y += 20;
            nameY = y;
            y += 20;
            load = std::make_unique<sk::ui::TextButton> ("LOAD FILE");
            forget = std::make_unique<sk::ui::TextButton> ("FORGET SOUND");
            load->onClick = std::move (onLoad);
            forget->onClick = std::move (onForget);
            load->setTooltip ("Load a sound file to layer into the hit (or drop one on the window).");
            forget->setTooltip ("Remove your own sound from the hit.");
            load->setBounds (14, y, 134, 26);
            forget->setBounds (152, y, 134, 26);
            addAndMakeVisible (*load);
            addAndMakeVisible (*forget);
            y += 26 + 10;
            auto cap2 = std::make_unique<Caption> ("ROUTES AND MIXER");
            cap2->setBounds (14, y, 272, 16);
            addAndMakeVisible (*cap2);
            captions.push_back (std::move (cap2));
            y += 20;
            resetRoutes = std::make_unique<sk::ui::TextButton> ("RESET ALL ROUTES");
            clear = std::make_unique<sk::ui::TextButton> ("CLEAR M / S");
            resetRoutes->onClick = [this] { hrbui::resetAll (proc); };
            clear->onClick = [this] { hrbui::clearMix (proc); };
            resetRoutes->setTooltip ("Put every layer back on its composed route (mute, solo and level stay).");
            clear->setTooltip ("Undo every solo and mute.");
            resetRoutes->setBounds (14, y, 134, 26);
            clear->setBounds (152, y, 134, 26);
            addAndMakeVisible (*resetRoutes);
            addAndMakeVisible (*clear);
            setSize (300, y + 26 + 14);
            update();
            sk::motion::decorateSliders (*this);
            startTimerHz (5);
        }
        ~SettingsPanel() override { stopTimer(); }

        void paint (juce::Graphics& g) override
        {
            g.fillAll (skc::panel);
            g.setColour (skc::brass);
            g.setFont ((grimoire::on() ? grimoire::display (13.0f) : skc::title (10.5f)).withExtraKerningFactor (0.15f));
            g.drawText ("LISTENING & RENDERING", 14, 8, 272, 16, juce::Justification::centredLeft, false);
            g.setColour (skc::dim);
            g.setFont (skc::sans (11.0f));
            const auto n = name();
            g.drawText (n.isNotEmpty() ? n : juce::String ("no sound loaded"), 14, nameY, 272, 18, juce::Justification::centredLeft, true);
        }

    private:
        void timerCallback() override { update(); }
        void update()
        {
            const bool surround = proc.getOutputMode() >= 2;
            lfe->setDimmed (! surround, "5.1 / 7.1 only");
            headphones->setAlpha (surround ? 0.4f : 1.0f);
            headphones->setInterceptsMouseClicks (! surround, ! surround);
        }

        HarbingerProcessor& proc;
        std::function<juce::String()> name;
        int nameY = 0;
        std::unique_ptr<sk::ui::ToggleRow> headphones, lock, follow, trim;
        std::unique_ptr<Row> lfe;
        std::unique_ptr<sk::ui::TextButton> load, forget, resetRoutes, clear;
        std::vector<std::unique_ptr<Caption>> captions;
    };
}

//==============================================================================
// The editor
//==============================================================================
HarbingerEditor::HarbingerEditor (HarbingerProcessor& p)
    : Editor (p, { "Har", "binger", "the rise before the impact, placed in the room around you",
                   "HARBINGER", "RISE AND IMPACT DESIGNER", { "RISE" }, sk::ui::Emblem::comet, 3, "BOOK IV", 4, 5 }),
      typed (p), board (p, selection), sound (p), set (p)
{
    setMap (board);

    // AUDITION / ARM INPUT / NEW SEED / the drag chip / STEMS: one column over the left edge of the map
    auto bar = std::make_unique<HarbingerActionBar> (
        [this] { typed.sendCommand (cmdPlay); },
        [this] { typed.sendCommand (cmdArm); },
        [this] { typed.reroll(); },
        [this] { const auto f = set.files(); return f.empty() ? juce::File() : f[0]; },
        [this] { return set.busy(); },
        [this] (const juce::File& f) { set.keep ({ f }); });
    bar->onClearSound = [this] { sound.forget(); msg = "Your sound was removed from the hit."; msgTicks = 30; };
    bar->hasSound = [this] { return sound.hasSound(); };
    auto mode = [this] { return board.map.hasView() ? board.map.current().mode : 0; };
    auto bpm = [this] { return board.map.hasView() ? (double) board.map.current().bpm : 120.0; };
    bar->stems.render = [this, mode, bpm] { set.requestStems (mode(), bpm()); };
    bar->stems.files = [this] { return set.stems(); };
    bar->stems.busy = [this] { return set.stemsBusy(); };
    bar->stems.fresh = [this, mode, bpm] { return set.stemsFresh (mode(), bpm()); };
    bar->stems.onDragged = [this] (const std::vector<juce::File>& f) { set.keep (f); };
    board.setActions (std::move (bar));

    gear = plate (std::make_unique<HarbingerGear>(), { 836, 1, 20, 17 });
    gear->onClick = [this] { openSettings(); };

    auto art = [this] (void (*fn) (juce::Graphics&, juce::Rectangle<float>, HarbingerProcessor&))
    {
        return std::function<void (juce::Graphics&, juce::Rectangle<float>)> ([this, fn] (juce::Graphics& g, juce::Rectangle<float> box) { fn (g, box, typed); });
    };
    auto pick = [this] (int param, const juce::String& label, std::vector<juce::String> names = {})
    {
        auto pk = std::make_unique<HarbingerPick> (typed, param, label, std::move (names), std::function<void (int)>(), 56);
        return custom (0, std::move (pk), 26);
    };

    // I. THE RISE
    wideCard (0, "THE RISE", "how it builds", art (drawRiseArt));
    pick (pCharacter, "Character");
    lenUnit = pick (pLenMode, "Length unit");
    lengthCell = custom (0, std::make_unique<HarbingerLengthCell> (p), 30);
    row (0, pGap, "Pre-hit gap");
    row (0, pIntensity);

    // II. THE HIT
    wideCard (0, "THE HIT", "what lands", art (drawHitArt));
    pick (pHitKind, "Hit kind", { "Slam", "Impact", "Rumble", "Stinger", "Silent drop" });
    row (0, pWeight);
    row (0, pBright, "Brightness");
    row (0, pTail);
    row (0, pOwn, "Own sound");
    row (0, pThick);

    // III. THE SEAL
    wideCard (0, "THE SEAL", "what leaves", art (drawSealArt));
    pick (pFormat, "Format");
    pick (pLoudTarget, "Loudness", { "Off", "Peak -1", "Peak -3", "-14 LUFS", "-16 LUFS", "-23 LUFS" });
    row (0, pCeiling);
    outputRow = row (0, pOutput);
    row (0, pSpread, "Surround");

    // IV. THE LAYER: the chosen one, two units wide
    wideCard (0, "THE LAYER", "chosen from the hand", {}, 2);
    layerCard = custom (0, std::make_unique<HarbingerLayerCard> (p, board.map, selection), 232);
    layerCard->setBounds (layerCard->getBounds().withY (26).withHeight (232));

    enableLightMode();   // the light mode key (SkLight.h)
    finish();
}

void HarbingerEditor::openSettings()
{
    juce::Component::SafePointer<HarbingerEditor> safe (this);
    juce::CallOutBox::launchAsynchronously (std::make_unique<SettingsPanel> (
        typed,
        [safe] { if (safe != nullptr) safe->sound.browse ([safe] (const juce::String& e) { if (safe != nullptr && e.isNotEmpty()) { safe->msg = e; safe->msgTicks = 30; } }); },
        [safe] { if (safe != nullptr) safe->sound.forget(); },
        [safe] { return safe != nullptr ? safe->sound.soundName() : juce::String(); }),
        getLocalArea (gear, gear->getLocalBounds()), this);
}

bool HarbingerEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files) if (sk::render::isAudioFile (f)) return true;
    return false;
}

void HarbingerEditor::filesDropped (const juce::StringArray& files, int, int)
{
    for (auto& f : files)
        if (sk::render::isAudioFile (f))
        {
            juce::String err;
            if (sound.load (juce::File (f), err)) { msg = "Layered: " + juce::File (f).getFileNameWithoutExtension(); typed.sendCommand (cmdPlay); }
            else msg = err;
            msgTicks = 30;
            return;
        }
}

void HarbingerEditor::tick()
{
    auto& map = board.map;
    if (map.hasView())
    {
        const auto& v = map.current();
        const bool changed = sound.poll (v.memVersion);
        if (lastCaptures >= 0 && v.captures != lastCaptures) sound.captured();
        lastCaptures = v.captures;
        set.poll (changed, v.mode, v.bpm);
        if (board.actions != nullptr) board.actions->update (v);
    }
    if (lengthCell != nullptr) lengthCell->update();
    if (outputRow != nullptr) outputRow->setDimmed (typed.getParam (pLoudTarget) > 0.5f, "target on");
    if (layerCard != nullptr) layerCard->update();
    if (msgTicks > 0) --msgTicks;
}

void HarbingerEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    const auto& map = board.map;
    const auto& v = map.current();
    if (msgTicks > 0 && msg.isNotEmpty()) { labels.add ("NOTE"); values.add (msg); }
    else if (map.hasView() && v.recording) { labels.add ("INPUT"); values.add ("recording..."); }
    else if (map.hasView() && v.armed) { labels.add ("INPUT"); values.add ("armed"); }
    else
    {
        const int n = set.channels();
        labels.add ("FILE");
        values.add (set.busy() ? juce::String ("composing...") : (n == 8 ? "7.1 ready" : (n == 6 ? "5.1 ready" : (n == 2 ? "stereo ready" : "-"))));
    }
    labels.add ("SOUND");
    values.add (sound.hasSound() ? sound.soundName() : juce::String ("none"));
    labels.add ("LAYER");
    values.add (selection->synth >= 0 ? "Synth " + juce::String::charToString ((juce::juce_wchar) ('A' + selection->synth)) : juce::String (kLane[selection->lane].name));

    const int r = kLane[selection->lane].route;
    rightLabel = "ROUTE";
    rightValue = r < 0 ? juce::String ("front pair + LFE") : juce::String (kMotions[juce::jlimit (0, 7, juce::roundToInt (typed.getParam (routeParam (r, fMotion))))]);
}
