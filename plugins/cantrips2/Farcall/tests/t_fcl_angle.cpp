// Farcall 4.0: the angle (stereo, surround, headphones), what a move leaves behind, and the weather that is gone. Synthetic signals only.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips2/Farcall/Source plugins/cantrips2/Farcall/tests/t_fcl_angle.cpp -o /tmp/t_fcl_angle && /tmp/t_fcl_angle
#include "FarcallDsp.h"
#include <cstdio>
#include <functional>
#include <memory>
#include <random>
using namespace fcl;
static int fails = 0;
#define OK(c, ...) do { const bool k_ = (c); if (! k_) ++fails; std::printf (k_ ? "ok   " : "FAIL "); std::printf (__VA_ARGS__); std::printf ("\n"); } while (0)

using Sig = std::function<double (long)>;
struct P { float v[kNumParams]; P() { for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; } P& set (int i, double x) { v[i] = (float) x; return *this; } };
static P preset (const char* n) { P p; for (auto& q : presets()) if (std::string (n) == q.name) for (auto& kv : q.values) p.set (kv.first, kv.second); return p; }
struct R { std::vector<std::array<double, 8>> y; };
using Hook = std::function<void (long, P&)>;
static R run (Dsp& d, P p, double sec, const Sig& in, const Hook& hook = nullptr, double sr = 48000.0)
{
    R r; r.y.resize ((size_t) (sec * sr));
    for (long i = 0; i < (long) r.y.size(); ++i)
    {
        if (i % 256 == 0) { if (hook) hook (i, p); d.setParams (p.v); }
        double o[8] = {}; const double x = in (i); d.process (x, x, o);
        for (int c = 0; c < 8; ++c) r.y[(size_t) i][(size_t) c] = o[c];
    }
    return r;
}
static std::unique_ptr<Dsp> make (sk::OutMode m, double sr = 48000.0) { auto d = std::make_unique<Dsp>(); d->prepare (sr); d->regenerate (1); d->setOutput (m, 0.0); return d; }
static double db (const R& r, int c, double a, double b) { double s = 0; long n = 0; for (long i = (long) (a * 48000); i < (long) (b * 48000) && i < (long) r.y.size(); ++i, ++n) s += r.y[(size_t) i][(size_t) c] * r.y[(size_t) i][(size_t) c]; return 10 * std::log10 (s / std::max (1L, n) + 1e-20); }
static double total (const R& r, double a, double b) { double s = 0; for (int c = 0; c < 8; ++c) s += std::pow (10.0, db (r, c, a, b) / 10); return 10 * std::log10 (s); }
static Sig noise() { auto g = std::make_shared<std::mt19937> (5); auto s = std::make_shared<double> (0.0); return [=] (long) { *s += (((*g)() / 4294967296.0 - 0.5) - *s) * 0.3; return *s * 0.5; }; }
static Sig sine (double f, double until = 1e9) { return [=] (long i) { return i < until * 48000 ? 0.3 * std::sin (2 * M_PI * f * (double) i / 48000) : 0.0; }; }

