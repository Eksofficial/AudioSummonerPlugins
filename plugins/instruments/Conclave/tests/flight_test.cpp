// Conclave Flight: off changes nothing, no clicks, block sizes, Doppler, the hit, surround, seeds, text, the recorder, CPU.
// Run a part by name (off random hand doppler hit surround path cpu) or all without one.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I .../Conclave/Source -I .../Ashes/Source -I .../Gurdy/Source -I .../Forged/Source .../tests/flight_test.cpp
#define RIG_WATCH_NEW
#include "rig.h"
#include "../Source/ConclaveVary.h"
#include "ConclaveEngines.h"
#include "ConclaveStateText.h"
#include <chrono>

using namespace rig;
static float rnd (std::uint32_t& s) { s = s * 1664525u + 1013904223u; return (float) (s >> 8) / 16777216.0f; }

// one straight line at a constant speed
static void line (Flight& f, float x0, float y0, float x1, float y1, float seconds, int n = 9)
{
    f.on = true; f.n = n; f.seconds = seconds; f.size = 0; f.layers = 1;
    for (int i = 0; i < n; ++i) { const float t = (float) i / (float) (n - 1); f.p[(size_t) i] = { x0 + (x1 - x0) * t, y0 + (y1 - y0) * t, t }; }
}
static std::unique_ptr<Rig> sineRig (const Flight& f, sk::OutMode m = sk::OutMode::stereo)
{
    auto r = std::make_unique<Rig>(); r->d->factory = &sines; r->engine (0, eRelic, false); r->st.flight = f; r->prepare(); r->d->setOutput (m, 0.3); r->d->service(); return r;
}
// renders n samples in host blocks of the given size; the note goes on at sample `on`
static std::vector<double> render (Rig& r, int n, int block, int on, int note = 60, int chans = 2)
{
    std::vector<double> o; o.reserve ((size_t) (n * chans)); double x[8];
    for (int i = 0; i < n; ++i) { if (i % block == 0) { r.d->setParams (r.h.data()); } if (i == on) r.on (note); r.d->process (0, 0, x); for (int c = 0; c < chans; ++c) o.push_back (x[c]); }
    return o;
}

static void testOff()
{
    Flight f; line (f, -20, 2, 20, 2, 1); f.on = false; f.wild = 1; f.tone = 1; f.hitLayers = 15;
    for (auto m : { sk::OutMode::stereo, sk::OutMode::surround71 })
    {
        auto a = sineRig (Flight {}, m), b = sineRig (f, m); const auto x = render (*a, 30000, 64, 100), y = render (*b, 30000, 64, 100);
        CHECK (x.size() == y.size() && std::memcmp (x.data(), y.data(), x.size() * 8) == 0, "a flight that is off changed the sound");
    }
    std::printf ("off: identical\n");
}

