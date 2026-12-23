// Tank: every preset, rate and layout: finite, loud enough, under the ceiling, no clicks; the game takes; the cost.
#include "tank_test.h"
#include "TankRender.h"

static double loudest (const Out& o, double sr) { double m = 0; const size_t w = (size_t) (0.4 * sr); for (size_t a = 0; a + w <= o.n(); a += w / 4) { double e = 0; for (auto& c : o.c) e += std::pow (rms (c, a, a + w), 2); m = std::max (m, e); } return 10 * std::log10 (m + 1e-20); }
static double hits (int i, double sr) { const int q = i % (int) (0.5 * sr); const double t = q / sr; static sk::Rng r; if (i == 0) r.seed (3); return std::exp (-t * 16) * (0.35 * std::sin (sk::twoPi * (90 + 160 * std::exp (-t * 30)) * t) + 0.25 * r.bip()); }

int main (int argc, char** argv)
{
    ftz(); const int part = argc > 1 ? std::atoi (argv[1]) : 0;
    if (part == 0 || part == 1)
    {
        std::puts ("-- presets, a drum-like loop in, then KICK alone (loudest 0.4 s, all channels)");
        double lo = 99, hi = -99, klo = 99, khi = -99;
        for (auto& pr : presets())
        {
            const auto p = sk::presetValues (pr, kParams, kNumParams);
            Rig r (p); auto o = r.run (3, [] (int i) { return hits (i, 48000); }); Rig k (p); auto q = k.run (2.5, {}, [] (int i, Rig& g) { if (i == 480) g.d->command (cmdKick); });
            const double a = loudest (o, 48000), b = loudest (q, 48000); lo = std::min (lo, a); hi = std::max (hi, a); klo = std::min (klo, b); khi = std::max (khi, b);
            const double c = sk::dbToLin (p[pCeiling]) + 1e-6; std::string why; if (! o.finite || ! q.finite) why += " not finite"; if (o.peak > c || q.peak > c) why += " over the ceiling"; if (a < -22 || a > -8) why += " level"; if (b < -28 || b > -6) why += " kick level";
            CHECK (why.empty(), "%-18s sound %6.1f dB (peak %5.1f)   kick %6.1f dB (peak %5.1f)%s", pr.name, a, db (o.peak), b, db (q.peak), why.c_str());
        }
        std::printf ("       spread: sound %.1f to %.1f dB, kicks %.1f to %.1f dB\n", lo, hi, klo, khi);
        std::puts ("-- the game takes");
        std::vector<float> src (9600); for (size_t i = 0; i < src.size(); ++i) src[i] = (float) hits ((int) i, 48000);
        for (int i : { 0, 4, 9, 22, 24 })
        {
            const auto p = sk::presetValues (presets()[(size_t) i], kParams, kNumParams); std::vector<std::vector<float>> all; bool ok = true; double shortest = 99, longest = 0;
            for (int kick = 0; kick < 2; ++kick) for (int k = 0; k < 4; ++k) { std::vector<float> L, R, L2, R2; ok = ok && render::renderTake (p, kick ? std::vector<float>() : src, 48000, 5, k, L, R) && render::renderTake (p, kick ? std::vector<float>() : src, 48000, 5, k, L2, R2) && L == L2 && R == R2; for (auto& o : all) ok = ok && o != L; for (float v : L) ok = ok && std::isfinite (v) && std::abs (v) <= 0.8913f; ok = ok && std::abs (L.back()) < 1e-3; shortest = std::min (shortest, L.size() / 48000.0); longest = std::max (longest, L.size() / 48000.0); all.push_back (L); }
            CHECK (ok, "%-18s 4 takes of a sound and 4 kicks: all different, each repeats, %.1f to %.1f s", presets()[(size_t) i].name, shortest, longest);
        }
    }
    if (part == 0 || part == 2)
    {
        std::puts ("-- random settings, rates and layouts");
        for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 }) for (auto m : { sk::OutMode::stereo, sk::OutMode::binaural, sk::OutMode::surround51, sk::OutMode::surround71 })
        {
            sk::Rng r; r.seed (17 + (unsigned) sr + (unsigned) m); Rig g (defaults(), sr, 3, m); double big = 0; bool fin = true; bool idle = true;
            for (int t = 0; t < 14; ++t)
            {
                for (int i = 0; i < kNumParams; ++i) if (r.uni() < 0.5) g.p[(size_t) i] = (float) (kParams[i].kind ? r.below ((int) kParams[i].hi + 1) : r.range (kParams[i].lo, kParams[i].hi));
                g.p[pCeiling] = -1; auto o = g.run (0.15, [&, t] (int) { return (t & 3) == 3 ? 0.0 : 2.0 * r.bip(); }, [&] (int i, Rig& q) { if (i % 1500 == 0) { const double u = r.uni(); if (u < 0.2) q.d->command (cmdKick); else if (u < 0.4) q.d->event (evPull, (float) r.below (6), (float) r.bip(), 0); else if (u < 0.6) q.d->event (evLetGo, 0, 0, 0); else if (u < 0.7) q.d->event (evPluck, (float) r.below (6), (float) r.bip(), 0); else if (u < 0.8) q.d->midiEvent (5, 1, r.below (16384), 0); else if (u < 0.82) q.d->regenerate (r.next()); } });
                fin = fin && o.finite; big = std::max (big, o.peak); const int used = m == sk::OutMode::surround71 ? 8 : m == sk::OutMode::surround51 ? 6 : 2; for (int c = used; c < 8; ++c) for (float v : o.c[c]) idle = idle && v == 0.0f;
            }
            CHECK (fin && idle && big <= sk::dbToLin (-1.0) + 1e-6, "%6.0f Hz, layout %d: finite, peak %.2f dB, unused channels silent", sr, (int) m, db (big));
        }
        std::puts ("-- the same at every rate (Decay at 500 Hz, level)");
        {
            double a[4]; int k = 0; for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 }) { Rig r (with ({ { pMaterial, matCable }, { pMix, 100 } }), sr); auto n = noiseBurst (sr, 0.5, 0.3); sk::Biquad lp; lp.lowpass (sr, 8000); auto o = r.run (1.5, [&] (int i) { return lp.process (n (i)) * std::sqrt (sr / 48000.0); }); auto b = band (o.c[0], sr, 500, 1); a[k++] = db (rms (b, (size_t) (0.6 * sr), (size_t) (0.9 * sr))); }
            CHECK (*std::max_element (a, a + 4) - *std::min_element (a, a + 4) < 4, "tail level at 44.1, 48, 96, 192 kHz: %.1f %.1f %.1f %.1f dB", a[0], a[1], a[2], a[3]);
        }
        std::puts ("-- each spring has its own place");
        for (auto m : { sk::OutMode::stereo, sk::OutMode::surround51, sk::OutMode::surround71 }) { Rig r (with ({ { pSprings, 6 }, { pWidth, 100 }, { pMix, 100 } }), 48000, 1, m); auto o = r.run (1.5, noiseBurst (48000, 0.8, 0.3)); double mn = 99, mx = -99; std::string s; const int used = m == sk::OutMode::stereo ? 2 : m == sk::OutMode::surround51 ? 6 : 8; for (int c = 0; c < used; ++c) { const double v = db (rms (o.c[c], 0, o.n())); s += std::to_string ((int) std::lround (v)) + " "; if (c != 2 && c != 3) { mn = std::min (mn, v); mx = std::max (mx, v); } } double xy = 0, xx = 0, yy = 0; for (size_t i = 0; i < o.n(); ++i) { xy += o.c[0][i] * o.c[1][i]; xx += o.c[0][i] * o.c[0][i]; yy += o.c[1][i] * o.c[1][i]; } const double cor = xy / std::sqrt (xx * yy); CHECK (mx - mn < 9 && cor < 0.7, "layout %d: speakers %sdB; left and right correlate %.2f", (int) m, s.c_str(), cor); }
        {
            Rig r (with ({ { pMix, 0 } }), 48000, 1, sk::OutMode::surround71); const int lat = r.d->getLatencySamples(); double e = 0; double x[8], y[8]; std::vector<std::array<double, 8>> h; sk::Rng q; for (int i = 0; i < 4800; ++i) { for (double& v : x) v = 0.1 * q.bip(); h.push_back ({ x[0], x[1], x[2], x[3], x[4], x[5], x[6], x[7] }); r.d->processMulti (x, 8, y); if (i >= lat) for (int c = 0; c < 8; ++c) e = std::max (e, std::abs (y[c] - h[(size_t) (i - lat)][(size_t) c])); }
            CHECK (e < 1e-9, "Mix 0: all eight channels pass unchanged after %d samples of latency", lat);
        }
    }
    if (part == 0 || part == 3)
    {
        std::puts ("-- clicks: a 180 Hz tone in, one setting jumps; what appears above 7 kHz against the sound");
        for (int i = 0; i < kNumParams; ++i)
        {
            if (i == pKick || i == pVary || i == pKeys || i == pRattle || i == pForce || i == pCeiling || i == pBoing) continue;
            double worst = -200; std::string at;
            for (double to : { (double) kParams[i].lo, (double) kParams[i].hi }) for (int back = 0; back < 2; ++back)
            {
                if (i == pBreak) to = 24;   // (a snap is a crack on purpose: only the wear is checked)
                if (i == pMaterial && back) to = 3;
                auto p = with ({ { pMix, 70 }, { pHeat, 10 } });
                Rig r (p); auto o = r.run (1.6, [] (int s) { return 0.3 * std::min (1.0, s / 9600.0) * std::sin (sk::twoPi * 180 * s / 48000.0); }, [=] (int s, Rig& g) { if (s == 38400) g.p[(size_t) i] = (float) to; if (back && s == 57600) g.p[(size_t) i] = kParams[i].def; }, 64);
                auto h = o.c[0]; sk::Biquad b1, b2; b1.highpass (48000, 7000); b2.highpass (48000, 7000); for (auto& v : h) v = (float) b2.process (b1.process (v)); double c = 0; for (size_t s = 38000; s < h.size(); ++s) c = std::max (c, (double) std::abs (h[s])); const double lv = std::max (rms (o.c[0], 20000, 38000), 0.02) * 1.414; if (db (c / lv) > worst) worst = db (c / lv);
            }
            CHECK (worst < (i == pStretch || i == pPull || i == pChirp ? -28 : -34), "%-12s %6.1f dB", kParams[i].name, worst);
        }
    }
    if (part == 0 || part == 4)
    {
        std::puts ("-- cost (share of one core)");
        for (double sr : { 48000.0, 96000.0 }) for (auto m : { sk::OutMode::stereo, sk::OutMode::surround71 }) for (int k = 0; k < 3; ++k)
        {
            Rig r (k == 0 ? defaults() : with ({ { pMaterial, matCable }, { pSprings, k == 1 ? 4 : 6 }, { pHeat, 60 } }), sr, 1, m); auto n = noiseBurst (sr, 4, 0.2); double best = 1e9; for (int t = 0; t < 3; ++t) best = std::min (best, r.run (1, n).seconds);
            CHECK (best < (k == 2 ? 0.10 : 0.06), "%3.0f kHz %s, %s: %.1f %%", sr / 1000, m == sk::OutMode::stereo ? "stereo" : "7.1   ", k == 0 ? "default (3 springs)  " : k == 1 ? "Bridge Cable, 4      " : "the dearest: Cable, 6", best * 100);
        }
        Rig r (defaults()); r.run (1, noiseBurst (48000, 0.2, 0.2)); r.run (6, {}); std::printf ("       asleep: %.2f %%\n", r.run (2, {}).seconds / 2 * 100);
    }
    return finish();
}
