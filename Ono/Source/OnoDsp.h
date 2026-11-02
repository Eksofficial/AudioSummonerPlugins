#pragma once

// ONO: playback shell around the voice engine (plain C++).
//
// The takes are rendered in the background by renderTakes() and stored in the
// engine's memory (slot 0: your performance, slots 1..8: the takes), so they
// come back with the session. This engine plays a take on command (audition),
// records your performance on ARM INPUT, and reports a scope for the editor.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "SkCapture.h"
#include "OnoParams.h"
#include <array>
#include <cmath>

namespace ono
{
    class Dsp
    {
    public:
        static constexpr int SLOTS = 1 + kMaxTakes;
        static constexpr double kMaxSeconds = 10.0;
        static constexpr int kScope = 96;

        struct View
        {
            float level = 0.0f, pos = 0.0f, seconds = 0.0f, recProgress = 0.0f;
            bool playing = false, armed = false, recording = false, hasSource = false;
            int playSlot = 0, captures = 0, memVersion = 0;
            std::array<float, kScope> scope {};
        };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            cap = (int) (kMaxSeconds * sr);
            mAudio.assign ((size_t) (SLOTS * cap), 0.0f);
            mMeta.assign ((size_t) (SLOTS * 3), 0.0f);
            capture.prepare (sr, 8.0);
            limiter.prepare (sr);
            spatial.prepare (sr);
            spatial.place (panC, 0.0, 0.0, 0.7071, 0.7071);
            dcC = sk::lpCoef (15.0, sr);
            scopeLen = std::max (1, (int) (0.012 * sr));
            reset();
        }

        void reset()
        {
            limiter.reset();
            capture.reset();
            playing = false; playPos = 0; playSlot = 0;
            dcS = 0.0; outLvl = 0.0; gainS = gainT = 1.0; ctl = 0;
            scopeAcc = 0.0; scopeCount = 0; scopeHead = 0;
            scopeBuf.fill (0.0f);
        }

        int getLatencySamples() const { return limiter.latency(); }
        void setOutput (sk::OutMode m, double lfe) { spatial.setLfe (lfe); if (m != spatial.mode()) spatial.setMode (m); }
        void regenerate (unsigned int) {}

        void command (int c)
        {
            if (c == cmdStop) playing = false;
            else if (c == cmdArm) capture.toggle();
            else if (c >= cmdTake0 && c < cmdTake0 + kMaxTakes) startPlay (1 + (c - cmdTake0));
        }

        // ---- stored sounds (saved with the session) ----
        int memSlots() const { return SLOTS; }
        int memSlotCap() const { return cap; }
        std::vector<float>& memAudio() { return mAudio; }
        std::vector<float>& memMeta() { return mMeta; }
        void setCaptureAllowed (bool b) { captureAllowed = b; }
        void memorySwapped()
        {
            if ((int) mAudio.size() < SLOTS * cap || (int) mMeta.size() < SLOTS * 3)
            {
                mAudio.assign ((size_t) (SLOTS * cap), 0.0f);
                mMeta.assign ((size_t) (SLOTS * 3), 0.0f);
            }
            playing = false;
            ++memVersion;
        }
        bool finished() const { return ! playing; }

        void setParams (const float* v)
        {
            gainT = sk::dbToLin ((double) v[pOutput]);
            limiter.setCeiling (sk::dbToLin ((double) v[pCeiling]));
        }

        inline void process (double inL, double inR, double* out)
        {
            // ARM INPUT: the next thing you play on the track becomes your performance (slot 0)
            const double liveMono = 0.5 * (inL + inR);
            if ((capture.armed || capture.recording) && capture.process (liveMono, captureAllowed, mAudio.data(), mMeta.data(), cap))
                ++memVersion;

            double x = 0.0;
            if (playing)
            {
                const int len = std::min (cap, (int) mMeta[(size_t) playSlot * 3]);
                if (playPos < len) x = mAudio[(size_t) playSlot * (size_t) cap + (size_t) playPos++];
                else playing = false;
            }
            gainS += (gainT - gainS) * 0.002;
            x *= gainS;
            dcS = dcC * dcS + (1.0 - dcC) * x;
            x -= dcS;

            spatial.begin (bus);
            bus.add (x, panC);
            spatial.render (bus, out);
            limiter.process (out, spatial.outputs());
            const double ol = std::abs (out[0]) + std::abs (out[1]);
            outLvl = std::max (outLvl * 0.9997, ol * 0.5);

            scopeAcc = std::max (scopeAcc, std::abs (out[0]) + std::abs (out[1]));
            if (++scopeCount >= scopeLen)
            {
                scopeBuf[(size_t) scopeHead] = (float) std::min (1.0, scopeAcc * 0.5);
                scopeHead = (scopeHead + 1) % kScope;
                scopeAcc = 0.0; scopeCount = 0;
            }
        }

        void fillView (View& v) const
        {
            v.level = (float) std::min (1.0, outLvl * 1.4);
            v.playing = playing; v.playSlot = playSlot;
            const int len = (int) mMeta[(size_t) std::clamp (playSlot, 0, SLOTS - 1) * 3];
            v.pos = (playing && len > 0) ? (float) playPos / (float) len : 0.0f;
            v.armed = capture.armed; v.recording = capture.recording;
            v.hasSource = mMeta.size() >= 3 && mMeta[0] >= 64.0f;
            v.captures = capture.captures; v.memVersion = memVersion;
            v.recProgress = capture.progress();
            v.seconds = mMeta.size() >= 3 ? (float) (mMeta[0] / sr) : 0.0f;
            for (int i = 0; i < kScope; ++i) v.scope[(size_t) i] = scopeBuf[(size_t) ((scopeHead + i) % kScope)];
        }

    private:
        void startPlay (int slot)
        {
            if (slot < 0 || slot >= SLOTS || mMeta.size() < (size_t) SLOTS * 3 || mMeta[(size_t) slot * 3] < 64.0f) return;
            playSlot = slot; playPos = 0; playing = true;
        }

        double sr = 48000.0, dcC = 0.999, dcS = 0.0, gainS = 1.0, gainT = 1.0, outLvl = 0.0, scopeAcc = 0.0;
        int cap = 480000, ctl = 0, scopeLen = 576, scopeCount = 0, scopeHead = 0;
        bool captureAllowed = true, playing = false;
        int playPos = 0, playSlot = 0, memVersion = 0;
        std::vector<float> mAudio, mMeta;
        std::array<float, kScope> scopeBuf {};
        sk::Capture capture;
        sk::Limiter limiter;
        sk::Spatial spatial;
        sk::Bus bus;
        sk::Pan panC;
    };
}
