#pragma once

// Gradient, the playing half (plain C++, no JUCE): walks the ladder of loops GradientBuild.h made. All loops are read at the same place
// and the same rate, so what was lined up stays lined up. The set comes from a background thread through Exchange, without locks.
// In the memory: two slots a layer (left, right; a mono sound leaves the right one empty).

#include "GradientBuild.h"
#include "SkSpatial.h"
#include <algorithm>
#include <cstring>

namespace grd
{
    // Under the ceiling: straight to -3 dB, then rounded towards -0.2 dB.
    inline double softLimit (double x)
    {
        const double a = std::abs (x);
        if (a <= 0.7) return x;
        return std::copysign (0.7 + 0.277 * std::tanh ((a - 0.7) / 0.277), x);
    }

    // How the ladder is played, from the live parameters; the same for the engine and the exported files.
    struct Ladder
    {
        double rise = 0, swell = 9, even = 1, overlap = 0.85, output = 1;
        int law = 0;
        std::array<double, kLayers> level {};
        std::vector<double> gain;            // per loop, linear (the size is fixed in prepare)
        double raw = 1;                      // for the plain files
        double guard = 1;                    // what the whole set is turned down by to keep its peaks

        void params (const float* p)
        {
            rise = p[pRise]; swell = p[pSwell]; even = p[pEven] * 0.01; overlap = std::max (0.02, p[pOverlap] * 0.01); law = (int) std::lround (p[pLaw]);
            output = std::pow (10.0, p[pOutput] / 20.0);
            for (int i = 0; i < kLayers; ++i) level[(size_t) i] = p[pLevel1 + i];
        }
        void fit (const Set& s)
        {
            double top = 0, want = 0;
            const int n = std::min ((int) s.loops.size(), (int) gain.size());
            for (int i = 0; i < n; ++i)
            {
                const auto& l = s.loops[(size_t) i];
                double trim = level[(size_t) l.layer];
                if (l.between > 0 && i + 1 < n)
                {   // a made step takes the trims of the layers around it
                    int j = i; while (j < n - 1 && s.loops[(size_t) j].between > 0) ++j;
                    trim += (level[(size_t) s.loops[(size_t) j].layer] - trim) * l.between;
                }
                const double db = kTopDb - even * swell * (1.0 - l.x) + (1.0 - even) * (l.own - s.ownMax) + trim;
                gain[(size_t) i] = std::pow (10.0, (db - l.db) / 20.0);
                top = std::max (top, l.peak * gain[(size_t) i]);
                want += std::pow (10.0, db / 10.0) / n;
            }
            guard = top > 0.8 ? 0.8 / top : 1.0;
            for (int i = 0; i < n; ++i) gain[(size_t) i] *= guard;
            double own = 1.0e-9;
            for (int i : s.order) own += std::pow (10.0, s.layers[(size_t) i].own / 10.0) / (double) s.order.size();
            raw = std::min (std::sqrt (want / own) * guard, 0.8 / std::max (1.0e-4, s.rawPeak));
        }
        // the crossfade between loop i and i + 1 at u (0..1 of the way)
        void fade (const Set& s, int i, double u, double& a, double& b) const
        {
            const double f = std::min (1.0, std::max (0.0, (u - 0.5) / overlap + 0.5));
            if (law == lawLinear) { a = 1 - f; b = f; }
            else fadeGains (f, law == lawAuto ? s.rho[(size_t) i] : 0.0, a, b);
        }
        double rate (const Set& s, double x) const { return std::min (8.0, std::max (0.125, s.rateAt (x) * std::pow (2.0, rise * x / 12.0))); }
    };