static Flight randomFlight (std::uint32_t& s)
{
    Flight f; f.on = true; f.n = 1 + (int) (rnd (s) * 63.9f); const float wide = 1 + 50 * rnd (s) * rnd (s);
    float t = 0; for (int i = 0; i < f.n; ++i) { t += rnd (s); f.p[(size_t) i] = { wide * (2 * rnd (s) - 1), wide * (2 * rnd (s) - 1), t }; }
    for (int i = 0; i < f.n; ++i) f.p[(size_t) i].t /= std::max (1.0e-3f, t);
    f.seconds = 0.1f + 1.5f * rnd (s); f.speed = 0.25f + 2 * rnd (s); f.distance = 0.1f + 3.9f * rnd (s); f.size = rnd (s); f.wild = rnd (s) < 0.5f ? 0 : rnd (s); f.tone = 2 * rnd (s) - 1; f.hit = rnd (s);
    f.reverse = rnd (s) < 0.3f; f.loop = rnd (s) < 0.4f; f.layers = (std::uint8_t) (1 + (int) (rnd (s) * 0.99f)); f.hitLayers = rnd (s) < 0.5f ? 1 : 0;
    if (rnd (s) < 0.3f) { auto& y = f.layer[0]; y.time = 0.4f * rnd (s) - 0.2f; y.angle = 360 * rnd (s) - 180; y.distance = 10 * rnd (s) - 5; if (rnd (s) < 0.5f) { y.n = 2 + (int) (rnd (s) * 13); for (int i = 0; i < y.n; ++i) y.p[(size_t) i] = { 20 * rnd (s) - 10, 20 * rnd (s) - 10, (float) i / (float) (y.n - 1) }; } }
    return f;
}
// a path a hand could draw: up to 80 m/s, turning smoothly, points no closer in time than a stroke's noise filter leaves them
static Flight handFlight (std::uint32_t& s)
{
    Flight f = randomFlight (s); f.speed = 0.5f + rnd (s); f.distance = 0.5f + rnd (s); f.seconds = 0.5f + 3 * rnd (s);
    f.n = std::min (64, 2 + (int) (rnd (s) * f.seconds / f.speed * 8));
    float x = 20 * rnd (s) - 10, y = 20 * rnd (s) - 10, a = 6.28f * rnd (s); const float gap = f.seconds / f.speed / (float) (f.n - 1), v = 1 + 50 * rnd (s);
    for (int i = 0; i < f.n; ++i) { f.p[(size_t) i] = { x, y, (float) i / (float) (f.n - 1) }; a += 2 * rnd (s) - 1; x += v * gap * std::sin (a) / f.distance; y += v * gap * std::cos (a) / f.distance; x = std::max (-60.0f, std::min (60.0f, x)); y = std::max (-60.0f, std::min (60.0f, y)); }
    f.layer[0].n = 0;
    return f;
}
static void randomRun (bool hand)
{
    std::uint32_t s = 11; double worstClick = 0, worstStep = 0, peak = 0; int bad = 0, unequal = 0; long allocs = 0;
    for (int k = 0; k < 500; ++k)
    {
        const Flight f = hand ? handFlight (s) : randomFlight (s); const auto m = k % 3 == 0 ? sk::OutMode::surround71 : k % 7 == 0 ? sk::OutMode::surround51 : sk::OutMode::stereo;
        const int bl = 32 << (int) (rnd (s) * 5.99f), n = 24000, second = 3000 + (int) (rnd (s) * 12000);
        std::vector<float> ch[8]; std::vector<double> first;
        for (int pass = 0; pass < (k % 4 == 0 ? 2 : 1); ++pass)
        {
            auto r = sineRig (f, m); std::vector<double> o; o.reserve ((size_t) n * 8); double x[8]; const int block = pass == 0 ? bl : (bl == 32 ? 1024 : 32);
            gAllocs = 0; gWatch = true;
            for (int i = 0; i < n; ++i) { if (i % block == 0) r->d->setParams (r->h.data()); if (i == 10) r->on (60); if (i == second) r->on (64); r->d->process (0, 0, x); for (int c = 0; c < 8; ++c) o.push_back (x[c]); }
            gWatch = false; allocs += gAllocs;
            if (pass == 1) { if (std::memcmp (o.data(), first.data(), o.size() * 8) != 0) ++unequal; }
            else { first = o; for (int c = 0; c < 8; ++c) for (int i = 0; i < n; ++i) { const double v = o[(size_t) (i * 8 + c)]; if (! std::isfinite (v)) { ++bad; break; } ch[c].push_back ((float) v); peak = std::max (peak, std::fabs (v)); } }
        }
        for (int c = 0; c < 8; ++c) if (! ch[c].empty())
        {
            const double q = click (ch[c], 2500, ch[c].size()); if (q > worstClick) worstClick = q;
            for (size_t i = 1; i < ch[c].size(); ++i) worstStep = std::max (worstStep, (double) std::fabs (ch[c][i] - ch[c][i - 1]));
        }
    }
    std::printf ("random: 500 %s paths, peak %.3f, worst above 8 kHz %.1f dBFS, worst step %.4f, unequal %d, bad %d, allocations %ld\n", hand ? "hand-drawn" : "wild", peak, db (worstClick), worstStep, unequal, bad, allocs);
    CHECK (bad == 0, "NaN"); CHECK (unequal == 0, "block sizes differ"); if (hand) CHECK (db (worstClick) < -55, "click"); else CHECK (worstStep < 0.1, "a step"); CHECK (allocs == 0, "allocation on the audio thread");
}

static void testRandom() { randomRun (false); }
static void testHand() { randomRun (true); }

