#pragma once

// SkOutStage.h - the output stage shared by the own-code standalone plugins
// (Masonry, Pan71, Hollow). Plain C++ (no JUCE), so it is tested offline.
//
// Takes the engine's 8 outputs (kit order L R C LFE Ls Rs Lsr Rsr) and the dry
// input, applies the Mix law and the output trim, and writes the host's bus:
//   - 8 outputs: processor order L R C LFE Lb Rb Ls Rs (rears -> Lb Rb, sides -> Ls Rs)
//   - 4 outputs: quad L R Ls Rs (the centre folds into L and R, no LFE; sides and rears share the surrounds)
//   - 6 outputs: 5.1, L R C LFE Ls Rs (sides and rears share the surrounds at -3 dB)
//   - headphone preview (always on 2 outputs, or by switch): the 8 speakers rendered
//     binaurally to outputs 1 and 2, the rest silent.
//   - 2 outputs without the preview (opt-in, stereoMode 1 or 2): the dry sound untouched on L and R, and the
//     wet either binaural (1) or folded to a stereo pair of loudspeakers (2).
// Opt-in (a caller that passes `extra`): the host's own input channels 3 and up stay in the track, as dry sound.
// Mix law: wet = min(1, 2 m), dry = min(1, 2 (1 - m)) for m = Mix / 100, so 50 % is both
// at full level. Mix and trim glide linearly over 20 ms.

#include <algorithm>
#include <array>
#include <cmath>
#include "SkSpatial.h"

namespace sk::sa
{
    // A linear ramp with the exact behaviour of juce::SmoothedValue<float, Linear>.
    struct Ramp
    {
        float cur = 0.0f, target = 0.0f, step = 0.0f;
        int steps = 0, count = 0;

        void reset (double fs, double seconds)  { steps = (int) std::floor (seconds * fs); setNow (target); }
        void setNow (float v)                   { cur = target = v; count = 0; }
        void setTarget (float v)
        {
            if (v == target) return;
            if (steps <= 0) { setNow (v); return; }
            target = v;
            count = steps;
            step = (target - cur) / (float) count;
        }
        float next()
        {
            if (count <= 0) return target;
            --count;
            if (count > 0) cur += step; else cur = target;
            return cur;
        }
    };

    inline float mixWet (float mixPct)   { return std::min (1.0f, 2.0f * (mixPct * 0.01f)); }
    inline float mixDry (float mixPct)   { return std::min (1.0f, 2.0f * (1.0f - mixPct * 0.01f)); }
    inline float dbToGain (float db)     { return db > -100.0f ? std::pow (10.0f, db * 0.05f) : 0.0f; }   // as juce::Decibels

    // What each channel of an n-channel host input is, as an index into the processor order L R C LFE Lb Rb Ls Rs (JUCE's channel order for the layout).
    inline int inputRole (int n, int c)
    {
        static const int r1[] = { 0 }, r3[] = { 0, 1, 2 }, r4[] = { 0, 1, 6, 7 }, r5[] = { 0, 1, 2, 6, 7 }, r6[] = { 0, 1, 2, 3, 6, 7 }, r7[] = { 0, 1, 2, 6, 7, 4, 5 };
        switch (n) { case 1: return r1[0]; case 3: return r3[c]; case 4: return r4[c]; case 5: return r5[c]; case 6: return r6[c]; case 7: return r7[c]; default: return c; }
    }

    // One sample frame of an n-channel input folded to L and R for an engine that takes a stereo source: centre and surrounds at -3 dB, no LFE.
    inline void foldInput (const float* const* in, int n, int i, float& l, float& r)
    {
        l = in[0][i]; r = in[1][i];
        for (int c = 2; c < n; ++c)
        {
            const float x = in[c][i] * 0.70710678f;
            switch (inputRole (n, c)) { case 2: l += x; r += x; break; case 4: case 6: l += x; break; case 5: case 7: r += x; break; default: break; }
        }
    }

