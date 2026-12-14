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
        // ch: the host's output channels (outCh of them, at least 2), written from index `offset`.
        void render (const float* const* eng, const float* dryL, const float* dryR, float dryGain,
                     float* const* ch, int outCh, bool preview, int offset, int n)
        {
            for (int k = 0; k < n; ++k)
            {
                const float w = wet.next(), d = dry.next(), og = out.next();

                // kit order L R C LFE Ls Rs Lsr Rsr -> processor order L R C LFE Lb Rb Ls Rs
                float y[numOut] = { eng[0][k], eng[1][k], eng[2][k], eng[3][k],
                                    eng[6][k], eng[7][k], eng[4][k], eng[5][k] };
                for (int i = 0; i < numOut; ++i) y[i] *= w;
                y[0] += d * dryGain * dryL[k];   // dry: the input to the front L / R
                y[1] += d * dryGain * dryR[k];
                for (int i = 0; i < numOut; ++i) y[i] *= og;
                if (softCeiling)   // opt-in: identity under 0.9, a smooth knee to 1.0 above (2026-12-14: the wet tail of a big room could pass +10 dBFS)
                    for (int i = 0; i < numOut; ++i)
                    {
                        const float a = std::abs (y[i]);
                        if (a > 0.9f) y[i] = std::copysign (0.9f + 0.1f * std::tanh ((a - 0.9f) * 10.0f), y[i]);
                    }

                const int o = offset + k;
                if (preview)
                {
                    double l = 0.0, r = 0.0;
                    for (int i = 0; i < numOut; ++i)
                    {
                        if (i == 3) { l += y[i] * 0.7071; r += y[i] * 0.7071; continue; }   // LFE: both ears
                        bin[(size_t) i].process ((double) y[i], 1.0, l, r);
                    }
                    ch[0][o] = (float) (l * 0.5);
                    ch[1][o] = (float) (r * 0.5);
                    for (int c = 2; c < outCh; ++c) ch[c][o] = 0.0f;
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
            }
        }

    public:
        bool softCeiling = false;   // set by a plugin that wants its output kept under 0 dBFS (Masonry, Hollow)
    private:
        double fs = 44100.0;
        std::array<sk::BinObj, numOut> bin;
        Ramp wet, dry, out;
    };
}