    // For the picture: how much of the sound at x (0..1) each layer is, 0..1, all together 1. The crossfade times each loop's own
    // loudness and level, as the player mixes them; a made step counts for the two layers it stands between.
    // `before`: the same for the plain files (Dsp::control mixes them at equal power).
    struct Heard
    {
        std::array<float, kLayers> layer {};
        int loop = -1; float low = 0;        // the lower of the two loops that sound, and its part (the next one has the rest)
    };
    inline Heard heardAt (const Set& s, const Ladder& ld, double x, bool before)
    {
        Heard h;
        const int n = std::min ((int) s.loops.size(), (int) ld.gain.size()), m = (int) s.order.size();
        if (n == 0 || m == 0) return h;
        auto part = [] (double a, double b) { return a + b > 1.0e-30 ? a / (a + b) : 0.5; };
        if (before)
        {
            const double p = x * (m - 1); const int i = std::min (std::max (0, m - 2), std::max (0, (int) p)); const double f = m > 1 ? p - i : 0.0;
            const int lo = s.order[(size_t) i], hi = s.order[(size_t) std::min (m - 1, i + 1)];
            const double c = std::cos (0.5 * kPi * f), d = std::sin (0.5 * kPi * f);
            const double a = part (c * c * std::pow (10.0, s.layers[(size_t) lo].own / 10.0), d * d * std::pow (10.0, s.layers[(size_t) hi].own / 10.0));
            h.layer[(size_t) lo] += (float) a; h.layer[(size_t) hi] += (float) (1 - a);
            return h;
        }
        int i = 0; while (i < n - 2 && x > s.loops[(size_t) i + 1].x) ++i;
        double pa = 1;
        if (n > 1)
        {
            const auto& A = s.loops[(size_t) i]; const auto& B = s.loops[(size_t) i + 1];
            double a, b; ld.fade (s, i, (x - A.x) / std::max (1.0e-9, B.x - A.x), a, b);
            a *= ld.gain[(size_t) i] * std::pow (10.0, A.db / 20.0); b *= ld.gain[(size_t) i + 1] * std::pow (10.0, B.db / 20.0);
            pa = part (a * a, b * b);
        }
        auto add = [&] (const Loop& l, double w)
        {
            int up = l.layer;
            for (int k = 0; k + 1 < m; ++k) if (s.order[(size_t) k] == l.layer) up = s.order[(size_t) k + 1];
            h.layer[(size_t) l.layer] += (float) (w * (1 - l.between)); h.layer[(size_t) up] += (float) (w * l.between);
        };
        add (s.loops[(size_t) i], pa);
        if (n > 1) add (s.loops[(size_t) i + 1], 1 - pa);
        h.loop = i; h.low = (float) pa;
        return h;
    }

    // Which cards are lit, from what is heard, once a picture (30 a second). Eased, so nothing flickers.
    struct Marks
    {
        std::array<float, kLayers> bar {}, edge {}, solid {};   // the share shown, the outline, the solid fill: 0..1
        int lead = -1;                                          // the layer heard most (-1: none)
        void next (const std::array<float, kLayers>& heard, bool playing)
        {
            ++now;
            const int top = (int) (std::max_element (heard.begin(), heard.end()) - heard.begin());
            if (heard[(size_t) top] <= 0) lead = -1;
            else if (lead < 0 || heard[(size_t) lead] <= 0 || heard[(size_t) top] > heard[(size_t) lead] + 0.02f)
            {
                if (lead >= 0 && lead != top) { for (int i = 0; i < 4; ++i) turns[(size_t) i] = turns[(size_t) i + 1]; turns[4] = now; }
                lead = top;
            }
            // more than about three changes a second (five in 1.5 s): only the bars and outlines, until it has been calm for 0.8 s
            if (turns[4] - turns[0] < 45 && now - turns[4] < 24) fast = true;
            else if (now - turns[4] >= 24) fast = false;
            for (int i = 0; i < kLayers; ++i)
            {
                const auto k = (size_t) i; const float h = heard[k];
                on[k] = h >= (on[k] ? 0.37f : 0.42f);           // about equal: both
                ease (bar[k], h, h > bar[k] ? 0.45f : 0.25f);
                ease (edge[k], playing ? std::min (1.0f, bar[k] * 8.0f) : i == lead ? 1.0f : 0.0f, 0.4f);
                ease (solid[k], playing && on[k] && ! fast ? 1.0f : 0.0f, 0.45f);
            }
        }
    private:
        static void ease (float& v, float to, float by) { v += (to - v) * by; if (std::abs (to - v) < 0.004f) v = to; }
        std::array<bool, kLayers> on {};
        std::array<int, 5> turns { -1000, -800, -600, -400, -200 };
        int now = 0;
        bool fast = false;
    };

