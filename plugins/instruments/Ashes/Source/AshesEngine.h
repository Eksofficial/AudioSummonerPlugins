#pragma once

// Ashes: one note, rebuilt from the analysis (plain C++, no JUCE, no allocation). The voice runs in blocks of
// kBlk samples: at the top of each block it reads the sound where it is, works out every partial / band /
// resonator's frequency and level for the method, then renders the block with the levels ramped across it.

#include "AshesAnalysis.h"
#include "AshesParams.h"
#include "SkDsp.h"
#include "SkInstrument.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace ash
{
    constexpr int kBlk = 32;
    constexpr int kVoices = 16;
    constexpr int kRes = 48;                       // Tapestry resonators
    constexpr int kMaskCols = 64;                  // the painting: time columns x bands
    constexpr int kSineBits = 12, kSineN = 1 << kSineBits;
    inline const double kInvOct = 1.0 / bandOct();

    struct SineTable
    {
        std::array<float, kSineN + 1> t {};
        SineTable() { for (int i = 0; i <= kSineN; ++i) t[(size_t) i] = (float) std::sin (kTwoPi * i / kSineN); }
        inline float at (std::uint32_t ph) const
        {
            const std::uint32_t i = ph >> (32 - kSineBits);
            const float f = (float) (ph & ((1u << (32 - kSineBits)) - 1u)) * (1.0f / (float) (1u << (32 - kSineBits)));
            return t[i] + (t[i + 1] - t[i]) * f;
        }
    };

    struct Bp   // band-pass, 0 dB at the centre (direct form, coefficients normalised)
    {
        float b0 = 0, a1 = 0, a2 = 0;
        void set (double fc, double q, double sr)
        {
            const double w = kTwoPi * std::clamp (fc, 5.0, 0.49 * sr) / sr, al = std::sin (w) / (2.0 * q), a0 = 1.0 + al;
            b0 = (float) (al / a0); a1 = (float) (-2.0 * std::cos (w) / a0); a2 = (float) ((1.0 - al) / a0);
        }
    };
    struct BpState { float z1 = 0, z2 = 0;
        inline float run (const Bp& c, float x) { const float y = c.b0 * x + z1; z1 = -c.a1 * y + z2; z2 = -c.b0 * x - c.a2 * y; return y; } };

    // Everything a block needs that is the same for every voice (set by the Dsp).
    struct Ctx
    {
        double sr = 48000.0;
        const Sound* snd[2] = { nullptr, nullptr };
        const SineTable* sine = nullptr;
        const std::array<Bp, kB>* bands = nullptr;          // the fixed bank (Gilded's noise, Voice)
        const std::array<float, kB>* bandNorm = nullptr;    // 1 / rms of unit noise through each
        const std::uint8_t* mask = nullptr;                 // [col * kB + band], 128 = unchanged
        const std::array<float, kP>* detune = nullptr;      // per partial, -1..1
        const std::array<float, kP>* pan = nullptr;         // per partial, -1..1
        const float* noiseBands[4] = { nullptr, nullptr, nullptr, nullptr };   // [b * kBlk + j]: this block's noise in each band (four sets, shared by the voices in turn)

        int method = mGilded, end = endHold, carrier = carSaws, partials = kP;
        double blend = 0.0, start = 0.0, speed = 1.0, loopFrom = 0.0, loopTo = 1.0;
        bool freeze = false, keepFormant = true, autoRoot = true;
        double rootNote = 60.0, pitchSemis = 0.0, formantSemis = 0.0;
        double noise = 1.0, prism = 0.0, twins = 0.0, comb = 0.0, combSpace = 2.0, pluck = 0.0, blur = 0.0, choir = 0.0, thread = 0.55;
        double cutoff = 20000.0, reso = 0.0, bright = 0.0;
        double attack = 0.004, decay = 0.6, sustain = 1.0, release = 0.25, velocity = 0.6, glide = 0.06;
        double paint = 1.0, stretch = 0.0, scatter = 0.0;
        double scrub = -1.0;                    // 0..1 while a page is being scrubbed with the pointer: the held note glides to this place; < 0 off
        // the modulator this block (already scaled by its depth): offsets
        double dPos = 0.0, dPitch = 0.0, dFormant = 0.0, dBlend = 0.0, dCutoffOct = 0.0;
    };

    class Voice
    {
    public:
        bool active = false, held = false;
        int note = 60; std::uint32_t age = 0;
        double u = 0.0, level = 0.0;               // where in the sound (0..1), for the window; output level
        float shownF[kPicTrk] {}, shownA[kPicTrk] {};

        void start (const Ctx& c, int midiNote, int vel, double fromHz, bool legato, std::uint32_t seed)
        {
            note = midiNote; held = true;
            targetHz = sk::inst::noteToHz (midiNote);
            const bool glideNow = fromHz > 0.0 && c.glide > 0.0005;
            noteHz = glideNow ? fromHz : targetHz;
            velGain = (1.0 - c.velocity) + c.velocity * sk::inst::velToIntensity (vel, 1.6);
            if (! legato || ! active)
            {
                u = std::clamp (c.start, 0.0, 1.0); dir = 1.0;
                tNote = 0.0; stage = 0; fadeOut = 1.0; ended = false;
                if (! active) { env = 0.0; resetState(); }
            }
            rng.seed (seed ^ (std::uint32_t) (midiNote * 7919));
            active = true;
        }
        void release() { held = false; if (stage < 3) stage = 3; }
        void kill() { stage = 4; }                   // quick fade (stolen, sound changed)
        bool finished() const { return ! active; }

        // Renders one block, adding into L / R.
        void render (const Ctx& c, float* L, float* R, int index)
        {
            if (! active) return;
            noiseSet = c.noiseBands[index & 3];
            const double dt = kBlk / c.sr;
            // ---- pitch (glide), time in the sound
            const double gk = c.glide > 0.0005 ? 1.0 - std::exp (-dt / (c.glide * 0.35)) : 1.0;
            noteHz += (targetHz - noteHz) * gk;
            const double pitchSemis = c.pitchSemis + c.dPitch;
            const double hz = noteHz * std::pow (2.0, pitchSemis / 12.0);
            advance (c, dt);
            const double uPlay = std::clamp (u + c.dPos, 0.0, 1.0);

            // ---- envelope over the block
            const double e0 = env;
            stepEnv (c, dt);
            if (! active) return;
            const double e1 = env * fadeOut;
            const double g0 = gain0, g1 = e1 * velGain;
            gain0 = g1;

            std::array<float, kBlk> bl {}, br {};
            const double blend = std::clamp (c.blend + c.dBlend, 0.0, 1.0);
            const Sound* sa = c.snd[0] != nullptr && c.snd[0]->ready() ? c.snd[0] : nullptr;
            const Sound* sb = c.snd[1] != nullptr && c.snd[1]->ready() ? c.snd[1] : nullptr;
            double wA = 1.0 - blend, wB = blend;
            if (sa == nullptr) { wA = 0.0; wB = sb != nullptr ? 1.0 : 0.0; }
            if (sb == nullptr) { wB = 0.0; wA = sa != nullptr ? 1.0 : 0.0; }
            if (wA + wB <= 0.0) { level = 0.0; return; }
            const double formant = std::pow (2.0, (c.formantSemis + c.dFormant) / 12.0);
            const int col = std::clamp ((int) (uPlay * kMaskCols), 0, kMaskCols - 1);

            switch (c.method)
            {
                case mGilded:   gilded (c, sa, sb, wA, wB, uPlay, hz, formant, col, bl.data(), br.data()); break;
                case mTapestry: tapestry (c, sa, sb, wA, wB, uPlay, hz, formant, col, bl.data(), br.data()); break;
                case mVoice:    voice (c, sa, sb, wA, wB, uPlay, hz, formant, col, bl.data(), br.data()); break;
                default:        pages (c, sa, sb, wA, wB, uPlay, hz, bl.data(), br.data()); break;
            }

            // ---- low-pass (TPT state variable), then the envelope
            const double fc = std::clamp (c.cutoff * std::pow (2.0, c.dCutoffOct), 20.0, 0.45 * c.sr);
            const bool filt = fc < 0.44 * c.sr && fc < 19900.0;
            if (filt)
            {
                const double g = std::tan (3.141592653589793 * fc / c.sr), k = 1.0 / (0.707 + c.reso * 11.0);
                const double a1 = 1.0 / (1.0 + g * (g + k)), a2 = g * a1, a3 = g * a2;
                for (int i = 0; i < kBlk; ++i)
                {
                    const double vL = bl[(size_t) i], vR = br[(size_t) i];
                    double v3 = vL - s2L, v1 = a1 * s1L + a2 * v3, v2 = s2L + a2 * s1L + a3 * v3;
                    s1L = 2.0 * v1 - s1L; s2L = 2.0 * v2 - s2L; bl[(size_t) i] = (float) v2;
                    v3 = vR - s2R; v1 = a1 * s1R + a2 * v3; v2 = s2R + a2 * s1R + a3 * v3;
                    s1R = 2.0 * v1 - s1R; s2R = 2.0 * v2 - s2R; br[(size_t) i] = (float) v2;
                }
            }
            double pk = 0.0;
            for (int i = 0; i < kBlk; ++i)
            {
                const float g = (float) (g0 + (g1 - g0) * (i + 1) / kBlk);
                const float l = bl[(size_t) i] * g, r = br[(size_t) i] * g;
                L[i] += l; R[i] += r;
                pk = std::max (pk, (double) std::abs (l) + std::abs (r));
            }
            level = std::max (pk * 0.5, level * 0.8);
            (void) e0;
        }

    private:
        // ---------------------------------------------------------------- time
        void advance (const Ctx& c, double dt)
        {
            const Sound* s = (c.snd[0] != nullptr && c.snd[0]->ready()) ? c.snd[0] : c.snd[1];
            tNote += dt;
            if (c.scrub >= 0.0 && s != nullptr) { u += (std::clamp (c.scrub, 0.0, 1.0) - u) * (1.0 - std::exp (-dt / 0.025)); return; }
            if (s == nullptr || c.freeze || s->len <= 0) return;
            const double du = c.speed * dt * s->sr / (double) s->len * dir;
            double lo = std::min (c.loopFrom, c.loopTo), hi = std::max (c.loopFrom, c.loopTo);
            const bool region = hi - lo > 0.002;
            u += du;
            switch (c.end)
            {
                case endLoop:
                    if (! region) { u = std::clamp (u, 0.0, 1.0); break; }
                    if (du > 0.0 && u > hi) u = lo + std::fmod (u - hi, hi - lo);
                    else if (du < 0.0 && u < lo) u = hi - std::fmod (lo - u, hi - lo);
                    u = std::clamp (u, 0.0, 1.0);
                    break;
                case endBounce:
                    if (! region) { u = std::clamp (u, 0.0, 1.0); break; }
                    if (u > hi) { u = hi - (u - hi); dir = -dir; }
                    else if (u < lo) { u = lo + (lo - u); dir = -dir; }
                    u = std::clamp (u, lo, hi);
                    break;
                case endFade:
                    if (u >= 1.0 || u <= 0.0) { u = std::clamp (u, 0.0, 1.0); ended = true; }
                    break;
                default:
                    u = std::clamp (u, 0.0, 1.0);
                    break;
            }
        }

        void stepEnv (const Ctx& c, double dt)
        {
            if (ended) { fadeOut -= dt / 0.06; if (fadeOut <= 0.0) { fadeOut = 0.0; active = false; return; } }
            switch (stage)
            {
                case 0: env += dt / std::max (0.0005, c.attack); if (env >= 1.0) { env = 1.0; stage = 1; } break;
                case 1: env = c.sustain + (env - c.sustain) * std::exp (-dt / std::max (0.001, c.decay / 4.6)); if (! held) stage = 3; break;
                case 3: env *= std::exp (-dt / std::max (0.001, c.release / 4.6)); if (env < 1.0e-4) { env = 0.0; active = false; } break;
                default: env *= std::exp (-dt / 0.006); if (env < 1.0e-4) { env = 0.0; active = false; } break;
            }
        }

        void resetState()
        {
            ph.fill (0u); for (int s = 0; s < 2; ++s) { ampPrev[(size_t) s].fill (0.0f); smooth[(size_t) s].fill (0.0f); }
            for (auto& x : nb) x = {};
            for (auto& x : cb) x = {};
            nbGain.fill (0.0f); cbGain.fill (0.0f); cbPow.fill (0.0f);
            for (auto& x : rs) x = {};
            for (auto& x : rsL) x = {};
            resGain.fill (0.0f); resHzSet = 0.0;
            carPh.fill (0.0); pgPh.fill (0.0); gain0 = 0.0;
            s1L = s2L = s1R = s2R = 0.0;
            for (auto& t : shownA) t = 0.0f;
            for (int s = 0; s < 2; ++s) for (auto& b : bandSmooth[(size_t) s]) b = 0.0f;
        }

        // ---------------------------------------------------------------- reading the analysis
        struct Pos { int f0 = 0, f1 = 0; float t = 0.0f; };
        static Pos posOf (const Sound& s, double uPlay)
        {
            const double fp = uPlay * std::max (0, s.frames - 1);
            Pos p; p.f0 = std::clamp ((int) fp, 0, std::max (0, s.frames - 1)); p.f1 = std::min (p.f0 + 1, std::max (0, s.frames - 1));
            p.t = (float) (fp - p.f0); return p;
        }
        static float bandAt (const std::vector<float>& v, const Pos& p, int b)
        {
            return v[(size_t) p.f0 * kB + (size_t) b] * (1.0f - p.t) + v[(size_t) p.f1 * kB + (size_t) b] * p.t;
        }
        // a band value read at a fractional band (formant shift), in power, between bands
        static double bandPowShifted (const std::vector<float>& v, const Pos& p, double bpos)
        {
            if (bpos < -0.5 || bpos > kB - 0.5) return 0.0;
            const double bp = std::clamp (bpos, 0.0, (double) (kB - 1));
            const int b0 = std::min (kB - 2, (int) bp); const double t = bp - b0;
            const double x0 = bandAt (v, p, b0), x1 = bandAt (v, p, b0 + 1);
            return (1.0 - t) * x0 * x0 + t * x1 * x1;
        }
        // log density at a band position, between the two frames
        static inline float logDensAt (const Sound& s, const Pos& p, double bpos)
        {
            const float a = s.logDensity (p.f0, bpos), b = s.logDensity (p.f1, bpos);
            return a + (b - a) * p.t;
        }
        static inline double bposOf (double hz) { return std::log2 (std::max (1.0, hz) * (1.0 / kBandLo)) * kInvOct - 0.5; }
        static double rootOf (const Ctx& c, const Sound& s)
        {
            if (c.autoRoot && s.rootHz > 30.0) return s.rootHz;
            return sk::inst::noteToHz (c.autoRoot ? 60.0 : c.rootNote);
        }

        double harmonicGain (const Ctx& c, double h) const
        {
            double g = 1.0;
            if (c.twins != 0.0)
            {
                const long hr = std::max (1L, std::lround (h));
                if (c.twins < 0.0 && (hr % 2) == 0) g *= 1.0 + c.twins;
                if (c.twins > 0.0 && (hr % 2) == 1) g *= 1.0 - c.twins;
            }
            if (c.comb > 0.0)
            {
                const double x = std::cos (3.141592653589793 * h / std::max (0.5, c.combSpace));
                g *= (1.0 - c.comb) + c.comb * x * x;
            }
            return g;
        }
        double freqGain (const Ctx& c, double f, int col, double paintBpos) const
        {
            double g = 1.0;
            if (c.bright != 0.0) g *= std::exp (c.bright * 0.11512925 * std::log2 (std::max (20.0, f) * 0.001));
            if (c.pluck > 0.0) g *= std::exp (-tNote * c.pluck * 9.0 * (0.15 + f / 1000.0));
            if (c.mask != nullptr && c.paint > 0.0)
            {
                const int b = std::clamp ((int) std::lround (paintBpos), 0, kB - 1);
                const double m = c.mask[(size_t) (col * kB + b)] / 128.0;
                g *= 1.0 + (m - 1.0) * c.paint;
            }
            const double ny = 0.45 * c.sr;
            if (f > ny) g *= std::max (0.0, 1.0 - (f - ny) / (0.04 * c.sr));
            return g;
        }

        // ---------------------------------------------------------------- Gilded: partials + noise bands
        void gilded (const Ctx& c, const Sound* sa, const Sound* sb, double wA, double wB, double uPlay, double hz,
                     double formant, int col, float* L, float* R)
        {
            const Sound* src[2] = { sa, sb }; const double w[2] = { wA, wB };
            const bool stereo = c.choir > 0.001;
            const double blurC = c.blur > 0.0 ? 1.0 - std::exp (-(kBlk / c.sr) / (0.002 + 0.6 * c.blur * c.blur)) : 1.0;
            std::array<float, kB> noiseT {}; noiseT.fill (0.0f);
            int shown = 0;
            for (int si = 0; si < 2; ++si)
            {
                const Sound* s = src[si];
                if (s == nullptr || w[si] <= 0.0) { ampPrev[(size_t) si].fill (0.0f); continue; }
                const Sound* other = src[1 - si];
                const Pos p = posOf (*s, uPlay);
                Pos po; if (other != nullptr && w[1 - si] > 0.0) po = posOf (*other, uPlay);
                const double ratio = hz / rootOf (c, *s);
                const float* F0 = &s->tf[(size_t) p.f0 * kP]; const float* F1 = &s->tf[(size_t) p.f1 * kP];
                const float* A0 = &s->ta[(size_t) p.f0 * kP]; const float* A1 = &s->ta[(size_t) p.f1 * kP];
                // which slots play (the loudest `partials`)
                std::array<float, kP> a {}, f {};
                for (int i = 0; i < kP; ++i)
                {
                    const float a0 = A0[i], a1 = A1[i];
                    float fa = F0[i], fb = F1[i];
                    if (a0 <= 0.0f) fa = fb;
                    if (a1 <= 0.0f) fb = fa;
                    a[(size_t) i] = a0 + (a1 - a0) * p.t; f[(size_t) i] = fa + (fb - fa) * p.t;
                    if (c.blur > 0.0) { auto& sm = smooth[(size_t) si][(size_t) i]; sm += (float) ((a[(size_t) i] - sm) * blurC); a[(size_t) i] = sm; }
                }
                float cut = 0.0f;
                if (c.partials < kP)
                {
                    std::array<float, kP> tmp = a;
                    std::nth_element (tmp.begin(), tmp.begin() + (c.partials - 1), tmp.end(), std::greater<float>());
                    cut = tmp[(size_t) (c.partials - 1)];
                }
                for (int i = 0; i < kP; ++i)
                {
                    float amp = a[(size_t) i];
                    const double fo = f[(size_t) i];
                    double fout = fo * ratio;
                    if (amp < cut || fo <= 0.0) amp = 0.0f;
                    double g = 0.0;
                    if (amp > 1.0e-7f)
                    {
                        // Prism: onto the note's harmonics (negative) or further from them (positive)
                        const double h = fout / hz; const double hr = std::max (1.0, std::round (h));
                        if (c.prism < 0.0) fout = fout + (hr * hz - fout) * (-c.prism);
                        else if (c.prism > 0.0) fout = hz * (hr + (h - hr) * (1.0 + 3.0 * c.prism)) * (1.0 + 0.0015 * c.prism * hr * hr);
                        // Stretch: the harmonics pushed apart (a bell, a struck bar) or squeezed together; Scatter: each partial its own place, up to a semitone
                        if (c.stretch != 0.0) fout *= std::pow (std::max (1.0, h), 0.35 * c.stretch);
                        if (c.scatter > 0.0) fout *= std::pow (2.0, (*c.detune)[(size_t) i] * c.scatter / 12.0);
                        if (stereo) fout *= std::pow (2.0, (*c.detune)[(size_t) i] * c.choir * 0.3 / 12.0);
                        g = w[si];
                        // formants: where the sound's spectrum is read for this partial's level
                        const double bFo = bposOf (fo);
                        const double look = (c.keepFormant ? fout : fo) / formant;
                        const double bLook = std::abs (look / fo - 1.0) > 1.0e-4 ? bposOf (look) : bFo;
                        if (bLook != bFo)
                            g *= std::clamp ((double) std::exp (logDensAt (*s, p, bLook) - logDensAt (*s, p, bFo)), 0.02, 30.0);
                        if (other != nullptr && w[1 - si] > 0.0)   // Blend: wear a colour between the two
                        {
                            const double r = std::clamp ((double) std::exp (logDensAt (*other, po, bLook) - logDensAt (*s, p, bLook)), 0.03, 30.0);
                            g *= std::pow (r, w[1 - si]);
                        }
                        g *= harmonicGain (c, fout / hz) * freqGain (c, fout, col, bFo);
                        if (fout < 15.0 || fout > 0.49 * c.sr) g = 0.0;
                    }
                    const float target = (float) (amp * g);
                    float& prev = ampPrev[(size_t) si][(size_t) i];
                    if (target <= 0.0f && prev <= 0.0f) continue;
                    const std::uint32_t inc = (std::uint32_t) (std::clamp (fout / c.sr, 0.0, 0.5) * 4294967296.0);
                    std::uint32_t& phase = ph[(size_t) (si * kP + i)];
                    float am = prev; const float da = (target - prev) * (1.0f / kBlk);
                    if (! stereo)
                    {
                        for (int j = 0; j < kBlk; ++j) { am += da; L[j] += c.sine->at (phase) * am; phase += inc; }
                    }
                    else
                    {
                        const float pn = (float) ((*c.pan)[(size_t) i] * c.choir);
                        const float gl = std::sqrt (0.5f * (1.0f - pn)) * 1.4142f, gr = std::sqrt (0.5f * (1.0f + pn)) * 1.4142f;
                        for (int j = 0; j < kBlk; ++j) { am += da; const float x = c.sine->at (phase) * am; L[j] += x * gl; R[j] += x * gr; phase += inc; }
                    }
                    prev = target;
                    if (si == (wA >= wB ? 0 : 1) && shown < kPicTrk && target > 0.0f) { shownF[shown] = (float) fout; shownA[shown] = target; ++shown; }
                }
                // the noise this sound leaves, in the fixed bands (moved like the partials unless formants are kept)
                const double shift = (c.keepFormant ? 0.0 : std::log2 (ratio)) / bandOct() - std::log2 (formant) / bandOct();
                for (int b = 0; b < kB; ++b)
                {
                    double pw = bandPowShifted (s->resid, p, b - shift);
                    if (other != nullptr && w[1 - si] > 0.0)
                    {
                        const double po2 = bandPowShifted (other->resid, po, b - shift);
                        pw = std::exp ((1.0 - w[1 - si]) * std::log (pw + 1.0e-20) + w[1 - si] * std::log (po2 + 1.0e-20));
                    }
                    const double fcb = bandCentre (b);
                    noiseT[(size_t) b] += (float) (w[si] * std::sqrt (pw) * freqGain (c, fcb, col, b - shift));
                }
            }
            for (int k = shown; k < kPicTrk; ++k) shownA[k] = 0.0f;
            if (! stereo) for (int j = 0; j < kBlk; ++j) R[j] = L[j];
            // noise
            if (c.noise <= 0.0) { nbGain.fill (0.0f); return; }
            for (int b = 0; b < kB; ++b)
            {
                const float target = (float) (noiseT[(size_t) b] * c.noise * (*c.bandNorm)[(size_t) b]);
                float gp = nbGain[(size_t) b];
                if (target <= 1.0e-9f && gp <= 1.0e-9f) { nbGain[(size_t) b] = 0.0f; continue; }
                const float dg = (target - gp) * (1.0f / kBlk);
                const float* src = noiseSet + (size_t) b * kBlk;
                for (int j = 0; j < kBlk; ++j) { gp += dg; const float y = src[j] * gp; L[j] += y; R[j] += y; }
                nbGain[(size_t) b] = target;
            }
        }

        // ---------------------------------------------------------------- Tapestry: resonators at the note's harmonics
        void tapestry (const Ctx& c, const Sound* sa, const Sound* sb, double wA, double wB, double uPlay, double hz,
                       double formant, int col, float* L, float* R)
        {
            const double q = 2.5 + 900.0 * std::pow (c.thread, 2.6);
            const bool retune = std::abs (hz / std::max (1.0, resHzSet) - 1.0) > 2.0e-5 || std::abs (q - resQSet) > 1.0e-6;
            const Sound* s0 = sa != nullptr ? sa : sb;
            const Pos pa = sa != nullptr ? posOf (*sa, uPlay) : Pos(), pb = sb != nullptr ? posOf (*sb, uPlay) : Pos();
            const bool stereo = c.choir > 0.001;
            for (int k = 1; k <= kRes; ++k)
            {
                double fk = k * hz;
                if (c.stretch != 0.0) fk *= std::pow ((double) k, 0.35 * c.stretch);
                if (c.scatter > 0.0) fk *= std::pow (2.0, (*c.detune)[(size_t) k] * c.scatter / 12.0);
                if (stereo) fk *= std::pow (2.0, (*c.detune)[(size_t) k] * c.choir * 0.15 / 12.0);
                const int r = k - 1;
                if (retune) { rc[(size_t) r].set (fk, q, c.sr); resNorm[(size_t) r] = (float) (1.0 / std::sqrt (3.141592653589793 * std::min (fk, 0.45 * c.sr) / (q * c.sr))); }
                double target = 0.0;
                if (fk < 0.46 * c.sr && s0 != nullptr)
                {
                    const double look = fk / formant;
                    const double bl = bposOf (look);
                    double dens2;
                    if (sa != nullptr && sb != nullptr && wB > 0.0 && wA > 0.0)
                        dens2 = std::exp (2.0 * (wA * logDensAt (*sa, pa, bl) + wB * logDensAt (*sb, pb, bl)));
                    else dens2 = std::exp (2.0 * (double) logDensAt (sa != nullptr ? *sa : *sb, sa != nullptr ? pa : pb, bl));
                    const double amp = std::sqrt (2.0 * dens2 * hz);          // a harmonic's share of the spectrum
                    target = amp * 0.70710678 * resNorm[(size_t) r] * harmonicGain (c, (double) k) * freqGain (c, fk, col, bl);
                }
                float gp = resGain[(size_t) r];
                const float tg = (float) target;
                if (tg <= 1.0e-9f && gp <= 1.0e-9f) { resGain[(size_t) r] = 0.0f; continue; }
                const float dg = (tg - gp) * (1.0f / kBlk);
                const Bp& co = rc[(size_t) r];
                if (! stereo)
                {
                    BpState& st = rs[(size_t) r];
                    for (int j = 0; j < kBlk; ++j) { gp += dg; L[j] += st.run (co, noiseAt (j)) * gp; }
                }
                else
                {
                    // each resonator its own place: left and right excite it with their own noise
                    const float pn = (float) ((*c.pan)[(size_t) k] * c.choir);
                    const float gl = std::sqrt (0.5f * (1.0f - pn)) * 1.4142f, gr = std::sqrt (0.5f * (1.0f + pn)) * 1.4142f;
                    BpState& st = rs[(size_t) r];
                    for (int j = 0; j < kBlk; ++j) { gp += dg; const float y = st.run (co, noiseAt (j)) * gp; L[j] += y * gl; R[j] += y * gr; }
                }
                resGain[(size_t) r] = tg;
                if (r < kPicTrk) { shownF[r] = (float) fk; shownA[r] = tg / std::max (1.0e-6f, resNorm[(size_t) r]); }
            }
            if (retune) { resHzSet = hz; resQSet = q; }
            if (! stereo) for (int j = 0; j < kBlk; ++j) R[j] = L[j];
        }

        // ---------------------------------------------------------------- Voice: a carrier spoken through the bands
        void voice (const Ctx& c, const Sound* sa, const Sound* sb, double wA, double wB, double uPlay, double hz,
                    double formant, int col, float* L, float* R)
        {
            // the carrier for the block
            std::array<float, kBlk> car {};
            const double inc = hz / c.sr;
            for (int j = 0; j < kBlk; ++j)
            {
                double x = 0.0;
                switch (c.carrier)
                {
                    case carBuzz:  x = saw (carPh[0], inc) - saw (std::fmod (carPh[0] + 0.12, 1.0), inc); carPh[0] = std::fmod (carPh[0] + inc, 1.0); break;
                    case carPulse: x = saw (carPh[0], inc) - saw (std::fmod (carPh[0] + 0.5, 1.0), inc); carPh[0] = std::fmod (carPh[0] + inc, 1.0); break;
                    case carSaws:
                    {
                        const double d = std::pow (2.0, (0.07 + 0.2 * c.choir) / 12.0);
                        x = (saw (carPh[0], inc) + saw (carPh[1], inc * d) + saw (carPh[2], inc / d)) * 0.577;
                        carPh[0] = std::fmod (carPh[0] + inc, 1.0); carPh[1] = std::fmod (carPh[1] + inc * d, 1.0); carPh[2] = std::fmod (carPh[2] + inc / d, 1.0);
                        break;
                    }
                    default: x = noiseAt (j) * 0.577; break;
                }
                car[(size_t) j] = (float) x;
            }
            const Pos pa = sa != nullptr ? posOf (*sa, uPlay) : Pos(), pb = sb != nullptr ? posOf (*sb, uPlay) : Pos();
            const double shift = -std::log2 (formant) / bandOct();
            const float kPow = (float) (1.0 - std::exp (-1.0 / (0.006 * c.sr)));
            for (int b = 0; b < kB; ++b)
            {
                auto read = [&] (std::vector<float> Sound::* field) -> double
                {
                    double pA = sa != nullptr ? bandPowShifted ((*sa).*field, pa, b - shift) : 0.0;
                    double pB = sb != nullptr ? bandPowShifted ((*sb).*field, pb, b - shift) : 0.0;
                    if (sa == nullptr) return pB;
                    if (sb == nullptr || wB <= 0.0) return pA;
                    if (wA <= 0.0) return pB;
                    return std::exp (wA * std::log (pA + 1.0e-20) + wB * std::log (pB + 1.0e-20));
                };
                const double tot = read (&Sound::band), res = std::min (tot, read (&Sound::resid));
                const double fcb = bandCentre (b);
                const double fg = freqGain (c, fcb, col, b - shift);
                const double carrierNoise = c.carrier == carNoise ? 1.0 : 0.0;
                // the voiced part through the carrier, the noise part (consonants) through noise
                const float tTon = (float) (std::sqrt (std::max (0.0, tot - res * (1.0 - carrierNoise) * std::min (1.0, c.noise))) * fg);
                const float tNoi = (float) (carrierNoise > 0.0 ? 0.0 : std::sqrt (res) * std::min (2.0, c.noise) * fg * (*c.bandNorm)[(size_t) b]);
                const Bp& co = (*c.bands)[(size_t) b];
                float gp = cbGain[(size_t) b], np = nbGain[(size_t) b];
                const float dgp = (tTon - gp) * (1.0f / kBlk), dnp = (tNoi - np) * (1.0f / kBlk);
                BpState& st = cb[(size_t) b];
                const float* src = noiseSet + (size_t) b * kBlk;
                float& pw = cbPow[(size_t) b];
                for (int j = 0; j < kBlk; ++j)
                {
                    gp += dgp; np += dnp;
                    const float y = st.run (co, car[(size_t) j]);
                    pw += (y * y - pw) * kPow;
                    float out = y * gp / std::sqrt (pw + 1.0e-7f);
                    out += src[j] * np;
                    L[j] += out;
                }
                cbGain[(size_t) b] = tTon; nbGain[(size_t) b] = tNoi;
                if (b < kPicTrk) { shownF[b] = (float) fcb; shownA[b] = tTon; }
            }
            for (int j = 0; j < kBlk; ++j) R[j] = L[j];
        }

        // ---------------------------------------------------------------- Pages: single-cycle tables by position
        void pages (const Ctx& c, const Sound* sa, const Sound* sb, double wA, double wB, double uPlay, double hz, float* L, float* R)
        {
            const double allowed = 0.45 * c.sr / std::max (1.0, hz);
            int mip = 0; while (mip < kMips - 1 && (kHarm >> mip) > allowed) ++mip;
            const int voicesN = c.choir > 0.001 ? 3 : 1;
            const double det = std::pow (2.0, c.choir * 0.18 / 12.0);
            const Sound* src[2] = { sa, sb }; const double w[2] = { wA, wB };
            const float* T[2][2] = { { nullptr, nullptr }, { nullptr, nullptr } };
            float tt[2] = { 0, 0 }, gn[2] = { 0, 0 };
            for (int si = 0; si < 2; ++si)
            {
                const Sound* s = src[si];
                if (s == nullptr || w[si] <= 0.0 || ! s->pagesReady) continue;
                const double pp = uPlay * (kPages - 1);
                const int p0 = std::clamp ((int) pp, 0, kPages - 1), p1 = std::min (kPages - 1, p0 + 1);
                tt[si] = (float) (pp - p0);
                T[si][0] = &s->table[(size_t) (p0 * kMips + mip) * kTL]; T[si][1] = &s->table[(size_t) (p1 * kMips + mip) * kTL];
                gn[si] = (float) (w[si] * (s->pageGain[(size_t) p0] * (1.0f - tt[si]) + s->pageGain[(size_t) p1] * tt[si]));
            }
            const float pageG0 = pgGainPrev[0], pageG1 = pgGainPrev[1];
            for (int vi = 0; vi < voicesN; ++vi)
            {
                const double incd = hz * (vi == 1 ? det : (vi == 2 ? 1.0 / det : 1.0)) / c.sr * kTL;
                const float pn = voicesN == 1 ? 0.0f : (vi == 0 ? 0.0f : (vi == 1 ? -1.0f : 1.0f)) * (float) c.choir;
                const float gl = std::sqrt (0.5f * (1.0f - pn)) * 1.4142f / std::sqrt ((float) voicesN), gr = std::sqrt (0.5f * (1.0f + pn)) * 1.4142f / std::sqrt ((float) voicesN);
                double& phs = pgPh[(size_t) vi];
                for (int j = 0; j < kBlk; ++j)
                {
                    const int i0 = (int) phs, i1 = (i0 + 1) & (kTL - 1); const float fr = (float) (phs - i0);
                    float x = 0.0f;
                    for (int si = 0; si < 2; ++si)
                    {
                        if (T[si][0] == nullptr) continue;
                        const float a = T[si][0][i0] + (T[si][0][i1] - T[si][0][i0]) * fr;
                        const float b = T[si][1][i0] + (T[si][1][i1] - T[si][1][i0]) * fr;
                        const float g = (si == 0 ? pageG0 : pageG1) + (gn[si] - (si == 0 ? pageG0 : pageG1)) * (float) (j + 1) / kBlk;
                        x += (a + (b - a) * tt[si]) * g;
                    }
                    L[j] += x * gl; R[j] += x * gr;
                    phs += incd; if (phs >= kTL) phs -= kTL;
                }
            }
            pgGainPrev[0] = gn[0]; pgGainPrev[1] = gn[1];
            for (int k = 0; k < kPicTrk; ++k) { shownF[k] = (float) (hz * (k + 1)); shownA[k] = 0.0f; }
        }

        static double saw (double p, double dt)
        {
            double s = 2.0 * p - 1.0;
            if (p < dt) { const double t = p / dt; s -= t + t - t * t - 1.0; }
            else if (p > 1.0 - dt) { const double t = (p - 1.0) / dt; s -= t * t + t + t + 1.0; }
            return s;
        }
        // white noise of unit variance, one value per sample of the block (made once per block)
        inline float noiseAt (int j)
        {
            if (noiseFilled != blockCount)
            {
                for (int i = 0; i < kBlk; ++i) noiseBuf[(size_t) i] = (float) (rng.bip() * 1.7320508);
                noiseFilled = blockCount;
            }
            return noiseBuf[(size_t) j];
        }
    public:
        void nextBlock() { ++blockCount; }

    private:
        const float* noiseSet = nullptr;
        double targetHz = 261.6, noteHz = 261.6, velGain = 1.0, dir = 1.0, tNote = 0.0, env = 0.0, fadeOut = 1.0, gain0 = 0.0;
        int stage = 0; bool ended = false;
        sk::Rng rng;
        std::array<float, kBlk> noiseBuf {}; std::uint32_t blockCount = 0, noiseFilled = 0xffffffffu;

        std::array<std::uint32_t, 2 * kP> ph {};
        std::array<std::array<float, kP>, 2> ampPrev {}, smooth {};
        std::array<BpState, kB> nb {}, cb {};
        std::array<float, kB> nbGain {}, cbGain {}, cbPow {};
        std::array<std::array<float, kB>, 2> bandSmooth {};
        std::array<Bp, kRes> rc {}; std::array<BpState, kRes> rs {}, rsL {}; std::array<float, kRes> resGain {}, resNorm {};
        double resHzSet = 0.0, resQSet = 0.0;
        std::array<double, 3> carPh {}, pgPh {};
        float pgGainPrev[2] = { 0, 0 };
        double s1L = 0, s2L = 0, s1R = 0, s2R = 0;
    };
}
