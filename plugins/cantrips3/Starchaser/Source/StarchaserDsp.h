#pragma once

// Starchaser DSP (plain C++): an ambience bed built from your own one-shots, scattered over a day.
//
// It never makes a sound of its own. Eight slots hold your recordings (a bird, a drip, a creak, a distant bell, a gust...).
// Each slot has a Habit (when in the day it likes to happen: dawn, midday, dusk, night...), a Rate (how many times a minute
// at its busiest hour) and a Level. The bed is Day Length seconds long and lays Span hours (from Start Hour) over that time.
// A schedule of events is worked out from the seed (one random stream per slot, so changing one slot leaves the others where
// they were): an inhomogeneous Poisson process (Habit x Rate x Density), a shortest Spacing between single events of one
// sound, Flurries (a few more of the same, close together, drifting across the stereo field), a random pitch (Pitch Spread),
// level (Level Variation), place (Width) and distance (far ones are quieter, darker and wetter, in a small room).
// Stars you place on the sky are always played, at the pitch you put them at.
//
// One sample at a time (Bed::next), so AUDITION on the track and the file the editor renders are the same code.
// With Loop on the bed has no seam: the file is exactly Day Length long and what rings past the end carries over to the start.
// No allocation in process() (the schedule is rebuilt into fixed arrays).

