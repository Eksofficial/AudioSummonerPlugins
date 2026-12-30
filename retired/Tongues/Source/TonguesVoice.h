#pragma once

// Tongues voice engine (plain C++17, no JUCE): your speech re-spoken in an
// invented language.
//
// It uses ONO's source-filter resynthesis (OnoVoice.h): the speech is analysed
// (pitch track, voicing, loudness) and a new voice is rendered from that
// performance. Tongues keeps your timing, your melody (Lilt scales it), your
// loudness and your voiced / unvoiced pattern, and replaces what the mouth is
// doing:
//   * syllables: the loudness peaks of your speech are the syllable nuclei;
//     each gets a vowel from the language's inventory (never the same one twice
//     in a row), and the formants glide between neighbouring vowels, so it
//     flows like speech (Mumble slurs them toward a schwa and slows the glide);
//   * consonants: every unvoiced stretch gets a fricative or burst from the
//     language (a spectral hump at its own frequency), so the noise in your
//     speech becomes the language's consonants;
//   * the speaker: Size (a longer throat and a lower voice), Pitch, Rasp,
//     Chirp (every syllable a short blip on its own note), and the language's own voice (register, grit, nasality, body).
// Variety decides how many of the vowels and consonants differ between takes.

#include "../../../plugins/cantrips2/Ono/Source/OnoVoice.h"
#include "TonguesParams.h"
#include <algorithm>
#include <memory>
#include <vector>

namespace tng
{
    using ono::Analysis;
    using ono::Engine;
    using ono::Frame;
    using ono::Perf;
    using ono::Rng;
    using ono::VoiceCfg;
    using ono::clampd;

    struct Params
    {
        int language = 0, takes = 6;
        double size = 50, pitch = 0, lilt = 50, mumble = 30, rasp = 50, chirp = 0, variety = 70;
    };

    struct Take
    {
        std::vector<float> audio;
        double seconds = 0.0, f0 = 0.0;
        int syllables = 0;
    };

    // vowels: a e i o u eps open-o schwa ih uh y ae
    inline const double kFormants[12][4] =
    {
        { 730, 1090, 2440, 3400 }, { 530, 1840, 2480, 3500 }, { 270, 2290, 3010, 3600 }, { 570, 840, 2410, 3400 },
        { 300, 870, 2240, 3300 },  { 610, 1900, 2540, 3500 }, { 590, 880, 2540, 3400 },  { 500, 1500, 2500, 3500 },
        { 390, 1990, 2550, 3500 }, { 640, 1190, 2390, 3400 }, { 270, 1800, 2100, 3200 }, { 660, 1720, 2410, 3400 },
    };

    struct Cons { double fc, bw, gain; };

    struct Lang
    {
        int nv;
        int vowels[8];
        int nc;
        Cons cons[5];
        double f0Mul, tract, tilt, nasal, rasp, sub, fry, jitter, growl, growlDepth, sat, bodyHz, bodyDb;
        double pace, glide, effort, breathK, voiceK, drift;
    };

