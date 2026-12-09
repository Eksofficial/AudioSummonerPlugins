// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/batch2/Lich/Source -I plugins/batch2/Lich/tests plugins/batch2/Lich/tests/t_lch_beast.cpp
// Lich 3.2.0: the Beast (a synthetic "animal" recording under a synthetic voice), Mouth (the vowel moves the resonances),
// and the render (whole-take pitch analysis, four takes). Synthetic only: it cannot show that a real animal or voice sounds right.
#include <sstream>
#include <iostream>
#include <vector>
#include <array>
#include <complex>
#include <string>
#include <algorithm>
#include <chrono>
#include <functional>
#include <memory>
#include <atomic>
#include <cstring>
#define private public
#include "lch_audit.h"
#include "LichRender.h"
#undef private
using namespace lau;
static int fails = 0, checks = 0;
#define CHECK(c, ...) do { ++checks; if (! (c)) { ++fails; printf ("  FAIL: "); printf (__VA_ARGS__); printf ("\n"); } else { printf ("  ok   "); printf (__VA_ARGS__); printf ("\n"); } } while (0)

// a growling "animal": noise through two resonances, a 55 Hz pulse, a 23 Hz flutter, 3 s
static std::vector<float> animal (double secs = 3.0)
{
    const int n = (int) (secs * sr);
    std::vector<float> a ((size_t) n);
    sk::Biquad r1, r2; r1.bandpass (sr, 420.0, 4.0); r2.bandpass (sr, 1300.0, 5.0);
    sk::Rng g; g.seed (7);
    double ph = 0.0;
    for (int i = 0; i < n; ++i)
    {
        ph += 55.0 / sr; if (ph >= 1.0) ph -= 1.0;
        const double pulse = ph < 0.08 ? 1.0 : 0.0;
        const double fl = 0.6 + 0.4 * std::sin (2.0 * M_PI * 23.0 * i / sr);
        const double nz = g.bip();
        a[(size_t) i] = (float) (0.4 * (r1.process (nz + pulse * 3.0) + 0.7 * r2.process (nz)) * fl);
    }
    return a;
}
// the processor's packed memory with the animal in slot 1 (and optionally a take in slot 0)
static void pack (const std::vector<float>& take, const std::vector<float>& beast, std::vector<float>& audio, std::vector<float>& meta)
{
    audio.clear();
    audio.insert (audio.end(), take.begin(), take.end());
    audio.insert (audio.end(), beast.begin(), beast.end());
    meta = { (float) sr, 2.0f, (float) take.size(), 0.5f, 1.0f, (float) beast.size(), 0.5f, 1.0f };
}
static std::vector<float> vowel (double f0a, double f0b, double F1, double F2, double secs)
{
    const int n = (int) (secs * sr);
    std::vector<float> x ((size_t) n);
    struct Rs { double a1, a2, b, y1 = 0, y2 = 0; void set (double f, double bw) { const double r = std::exp (-M_PI * bw / sr); a1 = 2 * r * std::cos (2 * M_PI * f / sr); a2 = -r * r; b = 1 - r; } double p (double v) { const double y = b * v + a1 * y1 + a2 * y2; y2 = y1; y1 = y; return y; } } q1, q2, q3;
    q1.set (F1, 80); q2.set (F2, 100); q3.set (2700, 140);
    double ph = 0, gp = 0;
    for (int i = 0; i < n; ++i)
    {
        const double t = (double) i / n, f = f0a * std::pow (f0b / f0a, t);
        ph += f / sr; if (ph >= 1) ph -= 1;
        const double gl = ph < 0.4 ? 0.5 * (1 - std::cos (M_PI * ph / 0.4)) : (ph < 0.55 ? std::cos (M_PI * (ph - 0.4) / 0.3) : 0);
        const double dv = gl - gp; gp = gl;
        const double env = std::min (1.0, std::min (i / (0.03 * sr), (n - i) / (0.03 * sr)));
        x[(size_t) i] = (float) ((q1.p (dv) + 0.6 * q2.p (dv) + 0.3 * q3.p (dv)) * env * 6.0);
    }
    return x;
}