    //==========================================================================
    // Reads the loops: 32-point windowed sincs with seven cutoffs (a loop played faster than it was stored must lose its top first).
    struct Reader
    {
        static constexpr int kTaps = 32, kPhases = 256, kCuts = 13;
        std::vector<float> t;
        Reader() : t ((size_t) (kCuts * (kPhases + 1) * kTaps))
        {
            for (int c = 0; c < kCuts; ++c)
            {
                const double fc = std::pow (2.0, -c * 0.25);                    // 1, 0.84, 0.71 .. 0.125
                const double cut = c == 0 ? 1.0 : fc * 0.96;
                for (int p = 0; p <= kPhases; ++p)
                {
                    double sum = 0;
                    for (int k = 0; k < kTaps; ++k)
                    {
                        const double d = k - (kTaps / 2 - 1) - (double) p / kPhases, u = d / (kTaps / 2);
                        const double w = std::abs (u) >= 1 ? 0.0 : 0.42 + 0.5 * std::cos (kPi * u) + 0.08 * std::cos (kTwoPi * u);
                        const double v = (std::abs (d) < 1.0e-9 ? 1.0 : std::sin (kPi * cut * d) / (kPi * cut * d)) * cut * w;
                        at (c, p)[k] = (float) v; sum += v;
                    }
                    for (int k = 0; k < kTaps; ++k) at (c, p)[k] /= (float) sum;
                }
            }
        }
        static const Reader& get() { static const Reader r; return r; }
        float* at (int c, int p) { return t.data() + (size_t) ((c * (kPhases + 1) + p) * kTaps); }
        const float* at (int c, int p) const { return t.data() + (size_t) ((c * (kPhases + 1) + p) * kTaps); }
        // the weights for a fraction and a rate
        void weights (double frac, double rate, float* w) const
        {
            const double c = std::min (kCuts - 1.001, std::max (0.0, 4.0 * std::log2 (std::max (1.0, rate))));
            const int c0 = (int) c; const float cf = (float) (c - c0);
            const double q = frac * kPhases; const int p = std::min (kPhases - 1, (int) q); const float pf = (float) (q - p);
            const float *a = at (c0, p), *b = at (c0, p + 1), *e = at (c0 + 1, p), *f = at (c0 + 1, p + 1);
            if (cf < 1.0e-6f) for (int k = 0; k < kTaps; ++k) w[k] = a[k] + (b[k] - a[k]) * pf;
            else for (int k = 0; k < kTaps; ++k) { const float x = a[k] + (b[k] - a[k]) * pf, y = e[k] + (f[k] - e[k]) * pf; w[k] = x + (y - x) * cf; }
        }
    };

    // One set being played.
    struct Player
    {
        static constexpr int kStep = 16, kMaxLoops = 24;
        const Set* set = nullptr;
        double pos = 0, rate = 1, dRate = 0;
        std::array<double, kMaxLoops> g {}, dg {}, lv {};
        std::array<bool, kMaxLoops> live {};
        bool fresh = true;