static void testDoppler()
{
    for (float v : { 10.0f, 30.0f, 60.0f }) for (auto m : { sk::OutMode::stereo, sk::OutMode::surround71 })
    {
        const float T = 3, y = 4; Flight f; line (f, -v * T / 2, y, v * T / 2, y, T, 9); auto r = sineRig (f, m); const int on = 0, sr = 48000;
        const auto o = render (*r, (int) (sr * 3.2), 256, on, 81, 8); std::vector<double> x; for (size_t i = 0; i < o.size(); i += 8) { double s = 0; for (int c = 0; c < 8; ++c) if (c != 3) s += o[i + (size_t) c]; x.push_back (s); }
        const double lat = r->d->getLatencySamples() + 2, f0 = 880;
        std::vector<double> up; for (size_t i = 1; i < x.size(); ++i) if (x[i - 1] < 0 && x[i] >= 0) up.push_back ((double) (i - 1) + x[i - 1] / (x[i - 1] - x[i]));
        auto emitted = [&] (double t) { double u = t; for (int i = 0; i < 40; ++i) u = t - (std::hypot (-v * T / 2 + v * u, (double) y) - y) / 343; return u; };
        double worst = 0; int count = 0; const int per = 24;
        for (size_t i = 0; i + per < up.size(); i += per / 2)
        {
            const double t0 = (up[i] - lat - on) / sr, t1 = (up[i + per] - lat - on) / sr; if (t0 < 0.3 || emitted (t1) > T - 0.05) continue;
            const double got = per / (t1 - t0), want = f0 * (emitted (t1) - emitted (t0)) / (t1 - t0); worst = std::max (worst, std::fabs (1200 * std::log2 (got / want))); ++count;
        }
        const double u = 0.5, vr = v * (-v * T / 2 + v * u) / std::hypot (-v * T / 2 + v * u, (double) y);
        std::printf ("doppler: %2.0f m/s %s: worst %.2f cents over %d windows (formula at 0.5 s: x %.4f)\n", v, m == sk::OutMode::stereo ? "stereo" : "7.1", worst, count, 343 / (343 + vr));
        CHECK (count > 50 && worst < 3, "Doppler %g", worst);
    }
}

// a layer that gives a click when it is struck, and nothing else
struct Clicker : Spirit
{
    void prepare (double, int) override {} void start (const NoteInfo&, const LayerData*, std::uint32_t) override {} void release() override {}
    void render (SpiritBlock& b) override { for (int i = 0; i < kBlock; ++i) b.outL[i] = b.outR[i] = i == b.strikeAt ? 0.5f : 0.0f; }
    bool silent() const override { return false; } void view (SpiritView& w) const override { w.level = 0; } unsigned accepts() const override { return acStrike; } void choke() override {}
};
static std::unique_ptr<Spirit> clickers (int) { return std::make_unique<Clicker>(); }
static void testHit()
{
    double worst = 0;
    for (float want : { 0.2f, 0.5f, 0.77f }) for (int rev = 0; rev < 2; ++rev)
    {
        Flight f; line (f, -30, 1.5f, 30, 1.5f, 2); f.hitLayers = 1; f.reverse = rev != 0; CHECK (setFlightHit (f, want), "cannot drag the hit");
        CHECK (std::fabs (flightHit (f) - want) * 2 < 0.001, "dragged to %g, is %g", want, flightHit (f));
        auto r = std::make_unique<Rig>(); r->d->factory = &clickers; r->engine (0, eRelic, false); r->st.flight = f; r->prepare(); const int on = 1013; const auto x = render (*r, 110000, 512, on);
        size_t at = 0; double top = 0; for (size_t i = 0; i < x.size(); i += 2) if (std::fabs (x[i] + x[i + 1]) > top) { top = std::fabs (x[i] + x[i + 1]); at = i / 2; }
        const double got = ((double) at - on - r->d->getLatencySamples()) / 48000.0; worst = std::max (worst, std::fabs (got - want * 2)); CHECK (top > 0.01, "not struck");
        View v; r->d->fillView (v); CHECK (std::fabs (v.flight.hit - want * 2) < 0.001, "view hit %g", v.flight.hit);
    }
    std::printf ("hit: struck within %.3f ms of the drawn moment\n", worst * 1000); CHECK (worst < 0.001, "hit time");
}

