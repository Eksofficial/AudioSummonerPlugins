// Masonry and Hollow together, and the output stage they share (2026-12-22).
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/standalones/Masonry/Source -I plugins/standalones/Hollow/Source plugins/standalones/Hollow/tests/pair_test.cpp -o /tmp/pair && /tmp/pair
// SYNTHETIC: impulses and sines. It shows levels against theory, not how a room sounds.
#include "HollowDsp.h"
#include "MasonryDsp.h"
#include "SkOutStage.h"
#include "SkRoomLevel.h"
#include "SkRoomPresets.h"
#include <complex>
#include <cstdio>
#include <functional>

using namespace sk::room;
using Buf = std::vector<std::vector<float>>;
using Sig = std::function<float (int)>;
static int fails = 0;
static void check (bool ok, const char* what) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", what); if (! ok) ++fails; }
static double dB (double e) { return 10.0 * std::log10 (e + 1e-30); }
static float imp (int i) { return i == 0 ? 1.f : 0.f; }

template <class E> Buf run (E& e, int n, Sig l, Sig r)
{
    Buf o (8, std::vector<float> ((size_t) n)); float a[512], b[512];
    for (int p = 0; p < n; p += 512)
    {
        const int len = std::min (512, n - p); float* q[8];
        for (int i = 0; i < len; ++i) { a[i] = l (p + i); b[i] = r (p + i); }
        for (int c = 0; c < 8; ++c) q[c] = o[(size_t) c].data() + p;
        e.process (a, b, q, len);
    }
    return o;
}
// energy of the seven speakers between about 400 Hz and 2.5 kHz
static double mid (const Buf& o)
{
    double s = 0; const double a = 1 - std::exp (-2 * M_PI * 2500 / 48000), b = 1 - std::exp (-2 * M_PI * 400 / 48000);
    for (int c : { 0, 1, 2, 4, 5, 6, 7 })
    {
        double l = 0, l2 = 0, h = 0, h2 = 0;
        for (float x : o[(size_t) c]) { l += a * (x - l); l2 += a * (l - l2); h += b * (l2 - h); double y = l2 - h; h2 += b * (y - h2); y -= h2; s += y * y; }
    }
    return s;
}

