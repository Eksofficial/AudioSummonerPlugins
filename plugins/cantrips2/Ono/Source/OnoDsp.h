#pragma once

// ONO: playback shell around the voice engine (plain C++).
//
// The takes are rendered in the background by renderTakes() and stored in the
// engine's memory (slot 0: your performance, slots 1..8: the takes), so they
// come back with the session. This engine plays a take on command (audition),
// records your performance on ARM INPUT, and reports a scope for the editor.
//
// Slot 0 holds up to eight grunts one after another, with silence between them (splitGrunts() finds them again, so an
// older session's single sound is simply one grunt). Each ARM INPUT adds one and stays armed for the next until you
// have been quiet for a while. In Retro (Ono 1) a new performance replaces the old one, as it always did.
// The last slot (LINE) is the line you spoke for TALK: one recording, in a place of its own, so it and the grunts both stay.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "SkCapture.h"
#include "OnoParams.h"
#include "OnoTalk.h"
#include <array>
#include <cmath>

namespace ono
{
    class Dsp
    {
    public:
        static constexpr int SLOTS = 2 + kMaxTakes, LINE = 1 + kMaxTakes;
        static constexpr double kMaxSeconds = 10.0;
        static constexpr int kScope = 96;

        struct View
        {
            float level = 0.0f, pos = 0.0f, seconds = 0.0f, lineSeconds = 0.0f, recProgress = 0.0f;
            bool playing = false, armed = false, recording = false, hasSource = false, hasLine = false, more = false;   // more: still armed for another grunt
            int playSlot = 0, captures = 0, memVersion = 0, grunts = 0;
            std::array<float, kScope> scope {};
        };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            cap = (int) (kMaxSeconds * sr);
            mAudio.assign ((size_t) (SLOTS * cap), 0.0f);
            mMeta.assign ((size_t) (SLOTS * 3), 0.0f);
            capture.prepare (sr, 8.0); capture.setTidy (true);
            cBuf.assign ((size_t) (8.2 * sr), 0.0f);
            more = 0; grunts = 0;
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
            capture.reset(); more = 0;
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
            else if (c == cmdArm) { capture.toggle(); more = 0; }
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
            countGrunts();
            ++memVersion;
        }
        bool finished() const { return ! playing; }

        void setParams (const float* v)
        {
            gainT = sk::dbToLin ((double) v[pOutput]);
            retro = v[pRetro] > 0.5f;
            talking = (int) (v[pSound] + 0.5f) == kTalk;
            limiter.setCeiling (sk::dbToLin ((double) v[pCeiling]));
        }

        inline void process (double inL, double inR, double* out)
        {
            // ARM INPUT: the next thing you play on the track becomes your performance (slot 0)
            const double liveMono = 0.5 * (inL + inR);
            if (capture.process (liveMono, captureAllowed, cBuf.data(), cMeta.data(), (int) cBuf.size())) keepGrunt();
            else if (more > 0 && ! capture.recording && --more == 0 && capture.armed) capture.toggle();   // quiet for a while: that was all of them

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
            const float line = mMeta.size() >= (size_t) SLOTS * 3 ? mMeta[(size_t) LINE * 3] : 0.0f;
            v.hasLine = line >= 64.0f; v.lineSeconds = (float) (line / sr);
            v.captures = captures; v.memVersion = memVersion;
            v.grunts = grunts; v.more = more > 0;
            v.recProgress = capture.progress();
            v.seconds = mMeta.size() >= 3 ? (float) (mMeta[0] / sr) : 0.0f;
            for (int i = 0; i < kScope; ++i) v.scope[(size_t) i] = scopeBuf[(size_t) ((scopeHead + i) % kScope)];
        }

    private:
        static constexpr double kGap = 0.3, kWait = 2.5;   // seconds: between two grunts; armed for another after the last one

        void countGrunts()
        {
            Grunt g[kMaxGrunts];
            grunts = mMeta.size() >= 3 && mMeta[2] > 0.5f ? splitGrunts (mAudio.data(), std::min (cap, (int) mMeta[0]), sr, g) : 0;
        }

        // The recording that just ended becomes the line (Talk) or the performance (Retro), or joins the grunts already there.
        void keepGrunt()
        {
            const int n = std::min ({ cap, (int) cBuf.size(), (int) cMeta[0] });
            if (talking)
            {
                if (capture.armed) return;   // (a lone blip: the line is still to come)
                std::copy (cBuf.begin(), cBuf.begin() + n, mAudio.begin() + (long) LINE * cap);
                mMeta[(size_t) LINE * 3] = (float) n; mMeta[(size_t) LINE * 3 + 1] = cMeta[1]; mMeta[(size_t) LINE * 3 + 2] = 1.0f;
                more = 0; ++captures; ++memVersion;
                return;
            }
            if (retro)
            {
                std::copy (cBuf.begin(), cBuf.begin() + n, mAudio.begin());
                mMeta[0] = (float) n; mMeta[1] = cMeta[1]; mMeta[2] = 1.0f;
                countGrunts();
                ++captures; ++memVersion;
                return;
            }
            if (capture.armed) return;   // a lone quiet blip: the capture itself waits for the sound that was meant
            Grunt g[kMaxGrunts];
            if (splitGrunts (cBuf.data(), n, sr, g) == 0) return;
            int len = mMeta[2] > 0.5f ? std::min (cap, (int) mMeta[0]) : 0;
            const int have = len > 0 ? splitGrunts (mAudio.data(), len, sr, g) : 0, gap = (int) (kGap * sr);
            // full: the oldest make room
            int drop = std::max (0, have - (kMaxGrunts - 1));
            while (drop < have && len - g[drop].start + gap + n > cap) ++drop;
            if (drop >= have) len = 0;
            else if (drop > 0)
            {
                std::copy (mAudio.begin() + g[drop].start, mAudio.begin() + len, mAudio.begin());
                len -= g[drop].start;
            }
            if (len > 0)
            {
                const int z = std::min (gap, cap - len);
                std::fill (mAudio.begin() + len, mAudio.begin() + len + z, 0.0f);
                len += z;
            }
            const int m = std::min (n, cap - len);
            const float gain = 0.8f / std::max (1.0e-4f, cMeta[1]);   // a quiet grunt beside a loud one still counts
            for (int i = 0; i < m; ++i) mAudio[(size_t) (len + i)] = cBuf[(size_t) i] * gain;
            mMeta[0] = (float) (len + m); mMeta[1] = 0.8f; mMeta[2] = 1.0f;
            countGrunts();
            ++captures; ++memVersion;
            if (grunts < kMaxGrunts && len + m + gap < cap) { capture.toggle(); more = (int) (kWait * sr); }
        }

        void startPlay (int slot)
        {
            if (slot < 1 || slot > kMaxTakes || mMeta.size() < (size_t) SLOTS * 3 || mMeta[(size_t) slot * 3] < 64.0f) return;
            playSlot = slot; playPos = 0; playing = true;
        }

        double sr = 48000.0, dcC = 0.999, dcS = 0.0, gainS = 1.0, gainT = 1.0, outLvl = 0.0, scopeAcc = 0.0;
        int cap = 480000, ctl = 0, scopeLen = 576, scopeCount = 0, scopeHead = 0;
        bool captureAllowed = true, playing = false, retro = false, talking = false;
        int more = 0, grunts = 0, captures = 0;
        std::vector<float> cBuf;
        std::array<float, 3> cMeta {};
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