static void testSurround()
{
    static const struct { float deg; int ch; } to[] = { { 0, 2 }, { -30, 0 }, { 30, 1 }, { -90, 4 }, { 90, 5 }, { -145, 6 }, { 145, 7 } };
    for (const auto& t : to)
    {
        Flight f; f.on = true; f.n = 1; f.layers = 1; f.size = 0; const float a = t.deg * 0.01745329f; f.p[0] = { 20 * std::sin (a), 20 * std::cos (a), 0 };
        auto r = sineRig (f, sk::OutMode::surround71); r->h[(size_t) layerP (0, lUniWidth)] = 0; r->st.set (layerS (0, sWidth), 0); r->push(); const auto x = render (*r, 20000, 128, 0, 60, 8);
        double e[8] {}; for (size_t i = 8000 * 8; i < x.size(); ++i) e[i % 8] += x[i] * x[i];
        int top = 0; double all = 0; for (int c = 0; c < 8; ++c) { all += e[c]; if (e[c] > e[top]) top = c; }
        CHECK (top == t.ch && e[top] > 0.9 * all, "at %g degrees speaker %d has %g of it (loudest %d)", t.deg, t.ch, e[t.ch] / all, top);
    }
    Flight f; line (f, -15, 2, 15, 2, 1.5f); auto r = sineRig (f, sk::OutMode::stereo); const auto x = render (*r, 96000, 128, 0);
    auto e = [&] (double t, int c) { double s = 0; for (int i = (int) (t * 48000); i < (int) (t * 48000) + 2000; ++i) s += x[(size_t) (2 * i + c)] * x[(size_t) (2 * i + c)]; return s; };
    CHECK (e (0.2, 0) > 8 * e (0.2, 1) && e (1.4, 1) > 8 * e (1.4, 0), "stereo does not travel left to right"); CHECK (e (0.75, 0) > 4 * e (0.1, 0), "not louder when near");
    View v; r->d->fillView (v); CHECK (v.flight.on && v.flight.layer[0].moving && ! v.flight.layer[1].moving && v.flight.progress >= 0.99f, "view %d %g", v.flight.on, v.flight.progress);
    std::printf ("surround: the loudest speaker follows the angle; stereo travels\n");
}

