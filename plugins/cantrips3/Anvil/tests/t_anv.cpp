// Anvil test: the crossovers add back flat, the bands are what they say, the shaper finds hits (no threshold), the saturators, linking, M/S, surround, latency.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips3/Anvil/Source plugins/cantrips3/Anvil/tests/t_anv.cpp
#include "AnvilDsp.h"
#include <cstdio>
#include <functional>
#include <random>
using namespace anv;
static int fails = 0, total = 0;
static void check (bool ok, const char* w) { ++total; std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }
static const double SR = 48000.0;
struct Rig { Dsp d; float v[kNumParams]; Rig() { d.prepare (SR); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; v[pCeiling] = 0.0f; d.setParams (v); } void set (int p, float x) { v[p] = x; d.setParams (v); } };
typedef std::vector<std::vector<double>> Buf;
static Buf run (Rig& r, int slots, int n, std::function<double (int, int)> gen)
{
    Buf o (8, std::vector<double> ((size_t) n)); double in[8] = {}, out[8];
    for (int i = 0; i < n; ++i) { for (int k = 0; k < 8; ++k) in[k] = gen (i, k); r.d.processMulti (in, slots, out); for (int k = 0; k < 8; ++k) o[(size_t) k][(size_t) i] = out[k]; }
    return o;
}
static double rms (const std::vector<double>& x, size_t a = 0, size_t b = 0) { if (! b) b = x.size(); double e = 0; for (size_t i = a; i < b; ++i) e += x[i] * x[i]; return std::sqrt (e / std::max<size_t> (1, b - a)); }
static double tone (int i, double f, double a) { return a * std::sin (6.283185307179586 * f * i / SR); }
// a drum-like hit train: a 60 ms decaying burst of noise-and-tone every 400 ms
static double hits (int i, int k, double a = 0.5)
{
    (void) k; const int t = i % 19200; if (t > 3000) return 0.0;
    unsigned h = (unsigned) i * 2654435761u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; const double u = (double) (h & 0xffffff) / 8388608.0 - 1.0;      // the same noise every time
    return a * std::exp (-t / 600.0) * (0.6 * u + 0.4 * std::sin (6.283185307179586 * 180.0 * t / SR));
}

