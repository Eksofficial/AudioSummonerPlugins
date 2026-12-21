#pragma once

// ASHES: the engine shell (plain C++). Two pages of sound (memory slots A and B, up to 30 s each, saved with the
// session; until you drop one, a built-in sound fills the page), each read by its own Analyzer a little every block;
// 16 voices (or one, gliding); a slow modulator; the painting (a gain over time and band); a peak limiter.

#include "AshesEngine.h"
#include "SkInstrument.h"
#include "SkSpatial.h"
#include <array>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace ash
{
    class Dsp
    {
    public:
        static constexpr int SLOTS = 2;
        static constexpr double kMaxSeconds = 30.0;
        enum Command { cmdPanic = 0 };
        enum Event { evMaskCell = 1, evMaskReset = 2, evAudition = 3, evAuditionOff = 4, evScrub = 5, evScrubOff = 6 };

        struct Pic
        {
            int version = -1, cols = 0;
            bool valid = false, ready = false, pagesReady = false, own = false;
            float progress = 0.0f, seconds = 0.0f, rootHz = 0.0f;
            std::array<std::uint8_t, kPicCols * kPicRows> spec {};
            std::array<std::uint8_t, kPicCols * kPicTrk * 2> trk {};
            std::array<std::uint8_t, kPicCols> loud {}, pitch {};
        };
        struct View
        {
            Pic pic[SLOTS];
            int method = 0, end = 0, maskVersion = 0, voicesOn = 0, analysing = -1;
            bool freeze = false;
            float blend = 0, start = 0, loopFrom = 0, loopTo = 1, level = 0, drift = 0, speed = 1;
            std::array<float, kVoices> vPos {}, vLevel {}; std::array<int, kVoices> vNote {}; std::array<bool, kVoices> vOn {};
            std::array<float, kPicTrk> liveF {}, liveA {};     // the newest note's loudest partials / resonators / bands
            std::array<std::uint8_t, kMaskCols * kB> mask {};
        };

        Dsp() { mask.fill (128); stagedMask.fill (128); }

        // Lock Randomness restarts from a clean copy: keep the sounds and their analysis, start the notes again.
        Dsp& operator= (const Dsp& o)
        {
            if (this == &o) return *this;
            for (auto& v : voices) v.active = false;
            heldStack = 0; lfoPh = 0.0; bend = 0.0; wheel = 0.0; lastMonoHz = 0.0;
            limiter.reset(); outPos = kBlk; lvl = 0.0;
            paramsValid = false;
            seedV = o.seedV;
            return *this;
        }
        Dsp (const Dsp&) = delete;

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            cap = (int) (kMaxSeconds * sr);
            mAudio.assign ((size_t) (SLOTS * cap), 0.0f);
            mMeta.assign ((size_t) (SLOTS * 3), 0.0f);
            for (int s = 0; s < SLOTS; ++s)
            {
                an[(size_t) s].prepare (sr);
                sound[(size_t) s].allocate (an[(size_t) s].framesFor (cap) + 2);
            }
            limiter.prepare (sr, 1.5, 120.0);
            ctx.sr = sr;
            for (int b = 0; b < kB; ++b)
            {
                bank[(size_t) b].set (bandCentre (b), 5.0, sr);
                // the rms of unit-variance noise through the band, measured (it differs from the formula near the top)
                BpState st; sk::Rng r; r.seed (77u + (unsigned) b); double e = 0.0; const int n = 16384;
                for (int i = 0; i < n + 2048; ++i) { const float y = st.run (bank[(size_t) b], (float) (r.bip() * 1.7320508)); if (i >= 2048) e += (double) y * y; }
                bankNorm[(size_t) b] = (float) (1.0 / std::sqrt (e / n + 1.0e-20));
            }
            blocksSincePrepare = 0;
            makeBuiltIns();
            // the built-in sounds are read now (prepare may take its time)
            for (int s = 0; s < SLOTS; ++s) { startSlot (s); an[(size_t) s].runAll (sound[(size_t) s]); }
            ctx.snd[0] = &sound[0]; ctx.snd[1] = &sound[1];
            ctx.sine = &sine; ctx.bands = &bank; ctx.bandNorm = &bankNorm; ctx.mask = mask.data();
            ctx.detune = &detune; ctx.pan = &pan;
            for (int k = 0; k < 4; ++k) ctx.noiseBands[k] = nBands[(size_t) k].data();
            regenerate (seedV);
            reset();
        }

        void reset()
        {
            for (auto& v : voices) v.active = false;
            heldStack = 0; limiter.reset(); outPos = kBlk; lfoPh = 0.0; lvl = 0.0; lastMonoHz = 0.0;
            outL.fill (0.0f); outR.fill (0.0f);
        }

        void regenerate (unsigned int seed)
        {
            seedV = seed;
            sk::Rng r; r.seed (seed * 2654435761u + 17u);
            for (int i = 0; i < kP; ++i) { detune[(size_t) i] = (float) r.bip(); pan[(size_t) i] = (float) r.bip(); }
            pan[0] = 0.0f; pan[1] = (float) (r.bip() * 0.3);
            for (int k = 0; k < 4; ++k) nRng[(size_t) k].seed (seed * 40503u + 101u * (unsigned) (k + 1));
        }

        int getLatencySamples() const { return limiter.latency(); }
        void setOutput (sk::OutMode m, double) { outMode = m; }

        void command (int c) { if (c == cmdPanic) for (auto& v : voices) if (v.active) v.kill(); }

        void event (int type, float a, float b, float c)
        {
            if (type == evMaskCell)
            {
                const int col = (int) a, band = (int) b;
                if (col >= 0 && col < kMaskCols && band >= 0 && band < kB) { mask[(size_t) (col * kB + band)] = (std::uint8_t) std::clamp ((int) std::lround (c * 128.0f), 0, 255); ++maskVersion; }
            }
            else if (type == evMaskReset) { mask.fill (128); ++maskVersion; }
            else if (type == evAudition) midiEvent (1, 1, (int) a, (int) b);
            else if (type == evAuditionOff) midiEvent (2, 1, (int) a, 0);
            else if (type == evScrub) { ctx.scrub = std::clamp ((double) a, 0.0, 1.0); }
            else if (type == evScrubOff) ctx.scrub = -1.0;
        }

        // ---- the painting, saved with the session
        std::string saveExtra() const
        {
            const auto& m = stagedPending.load (std::memory_order_acquire) ? stagedMask : mask;
            std::string s = "ashes1:"; s.reserve (8 + m.size() * 2);
            static const char* hx = "0123456789abcdef";
            for (auto v : m) { s += hx[v >> 4]; s += hx[v & 15]; }
            return s;
        }
        bool loadExtra (const std::string& s)
        {
            if (stagedPending.load (std::memory_order_acquire)) return false;
            if (s.rfind ("ashes1:", 0) != 0 || s.size() < 7 + stagedMask.size() * 2) { stagedMask.fill (128); stagedPending.store (true, std::memory_order_release); return true; }
            auto hv = [] (char ch) { return ch >= 'a' ? ch - 'a' + 10 : (ch >= 'A' ? ch - 'A' + 10 : ch - '0'); };
            for (size_t i = 0; i < stagedMask.size(); ++i) stagedMask[i] = (std::uint8_t) (hv (s[7 + i * 2]) * 16 + hv (s[8 + i * 2]));
            stagedPending.store (true, std::memory_order_release);
            return true;
        }

        // ---- the two pages of sound
        int memSlots() const { return SLOTS; }
        int memSlotCap() const { return cap; }
        std::vector<float>& memAudio() { return mAudio; }
        std::vector<float>& memMeta() { return mMeta; }
        void setCaptureAllowed (bool) {}
        void memorySwapped()
        {
            if ((int) mAudio.size() < SLOTS * cap || (int) mMeta.size() < SLOTS * 3)
            {
                mAudio.assign ((size_t) (SLOTS * cap), 0.0f);
                mMeta.assign ((size_t) (SLOTS * 3), 0.0f);
            }
            for (int s = 0; s < SLOTS; ++s)
            {
                const float* a = nullptr; int len = 0; const std::uint32_t pr = printOf (s, a, len);
                if (pr != sound[(size_t) s].print || ! sound[(size_t) s].valid)
                {
                    for (auto& v : voices) if (v.active) v.kill();
                    startSlot (s);
                    if (blocksSincePrepare == 0) an[(size_t) s].runAll (sound[(size_t) s]);   // still preparing: read it all now
                }
                else an[(size_t) s].repoint (a);
            }
        }
        bool hasOwn (int s) const { return mMeta.size() >= (size_t) (s * 3 + 1) && mMeta[(size_t) (s * 3)] >= 64.0f; }

        void setParams (const float* v)
        {
            if (stagedPending.load (std::memory_order_acquire)) { mask = stagedMask; stagedPending.store (false, std::memory_order_release); ++maskVersion; }
            bool same = paramsValid;
            if (same) for (int i = 0; i < kNumParams; ++i) if (v[i] != last[(size_t) i]) { same = false; break; }
            if (same) return;
            for (int i = 0; i < kNumParams; ++i) last[(size_t) i] = v[i];
            paramsValid = true;
            ctx.method = std::clamp ((int) std::lround (v[pMethod]), 0, kMethods - 1);
            ctx.blend = v[pBlend] / 100.0;
            ctx.start = v[pStart] / 100.0; ctx.speed = v[pSpeed] / 100.0; ctx.freeze = v[pFreeze] > 0.5f;
            ctx.end = std::clamp ((int) std::lround (v[pEnd]), 0, 3);
            ctx.loopFrom = v[pLoopFrom] / 100.0; ctx.loopTo = v[pLoopTo] / 100.0;
            ctx.autoRoot = v[pRootAuto] > 0.5f; ctx.rootNote = v[pRoot];
            basePitch = v[pPitch] + v[pFine] / 100.0;
            ctx.formantSemis = v[pFormant]; ctx.keepFormant = v[pKeepFormant] > 0.5f;
            ctx.partials = std::clamp ((int) std::lround (v[pPartials]), 4, kP);
            ctx.noise = v[pNoise] / 100.0; ctx.prism = v[pPrism] / 100.0; ctx.twins = v[pTwins] / 100.0;
            ctx.comb = v[pComb] / 100.0; ctx.combSpace = v[pCombSpace]; ctx.pluck = v[pPluck] / 100.0;
            ctx.blur = v[pBlur] / 100.0; ctx.choir = v[pChoir] / 100.0; ctx.thread = v[pThread] / 100.0;
            ctx.carrier = std::clamp ((int) std::lround (v[pCarrier]), 0, 3);
            ctx.cutoff = v[pCutoff]; ctx.reso = v[pReso] / 100.0; ctx.bright = v[pBright];
            ctx.attack = v[pAttack] / 1000.0; ctx.decay = v[pDecay] / 1000.0; ctx.sustain = v[pSustain] / 100.0; ctx.release = v[pRelease] / 1000.0;
            ctx.velocity = v[pVelocity] / 100.0; mono = v[pMono] > 0.5f; ctx.glide = v[pGlide] / 1000.0;
            driftTarget = std::clamp ((int) std::lround (v[pDriftTarget]), 0, 4); driftRate = v[pDriftRate]; driftDepth = v[pDriftDepth] / 100.0;
            ctx.paint = v[pPaint] / 100.0; ctx.stretch = v[pStretch] / 100.0; ctx.scatter = v[pScatter] / 100.0; ctx.likeness = v[pLikeness] / 100.0;
            outGain = sk::dbToLin (v[pOutput]);
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));
        }

        void midiEvent (int type, int, int d1, int d2)
        {
            using namespace sk::inst;
            if (type == noteOn && d2 > 0) noteOnNow (d1, d2);
            else if (type == noteOff || (type == noteOn && d2 == 0)) noteOffNow (d1);
            else if (type == allOff) { for (auto& v : voices) v.release(); heldStack = 0; }
            else if (type == cc && d1 == 1) wheel = d2 / 127.0;
            else if (type == cc && d1 == 64) { sustainPedal = d2 >= 64; if (! sustainPedal) for (int i = 0; i < kVoices; ++i) if (pedalHeld[(size_t) i]) { pedalHeld[(size_t) i] = false; if (voices[(size_t) i].active) voices[(size_t) i].release(); } }
            else if (type == bend) bend = (d1 - 8192) / 8192.0 * 2.0;
        }

        inline void process (double, double, double* out)
        {
            if (outPos >= kBlk) renderBlock();
            const double l = outL[(size_t) outPos], r = outR[(size_t) outPos];
            ++outPos;
            for (int c = 0; c < sk::MaxOut; ++c) out[c] = 0.0;
            out[0] = l; out[1] = r;   // front left and right in every layout; the other channels stay silent
            limiter.process (out, 2);
        }

        void fillView (View& v) const
        {
            for (int s = 0; s < SLOTS; ++s)
            {
                const Sound& so = sound[(size_t) s]; Pic& p = v.pic[s];
                p.valid = so.valid; p.ready = so.ready(); p.pagesReady = so.pagesReady; p.own = hasOwn (s);
                p.progress = (float) so.progress(); p.seconds = (float) so.seconds(); p.rootHz = (float) so.rootHz;
                if (p.version != so.version)
                {
                    p.version = so.version; p.cols = so.picCols;
                    std::copy (so.picSpec.begin(), so.picSpec.end(), p.spec.begin());
                    std::copy (so.picTrk.begin(), so.picTrk.end(), p.trk.begin());
                    std::copy (so.picLoud.begin(), so.picLoud.end(), p.loud.begin());
                    std::copy (so.picPitch.begin(), so.picPitch.end(), p.pitch.begin());
                }
            }
            v.method = ctx.method; v.end = ctx.end; v.freeze = ctx.freeze; v.blend = (float) ctx.blend; v.start = (float) ctx.start;
            v.loopFrom = (float) ctx.loopFrom; v.loopTo = (float) ctx.loopTo; v.speed = (float) ctx.speed;
            v.level = (float) std::min (1.0, lvl * 1.4); v.drift = (float) std::sin (lfoPh * kTwoPi);
            v.analysing = (! sound[0].ready() || ! sound[0].pagesReady) ? 0 : ((! sound[1].ready() || ! sound[1].pagesReady) ? 1 : -1);
            int on = 0; std::uint32_t newest = 0; int ni = -1;
            for (int i = 0; i < kVoices; ++i)
            {
                const auto& vo = voices[(size_t) i];
                v.vOn[(size_t) i] = vo.active; v.vPos[(size_t) i] = (float) std::clamp (vo.u + ctx.dPos, 0.0, 1.0);
                v.vLevel[(size_t) i] = (float) vo.level; v.vNote[(size_t) i] = vo.note;
                if (vo.active) { ++on; if (vo.age >= newest) { newest = vo.age; ni = i; } }
            }
            v.voicesOn = on;
            if (ni >= 0) for (int k = 0; k < kPicTrk; ++k) { v.liveF[(size_t) k] = voices[(size_t) ni].shownF[k]; v.liveA[(size_t) k] = voices[(size_t) ni].shownA[k]; }
            else v.liveA.fill (0.0f);
            if (v.maskVersion != maskVersion) { v.mask = mask; v.maskVersion = maskVersion; }
        }

        // tests
        const Sound& soundOf (int s) const { return sound[(size_t) s]; }
        bool analysisDone() const { return sound[0].ready() && sound[0].pagesReady && sound[1].ready() && sound[1].pagesReady; }
        void finishAnalysis() { for (int s = 0; s < SLOTS; ++s) an[(size_t) s].runAll (sound[(size_t) s]); }

    private:
        // the audio a slot plays: your sound, or the built-in one
        std::uint32_t printOf (int s, const float*& a, int& len) const
        {
            if (hasOwn (s)) { len = std::min (cap, (int) mMeta[(size_t) (s * 3)]); a = mAudio.data() + (size_t) s * (size_t) cap; }
            else { a = builtIn[(size_t) s].data(); len = (int) builtIn[(size_t) s].size(); }
            std::uint32_t h = 2166136261u ^ (std::uint32_t) len ^ (hasOwn (s) ? 0x5bd1e995u : 0u);
            const int step = std::max (1, len / 997);
            for (int i = 0; i < len; i += step) { std::uint32_t x; const float f = a[i]; std::memcpy (&x, &f, 4); h = (h ^ x) * 16777619u; }
            return h;
        }
        void startSlot (int s)
        {
            const float* a = nullptr; int len = 0; const std::uint32_t pr = printOf (s, a, len);
            an[(size_t) s].start (sound[(size_t) s], a, len, pr);
        }

        void noteOnNow (int note, int vel)
        {
            if (mono)
            {
                heldNotes[(size_t) (heldStack < 16 ? heldStack++ : 15)] = note;
                Voice& v = voices[0];
                const bool legato = v.active && v.held;
                const double from = v.active ? lastMonoHz : 0.0;
                v.start (ctx, note, vel, from, legato, seedV + (std::uint32_t) ++clock);
                v.age = clock; lastMonoHz = sk::inst::noteToHz (note);
                for (int i = 1; i < kVoices; ++i) if (voices[(size_t) i].active) voices[(size_t) i].kill();
                return;
            }
            int vi = -1;
            for (int i = 0; i < kVoices; ++i) if (! voices[(size_t) i].active) { vi = i; break; }
            if (vi < 0)
            {
                std::uint32_t oldest = 0xffffffffu;
                for (int i = 0; i < kVoices; ++i) { const auto& v = voices[(size_t) i]; const std::uint32_t a = v.age + (v.held ? 0x40000000u : 0u); if (a < oldest) { oldest = a; vi = i; } }
                voices[(size_t) vi].kill();
                voices[(size_t) vi].active = false;   // restart it at once (it fades in from zero, so no click)
            }
            voices[(size_t) vi].start (ctx, note, vel, 0.0, false, seedV + (std::uint32_t) ++clock);
            voices[(size_t) vi].age = clock;
            pedalHeld[(size_t) vi] = false;
        }
        void noteOffNow (int note)
        {
            if (mono)
            {
                int w = 0; for (int i = 0; i < heldStack; ++i) if (heldNotes[(size_t) i] != note) heldNotes[(size_t) w++] = heldNotes[(size_t) i];
                heldStack = w;
                Voice& v = voices[0];
                if (! v.active || v.note != note) return;
                if (heldStack > 0) { const int n2 = heldNotes[(size_t) (heldStack - 1)]; v.start (ctx, n2, 100, lastMonoHz, true, seedV); lastMonoHz = sk::inst::noteToHz (n2); }
                else if (sustainPedal) pedalHeld[0] = true; else v.release();
                return;
            }
            for (int i = 0; i < kVoices; ++i)
            {
                auto& v = voices[(size_t) i];
                if (v.active && v.held && v.note == note) { if (sustainPedal) pedalHeld[(size_t) i] = true; else v.release(); }
            }
        }

        void renderBlock()
        {
            ++blocksSincePrepare;
            // read a little more of a sound being analysed
            for (int s = 0; s < SLOTS; ++s) if (an[(size_t) s].step (sound[(size_t) s])) break;

            // the modulator
            lfoPh += driftRate * kBlk / sr; lfoPh -= std::floor (lfoPh);
            const double depth = std::min (1.0, driftDepth + wheel);
            const double val = std::sin (lfoPh * kTwoPi) * depth;
            ctx.dPos = ctx.dPitch = ctx.dFormant = ctx.dBlend = ctx.dCutoffOct = 0.0;
            switch (driftTarget)
            {
                case dtPosition: ctx.dPos = 0.5 * val; break;
                case dtPitch:    ctx.dPitch = 12.0 * val * std::abs (val); break;
                case dtFormant:  ctx.dFormant = 12.0 * val; break;
                case dtBlend:    ctx.dBlend = 0.5 * val; break;
                default:         ctx.dCutoffOct = 4.0 * val; break;
            }
            ctx.pitchSemis = basePitch + bend;

            outL.fill (0.0f); outR.fill (0.0f);
            bool any = false; for (auto& v : voices) any = any || v.active;
            if (any && (ctx.method == mGilded || ctx.method == mVoice))
                for (int k = 0; k < 4; ++k)
                {
                    std::array<float, kBlk> wn {};
                    for (auto& x : wn) x = (float) (nRng[(size_t) k].bip() * 1.7320508);
                    for (int b = 0; b < kB; ++b)
                    {
                        BpState& st = nState[(size_t) k][(size_t) b]; float* o = nBands[(size_t) k].data() + (size_t) b * kBlk;
                        for (int j = 0; j < kBlk; ++j) o[j] = st.run (bank[(size_t) b], wn[(size_t) j]);
                    }
                }
            for (int i = 0; i < kVoices; ++i) if (voices[(size_t) i].active) { voices[(size_t) i].nextBlock(); voices[(size_t) i].render (ctx, outL.data(), outR.data(), i); }
            double pk = 0.0;
            for (int i = 0; i < kBlk; ++i)
            {
                outL[(size_t) i] = (float) (outL[(size_t) i] * outGain); outR[(size_t) i] = (float) (outR[(size_t) i] * outGain);
                if (! std::isfinite (outL[(size_t) i]) || ! std::isfinite (outR[(size_t) i])) { outL[(size_t) i] = outR[(size_t) i] = 0.0f; }
                pk = std::max (pk, (double) std::abs (outL[(size_t) i]) + std::abs (outR[(size_t) i]));
            }
            lvl = std::max (lvl * 0.97, pk * 0.5);
            outPos = 0;
        }

        // two sounds to play before you drop your own: a voice singing its vowels, and a bell
        void makeBuiltIns()
        {
            const int n = (int) (3.2 * sr);
            auto& a = builtIn[0]; a.assign ((size_t) n, 0.0f);
            {
                // a glottal pulse through five moving formants (a - e - i - o - u), with breath
                struct F { double f[5]; };
                const F vow[5] = { { { 730, 1090, 2440, 3400, 4200 } }, { { 530, 1840, 2480, 3400, 4200 } }, { { 270, 2290, 3010, 3500, 4300 } },
                                   { { 570, 840, 2410, 3300, 4100 } }, { { 300, 870, 2240, 3200, 4000 } } };
                const double bw[5] = { 80, 100, 120, 180, 250 }, lv[5] = { 1.0, 0.6, 0.35, 0.2, 0.12 };
                double ph = 0.0, y1[5] = {}, y2[5] = {}; sk::Rng r; r.seed (4242u); double lp = 0.0;
                for (int i = 0; i < n; ++i)
                {
                    const double t = (double) i / sr, pos = std::min (3.999, t / 3.2 * 4.0);
                    const int k = (int) pos; const double fr = pos - k, sm = fr * fr * (3.0 - 2.0 * fr);
                    const double f0 = 146.8 * (1.0 + 0.012 * std::sin (kTwoPi * 5.2 * t) * std::min (1.0, t * 2.0)) * (1.0 - 0.03 * std::exp (-t * 6.0));
                    ph += f0 / sr; if (ph >= 1.0) ph -= 1.0;
                    const double glott = ph < 0.6 ? std::sin (3.141592653589793 * ph / 0.6) * std::sin (3.141592653589793 * ph / 0.6) : 0.0;
                    lp += (glott - lp) * 0.5;
                    const double src = (glott - lp) * 3.0 + r.bip() * 0.025;
                    double s = 0.0;
                    for (int fi = 0; fi < 5; ++fi)
                    {
                        const double f = vow[k].f[fi] + (vow[std::min (4, k + 1)].f[fi] - vow[k].f[fi]) * sm;
                        const double rr = std::exp (-3.141592653589793 * bw[fi] / sr), w = kTwoPi * f / sr;
                        const double y = (1.0 - rr) * src * 4.0 + 2.0 * rr * std::cos (w) * y1[fi] - rr * rr * y2[fi];
                        y2[fi] = y1[fi]; y1[fi] = y; s += y * lv[fi];
                    }
                    const double envA = std::min (1.0, t / 0.08) * std::min (1.0, (3.2 - t) / 0.25);
                    a[(size_t) i] = (float) (s * envA);
                }
                normalise (a, 0.7f);
            }
            auto& b = builtIn[1]; b.assign ((size_t) n, 0.0f);
            {
                const double ratios[9] = { 0.56, 0.92, 1.19, 1.71, 2.0, 2.74, 3.0, 3.76, 4.07 };
                const double amps[9] = { 0.9, 0.7, 1.0, 0.6, 0.55, 0.4, 0.35, 0.3, 0.25 };
                const double dec[9] = { 3.0, 2.4, 2.0, 1.4, 1.2, 0.9, 0.8, 0.6, 0.5 };
                for (int i = 0; i < n; ++i)
                {
                    const double t = (double) i / sr; double s = 0.0;
                    for (int k = 0; k < 9; ++k) s += amps[k] * std::exp (-t / dec[k] * 1.6) * std::sin (kTwoPi * 293.66 * ratios[k] * t + k);
                    b[(size_t) i] = (float) (s * std::min (1.0, t / 0.002));
                }
                normalise (b, 0.7f);
            }
        }
        static void normalise (std::vector<float>& x, float to)
        {
            float pk = 0.0f; for (auto v : x) pk = std::max (pk, std::abs (v));
            if (pk > 0.0f) for (auto& v : x) v *= to / pk;
        }

        double sr = 48000.0; int cap = 0;
        std::vector<float> mAudio, mMeta;
        std::array<std::vector<float>, SLOTS> builtIn;
        std::array<Analyzer, SLOTS> an;
        std::array<Sound, SLOTS> sound;
        std::array<Voice, kVoices> voices;
        std::array<bool, kVoices> pedalHeld {};
        std::array<int, 16> heldNotes {}; int heldStack = 0; bool sustainPedal = false;
        std::uint32_t clock = 0; unsigned int seedV = 1;
        SineTable sine;
        std::array<Bp, kB> bank {}; std::array<float, kB> bankNorm {};
        std::array<float, kP> detune {}, pan {};
        std::array<std::array<float, kB * kBlk>, 4> nBands {}; std::array<std::array<BpState, kB>, 4> nState {}; std::array<sk::Rng, 4> nRng {};
        std::array<std::uint8_t, kMaskCols * kB> mask {}, stagedMask {};
        std::atomic<bool> stagedPending { false }; int maskVersion = 1;   // set last by loadExtra (message thread), taken by setParams (audio thread)
        Ctx ctx;
        std::array<float, kNumParams> last {}; bool paramsValid = false;
        double basePitch = 0.0, bend = 0.0, wheel = 0.0, outGain = 1.0, lfoPh = 0.0, driftRate = 0.3, driftDepth = 0.0, lvl = 0.0, lastMonoHz = 0.0;
        int driftTarget = 0; bool mono = false;
        long long blocksSincePrepare = 0;
        sk::Limiter limiter; sk::OutMode outMode = sk::OutMode::stereo;
        std::array<float, kBlk> outL {}, outR {}; int outPos = kBlk;
    };
}
