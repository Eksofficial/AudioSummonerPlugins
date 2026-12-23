// The join and the ten endings: no step at the cut, level and brightness carried over it, silence in time, endings that differ.
#include "fsk_test.h"
int main()
{
    for (double sr : { 48000.0, 44100.0, 96000.0 })
    {
        double worstStep = 0, worstLvl = 0, worstCen = 0, sumL = 0, sumC = 0; int n = 0, overL = 0, overC = 0;
        Voice v; v.prepare (sr); auto p = defaults(); Buf L, R;
        std::vector<double> steps; double eL[kNumEndings] = {}, eC[kNumEndings] = {}; int eN = 0;
        for (int snd = 0; snd < kSounds; ++snd)
        {
            const St s = makeSound (snd, sr); double sl = 0, sc = 0, ss = 0; int m = 0;
            for (int e = 0; e < kNumEndings; ++e) for (double at : { 0.23, 0.41, 0.603, 0.87 })
            {
                const int cut = (int) (at * s.L.size()); p[pEnding] = (float) e;
                renderCancel (v, s.L.data(), s.R.data(), (int) s.L.size(), cut, sr, p.data(), 1, 0, true, L, R);
                const double st = std::max (stepAt (L, cut, sr), stepAt (R, cut, sr));
                const int w = (int) (0.02 * sr);
                const double dl = std::abs (db (rms (L, cut, cut + w)) - db (rms (L, cut - w, cut)));
                const double dc = std::abs (std::log2 (centroid (L, cut, w, sr) / centroid (L, cut - w, w, sr)));
                steps.push_back (st);
                if (snd != sReload)
                {   // (the reload is nearly silent at some of these places)
                    worstStep = std::max (worstStep, st); worstLvl = std::max (worstLvl, dl); worstCen = std::max (worstCen, dc); sumL += dl; sumC += dc; ++n;
                    sl += dl; sc += dc; ss = std::max (ss, st); ++m; overL += dl > 3; overC += dc > 0.5; eL[e] += dl; eC[e] += dc; if (e == 0) ++eN;
                }
                CHECK (st < 2.5, "%s %s at %.2f: step %.2f", kSoundNames[snd], kEndingNames[e], at, st);
                const int T = (int) (Settings::from (p.data()).T * sr), tail = (int) (Settings::from (p.data()).tail() * sr);
                CHECK ((int) L.size() <= cut + T + tail + 8, "too long: %s", kEndingNames[e]);
                CHECK (rms (L, (int) L.size() - 48, (int) L.size()) < 0.001, "%s does not end in silence", kEndingNames[e]);
            }
            if (sr == 48000.0 && snd != sReload) printf ("  %-8s level change %.2f dB, brightness %.2f oct (means), worst step %.2f\n", kSoundNames[snd], sl / std::max (1, m), sc / std::max (1, m), ss);
        }
        if (sr == 48000.0) for (int e = 0; e < kNumEndings; ++e) printf ("  %-10s first 20 ms against the last 20: %.2f dB, %.2f oct\n", kEndingNames[e], eL[e] / eN, eC[e] / eN);
        printf ("%.0f Hz: %d cuts: step worst %.2f; level mean %.2f worst %.2f dB (%d over 3); centroid mean %.2f worst %.2f oct (%d over 0.5)\n", sr, n, worstStep, sumL / n, worstLvl, overL, sumC / n, worstCen, overC);
        CHECK (sumL / n < 1.8, "level"); CHECK (sumC / n < 0.27, "centroid");
    }
    {   // the reload, cut where Forsaken itself would cut it (just after each click), where it is dying away fast
        const double fs = 48000; Voice q; q.prepare (fs); auto d = defaults(); Buf L, R; const St s = makeSound (sReload, fs); const int len = (int) s.L.size();
        const auto at = findExits (s.L.data(), s.R.data(), len, fs, kMaxPoints); double lv = 0, ce = 0, st = 0, lw = 0; int m = 0;
        for (int e = 0; e < kNumEndings; ++e) for (float a : at)
        {
            const int cut = cutSample (a, len, fs), w = 960; d[pEnding] = (float) e; renderCancel (q, s.L.data(), s.R.data(), len, cut, fs, d.data(), 1, 0, true, L, R);
            const double dl = std::abs (db (rms (L, cut, cut + w)) - db (rms (L, cut - w, cut))); lv += dl; lw = std::max (lw, dl); ce += std::abs (std::log2 (centroid (L, cut, w, fs) / centroid (L, cut - w, w, fs))); st = std::max ({ st, stepAt (L, cut, fs), stepAt (R, cut, fs) }); ++m;
        }
        printf ("reload at its %d own exits, %d cuts: level change %.2f dB (worst %.2f), brightness %.2f oct, worst step %.2f\n", (int) at.size(), m, lv / m, lw, ce / m, st); CHECK (m > 0 && st < 1.6, "reload step");
    }
    {   // 3000 cuts all over five sounds: the first 8 ms never jump further than the sound itself did in the 30 ms before
        const double fs = 48000; Voice q; q.prepare (fs); auto d = defaults(); double worst = 0; int bad = 0; const char* who = "";
        for (int snd : { sTone, sNoise, sSpell, sCharge, sVoice })
        {
            const St s = makeSound (snd, fs);
            for (int k = 0; k < 600; ++k)
            {
                const int cut = 20000 + k * 121; d[pEnding] = (float) (k % 2 ? eDispel : eDrop); giveHistory (q, Settings::from (d.data()), s.L.data(), s.R.data(), cut); q.start (Settings::from (d.data()), 1, 0, 1);
                double most = 0, own = 0, last = s.L[(size_t) cut - 1], l, r; for (int i = 0; i < 380; ++i) { q.process (l, r); most = std::max (most, std::abs (l - last)); last = l; }
                for (int i = cut - 1440; i < cut; ++i) own = std::max (own, (double) std::abs (s.L[(size_t) i] - s.L[(size_t) i - 1]));
                if (most / own > worst) { worst = most / own; who = kSoundNames[snd]; } bad += most > 1.6 * own;
            }
        }
        printf ("3000 cuts: largest jump against the sound's own %.2f (%s), over 1.6: %d\n", worst, who, bad); CHECK (bad == 0, "jumps");
    }
    // how the endings differ: level, brightness and place over 8 parts of the ending, on three sounds
    const double sr = 48000; Voice v; v.prepare (sr); auto p = defaults(); Buf L, R; p[pSpace] = 0; p[pLength] = 0.8f;
    std::vector<std::vector<double>> F;
    for (int e = 0; e < kNumEndings; ++e)
    {
        std::vector<double> f; p[pEnding] = (float) e; std::string row;
        double loud = 0;
        for (int snd : { sSpell, sEngine, sCharge })
        {
            const St s = makeSound (snd, sr); const int cut = 60000; const double r0 = rms (s.L, cut - 960, cut), c0 = centroid (s.L, cut - 4096, 4096, sr);
            renderCancel (v, s.L.data(), s.R.data(), (int) s.L.size(), cut, sr, p.data(), 1, 0, false, L, R);
            loud = std::max (loud, rms (L, 0, 38400) / r0);
            for (int k = 0; k < 8; ++k)
            {
                const double l = std::max (-48.0, db (rms (L, k * 4800, (k + 1) * 4800) / r0)), c = l > -47 ? std::log2 (centroid (L, k * 4800, 4800, sr) / c0) : 0;
                f.push_back (l / 6.0); f.push_back (c);
                if (snd == sSpell) { char b[40]; snprintf (b, 40, "%5.0f/%+.1f", l, c); row += b; }
            }
        }
        printf ("%-10s spell dB/oct:%s  loudest rms %+.1f dB\n", kEndingNames[e], row.c_str(), db (loud)); F.push_back (f);
    }
    double least = 1e9; int a = 0, b = 0;
    for (int i = 0; i < kNumEndings; ++i) for (int j = 0; j < i; ++j) { double d = 0; for (size_t k = 0; k < F[0].size(); ++k) d += std::pow (F[(size_t) i][k] - F[(size_t) j][k], 2); d = std::sqrt (d / F[0].size()); if (d < least) { least = d; a = i; b = j; } }
    printf ("nearest pair: %s and %s, %.2f (1 = 6 dB or an octave apart all along)\n", kEndingNames[a], kEndingNames[b], least);
    CHECK (least > 0.5, "two endings are alike");
    printf ("%s\n", fails ? "FAILED" : "ok"); return fails != 0;
}