        void start (const Set* s, double at) { set = s; pos = s != nullptr ? at * s->length : 0; fresh = true; }
        double place() const { return set != nullptr && set->length > 0 ? pos / set->length : 0.0; }
        void freeze() { dg.fill (0); dRate = 0; }
        // every kStep samples: where the ladder will be at the end of this step
        void aim (const Ladder& ld, double x)
        {
            if (set == nullptr || set->loops.empty()) return;
            const int n = std::min ((int) set->loops.size(), kMaxLoops);
            std::array<double, kMaxLoops> want {};
            const double ease = fresh ? 1.0 : std::min (1.0, kStep / (0.01 * set->sr));     // a level that is turned moves in 10 ms
            for (int i = 0; i < n; ++i) lv[(size_t) i] += (ld.gain[(size_t) i] - lv[(size_t) i]) * ease;
            if (n == 1) want[0] = lv[0];
            else if (n > 1)
            {
                int i = 0; while (i < n - 2 && x > set->loops[(size_t) i + 1].x) ++i;
                const double x0 = set->loops[(size_t) i].x, x1 = set->loops[(size_t) i + 1].x;
                double a, b; ld.fade (*set, i, (x - x0) / std::max (1.0e-9, x1 - x0), a, b);
                want[(size_t) i] = a * lv[(size_t) i]; want[(size_t) i + 1] = b * lv[(size_t) i + 1];
            }
            const double r = ld.rate (*set, x);
            if (fresh) { g = want; rate = r; fresh = false; }
            dRate = (r - rate) / kStep;
            for (int i = 0; i < n; ++i) { dg[(size_t) i] = (want[(size_t) i] - g[(size_t) i]) * 0.3 / kStep; live[(size_t) i] = want[(size_t) i] > 1.0e-7 || g[(size_t) i] > 1.0e-6; if (! live[(size_t) i]) g[(size_t) i] = 0; }
        }
        inline void next (double& l, double& r)
        {
            l = r = 0;
            if (set == nullptr || set->loops.empty()) return;
            const int n = std::min ((int) set->loops.size(), kMaxLoops), i = (int) pos;
            float w[Reader::kTaps];
            Reader::get().weights (pos - i, rate, w);
            for (int k = 0; k < n; ++k)
            {
                if (! live[(size_t) k]) continue;
                const float* a = set->loops[(size_t) k].L.data() + i + kPad - (Reader::kTaps / 2 - 1);
                const float* b = set->loops[(size_t) k].R.data() + i + kPad - (Reader::kTaps / 2 - 1);
                float x = 0, y = 0;
                for (int t = 0; t < Reader::kTaps; ++t) { x += a[t] * w[t]; y += b[t] * w[t]; }
                l += g[(size_t) k] * x; r += g[(size_t) k] * y;
                g[(size_t) k] += dg[(size_t) k];
            }
            rate += dRate;
            pos += rate;
            while (pos >= set->length) pos -= set->length;
        }
    };

    //==========================================================================
    // Hands sets from the builder thread to the audio thread. The builder keeps every set alive until the engine has let go of it.
    struct Exchange
    {
        std::atomic<const Set*> latest { nullptr };          // builder writes
        std::atomic<const Set*> held[3] { { nullptr }, { nullptr }, { nullptr } };   // engine writes: playing, fading out, about to be taken
        bool uses (const Set* s) const { if (latest.load() == s) return true; for (auto& h : held) if (h.load() == s) return true; return false; }
    };