    class OutputStage
    {
    public:
        static constexpr int numOut = 8;

        // Headphone preview: each speaker where it stands, 2 m away (processor order L R C LFE Lb Rb Ls Rs).
        void prepare (double sampleRate, float mixPct, float trimDb)
        {
            fs = sampleRate > 0.0 ? sampleRate : 44100.0;
            const double az[numOut] = { -30.0, 30.0, 0.0, 0.0, -150.0, 150.0, -90.0, 90.0 };
            for (int i = 0; i < numOut; ++i)
            {
                bin[(size_t) i].prepare (fs);
                bin[(size_t) i].set (az[i] * 3.14159265358979323846 / 180.0, 0.0, 2.0);
            }
            for (auto* r : { &wet, &dry, &out }) r->reset (fs, 0.02);
            wet.setNow (mixWet (mixPct));
            dry.setNow (mixDry (mixPct));
            out.setNow (dbToGain (trimDb));
            viewSet = false; viewG = 1.0f; viewStep = 1.0f / (float) std::max (1.0, 0.01 * fs);
        }

        // once per block, before render
        void setTargets (float mixPct, float trimDb)
        {
            wet.setTarget (mixWet (mixPct));
            dry.setTarget (mixDry (mixPct));
            out.setTarget (dbToGain (trimDb));
        }