int main()
{
    using M = sk::OutMode;
    {   // stereo: the side you drag to, and a far sound still leans
        auto rl = [&] (P p) { auto d = make (M::stereo); const R r = run (*d, p, 2, noise()); return db (r, 1, 1, 2) - db (r, 0, 1, 2); };
        const double a0 = rl (P()), a90 = rl (P().set (pAngle, 90)), m90 = rl (P().set (pAngle, -90)), a45 = rl (P().set (pAngle, 45)), a135 = rl (P().set (pAngle, 135)), far = rl (preset ("Far Horn").set (pAngle, 90));
        OK (std::abs (a0) < 0.5, "straight ahead is in the middle (%.1f dB)", a0);
        OK (a90 > 15 && m90 < -15 && a45 > 6 && a45 < a90, "right %.1f, left %.1f, 45 deg %.1f dB", a90, m90, a45);
        OK (std::abs (a135 - a45) < 2.5, "behind right pans like in front right (%.1f)", a135);
        OK (far > 8, "at 540 m, hard right is still %.1f dB to the right", far);
        P c = preset ("Around the Corner").set (pAmount, 100);
        const double c0 = rl (c), cl = rl (P (c).set (pAngle, -30)), cr = rl (P (c).set (pAngle, 60));
        OK (c0 > 1 && cl < 0 && cr > c0, "a corner: ahead %.1f, 30 left %.1f, 60 right %.1f", c0, cl, cr);
    }
    {   // folded to mono, a material does not comb
        P p; p.set (pMaterial, 3).set (pAmount, 65).set (pRoom, 0); const auto lev = [&] (double a) { auto d = make (M::stereo); const R r = run (*d, P (p).set (pAngle, a), 1.5, sine (1000)); double s = 0; for (long i = 48000; i < 72000; ++i) { const double m = r.y[(size_t) i][0] + r.y[(size_t) i][1]; s += m * m; } return 10 * std::log10 (s); };
        const double d = lev (45) - lev (0); OK (d > -1.6 && d < 0.5, "oak at 45 deg folded to mono: %.1f dB", d);
    }
    {   // surround: each speaker, the same loudness all round, the same after a second prepare
        const double az[] = { 0, 30, 90, 150, -30, -90, -150 }; const int sp[] = { 2, 1, 5, 7, 0, 4, 6 }; auto s = make (M::stereo); const double ref = total (run (*s, P(), 2, noise()), 1, 2);
        double worst = 0; bool right = true;
        for (int k = 0; k < 7; ++k)
        {
            auto d = make (M::surround71); if (k & 1) { d->prepare (48000); d->regenerate (1); d->setOutput (M::surround71, 0); }
            const R r = run (*d, P().set (pAngle, az[k]), 2, noise()); worst = std::max (worst, std::abs (total (r, 1, 2) - ref));
            for (int c = 0; c < 8; ++c) if (c != sp[k] && c != 3 && db (r, c, 1, 2) > db (r, sp[k], 1, 2) - 12) right = false;
        }
        OK (right, "7.1: each angle comes from its own speaker, also after a second prepare"); OK (worst < 0.6, "7.1: within %.2f dB of stereo's loudness all round", worst);
        auto a = make (M::binaural), b = make (M::binaural); b->prepare (48000); b->regenerate (1); b->setOutput (M::binaural, 0);
        const R ra = run (*a, P(), 2, noise()), rb = run (*b, P(), 2, noise()); double d = 0; for (size_t i = 0; i < ra.y.size(); ++i) d = std::max (d, std::abs (ra.y[i][0] - rb.y[i][0]));
        OK (std::abs (db (ra, 0, 1, 2) - db (ra, 1, 1, 2)) < 0.5 && d < 1e-9, "headphones: balanced straight ahead (%.2f dB), the same after a second prepare", db (ra, 1, 1, 2) - db (ra, 0, 1, 2));
        auto e = make (M::binaural); const R rr = run (*e, P().set (pAngle, 90), 2, noise()); OK (db (rr, 1, 1, 2) > db (rr, 0, 1, 2) + 2, "headphones: right is right (%.1f dB)", db (rr, 1, 1, 2) - db (rr, 0, 1, 2));
        auto q = make (M::surround71); run (*q, P().set (pAngle, 90), 0.5, noise()); q->setOutput (M::stereo, 0); const R rq = run (*q, P(), 1.5, noise()); OK (std::abs (db (rq, 0, 1, 1.5) - db (rq, 1, 1, 1.5)) < 0.7, "back from 7.1 to stereo: in the middle");
    }
    {   // surround: materials on both sides of the place, the meter runs, reset is silent
        auto side = [&] (int mat) { auto d = make (M::surround71); const R r = run (*d, P().set (pDistance, 100).set (pRoom, 100).set (pAir, 100).set (pMakeup, 0).set (pMaterial, mat).set (pAmount, 90), 3, noise()); return db (r, 4, 1, 3) - db (r, 5, 1, 3); };
        const double a = side (0), b = side (1); OK (std::abs (a - b) < 1.5, "7.1: the place is filtered on both sides (left to right %.1f open, %.1f stone)", a, b);
        auto d = make (M::surround51); run (*d, preset ("Keyhole Whistle").set (pBarrier, 5), 1, noise()); Dsp::View v; d->fillView (v); OK (v.level > 0.01, "5.1: the meter runs (%.2f)", v.level);
        d->reset(); const R z = run (*d, preset ("Keyhole Whistle").set (pBarrier, 5), 0.2, [] (long) { return 0.0; }); OK (total (z, 0, 0.2) < -150, "5.1: silent after reset (%.0f dB)", total (z, 0, 0.2));
    }
    for (auto m : { M::stereo, M::binaural, M::surround71 })
    {   // a jump of the angle: no tick; round the back: hardly a change
        auto edge = [&] (double a, double b) { auto d = make (m); const R r = run (*d, P().set (pRoom, 0).set (pAir, 0).set (pDistance, 0).set (pAngle, a), 2, sine (200), [=] (long i, P& p) { if (i >= 48000) p.set (pAngle, b); });
            double w = 0; for (int c = 0; c < 8; ++c) for (size_t i = 47000; i + 3 < r.y.size() && i < 60000; ++i) w = std::max (w, std::abs (r.y[i + 3][(size_t) c] - 3 * r.y[i + 2][(size_t) c] + 3 * r.y[i + 1][(size_t) c] - r.y[i][(size_t) c])); return 20 * std::log10 (w + 1e-12); };
        const double j = edge (-90, 90), w = edge (178, -178); OK (j < -50 && w < -60, "mode %d: a jump side to side has no tick (%.0f dB), nor one round the back (%.0f dB)", (int) m, j, w);
    }
    {   // the path of a pass turns with the angle; an angle set after it counts
        auto pass = [&] (double a, double* mid) { auto d = make (M::surround71); double s[3]; const R r = run (*d, preset ("Car Passing By").set (pRoom, 0).set (pSpeed, 60).set (pAngle, a), 4.2, noise(), [] (long i, P& p) { if (i >= 4800) p.set (pGo, 1); }); (void) s; for (int c = 0; c < 8; ++c) mid[c] = db (r, c, 1.95, 2.25); return r; };
        double f[8], b[8]; pass (0, f); pass (180, b); OK (f[2] > f[6] + 6 && b[6] > b[2] + 6, "7.1: at 0 it passes in front, at 180 behind you");
        auto d = make (M::stereo); const R r = run (*d, preset ("Car Passing By").set (pSpeed, 200), 6, noise(), [] (long i, P& p) { if (i >= 4800) p.set (pGo, 1); if (i >= 3 * 48000) p.set (pAngle, -60); });
        OK (db (r, 1, 2, 3) > db (r, 0, 2, 3) + 6 && db (r, 0, 4, 6) > db (r, 1, 4, 6) + 6, "an angle set after a pass is where it is heard");
    }
    {   // GO with Doppler: no dive at the start; the end is not cut; music that never stops catches up slowly; a pause lets go
        auto d = make (M::stereo); P p = preset ("Car Passing By").set (pRoom, 0).set (pDoppler, 100); const Hook go = [] (long i, P& q) { if (i >= 48000) q.set (pGo, 1); };
        const R r = run (*d, p, 16, sine (1000), go);
        auto hz = [&] (const R& q, double a, double b) { int n = 0; double first = -1, last = -1; for (long i = (long) (a * 48000) + 1; i < (long) (b * 48000); ++i) { const double u = q.y[(size_t) i - 1][0] + q.y[(size_t) i - 1][1], v = q.y[(size_t) i][0] + q.y[(size_t) i][1]; if (u <= 0 && v > 0) { const double t = (double) i - v / (v - u); if (first < 0) first = t; else ++n; last = t; } } return n * 48000.0 / (last - first); };
        double lo = 1e9; for (double t = 1.03; t < 1.2; t += 0.01) lo = std::min (lo, hz (r, t, t + 0.01)); OK (lo > 985, "GO: the pitch does not dive (lowest %.0f Hz)", lo);
        const double after = 1200 * std::log2 (hz (r, 13.5, 15.5) / 1000); OK (after > 0 && after < 8, "after the pass, sound that goes on is %.1f cents up while it catches up", after);
        auto e = make (M::stereo); const R c = run (*e, p, 16, sine (1000, 13.0), go); long last = 0; double pk = 0; for (long i = 12 * 48000; i < 13 * 48000; ++i) pk = std::max (pk, std::abs (c.y[(size_t) i][1])); for (long i = 13 * 48000; i < 16 * 48000; ++i) if (std::abs (c.y[(size_t) i][1]) > 0.05 * pk) last = i;
        const double tail = last / 48000.0 - 13.0; OK (tail > 0.30 && tail < 0.36, "a sound that stops after a pass is heard to its end (%.2f s later, 115 m)", tail);
        Dsp& q = *e; const R z = run (q, P (p).set (pGo, 1), 0.2, [] (long i) { return i == 100 ? 0.5 : 0.0; }); double at = -1, m = 0; for (size_t i = 0; i < z.y.size(); ++i) if (std::abs (z.y[i][1]) > m) { m = std::abs (z.y[i][1]); at = (double) i; } OK (m > 1e-4 && at < 1500, "after a pause it is on time again (%.0f samples)", at);
    }
    {   // the weather is gone: the old setting does nothing
        P p = preset ("The Abyss"); auto a = make (M::stereo), b = make (M::stereo); const R ra = run (*a, p, 2, noise()), rb = run (*b, P (p).set (pHWeather, 100), 2, noise()); bool same = true; for (size_t i = 0; i < ra.y.size(); ++i) same = same && ra.y[i] == rb.y[i];
        auto c = make (M::stereo); const R s = run (*c, P (p).set (pHWeather, 100), 2, [] (long) { return 0.0; }); OK (same && total (s, 0, 2) < -150, "the old Weather setting changes nothing, and silence stays silent");
        bool used = false; for (auto& q : presets()) for (auto& kv : q.values) used = used || kv.first == pHWeather || kv.first == pAngle; OK (! used && presets().size() == 39, "39 presets, none sets Weather or the angle");
    }
    {   // wild settings, every output and rate
        std::mt19937 g (9); bool fin = true; double pk = 0;
        for (int k = 0; k < 24; ++k)
        {
            const M ms[] = { M::stereo, M::binaural, M::surround51, M::surround71 }; const double sr = k % 3 == 0 ? 44100 : (k % 3 == 1 ? 48000 : 96000); auto d = make (ms[k % 4], sr);
            const R r = run (*d, P(), 1.0, noise(), [&] (long i, P& p) { if (i % 2048 == 0) for (int j = 0; j < kNumParams; ++j) if (j != pCeiling && j != pOutput) p.set (j, kParams[j].lo + (kParams[j].hi - kParams[j].lo) * (g() / 4294967296.0)); }, sr);
            for (auto& f : r.y) for (double v : f) { fin = fin && std::isfinite (v); pk = std::max (pk, std::abs (v)); }
        }
        OK (fin && pk < 0.9, "wild settings: finite, under the ceiling (peak %.2f)", pk);
    }
    std::printf (fails ? "%d FAILED\n" : "ALL OK\n", fails); return fails;
}