int main()
{
    // 1. the surfaces: two shelves against the absorption table
    double w1 = 0, w4 = 0;
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (int m = 0; m < kNumMaterials; ++m)
            for (int n : { 1, 4 })
            {
                if (m == MatOpenAir) continue;
                float t[7], c[3]; for (int b = 0; b < 7; ++b) t[b] = (float) std::pow (std::sqrt (1.0 - materialAlpha7 (m, b)), n);
                fitShelves (t, sr, c);
                for (int b = 0; b < 7; ++b)
                {
                    const auto z = std::polar (1.0, -2 * M_PI * kAlphaHz[b] / sr);
                    auto lp = [&] (double a) { return a / (1.0 - (1.0 - a) * z); };
                    const double e = std::abs (20 * std::log10 (std::abs ((double) c[0] + (double) c[1] * lp (onePole (kShelfLoHz, sr)) + (double) c[2] * (1.0 - lp (onePole (kShelfHiHz, sr)))) / t[b]));
                    (n == 1 ? w1 : w4) = std::max (n == 1 ? w1 : w4, e);
                }
            }
    std::printf ("surfaces against the table, 125 Hz to 8 kHz: worst %.2f dB after one bounce, %.2f dB after four\n", w1, w4);
    check (w1 < 0.3 && w4 < 2.2, "every material follows the absorption table");

    // 2. Hollow after Masonry in series
    double worst = 0, off = 0, worstE = 0;
    for (const char* name : { "Tavern", "Stone Hall", "Cathedral", "Wooden Hut", "Library", "Throne Room", "Bathhouse", "Glass Atrium", "Padded Booth", "Marble Bath" })
        for (const auto& rp : roomPresets())
        {
            if (std::string (rp.name) != name) continue;
            masonry::Params mp; setPresetRoom (mp, rp); mp.fadeOutMs = 3000;
            hollow::Params hp; setPresetRoom (hp, rp); hp.natural = hp.autoTiming = 1;
            const int n = 48000 * 3;
            masonry::Engine m; m.setParams (mp); m.prepare (48000, 512);
            const auto om = run (m, n, imp, imp);
            RoomData rd; hp.toRoom (rd); Buf one (8, std::vector<float> (4800)); one[0][0] = 1;
            worstE = std::max (worstE, std::abs (dB (earlyEnergy (rd)) - dB (mid (om) / mid (one))));
            auto tail = [&] (int after, Sig l, Sig r) { hp.afterMasonry = after; hollow::Engine h; h.setParams (hp); h.prepare (48000, 512); return mid (run (h, n, l, r)); };
            const double alone = tail (0, imp, imp);
            // a stereo track: Masonry's binaural ring on L and R
            sk::sa::OutputStage st; st.prepare (48000, 50, 0);
            std::vector<float> d ((size_t) n), l ((size_t) n), r ((size_t) n); d[0] = 1;
            const float* eo[8]; for (int c = 0; c < 8; ++c) eo[c] = om[(size_t) c].data();
            float* ch[2] = { l.data(), r.data() }; st.render (eo, d.data(), d.data(), 1.f, ch, 2, false, 0, n);
            auto sl = [&] (int i) { return l[(size_t) i]; }; auto sr = [&] (int i) { return r[(size_t) i]; };
            auto fl = [&] (int i) { return om[0][(size_t) i] + imp (i); }; auto fr = [&] (int i) { return om[1][(size_t) i] + imp (i); };
            const double s0 = dB (tail (0, sl, sr) / alone), s1 = dB (tail (1, sl, sr) / alone), f0 = dB (tail (0, fl, fr) / alone), f1 = dB (tail (2, fl, fr) / alone);
            std::printf ("  %-14s tail in series: stereo %+5.1f dB, with After Masonry %+4.1f; 7.1 %+5.1f dB, with it %+4.1f\n", name, s0, s1, f0, f1);
            worst = std::max ({ worst, std::abs (s1), std::abs (f1) }); off = std::max (off, s0);
        }
    // 2b. the quieter Room (Masonry 1.28): Hollow told of it keeps its tail, Hollow left with the old level would come out too quiet
    double worstNew = 0, wrong = 0;
    for (const char* name : { "Tavern", "Cathedral", "Prison Corridor", "Crypt", "Padded Booth", "Warehouse" })
        for (const auto& rp : roomPresets())
        {
            if (std::string (rp.name) != name) continue;
            masonry::Params mp; setPresetRoom (mp, rp); mp.fadeOutMs = 3000; mp.roomLevel = kLowerGain;
            hollow::Params hp; setPresetRoom (hp, rp); hp.natural = hp.autoTiming = 1;
            const int n = 48000 * 3;
            masonry::Engine m; m.setParams (mp); m.prepare (48000, 512);
            const auto om = run (m, n, imp, imp);
            sk::sa::OutputStage st; st.prepare (48000, 50, 0);
            std::vector<float> d ((size_t) n), l ((size_t) n), r ((size_t) n); d[0] = 1;
            const float* eo[8]; for (int c = 0; c < 8; ++c) eo[c] = om[(size_t) c].data();
            float* ch[2] = { l.data(), r.data() }; st.render (eo, d.data(), d.data(), 1.f, ch, 2, false, 0, n);
            auto tail = [&] (int after, float level, Sig a, Sig b) { hp.afterMasonry = after; hp.masonryLevel = level; hollow::Engine h; h.setParams (hp); h.prepare (48000, 512); return mid (run (h, n, a, b)); };
            auto sl = [&] (int i) { return l[(size_t) i]; }; auto sr = [&] (int i) { return r[(size_t) i]; };
            auto fl = [&] (int i) { return om[0][(size_t) i] + imp (i); }; auto fr = [&] (int i) { return om[1][(size_t) i] + imp (i); };
            const double alone = tail (0, 1.f, imp, imp), s1 = dB (tail (1, kLowerGain, sl, sr) / alone), f1 = dB (tail (2, kLowerGain, fl, fr) / alone), old = dB (tail (1, 1.f, sl, sr) / alone);
            std::printf ("  %-16s quieter Room, After Masonry: stereo %+4.1f dB, 7.1 %+4.1f; with the old level %+4.1f\n", name, s1, f1, old);
            worstNew = std::max ({ worstNew, std::abs (s1), std::abs (f1) }); wrong = std::min (wrong, old);
        }
    check (worstNew < 1.5, "after the quieter Room the tail keeps its level within 1.5 dB");
    check (wrong < -5.0, "and it would not without being told");

    std::printf ("  the reflections' energy is predicted within %.1f dB\n", worstE);
    check (off > 4.0, "without After Masonry the tail is several dB too loud in a hard room");
    check (worst < 2.0, "with it the tail keeps its level within 2 dB");
    check (worstE < 1.5, "earlyEnergy matches what Masonry plays");

    // 3. the output stage
    {
        const int n = 9600; std::vector<std::vector<float>> in (8, std::vector<float> ((size_t) n)), eng (8, std::vector<float> ((size_t) n)), out (8, std::vector<float> ((size_t) n));
        for (int c = 0; c < 8; ++c) for (int i = 0; i < n; ++i) { in[(size_t) c][(size_t) i] = 0.2f * std::sin (0.02f * (float) (c + 1) * (float) i); eng[(size_t) c][(size_t) i] = 1.2f * std::sin (0.05f * (float) i); }
        const float* e[8]; const float* x[8]; float* o[8]; for (int c = 0; c < 8; ++c) { e[c] = eng[(size_t) c].data(); x[c] = in[(size_t) c].data(); o[c] = out[(size_t) c].data(); }
        auto peak = [&] (int ch) { float p = 0; for (int c = 0; c < ch; ++c) for (float v : out[(size_t) c]) p = std::max (p, std::abs (v)); return p; };
        for (int ch : { 2, 4, 6, 8 })
            for (int mode : { 0, 1, 2 })
            {
                sk::sa::OutputStage st; st.softCeiling = true; st.stereoMode = mode; st.prepare (48000, 50, 0);
                st.render (e, x[0], x[1], 1.f, o, ch, mode == 0 && ch == 2, 0, n, x, ch);
                if (peak (ch) > 1.0001f) { std::printf ("  peak %.2f on %d channels\n", peak (ch), ch); check (false, "the ceiling holds after the fold"); }
                st.prepare (48000, 0, 0);
                st.render (e, x[0], x[1], 1.f, o, ch, mode == 0 && ch == 2, 0, n, x, ch);
                float err = 0; for (int c = 0; c < ch; ++c) for (int i = 0; i < n; ++i) err = std::max (err, std::abs (out[(size_t) c][(size_t) i] - in[(size_t) c][(size_t) i]));
                if (! (ch == 2 && mode == 0) && err > 1e-6f) check (false, "Mix 0 is the track as it came, every channel");
            }
        check (true, "the output stage was run on 2, 4, 6 and 8 channels");
        float l, r; const float* q[8]; float v[8] = { 0, 0, 1, 1, 0, 0, 1, 0 }; for (int c = 0; c < 8; ++c) q[c] = v + c;
        sk::sa::foldInput (q, 8, 0, l, r); check (std::abs (l - 1.41421f) < 1e-3f && std::abs (r - 0.70711f) < 1e-3f, "the fold takes centre and sides at -3 dB and leaves the LFE out");
    }

    // 4. faults fixed on 2026-12-22
    {
        masonry::Engine e; masonry::Params p; p.mode = 1; p.slapDistM = 170; p.slapRepeats = 6; p.slapLevelDb = 0; e.setParams (p); e.prepare (48000, 512);
        const auto o = run (e, 48000 * 9, imp, imp);
        double last = -200; bool even = true;
        for (int k = 1; k <= 7; ++k)
        {
            const int c = (int) (k * 340.0 / 343.0 * 48000); double s = 0; for (int ch = 0; ch < 8; ++ch) for (int i = c - 400; i < c + 400; ++i) s += (double) o[(size_t) ch][(size_t) i] * o[(size_t) ch][(size_t) i];
            if (k > 1 && std::abs (dB (s) - last + 6.0) > 1.5) even = false;
            last = dB (s);
        }
        check (even, "seven echoes off a wall 170 m away, each about 6 dB quieter, none piled up");
        double z = 0; for (int i = (int) (5.3 * 48000); i < (int) (5.6 * 48000); ++i) z += std::abs (o[2][(size_t) i]) + std::abs (o[0][(size_t) i]);
        check (z < 1e-4, "nothing where the old delay line ended");
        check (masonry::Engine::tailSeconds (p, 120) > 6.9, "the tail length covers them");
    }
    {
        auto ext = [] (bool flick)
        {
            hollow::Engine e; hollow::Params p; p.openness = 1; p.outsideType = 1; p.tailLevelDb = -60; e.setParams (p); e.prepare (48000, 512);
            auto z = [] (int) { return 0.f; }; run (e, 4800, z, z);
            if (flick) { p.outsideType = 2; e.setParams (p); run (e, 480, z, z); p.outsideType = 1; e.setParams (p); }
            run (e, 48000, z, z); return dB (mid (run (e, 96000, imp, imp)));
        };
        check (std::abs (ext (true) - ext (false)) < 0.1, "a quick change of Outside and back leaves its level alone");
        hollow::Engine e; hollow::Params p; p.chamberOn = p.sourceChamber = 1; p.chamberSize = 0.25f; e.setParams (p); e.prepare (48000, 512);
        const double first = dB (mid (run (e, 96000, imp, imp))); run (e, 48000 * 8, [] (int) { return 0.f; }, [] (int) { return 0.f; });
        check (std::abs (first - dB (mid (run (e, 96000, imp, imp)))) < 0.3, "sound in the chamber: the first hit after a start is as loud as the next");
    }
    std::printf (fails ? "%d FAILED\n" : "ALL OK\n", fails);
    return fails != 0;
}
