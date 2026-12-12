// Orbit offline test (synthetic signals only): round trips per layout, object placement, rotation, binaural, passthrough, CPU.
#include "OrbitDsp.h"
#include <chrono>
#include <cstdio>
#include <functional>
#include <vector>
using namespace orb;
static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; std::printf ("FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)
static const double SR = 48000.0;
static std::vector<float> defaults() { std::vector<float> v (kNumParams); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; return v; }
static uint32_t rs = 12345;
static double wn() { rs = rs * 1664525u + 1013904223u; return ((rs >> 8) * (1.0 / 16777216.0)) * 2.0 - 1.0; }

struct Chan { std::vector<double> x[8]; };
static double power (const std::vector<double>& v, size_t a = 0) { double s = 0; size_t n = 0; for (size_t i = a; i < v.size(); ++i) { s += v[i] * v[i]; ++n; } return n ? s / n : 0; }

// run an engine over per-slot input generators; returns per-slot output
static Chan run (Dsp& d, int mask, int N, std::function<void (int, double*)> gen)
{
    Chan o; for (auto& v : o.x) v.reserve ((size_t) N);
    int numIn = 0; for (int k = 0; k < 8; ++k) if (mask & (1 << k)) ++numIn;
    for (int i = 0; i < N; ++i)
    {
        double in[8] = {}, out[8] = {}; gen (i, in); d.processMulti (in, numIn, out);
        for (int k = 0; k < 8; ++k) o.x[k].push_back (out[k]);
    }
    return o;
}
static Dsp make (int mask, std::vector<float> v)
{
    Dsp d; d.prepare (SR); d.setLayoutMask (mask); d.setParams (v.data()); return d;
}
static double db (double p) { return 10.0 * std::log10 (std::max (p, 1e-20)); }

int main()
{
    const int masks[4] = { 0x33, 0x37, 0x3F, 0xFF };   // quad, 5.0, 5.1, 7.1
    const char* names[4] = { "quad", "5.0", "5.1", "7.1" };
    const int N = (int) (3 * SR);

    // 1. the round trip: uncorrelated noise on every speaker channel, Encode then Decode to Speakers
    for (int m = 0; m < 4; ++m)
    {
        const int mask = masks[m];
        auto ve = defaults(); ve[pMode] = 0; ve[pCeiling] = 0;
        auto vd = defaults(); vd[pMode] = 3; vd[pOutput] = 0; vd[pCeiling] = 0;
        Dsp e = make (mask, ve), d = make (mask, vd);
        Chan in; for (auto& v : in.x) v.reserve ((size_t) N);
        Chan amb = run (e, mask, N, [&] (int, double* x) { for (int k = 0; k < 8; ++k) if ((mask & (1 << k)) && k != 3) x[k] = 0.1 * wn(); for (int k = 0; k < 8; ++k) in.x[k].push_back (x[k]); });
        // the ambisonic channels sit on the first four channels of the track (the k-th set bit)
        std::vector<int> slots; for (int k = 0; k < 8; ++k) if (mask & (1 << k)) slots.push_back (k);
        size_t pos = 0;
        Chan back = run (d, mask, N, [&] (int i, double* x) { for (int k = 0; k < 8; ++k) x[k] = amb.x[k][(size_t) i]; (void) pos; });
        std::printf ("%s round trip (dB out vs in, per speaker):", names[m]);
        double worst = 0;
        for (int k = 0; k < 8; ++k)
            if ((mask & (1 << k)) && k != 3)
            {
                const double r = db (power (back.x[k], 4800) / power (in.x[k], 4800 - 0));
                std::printf (" %+.1f", r); worst = std::max (worst, std::abs (r));
            }
        std::printf ("\n");
        CHECK (worst < 4.0, "%s round trip level off by %.1f dB", names[m], worst);
    }

    // 2. an object: which speaker is loudest, and the total power of a point source
    for (int m : { 0, 3 })
    {
        const int mask = masks[m];
        for (double az : { 0.0, 30.0, 90.0, -90.0, 180.0 })
        {
            auto vo = defaults(); vo[pMode] = 1; vo[pAzimuth] = (float) az; vo[pDistance] = 1.0f; vo[pCeiling] = 0;
            auto vd = defaults(); vd[pMode] = 3; vd[pOutput] = 0; vd[pCeiling] = 0;
            Dsp o = make (mask, vo), d = make (mask, vd);
            Chan amb = run (o, mask, N, [&] (int, double* x) { x[0] = 0.1 * wn(); });
            Chan back = run (d, mask, N, [&] (int i, double* x) { for (int k = 0; k < 8; ++k) x[k] = amb.x[k][(size_t) i]; });
            double tot = 0, best = -1; int bk = -1;
            for (int k = 0; k < 8; ++k) if ((mask & (1 << k)) && k != 3) { const double p = power (back.x[k], 4800); tot += p; if (p > best) { best = p; bk = k; } }
            std::printf ("%s object az %+4.0f: loudest slot %d, total %+.1f dB\n", names[m], az, bk, db (tot / (0.01 / 3.0)));
            CHECK (std::abs (db (tot / (0.01 / 3.0))) < 2.5, "%s az %.0f: total power %+.1f dB", names[m], az, db (tot / (0.01 / 3.0)));
            const int want = az == 0 ? (m == 3 ? 2 : -1) : az == 30 ? 1 : az == 90 ? (m == 3 ? 5 : 1) : az == -90 ? (m == 3 ? 4 : 0) : -1;
            if (want >= 0 && (m == 3 || az == 30)) CHECK (bk == want, "%s az %.0f loudest %d want %d", names[m], az, bk, want);
        }
    }

    // 3. rotation: power kept; yaw 90 moves a front sound to the right (dirLeft < 0); pitch 90 puts it overhead
    {
        auto v = defaults(); v[pMode] = 1; v[pDistance] = 1; v[pYaw] = 90;
        Dsp o = make (0x3F, v);
        run (o, 0x3F, (int) (1.0 * SR), [&] (int, double* x) { x[0] = 0.3 * std::sin (0.07 * 6.2831853 * 0 + 1.0) + 0.1 * wn(); });
        Dsp::View vw; o.fillView (vw);
        std::printf ("yaw 90: dirFront %.2f dirLeft %.2f dirUp %.2f\n", vw.dirFront, vw.dirLeft, vw.dirUp);
        CHECK (vw.dirLeft < -0.9 && std::abs (vw.dirFront) < 0.1, "yaw 90 does not move the sound to the right");
        auto p = defaults(); p[pMode] = 1; p[pDistance] = 1; p[pPitch] = 90;
        Dsp o2 = make (0x3F, p);
        run (o2, 0x3F, (int) (1.0 * SR), [&] (int, double* x) { x[0] = 0.1 * wn(); });
        o2.fillView (vw);
        std::printf ("pitch 90: dirFront %.2f dirUp %.2f\n", vw.dirFront, vw.dirUp);
        CHECK (vw.dirUp > 0.9, "pitch 90 does not put it overhead");
        auto r = defaults(); r[pMode] = 1; r[pDistance] = 1; r[pAzimuth] = 90; r[pRoll] = 90;
        Dsp o3 = make (0x3F, r);   // a sound on the right, rolled so the right goes up
        run (o3, 0x3F, (int) (1.0 * SR), [&] (int, double* x) { x[0] = 0.1 * wn(); });
        o3.fillView (vw);
        std::printf ("roll 90 on a sound at the right: dirUp %.2f\n", vw.dirUp);
        CHECK (vw.dirUp > 0.9, "roll does not lift the right side");
        // power through Rotate (random 4-channel signal, any angles)
        auto q = defaults(); q[pMode] = 2; q[pYaw] = 37; q[pPitch] = -22; q[pRoll] = 51; q[pCeiling] = 0;
        Dsp rt = make (0x3F, q);
        Chan back = run (rt, 0x3F, (int) (2 * SR), [&] (int, double* x) { x[0] = 0.1 * wn(); x[1] = 0.07 * wn(); x[2] = 0.05 * wn(); x[3] = 0.09 * wn(); });
        double pin = 0.1 * 0.1 / 3 + 0.07 * 0.07 / 3 + 0.05 * 0.05 / 3 + 0.09 * 0.09 / 3, pout = 0; for (int k = 0; k < 4; ++k) pout += power (back.x[k], 9600);
        std::printf ("rotate power in/out: %+.2f dB\n", db (pout / pin));
        CHECK (std::abs (db (pout / pin)) < 0.3, "rotation changes the power");
    }

    // 4. spin: 6 rpm turns a front sound 90 degrees to the right in 2.5 s
    {
        auto v = defaults(); v[pMode] = 1; v[pDistance] = 1; v[pSpin] = 6;
        Dsp o = make (0x3F, v);
        run (o, 0x3F, (int) (2.5 * SR), [&] (int, double* x) { x[0] = 0.1 * wn(); });
        Dsp::View vw; o.fillView (vw);
        const double ang = std::atan2 (-vw.dirLeft, vw.dirFront) * 180.0 / 3.14159265;
        std::printf ("spin 6 rpm for 2.5 s: the sound is %.0f degrees to the right\n", ang);
        CHECK (std::abs (ang - 90.0) < 12.0, "spin angle %.0f", ang);
    }

    // 5. binaural: front is even, the right is louder in the right ear, behind is duller than in front; level
    {
        double front[2] = {}, right[2] = {}, behind[2] = {}, hfF = 0, hfB = 0;
        for (double az : { 0.0, 90.0, 180.0 })
        {
            auto vo = defaults(); vo[pMode] = 1; vo[pAzimuth] = (float) az; vo[pDistance] = 1.0f; vo[pCeiling] = 0;
            auto vd = defaults(); vd[pMode] = 3; vd[pOutput] = 1; vd[pCeiling] = 0;
            Dsp o = make (0x3F, vo), d = make (0x3F, vd);
            Chan amb = run (o, 0x3F, N, [&] (int, double* x) { x[0] = 0.1 * wn(); });
            Chan back = run (d, 0x3F, N, [&] (int i, double* x) { for (int k = 0; k < 8; ++k) x[k] = amb.x[k][(size_t) i]; });
            double* t = az == 0 ? front : az == 90 ? right : behind;
            t[0] = power (back.x[0], 4800); t[1] = power (back.x[1], 4800);
            // high band share: a one-pole high-pass
            std::vector<double> hp; double s = 0; for (double v : back.x[0]) { s += 0.5 * (v - s); hp.push_back (v - s); }
            if (az == 0) hfF = power (hp, 4800) / t[0]; if (az == 180) hfB = power (hp, 4800) / t[0];
            CHECK (power (back.x[2], 0) == 0.0 && power (back.x[4], 0) == 0.0, "binaural writes other channels");
        }
        std::printf ("binaural: front L %+.1f R %+.1f dB (source 0.1^2/3 = -25.2 dB); right: L %+.1f R %+.1f; behind L %+.1f; highs front %.2f behind %.2f\n",
                     db (front[0]), db (front[1]), db (right[0]), db (right[1]), db (behind[0]), hfF, hfB);
        CHECK (std::abs (db (front[0]) - db (front[1])) < 1.0, "binaural front not even");
        CHECK (db (right[1]) - db (right[0]) > 6.0, "binaural right not louder in the right ear");
        CHECK (std::abs (db (front[0]) - db (0.01 / 3.0) + 3.0) < 2.0, "binaural level %+.1f dB vs source", db (front[0]) - db (0.01 / 3.0));
    }

    // 6. stereo mics: a sound at the right is louder in the right channel
    {
        auto vo = defaults(); vo[pMode] = 1; vo[pAzimuth] = 60; vo[pDistance] = 1.0f; vo[pCeiling] = 0;
        auto vd = defaults(); vd[pMode] = 3; vd[pOutput] = 2; vd[pCeiling] = 0;
        Dsp o = make (0x3F, vo), d = make (0x3F, vd);
        Chan amb = run (o, 0x3F, N, [&] (int, double* x) { x[0] = 0.1 * wn(); });
        Chan back = run (d, 0x3F, N, [&] (int i, double* x) { for (int k = 0; k < 8; ++k) x[k] = amb.x[k][(size_t) i]; });
        std::printf ("stereo mics, source at +60: L %+.1f R %+.1f\n", db (power (back.x[0], 4800)), db (power (back.x[1], 4800)));
        CHECK (power (back.x[1], 4800) > 2.0 * power (back.x[0], 4800), "stereo mics: not louder at the right");
    }

    // 7. fewer than four channels: passes through (delayed by the limiter), flagged
    for (int mode = 0; mode < 4; ++mode)
    {
        auto v = defaults(); v[pMode] = (float) mode; v[pCeiling] = 0;
        Dsp d = make (0x03, v);
        Chan o = run (d, 0x03, 20000, [&] (int i, double* x) { x[0] = 0.3 * std::sin (0.01 * i); x[1] = 0.2 * std::sin (0.013 * i); });
        const int lat = d.getLatencySamples(); double worst = 0;
        for (int i = lat + 10; i < 20000; ++i) worst = std::max (worst, std::abs (o.x[0][(size_t) i] - 0.3 * std::sin (0.01 * (i - lat))));
        Dsp::View vw; d.fillView (vw);
        CHECK (vw.needFour && worst < 1e-9, "mode %d stereo track: needFour %d, pass error %g", mode, (int) vw.needFour, worst);
    }

    // 8. every preset on 7.1, 5.1 and quad: finite, bounded; latency the same in every mode
    {
        const int lat0 = make (0x3F, defaults()).getLatencySamples();
        for (int mask : { 0x33, 0x3F, 0xFF })
            for (auto& pr : presets())
            {
                auto v = sk::presetValues (pr, kParams, kNumParams);
                Dsp d = make (mask, v);
                bool ok = true;
                Chan o = run (d, mask, (int) (2 * SR), [&] (int, double* x) { for (int k = 0; k < 8; ++k) if (mask & (1 << k)) x[k] = 0.3 * wn(); });
                for (auto& ch : o.x) for (double s : ch) if (! std::isfinite (s) || std::abs (s) > 40.0) ok = false;
                CHECK (ok, "preset %s on mask %x not finite", pr.name, mask);
                CHECK (d.getLatencySamples() == lat0, "latency changes with the preset");
            }
    }

    // 9. CPU: binaural decode of 8 channels, and an object with spin
    {
        auto vd = defaults(); vd[pMode] = 3; vd[pOutput] = 1;
        Dsp d = make (0xFF, vd);
        const int M = (int) (10 * SR); auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < M; ++i) { double in[8] = { 0.1 * wn(), 0.05 * wn(), 0.05 * wn(), 0.05 * wn(), 0, 0, 0, 0 }, out[8]; d.processMulti (in, 8, out); }
        const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("CPU binaural decode: 10 s in %.3f s (%.1f x real time)\n", s, 10.0 / s);
        CHECK (10.0 / s > 25.0, "binaural too slow");
    }
    // 10. (audit 2026-12-12) the Speakers decode: a plane wave has the same power from every direction and the energy points where it should
    {
        struct Lay { int mask, nIn; double az[8]; double maxSwing, maxErr; const char* name; };
        const Lay lays[3] = { { 0x33, 4, { 45, -45, 0, 0, 135, -135, 0, 0 }, 0.1, 1.0, "quad" },
                              { 0x3F, 6, { 30, -30, 0, 0, 110, -110, 0, 0 }, 0.5, 20.0, "5.1" },
                              { 0xFF, 8, { 30, -30, 0, 0, 90, -90, 150, -150 }, 0.1, 3.0, "7.1" } };
        for (auto& L : lays)
        {
            double pMin = 1e9, pMax = -1e9, errMax = 0;
            for (int azi = -180; azi < 180; azi += 5)
            {
                auto v = defaults(); v[pMode] = 3; v[pOutput] = 0; v[pCeiling] = 0;
                Dsp d = make (L.mask, v);
                const double az = azi * 3.14159265358979 / 180.0;
                std::vector<int> sl; for (int k = 0; k < 8; ++k) if (L.mask & (1 << k)) sl.push_back (k);
                double in[8] = {}, out[8] = {};
                in[sl[0]] = 0.1; in[sl[1]] = 0.1 * std::sin (az); in[sl[3]] = 0.1 * std::cos (az);
                for (int i = 0; i < 400; ++i) d.processMulti (in, L.nIn, out);
                double p = 0, ex = 0, ey = 0;
                for (int k = 0; k < 8; ++k) if ((L.mask & (1 << k)) && k != 3) { const double g = out[k] / 0.1, a = L.az[k] * 3.14159265358979 / 180.0; p += g * g; ex += g * g * std::cos (a); ey += g * g * std::sin (a); }
                pMin = std::min (pMin, db (p)); pMax = std::max (pMax, db (p));
                double e = std::atan2 (ey, ex) * 180.0 / 3.14159265358979 - azi; while (e > 180) e -= 360; while (e < -180) e += 360; errMax = std::max (errMax, std::abs (e));
            }
            std::printf ("%s speaker decode: power %+.2f .. %+.2f dB, worst direction error %.1f deg\n", L.name, pMin, pMax, errMax);
            CHECK (pMax - pMin < L.maxSwing && std::abs (pMax) < 0.5 && errMax < L.maxErr, "%s decode: swing %.2f dB, error %.1f deg", L.name, pMax - pMin, errMax);
        }
    }

    // 11. (audit) a stereo track in Decode passes through without the limiter; a Yaw jump glides without a zipper
    {
        auto v = defaults(); v[pMode] = 3;
        Dsp d = make (0x03, v); double pk = 0;
        run (d, 0x03, 20000, [&] (int i, double* x) { x[0] = x[1] = 0.99 * std::sin (0.05 * i); });
        Chan o = run (d, 0x03, 20000, [&] (int i, double* x) { x[0] = x[1] = 0.99 * std::sin (0.05 * i); });
        for (double s : o.x[0]) pk = std::max (pk, std::abs (s));
        CHECK (pk > 0.98, "stereo track in Decode is limited (peak %.3f)", pk);
        for (double sr : { 48000.0, 192000.0 })
        {
            auto r = defaults(); r[pMode] = 2; r[pCeiling] = 0;
            Dsp e; e.prepare (sr); e.setLayoutMask (0x33); e.setParams (r.data());
            double prev = 0, prev5 = 0, steady = 0, jump = 0;
            for (int i = 0; i < (int) sr; ++i)
            {
                if (i == (int) (0.5 * sr)) { r[pYaw] = 170; e.setParams (r.data()); }
                double in[8] = {}, out[8] = {}; const double s = 0.5 * std::sin (2 * 3.14159265358979 * 100.0 * i / sr);
                in[0] = s; in[5] = s;   // W and X (slots 0 and 5 of a quad track): a sound in front
                e.processMulti (in, 4, out);
                const double st = std::max (std::abs (out[1] - prev), std::abs (out[5] - prev5)); prev = out[1]; prev5 = out[5];
                if (i > 1000 && i < (int) (0.5 * sr)) steady = std::max (steady, st);
                if (i >= (int) (0.5 * sr)) jump = std::max (jump, st);
            }
            std::printf ("yaw jump 0 -> 170 at %.0f kHz: largest step %.2fx the steady one\n", sr / 1000, jump / steady);
            CHECK (jump < 2.0 * steady, "yaw jump zippers at %.0f Hz (%.1fx)", sr, jump / steady);
        }
    }

    // 12. (audit) Size keeps the loudness through the quad and 7.1 Speakers decode
    for (int mask : { 0x33, 0xFF })
    {
        double lv[2] = {};
        for (int k = 0; k < 2; ++k)
        {
            auto vo = defaults(); vo[pMode] = 1; vo[pDistance] = 1; vo[pSize] = k ? 100.0f : 0.0f; vo[pCeiling] = 0;
            auto vd = defaults(); vd[pMode] = 3; vd[pOutput] = 0; vd[pCeiling] = 0;
            Dsp o = make (mask, vo), d = make (mask, vd);
            Chan amb = run (o, mask, N, [&] (int, double* x) { x[0] = 0.1 * wn(); });
            Chan back = run (d, mask, N, [&] (int i, double* x) { for (int c = 0; c < 8; ++c) x[c] = amb.x[c][(size_t) i]; });
            for (int c = 0; c < 8; ++c) if (c != 3) lv[k] += power (back.x[c], 4800);
        }
        std::printf ("mask %x: Size 100 vs 0 %+.2f dB\n", mask, db (lv[1] / lv[0]));
        CHECK (std::abs (db (lv[1] / lv[0])) < 0.5, "Size changes the level by %+.2f dB", db (lv[1] / lv[0]));
    }

    std::printf (fails == 0 ? "ALL OK\n" : "%d FAILED\n", fails);
    return fails != 0;
}