    //==========================================================================
    // Records the track into one layer, in stereo: starts at the first sound, stops at half a second of quiet, at the longest, or when told.
    class Recorder
    {
    public:
        void prepare (double sr, int longest)
        {
            cap = longest; rate = sr;
            for (auto& b : buf) b.assign ((size_t) cap, 0.0f);
            pre.assign ((size_t) (2 * kPre), 0.0f);
            reset();
        }
        void reset() { state = idle; n = done = 0; head = 0; }
        void arm (int layer)
        {
            if (state == recording) { finish(); return; }                       // pressed again: that is the end
            if (state == armed && layer == slot) { state = idle; return; }
            if (state == writing) return;
            slot = std::min (kLayers - 1, std::max (0, layer)); state = armed;
        }
        // true when a recording has just been put into the memory
        bool process (double l, double r, bool allowed, std::vector<float>& audio, std::vector<float>& meta, int slotCap)
        {
            if (state == idle) return false;
            const double a = std::max (std::abs (l), std::abs (r));
            if (state == armed)
            {
                pre[(size_t) (2 * head)] = (float) l; pre[(size_t) (2 * head + 1)] = (float) r; head = (head + 1) % kPre;
                if (a > 0.002)
                {
                    state = recording; n = 0; quiet = 0; peak = 0;
                    for (int i = 0; i < kPre; ++i) put (pre[(size_t) (2 * ((head + i) % kPre))], pre[(size_t) (2 * ((head + i) % kPre) + 1)]);
                }
            }
            else if (state == recording)
            {
                put ((float) l, (float) r);
                quiet = a < std::max (0.0008, peak * 0.004) ? quiet + 1 : 0;
                if (n >= cap || quiet > (int) (0.5 * rate)) finish();
            }
            else if (state == writing && allowed && (int) audio.size() >= 2 * kLayers * slotCap && (int) meta.size() >= 6 * kLayers)
            {   // a little at a time, with the layer empty until it is all there
                float* m = meta.data() + slot * 6;
                if (done == 0) { m[0] = m[3] = 0; }
                float* L = audio.data() + (size_t) (2 * slot) * (size_t) slotCap; float* R = L + slotCap;
                const int e = std::min (std::min (n, slotCap), done + 64);
                for (; done < e; ++done) { L[done] = buf[0][(size_t) done]; R[done] = buf[1][(size_t) done]; }
                if (done >= std::min (n, slotCap))
                {
                    m[0] = m[3] = (float) done; m[1] = m[4] = (float) peak; m[2] = m[5] = 1.0f;
                    state = idle; ++captures;
                    return true;
                }
            }
            return false;
        }
        enum State { idle, armed, recording, writing };
        State state = idle;
        int slot = 0, captures = 0;
        float progress() const { return state == recording ? (float) n / (float) std::max (1, cap) : 0.0f; }

    private:
        static constexpr int kPre = 256;
        void put (float l, float r) { if (n < cap) { buf[0][(size_t) n] = l; buf[1][(size_t) n] = r; ++n; peak = std::max (peak, (double) std::max (std::abs (l), std::abs (r))); } }
        void finish()
        {
            n = std::max (0, n - std::max (0, quiet - (int) (0.02 * rate)));
            state = n > (int) (0.1 * rate) ? writing : idle; done = 0;
        }
        std::vector<float> buf[2], pre;
        int cap = 0, n = 0, done = 0, head = 0, quiet = 0;
        double rate = 48000, peak = 0;
    };

    //==========================================================================
    class Dsp
    {
    public:
        static constexpr int SLOTS = 2 * kLayers;
        static constexpr double kMaxSeconds = 12.0;

        struct View
        {
            double x = 0.5, place = 0;               // where it is on the ladder, and in the loop
            float level = 0, before = 0, recProgress = 0;
            std::array<int, kLayers> length {};      // samples loaded in each layer
            int memVersion = 0, captures = 0, recSlot = 0, recState = 0;
            bool playing = false, pressed = false, hasSet = false;
            unsigned steps = 0;                      // counts up while the audio runs
        };

        Dsp() = default;
        // Lock Randomness restarts the engine by copying a clean one over it: here that is a reset (the set, the memory and the parameters stay)
        Dsp& operator= (const Dsp&) { reset(); return *this; }

