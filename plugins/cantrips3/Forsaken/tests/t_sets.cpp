// The presets, the controls and the files.
#include "fsk_test.h"
int main()
{
    const double sr = 48000; Voice v; v.prepare (sr); Buf L, R, A, B;
    const St spell = makeSound (sSpell, sr), eng = makeSound (sEngine, sr), chg = makeSound (sCharge, sr);
    auto loud = [&] (const Buf& x) { double m = 0; for (int i = 0; i + 2400 < (int) x.size() + 2400; i += 1200) m = std::max (m, rms (x, i, i + 2400)); return m; };
    printf ("%-22s ending against the sound: loudest 50 ms (dB), length to -60 dB (s)\n", "");
    double lo = 1e9, hi = -1e9;
    for (auto& pr : presets())
    {
        const auto p = sk::presetValues (pr, kParams, kNumParams); double sum = 0; std::string row; char b[60];
        for (const St* s : { &spell, &eng, &chg })
        {
            const int cut = 62000; renderCancel (v, s->L.data(), s->R.data(), (int) s->L.size(), cut, sr, p.data(), 3, 0, false, L, R);
            for (float x : L) if (! std::isfinite (x)) { CHECK (false, "%s NaN", pr.name); break; }
            const double ref = rms (s->L, cut - 2400, cut), d = db (loud (L) / ref); sum += d; int e = (int) L.size() - 1; while (e > 0 && std::abs (L[(size_t) e]) < ref * 0.001) --e;
            snprintf (b, 60, "  %+5.1f %4.2f", d, e / sr); row += b;
        }
        printf ("%-22s%s\n", pr.name, row.c_str()); lo = std::min (lo, sum / 3); hi = std::max (hi, sum / 3);
        const double T = Settings::from (p.data()).T; CHECK (rms (L, 0, (int) (T * 0.5 * sr)) > 0.004, "%s near silent", pr.name);
    }
    printf ("presets: %d, loudness %.1f to %.1f dB\n", (int) presets().size(), lo, hi); CHECK (hi - lo < 8.5, "presets are far apart");
    // seeds
    auto p = defaults(); const int cut = 62000; auto go = [&] (unsigned seed, int k, Buf& a) { Buf r; renderCancel (v, spell.L.data(), spell.R.data(), (int) spell.L.size(), cut, sr, p.data(), seed, k, false, a, r); };
    auto dist = [&] (const Buf& a, const Buf& b) { const size_t n = std::max (a.size(), b.size()); double d = 0, e = 1e-12; for (size_t i = 0; i < n; ++i) { const double x = i < a.size() ? a[i] : 0, y = i < b.size() ? b[i] : 0; d += (x - y) * (x - y); e += x * x; } return std::sqrt (d / e); };
    for (int e = 0; e < kNumEndings; ++e) { p[pEnding] = (float) e; go (5, 2, A); go (9, 1, B); go (5, 2, B); CHECK (A == B, "seed does not repeat"); go (5, 3, B); CHECK (dist (A, B) > 0.2, "%s variations alike", kEndingNames[e]); go (6, 0, B); go (5, 0, A); printf ("%s%s %.2f", e ? ", " : "another seed changes: ", kEndingNames[e], dist (A, B)); } printf ("\n");
    // each control, from one end to the other, on each ending: how far it moves level or brightness over the ending
    for (auto [i, a, b, name] : { std::tuple<int, float, float, const char*> { pForce, 0, 100, "Force" }, { pSpace, 0, 100, "Space" }, { pPitch, -12, 12, "Pitch" }, { pTone, -100, 100, "Tone" }, { pScatter, 0, 100, "Scatter" }, { pLayer, -80, 80, "Layer" }, { pGrab, 20, 400, "Grab" }, { pLength, 0.2f, 2.0f, "Length" } })
    {
        printf ("%-8s", name);
        for (int e = 0; e < kNumEndings; ++e)
        {
            p = defaults(); p[pEnding] = (float) e; p[(size_t) i] = a; Buf r; renderCancel (v, eng.L.data(), eng.R.data(), (int) eng.L.size(), cut, sr, p.data(), 1, 0, false, A, L); p[(size_t) i] = b; renderCancel (v, eng.L.data(), eng.R.data(), (int) eng.L.size(), cut, sr, p.data(), 1, 0, false, B, R);
            const size_t n = std::max (A.size(), B.size()); A.resize (n); B.resize (n); L.resize (n); R.resize (n);
            for (size_t q = 0; q < n; ++q) { L[q] = A[q] - L[q]; R[q] = B[q] - R[q]; }   // (and the sides: a control may move the stereo)
            double d = 0, w = 0; const double ref = rms (eng.L, cut - 2400, cut);
            for (int k = 0; (k + 1) * 2400 < (int) n; ++k) for (int sd = 0; sd < 2; ++sd)
            {   // 12 third-octave-ish bands of 50 ms steps, floor 40 dB under the sound
                const auto x = spectrum (sd ? L : A, k * 2400, 2400), y = spectrum (sd ? R : B, k * 2400, 2400);
                for (int q = 0; q < 12; ++q) { const size_t f0 = (size_t) (2 * std::pow (2.0, q * 0.8)), f1 = std::min (x.size(), (size_t) (2 * std::pow (2.0, (q + 1) * 0.8)) + 1); double ex = 0, ey = 0; for (size_t f = f0; f < f1; ++f) { ex += x[f]; ey += y[f]; } const double fl = ref * ref * 2400 * 2400 * 0.375 * 0.5 * 1e-4; if (ex < fl && ey < fl) continue; d += std::abs (10 * std::log10 ((ex + fl) / (ey + fl))); w += 1; }
            }
            printf ("  %s %.1f", kEndingNames[e], d / std::max (1.0, w)); CHECK (d / std::max (1.0, w) > (i == pGrab ? 1.0 : 2.0), "%s does little to %s", name, kEndingNames[e]);
        }
        printf (" dB\n");
    }
    // the files: ending only = the whole file from the exit on; the whole starts as the sound does
    double worst = 0, head = 0; p = defaults();
    for (int e = 0; e < kNumEndings; ++e) for (int k = 0; k < 3; ++k) { p[pEnding] = (float) e; const int c = 30011 + 13007 * k; renderCancel (v, chg.L.data(), chg.R.data(), (int) chg.L.size(), c, sr, p.data(), 2, k, true, L, R); renderCancel (v, chg.L.data(), chg.R.data(), (int) chg.L.size(), c, sr, p.data(), 2, k, false, A, B);
        for (int i = 0; i < c; ++i) head = std::max (head, (double) std::abs (L[(size_t) i] - chg.L[(size_t) i]));
        for (size_t i = 0; i < std::min (A.size(), L.size() - (size_t) c); ++i) worst = std::max (worst, (double) std::abs (A[i] - L[(size_t) c + i])); }
    printf ("files: ending alone against the whole %.2g, the start against the sound %.2g\n", worst, head); CHECK (worst < 1e-4 && head < 1e-7, "files do not line up");
    // a very short sound, a cut at the very start, a mono sound, one that cancels in mono
    { Buf a (300, 0.2f); CHECK (renderCancel (v, a.data(), nullptr, 300, 5, sr, p.data(), 1, 0, true, L, R) && std::isfinite (rms (L, 0, (int) L.size())), "short"); Buf q = spell.L; for (auto& x : q) x = -x; p[pEnding] = eDrop; renderCancel (v, spell.L.data(), q.data(), (int) q.size(), cut, sr, p.data(), 1, 0, false, L, R); CHECK (rms (L, 0, 4800) > 0.02, "side-only sound"); }
    for (int snd : { sReload, sTone, sSpell }) { const St s = makeSound (snd, sr); const auto f = findExits (s.L.data(), s.R.data(), (int) s.L.size(), sr, 8); printf ("events in %s:", kSoundNames[snd]); for (float x : f) printf (" %.3f s", x * s.L.size() / sr); printf ("\n"); if (snd == sReload) CHECK (f.size() == 5 && std::abs (f[1] * 2 - 0.595) < 0.012, "events"); }
    p = defaults(); p[pPoints] = 8; p[pVariations] = 8; printf ("variations that fit, 8 points of a 20 s sound: %d alone, ", variationsThatFit (p.data(), 20)); p[pExport] = 1; printf ("%d whole\n", variationsThatFit (p.data(), 20));
    printf ("%s\n", fails ? "FAILED" : "ok"); return fails != 0;
}