    inline const Lang kLang[kLanguages] =
    {
        // Elvish: soft, open, flowing
        { 7, { 0, 1, 2, 3, 4, 5, 8 }, 5, { { 6200, 2400, 24 }, { 4300, 2600, 20 }, { 7600, 4200, 18 }, { 3600, 1300, 22 }, { 2200, 2400, 14 } },
          1.12, 1.04, 2.0, 0.0, 0.18, 0.0, 0.05, 0.008, 0, 0, 0.05, 0, 0, 1.08, 0.075, -0.05, 1.0, 1.0, 0.04 },
        // Dwarvish: low, round, guttural
        { 6, { 3, 4, 6, 9, 0, 7 }, 4, { { 1800, 700, 24 }, { 1500, 1500, 16 }, { 2600, 1200, 20 }, { 3000, 1000, 18 }, { 900, 900, 14 } },
          0.78, 0.86, -1.0, 0.0, 0.55, 0.15, 0.25, 0.014, 0, 0, 0.25, 140, 4, 0.95, 0.045, 0.05, 1.0, 1.0, 0.035 },
        // Orcish: harsh, flat, barked
        { 5, { 0, 6, 9, 3, 7 }, 5, { { 1200, 1100, 22 }, { 2500, 1600, 22 }, { 800, 600, 20 }, { 3300, 1800, 18 }, { 1800, 900, 22 } },
          0.66, 0.78, 0.5, 0.0, 0.8, 0.35, 0.2, 0.016, 28, 0.2, 0.45, 100, 5, 0.88, 0.032, 0.18, 1.0, 1.0, 0.035 },
        // Goblin: high, nasal, quick
        { 6, { 2, 8, 1, 5, 11, 7 }, 4, { { 7000, 2000, 24 }, { 5500, 1800, 22 }, { 4200, 1200, 22 }, { 6200, 3000, 18 }, { 3000, 1500, 14 } },
          1.55, 1.22, 2.0, 0.6, 0.35, 0.0, 0.1, 0.020, 0, 0, 0.2, 0, 0, 0.9, 0.035, 0.05, 1.0, 1.0, 0.05 },
        // Draconic: slow, vast, hissing
        { 7, { 4, 3, 10, 6, 7, 9, 0 }, 4, { { 3000, 2500, 20 }, { 1700, 600, 24 }, { 4800, 2500, 20 }, { 2300, 1500, 18 }, { 1000, 700, 16 } },
          0.60, 0.70, 1.0, 0.0, 0.6, 0.45, 0.15, 0.012, 22, 0.25, 0.35, 70, 7, 1.15, 0.10, 0.1, 1.0, 1.0, 0.03 },
        // Spirit: whispered, hollow, half-heard
        { 5, { 4, 3, 2, 7, 10 }, 3, { { 1900, 3200, 16 }, { 3200, 3000, 14 }, { 1200, 2000, 14 }, { 0, 0, 0 }, { 0, 0, 0 } },
          1.00, 1.10, 3.0, 0.0, 0.10, 0.0, 0.1, 0.030, 0, 0, 0.0, 0, 0, 1.25, 0.12, -0.1, 2.4, 0.6, 0.09 },
        // Critter: tiny, bright, bubbly; meant for Chirp (blips)
        { 6, { 0, 1, 2, 3, 4, 8 }, 2, { { 4600, 2800, 12 }, { 6200, 3000, 10 }, { 0, 0, 0 }, { 0, 0, 0 }, { 0, 0, 0 } },
          1.9, 1.28, 3.0, 0.15, 0.04, 0.0, 0.0, 0.004, 0, 0, 0.0, 0, 0, 0.85, 0.03, 0.12, 1.0, 1.0, 0.012 },
    };

    //==========================================================================
    // The performance: your timing, melody and loudness, with new vowels and consonants.
    struct TonguePerf : Perf
    {
        const Engine& E;
        const Analysis& A;
        const Lang& L;
        double D = 1.0, fps = 200.0, ampPeak = 1.0, liltK = 1.0, breathAmt = 0.4;
        bool fallbackPitch = false;
        std::vector<int> nuclei, consAt;                  // frame indices; consonant index per frame (-1 none)
        std::vector<std::array<float, 4>> formant;        // per analysis frame
        mutable std::vector<double> lnV, lnF;
        std::vector<float> wander;
        // Chirp: each syllable a blip
        double chirpK = 0.0;
        std::vector<int> sylOf, sylStart, sylEnd;
        std::vector<float> sylPeak, sylSt;

        double duration() const override { return D; }
        int syllables() const { return (int) nuclei.size(); }

        double srcPos (double t) const { return clampd (t / D * A.dur / A.hop, 0.0, (double) A.nf - 1.0001); }