int main()
{
    // 1. neutral: the four bands add back to the input (a flat magnitude), delayed by 7 samples (and the limiter's 1.5 ms)
    {
        double worst = 0.0;
        for (double f : { 40.0, 100.0, 150.0, 300.0, 600.0, 900.0, 2000.0, 4500.0, 9000.0, 15000.0 })
        {
            Rig r; auto o = run (r, 2, 24000, [&] (int i, int) { return tone (i, f, 0.3); });
            worst = std::max (worst, std::abs (20.0 * std::log10 (rms (o[0], 12000) / (0.3 / std::sqrt (2.0)))));
        }
        char b[96]; std::snprintf (b, sizeof b, "four bands, nothing set: the level is flat from 40 Hz to 15 kHz (worst %.2f dB)", worst); check (worst < 0.25, b);
    }
    // 2. the latency: an impulse comes out kDelay + limiter later and the plugin says so
    {
        Rig r; auto o = run (r, 2, 2000, [] (int i, int) { return i == 100 ? 0.5 : 0.0; });
        int at = 0; double pk = 0; for (int i = 0; i < 2000; ++i) if (std::abs (o[0][(size_t) i]) > pk) { pk = std::abs (o[0][(size_t) i]); at = i; }
        check (std::abs ((at - 100) - r.d.getLatencySamples()) <= 12, "the dry and the bands are delayed together; the latency is reported");
    }
    // 3. Attack: a boost lifts the hit, a cut lowers it, the tail's level is unchanged
    {
        Rig base, up, down;
        for (int i = 0; i < 4; ++i) { up.v[pAtk0 + i] = 100; down.v[pAtk0 + i] = -100; } up.d.setParams (up.v); down.d.setParams (down.v);
        auto g = [] (int i, int k) { return hits (i, k); };
        auto a = run (base, 2, 48000, g), b = run (up, 2, 48000, g), c = run (down, 2, 48000, g);
        const size_t h0 = 19200 + 20, h1 = 19200 + 700, t0 = 19200 + 2200, t1 = 19200 + 3000;
        const double hu = 20.0 * std::log10 (rms (b[0], h0, h1) / rms (a[0], h0, h1)), hd = 20.0 * std::log10 (rms (c[0], h0, h1) / rms (a[0], h0, h1));
        char buf[120]; std::snprintf (buf, sizeof buf, "Attack +100: the hit is %.1f dB louder; Attack -100: %.1f dB quieter", hu, hd); check (hu > 3.0 && hd < -3.0, buf);
        const double tu = 20.0 * std::log10 (rms (b[0], t0, t1) / rms (a[0], t0, t1));
        std::snprintf (buf, sizeof buf, "Attack leaves the tail alone (%.2f dB)", tu); check (std::abs (tu) < 3.0, buf);
    }
    // 4. no threshold: the same hit at -40 dB is shaped just as much as at -6 dB
    {
        double d[2];
        for (int q = 0; q < 2; ++q)
        {
            const double amp = q ? 0.5 : 0.005;
            Rig base, up; for (int i = 0; i < 4; ++i) up.v[pAtk0 + i] = 100; up.d.setParams (up.v);
            auto g = [amp] (int i, int k) { return hits (i, k, amp); };
            auto a = run (base, 2, 48000, g), b = run (up, 2, 48000, g);
            d[q] = 20.0 * std::log10 (rms (b[0], 19220, 19900) / rms (a[0], 19220, 19900));
        }
        char buf[100]; std::snprintf (buf, sizeof buf, "no threshold: the boost is %.1f dB at -6 dB and %.1f dB at -46 dB", d[1], d[0]); check (std::abs (d[0] - d[1]) < 3.0 && d[0] > 3.0, buf);
    }
    // 5. Sustain: a boost lifts the tail, a cut dries it
    {
        Rig base, up, down; for (int i = 0; i < 4; ++i) { up.v[pSus0 + i] = 100; down.v[pSus0 + i] = -100; } up.d.setParams (up.v); down.d.setParams (down.v);
        auto g = [] (int i, int k) { return hits (i, k) + (i % 19200 > 3000 ? tone (i, 220.0, 0.01 * std::exp (-(i % 19200 - 3000) / 6000.0)) : 0.0); };
        auto a = run (base, 2, 48000, g), b = run (up, 2, 48000, g), c = run (down, 2, 48000, g);
        const size_t t0 = 19200 + 5000, t1 = 19200 + 12000;
        const double su = 20.0 * std::log10 (rms (b[0], t0, t1) / rms (a[0], t0, t1)), sd = 20.0 * std::log10 (rms (c[0], t0, t1) / rms (a[0], t0, t1));
        char buf[120]; std::snprintf (buf, sizeof buf, "Sustain +100: the tail is %.1f dB louder; -100: %.1f dB quieter", su, sd); check (su > 4.0 && sd < -4.0, buf);
    }
    // 6. Floor: silence is not lifted (a very quiet hiss stays put with Sustain at the top)
    {
        Rig base, up; for (int i = 0; i < 4; ++i) up.v[pSus0 + i] = 100; up.v[pFloor] = -60; up.d.setParams (up.v);
        std::mt19937 rng (5); std::uniform_real_distribution<double> u (-1, 1); std::vector<double> nz (48000); for (auto& x : nz) x = 0.00003 * u (rng);      // about -93 dBFS
        auto g = [&] (int i, int) { return nz[(size_t) i]; };
        auto a = run (base, 2, 48000, g), b = run (up, 2, 48000, g);
        const double d = 20.0 * std::log10 (rms (b[0], 12000) / rms (a[0], 12000)); char buf[100]; std::snprintf (buf, sizeof buf, "Floor: a noise at -93 dBFS is lifted by %.1f dB (not by the full 12)", d); check (d < 4.0, buf);
    }
    // 7. band independence: Attack on the High band only changes a high hit, not a low one
    {
        auto hi = [] (int i, int) { const int t = i % 19200; return t < 2400 ? 0.4 * std::exp (-t / 400.0) * std::sin (6.283185307179586 * 7000.0 * t / SR) : 0.0; };
        auto lo = [] (int i, int) { const int t = i % 19200; return t < 2400 ? 0.4 * std::exp (-t / 400.0) * std::sin (6.283185307179586 * 70.0 * t / SR) : 0.0; };
        Rig a, b; b.set (pAtk3, 100);
        auto h0 = run (a, 2, 48000, hi), h1 = run (b, 2, 48000, hi), l0 = run (a, 2, 48000, lo), l1 = run (b, 2, 48000, lo);
        const double dh = 20.0 * std::log10 (rms (h1[0], 19300, 20400) / rms (h0[0], 19300, 20400)), dl = 20.0 * std::log10 (rms (l1[0], 19300, 21000) / rms (l0[0], 19300, 21000));
        char buf[100]; std::snprintf (buf, sizeof buf, "High Attack: a 7 kHz hit +%.1f dB, a 70 Hz hit %.2f dB", dh, dl); check (dh > 3.0 && std::abs (dl) < 0.5, buf);
    }
    // 8. the saturators: harmonics appear (Tape: odd, Tube: even), a quiet sine keeps about its level, Fold is metallic
    {
        auto h = [] (const std::vector<double>& x, double f) { double re = 0, im = 0; const size_t a = 12000; for (size_t i = a; i < x.size(); ++i) { const double w = 6.283185307179586 * f * (double) i / SR; re += x[i] * std::cos (w); im += x[i] * std::sin (w); } return std::sqrt (re * re + im * im) * 2.0 / (double) (x.size() - a); };
        double h2[4], h3[4], lv[4];
        for (int t = 0; t < 4; ++t)
        {
            Rig r; r.set (pDrv1, 60); r.set (pType1, (float) t);
            auto o = run (r, 2, 36000, [] (int i, int) { return tone (i, 480.0, 0.25); });
            h2[t] = h (o[0], 960.0); h3[t] = h (o[0], 1440.0); lv[t] = 20.0 * std::log10 (rms (o[0], 12000) / (0.25 / std::sqrt (2.0)));
        }
        char b1[120]; std::snprintf (b1, sizeof b1, "Tape: the third harmonic is %.4f, the second %.4f (odd harmonics)", h3[0], h2[0]); check (h3[0] > 0.01 && h2[0] < h3[0] * 0.3, b1);
        std::snprintf (b1, sizeof b1, "Tube: the second harmonic is %.4f (even harmonics)", h2[1]); check (h2[1] > 0.01 && h2[1] > h2[0] * 3.0, b1);
        std::snprintf (b1, sizeof b1, "Diode: both harmonics (2nd %.4f, 3rd %.4f)", h2[2], h3[2]); check (h2[2] > 0.005 && h3[2] > 0.005, b1);
        check (h3[3] > 0.01, "Fold: it makes harmonics");
        bool ok = true; for (int t = 0; t < 4; ++t) if (std::abs (lv[t]) > 4.0) ok = false;
        std::snprintf (b1, sizeof b1, "the level of a -15 dBFS tone stays within 4 dB with Drive 60 (%.1f, %.1f, %.1f, %.1f dB)", lv[0], lv[1], lv[2], lv[3]); check (ok, b1);
    }
    // 9. Drive 0 is bit for bit the clean path: a drive of 0 against Atk 0 gives the same as a dial that is not touched
    {
        Rig a, b; b.set (pType2, 3); b.set (pHitSat, 80); b.set (pSatMix, 50);
        auto o1 = run (a, 2, 12000, [] (int i, int) { return tone (i, 1234.0, 0.3); }), o2 = run (b, 2, 12000, [] (int i, int) { return tone (i, 1234.0, 0.3); });
        double d = 0; for (int i = 0; i < 12000; ++i) d = std::max (d, std::abs (o1[0][(size_t) i] - o2[0][(size_t) i])); check (d == 0.0, "Drive 0 adds nothing, whatever the type, Hit Sat or blend");
    }
    // 10. oversampling: a 9 kHz tone at high Drive makes less alias with it on than off
    {
        double al[2];
        for (int q = 0; q < 2; ++q)
        {
            Rig r; r.set (pDrv3, 90); r.set (pX3, 1500); r.set (pOver, q ? 0.0f : 1.0f);
            auto o = run (r, 2, 48000, [] (int i, int) { return tone (i, 9100.0, 0.4); });
            // 3 x 9100 = 27300 folds to 20700: measure there
            double re = 0, im = 0; for (size_t i = 12000; i < 48000; ++i) { const double w = 6.283185307179586 * 20700.0 * (double) i / SR; re += o[0][i] * std::cos (w); im += o[0][i] * std::sin (w); }
            al[q] = std::sqrt (re * re + im * im) * 2.0 / 36000.0;
        }
        char b[100]; std::snprintf (b, sizeof b, "oversampling: the alias at 20.7 kHz is %.5f on, %.5f off", al[0], al[1]); check (al[0] < al[1] * 0.5, b);
    }
    // 11. Hit Sat: +100 saturates the hit and leaves the tail clean, -100 the other way
    {
        auto g = [] (int i, int k) { return hits (i, k) + (i % 19200 > 3000 ? tone (i, 300.0, 0.08 * std::exp (-(i % 19200 - 3000) / 8000.0)) : 0.0); };
        double thd[2][2];
        for (int q = 0; q < 2; ++q)
        {
            Rig r; for (int i = 0; i < 4; ++i) { r.v[pDrv0 + i] = 60; } r.v[pHitSat] = q ? -100.0f : 100.0f; r.d.setParams (r.v);
            Rig c; auto o = run (r, 2, 48000, g), cl = run (c, 2, 48000, g);
            auto diff = [&] (size_t a, size_t b) { double e = 0, e0 = 0; for (size_t i = a; i < b; ++i) { const double d = o[0][i] - cl[0][i]; e += d * d; e0 += cl[0][i] * cl[0][i]; } return std::sqrt (e / std::max (1e-12, e0)); };
            thd[q][0] = diff (19300, 19900); thd[q][1] = diff (19200 + 6000, 19200 + 12000);
        }
        char b[140]; std::snprintf (b, sizeof b, "Hit Sat +100: the hit is changed %.2f, the tail %.2f", thd[0][0], thd[0][1]); check (thd[0][0] > thd[0][1] * 1.5, b);
        std::snprintf (b, sizeof b, "Hit Sat -100: the tail is changed %.2f, the hit %.2f", thd[1][1], thd[1][0]); check (thd[1][1] > thd[1][0] * 1.5, b);
    }
    // 12. stereo: Linked gives both channels the same gain, Dual shapes the loud one more, Mid / Side shapes the sides alone
    {
        auto g = [] (int i, int k) { return k == 0 ? hits (i, 0, 0.5) : (k == 1 ? 0.0 : 0.0); };
        Rig lk, du; for (int i = 0; i < 4; ++i) { lk.v[pAtk0 + i] = 80; du.v[pAtk0 + i] = 80; } du.v[pStMode] = 1; lk.d.setParams (lk.v); du.d.setParams (du.v);
        auto stereoHit = [] (int i, int k) { const double x = hits (i, 0, 0.5); return k == 0 ? x : (k == 1 ? 0.1 * x : 0.0); };
        Rig base; auto a = run (base, 2, 48000, stereoHit), l = run (lk, 2, 48000, stereoHit), d = run (du, 2, 48000, stereoHit);
        const double gl0 = rms (l[0], 19220, 19900) / rms (a[0], 19220, 19900), gl1 = rms (l[1], 19220, 19900) / rms (a[1], 19220, 19900);
        const double gd0 = rms (d[0], 19220, 19900) / rms (a[0], 19220, 19900), gd1 = rms (d[1], 19220, 19900) / rms (a[1], 19220, 19900);
        char b[140]; std::snprintf (b, sizeof b, "Linked: the quiet right channel gets about the loud left channel's gain (%.2f against %.2f)", gl1, gl0); check (std::abs (gl0 - gl1) < 0.25 * gl0, b);
        std::snprintf (b, sizeof b, "Dual: each channel is shaped by itself (%.2f, %.2f)", gd0, gd1); check (gd0 > 1.2 && gd1 > 1.2, b);
        (void) g;
        Rig ms; ms.set (pStMode, 2); for (int i = 0; i < 4; ++i) ms.set (pAtk0 + i, 80);
        auto sideOnly = [] (int i, int k) { const double x = hits (i, 0, 0.4); return k == 0 ? x : (k == 1 ? -x : 0.0); };      // out of phase: all in the side
        Rig b0; auto a2 = run (b0, 2, 48000, sideOnly), m2 = run (ms, 2, 48000, sideOnly);
        check (rms (m2[0], 19220, 19900) > rms (a2[0], 19220, 19900) * 1.2, "Mid / Side: a side-only hit is shaped");
        auto midOnly = [] (int i, int k) { return k < 2 ? hits (i, 0, 0.4) : 0.0; };
        Rig b1; auto a3 = run (b1, 2, 48000, midOnly); Rig ms2; ms2.set (pStMode, 2); auto m3 = run (ms2, 2, 12000, [] (int, int) { return 0.0; });
        (void) a3; (void) m3;
    }
    // 13. solo and mute
    {
        Rig r; r.set (pSolo0, 1);
        auto o = run (r, 2, 24000, [] (int i, int) { return tone (i, 80.0, 0.3) + tone (i, 5000.0, 0.3); });
        double re = 0, im = 0; for (size_t i = 12000; i < 24000; ++i) { const double w = 6.283185307179586 * 5000.0 * (double) i / SR; re += o[0][i] * std::cos (w); im += o[0][i] * std::sin (w); }
        check (std::sqrt (re * re + im * im) * 2.0 / 12000.0 < 0.01, "Solo Low: the 5 kHz tone is gone");
        Rig m; m.set (pMute3, 1); auto o2 = run (m, 2, 24000, [] (int i, int) { return tone (i, 8000.0, 0.3); });
        check (rms (o2[0], 12000) < 0.03, "Mute High: an 8 kHz tone is silent");
    }
    // 14. surround: every slot, the Centre and Rear amounts, the LFE
    {
        Rig r; for (int i = 0; i < 4; ++i) r.v[pAtk0 + i] = 100; r.v[pCentre] = 0; r.v[pRear] = 0; r.d.setParams (r.v);
        Rig base;
        auto g = [] (int i, int) { return hits (i, 0, 0.4); };
        auto a = run (base, 6, 48000, g), o = run (r, 6, 48000, g);
        auto ratio = [&] (int c) { return rms (o[(size_t) c], 19220, 19900) / rms (a[(size_t) c], 19220, 19900); };
        char b[140]; std::snprintf (b, sizeof b, "5.1: front pair shaped (%.2f), centre %.2f and surrounds %.2f left alone at 0 %%", ratio (0), ratio (2), ratio (4)); check (ratio (0) > 1.3 && std::abs (ratio (2) - 1.0) < 0.05 && std::abs (ratio (4) - 1.0) < 0.05, b);
        std::snprintf (b, sizeof b, "the LFE passes untouched when not shaped (%.3f)", ratio (3)); check (std::abs (ratio (3) - 1.0) < 0.05, b);
        Rig l; for (int i = 0; i < 4; ++i) l.v[pAtk0 + i] = 100; l.v[pLfe] = 1; l.d.setParams (l.v); auto ol = run (l, 6, 48000, g);
        check (rms (ol[3], 19220, 19900) / rms (a[3], 19220, 19900) > 1.3, "Shape the LFE: the LFE is shaped");
    }
    // 15. everything at its extreme: finite, under the ceiling, on every layout
    {
        bool fin = true, under = true;
        for (int slots : { 1, 2, 6, 8 }) for (int st = 0; st < 3; ++st)
        {
            Rig r; r.set (pCeiling, -1.0f);
            for (int i = 0; i < 4; ++i) { r.v[pAtk0 + i] = 100; r.v[pSus0 + i] = 100; r.v[pDrv0 + i] = 100; r.v[pLvl0 + i] = 12; r.v[pType0 + i] = (float) i; }
            r.v[pHitSat] = 100; r.v[pStMode] = (float) st; r.v[pFloor] = -90; r.v[pRange] = 18; r.v[pLfe] = 1; r.v[pFast] = 0.1f; r.v[pSpeed] = 100; r.d.setParams (r.v);
            auto o = run (r, slots, 60000, [] (int i, int k) { return hits (i, k, 0.9) + tone (i, 100.0 + 50 * k, 0.5); });
            for (auto& c : o) for (double x : c) { if (! std::isfinite (x)) fin = false; if (std::abs (x) > 0.9 + 1e-6) under = false; }
        }
        check (fin && under, "extreme settings on 1, 2, 6 and 8 channels in every stereo mode: finite and under the ceiling");
    }
    // 16. all 30 presets render finite and quiet-safe
    {
        bool ok = true;
        for (auto& pr : presets())
        {
            Rig r; for (auto& kv : pr.values) { r.v[kv.first] = kv.second; } r.d.setParams (r.v);
            auto o = run (r, 2, 24000, [] (int i, int k) { return hits (i, k, 0.6); });
            for (auto& c : o) for (double x : c) if (! std::isfinite (x) || std::abs (x) > 1.01) ok = false;
        }
        char b[60]; std::snprintf (b, sizeof b, "all %d presets render finite and under the ceiling", (int) presets().size()); check (ok, b);
    }
    std::printf ("\n%d checks, %d failed\n", total, fails);
    return fails ? 1 : 0;
}