int main()
{
    const auto beastRec = animal();
    std::vector<float> ma, mm;
    pack ({}, beastRec, ma, mm);
    const Voice v = makeVoice (-300.0);

    // ---- 1: the Beast follows the voice's loudness, silent in the gaps ----
    {
        auto p = defaults(); p[lch::pBeast] = 70; p[lch::pBeastSound] = 0;
        lch::Dsp d; d.prepare (sr); d.regenerate (3); d.setOutput (sk::OutMode::stereo, 0); d.loadPacked (ma, mm); d.setParams (p.data());
        double o[8], sOn = 0, sOff = 0; int nOn = 0, nOff = 0; bool bad = false;
        std::vector<double> eB, eV; double eb = 0, ev = 0;
        const int lat = (int) (lch::Dsp::kLatMs * 0.001 * sr);
        const auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < N; ++i)
        {
            d.process (v.x[(size_t) i], v.x[(size_t) i], o);
            const double b = d.beastOut;
            if (! std::isfinite (b) || ! std::isfinite (o[0])) bad = true;
            const int j = i - lat;
            const bool act = j >= 0 && v.active[(size_t) j];
            const bool silent = j >= 0 && j < N && ! act && (j < (int) (0.45 * sr) || (j > (int) (2.25 * sr) && j < (int) (2.85 * sr)) || j > (int) (6.2 * sr));
            if (act) { sOn += b * b; ++nOn; }
            if (silent) { sOff += b * b; ++nOff; }
            eb += (std::abs (b) - eb) * 0.002; ev += (std::abs (j >= 0 ? v.x[(size_t) j] : 0.0f) - ev) * 0.002;
            if (i % 480 == 0) { eB.push_back (eb); eV.push_back (ev); }
        }
        const double cpu = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / kSecs * 100.0;
        const double on = 10 * std::log10 (sOn / std::max (1, nOn) + 1e-30), off = 10 * std::log10 (sOff / std::max (1, nOff) + 1e-30);
        double mb = 0, mv = 0; for (size_t k = 0; k < eB.size(); ++k) { mb += eB[k]; mv += eV[k]; } mb /= eB.size(); mv /= eV.size();
        double cbv = 0, cbb = 0, cvv = 0; for (size_t k = 0; k < eB.size(); ++k) { cbv += (eB[k] - mb) * (eV[k] - mv); cbb += (eB[k] - mb) * (eB[k] - mb); cvv += (eV[k] - mv) * (eV[k] - mv); }
        const double corr = cbv / std::sqrt (cbb * cvv + 1e-30);
        CHECK (! bad, "Beast 70: finite");
        CHECK (on > -40.0, "Beast plays under the voice (%.1f dB rms)", on);
        CHECK (off < on - 40.0, "Beast silent in the gaps (%.1f dB, %.1f dB under)", off, on - off);
        CHECK (corr > 0.7, "Beast loudness follows the voice (envelope correlation %.2f)", corr);
        CHECK (cpu < 25.0, "CPU with the Beast %.1f %% of one core", cpu);
    }
    // ---- 2: no recording, nothing; Beast 0 is the old sound ----
    {
        auto p = defaults(); p[lch::pBeast] = 70;
        lch::Dsp d; d.prepare (sr); d.regenerate (3); d.setOutput (sk::OutMode::stereo, 0); d.setParams (p.data());
        double o[8], mx = 0;
        for (int i = 0; i < N; ++i) { d.process (v.x[(size_t) i], v.x[(size_t) i], o); mx = std::max (mx, std::abs (d.beastOut)); }
        CHECK (mx == 0.0, "no recording loaded: the Beast is silent");
    }
    // ---- 3: it bends with the pitch ----
    for (double fol : { 0.0, 100.0 })
    {
        auto p = defaults(); p[lch::pBeast] = 70; p[lch::pBeastFollow] = (float) fol;
        lch::Dsp d; d.prepare (sr); d.regenerate (3); d.setOutput (sk::OutMode::stereo, 0); d.loadPacked (ma, mm); d.setParams (p.data());
        const auto x = vowel (100.0, 100.0, 700, 1200, 1.5), y = vowel (100.0, 190.0, 700, 1200, 1.0);
        double o[8], rA = 0, rB = 0;
        for (size_t i = 0; i < x.size(); ++i) { d.process (x[i], x[i], o); }
        rA = d.beastRatio;
        for (size_t i = 0; i < y.size(); ++i) { d.process (y[i], y[i], o); }
        rB = d.beastRatio;
        if (fol > 50) CHECK (rB / rA > 1.3, "Follow 100: a rising voice lifts the Beast (x %.2f)", rB / rA);
        else          CHECK (std::abs (rB / rA - 1.0) < 0.02, "Follow 0: the Beast keeps its pitch (x %.3f)", rB / rA);
    }
    // ---- 4: Shape gives it the voice's spectrum ----
    {
        double sim[2];
        int si = 0;
        for (double shp : { 0.0, 100.0 })
        {
            auto p = defaults(); p[lch::pBeast] = 70; p[lch::pBeastShape] = (float) shp;
            lch::Dsp d; d.prepare (sr); d.regenerate (3); d.setOutput (sk::OutMode::stereo, 0); d.loadPacked (ma, mm); d.setParams (p.data());
            lch::Beast meter; meter.prepare (sr);   // its voice-side bands measure the Beast's output
            const auto x = vowel (110.0, 110.0, 300, 2300, 2.0);   // an "ee": very unlike the animal (420 / 1300 Hz)
            double o[8]; std::array<double, 16> eb {}, ev {};
            for (size_t i = 0; i < x.size(); ++i)
            {
                d.process (x[i], x[i], o);
                meter.listen (d.beastOut);
                if (i > x.size() / 2) for (int k = 0; k < 16; ++k) { eb[(size_t) k] += meter.envV[(size_t) k].v; ev[(size_t) k] += d.beast.envV[(size_t) k].v; }
            }
            // cosine similarity of the log band levels
            double a = 0, b2 = 0, c = 0, mb = 0, mv = 0;
            for (int k = 0; k < 16; ++k) { mb += std::log (eb[(size_t) k] + 1e-9) / 16; mv += std::log (ev[(size_t) k] + 1e-9) / 16; }
            for (int k = 0; k < 16; ++k) { const double x1 = std::log (eb[(size_t) k] + 1e-9) - mb, x2 = std::log (ev[(size_t) k] + 1e-9) - mv; a += x1 * x2; b2 += x1 * x1; c += x2 * x2; }
            sim[si++] = a / std::sqrt (b2 * c + 1e-30);
        }
        CHECK (sim[1] > 0.95 && sim[1] > sim[0] + 0.08, "Shape 100 gives the Beast the vowel's spectrum (similarity %.2f against %.2f at 0)", sim[1], sim[0]);
    }
    // ---- 5: Mouth: the resonances move with the vowel ----
    {
        auto p = defaults(); p[lch::pMouth] = 100;
        lch::Dsp d; d.prepare (sr); d.regenerate (3); d.setOutput (sk::OutMode::stereo, 0); d.setParams (p.data());
        double o[8];
        const auto a = vowel (120, 120, 750, 1150, 1.0), i2 = vowel (120, 120, 290, 2300, 1.0);
        for (float s : a) d.process (s, s, o);
        const double a1 = d.mouthR1, a2 = d.mouthR2;
        for (float s : i2) d.process (s, s, o);
        const double i1 = d.mouthR1, i22 = d.mouthR2;
        CHECK (a1 > i1 * 1.4, "Mouth: \"ah\" opens the first resonance against \"ee\" (x %.2f against x %.2f)", a1, i1);
        CHECK (i22 > a2 * 1.3, "Mouth: \"ee\" lifts the second resonance against \"ah\" (x %.2f against x %.2f)", i22, a2);
        p[lch::pMouth] = 0; d.setParams (p.data());
        for (int k = 0; k < 2000; ++k) d.process (0.0, 0.0, o);
        CHECK (d.mouthR1 == 1.0 && d.mouthR2 == 1.0, "Mouth 0: the resonances stay where they were");
    }
    // ---- 6: the render's pitch analysis against the live tracker ----
    {
        int liveTog = 0, trackTog = 0, octErr = 0, frames = 0;
        for (double f0 : { 100.0, 180.0 })
        {
            const Voice w = makeVoice (-45.0, f0);
            const auto tr = lch::render::analyze (w.x.data(), N, sr);
            bool pv = false;
            for (size_t f = 0; f < tr.voiced.size(); ++f)
            {
                const bool vv = tr.voiced[f] != 0;
                if (vv != pv) ++trackTog;
                pv = vv;
                const size_t i = f * (size_t) tr.hop;
                if (vv && i < (size_t) N && w.active[i]) { ++frames; const double r = tr.f0[f] / f0; if (r > 1.6 || r < 0.62) ++octErr; }
            }
            lch::Dsp d; d.prepare (sr); auto p = defaults(); d.setParams (p.data()); d.setOutput (sk::OutMode::stereo, 0);
            double o[8]; bool lv = false;
            for (int i = 0; i < N; ++i) { d.process (w.x[(size_t) i], w.x[(size_t) i], o); if (i % 64 == 0) { if (d.voicedNow != lv) ++liveTog; lv = d.voicedNow; } }
        }
        CHECK (octErr == 0, "render analysis: no octave errors over %d voiced frames (room noise -45 dB)", frames);
        CHECK (trackTog <= 14 && trackTog < liveTog, "render analysis: %d voicing switches against %d live (10 are real)", trackTog, liveTog);
    }
    // ---- 7: four takes, aligned with the voice, different, and the same again ----
    {
        std::vector<float> take (v.x.begin(), v.x.begin() + (long) (6.0 * sr));
        std::vector<float> pa, pm; pack (take, beastRec, pa, pm);
        auto p = defaults(); p[lch::pBeast] = 40;
        std::vector<std::vector<float>> L, R, L2, R2; std::vector<std::string> lab, lab2;
        const auto t0 = std::chrono::steady_clock::now();
        const bool ok = lch::render::renderTakes (p, pa, pm, sr, 5u, L, R, lab);
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        CHECK (ok && L.size() == 4, "four takes rendered (%.1f s for four 6 s takes)", secs);
        bool fin = true; for (auto& t : L) for (float s : t) if (! std::isfinite (s)) fin = false;
        CHECK (fin, "takes finite");
        // where the voice starts (0.5 s in) the render starts
        int on = 0; while (on < (int) L[0].size() && std::abs (L[0][(size_t) on]) < 0.01f) ++on;
        CHECK (std::abs (on / sr - 0.5) < 0.03, "take 1 starts with the voice (%.3f s, the voice at 0.500 s)", on / sr);
        CHECK (L[0].size() >= take.size(), "the tail is kept (%.2f s for a %.2f s take)", L[0].size() / sr, take.size() / sr);
        double dif = 0, ref = 0; const size_t m = std::min (L[0].size(), L[1].size());
        for (size_t i = 0; i < m; ++i) { dif += (L[0][i] - L[1][i]) * (L[0][i] - L[1][i]); ref += L[0][i] * L[0][i]; }
        CHECK (dif > ref * 0.05, "take 2 differs from take 1 (%.0f %% of its level)", 100 * std::sqrt (dif / ref));
        float pk = 0; for (auto& t : L) for (float s : t) pk = std::max (pk, std::abs (s));
        CHECK (pk <= 0.981f, "takes under 0.98 peak (%.3f)", pk);
        lch::render::renderTakes (p, pa, pm, sr, 5u, L2, R2, lab2);
        CHECK (L2[2] == L[2], "the same seed renders the same takes");
    }
    printf ("%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