static void testPath()
{
    std::uint32_t s = 5;
    {   // the recorder: a noisy stroke, slow then fast
        FlightRecorder rec; rec.begin(); auto where = [] (double t) { const double u = t < 1.5 ? 0.25 * t / 1.5 : 0.25 + 0.75 * (t - 1.5) / 0.5; return std::pair<float, float> ((float) (8 * std::sin (6.283185307 * u * 0.75)), (float) (8 * std::cos (6.283185307 * u * 0.75))); };
        for (int i = 0; i <= 250; ++i) { const double t = i * 0.008; const auto q = where (t); rec.add (q.first + 0.08f * (2 * rnd (s) - 1), q.second + 0.08f * (2 * rnd (s) - 1), 5000 + t * 1000); }
        Flight f; CHECK (rec.finish (f), "no path"); double worst = 0; for (int i = 5; i < 196; ++i) { const double t = i * 0.01; if (std::fabs (t - 1.5) < 0.08) continue; const auto q = where (t); const auto p = flightPath (f.p.data(), f.n, (float) (t / 2)); worst = std::max (worst, (double) std::hypot (p.x - q.first, p.y - q.second)); }
        std::printf ("recorder: %d points, %.2f s, off by at most %.2f m on an 8 m arc\n", f.n, f.seconds, worst); CHECK (f.n <= 64 && std::fabs (f.seconds - 2) < 0.01 && worst < 0.3, "recorder");
        // no corners in speed: the speed changes by little from one millisecond to the next
        double jump = 0, last = -1; for (int i = 0; i < 2000; ++i) { const auto a = flightPath (f.p.data(), f.n, i / 2000.0f), b = flightPath (f.p.data(), f.n, (i + 1) / 2000.0f); const double sp = std::hypot (b.x - a.x, b.y - a.y) * 1000; if (last >= 0) jump = std::max (jump, std::fabs (sp - last)); last = sp; }
        CHECK (jump < 3, "speed jumps by %g m/s", jump);
    }
    {   // vary, and the same again
        Flight a; line (a, -10, 3, 10, 3, 2); Flight b = a, c = a, d = a; varyFlight (b, 3, 0.5f); varyFlight (c, 3, 0.5f); varyFlight (d, 3, 0);
        CHECK (std::memcmp (&b.p, &c.p, sizeof b.p) == 0 && std::memcmp (&a.p, &b.p, sizeof a.p) != 0 && std::memcmp (&a.p, &d.p, sizeof a.p) == 0, "vary");
    }
    {   // seeds
        Flight f; line (f, -10, 3, 10, 3, 1); f.wild = 1; auto go = [&] (std::uint32_t seed) { auto r = sineRig (f); r->d->regenerate (seed); return render (*r, 40000, 128, 0); };
        const auto a = go (7), b = go (7), c = go (8); CHECK (a == b, "a seed does not repeat"); CHECK (a != c, "seeds are alike");
        auto r = sineRig (f); const auto x = render (*r, 40000, 128, 0); r->d->restart(); r->d->setParams (r->h.data()); const auto y = render (*r, 40000, 128, 0); CHECK (x == y, "restart does not repeat");
    }
    {   // text
        for (int k = 0; k < 100; ++k)
        {
            State a; a.flight = randomFlight (s); a.flight.layers = (std::uint8_t) (s >> 7 & 15); a.flight.follow = (k & 1) != 0; a.flight.keys = (k & 2) != 0;
            auto& y = a.flight.layer[3]; y.n = 16; for (int i = 0; i < 16; ++i) y.p[(size_t) i] = { rnd (s), rnd (s), i / 15.0f };
            text::clean (a); State b; CHECK (text::read (text::write (a), b), "read");
            const Flight &p = a.flight, &q = b.flight; bool same = p.on == q.on && p.keys == q.keys && p.follow == q.follow && p.reverse == q.reverse && p.loop == q.loop && p.layers == q.layers && p.hitLayers == q.hitLayers && p.n == q.n && std::memcmp (&p.hit, &q.hit, 7 * sizeof (float)) == 0 && std::memcmp (p.p.data(), q.p.data(), sizeof p.p) == 0;
            for (int l = 0; l < kLayers; ++l) { const auto &u = p.layer[(size_t) l], &w = q.layer[(size_t) l]; same = same && u.time == w.time && u.angle == w.angle && u.distance == w.distance && u.n == w.n && std::memcmp (u.p.data(), w.p.data(), sizeof u.p) == 0; }
            CHECK (same, "saved and loaded differ (%d)", k);
        }
        State old; CHECK (text::read ("conclave=1;gesture=1;", old) && ! old.flight.on && old.flight.n == 0 && old.flight.keys && old.flight.layers == 15, "an old sound");
        CHECK (text::write (State {}).find ("flight") == std::string::npos, "an empty flight is written");
    }
    {   // Play and the sources
        Flight f; line (f, -10, 3, 10, 3, 1); auto r = sineRig (f); r->d->play (true); double o[8]; double a = 0, b = 0; for (int i = 0; i < 96000; ++i) { r->d->process (0, 0, o); if (i > 20000 && i < 30000) a = std::max (a, std::fabs (o[0])); if (i > 80000) b = std::max (b, std::fabs (o[0])); if (i == 24000) { View v; r->d->fillView (v); CHECK (std::fabs (v.flight.progress - 0.5f) < 0.02f && v.mod[mFlyCloseness] > 0.4f && v.mod[mFlySpeed] > 0.3f && std::fabs (v.mod[mFlyAngle]) < 0.1f, "sources %g %g %g %g", v.flight.progress, v.mod[mFlyCloseness], v.mod[mFlySpeed], v.mod[mFlyAngle]); } }
        CHECK (a > 0.01 && b < 0.001, "Play holds a note for the flight's length (%g, %g)", a, b);
    }
    std::printf ("path: recorder, vary, seeds, text, Play, sources\n");
}

static void testCpu()
{
    for (auto m : { sk::OutMode::stereo, sk::OutMode::surround71 })
    {
        double t[3] = { 1e9, 1e9, 1e9 };
        for (int rep = 0; rep < 3; ++rep) for (int k = 0; k < 3; ++k)
        {
            Flight f; line (f, -20, 3, 20, 3, 4, 64); f.loop = true; f.wild = 0.5f; f.layers = k == 2 ? 15 : 1; f.on = k != 0;
            auto r = std::make_unique<Rig>(); r->d->factory = &sines; for (int l = 0; l < 4; ++l) r->engine (l, eRelic, false); r->st.flight = f; r->keep = false; r->prepare(); r->d->setOutput (m, 0.3); r->d->service(); r->on (60);
            const auto a = std::chrono::steady_clock::now(); r->run (480000); t[k] = std::min (t[k], std::chrono::duration<double> (std::chrono::steady_clock::now() - a).count());
        }
        std::printf ("cpu %s: 4 sine layers %.2f %%, one moving %.2f %%, four moving %.2f %% of a core at 48 kHz: %.2f %% per moving layer\n", m == sk::OutMode::stereo ? "stereo" : "7.1", t[0] * 10, t[1] * 10, t[2] * 10, (t[2] - t[0]) * 10 / 4);
    }
}