        // eng: the engine's 8 outputs (kit order), n samples from index 0.
        // dryL / dryR: the dry input for those samples (dryR may equal dryL); dryGain scales it
        // (1 for stereo, 0.7071 for a mono source spread to L and R).
        // extra / inCh (optional): copies of all the host's input channels; the third and up are added to the output as dry sound
        // (index for index when the track has the same layout on both sides, by speaker otherwise).
        // ch: the host's output channels (outCh of them, at least 2), written from index `offset`.
        void render (const float* const* eng, const float* dryL, const float* dryR, float dryGain,
                     float* const* ch, int outCh, bool preview, int offset, int n,
                     const float* const* extra = nullptr, int inCh = 0)
        {
            const int nx = extra != nullptr ? std::min (inCh, (int) numOut) : 0;
            // the preview or the stereo way was switched: the output dips to silence over 10 ms, changes there, and comes back (it clicked)
            const bool wantPreview = preview;
            const int wantMode = outCh == 2 ? stereoMode : 0;
            if (! viewSet) { viewSet = true; nowPreview = wantPreview; nowMode = wantMode; }
            preview = nowPreview;
            bool sameLayout = nx > 2 && nx == outCh && ! preview;
            bool cleanDry = outCh == 2 && ! preview;   // the dry sound never passes the head model or a fold
            for (int k = 0; k < n; ++k)
            {
                const float w = wet.next(), d = dry.next(); float og = out.next();
                if (nowPreview != wantPreview || nowMode != wantMode)
                {
                    viewG -= viewStep;
                    if (viewG <= 0.0f)
                    {
                        viewG = 0.0f; preview = nowPreview = wantPreview; nowMode = wantMode;
                        sameLayout = nx > 2 && nx == outCh && ! preview; cleanDry = outCh == 2 && ! preview;
                    }
                }
                else if (viewG < 1.0f) viewG = std::min (1.0f, viewG + viewStep);
                if (viewG < 1.0f) og *= viewG;

                // kit order L R C LFE Ls Rs Lsr Rsr -> processor order L R C LFE Lb Rb Ls Rs
                float y[numOut] = { eng[0][k], eng[1][k], eng[2][k], eng[3][k],
                                    eng[6][k], eng[7][k], eng[4][k], eng[5][k] };
                for (int i = 0; i < numOut; ++i) y[i] *= w;
                if (! cleanDry)
                {
                    y[0] += d * dryGain * dryL[k];   // dry: the input to the front L / R
                    y[1] += d * dryGain * dryR[k];
                }
                for (int i = 0; i < numOut; ++i) y[i] *= og;
                if (nx > 2 && ! sameLayout && ! cleanDry)
                    for (int c = 2; c < nx; ++c) y[inputRole (nx, c)] += d * og * extra[c][k];

                const int o = offset + k;
                if (preview)
                {
                    double l = 0.0, r = 0.0;
                    for (int i = 0; i < numOut; ++i)
                    {
                        if (i == 3) { l += y[i] * 0.7071; r += y[i] * 0.7071; continue; }   // LFE: both ears
                        bin[(size_t) i].process ((double) y[i], 1.0, l, r);
                    }
                    ch[0][o] = ceiling ((float) (l * 0.5));
                    ch[1][o] = ceiling ((float) (r * 0.5));
                    for (int c = 2; c < outCh; ++c) ch[c][o] = 0.0f;
                    continue;
                }
                if (cleanDry)
                {
                    float xl = dryL[k], xr = dryR[k];
                    if (nx > 2) foldInput (extra, nx, k, xl, xr);
                    double l = 0.0, r = 0.0;
                    if (nowMode == 2)
                    {
                        l = y[0] + 0.70710678f * (y[2] + y[4] + y[6]);
                        r = y[1] + 0.70710678f * (y[2] + y[5] + y[7]);
                    }
                    else
                    {
                        for (int i = 0; i < numOut; ++i)
                        {
                            if (i == 3) { l += y[i] * 0.7071; r += y[i] * 0.7071; continue; }
                            bin[(size_t) i].process ((double) y[i], 1.0, l, r);
                        }
                        l *= 0.70710678; r *= 0.70710678;   // two ears share the power of the ring
                    }
                    const float dg = d * dryGain * og;
                    ch[0][o] = dg * xl + (float) l;
                    ch[1][o] = dg * xr + (float) r;
                }
                else if (outCh == 6)
                {
                    ch[0][o] = y[0]; ch[1][o] = y[1]; ch[2][o] = y[2]; ch[3][o] = y[3];
                    ch[4][o] = (y[6] + y[4]) * 0.7071f;
                    ch[5][o] = (y[7] + y[5]) * 0.7071f;
                }
                else if (outCh == 4)
                {
                    // quad L R Ls Rs: the centre folds into L and R, the LFE is dropped, sides and rears share the surrounds
                    ch[0][o] = y[0] + y[2] * 0.7071f; ch[1][o] = y[1] + y[2] * 0.7071f;
                    ch[2][o] = (y[6] + y[4]) * 0.7071f;
                    ch[3][o] = (y[7] + y[5]) * 0.7071f;
                }
                else
                    for (int i = 0; i < numOut; ++i) ch[i][o] = y[i];
                if (sameLayout)
                    for (int c = 2; c < outCh; ++c) ch[c][o] += d * og * extra[c][k];
                if (softCeiling)
                    for (int c = 0; c < outCh; ++c) ch[c][o] = ceiling (ch[c][o]);
            }
        }

    public:
        bool softCeiling = false;   // set by a plugin that wants its output kept under 0 dBFS (Masonry, Hollow): on the final outputs, after any fold
        int stereoMode = 1;         // a 2-output track with preview = false: 1 = dry untouched + binaural wet, 2 = dry untouched + the wet folded for loudspeakers
    private:
        // identity under 0.9, a smooth knee to 1.0 above (2026-12-14: the wet tail of a big room could pass +10 dBFS)
        float ceiling (float x) const
        {
            const float a = std::abs (x);
            return softCeiling && a > 0.9f ? std::copysign (0.9f + 0.1f * std::tanh ((a - 0.9f) * 10.0f), x) : x;
        }

        double fs = 44100.0;
        bool viewSet = false, nowPreview = false;   // what is heard now (changes in the dip)
        int nowMode = 0;
        float viewG = 1.0f, viewStep = 0.002f;
        std::array<sk::BinObj, numOut> bin;
        Ramp wet, dry, out;
    };
}
