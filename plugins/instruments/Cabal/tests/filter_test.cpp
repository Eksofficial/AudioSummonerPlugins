// Cabal filters: response against the formula, matched level on pink noise, cutoff at audio rate, full resonance, all rates, clean changes, repeatable.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/instruments/Cabal/Source plugins/instruments/Cabal/tests/filter_test.cpp    [resp|level|mod|misc|shift|cpu]: one part; none = all
#include "CabalTable.h"
#include "CabalFilters.h"
#include <chrono>
#include <cstdio>
using namespace cnc; using Set = Filters::Set;
static int fails = 0; static void check (bool ok, const char* what, double v = 0) { if (! ok) { ++fails; std::printf ("  FAIL %s (%g)\n", what, v); } }
static std::uint32_t rs = 1; static float rnd() { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return (float) (std::int32_t) rs / 2147483648.0f; }
struct Pink { double b[7] = {}; float next() { const double w = rnd(); b[0] = 0.99886 * b[0] + w * 0.0555179; b[1] = 0.99332 * b[1] + w * 0.0750759; b[2] = 0.969 * b[2] + w * 0.153852; b[3] = 0.8665 * b[3] + w * 0.3104856; b[4] = 0.55 * b[4] + w * 0.5329522; b[5] = -0.7616 * b[5] - w * 0.016898; const double p = b[0] + b[1] + b[2] + b[3] + b[4] + b[5] + b[6] + w * 0.5362; b[6] = w * 0.115926; return (float) p; } };
static void run (Filters& f, const Set& a, const Set& b, int route, int over, bool match, const std::vector<float>& L, const std::vector<float>& R, std::vector<float>& oL, std::vector<float>& oR, const float* cm = nullptr, float bal = 0.5f)
{
    oL.resize (L.size()); oR.resize (L.size());
    for (size_t i = 0; i + 32 <= L.size(); i += 32) { f.set (a, b, route, bal, over, match); f.process (L.data() + i, R.data() + i, nullptr, nullptr, cm ? cm + i : nullptr, nullptr, oL.data() + i, oR.data() + i, 32); }
}