        void frame (double t, Frame& f) const override
        {
            const double pos = srcPos (t);
            const int k = (int) pos, k2 = std::min (A.nf - 1, k + 1);
            const double a = pos - k;
            auto lerp = [&] (const std::vector<float>& v) { return v[(size_t) k] * (1.0 - a) + v[(size_t) k2] * a; };
            const double amp = lerp (A.amp) / ampPeak;
            f.amp = std::pow (std::max (0.0, amp), 0.85);
            if (fallbackPitch)
            {
                f.f0 = 150.0 * std::pow (2.0, wander[(size_t) std::min ((int) wander.size() - 1, (int) (t * fps))] / 12.0);
                f.voice = f.amp > 0.04 ? 0.85 : 0.0;
            }
            else
            {
                const double med = std::max (60.0, A.f0med);
                f.f0 = med * std::pow(std::max (0.2, lerp (A.f0fill) / med), liltK);
                f.voice = clampd (lerp (A.voice) * 1.05 * L.voiceK, 0.0, 1.0);
            }
            if (chirpK > 0.001)
            {
                const double c = chirpK;
                const int si = sylOf[(size_t) std::min (A.nf - 1, (int) std::round (pos))];
                const double sc = D / std::max (0.05, A.dur);                     // source seconds -> output seconds
                const double tt = std::max (0.0, (pos - sylStart[(size_t) si]) * A.hop * sc);
                const double len = std::max (0.03, (double) (sylEnd[(size_t) si] - sylStart[(size_t) si]) * A.hop * sc);
                const double u = clampd (tt / len, 0.0, 1.0);
                // a quick rise, a gentle fall, and a gap before the next one
                const double blipLen = std::min (len * 0.86, 0.17);   // a short blip, then silence until the next syllable
                const double env = (1.0 - std::exp (-tt / 0.006)) * (0.3 + 0.7 * std::exp (-tt / 0.06)) * ono::smooth ((blipLen - tt) / 0.035);
                const double lvl = std::sqrt (std::max (0.0, (double) sylPeak[(size_t) si]));
                f.amp = f.amp * (1.0 - c) + lvl * env * c;
                const double base = fallbackPitch ? 150.0 : std::max (60.0, A.f0med);
                const double fb = base * std::pow (2.0, ((double) sylSt[(size_t) si] + 1.6 * (1.0 - std::exp (-tt / 0.03)) - 1.2 * u) / 12.0);
                f.f0 = std::exp (std::log (f.f0) * (1.0 - c) + std::log (fb) * c);
                f.voice = clampd (f.voice * (1.0 - 0.9 * c) + 0.9 * c, 0.0, 1.0);
            }
            f.eff = clampd (0.2 + 0.55 * f.amp + L.effort, 0.0, 1.0);
            f.breath = clampd (breathAmt * (0.5 + 0.6 * (1.0 - f.eff)), 0.0, 1.0);
            const double fi = std::min (0.004, 0.1 * D), fo = std::min (0.03, 0.2 * D);
            if (t < fi) f.amp *= t / fi;
            if (t > D - fo) f.amp *= std::max (0.0, (D - t) / fo);
        }

        void env (double t, double* ln) const override
        {
            const int i = (int) std::round (srcPos (t));
            const auto& F = formant[(size_t) i];
            const double Fd[4] = { F[0], F[1], F[2], F[3] };
            ono::humanEnv (E, Fd, lnV.data());
            const double v = A.voice[(size_t) i] * L.voiceK;
            const double w = ono::smooth ((v - 0.25) / 0.45);
            const int c = consAt[(size_t) i];
            if (c < 0 || w >= 0.999)
            {
                for (int k = 0; k < E.nb; ++k) ln[k] = lnV[(size_t) k];
                return;
            }
            const Cons& cs = L.cons[c];
            for (int k = 0; k < E.nb; ++k)
            {
                const double f = k * E.sr / E.N, x = (f - cs.fc) / cs.bw;
                double db = cs.gain / (1.0 + x * x) - 6.0 * std::log2 (std::max (f, 300.0) / 300.0) * 0.4;
                if (f < 500.0) db -= 12.0;
                lnF[(size_t) k] = db * 0.11512925;
            }
            // the vowel envelope sits under the consonant so the two blend instead of switching
            for (int k = 0; k < E.nb; ++k) ln[k] = w * lnV[(size_t) k] + (1.0 - w) * lnF[(size_t) k];
        }