        void attach (Exchange* e) { ex = e; }

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            cap = (int) (kMaxSeconds * sr);
            mAudio.assign ((size_t) SLOTS * (size_t) cap, 0.0f);
            mMeta.assign ((size_t) (SLOTS * 3), 0.0f);
            rec.prepare (sr, cap);
            ladder.gain.assign ((size_t) Player::kMaxLoops, 0.0);
            Reader::get();
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = kParams[i].def;
            derive();
            scanMemory();
            if (now.set != nullptr && std::abs (now.set->sr - sr) > 1) { now.start (nullptr, 0); if (ex != nullptr) ex->held[0].store (nullptr); }   // (made for another rate)
            reset();
        }
        void reset()
        {
            x1 = x2 = prm[pIntensity] * 0.01; if (prm[pSweep] > 0.25f) x1 = x2 = 0.0;
            sweepT = 0; tick = 0; gate = 0; wantGate = false; pressed = false; beforeMix = prm[pBefore] > 0.5f ? 1.0 : 0.0;
            for (auto& p : rawPos) p = 0;
            hostPlays = muteHost = false;
            now.start (now.set, 0); old.start (nullptr, 0); fade = 1; outG = ladder.output; meter = 0;
            if (ex != nullptr) ex->held[1].store (nullptr);
        }
        void regenerate (unsigned) {}                // (the seed belongs to the builder)
        void setOutput (sk::OutMode, double) {}
        int getLatencySamples() const { return 0; }
        int maxLatencySamples() const { return 0; }
        void setTransport (double, double, bool playing)
        {
            if (playing && ! hostPlays && prm[pFollow] > 0.5f && ! pressed) rewind();   // the same start every time the DAW plays
            hostPlays = playing;
        }
        void command (int c) { if (c == cmdPlay) { const bool on = wantGate; if (! on) { if (gate < 1.0e-4) rewind(); pressed = true; muteHost = false; } else { pressed = false; muteHost = hostPlays; } } }
        void event (int type, float a, float, float) { if (type == evArm) rec.arm ((int) a); }

        // ---- the sounds (saved with the session) ----
        int memSlots() const { return SLOTS; }
        int memSlotCap() const { return cap; }
        std::vector<float>& memAudio() { return mAudio; }
        std::vector<float>& memMeta() { return mMeta; }
        void setCaptureAllowed (bool b) { captureAllowed = b; }
        void memorySwapped()
        {
            if ((int) mAudio.size() < SLOTS * cap || (int) mMeta.size() < SLOTS * 3) { mAudio.assign ((size_t) SLOTS * (size_t) cap, 0.0f); mMeta.assign ((size_t) (SLOTS * 3), 0.0f); }
            scanMemory();
            version.fetch_add (1);
        }
        // changes whenever the sounds do; safe from any thread
        int memoryVersion() const { return version.load(); }

        void setParams (const float* v)
        {
            if (std::memcmp (prm.data(), v, sizeof (float) * (size_t) kNumParams) == 0) return;
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = v[i];
            derive();
        }

        inline void process (double inL, double inR, double* out)
        {
            if (! std::isfinite (inL)) inL = 0;
            if (! std::isfinite (inR)) inR = 0;
            if (tick == 0) { control(); ++steps; }
            tick = (tick + 1) % Player::kStep;

            double l = 0, r = 0;
            if (gate > 0 || wantGate)
            {
                double a, b; now.next (a, b); l = a; r = b;
                if (fade < 1)
                {   // a new set fades in over the one before it
                    double c, d; old.next (c, d);
                    l = c + (l - c) * fade; r = d + (r - d) * fade;
                    fade = std::min (1.0, fade + fadeStep);
                }
                if (beforeMix > 0) { double c, d; raw (c, d); l += (c - l) * beforeMix; r += (d - r) * beforeMix; }
                const double w = prm[pBefore] > 0.5f ? 1.0 : 0.0;
                beforeMix = w > beforeMix ? std::min (w, beforeMix + fadeStep) : std::max (w, beforeMix - fadeStep);
                gate = wantGate ? std::min (1.0, gate + gateUp) : std::max (0.0, gate - gateDown);
                outG += (ladder.output - outG) * smooth;
                const double g = outG * gate * gate * (3 - 2 * gate);
                l = softLimit (l * g); r = softLimit (r * g);
            }
            if (rec.state != Recorder::idle)
            {   // the track is heard while it is being recorded
                if (rec.process (inL, inR, captureAllowed, mAudio, mMeta, cap)) { scanMemory(); version.fetch_add (1); }
                hear += (1 - hear) * smooth;
            }
            else hear = hear < 1.0e-5 ? 0 : hear * (1 - smooth);
            if (hear > 0) { l += inL * hear; r += inR * hear; }
            const double pk = std::max (std::abs (l), std::abs (r));
            meter = pk > meter ? pk : meter * meterFall;
            out[0] = std::isfinite (l) ? l : 0; out[1] = std::isfinite (r) ? r : 0;
            for (int k = 2; k < 8; ++k) out[k] = 0;
        }