#include "SkDsp.h"
#include "SkCapture.h"
#include "SkSpatial.h"
#include "StarchaserParams.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace stc
{
    constexpr double kMaxSeconds = 10.0;                // the longest recording a slot keeps
    constexpr int kMaxStars = 64, kPerSlot = 1000, kMaxEvents = kSlots * kPerSlot + kMaxStars, kVoices = 64, kDots = 480;

    inline double habitAt (int h, double hour)
    {
        auto circ = [] (double a, double b) { const double d = std::fabs (a - b); return std::min (d, 24.0 - d); };
        auto g = [&] (double c, double sd) { const double d = circ (hour, c); return std::exp (-0.5 * d * d / (sd * sd)); };
        switch (h)
        {
            case 0:  return 1.0;
            case 1:  return g (5.8, 1.1);
            case 2:  return g (8.5, 1.8);
            case 3:  return g (12.5, 2.2);
            case 4:  return g (15.5, 2.0);
            case 5:  return g (18.8, 1.2);
            case 6:  return g (1.0, 3.0);
            case 7:  { const double x = (hour - 6.0) / 12.0; return (x > 0.0 && x < 1.0) ? std::sin (3.14159265358979 * x) : 0.0; }
            case 8:  return std::max (g (5.8, 1.0), g (18.8, 1.0));
            default: return g (0.0, 1.8);
        }
    }

    struct Star { float t = 0.0f; int slot = 0; float st = 0.0f; };       // t: how far along the bed (0..1)

    struct Event { int64_t start = 0; int slot = 0; float st = 0.0f, gain = 1.0f, pan = 0.0f, lp = 18000.0f, wet = 0.0f; bool star = false; };

    struct Settings
    {
        double length = 90.0, start = 0.0, span = 24.0, density = 1.0, clump = 0.25, gap = 0.7, spread = 2.0, vary = 0.4, width = 0.7, depth = 0.5, room = 0.25;
        bool loop = true;
        unsigned seed = 7;
        int habit[kSlots] {};
        double rate[kSlots] {}, level[kSlots] {};
        double outG = 1.0, dry = 1.0;

        static Settings from (const float* p)
        {
            Settings s;
            s.length = p[pLength]; s.start = p[pStart]; s.span = std::max (1.0f, p[pSpan]);
            s.density = p[pDensity] * 0.01; s.clump = p[pClump] * 0.01; s.gap = p[pGap] * 0.001; s.spread = p[pSpread]; s.vary = p[pVary] * 0.01;
            s.width = p[pWidth] * 0.01; s.depth = p[pDepth] * 0.01; s.room = p[pRoom] * 0.01; s.loop = p[pLoop] > 0.5f;
            s.seed = (unsigned) std::max (0.0f, p[pSeed]);
            for (int i = 0; i < kSlots; ++i)
            {
                s.habit[i] = std::max (0, std::min (9, (int) std::lround (p[pHabit0 + i])));
                s.rate[i] = p[pRate0 + i]; s.level[i] = sk::dbToLin (p[pLvl0 + i]);
            }
            s.outG = sk::dbToLin (p[pOutput]); s.dry = p[pDry] * 0.01;
            return s;
        }
    };

    struct Rnd
    {
        uint32_t s = 1u;
        void seed (uint32_t a) { s = a * 2654435761u + 0x9e3779b9u; if (s == 0) s = 1; for (int i = 0; i < 4; ++i) next(); }
        uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
        double uni() { return (double) (next() >> 8) * (1.0 / 16777216.0); }
    };

    // The schedule: every event of the bed, sorted by start. Fixed arrays, no allocation. Returns how many.
    inline int buildEvents (const Settings& st, const int* slotLen, double sr, const Star* stars, int nStars, Event* out)
    {
        int n = 0;
        const double Ls = std::max (1.0, st.length);
        for (int s = 0; s < kSlots; ++s)
        {
            if (slotLen[s] < 256 || st.rate[s] <= 0.0 || st.density <= 0.0) continue;
            Rnd r; r.seed (st.seed * 7919u + (uint32_t) s * 104729u + 13u);
            const double lamMax = st.rate[s] / 60.0 * st.density;
            double t = 0.0, lastT = -1.0e9;
            int count = 0;
            auto make = [&] (double at, double stBase, double gainK, double panBase, bool flurry)
            {
                if (at < 0.0) return;
                if (at >= Ls) { if (st.loop) at = std::fmod (at, Ls); else return; }
                if (n >= kMaxEvents - kMaxStars || count >= kPerSlot) return;
                Event e;
                e.start = (int64_t) (at * sr); e.slot = s;
                e.st = (float) std::max (-24.0, std::min (24.0, stBase + (flurry ? 0.0 : st.spread * (r.uni() + r.uni() - 1.0))));
                const double d = std::pow (r.uni(), 1.6) * st.depth;
                e.gain = (float) (st.level[s] * gainK * sk::dbToLin (-12.0 * st.vary * r.uni()) * (1.0 - 0.55 * d));
                e.lp = (float) (18000.0 * std::pow (2500.0 / 18000.0, d));
                e.wet = (float) (st.room * (0.25 + 0.75 * d));
                e.pan = (float) std::max (-1.0, std::min (1.0, panBase + (flurry ? 0.0 : st.width * (2.0 * r.uni() - 1.0))));
                out[n++] = e; ++count;
            };
            while (true)
            {
                t += -std::log (1.0 - r.uni()) / lamMax;
                if (t >= Ls) break;
                const double hour = std::fmod (st.start + st.span * t / Ls, 24.0);
                if (r.uni() > habitAt (st.habit[s], hour)) continue;
                if (t - lastT < st.gap) continue;
                lastT = t;
                // a flurry: the first one is placed like any other; the rest follow it, drifting
                const double firstSt = st.spread * (r.uni() + r.uni() - 1.0);
                const double firstPan = st.width * (2.0 * r.uni() - 1.0);
                make (t, firstSt, 1.0, firstPan, true);
                if (r.uni() < st.clump)
                {
                    const int extra = 1 + (int) (r.uni() * 4.0);
                    const double dir = r.uni() < 0.5 ? -1.0 : 1.0, dSt = (r.uni() - 0.5) * 2.0 * std::min (3.0, 0.4 + st.spread * 0.4), dPan = dir * (0.08 + 0.2 * r.uni()) * st.width;
                    double tt = t, curSt = firstSt, curPan = firstPan, k = 1.0;
                    for (int j = 0; j < extra; ++j)
                    {
                        tt += 0.12 + 0.9 * r.uni();
                        curSt += dSt; curPan = std::max (-1.0, std::min (1.0, curPan + dPan)); k *= 0.82;
                        make (tt, curSt, k, curPan, true);
                    }
                }
            }
        }
        // the stars you placed
        for (int i = 0; i < nStars && i < kMaxStars; ++i)
        {
            const Star& s = stars[i];
            if (s.slot < 0 || s.slot >= kSlots || slotLen[s.slot] < 256) continue;
            Rnd r; r.seed (st.seed * 31u + (uint32_t) i * 977u + 5u);
            Event e;
            e.start = (int64_t) (std::max (0.0f, std::min (0.9999f, s.t)) * Ls * sr); e.slot = s.slot; e.st = s.st; e.star = true;
            e.gain = (float) (st.level[s.slot] * sk::dbToLin (-6.0 * st.vary * r.uni()));
            e.pan = (float) (st.width * (2.0 * r.uni() - 1.0)); e.lp = 18000.0f; e.wet = (float) (st.room * 0.25);
            out[n++] = e;
        }
        std::sort (out, out + n, [] (const Event& a, const Event& b) { return a.start != b.start ? a.start < b.start : a.slot < b.slot; });
        return n;
    }

    //==========================================================================
    class Bed
    {
    public:
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            fdn.prepare (sr, 2.0, 5501u);
            fdn.set (1.4, 2.8, 5200.0, 0.0);   // (no line wobble: the room is the same every pass, so a loop has no seam)
            for (auto& v : voice) v = Voice();
            nEv = 0; active = false;
        }

        // where the recordings are: slot s starts at audio + s * cap, len[s] samples
        void setSlots (const float* audio, int cap) { base = audio; slotCap = cap; }

        void set (const Settings& s) { st = s; }

        // work the schedule out again (keeps the clock where it is)
        void rebuild (const int* slotLen, const Star* stars, int nStars)
        {
            for (int i = 0; i < kSlots; ++i) len[i] = slotLen[i];
            nEv = buildEvents (st, len, sr, stars, nStars, ev.data());
            Ls = std::max<int64_t> (1, (int64_t) (st.length * sr));
            if (active) evI = firstAtOrAfter (t);
        }

        int count() const { return nEv; }
        const Event& event (int i) const { return ev[(size_t) i]; }
        int64_t lengthSamples() const { return Ls; }
        double position01() const { return active ? (double) t / (double) std::max<int64_t> (1, Ls) : 0.0; }
        bool playing() const { return active; }

        // Start playing. preroll > 0 (with loop): run the end of the bed silently first, so the tails (the recordings still sounding and the room)
        // are already there at the first sample, exactly as on every later pass. 0: only the recordings still sounding are carried over (cheap).
        void begin (bool loop, double prerollSeconds)
        {
            for (auto& v : voice) v.on = false;
            fdn.reset();
            looping = loop; ending = false; fade = 1.0; tailT = 0; tailAll = 0; stopFade = 0;
            active = true; evI = 0; t = 0;
            if (loop && prerollSeconds > 0.0)
            {
                const int64_t P = std::min<int64_t> ((int64_t) (prerollSeconds * sr), Ls / 2);
                t = Ls - P; evI = firstAtOrAfter (t);
                double a, b;
                for (int64_t i = 0; i < P; ++i) step (a, b);        // wraps to 0 on its own
            }
            else if (loop)
            {
                // carry over the recordings that would still be sounding from the end of the bed
                for (int i = nEv - 1; i >= 0; --i)
                {
                    const Event& e = ev[(size_t) i];
                    const int64_t age = Ls - e.start;
                    if (age > (int64_t) (kMaxSeconds * sr) + 8) break;
                    startVoice (e, age);
                }
            }
        }

        // a short fade, then silence
        void requestStop() { if (active && ! ending && stopFade == 0) stopFade = std::max (1, (int) (0.05 * sr)); }
        void stopNow() { active = false; for (auto& v : voice) v.on = false; }
        bool done() const { return ! active; }

        inline void next (double& l, double& r)
        {
            if (! active) { l = r = 0.0; return; }
            step (l, r);
        }

        // the loudest of each slot lately (the editor's tiles light with it)
        std::array<float, kSlots> level {};

    private:
        struct Voice { bool on = false; int slot = 0; int64_t age = 0, len = 0, fadeOut = 1, fadeIn = 1; double inc = 1.0, gain = 0.0, pL = 0.7, pR = 0.7, lp = 0.0, lpA = 1.0, wet = 0.0; };

        int firstAtOrAfter (int64_t pos) const
        {
            int lo = 0, hi = nEv;
            while (lo < hi) { const int m = (lo + hi) / 2; if (ev[(size_t) m].start < pos) lo = m + 1; else hi = m; }
            return lo;
        }

        void startVoice (const Event& e, int64_t age0 = 0)
        {
            const int sl = e.slot, n = len[sl];
            if (n < 256 || base == nullptr) return;
            const double inc = std::pow (2.0, (double) e.st / 12.0);
            const int64_t L = (int64_t) (((double) n - 3.0) / inc);
            if (L <= 8 || age0 >= L) return;
            Voice* v = nullptr;
            for (auto& x : voice) if (! x.on) { v = &x; break; }
            if (v == nullptr)
            {   // steal the one with the least left
                int64_t least = INT64_MAX;
                for (auto& x : voice) { const int64_t rem = x.len - x.age; if (rem < least) { least = rem; v = &x; } }
            }
            v->on = true; v->slot = sl; v->age = age0; v->len = L; v->inc = inc;
            v->fadeIn = std::max<int64_t> (1, (int64_t) (0.0012 * sr));
            v->fadeOut = std::max<int64_t> (1, std::min<int64_t> (L / 2, (int64_t) (0.02 * sr)));
            v->gain = e.gain;
            const double a = (e.pan + 1.0) * 0.7853981633974483;
            v->pL = std::cos (a); v->pR = std::sin (a);
            v->wet = e.wet;
            v->lpA = e.lp >= 17000.0f ? 1.0 : 1.0 - sk::lpCoef ((double) e.lp, sr);
            v->lp = 0.0;
        }

        inline double hermite (const float* b, int n, double p) const
        {
            const int i = (int) p; const double f = p - i;
            auto at = [&] (int k) { return k < 0 || k >= n ? 0.0 : (double) b[k]; };
            const double y0 = at (i - 1), y1 = at (i), y2 = at (i + 1), y3 = at (i + 2);
            const double c1 = 0.5 * (y2 - y0), c2 = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3, c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2);
            return ((c3 * f + c2) * f + c1) * f + y1;
        }

        inline void step (double& outL, double& outR)
        {
            if (! ending)
                while (evI < nEv && ev[(size_t) evI].start <= t) { startVoice (ev[(size_t) evI]); ++evI; }
            double l = 0.0, r = 0.0, w = 0.0;
            bool any = false;
            for (auto& v : voice)
            {
                if (! v.on) continue;
                any = true;
                double e = 1.0;
                if (v.age < v.fadeIn) e = (double) v.age / (double) v.fadeIn;
                const int64_t rem = v.len - v.age;
                if (rem < v.fadeOut) e = std::min (e, (double) rem / (double) v.fadeOut);
                const double s = hermite (base + (size_t) v.slot * (size_t) slotCap, len[v.slot], (double) v.age * v.inc);
                v.lp += v.lpA * (s - v.lp);
                const double y = v.lp * e * v.gain;
                l += y * v.pL; r += y * v.pR; w += y * v.wet;
                level[(size_t) v.slot] = std::max (level[(size_t) v.slot], (float) std::abs (y));
                if (++v.age >= v.len) v.on = false;
            }
            for (auto& x : level) x *= 0.9997f;
            double fl, fr;
            fdn.process (w * 0.5, fl, fr);
            l += fl; r += fr;
            if (stopFade > 0)
            {
                fade = std::max (0.0, fade - 1.0 / (double) std::max (1, (int) (0.05 * sr)));
                if (fade <= 0.0) { active = false; l = r = 0.0; }
            }
            outL = l * fade; outR = r * fade;
            ++t;
            if (ending)
            {   // the tail: until nothing sounds and the room has died, or 8 s
                ++tailAll;
                if (! any && std::abs (l) + std::abs (r) < 1.0e-6) ++tailT; else tailT = 0;
                if (tailT > (int64_t) (0.3 * sr) || tailAll > (int64_t) (8.0 * sr)) active = false;
            }
            else if (t >= Ls)
            {
                if (looping) { t = 0; evI = 0; }
                else ending = true;
            }
        }

        double sr = 48000.0, fade = 1.0;
        const float* base = nullptr;
        int slotCap = 0, nEv = 0, evI = 0, len[kSlots] {};
        int64_t Ls = 1, t = 0, tailT = 0, tailAll = 0;
        int stopFade = 0;
        bool active = false, looping = true, ending = false;
        Settings st;
        std::array<Event, kMaxEvents> ev {};
        std::array<Voice, kVoices> voice {};
        sk::Fdn8 fdn;
    };

    //==========================================================================
    class Dsp
    {
    public:
        static constexpr int SLOTS = kSlots;
        static constexpr double kMaxSeconds = stc::kMaxSeconds;

        struct Dot { float x = 0.0f, y = 0.0f, gain = 1.0f; unsigned char slot = 0, star = 0; };

        struct View
        {
            std::array<Dot, kDots> dots {};
            int nDots = 0, nEvents = 0, nStars = 0;
            std::array<float, kSlots> slotLevel {};
            std::array<bool, kSlots> filled {};
            float pos = 0.0f, level = 0.0f, hour = 0.0f;
            int armed = -1, captures = 0, memVersion = 0;
            bool playing = false, recording = false;
        };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            cap = (int) (kMaxSeconds * sr);
            mAudio.assign ((size_t) (SLOTS * cap), 0.0f);
            mMeta.assign ((size_t) (SLOTS * 3), 0.0f);
            capture.prepare (sr, kMaxSeconds); capture.setTidy (true);
            limiter.prepare (sr);
            cOut = sk::timeCoef (0.010, sr);
            bed.prepare (sr);
            bed.setSlots (mAudio.data(), cap);
            const sk::ParamInfo* tab = paramTable();
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = tab[i].def;
            last.fill (-1.0e9f);
            applySettings();
            reset();
        }

        void reset()
        {
            bed.stopNow(); playing = false; capture.reset(); armSlot = -1; limiter.reset(); outG = cfg.outG; dirty = true; lastAuto = false;
            lvl = 0.0;
        }

        int getLatencySamples() const { return limiter.latency(); }
        int maxLatencySamples() const { return limiter.latency(); }
        void setOutput (sk::OutMode, double) {}
        void regenerate (unsigned) {}
        void setExact (bool b) { exact = b; }      // the editor's render: a full silent pre-roll so the loop has no seam at all

        void command (int c)
        {
            if (c >= 0 && c < SLOTS)
            {   // ARM INPUT into slot c; again to cancel
                if (capture.armed && armSlot == c) { capture.toggle(); armSlot = -1; }
                else { armSlot = c; if (! capture.armed) capture.toggle(); }
            }
            else if (c == cmdPlay)
            {
                if (playing) { bed.requestStop(); return; }
                startBed();
            }
            else if (c == cmdClearStars) { nStars = 0; dirty = true; }
            // cmdScatter is the editor's: it sets Seed
        }

        void event (int type, float a, float b, float c)
        {
            if (type == evAddStar)
            {
                if (nStars >= kMaxStars) return;
                stars[(size_t) nStars++] = { std::max (0.0f, std::min (0.9999f, a)), std::max (0, std::min (kSlots - 1, (int) b)), std::max (-24.0f, std::min (24.0f, c)) };
                dirty = true;
            }
            else if (type == evRemoveStar)
            {   // the nearest star to (a = along the bed, c = pitch) within about 4 % of the bed and 2 semitones
                int best = -1; float bd = 1.0e9f;
                for (int i = 0; i < nStars; ++i)
                {
                    const float dx = (stars[(size_t) i].t - a) / std::max (0.01f, b), dy = (stars[(size_t) i].st - c) * 0.1f;
                    const float d = dx * dx + dy * dy;
                    if (d < bd) { bd = d; best = i; }
                }
                if (best >= 0 && bd < 1.0f) { for (int i = best; i + 1 < nStars; ++i) stars[(size_t) i] = stars[(size_t) i + 1]; --nStars; dirty = true; }
            }
        }

        void setTransport (double, double, bool hostPlaying)
        {
            if (prm[pAuto] > 0.5f)
            {
                if (hostPlaying && ! lastAuto) startBed();
                else if (! hostPlaying && lastAuto && playing) bed.requestStop();
            }
            lastAuto = hostPlaying;
        }

        // ---- the recordings (saved with the session) ----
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
            bed.setSlots (mAudio.data(), cap);
            dirty = true; ++memVersion;
        }
        // for the exports: the packed memory of the processor (audio = slots one after another; meta = [rate, slots, (length, peak, flag) each])
        void loadPacked (const std::vector<float>& audio, const std::vector<float>& meta)
        {
            std::fill (mAudio.begin(), mAudio.end(), 0.0f); std::fill (mMeta.begin(), mMeta.end(), 0.0f);
            bed.setSlots (mAudio.data(), cap);
            dirty = true;
            if (meta.size() < 2) return;
            const double ratio = meta[0] > 1000.0f ? (double) meta[0] / sr : 1.0;
            size_t off = 0;
            for (int s = 0; s < std::min ((int) meta[1], SLOTS) && (size_t) (2 + s * 3 + 2) < meta.size(); ++s)
            {
                const int n = (int) meta[(size_t) (2 + s * 3)];
                if (off + (size_t) n > audio.size()) break;
                const int outLen = std::min (cap, (int) (n / ratio));
                if (outLen > 0) sk::resampleSinc (audio.data() + off, n, ratio, mAudio.data() + (size_t) s * (size_t) cap, outLen);
                mMeta[(size_t) (s * 3)] = (float) outLen; mMeta[(size_t) (s * 3 + 1)] = meta[(size_t) (3 + s * 3)]; mMeta[(size_t) (s * 3 + 2)] = outLen > 0 ? 1.0f : 0.0f;
                off += (size_t) n;
            }
        }

        // ---- the stars you placed (saved with the session) ----
        std::string saveExtra() const
        {
            std::string s = "stars";
            char b[64];
            for (int i = 0; i < nStars; ++i)
            {
                std::snprintf (b, sizeof (b), " %.5f,%d,%.2f", (double) stars[(size_t) i].t, stars[(size_t) i].slot, (double) stars[(size_t) i].st);
                s += b;
            }
            return s;
        }
        bool loadExtra (const std::string& text)
        {
            if (stagedReady.load (std::memory_order_acquire)) return false;
            stagedN = 0;
            if (text.compare (0, 5, "stars") == 0)
            {
                const char* p = text.c_str() + 5;
                while (*p && stagedN < kMaxStars)
                {
                    char* e = nullptr;
                    const double t = std::strtod (p, &e); if (e == p || *e != ',') break; p = e + 1;
                    const long sl = std::strtol (p, &e, 10); if (e == p || *e != ',') break; p = e + 1;
                    const double st = std::strtod (p, &e); if (e == p) break; p = e;
                    stagedStars[(size_t) stagedN++] = { (float) std::max (0.0, std::min (0.9999, t)), (int) std::max (0L, std::min ((long) kSlots - 1, sl)), (float) std::max (-24.0, std::min (24.0, st)) };
                }
            }
            stagedReady.store (true, std::memory_order_release);
            return true;
        }

        // done: nothing is playing (for the exports)
        bool idle() const { return ! playing; }

        void setParams (const float* v)
        {
            if (stagedReady.load (std::memory_order_acquire))
            {
                for (int i = 0; i < stagedN; ++i) stars[(size_t) i] = stagedStars[(size_t) i];
                nStars = stagedN; dirty = true;
                stagedReady.store (false, std::memory_order_release);
            }
            bool changed = false, shape = false;
            for (int i = 0; i < kNumParams; ++i)
                if (v[i] != last[(size_t) i])
                {
                    changed = true; last[(size_t) i] = v[i];
                    if (i != pDry && i != pOutput && i != pCeiling && i != pAuto && i != pVariations) shape = true;
                }
            if (! changed) return;
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = v[i];
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));
            cfg = Settings::from (prm.data());
            if (shape) { bed.set (cfg); dirty = true; }
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            if (! std::isfinite (inL)) inL = 0.0;
            if (! std::isfinite (inR)) inR = 0.0;
            // (always listening: it learns the track's noise between takes; with no slot armed it writes nothing)
            const size_t capS = (size_t) std::max (0, armSlot);
            if (capture.process (0.5 * (inL + inR), captureAllowed && armSlot >= 0, mAudio.data() + capS * (size_t) cap, mMeta.data() + capS * 3, cap))
            { ++memVersion; if (! capture.armed) armSlot = -1; dirty = true; }

            // rebuild the schedule when something that shapes it changed (not more than every 40 ms while a dial is dragged)
            if (dirty && ++rebuildWait >= (int) (0.04 * sr)) { rebuildWait = 0; rebuildNow(); }

            double l = 0.0, r = 0.0;
            if (playing)
            {
                bed.next (l, r);
                if (bed.done()) playing = false;
            }
            outG += (cfg.outG - outG) * (1.0 - cOut);
            const double dg = glidePass (cfg.dry);
            double io[2] = { (l + dg * inL) * outG, (r + dg * inR) * outG };
            limiter.process (io, 2);
            out[0] = std::isfinite (io[0]) ? io[0] : 0.0; out[1] = std::isfinite (io[1]) ? io[1] : 0.0;
            for (int i = 2; i < sk::MaxOut; ++i) out[i] = 0.0;
            lvl = std::max (lvl * 0.9997, std::abs (l) + std::abs (r));
        }

        void fillView (View& vw) const
        {
            vw.nEvents = bed.count(); vw.nStars = nStars;
            // the dots: every event of the schedule (thinned when there are more than the view holds), the stars always
            const int n = bed.count();
            int k = 0;
            const int stride = std::max (1, (n + kDots - kMaxStars - 1) / std::max (1, kDots - kMaxStars));
            for (int i = 0; i < n && k < kDots; i += stride)
            {
                const Event& e = bed.event (i);
                if (e.star) continue;
                Dot& d = vw.dots[(size_t) k++];
                d.x = (float) ((double) e.start / (double) std::max<int64_t> (1, bed.lengthSamples())); d.y = e.st; d.gain = std::min (1.0f, e.gain); d.slot = (unsigned char) e.slot; d.star = 0;
            }
            for (int i = 0; i < n && k < kDots; ++i)
            {
                const Event& e = bed.event (i);
                if (! e.star) continue;
                Dot& d = vw.dots[(size_t) k++];
                d.x = (float) ((double) e.start / (double) std::max<int64_t> (1, bed.lengthSamples())); d.y = e.st; d.gain = 1.0f; d.slot = (unsigned char) e.slot; d.star = 1;
            }
            vw.nDots = k;
            vw.slotLevel = bed.level;
            for (int s = 0; s < SLOTS; ++s) vw.filled[(size_t) s] = mMeta.size() >= (size_t) (s * 3 + 3) && mMeta[(size_t) (s * 3)] >= 256.0f;
            vw.pos = (float) bed.position01(); vw.playing = playing; vw.level = (float) std::min (1.0, lvl * 1.5);
            vw.hour = (float) std::fmod (cfg.start + cfg.span * (double) vw.pos, 24.0);
            vw.armed = capture.armed || capture.recording ? armSlot : -1; vw.recording = capture.recording;
            vw.captures = capture.captures; vw.memVersion = memVersion;
        }

        // for the tests and the editor's offline renders
        const Bed& theBed() const { return bed; }
        void rebuildNow()
        {
            dirty = false;
            int lens[kSlots];
            for (int s = 0; s < SLOTS; ++s) lens[s] = mMeta.size() >= (size_t) (s * 3 + 3) ? std::min (cap, (int) mMeta[(size_t) (s * 3)]) : 0;
            bed.set (cfg);
            bed.rebuild (lens, stars.data(), nStars);
        }

    private:
        void applySettings() { cfg = Settings::from (prm.data()); bed.set (cfg); limiter.setCeiling (sk::dbToLin (prm[pCeiling])); dirty = true; }
        void startBed()
        {
            if (capture.recording) return;
            bool any = false;
            for (int s = 0; s < SLOTS; ++s) if (mMeta.size() >= (size_t) (s * 3 + 3) && mMeta[(size_t) (s * 3)] >= 256.0f) any = true;
            if (! any) return;
            if (dirty) rebuildNow();
            bed.begin (cfg.loop, exact ? std::min (8.0, cfg.length * 0.5) : 0.0);
            playing = true;
        }

        double sr = 48000.0, cOut = 0.99, outG = 1.0, lvl = 0.0;
        // the track's own level glides over 10 ms (it clicked when switched); the first value is taken at once
        double passG = -1.0;
        inline double glidePass (double to) { const double st = 100.0 / sr; if (passG < 0.0) passG = to; else passG += std::max (-st, std::min (st, to - passG)); return passG; }
        int cap = 144000, armSlot = -1, memVersion = 0, rebuildWait = 0, nStars = 0, stagedN = 0;
        bool dirty = true, exact = false, playing = false, lastAuto = false, captureAllowed = true;
        std::array<float, kNumParams> prm {}, last {};
        std::array<Star, kMaxStars> stars {}, stagedStars {};
        std::atomic<bool> stagedReady { false };
        std::vector<float> mAudio, mMeta;
        Settings cfg;
        Bed bed;
        sk::Capture capture;
        sk::Limiter limiter;

    public:
        Dsp() = default;
        Dsp (const Dsp& o) { *this = o; nStars = o.nStars; stars = o.stars; }
        Dsp& operator= (const Dsp& o)
        {
            if (this == &o) return *this;
            sr = o.sr; cOut = o.cOut; outG = o.outG; lvl = o.lvl; cap = o.cap; armSlot = -1; memVersion = o.memVersion; rebuildWait = 0;
            dirty = true; exact = o.exact; playing = false; lastAuto = o.lastAuto; captureAllowed = o.captureAllowed;
            prm = o.prm; last = o.last;   // the stars you placed (and any on their way in) stay: the clean copy has none
            mAudio = o.mAudio; mMeta = o.mMeta; cfg = o.cfg; bed = o.bed; capture = o.capture; limiter = o.limiter;
            bed.setSlots (mAudio.data(), cap);
            bed.stopNow();
            return *this;
        }
    };
}