        // 'shared' decides what is the same in every take; 'mine' what differs; variety picks between them per choice
        TonguePerf (const Engine& e, const Analysis& an, const Lang& lang, const Params& p, double duration,
                    Rng& shared, Rng& mine, Rng& pick, Rng& wan)
            : E (e), A (an), L (lang), D (duration)
        {
            lnV.assign ((size_t) E.nb, 0.0);
            lnF.assign ((size_t) E.nb, 0.0);
            fallbackPitch = A.voicedFrac < 0.10;
            ampPeak = 1.0e-6;
            for (int t = 0; t < A.nf; ++t) ampPeak = std::max (ampPeak, (double) A.amp[(size_t) t]);
            liltK = 0.2 + 1.6 * clampd (p.lilt / 100.0, 0.0, 1.0);
            breathAmt = 0.0;   // (no breath control any more: speech is clean)
            chirpK = clampd (p.chirp / 100.0, 0.0, 1.0);
            const int nw = (int) std::ceil (D * fps) + 4;
            wander.assign ((size_t) nw, 0.0f);
            {
                const auto w = ono::wanderLine (wan, nw, fps, 1.5, 1.0);
                for (int i = 0; i < nw; ++i) wander[(size_t) i] = (float) (w[(size_t) i] * 0.4);
            }
            const double var = clampd (p.variety / 100.0, 0.0, 1.0);
            const double mum = clampd (p.mumble / 100.0, 0.0, 1.0);
            auto choose = [&] (int n)    // an index in [0, n): the same in every take, or this take's own
            {
                const double a = shared.uni(), b = mine.uni();
                return std::min (n - 1, (int) ((pick.uni() < var ? b : a) * n));
            };

            // ---- syllable nuclei: the loudness peaks of the speech ----
            std::vector<float> sm ((size_t) A.nf, 0.0f);
            for (int i = 0; i < A.nf; ++i)
            {
                float s = 0.0f; int c = 0;
                for (int j = std::max (0, i - 3); j <= std::min (A.nf - 1, i + 3); ++j) { s += A.amp[(size_t) j]; ++c; }
                sm[(size_t) i] = s / (float) c;
            }
            const double peak = ampPeak;
            const int minGap = 14;   // 70 ms
            for (int i = 1; i < A.nf - 1; ++i)
            {
                if (sm[(size_t) i] < sm[(size_t) i - 1] || sm[(size_t) i] <= sm[(size_t) i + 1]) continue;
                if (sm[(size_t) i] < 0.2 * peak || A.voice[(size_t) i] < 0.3f) continue;
                if (! nuclei.empty() && i - nuclei.back() < minGap) { if (sm[(size_t) i] > sm[(size_t) nuclei.back()]) nuclei.back() = i; continue; }
                nuclei.push_back (i);
            }
            if (nuclei.empty())
            {
                int best = 0;
                for (int i = 0; i < A.nf; ++i) if (sm[(size_t) i] > sm[(size_t) best]) best = i;
                nuclei.push_back (best);
            }

            // ---- a vowel for each, formants wobbling a little ----
            const int nS = (int) nuclei.size();
            std::vector<std::array<double, 4>> vf ((size_t) nS);
            int prev = -1;
            for (int k = 0; k < nS; ++k)
            {
                int vi = L.vowels[choose (L.nv)];
                if (vi == prev) vi = L.vowels[(choose (L.nv) + 1) % L.nv];
                prev = vi;
                const double wob = 1.0 + 0.04 * (mine.bip() * var + shared.bip() * (1.0 - var));
                for (int j = 0; j < 4; ++j)
                    vf[(size_t) k][(size_t) j] = (kFormants[vi][j] * (1.0 - 0.7 * mum) + kFormants[7][j] * 0.7 * mum) * wob;
            }
            // ---- formants for every frame: held on a nucleus, gliding across the valley between two ----
            formant.assign ((size_t) A.nf, std::array<float, 4> {});
            const double g = std::max (1.0, L.glide * (0.7 + 1.1 * mum) * (1.0 - 0.8 * chirpK) / A.hop);   // blips hold their vowel
            std::vector<int> bound ((size_t) std::max (0, nS - 1));
            for (int k = 0; k + 1 < nS; ++k)
            {
                int b = nuclei[(size_t) k];
                for (int i = nuclei[(size_t) k]; i <= nuclei[(size_t) k + 1]; ++i) if (sm[(size_t) i] < sm[(size_t) b]) b = i;
                bound[(size_t) k] = b;
            }
            for (int i = 0; i < A.nf; ++i)
            {
                int k = 0;
                while (k + 1 < nS && i >= bound[(size_t) k]) ++k;       // the nucleus this frame belongs to (before its right boundary)
                std::array<double, 4> F = vf[(size_t) k];
                // glide toward the next vowel around the boundary, and from the previous one
                if (k + 1 < nS)
                {
                    const double u = clampd ((i - (bound[(size_t) k] - g)) / (2.0 * g), 0.0, 1.0);
                    const double s = ono::smooth (u);
                    for (int j = 0; j < 4; ++j) F[(size_t) j] = vf[(size_t) k][(size_t) j] * (1.0 - s) + vf[(size_t) k + 1][(size_t) j] * s;
                }
                if (k > 0)
                {
                    const double u = clampd ((i - (bound[(size_t) k - 1] - g)) / (2.0 * g), 0.0, 1.0);
                    const double s = ono::smooth (u);
                    for (int j = 0; j < 4; ++j) F[(size_t) j] = vf[(size_t) k - 1][(size_t) j] * (1.0 - s) + F[(size_t) j] * s;
                }
                for (int j = 0; j < 4; ++j) formant[(size_t) i][(size_t) j] = (float) F[(size_t) j];
            }

            // ---- syllable spans, a note for each (Chirp) ----
            {
                static const double pent[8] = { -5, -3, 0, 2, 4, 7, 9, 12 };
                sylOf.assign ((size_t) A.nf, 0);
                sylStart.assign ((size_t) nS, 0); sylEnd.assign ((size_t) nS, A.nf - 1);
                sylPeak.assign ((size_t) nS, 1.0f); sylSt.assign ((size_t) nS, 0.0f);
                for (int k = 0; k < nS; ++k)
                {
                    sylStart[(size_t) k] = k > 0 ? bound[(size_t) k - 1] : 0;
                    sylEnd[(size_t) k] = k + 1 < nS ? bound[(size_t) k] : A.nf - 1;
                    sylPeak[(size_t) k] = (float) clampd (sm[(size_t) nuclei[(size_t) k]] / peak, 0.05, 1.0);
                    sylSt[(size_t) k] = (float) pent[choose (8)];
                    for (int q = sylStart[(size_t) k]; q <= sylEnd[(size_t) k]; ++q) sylOf[(size_t) q] = k;
                }
            }

            // ---- consonants: every unvoiced stretch becomes one of the language's ----
            consAt.assign ((size_t) A.nf, -1);
            int i = 0;
            while (i < A.nf)
            {
                const bool un = A.voice[(size_t) i] * L.voiceK < 0.4f && A.amp[(size_t) i] > 0.04 * peak;
                if (! un) { ++i; continue; }
                int j = i;
                while (j < A.nf && A.voice[(size_t) j] * L.voiceK < 0.4f && A.amp[(size_t) j] > 0.03 * peak) ++j;
                const int c = L.nc > 0 ? choose (L.nc) : 0;
                for (int q = i; q < j; ++q) consAt[(size_t) q] = c;
                i = j + 1;
            }
            if (L.nc == 0) std::fill (consAt.begin(), consAt.end(), -1);
        }
    };