        void fillView (View& v) const
        {
            v.x = x2; v.place = now.place(); v.level = (float) meter; v.before = (float) beforeMix;
            v.length = len; v.memVersion = version.load(); v.captures = rec.captures; v.recSlot = rec.slot; v.recState = (int) rec.state; v.recProgress = rec.progress();
            v.playing = wantGate; v.pressed = pressed; v.steps = steps; v.hasSet = now.set != nullptr && ! now.set->loops.empty();
        }

    private:
        unsigned steps = 0;
        void rewind()
        {
            if (gate > 1.0e-4 && now.set != nullptr) { old = now; old.freeze(); fade = 0; if (ex != nullptr) ex->held[1].store (now.set); }
            sweepT = 0; x1 = x2 = prm[pSweep] > 0.25f ? 0.0 : prm[pIntensity] * 0.01;
            now.start (now.set, 0); for (auto& p : rawPos) p = 0;
            tick = 0; muteHost = false;
        }
        void derive()
        {
            ladder.params (prm.data());
            const double secs = 0.008 * std::pow (250.0, prm[pInertia] * 0.01);          // 8 ms .. 2 s to get most of the way
            follow = 1 - std::exp (-2.2 * Player::kStep / (secs * sr));
            fadeStep = 1 / (0.04 * sr); gateUp = 1 / (0.012 * sr); gateDown = 1 / (0.09 * sr); smooth = 1 - std::exp (-1 / (0.01 * sr)); meterFall = std::exp (-1 / (0.15 * sr));
            if (now.set != nullptr) ladder.fit (*now.set);
        }
        void scanMemory() { for (int i = 0; i < kLayers; ++i) len[(size_t) i] = std::max (0, std::min (cap, (int) mMeta[(size_t) (i * 6)])); }

        void control()
        {
            if (! hostPlays) muteHost = false;
            wantGate = pressed || (hostPlays && ! muteHost && prm[pFollow] > 0.5f);
            // a new set (one at a time: the fade before it has to be over)
            if (gate <= 0 && ! wantGate) fade = 1;
            if (ex != nullptr && fade >= 1)
            {
                if (old.set != nullptr) { old.start (nullptr, 0); ex->held[1].store (nullptr); }
                const Set* s = ex->latest.load();
                if (s != now.set)
                {
                    ex->held[2].store (s);
                    if (ex->latest.load() == s && (s == nullptr || std::abs (s->sr - sr) < 1))
                    {
                        const double at = now.place();
                        ex->held[1].store (now.set); ex->held[0].store (s);
                        old = now; old.freeze(); now.start (s, at); fade = 0;
                        if (s != nullptr) ladder.fit (*s);
                    }
                    ex->held[2].store (nullptr);
                }
            }
            double to = prm[pIntensity] * 0.01;
            if (prm[pSweep] > 0.25f)
            {
                to = 0.5 - 0.5 * std::cos (kTwoPi * sweepT);
                if (wantGate) { sweepT += Player::kStep / (prm[pSweep] * sr); sweepT -= std::floor (sweepT); }
            }
            x1 += (to - x1) * follow; x2 += (x1 - x2) * follow;
            now.aim (ladder, x2);
            // the plain files: equal power between neighbours, evenly spaced
            rawG0 = rawG;
            rawG.fill (0);
            if (now.set != nullptr && ! now.set->order.empty())
            {
                const auto& o = now.set->order; const int n = (int) o.size();
                const double p = x2 * (n - 1); const int i = std::min (std::max (0, n - 2), (int) p); const double f = n > 1 ? p - i : 0.0;
                rawG[(size_t) o[(size_t) i]] = ladder.raw * std::cos (0.5 * kPi * f);
                if (n > 1) rawG[(size_t) o[(size_t) i + 1]] = ladder.raw * std::sin (0.5 * kPi * f);
            }
        }
        // the files as they were loaded: each at its own pace, end to end with 5 ms to hide the click
        inline void raw (double& l, double& r)
        {
            l = r = 0;
            const int join = (int) (0.005 * sr);
            const double t = tick == 0 ? 1.0 : (double) tick / Player::kStep;
            for (int i = 0; i < kLayers; ++i)
            {
                const int n = len[(size_t) i];
                if (n < 4 * join) { rawPos[(size_t) i] = 0; continue; }
                const float* a = mAudio.data() + (size_t) (2 * i) * (size_t) cap;
                const float* b = mMeta[(size_t) (i * 6 + 3)] > 0 ? a + cap : a;
                const int p = rawPos[(size_t) i] % n, span = n - join;
                double x = a[p], y = b[p];
                if (p >= span) { const double f = (double) (p - span) / join; x += (a[p - span] - x) * f; y += (b[p - span] - y) * f; }
                rawPos[(size_t) i] = p + 1 >= n ? join : p + 1;
                const double g = rawG0[(size_t) i] + (rawG[(size_t) i] - rawG0[(size_t) i]) * t;
                l += g * x; r += g * y;
            }
        }

