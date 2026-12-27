// Tank: does each control do what it says? (synthetic signals; whether it sounds good is for ears)
#include "tank_test.h"

static double delayOf (const Chain&, int N, int K, double a, double hz, double sr)   // the design: (a + z^-K) / (1 + a z^-K), N times, one sample between stages
{ const double w = sk::twoPi * hz / sr; return N * K * (1 - a * a) / (1 + 2 * a * std::cos (K * w) + a * a) + N - 1; }

int main (int argc, char** argv)
{
    ftz();
    const int part = argc > 1 ? std::atoi (argv[1]) : 0;   // 1, 2, 3: a part (run side by side); none: all
    const double sr = 48000;
    if (part == 0 || part == 1)
    {
        std::puts ("-- chirp: group delay by frequency against the design");
        for (int m = 0; m < kNumMaterials; ++m) for (double a : { 0.6, -0.6 })
        {
            const auto& sp = specOf (m); const int K = std::max (1, (int) std::lround (sr / (2 * sp.fc)));
            Chain c; c.init(); c.set (sp.stages, K);
            float as[8]; for (auto& v : as) v = (float) a;
            const int n = 1 << 15; std::vector<double> h ((size_t) n);
            for (int i = 0; i < n; ++i) { float x[8] = {}, y[8]; if (i == 0) for (auto& v : x) v = 1; c.process (x, as, y, true); h[(size_t) i] = y[5]; }
            double worst = 0, first = 0, last = 0;
            for (double f = 100; f < sp.fc * 0.9; f *= 1.25)
            {
                const double w = sk::twoPi * f / sr; double re = 0, im = 0, nr = 0, ni = 0;   // group delay = Re (FFT (n h) / FFT (h))
                for (int i = 0; i < n; ++i) { const double cs = std::cos (w * i), sn = -std::sin (w * i); re += h[(size_t) i] * cs; im += h[(size_t) i] * sn; nr += i * h[(size_t) i] * cs; ni += i * h[(size_t) i] * sn; }
                const double gd = (nr * re + ni * im) / (re * re + im * im);
                worst = std::max (worst, std::abs (gd - delayOf (c, sp.stages, K, a, f, sr))); if (first == 0) first = gd; last = gd;
            }
            CHECK (worst < 1.0 && (a > 0 ? last > first * 1.5 : first > last * 1.5), "%-12s a %+.1f: 100 Hz %6.1f ms, %.0f Hz %6.1f ms; furthest from the design %.3f samples", kMaterialNames[m], a, first / 48, sp.fc * 0.9, last / 48, worst);
        }
        std::puts ("-- through the whole plugin: which band of a click arrives first");
        for (int m = 0; m < kNumMaterials; ++m)
        {
            // when the energy of a band arrives (its centre of gravity in time), the upper band less the lower one
            const double fc = specOf (m).fc;
            auto gap = [&] (double ch)
            {
                Rig r (with ({ { pMaterial, m }, { pSprings, 1 }, { pChirp, ch }, { pMix, 100 }, { pHeat, 0 }, { pDecay, 0.2 } }), sr);
                auto o = r.run (1.0, [] (int i) { return i == 100 ? 1.0 : 0.0; });
                auto when = [&] (double f) { auto b = band (o.c[0], sr, f, 2.5); double e = 0, t = 0; for (size_t i = 0; i < b.size(); ++i) { e += b[i] * b[i]; t += i * (double) b[i] * b[i]; } return t / e / 48.0; };
                return when (fc * 0.7) - when (std::min (300.0, fc * 0.2));
            };
            const double none = gap (0), fall = gap (90), rise = gap (-90);
            CHECK (fall < none - 4 && rise > none + 1, "%-12s %.0f Hz against 300 Hz: Chirp +90 %+.1f ms (highs first), 0 %+.1f ms, -90 %+.1f ms (lows first)", kMaterialNames[m], fc * 0.7, fall, none, rise);
        }
        std::puts ("-- Decay: seconds to fall 60 dB (octave at 500 Hz, and the whole sound)");
        for (int m = 0; m < kNumMaterials; ++m) for (double rt : { 0.8, 3.0, 10.0 })
        {
            Rig r (with ({ { pMaterial, m }, { pDecay, rt }, { pMix, 100 }, { pHeat, 0 } }), sr);
            const double len = std::min (9.0, 0.6 + rt * 0.75);
            auto o = r.run (len, noiseBurst (sr, 0.4, 0.3)); auto b = band (o.c[0], sr, 500, 1.0);
            auto slope = [&] (const std::vector<float>& v)   // least squares on 50 ms steps, from 0.15 s after the sound stops
            { double sx = 0, sy = 0, sxx = 0, sxy = 0; int n = 0; const double t1 = std::min (len - 0.05, 0.6 + rt * 0.65); for (double t = 0.6; t < t1; t += 0.05) { const double y = db (rms (v, (size_t) (t * sr), (size_t) ((t + 0.05) * sr))); sx += t; sy += y; sxx += t * t; sxy += t * y; ++n; } return -60.0 / ((n * sxy - sx * sy) / (n * sxx - sx * sx)); };
            const double a = slope (b), all = slope (o.c[0]);
            CHECK (std::abs (a / rt - 1) < 0.15 && all / rt > 0.55 && all / rt < 1.25, "%-12s Decay %4.1f s: %5.2f s at 500 Hz, %5.2f s overall", kMaterialNames[m], rt, a, all);
        }
    }
    if (part == 0 || part == 2)
    {
        std::puts ("-- Heat 100 for 60 s, then every material");
        for (int m = 0; m < kNumMaterials; ++m)
        {
            const double secs = m == matAmp ? 60 : 12;
            Rig r (with ({ { pMaterial, m }, { pHeat, 100 }, { pMix, 100 }, { pDecay, 20 }, { pSprings, m == matAmp ? 3 : 4 } }), sr);
            auto o = r.run (secs, noiseBurst (sr, 1.0, 0.9)); double inside = 0; for (int i = 0; i < 4; ++i) inside = std::max (inside, r.d->springEnergy (i));
            const size_t e = o.n(); CHECK (o.finite && o.peak <= sk::dbToLin (-1.0) + 1e-6 && inside < 8 && rms (o.c[0], e - 48000, e) > 0.02, "%-12s %2.0f s: peak %.2f dB, inside the loop %.2f, still howling at %.1f dB", kMaterialNames[m], secs, db (o.peak), inside, db (rms (o.c[0], e - 48000, e)));
        }
        {
            for (double f : { 200.0, 1000.0 })
            {
                Rig r (with ({ { pMaterial, matCable }, { pHeat, 95 }, { pHowl, f }, { pMix, 100 } }), sr); auto o = r.run (8, noiseBurst (sr, 0.3, 0.3));
                double best = 0, at = 0; for (double x = 60; x < 6000; x *= 1.01) { const double g = magAt (o.c[0], 300000, 48000, x, sr); if (g > best) { best = g; at = x; } }
                CHECK (std::abs (std::log2 (at / f)) < 0.7, "Howl Tone %.0f Hz: it howls at %.0f Hz", f, at);
            }
            auto tail = [&] (double h) { Rig r (with ({ { pHeat, h }, { pMix, 100 }, { pDecay, 1.5 } }), sr); auto o = r.run (5, noiseBurst (sr, 0.4, 0.3)); return db (rms (o.c[0], 4 * 48000, 5 * 48000)); };
            const double a = tail (0), b = tail (55), c = tail (85); CHECK (a < b && b < c && c > -40 && a < -90, "the tail 3.6 s on: Heat 0 %.0f dB, 55 %.0f dB, 85 %.0f dB", a, b, c);
        }
        std::puts ("-- Stretch bends what rings, smoothly");
        for (int m : { (int) matAmp, (int) matGarage, (int) matFence, (int) matCable }) for (double to : { 60.0, -60.0 })
        {
            // one spring rings at one of its own tones; its pitch is followed by counting zero crossings while the spring is pulled over 0.5 s
            Rig r (with ({ { pMaterial, m }, { pSprings, 1 }, { pMix, 100 }, { pHeat, 0 }, { pDecay, 20 }, { pChirp, 0 } }), sr);
            r.d->setParams (r.p.data()); const double T = (r.d->loopSamples (0, 500) + 1.0) / sr, f0 = std::round (500 * T) / T;
            auto o = r.run (4.0, [=] (int i) { return i < 48000 ? 0.4 * std::sin (sk::twoPi * f0 * i / 48000.0) * std::min (1.0, i / 2000.0) * std::min (1.0, (48000 - i) / 2000.0) : 0.0; },
                            [=] (int i, Rig& g) { g.p[pStretch] = (float) (to * std::clamp ((i - 72000) / 24000.0, 0.0, 1.0)); }, 64);
            auto hz = [&] (int a, int n) { double best = 0, at = 0; for (double x = f0 * 0.4; x < f0 * 2.4; x *= 1.004) { const double g = magAt (o.c[0], (size_t) a, (size_t) n, x, sr); if (g > best) { best = g; at = x; } } return at; };
            const double before = hz (52000, 9600), mid = hz (81600, 4800), after = hz (130000, 19200);
            const double t0 = T, t1 = T + (std::pow (2.0, -to / 100) - 1) * specOf (m).trip;
            auto hp = o.c[0]; { sk::Biquad b1, b2; b1.highpass (sr, 6000); b2.highpass (sr, 6000); for (auto& v : hp) v = (float) b2.process (b1.process (v)); }
            double click = 0; for (size_t i = 60000; i < 180000; ++i) click = std::max (click, (double) std::abs (hp[i]));
            const double lvl = rms (o.c[0], 60000, 72000) * 1.414;
            CHECK (before > 0 && (to > 0 ? after > before * 1.12 && mid > before : after < before * 0.9 && mid < before) && click < lvl * 0.02 && std::abs (std::log2 (after / before) - std::log2 (t0 / t1)) < 0.12,
                   "%-12s Stretch %+.0f: %.0f Hz, on the way %.0f, then %.0f (x%.2f, the spring's length says x%.2f); above 6 kHz %.0f dB", kMaterialNames[m], to, before, mid, after, after / before, t0 / t1, db (click / lvl));
        }
        {
            Rig r (with ({ { pMaterial, matAmp }, { pSprings, 1 }, { pBoing, 80 } }), sr); std::vector<double> pull; Dsp::View v;
            r.run (2.5, {}, [&] (int i, Rig& g) { g.p[pPull] = i > 4800 && i < 28800 ? 1.0f : 0.0f; if (i % 48 == 0) { g.d->fillView (v); pull.push_back (v.s[0].pull); } });
            int cross = 0; double mx = 0; for (size_t i = 601; i < pull.size(); ++i) if ((pull[i] > 0) != (pull[i - 1] > 0) && std::abs (pull[i] - pull[i - 1]) > 1e-4) ++cross; for (double x : pull) mx = std::max (mx, x);
            CHECK (mx > 0.5 && cross >= 4 && std::abs (pull.back()) < 0.01, "Pull and let go: pulled to %.2f octaves, swings through rest %d times, at rest again (%.4f)", mx, cross, pull.back());
        }
    }
    if (part == 0 || part == 3)
    {
        std::puts ("-- Break");
        for (int n = 1; n <= kSprings; ++n)
        {
            bool ok = true; int cracks = 0; Rig r (with ({ { pSprings, n } }), sr); Dsp::View v;
            for (int b = 0; b <= n; ++b)
            {
                r.p[pBreak] = (float) breakFor (b, n); r.run (0.1, {}); r.d->fillView (v); int c = 0; for (int i = 0; i < kSprings; ++i) { if (v.s[(size_t) i].broken && i < n) ++c; if (v.s[(size_t) i].broken && i >= n) ok = false; }
                ok = ok && c == b && v.broken == b; cracks = v.snaps;
            }
            CHECK (ok && cracks == n, "%d springs: SNAP breaks them one at a time (0 to %d broken, %d cracks)", n, n, cracks);
        }
        {
            auto o1 = breakOrder (1), o2 = breakOrder (2), o3 = breakOrder (1); CHECK (o1 == o3 && o1 != o2, "the order they break in repeats with the seed and changes with it");
            auto level = [&] (double brk, double t) { Rig r (with ({ { pBreak, brk }, { pMix, 100 }, { pSprings, 4 }, { pDecay, 4 } }), sr); auto o = r.run (2.5, noiseBurst (sr, 0.4, 0.3)); return db (rms (o.c[0], (size_t) (t * sr), (size_t) ((t + 0.3) * sr))); };
            const double a = level (0, 1.8), b = level (50, 1.8), c = level (100, 1.8), d0 = level (0, 0.1), d1 = level (100, 0.1);
            CHECK (a > c + 25 && a >= b && std::abs (d0 - d1) < 9, "1.4 s after the sound: intact %.0f dB, half broken %.0f, wreck %.0f; while it plays %.0f and %.0f", a, b, c, d0, d1);
            Rig r (with ({ { pBreak, 50 }, { pSprings, 4 } }), sr); auto o = r.run (1, {}); CHECK (o.peak == 0.0, "loading a broken tank makes no sound");
            r.p = with ({ { pBreak, 75 }, { pSprings, 4 }, { pMix, 80 }, { pDecay, 5 }, { pTone, 5 }, { pHeat, 5 } }); auto q = r.run (1, {}); CHECK (q.peak == 0.0, "nor does a preset with more broken springs");
        }
        std::puts ("-- Kick");
        for (int m = 0; m < kNumMaterials; ++m)
        {
            double pk[4], br[4], e[4]; int k = 0; bool rise = true;
            for (int vel : { 20, 55, 90, 127 })
            {
                Rig r (with ({ { pMaterial, m }, { pMix, 100 }, { pOutput, -24 } }), sr); auto o = r.run (2, {}, [=] (int i, Rig& g) { if (i == 1000) g.d->midiEvent (1, 1, 60, vel); });
                auto hi = o.c[0]; sk::Biquad b; b.highpass (sr, 1500); for (auto& v : hi) v = (float) b.process (v);
                pk[k] = db (o.peak) + 24; e[k] = db (rms (o.c[0], 0, 48000)) + 24; br[k] = db (rms (hi, 0, 48000) / rms (o.c[0], 0, 48000)); if (k) rise = rise && e[k] > e[k - 1] + 0.5; ++k;
            }
            CHECK (rise && e[3] > e[0] + 12 && br[3] > br[0] + 3, "%-12s velocity 20, 55, 90, 127: %.0f, %.0f, %.0f, %.0f dB; share above 1.5 kHz %.0f to %.0f dB; peak %.1f dB before the limiter", kMaterialNames[m], e[0], e[1], e[2], e[3], br[0], br[3], pk[3]);
        }
        {
            auto go = [&] (unsigned seed, int block) { Rig r (with ({ { pBreak, 40 }, { pRattle, 70 }, { pHeat, 60 } }), sr, seed); return r.run (2, noiseBurst (sr, 0.6, 0.5), [] (int i, Rig& g) { if (i == 48000) g.d->command (cmdKick); }, block); };
            auto a = go (7, 256), b = go (7, 256), c = go (8, 256), d = go (7, 33); double dc = 0; for (size_t i = 0; i < a.n(); ++i) dc = std::max (dc, (double) std::abs (a.c[0][i] - c.c[0][i]));
            CHECK (a.c[0] == b.c[0] && a.c[1] == b.c[1], "a seed repeats exactly"); CHECK (a.c[0] == d.c[0], "the block size does not matter"); CHECK (dc > 0.05, "another seed differs (%.2f)", dc);
            Rig r (with ({ { pRattle, 70 } }), sr, 7); r.run (1, noiseBurst (sr, 0.6, 0.5)); r.d->regenerate (7); r.d->reset(); auto x = r.run (1, noiseBurst (sr, 0.6, 0.5)); Rig r2 (with ({ { pRattle, 70 } }), sr, 7); auto y = r2.run (1, noiseBurst (sr, 0.6, 0.5)); CHECK (x.c[0] == y.c[0], "a restart repeats exactly");
            Rig p2 (with ({ { pMix, 100 } }), sr); auto o = p2.run (1, {}, [] (int i, Rig& g) { g.p[pKick] = i > 9600 && i < 20000 ? 1.0f : 0.0f; }); int at = -1; for (size_t i = 0; i < o.n(); ++i) if (std::abs (o.c[0][i]) > 1e-4) { at = (int) i; break; }
            CHECK (at > 9600 && at < 9600 + 1200, "the Kick switch: silent before, sounds %.1f ms after it goes on", (at - 9600) / 48.0);
            Dsp::View v; p2.d->fillView (v); CHECK (v.kicks == 1, "off again does not kick (%d kick)", v.kicks);
        }
        {
            auto e = [&] (double rat, double amp) { Rig r (with ({ { pRattle, rat }, { pMix, 100 } }), sr); Dsp::View v; double sl = 0; r.run (1.5, [=] (int i) { return i > 4800 && i < 14400 ? amp * std::exp (-(i - 4800) / 1500.0) * std::sin (i * 0.03) : 0.0; }, [&] (int i, Rig& g) { if (i % 64 == 0) { g.d->fillView (v); for (auto& s : v.s) sl = std::max (sl, (double) s.slap); } }); return sl; };
            const double a = e (0, 0.8), b = e (100, 0.8), c = e (100, 0.03); CHECK (a == 0 && b > 0.2 && c == 0, "Rattle: a loud hit slaps the springs (%.2f), a quiet one (%.2f) or Rattle 0 (%.2f) does not", b, c, a);
        }
        std::puts ("-- silence, and every material and spring count its own sound");
        { bool z = true; for (auto& pr : presets()) { Rig r (sk::presetValues (pr, kParams, kNumParams), sr); auto o = r.run (0.5, {}); z = z && o.peak == 0.0; } CHECK (z, "silence in is silence out for every preset (no kick)"); }
        {
            auto print = [&] (std::initializer_list<std::pair<int, double>> l) { Rig r (with (l), sr); auto o = r.run (1.6, [] (int i) { return i == 100 ? 1.0 : 0.0; }); std::vector<double> f; for (double hz = 125; hz < 9000; hz *= 2) { auto b = band (o.c[0], sr, hz, 1.4); for (int w = 0; w < 40; ++w) f.push_back (std::max (-90.0, db (rms (b, (size_t) (w * 480), (size_t) (w * 480 + 480))))); } return f; };
            std::vector<std::vector<double>> f; for (int m = 0; m < kNumMaterials; ++m) f.push_back (print ({ { pMaterial, m }, { pMix, 100 }, { pSprings, 3 } }));
            double closest = 1e9; std::string who; for (int a = 0; a < kNumMaterials; ++a) for (int b = 0; b < a; ++b) { double d = 0; for (size_t i = 0; i < f[0].size(); ++i) d += std::abs (f[(size_t) a][i] - f[(size_t) b][i]); d /= f[0].size(); if (d < closest) { closest = d; who = std::string (kMaterialNames[a]) + " and " + kMaterialNames[b]; } }
            CHECK (closest > 5, "materials: the closest two (%s) differ by %.1f dB on average over 7 octaves in 10 ms steps for 0.4 s", who.c_str(), closest);
            // echoes: how many arrivals in the first 150 ms of a click with no chirp
            int last = 0; bool more = true; std::string s; for (int n = 1; n <= 6; ++n) { Rig r (with ({ { pMaterial, matCable }, { pSprings, n }, { pChirp, 0 }, { pMix, 100 }, { pHeat, 0 } }), sr); auto o = r.run (0.135, [] (int i) { return i == 0 ? 1.0 : 0.0; }); int c = 0, hold = 0; std::vector<float> x = o.c[0]; for (size_t i = 0; i < x.size(); ++i) x[i] = std::abs (o.c[0][i]) + std::abs (o.c[1][i]); const float top = *std::max_element (x.begin(), x.end()); for (float v : x) { if (hold > 0) --hold; else if (v > top * 0.3f) { ++c; hold = 90; } } more = more && c > last; last = c; s += std::to_string (c) + " "; }
            CHECK (more, "1 to 6 springs: %sseparate first echoes", s.c_str());
        }
    }
    if (part == 0 || part == 2)
    {
        std::puts ("-- many controls at once: a preset is silent, automation still kicks and cracks");
        float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def;
        auto d = std::make_unique<Dsp>(); d->prepare (sr); d->regenerate (1); d->setParams (v);
        double o[8]; for (int i = 0; i < 256; ++i) d->process (0, 0, o);
        Dsp::View a, b;
        auto move = [&] (float brk) { v[pBreak] = brk; v[pDecay] += 0.1f; v[pTone] += 1; v[pWidth] -= 1; v[pMix] += 1; v[pChirp] += 1; };
        move (0); v[pKick] = 1; d->setParams (v); d->fillView (a);
        CHECK (a.kicks == 1, "Kick automated with five others moving: it kicks (%d)", a.kicks);
        for (int k = 1; k <= 100; ++k) { move ((float) k); d->setParams (v); }
        d->fillView (b);
        CHECK (b.broken > 0 && b.snaps >= b.broken, "Break creeping with others: every spring snaps aloud (%d snaps, %d broken)", b.snaps, b.broken);
        auto e = std::make_unique<Dsp>(); e->prepare (sr); e->regenerate (1);
        for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def;
        e->setParams (v); for (int i = 0; i < 256; ++i) e->process (0, 0, o);
        move (100); e->setParams (v); e->fillView (b);
        CHECK (b.broken > 0 && b.snaps == 0 && b.kicks == 0, "a preset that jumps Break: no crack, no kick (%d snaps)", b.snaps);
    }
    return finish();
}
