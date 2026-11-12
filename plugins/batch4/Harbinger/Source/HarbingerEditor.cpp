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
    return sk::ui::makeEditor<HarbingerEditor> (static_cast<HarbingerProcessor&> (p));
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
    // the action row sits above the ring, the one-line caption below it
    return { (float) getWidth() * 0.5f, 72.0f + radius() };
}

float HarbingerMap::radius() const
{
    return juce::jlimit (60.0f, 128.0f, ((float) getHeight() - 112.0f) / 1.87f);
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
    g.setColour (skc::dim.withAlpha (0.7f));
    g.setFont (skc::sans (9.0f, true));
    g.drawText ("FRONT", juce::Rectangle<float> (c.x - 30.0f, c.y - R - 34.0f, 60.0f, 12.0f), juce::Justification::centred, false);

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

// One line under the ring: the chosen layer, what it does, and its two ends (nothing is stacked over the ring).
void HarbingerMap::drawCaption (juce::Graphics& g)
{
    const bool syn = sel.synth >= 0;
    const int cur = sel.lane;
    const int r = kLane[cur].route;
    const int mixI = syn ? kLanes + sel.synth : cur;
    const auto col = hrbui::layerColour (mixI);
    const juce::Rectangle<float> box (10.0f, (float) getHeight() - 26.0f, (float) getWidth() - 20.0f, 20.0f);
    g.setColour (skc::bg.withAlpha (0.85f));
    g.fillRoundedRectangle (box, 4.0f);
    g.setColour (col.withAlpha (0.55f));
    g.drawRoundedRectangle (box.reduced (0.5f), 4.0f, 1.0f);
    g.fillEllipse (box.getX() + 8.0f, box.getCentreY() - 4.0f, 8.0f, 8.0f);

    auto put = [&] (float x, float w, const juce::String& t, bool strong, juce::Justification j = juce::Justification::centredLeft)
    {
        g.setColour (strong ? skc::text : skc::dim);
        g.setFont (skc::sans (strong ? 11.0f : 10.5f, strong));
        g.drawText (t, juce::Rectangle<float> (box.getX() + x, box.getY(), w, box.getHeight()), j, true);
    };
    if (syn)
    {
        put (22.0f, 120.0f, "SYNTH " + juce::String::charToString ((juce::juce_wchar) ('A' + sel.synth)), true);
        put (146.0f, 370.0f, "angle " + degrees (pv[(size_t) synParam (sel.synth, sfAngle)]) + "   (sound design on the ROUTE page)", false);
        return;
    }
    put (22.0f, 130.0f, juce::String (kLane[cur].name).toUpperCase(), true);
    if (r < 0)
    {
        put (156.0f, 360.0f, "front pair + LFE only   width " + percent (pv[(size_t) kLane[cur].widthParam]), false);
        return;
    }
    const auto& spec = routes.r[r];
    put (156.0f, 100.0f, juce::String (kMotions[spec.motion]).toUpperCase(), true);
    put (256.0f, 250.0f, "S " + degrees ((float) (spec.sAz * 180.0 / kPi)) + " " + percent ((float) spec.sD * 100.0f)
                          + "    E " + degrees ((float) (spec.eAz * 180.0 / kPi)) + " " + percent ((float) spec.eD * 100.0f), false);
    if (spec.motion == 0) put (0.0f, box.getWidth() - 8.0f, "drag S or E", false, juce::Justification::centredRight);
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
// The timeline: one row per layer (the ten lanes, then the four Synth layers) with M and S buttons
// and a small level fader, across Build / Gap / Hit / Tail. This is the layer list.
//==============================================================================
namespace
{
    constexpr float kTlHead = 22.0f, kTlRow = 18.0f;
    constexpr float kTlM = 88.0f, kTlS = 107.0f, kTlBtn = 17.0f;
    constexpr float kTlBar = 130.0f, kTlBarW = 106.0f;
    constexpr float kTlFad = 244.0f, kTlFadW = 50.0f;
}

HarbingerTimeline::HarbingerTimeline (HarbingerProcessor& p, HarbingerMap& m, std::shared_ptr<hrbui::Selection> s)
    : typed (p), map (m), keep (s), sel (*s)
{
    sel.addChangeListener (this);
    startTimerHz (24);
    setTooltip ("One row per layer. Click a row to choose it (its route shows on the map). M mutes it, S solos it (click again to un-solo), the slider is its level. "
                "Shift-click M or S, or CLEAR, clears every solo and mute. Double-click a row to reset its route.");
}

HarbingerTimeline::~HarbingerTimeline()
{
    stopTimer();
    sel.removeChangeListener (this);
}

int HarbingerTimeline::rowAt (juce::Point<int> p) const
{
    const int i = (int) std::floor (((float) p.y - kTlHead) / kTlRow);
    return p.y >= (int) kTlHead && i < kMixLayers ? i : -1;
}

juce::Rectangle<float> HarbingerTimeline::faderRect (int i) const
{
    return { kTlFad, kTlHead + kTlRow * (float) i + 3.0f, kTlFadW, kTlRow - 6.0f };
}

void HarbingerTimeline::setLevelFrom (int i, float x)
{
    const float f = juce::jlimit (0.0f, 1.0f, (x - kTlFad) / kTlFadW);
    float db = kMixLevelLo + f * (kMixLevelHi - kMixLevelLo);
    if (std::abs (db) < 0.9f) db = 0.0f;                         // snaps to 0 dB
    const auto& in = typed.info (mixParam (i, mxLevel));
    if (auto* prm = typed.state->getParameter (in.id)) prm->setValueNotifyingHost (prm->convertTo0to1 (std::round (db * 2.0f) * 0.5f));
}

void HarbingerTimeline::mouseDown (const juce::MouseEvent& e)
{
    dragLayer = -1;
    const auto pt = e.getPosition();
    if (pt.y < (int) kTlHead)
    {
        if (pt.x >= (int) kTlFad && hrbui::anyMixSet (typed)) hrbui::clearMix (typed);     // CLEAR
        return;
    }
    const int i = rowAt (pt);
    if (i < 0) return;
    const float x = (float) pt.x;
    if (x >= kTlM && x < kTlM + kTlBtn) { hrbui::toggleMute (typed, i, e.mods.isShiftDown()); return; }
    if (x >= kTlS && x < kTlS + kTlBtn) { hrbui::toggleSolo (typed, i, e.mods.isShiftDown()); return; }
    if (x >= kTlFad - 3.0f)
    {
        dragLayer = i;
        if (auto* prm = typed.state->getParameter (typed.info (mixParam (i, mxLevel)).id)) prm->beginChangeGesture();
        setLevelFrom (i, x);
        return;
    }
    if (i < hrbui::kLanes) sel.set (i); else sel.setSynth (i - hrbui::kLanes);
}

void HarbingerTimeline::mouseDrag (const juce::MouseEvent& e)
{
    if (dragLayer >= 0) setLevelFrom (dragLayer, (float) e.getPosition().x);
}

void HarbingerTimeline::mouseUp (const juce::MouseEvent&)
{
    if (dragLayer >= 0)
        if (auto* prm = typed.state->getParameter (typed.info (mixParam (dragLayer, mxLevel)).id)) prm->endChangeGesture();
    dragLayer = -1;
}

void HarbingerTimeline::mouseDoubleClick (const juce::MouseEvent& e)
{
    const auto pt = e.getPosition();
    const int i = rowAt (pt);
    if (i < 0) return;
    const float x = (float) pt.x;
    if (x >= kTlFad - 3.0f) { typed.setParamFromUi (mixParam (i, mxLevel), 0.0f); return; }       // back to 0 dB
    if (x >= kTlM && x < kTlS + kTlBtn) return;
    if (i < hrbui::kLanes && onReset) onReset (i);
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
    const bool anySolo = mixAnySolo (pv.data());
    const bool anySet = hrbui::anyMixSet (typed);

    const float barX = kTlBar, barW = kTlBarW, W = (float) getWidth();
    constexpr float fBuild = 0.58f, fHit = 0.62f;
    auto frac = [&] (float t)
    {
        if (t <= Lb) return fBuild * t / Lb;
        if (t <= len) return fBuild + (fHit - fBuild) * (t - Lb) / juce::jmax (1.0e-3f, gap);
        return fHit + (1.0f - fHit) * juce::jmin (1.0f, (t - len) / juce::jmax (0.1f, tail));
    };
    auto X = [&] (float f) { return barX + barW * f; };
    const float yBottom = kTlHead + kTlRow * (float) kMixLayers;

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
        cap (X (0.0f), xh0 - 13.0f, { "BUILD " + lenS + " S", "BUILD " + lenS, "BUILD" });
        cap (xh0 + 13.0f, barX + barW + 6.0f, { "TAIL", "T" });
        g.setColour (anySet ? skc::brass : skc::dim.withAlpha (0.4f));
        g.drawText ("CLEAR", juce::Rectangle<float> (kTlFad, 1.0f, kTlFadW, 16.0f), juce::Justification::centred, false);
        if (anySet)
        {
            g.setColour (skc::brass.withAlpha (0.6f));
            g.drawRoundedRectangle (juce::Rectangle<float> (kTlFad + 2.0f, 2.0f, kTlFadW - 4.0f, 15.0f), 3.0f, 1.0f);
        }
    }
    g.setColour (skc::border);
    g.fillRect (0.0f, 19.0f, W, 1.0f);

    const float mix[kLanes] = { (float) cd.noise, (float) cd.shep, (float) cd.pulse, (float) cd.rev, (float) cd.sub, (float) cd.scrape,
                                (float) cd.boom, (float) cd.crack, (float) cd.body, (float) cd.tail };
    const float revSec = juce::jmin (Lb, 4.0f);
    for (int i = 0; i < kMixLayers; ++i)
    {
        const bool isSyn = i >= kLanes;
        const int k = i - kLanes;
        const float y0 = kTlHead + kTlRow * (float) i;
        const bool isSel = isSyn ? sel.synth == k : (sel.synth < 0 && sel.lane == i);
        const auto col = hrbui::layerColour (i);
        const bool heard = mixAudible (pv.data(), i);
        const bool muted = pv[(size_t) mixParam (i, mxMute)] > 0.5f;
        const bool soloed = mixSoloCounts (pv.data(), i);
        const float dim = heard ? 1.0f : 0.38f;
        const int src = isSyn ? juce::roundToInt (pv[(size_t) synParam (k, sfSource)]) : 1;

        if (soloed)
        {
            g.setColour (skc::brass.withAlpha (0.14f));
            g.fillRect (0.0f, y0, W, kTlRow);
        }
        if (isSel)
        {
            g.setColour (col.withAlpha (0.15f * dim + 0.05f));
            g.fillRect (0.0f, y0, W, kTlRow);
            g.setColour (col.withAlpha (dim));
            g.fillRect (0.0f, y0 + 1.0f, 2.5f, kTlRow - 2.0f);
        }
        else if (i & 1)
        {
            g.setColour (skc::bg.withAlpha (0.3f));
            g.fillRect (0.0f, y0, W, kTlRow);
        }
        if (i == kLanes)
        {
            g.setColour (skc::border);
            g.fillRect (0.0f, y0, W, 1.0f);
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
            const int steps = 30;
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
                const float x = X (fa + (fb - fa) * s), y = y0 + kTlRow - 2.5f - 11.0f * juce::jlimit (0.0f, 1.0f, e);
                if (j == 0) { env.startNewSubPath (x, y0 + kTlRow - 2.5f); env.lineTo (x, y); } else env.lineTo (x, y);
            }
            env.lineTo (X (fb), y0 + kTlRow - 2.5f);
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
        g.fillEllipse (6.0f, y0 + 6.0f, 6.0f, 6.0f);
        g.setColour ((isSel ? skc::text : skc::dim).interpolatedWith (skc::text, live).withMultipliedAlpha (heard ? 1.0f : 0.55f));
        g.setFont (skc::sans (10.5f, isSel));
        g.drawText (isSyn ? "Synth " + juce::String::charToString ((juce::juce_wchar) ('A' + k)) : juce::String (kLane[i].name),
                    juce::Rectangle<float> (16.0f, y0, kTlM - 18.0f, kTlRow), juce::Justification::centredLeft, true);
        if (! isSyn && kLane[i].route >= 0 && pv[(size_t) routeParam (kLane[i].route, fMotion)] > 0.5f)
        {
            g.setColour (col);
            g.fillEllipse (barX - 6.0f, y0 + 7.0f, 3.5f, 3.5f);
        }
        if (isSyn && src == 0)
        {
            g.setColour (skc::dim.withAlpha (0.7f));
            g.setFont (skc::sans (9.5f));
            g.drawText ("off", juce::Rectangle<float> (barX, y0, 60.0f, kTlRow), juce::Justification::centredLeft, false);
        }

        // M and S
        auto button = [&] (float bx, const char* label, bool on, bool usable)
        {
            const juce::Rectangle<float> b (bx, y0 + 1.5f, kTlBtn, kTlRow - 3.0f);
            g.setColour (on ? skc::brass : skc::panel.withAlpha (usable ? 1.0f : 0.5f));
            g.fillRoundedRectangle (b, 3.0f);
            g.setColour (on ? skc::brass : skc::border.withAlpha (usable ? 1.0f : 0.5f));
            g.drawRoundedRectangle (b.reduced (0.5f), 3.0f, 1.0f);
            g.setColour (on ? skc::bg : skc::dim.withAlpha (usable ? 1.0f : 0.5f));
            g.setFont (skc::sans (10.5f, true));
            g.drawText (label, b, juce::Justification::centred, false);
        };
        button (kTlM, "M", muted, true);
        button (kTlS, "S", soloed, ! (isSyn && src == 0));

        // level fader: a thin line, 0 dB tick, a small diamond
        {
            const auto fr = faderRect (i);
            const float lv = juce::jlimit (kMixLevelLo, kMixLevelHi, pv[(size_t) mixParam (i, mxLevel)]);
            const float f = (lv - kMixLevelLo) / (kMixLevelHi - kMixLevelLo);
            const float f0 = (0.0f - kMixLevelLo) / (kMixLevelHi - kMixLevelLo);
            const float cy = fr.getCentreY();
            g.setColour (skc::border);
            g.fillRect (fr.getX(), cy - 0.75f, fr.getWidth(), 1.5f);
            g.setColour (skc::dim);
            g.fillRect (fr.getX() + fr.getWidth() * f0 - 0.5f, cy - 4.0f, 1.0f, 8.0f);
            g.setColour (col.withAlpha (0.55f * dim + 0.2f));
            g.fillRect (juce::jmin (fr.getX() + fr.getWidth() * f0, fr.getX() + fr.getWidth() * f), cy - 1.0f, std::abs (f - f0) * fr.getWidth(), 2.0f);
            const float tx = fr.getX() + fr.getWidth() * f;
            juce::Path d;
            d.addQuadrilateral (tx, cy - 5.0f, tx + 4.0f, cy, tx, cy + 5.0f, tx - 4.0f, cy);
            g.setColour ((std::abs (lv) > 0.05f ? skc::brass : skc::text).withAlpha (heard ? 1.0f : 0.5f));
            g.fillPath (d);
        }
    }

    // the hit
    {
        const float xh = X (fHit);
        const float fl = map.hitFlash();
        g.setColour (skc::spark.withAlpha (0.25f + 0.6f * fl));
        g.fillRect (xh - 0.5f, 16.0f, 1.5f + 1.5f * fl, yBottom - 16.0f);
        g.setFont (skc::sans (9.5f, true));
        g.setColour (skc::spark);
        g.drawText ("HIT", juce::Rectangle<float> (xh - 12.0f, 1.0f, 24.0f, 14.0f), juce::Justification::centred, false);
        if (gap > 0.0f)
        {
            g.setColour (skc::bg.withAlpha (0.55f));
            g.fillRect (X (fBuild), 20.0f, X (fHit) - X (fBuild), yBottom - 20.0f);
        }
    }
    // the playhead
    if (have && v.playing)
    {
        const float t = v.play * (len + tail);
        const float x = X (frac (t));
        g.setColour (skc::brass.withAlpha (0.25f));
        g.fillRect (x - 2.5f, 17.0f, 5.0f, yBottom - 17.0f);
        g.setColour (skc::spark);
        g.fillRect (x - 0.75f, 17.0f, 1.5f, yBottom - 17.0f);
    }
    // building the reverse swell
    if (have && v.prep < 0.999f)
    {
        g.setColour (skc::brass);
        g.fillRect (barX, 18.0f, barW * v.prep, 1.5f);
    }
    juce::ignoreUnused (anySolo);
}

//==============================================================================
// The selected layer: its level (big), and a way to its route / sound design
//==============================================================================
HarbingerLayerStrip::HarbingerLayerStrip (HarbingerProcessor& p, std::shared_ptr<hrbui::Selection> s, std::function<void()> openRoute)
    : keep (s), sel (*s)
{
    for (int i = 0; i < kMixLayers; ++i)
    {
        rows[(size_t) i] = std::make_unique<sk::ui::Row> (p, mixParam (i, mxLevel), "Level");
        addChildComponent (*rows[(size_t) i]);
    }
    go.onClick = std::move (openRoute);
    go.setTooltip ("Open the chosen layer's route (or sound design) on the ROUTE page.");
    addAndMakeVisible (go);
    sel.addChangeListener (this);
    refresh();
}

HarbingerLayerStrip::~HarbingerLayerStrip() { sel.removeChangeListener (this); }

void HarbingerLayerStrip::refresh()
{
    const int cur = sel.synth >= 0 ? hrbui::kLanes + sel.synth : sel.lane;
    for (int i = 0; i < kMixLayers; ++i) rows[(size_t) i]->setVisible (i == cur);
    go.setButtonText ((sel.synth >= 0 ? "SYNTH " + juce::String::charToString ((juce::juce_wchar) ('A' + sel.synth)) : juce::String (kLane[sel.lane].name).toUpperCase()) + "  >");
}

void HarbingerLayerStrip::resized()
{
    for (auto& r : rows) r->setBounds (10, 0, getWidth() - 20, 22);
    go.setBounds (10, 28, getWidth() - 20, 28);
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
    chip.readyText = "DRAG THE HIT";
    chip.busyText = "COMPOSING...";
    chip.file = std::move (file);
    chip.busy = std::move (busy);
    chip.onDragged = std::move (dragged);
    chip.setTooltip ("Drag the rendered rise and hit (stereo, binaural, 5.1 or 7.1, see File format on the SOUND page) into your DAW or game project. Right-click to save a copy.");
    addAndMakeVisible (chip);
}

void HarbingerActionBar::resized()
{
    // one row, on every page: AUDITION, ARM INPUT, NEW SEED, and the chip to drag the render out
    const int gap = 4, bw = 104, sw = 92;
    audition.setBounds (0, 0, bw, getHeight());
    arm.setBounds (bw + gap, 0, bw, getHeight());
    seed.setBounds (2 * (bw + gap), 0, sw, getHeight());
    const int cx = 2 * (bw + gap) + sw + gap;
    chip.setBounds (cx, 0, getWidth() - cx, getHeight());
}

void HarbingerActionBar::update (const Dsp::View& v)
{
    arm.setToggleState (v.armed || v.recording, juce::dontSendNotification);
    const juce::String a = v.recording ? "RECORDING" : (v.armed ? "ARMED..." : "ARM INPUT");
    if (arm.getButtonText() != a) arm.setButtonText (a);
    audition.setToggleState (v.playing, juce::dontSendNotification);
    const juce::String p = v.prep < 0.999f && ! v.playing ? "PREPARING..." : (v.playing ? "STOP" : "AUDITION");
    if (audition.getButtonText() != p) audition.setButtonText (p);
}

HarbingerSoundButtons::HarbingerSoundButtons (std::function<void()> onLoad, std::function<void()> onForget)
{
    load.onClick = std::move (onLoad);
    forget.onClick = std::move (onForget);
    load.setTooltip ("Load a sound file to layer into the hit (or drop one on the window).");
    forget.setTooltip ("Remove your own sound from the hit.");
    addAndMakeVisible (load);
    addAndMakeVisible (forget);
}

void HarbingerSoundButtons::resized()
{
    const int w = (getWidth() - 4) / 2;
    load.setBounds (0, 0, w, getHeight());
    forget.setBounds (w + 4, 0, getWidth() - w - 4, getHeight());
}

//==============================================================================
// The Synth layers
//==============================================================================
HarbingerSynthPanel::HarbingerSynthPanel (HarbingerProcessor& p) : proc (p)
{
    static const char* const names[hrb::kSynths] = { "A", "B", "C", "D" };
    for (int k = 0; k < kSynths; ++k)
    {
        chips[k].setButtonText (names[k]);
        chips[k].setClickingTogglesState (false);
        chips[k].onClick = [this, k] { select (k); };
        chips[k].setTooltip ("Synth layer " + juce::String (names[k]) + ": your own sound design in the render.");
        addAndMakeVisible (chips[k]);
    }
    for (int i = 0; i < 3; ++i) { combos[(size_t) i] = std::make_unique<juce::ComboBox>(); addAndMakeVisible (*combos[(size_t) i]); }
    select (0);
}

void HarbingerSynthPanel::select (int k)
{
    layer = juce::jlimit (0, kSynths - 1, k);
    for (int i = 0; i < kSynths; ++i) chips[i].setToggleState (i == layer, juce::dontSendNotification);
    static const int cf[3] = { sfSource, sfWhen, sfFilter };
    for (int i = 0; i < 3; ++i)
    {
        comboAtt[(size_t) i].reset();
        auto& cb = combo (i);
        cb.clear (juce::dontSendNotification);
        const auto& in = proc.info (synParam (layer, cf[i]));
        for (int c = 0; c < in.numChoices; ++c) cb.addItem (juce::String (in.choices[c]), c + 1);
        if (auto* prm = proc.state->getParameter (in.id))
            comboAtt[(size_t) i] = std::make_unique<juce::ComboBoxParameterAttachment> (*prm, cb);
        cb.setTooltip (i == 0 ? "What this layer is made of: noise, a saw, a square, or your own sound (load one on the SOUND page)."
                      : i == 1 ? "Build: it rises to the hit. Hit: it starts with the hit and dies away over its time."
                               : "A filter that sweeps from the start cutoff to the end cutoff over the layer.");
    }
    rows.clear(); rowField.clear();
    static const struct { int field; const char* label; } f[8] = {
        { sfLevel, "Level" }, { sfPitch1, "Pitch start" }, { sfPitch2, "Pitch end" }, { sfCut1, "Cutoff start" },
        { sfCut2, "Cutoff end" }, { sfRes, "Resonance" }, { sfAngle, "Angle" }, { sfTime, "Time (Hit)" } };
    for (auto& e : f)
    {
        rows.push_back (std::make_unique<sk::ui::Row> (proc, synParam (layer, e.field), e.label));
        rowField.push_back (e.field);
        addAndMakeVisible (*rows.back());
    }
    resized();
    update();
    repaint();
}

void HarbingerSynthPanel::hideChips()
{
    for (auto& ch : chips) ch.setVisible (false);
    chipsOff = true;
    resized();
}

void HarbingerSynthPanel::resized()
{
    const int w = getWidth();
    const int cw = (w - 3 * 4) / 4;
    for (int k = 0; k < kSynths; ++k) chips[k].setBounds (k * (cw + 4), 0, cw, 20);
    const int bw = (w - 8) / 3;
    const int top = chipsOff ? 0 : 24;
    for (int i = 0; i < 3; ++i) combo (i).setBounds (i * (bw + 4), top, bw, 22);
    int y = top + 25;
    for (auto& r : rows) { r->setBounds (0, y, w, 20); y += 20; }
}

void HarbingerSynthPanel::paint (juce::Graphics&) {}

void HarbingerSynthPanel::update()
{
    const int src = juce::roundToInt (proc.getParam (synParam (layer, sfSource)));
    const int flt = juce::roundToInt (proc.getParam (synParam (layer, sfFilter)));
    const int when = juce::roundToInt (proc.getParam (synParam (layer, sfWhen)));
    for (size_t i = 0; i < rows.size(); ++i)
    {
        const int f = rowField[i];
        bool used = src > 0;
        if (f == sfPitch1 || f == sfPitch2) used = used && (src == 2 || src == 3);
        if (f == sfCut1 || f == sfCut2 || f == sfRes) used = used && flt > 0;
        if (f == sfTime) used = used && when == 1;
        rows[i]->setAlpha (used ? 1.0f : 0.4f);
    }
}

//==============================================================================
// The route controls
//==============================================================================
HarbingerRoutePanel::HarbingerRoutePanel (HarbingerProcessor& p, HarbingerMap& m, std::shared_ptr<hrbui::Selection> s)
    : typed (p), map (m), keep (s), sel (*s)
{
    static const struct { int field; const char* label; } fields[5] = {
        { fStartAz, "Start angle" }, { fEndAz, "End angle" }, { fStartDist, "Start distance" }, { fEndDist, "End distance" }, { fWidth, "Width" } };
    for (int r = 0; r < kRoutes; ++r)
        for (auto& f : fields)
        {
            rows[r].push_back (std::make_unique<sk::ui::Row> (p, routeParam (r, f.field), f.label));
            addChildComponent (*rows[r].back());
        }
    frontRows[0] = std::make_unique<sk::ui::Row> (p, pSubWidth, "Front width");
    frontRows[1] = std::make_unique<sk::ui::Row> (p, pBoomWidth, "Front width");
    addChildComponent (*frontRows[0]);
    addChildComponent (*frontRows[1]);

    resetRoute.onClick = [this] { resetLane (typed, sel.lane); };
    resetEvery.onClick = [this] { resetAll (typed); };
    resetRoute.setTooltip ("Put the selected layer back on its composed route (Motion Auto).");
    resetEvery.setTooltip ("Put every layer back on its composed route.");
    addAndMakeVisible (resetRoute);
    addAndMakeVisible (resetEvery);
    sel.addChangeListener (this);
    refresh();
}

HarbingerRoutePanel::~HarbingerRoutePanel() { sel.removeChangeListener (this); }

void HarbingerRoutePanel::setMotion (HarbingerProcessor& p, int route, int motion)
{
    p.setParamFromUi (routeParam (route, fMotion), (float) motion);
    if (motion == mFrontToBack)      { p.setParamFromUi (routeParam (route, fStartAz), 0.0f);   p.setParamFromUi (routeParam (route, fEndAz), 180.0f); }
    else if (motion == mBackToFront) { p.setParamFromUi (routeParam (route, fStartAz), 180.0f); p.setParamFromUi (routeParam (route, fEndAz), 0.0f); }
}

void HarbingerRoutePanel::resetLane (HarbingerProcessor& p, int lane)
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

void HarbingerRoutePanel::resetAll (HarbingerProcessor& p)
{
    for (int i = pRouteFirst; i < pMixFirst; ++i) p.setParamFromUi (i, p.info (i).def);   // (the mixer, Mute / Solo / Level, is not part of the routes)
}

void HarbingerRoutePanel::refresh()
{
    const int r = kLane[sel.lane].route;
    for (int k = 0; k < kRoutes; ++k)
        for (auto& row : rows[k]) row->setVisible (k == r);
    frontRows[0]->setVisible (kLane[sel.lane].widthParam == pSubWidth);
    frontRows[1]->setVisible (kLane[sel.lane].widthParam == pBoomWidth);
    update();
    repaint();
}

void HarbingerRoutePanel::update()
{
    const int r = kLane[sel.lane].route;
    if (r >= 0)
    {
        const int m = juce::roundToInt (typed.getParam (routeParam (r, fMotion)));
        rows[r][0]->setDimmed (m == mAuto, "pick a Motion");
        rows[r][1]->setDimmed (m == mAuto || m == mStatic, m == mAuto ? "pick a Motion" : "Static: unused");
        rows[r][2]->setDimmed (m == mAuto, "pick a Motion");
        rows[r][3]->setDimmed (m == mAuto || m == mStatic, m == mAuto ? "pick a Motion" : "Static: unused");
    }
    repaint();
}

void HarbingerRoutePanel::resized()
{
    for (int k = 0; k < kRoutes; ++k)
        for (size_t i = 0; i < rows[k].size(); ++i)
            rows[k][i]->setBounds (0, 70 + 22 * (int) i, getWidth(), 22);
    frontRows[0]->setBounds (0, 70, getWidth(), 22);
    frontRows[1]->setBounds (0, 70, getWidth(), 22);
    const int w = (getWidth() - 4) / 2;
    resetRoute.setBounds (0, getHeight() - 28, w, 26);
    resetEvery.setBounds (w + 4, getHeight() - 28, getWidth() - w - 4, 26);
}

juce::Rectangle<int> HarbingerRoutePanel::chip (int i) const
{
    const int w = getWidth() / 4;
    return { (i % 4) * w, 22 + (i / 4) * 22, w, 22 };
}

int HarbingerRoutePanel::chipAt (juce::Point<int> p) const
{
    if (kLane[sel.lane].route < 0) return -1;
    for (int i = 0; i < 8; ++i) if (chip (i).contains (p)) return i;
    return -1;
}

void HarbingerRoutePanel::mouseMove (const juce::MouseEvent& e) { setHover (chipAt (e.getPosition())); }

void HarbingerRoutePanel::mouseDown (const juce::MouseEvent& e)
{
    const int i = chipAt (e.getPosition());
    if (i >= 0) { setMotion (typed, kLane[sel.lane].route, i); update(); }
}

void HarbingerRoutePanel::paint (juce::Graphics& g)
{
    const int lane = sel.lane;
    const int r = kLane[lane].route;
    const auto col = hrbui::laneColour (lane);
    g.setColour (col);
    g.fillEllipse (2.0f, 6.0f, 9.0f, 9.0f);
    g.setColour (skc::text);
    g.setFont (grimoire::on() ? grimoire::display (14.0f) : skc::title (11.0f));
    g.drawText (juce::String (kLane[lane].name).toUpperCase(), 17, 0, getWidth() - 100, 20, juce::Justification::centredLeft, false);
    g.setColour (skc::dim);
    g.setFont (skc::sans (9.5f));
    if (r < 0)
    {
        g.drawText ("front only", getWidth() - 90, 0, 88, 20, juce::Justification::centredRight, false);
        g.setFont (grimoire::on() ? grimoire::italic (12.5f) : skc::sans (10.5f));
        g.drawFittedText ("The " + juce::String (kLane[lane].name).toLowerCase() + " lives in the front left / right and the LFE only, so it cannot be steered round the room. "
                          "Width narrows the front pair toward the centre.", juce::Rectangle<int> (4, 98, getWidth() - 8, 80), juce::Justification::topLeft, 6, 1.0f);
        return;
    }
    const int m = juce::roundToInt (typed.getParam (routeParam (r, fMotion)));
    g.drawText (m == 0 ? "composed route" : "your route", getWidth() - 90, 0, 88, 20, juce::Justification::centredRight, false);
    for (int i = 0; i < 8; ++i)
    {
        const auto b = chip (i).toFloat().reduced (2.0f);
        const bool on = i == m;
        g.setColour (on ? skc::brass : skc::panel);
        g.fillRoundedRectangle (b, skc::codex ? 1.5f : 4.0f);
        g.setColour (on ? skc::brass : (i == hover ? skc::dim : skc::border));
        g.drawRoundedRectangle (b, skc::codex ? 1.5f : 4.0f, 1.0f);
        g.setColour (on ? skc::bg : skc::dim);
        g.setFont (skc::sans (10.0f, on));
        g.drawFittedText (kMotions[i], b.toNearestInt().reduced (2, 0), juce::Justification::centred, 1, 0.7f);
    }
}

//==============================================================================
// The inspector
//==============================================================================
HarbingerInspector::HarbingerInspector (std::shared_ptr<hrbui::Selection> s, std::unique_ptr<HarbingerRoutePanel> r, std::unique_ptr<HarbingerSynthPanel> y)
    : keep (s), sel (*s), route (std::move (r)), synth (std::move (y))
{
    synth->hideChips();
    addAndMakeVisible (*route);
    addChildComponent (*synth);
    sel.addChangeListener (this);
    apply();
}

HarbingerInspector::~HarbingerInspector() { sel.removeChangeListener (this); }

void HarbingerInspector::resized()
{
    route->setBounds (getLocalBounds());
    synth->setBounds (getLocalBounds().withTrimmedTop (24));
}

void HarbingerInspector::paint (juce::Graphics& g)
{
    if (sel.synth < 0) return;       // a lane's route panel draws its own title
    g.setColour (hrbui::layerColour (hrbui::kLanes + sel.synth));
    g.fillEllipse (2.0f, 6.0f, 9.0f, 9.0f);
    g.setColour (skc::text);
    g.setFont (grimoire::on() ? grimoire::display (14.0f) : skc::title (11.0f));
    g.drawText ("SYNTH " + juce::String::charToString ((juce::juce_wchar) ('A' + sel.synth)), 17, 0, getWidth() - 20, 20, juce::Justification::centredLeft, false);
}

void HarbingerInspector::apply()
{
    const bool syn = sel.synth >= 0;
    if (syn) synth->select (sel.synth);
    route->setVisible (! syn);
    synth->setVisible (syn);
    repaint();
}

void HarbingerInspector::update()
{
    if (sel.synth >= 0) synth->update(); else route->update();
}

//==============================================================================
// The editor
//==============================================================================
HarbingerEditor::HarbingerEditor (HarbingerProcessor& p)
    : Editor (p, { "Har", "binger", "the rise before the impact, placed in the room around you",
                   "HARBINGER", "RISE AND IMPACT DESIGNER", { "RISE", "LAYERS", "ROUTE", "SOUND" }, sk::ui::Emblem::comet, 2, "BOOK IV", 4 }),
      typed (p), map (p, *selection), sound (p), set (p)
{
    setMap (map);
    map.onReset = [this] (int lane) { HarbingerRoutePanel::resetLane (typed, lane); };

    // AUDITION / ARM INPUT / NEW SEED / the drag chip: one row along the top of the map, so it is on every page
    actionBar = std::make_unique<HarbingerActionBar> (
        [this] { typed.sendCommand (cmdPlay); },
        [this] { typed.sendCommand (cmdArm); },
        [this] { typed.reroll(); },
        [this] { const auto f = set.files(); return f.empty() ? juce::File() : f[0]; },
        [this] { return set.busy(); },
        [this] (const juce::File& f) { set.keep ({ f }); });
    map.addAndMakeVisible (*actionBar);
    actionBar->setBounds (10, 6, 520, 28);

    // the macro strip, under the map and on every page
    lengthKnob = knob (pSeconds, "Length");
    knob (pIntensity);
    knob (pBright, "Brightness");
    knob (pWeight);
    knob (pTail);
    barsKnob = std::make_unique<HarbingerBarsKnob> (p);
    lengthKnob->addChildComponent (*barsKnob);

    // RISE: what kind of rise, how it is timed, how wide it is
    heading (0, "CHARACTER");
    choices (0, pCharacter, 3);
    heading (0, "LENGTH & GAP");
    choices (0, pLenMode, 2);
    row (0, pGap, "Pre-hit gap");
    heading (0, "SURROUND");
    row (0, pSpread);

    // LAYERS: the main working page. One row per layer: choose, mute, solo, level.
    heading (1, "LAYERS");
    {
        auto t = std::make_unique<HarbingerTimeline> (p, map, selection);
        t->onReset = [this] (int lane) { HarbingerRoutePanel::resetLane (typed, lane); };
        custom (1, std::move (t), (int) (22 + 18 * hrb::kMixLayers + 2));
    }
    heading (1, "CHOSEN LAYER");
    custom (1, std::make_unique<HarbingerLayerStrip> (p, selection, [this] { selectTab (2); }), 58);

    // ROUTE: the chosen layer's route (a lane) or sound design (a Synth layer)
    heading (2, "ROUTE & SOUND DESIGN");
    {
        auto rp = std::make_unique<HarbingerRoutePanel> (p, map, selection);
        routePanel = rp.get();
        auto in = std::make_unique<HarbingerInspector> (selection, std::move (rp), std::make_unique<HarbingerSynthPanel> (p));
        inspector = in.get();
        custom (2, std::move (in), 262);
    }

    // SOUND: your own sound, the file, listening
    heading (3, "YOUR SOUND IN THE HIT");
    row (3, pOwn);
    custom (3, std::make_unique<HarbingerSoundButtons> (
        [this] { sound.browse ([this] (const juce::String& e) { if (e.isNotEmpty()) { msg = e; msgTicks = 30; } }); },
        [this] { sound.forget(); }), 28);
    heading (3, "FILE & OUTPUT");
    choices (3, pFormat, 3);
    row (3, pOutput);
    row (3, pCeiling);
    toggle (3, pFollow);
    outputSection (3);

    finish();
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
    if (map.hasView())
    {
        const auto& v = map.current();
        const bool changed = sound.poll (v.memVersion);
        if (lastCaptures >= 0 && v.captures != lastCaptures) sound.captured();
        lastCaptures = v.captures;
        set.poll (changed, v.mode, v.bpm);
        if (actionBar != nullptr) actionBar->update (v);
    }

    // the Length knob becomes Bars while Length unit is Bars
    const bool inBars = typed.getParam (pLenMode) > 0.5f;
    if (barsKnob != nullptr && lengthKnob != nullptr)
    {
        if (barsKnob->getBounds() != lengthKnob->getLocalBounds()) barsKnob->setBounds (lengthKnob->getLocalBounds());
        if (barsKnob->isVisible() != inBars) barsKnob->setVisible (inBars);
    }
    if (inspector != nullptr && inspector->isShowing()) inspector->update();
    if (msgTicks > 0) --msgTicks;
}

void HarbingerEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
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