        double sr = 48000;
        int cap = 0;
        std::array<float, kNumParams> prm {};
        std::vector<float> mAudio, mMeta;
        std::array<int, kLayers> len {}, rawPos {};
        std::array<double, kLayers> rawG {}, rawG0 {};
        std::atomic<int> version { 0 };
        Exchange* ex = nullptr;
        Ladder ladder;
        Player now, old;
        Recorder rec;
        double x1 = 0.5, x2 = 0.5, sweepT = 0, gate = 0, fade = 1, beforeMix = 0, outG = 1, hear = 0, meter = 0;
        double follow = 1, fadeStep = 0.001, gateUp = 0.001, gateDown = 0.001, smooth = 0.01, meterFall = 0.999;
        int tick = 0;
        bool hostPlays = false, pressed = false, muteHost = false, wantGate = false, captureAllowed = true;
    };

    //==========================================================================
    // ---- the export ----

    // One step as a file: the loop itself, at its level on the ladder.
    inline void renderLoop (const Set& s, const Ladder& ld, int i, std::vector<float>& L, std::vector<float>& R)
    {
        const auto& l = s.loops[(size_t) i];
        const double g = ld.gain[(size_t) i] * ld.output;
        L.resize ((size_t) s.length); R.resize ((size_t) s.length);
        for (int k = 0; k < s.length; ++k)
        {
            L[(size_t) k] = (float) softLimit (l.L[(size_t) (k + kPad)] * g);
            R[(size_t) k] = (float) softLimit (l.R[(size_t) (k + kPad)] * g);
        }
    }
    // From the bottom to the top and back in `seconds`, as the engine plays it.
    inline bool renderSweep (const Set& s, const Ladder& ld, double seconds, std::vector<float>& L, std::vector<float>& R, const Cancel* cancel = nullptr)
    {
        Player p; p.start (&s, 0);
        const int n = (int) (seconds * s.sr), ramp = (int) (0.01 * s.sr);
        L.resize ((size_t) n); R.resize ((size_t) n);
        for (int i = 0; i < n; ++i)
        {
            if (i % Player::kStep == 0) p.aim (ld, 0.5 - 0.5 * std::cos (kTwoPi * i / n));
            if ((i & 16383) == 0 && stop (cancel)) return false;
            double l, r; p.next (l, r);
            const double g = ld.output * std::min (1.0, std::min ((double) i, (double) (n - 1 - i)) / ramp);
            L[(size_t) i] = (float) softLimit (l * g); R[(size_t) i] = (float) softLimit (r * g);
        }
        return true;
    }
}