// a written sound knows where the flight passes nearest; a roll and a cross vary the flight unless it is locked
static void testMarker()
{
    vary::Sound s = vary::plain(); s.st.set (layerS (0, sEngine), (float) eIron); vary::defaultDials (s, 0, eIron); s.host[(size_t) layerP (0, lLevel)] = -6;
    Flight f; line (f, -20, 2, 20, 2, 2); CHECK (setFlightHit (f, 0.3f), "drag"); s.st.flight = f; vary::Renderer r; const double want = planFlight (f).main;
    for (double sr : { 48000.0, 96000.0 })
    {
        vary::Setup u; u.sr = sr; vary::Clip c, p; CHECK (r.render (s, vary::Score::play (s.st), u, c), "no sound"); CHECK (std::abs (c.hit - std::llround (want * sr)) <= 1, "hit at %lld, want %g", c.hit, want * sr); CHECK (c.seconds() >= 2.0, "shorter than the flight: %g", c.seconds());
        p = c; vary::trim (p); size_t a = 0; while (a < c.size() && c.ch[0][a] != p.ch[0][0]) ++a; CHECK (p.hit >= 0 && std::fabs (p.ch[0][(size_t) p.hit] - c.ch[0][(size_t) c.hit]) == 0, "trim moved the hit");
    }
    {   // a looping flight in a loop: the hit is where the next turn has it
        auto q = s; q.st.flight.loop = true; vary::Clip c; CHECK (r.render (q, vary::Score::notes ({ 60 }, 7, 100, 0), {}, c), "no sound"); CHECK (c.turn == 96000, "turn %lld", c.turn);
        CHECK (vary::cutLoop (c, 1.0, 4.0, 0.25, false), "cut"); CHECK (std::abs (c.hit - std::llround (std::fmod (want + 1.0, 2.0) * 48000)) <= 1, "hit in the loop at %lld", c.hit);
    }
    { auto q = s; q.st.flight.on = false; vary::Clip c; r.render (q, vary::Score::notes ({ 60 }, 0.2, 100, 0.2), {}, c); CHECK (c.hit == -1, "a hit without a flight"); }
    auto same = [] (const Flight& a, const Flight& b) { return std::memcmp (&a.p, &b.p, sizeof a.p) == 0 && a.seconds == b.seconds; };
    auto a = s, b = s; vary::roll (a, 11, 0.6f); CHECK (! same (a.st.flight, s.st.flight), "a roll left the flight"); b.st.lockGroups = 1u << gFlight; vary::roll (b, 11, 0.6f); CHECK (same (b.st.flight, s.st.flight), "the lock does not hold");
    Flight g; line (g, 5, 9, -5, 1, 4); auto B = s; B.st.flight = g;
    CHECK (same (vary::cross (s, B, { 0, 0, 0, 0, 0, 0 }, 0.5f, 5, 0).st.flight, f) && same (vary::cross (s, B, { 2, 2, 2, 2, 2, 2 }, 0.5f, 5, 0).st.flight, g), "cross, all from one side");
    CHECK (! same (vary::cross (s, B, { 1, 1, 1, 1, 1, 1 }, 1.0f, 5, 2).st.flight, f), "a child's flight is a relative"); auto A = s; A.st.lockGroups = 1u << gFlight; CHECK (same (vary::cross (A, B, { 2, 2, 2, 2, 2, 2 }, 0.5f, 5, 1).st.flight, f), "cross, locked");
    CHECK (std::fabs (vary::planScore (s, {}).length - 2.0) < 1e-6, "a set's note is shorter than the flight");
    std::printf ("marker: hit at %.3f s; roll, cross and the lock\n", want);
}

int main (int argc, char** argv)
{
    const std::string what = argc > 1 ? argv[1] : "";
    const struct { const char* name; void (*fn)(); } parts[] = { { "off", testOff }, { "random", testRandom }, { "hand", testHand }, { "doppler", testDoppler }, { "hit", testHit }, { "surround", testSurround }, { "path", testPath }, { "cpu", testCpu }, { "marker", testMarker } };
    for (const auto& p : parts) if (what.empty() || what == p.name) p.fn();
    std::printf (fails ? "%d failed\n" : "flight: passed\n", fails); return fails ? 1 : 0;
}