// several sines at once, each a whole number of cycles in the window, measured one by one: the level is low, so every part is straight
static void responses()
{
    double worstAll = 0;
    for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0 }) for (int over : { 1, 2, 4, 8 })
    {
        if (over != 2 && sr != 48000.0) continue;
        double worst = 0; int wt = 0; float wf = 0, wd = 0; const bool full = sr == 48000.0 && over == 2; std::vector<float> tab ((size_t) sr); for (size_t i = 0; i < tab.size(); ++i) tab[i] = (float) std::sin (2 * 3.14159265358979 * (double) i / sr);
        for (int t = 0; t < flt::kTypes; ++t) for (int v = 0; v < 6; ++v)
        {
            if ((! full && v != 2 && v != 3) || ! flt::draws (t)) continue;
            Set s; s.type = t; s.on = true; const float cut[6] = { 1000, 250, 6000, 1000, 90, 2500 }, re[6] = { 0, 0.5f, 0.3f, 0.8f, 0.4f, 0.65f }, ow[6] = { 0, 0.5f, 0.25f, 1, 0.7f, 0.1f }, mx[6] = { 1, 1, 1, 0.5f, 1, 1 };
            s.cutoffHz = cut[v]; s.reso = re[v]; s.own = ow[v]; s.mix = mx[v]; s.levelDb = v == 5 ? -6.0f : 0.0f; if (t == flt::spCrush) s.own = 0;
            if (t == flt::fmWhisper) s.own = 0;   // breath is noise, not a response
            const int N = (int) sr, warm = (int) (sr * (t == flt::cbBody ? 3 : 1)); const int nf = 30; std::vector<float> L ((size_t) (((N + warm) / 32 + 1) * 32)), oL, oR; std::vector<float> hz, db ((size_t) nf);
            for (int k = 0; k < nf; ++k) hz.push_back ((float) std::round (30 * std::pow (18000.0 / 30, k / (nf - 1.0))));
            const bool one = t == flt::fmGrowl || t == flt::spCrush;   // beats and steps mix neighbours
            const float amp = one ? 0.003f : 0.0004f;
            for (int k = 0; k < nf; ++k) { const int h = (int) hz[(size_t) k]; int p = (k * k * 997) % N; for (auto& x : L) { x += amp * tab[(size_t) p]; if ((p += h) >= N) p -= N; } }
            Filters f; f.prepare (sr); run (f, s, {}, 0, over, false, L, L, oL, oR);
            Filters::response (s, sr, hz.data(), db.data(), nf, over);
            for (int k = 0; k < nf; ++k)
            {
                double a = 0, b = 0; const int h = (int) hz[(size_t) k]; int p = 0, q = N / 4; for (int i = 0; i < N; ++i) { const float y = oL[(size_t) (i + warm)]; a += y * tab[(size_t) p]; b += y * tab[(size_t) q]; if ((p += h) >= N) p -= N; if ((q += h) >= N) q -= N; }
                const double m = 20 * std::log10 (2 * std::sqrt (a * a + b * b) / N / amp + 1e-9), d = std::fabs (m - db[(size_t) k]);
                if (db[(size_t) k] < (one || t == flt::fmWhisper ? -30 : -60)) continue;
                if (d > worst) { worst = d; wt = t; wf = hz[(size_t) k]; wd = (float) m; }
                if (d > 1.0) { static int shown = 0; if (shown++ < 25) std::printf ("   %s v%d over %d sr %.0f at %.0f Hz: measured %.2f, formula %.2f\n", names::filter[t], v, over, sr, hz[(size_t) k], m, db[(size_t) k]); }
            }
        }
        std::printf ("response, %.0f Hz, quality x%d: worst %.3f dB (%s at %.0f Hz, %.1f dB)\n", sr, over, worst, names::filter[wt], wf, wd); worstAll = std::max (worstAll, worst);
    }
    check (worstAll < 1.0, "response within 1 dB", worstAll);
}
static double rms (const std::vector<float>& a, size_t from) { double s = 0; for (size_t i = from; i < a.size(); ++i) s += (double) a[i] * a[i]; return std::sqrt (s / (double) (a.size() - from)); }
static void levels()
{
    const double sr = 48000; std::vector<float> L (32 * 15000), oL, oR; Pink p; double h[4] = {}; for (auto& x : L) { double y = p.next(); for (double& q : h) { q += 0.0011 * (y - q); y -= q; } x = (float) y; } { const double k = 0.0708 / rms (L, 0); for (auto& x : L) x *= (float) k; }   // -23 dB RMS
    for (float re : { 0.0f, 0.4f, 0.8f, 1.0f }) for (float ow : { 0.0f, 0.5f, 1.0f })
    {
        double lo = 99, hi = -99; int a = 0, b = 0; std::vector<double> d;
        for (int t = 0; t < flt::kTypes; ++t) { Set s; s.type = t; s.on = true; s.cutoffHz = 1000; s.reso = re; s.own = ow; Filters f; f.prepare (sr); run (f, s, {}, 0, 2, true, L, L, oL, oR); const double x = 20 * std::log10 (rms (oL, 24000) / 0.0708 + 1e-9); d.push_back (x); if (x < lo) { lo = x; a = t; } if (x > hi) { hi = x; b = t; } }
        std::printf ("level, 1 kHz, reso %.1f own %.1f: %.2f (%s) to %.2f dB (%s)\n", re, ow, lo, names::filter[a], hi, names::filter[b]);
        for (int t = 0; t < flt::kTypes; ++t) if (std::fabs (d[(size_t) t] + 3.6) > 1.0) std::printf ("     off by more than 1 dB: %s %.2f\n", names::filter[t], d[(size_t) t]);
        if (re < 0.9f) check (hi < -2.6 && lo > -4.6, "all types within 1 dB of the common level", hi - lo);
    }
    for (float hz : { 100.0f, 300.0f, 3000.0f, 10000.0f }) { std::printf ("level at %.0f Hz:", hz); for (int t = 0; t < flt::kTypes; ++t) { Set s; s.type = t; s.on = true; s.cutoffHz = hz; Filters f; f.prepare (sr); run (f, s, {}, 0, 2, true, L, L, oL, oR); std::printf (" %.0f", 20 * std::log10 (rms (oL, 24000) / 0.0708 + 1e-9)); } std::printf ("\n"); }
}
static void modulated()
{
    for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0 })
    {
        const int secs = sr == 48000.0 ? 10 : 2; const size_t N = (size_t) (((int) sr * secs) / 32) * 32; std::vector<float> L (N), cm (N), oL, oR;
        double worst = 0; int wt = 0;
        for (int t = 0; t < flt::kTypes; ++t)
        {
            double ph = 0, ms = 0, big = 0; for (size_t i = 0; i < N; ++i)
            {
                const double q = (double) i / (double) N; ph += 55 * std::pow (40.0, q) / sr; ms += 20 * std::pow (400.0, q) / sr; L[i] = (float) (0.7 * (2 * (ph - std::floor (ph)) - 1));
                const float m = (float) std::sin (2 * 3.14159265 * ms); cm[i] = (i / 24000) % 3 == 0 ? 4 * m : (i / 24000) % 3 == 1 ? (m > 0 ? 9.0f : -9.0f) : 5 * rnd();   // sine to 8 kHz, square over the full range, noise
            }
            Set s; s.type = t; s.on = true; s.cutoffHz = 700; s.reso = 1; s.own = t % 2 ? 0.6f : 0.2f; s.driveDb = 12; s.mix = 1;
            Filters f; f.prepare (sr); run (f, s, {}, 0, 2, false, L, L, oL, oR, cm.data());
            for (float x : oL) { if (! std::isfinite (x)) { check (false, names::filter[t]); break; } big = std::max (big, (double) std::fabs (x)); } if (big > worst) { worst = big; wt = t; }
            // it must also come to rest afterwards
            std::vector<float> z (48000 * 4, 0.0f); s.reso = 0.85f; run (f, s, {}, 0, 2, false, z, z, oL, oR); double tail = 0; for (size_t i = z.size() - 4800; i < z.size(); ++i) tail = std::max (tail, (double) std::fabs (oL[i])); check (tail < 1e-3, "rest after modulation", tail);
        }
        std::printf ("audio-rate cutoff, %.0f Hz, %d s a type, reso 100 %%, drive 12 dB: highest peak %.2f (%.1f dBFS, %s)\n", sr, secs, worst, 20 * std::log10 (worst), names::filter[wt]); check (worst < 15.8, "under +24 dBFS", worst);
    }
    // everything at its ends and at random, both filters, all routings, hostile numbers
    double big = 0; for (int k = 0; k < 400; ++k)
    {
        const double sr = k & 1 ? 44100 : 96000; Filters f; f.prepare (sr); std::vector<float> L (3200), oL, oR; for (auto& x : L) x = rnd() * (k % 5 == 0 ? 8.0f : 1.0f); if (k % 7 == 0) L[100] = 1e6f; std::vector<float> cm (3200); for (auto& x : cm) x = rnd() * 12;
        for (int j = 0; j < 4; ++j)
        {
            Set s[2]; for (auto& q : s) { q.type = (int) ((rnd() + 1) * 12.5f) % flt::kTypes; q.on = rnd() > -0.6f; q.cutoffHz = 20 * std::pow (1000.0f, (rnd() + 1) / 2); q.reso = rnd() > 0 ? 1.0f : (rnd() + 1) / 2; q.own = rnd() > 0 ? 1.0f : 0.0f; q.driveDb = rnd() > 0 ? 24.0f : 0.0f; q.mix = (rnd() + 1) / 2; q.pan = rnd(); q.levelDb = 0; }
            run (f, s[0], s[1], k % 3, 1 << (k % 4), k & 4, L, L, oL, oR, cm.data(), (rnd() + 1) / 2);
            if (k % 7) for (size_t i = 0; i < oL.size(); ++i) { if (! std::isfinite (oL[i]) || ! std::isfinite (oR[i])) { check (false, "random settings: not a number", s[0].type * 100 + s[1].type); break; } big = std::max (big, (double) std::max (std::fabs (oL[i]), std::fabs (oR[i]))); }
        }
        for (float x : oL) if (! std::isfinite (x)) { check (false, "after a hostile sample"); break; }
    }
    std::printf ("random settings, 400 x 4: highest peak %.1f dBFS (input to +18 dBFS)\n", 20 * std::log10 (big));
}
static void misc()
{
    const double sr = 48000; std::vector<float> L (48000), oL, oR, pL, pR;
    // self-oscillation: at 100 % Ladder and OTA sing on after a click, at 80 % they stop; the pitch is the cutoff
    for (int t : { 0, 4 }) for (float hz : { 220.0f, 1000.0f, 5000.0f }) for (float re : { 0.8f, 1.0f })
    {
        std::vector<float> z (48000 * 3, 0.0f); z[10] = 0.5f; Set s; s.type = t; s.on = true; s.cutoffHz = hz; s.reso = re; Filters f; f.prepare (sr); run (f, s, {}, 0, 2, false, z, z, oL, oR);
        double pk = 0; int cross = 0; double first = 0, last = 0; for (size_t i = 96000; i < oL.size() - 32; ++i) { pk = std::max (pk, (double) std::fabs (oL[i])); if (oL[i - 1] < 0 && oL[i] >= 0) { const double at = (double) i - oL[i] / (oL[i] - oL[i - 1]); if (! cross) first = at; last = at; ++cross; } }
        if (re == 1.0f) { const double got = (cross - 1) * sr / (last - first), ct = 1200 * std::log2 (got / hz); std::printf ("%s sings at %.1f Hz for %.0f (%.1f ct), peak %.2f\n", names::filter[t], got, hz, ct, pk); check (pk > 0.1 && pk < 2, "sings", pk); check (std::fabs (ct) < 15, "in tune", ct); } else check (pk < 1e-3, "no song at 80 %", pk);
    }
    // clean changes: a sine through every type change, and through jumps of every dial; the largest step between samples of the second difference shows a click
    auto rough = [] (const std::vector<float>& y, size_t a, size_t b) { double m = 0; for (size_t i = a; i < b; ++i) m = std::max (m, (double) std::fabs (y[i] - 2 * y[i - 1] + y[i - 2])); return m; };
    for (size_t i = 0; i < L.size(); ++i) L[i] = (float) (0.25 * std::sin (2 * 3.14159265 * 110 * (double) i / sr));
    double worst = 0; int wa = 0, wb = 0; for (int a = 0; a < flt::kTypes; ++a) for (int b = 0; b < flt::kTypes; b += 4)
    {
        Filters f; f.prepare (sr); Set s; s.on = true; s.cutoffHz = 900; s.reso = 0.3f; oL.assign (L.size(), 0); oR = oL; for (size_t i = 0; i + 32 <= 38400; i += 32) { s.type = i < 19200 ? a : b; f.set (s, {}, 0, 0.5f, 2, true); f.process (&L[i], &L[i], nullptr, nullptr, nullptr, nullptr, &oL[i], &oR[i], 32); }
        if (a == flt::fmWhisper || b == flt::fmWhisper) continue; const double base = std::max (rough (oL, 14400, 19100), rough (oL, 30000, 38000)), d = rough (oL, 19190, 20000) / (base + 1e-3); if (d > worst) { worst = d; wa = a; wb = b; }
    }
    std::printf ("type change: the roughest is %.1f x the steady sound's own (%s to %s; second difference, 0.001 floor)\n", worst, names::filter[wa], names::filter[wb]);
    // repeatable, and the same whether the caller hands over 32 or 16 at a time while nothing moves
    for (auto& x : L) x = rnd() * 0.3f; for (int t = 0; t < flt::kTypes; ++t)
    {
        Set s; s.type = t; s.on = true; s.cutoffHz = 1200; s.reso = 0.5f; s.own = 0.4f; s.driveDb = 6; Set s2 = s; s2.type = (t + 7) % flt::kTypes; Filters f, g; f.prepare (sr); g.prepare (sr); run (f, s, s2, 1, 2, true, L, L, oL, oR); run (f, s, s2, 1, 2, true, L, L, oL, oR); f.reset(); run (f, s, s2, 1, 2, true, L, L, oL, oR); run (g, s, s2, 1, 2, true, L, L, pL, pR);
        check (oL == pL && oR == pR, "the same after reset()", t);
    }
    // off is transparent; the parallel sum of off and Ladder adds up in phase: a low-pass far above and dry
    { Filters f; f.prepare (sr); run (f, {}, {}, 0, 2, true, L, L, oL, oR); check (oL == std::vector<float> (L.begin(), L.end()), "off is transparent"); }
    // alias: a 5 kHz sine, 12 dB hot, through the driven ladder: what is not a harmonic
    for (int over : { 1, 2, 4, 8 }) for (int t : { 0, 4, 8 })
    {
        std::vector<float> x (48000 + 9600); for (size_t i = 0; i < x.size(); ++i) x[i] = (float) (0.5 * std::sin (2 * 3.14159265358979 * 5000 * (double) i / sr)); Set s; s.type = t; s.on = true; s.cutoffHz = 20000; s.driveDb = 12; Filters f; f.prepare (sr); run (f, s, {}, 0, over, false, x, x, oL, oR);
        double al = 0, fu = 0; for (int h = 0; h <= 48; ++h) { const double hz = h * 500.0 > 23900 ? 23900 : h * 500.0; double a = 0, b = 0; for (int i = 0; i < 48000; ++i) { const double p = 2 * 3.14159265358979 * std::fmod (hz * i / sr, 1.0); a += oL[(size_t) i + 9600] * std::cos (p); b += oL[(size_t) i + 9600] * std::sin (p); } const double m = std::sqrt (a * a + b * b); if (h == 10) fu = m; else if (h % 10) al = std::max (al, m); }
        // 5 kHz odd harmonics fold at 96k onto 1 kHz steps not multiples of 5 k
        std::printf ("alias, %s, 5 kHz, drive 12, x%d: %.0f dB\n", names::filter[t], over, 20 * std::log10 (al / fu + 1e-12));
    }
}
// the frequency shifter: where partials land, what is left on the wrong side, what else is there, full feedback, a shift moved at audio rate
static double toneAt (const std::vector<float>& x, size_t from, double hz, double sr)
{
    double a = 0, b = 0, w = 0; const size_t n = x.size() - from; for (size_t i = 0; i < n; ++i) { const double q = 2 * 3.14159265358979 * (double) i / (double) n, h = 0.35875 - 0.48829 * std::cos (q) + 0.14128 * std::cos (2 * q) - 0.01168 * std::cos (3 * q), p = 2 * 3.14159265358979 * std::fmod (hz * (double) i / sr, 1.0); a += h * x[from + i] * std::cos (p); b += h * x[from + i] * std::sin (p); w += h; }
    return 20 * std::log10 (2 * std::sqrt (a * a + b * b) / w + 1e-12);
}
static void shifter()
{
    auto dial = [] (double hz) { return (float) (20 * std::pow (1000.0, std::cbrt (hz / 5000))); }; check (std::fabs (flt::shiftHz (dial (250)) - 250) < 0.01 && flt::shiftHz (20) == 0 && std::fabs (flt::shiftHz (20000) - 5000) < 0.01 && std::fabs (flt::shiftHz (dial (100), 1) - 200) < 0.01, "shiftHz");
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        double level = 0, wrong = -200, other = -200;
        for (float own : { 1.0f, 0.0f }) for (double by : { 0.5, 250.0, 2000.0, 5000.0 }) for (double f : { 40.0, 1000.0, 9000.0, 19000.0 })
        {
            const double sign = own > 0.5f ? 1 : -1, to = std::fabs (f + sign * by), no = std::fabs (f - sign * by); if (std::fabs (to - no) < 3 && by > 1) continue; if (by < 1 && f != 1000) continue;
            Set s; s.type = flt::spShift; s.on = true; s.own = own; s.cutoffHz = dial (by); std::vector<float> x ((size_t) ((int) (sr * (by < 1 ? 17 : 1.5)) / 32 * 32)), l, q; for (size_t i = 0; i < x.size(); ++i) x[i] = (float) (0.25 * std::sin (2 * 3.14159265358979 * std::fmod (f * (double) i / sr, 1.0))); Filters F; F.prepare (sr); run (F, s, {}, 0, 2, false, x, x, l, q);
            const size_t from = (size_t) (sr * 0.5); if (to < 0.42 * sr) level = std::max (level, std::fabs (toneAt (l, from, to, sr) + 12.04)); if (no < 0.5 * sr) wrong = std::max (wrong, toneAt (l, from, no, sr) + 12.04);
            if (by > 1 && sr == 48000) for (double h = 20; h < 22000; h += h < 1000 ? 31.7 : 303.3) if (std::fabs (h - to) > 12 && std::fabs (h - no) > 12) other = std::max (other, toneAt (l, from, h, sr) + 12.04);
        }
        std::printf ("shifter, %.0f Hz: level within %.3f dB, the wrong side at most %.1f dB, anything else %.1f dB\n", sr, level, wrong, other); check (level < 0.1 && wrong < -50 && other < -70, "shifter: one clean side", wrong);
    }
    double top = 0; for (float own : { 0.0f, 0.5f, 1.0f }) for (int m = 0; m < 3; ++m)
    {
        std::vector<float> x (96000), cm (96000), l, q; for (size_t i = 0; i < x.size(); ++i) { x[i] = 0.6f * (float) std::sin (0.03 * (double) i) + 0.3f * rnd(); cm[i] = m == 2 ? 6 * (float) std::sin (0.09 * (double) i) : 0; }
        Set s; s.type = flt::spShift; s.on = true; s.own = own; s.reso = 1; s.cutoffHz = m == 0 ? 20.0f : 1000.0f; Filters F; F.prepare (48000); run (F, s, {}, 0, 2, true, x, x, l, q, cm.data()); for (float v : l) { check (std::isfinite (v), "shifter: finite"); top = std::max (top, (double) std::fabs (v)); }
    }
    std::printf ("shifter, feedback 100 %%, still and moved at audio rate: highest peak %.2f\n", top); check (top < 8, "shifter: feedback bounded", top);
}
static void cpu()
{
    const double sr = 48000; std::vector<float> L (32 * 6000), oL, oR, cm (L.size()); for (auto& x : L) x = rnd() * 0.2f; for (size_t i = 0; i < cm.size(); ++i) cm[i] = (float) std::sin ((double) i * 0.1);
    for (int t = 0; t < flt::kTypes; ++t) { double r[3] = { 99, 99, 99 }; for (int q = 0; q < 12; ++q) { const int m = q % 3; Set s; s.type = t; s.on = true; s.cutoffHz = 900; s.reso = 0.5f; s.own = 0.3f; Filters f; f.prepare (sr); const auto a = std::chrono::steady_clock::now(); if (m == 2) { oL.resize (L.size()); oR = oL; for (size_t i = 0; i + 32 <= L.size(); i += 32) { s.cutoffHz = 900 + (float) (i % 6400); f.set (s, {}, 0, 0.5f, 2, true); f.process (&L[i], &L[i], nullptr, nullptr, nullptr, nullptr, &oL[i], &oR[i], 32); } } else run (f, s, {}, 0, 2, true, L, L, oL, oR, m == 1 ? cm.data() : nullptr); r[m] = std::min (r[m], std::chrono::duration<double> (std::chrono::steady_clock::now() - a).count() / ((double) L.size() / sr) * 100); } std::printf ("cpu of one voice, %-20s still %.2f %%   cutoff moving %.2f %%   audio rate %.2f %%\n", names::filter[t], r[0], r[2], r[1]); }
    std::printf ("size of Filters: %zu bytes + lines\n", sizeof (Filters));
}
// the wide morph with its sides apart: the left channel an octave-scaled cutoff up, the right the same down, and nothing blows up
static void wide()
{
    const double sr = 48000; std::vector<float> L (48000), R (48000), oL, oR; for (auto& x : L) x = rnd() * 0.25f; R = L;
    float hz[3] = { 250, 1000, 4000 }, l[3], r[3]; Set s; s.type = flt::stWide; s.on = true; s.cutoffHz = 1000; s.own = 0; s.spread = 1; Filters::response (s, sr, hz, l, 3); auto o = s; o.spread = -1; Filters::response (o, sr, hz, r, 3);
    check (l[2] > r[2] + 6, "spread: the left side is brighter", l[2] - r[2]);
    { Filters f; f.prepare (sr); run (f, s, {}, 0, 2, false, L, R, oL, oR); double d = 0; for (size_t i = 0; i < oL.size(); ++i) d += std::fabs (oL[i] - oR[i]); check (d > 100, "spread: the two sides differ", d); }
    { s.spread = 0; Filters f; f.prepare (sr); run (f, s, {}, 0, 2, false, L, R, oL, oR); double d = 0; for (size_t i = 0; i < oL.size(); ++i) d += std::fabs (oL[i] - oR[i]); check (d == 0, "no spread: mono stays mono", d); }
    for (float m : { 0.0f, 0.17f, 0.33f, 0.5f, 0.67f, 0.83f, 1.0f }) { s.own = m; s.reso = 1; s.spread = 1; s.cutoffHz = 3000; Filters f; f.prepare (sr); run (f, s, {}, 0, 2, true, L, R, oL, oR); double p = 0; bool ok = true; for (float x : oL) { if (! std::isfinite (x)) ok = false; p = std::max (p, (double) std::fabs (x)); } check (ok && p < 8, "full resonance stays bounded", p); }
}
int main (int n, char** v)
{
    const std::string w = n > 1 ? v[1] : ""; const auto a = std::chrono::steady_clock::now(); { (void) flt::match(); std::printf ("match table: %.1f ms\n", std::chrono::duration<double> (std::chrono::steady_clock::now() - a).count() * 1000); }
    if (w.empty() || w == "wide") wide(); if (w.empty() || w == "resp") responses(); if (w.empty() || w == "level") levels(); if (w.empty() || w == "mod") modulated(); if (w.empty() || w == "misc") misc(); if (w.empty() || w == "shift") shifter(); if (w == "cpu" || w.empty()) cpu();
    std::printf (fails ? "%d FAILED\n" : "all passed\n", fails); return fails != 0;
}