    //==========================================================================
    // Renders the set. Returns false if cancelled or there is no usable speech.
    inline bool renderTakes (const Params& p, const float* src, int srcLen, double sr, unsigned int seed,
                             std::vector<Take>& takes, const std::atomic<bool>* cancel)
    {
        Engine E;
        E.init (sr);
        Analysis A;
        if (src == nullptr || srcLen <= 0 || ! ono::analyse (E, src, srcLen, A)) return false;
        const Lang& L = kLang[std::clamp (p.language, 0, kLanguages - 1)];
        const int nT = std::clamp (p.takes, 1, kMaxTakes);
        const double sizeK = (p.size - 50.0) / 50.0;
        const double sizeMul = std::pow (2.0, -sizeK * 0.9);
        const double tractMul = std::pow (2.0, -sizeK * 0.45);
        const double raspK = clampd (p.rasp / 50.0, 0.0, 2.0);
        const double var = clampd (p.variety / 100.0, 0.0, 1.0);

        takes.assign ((size_t) nT, Take());
        for (int i = 0; i < nT; ++i)
        {
            if (cancel != nullptr && cancel->load()) return false;
            const uint64_t base = (uint64_t) seed * 7919ull + (uint64_t) p.language * 131ull + 17ull;
            Rng shared (base), mine (base * 1000003ull + (uint64_t) i * 7919ull + 11ull), pick (base ^ (0x9E3779B97F4A7C15ull * (uint64_t) (i + 1))), wan (base + (uint64_t) i * 31ull + 5ull);
            Rng tr (base * 31ull + (uint64_t) i * 977ull + 3ull);
            const double D = clampd (A.dur * L.pace * (1.0 + 0.06 * tr.bip() * var), 0.12, 9.5);

            TonguePerf perf (E, A, L, p, D, shared, mine, pick, wan);

            VoiceCfg c;
            c.tract = L.tract * tractMul * (1.0 + 0.02 * tr.bip() * var);
            c.tilt = L.tilt;
            c.nasal = L.nasal;
            c.rasp = clampd (L.rasp * raspK, 0.0, 1.6);
            c.sub = L.sub; c.fry = L.fry; c.jitter = L.jitter;
            c.growl = L.growl; c.growlDepth = L.growlDepth;
            c.bodyHz = L.bodyHz; c.bodyDb = L.bodyDb;
            c.drift = L.drift;
            c.breathHi = 0.14;
            c.f0Mul = L.f0Mul * sizeMul * std::pow (2.0, p.pitch / 12.0) * (1.0 + 0.01 * tr.bip() * var);

            auto v1 = ono::renderVoice (E, perf, c, tr.next(), cancel);
            if (v1.empty()) { if (cancel != nullptr && cancel->load()) return false; v1.assign ((size_t) (0.1 * sr), 0.0); }

            // saturation (more with rasp), rumble out, a fade, then the level
            const double drive = 1.0 + 2.2 * L.sat * raspK;
            double pk0 = 1.0e-9;
            for (double v : v1) pk0 = std::max (pk0, std::abs (v));
            for (auto& v : v1) v = std::tanh (v / pk0 * drive) / std::tanh (drive);
            {
                const double w0 = 2.0 * ono::kPiOno * 28.0 / sr, cs = std::cos (w0), al = std::sin (w0) / 1.4142;
                const double b0 = (1 + cs) / 2, b1 = -(1 + cs), b2 = b0, a0 = 1 + al, a1 = -2 * cs, a2 = 1 - al;
                double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
                for (auto& v : v1)
                {
                    const double y = (b0 * v + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2) / a0;
                    x2 = x1; x1 = v; y2 = y1; y1 = y; v = y;
                }
            }
            const int fo = std::min ((int) v1.size(), (int) (0.02 * sr));
            for (int k = 0; k < fo; ++k) v1[v1.size() - 1 - (size_t) k] *= (double) k / fo;
            double pk = 1.0e-9;
            for (double v : v1) pk = std::max (pk, std::abs (v));
            const double rms = std::max (1.0e-9, ono::rmsOf (v1));
            const double g = std::min (0.1 / rms, 0.9 / pk);       // about -20 dBFS rms, never over -1 dBFS
            Take& T = takes[(size_t) i];
            T.audio.resize (v1.size());
            for (size_t k = 0; k < v1.size(); ++k) T.audio[k] = (float) (v1[k] * g);
            T.seconds = (double) T.audio.size() / sr;
            T.f0 = A.f0med * c.f0Mul;
            T.syllables = perf.syllables();
        }
        return true;
    }
}
