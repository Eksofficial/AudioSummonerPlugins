#pragma once

// Colosseum's engine and its face to the Summoner Kit.
//  - Engine: at a trigger it builds the plan (ColosseumPlan.h) and gives every sound a voice that waits for its sample. A
//    voice reads its file with a windowed sinc (band-limited when the pitch goes up), fades, dips under the hits, is
//    filtered and goes to the mix and the room. Everything a voice does counts from its own first sample, so the block size
//    never matters. The settings of an action are taken at its trigger; Output, Ceiling and the room's sound follow live.
//  - The anchor of a sound lands on its sample exactly: the file is read from the fractional place that puts it there.
//  - Nothing here locks, allocates or frees while it plays. The containers arrive as one pointer (Library::take).
//  - Dsp: takes, seeds, MIDI and the window's events, and the kit's contract.

#include <atomic>
#include <cstring>
#include "ColosseumPlan.h"
#include "SkSpatial.h"

namespace col
{
    // ---------- reading a file at any speed ----------
    struct Sinc
    {
        static constexpr int half = 12, res = 256, kinds = 5;    // half the points on each side of the reading place
        // one table for each amount of band-limiting: speeds up to 1, 1.41, 2, 2.83 and 4
        std::vector<float> t[kinds];
        Sinc()
        {
            for (int k = 0; k < kinds; ++k)
            {
                const double fc = 0.95 * std::pow (2.0, -0.5 * k); const int h = reach (k);
                t[k].assign ((size_t) (h * res + 2), 0.0f);
                for (int i = 0; i <= h * res; ++i)
                {
                    const double u = (double) i / res, x = sk::pi * u * fc, w = u / h;
                    t[k][(size_t) i] = (float) (fc * (i == 0 ? 1.0 : std::sin (x) / x) * (0.42 + 0.5 * std::cos (sk::pi * w) + 0.08 * std::cos (2.0 * sk::pi * w)));
                }
            }
        }
        static int reach (int k) { static const int r[kinds] = { 12, 16, 24, 32, 38 }; return r[k]; }   // (under kPad)
        static int kindFor (double speed) { int k = 0; double s = 1.0001; while (k < kinds - 1 && speed > s) { s *= 1.41421356; ++k; } return k; }
        static const Sinc& get() { static const Sinc s; return s; }

        inline void read (int k, const float* L, const float* R, double pos, double& l, double& r) const
        {
            const int i = (int) pos; const double f = pos - i;
            if (k == 0 && f < 1.0e-9) { l = L[i]; r = R != nullptr ? R[i] : L[i]; return; }
            const int h = reach (k); const float* T = t[k].data();
            double a = 0.0, b = 0.0;
            auto w = [T] (double u) { const double q = u * res; const int j = (int) q; return (double) T[j] + (T[j + 1] - T[j]) * (q - j); };
            for (int m = 0; m < h; ++m)
            {
                const double w0 = w (m + f), w1 = w (m + 1.0 - f);
                a += L[i - m] * w0 + L[i + 1 + m] * w1;
                if (R != nullptr) b += R[i - m] * w0 + R[i + 1 + m] * w1;
            }
            l = a; r = R != nullptr ? b : a;
        }
    };

    class Engine
    {
    public:
        static constexpr int kVoices = 256, kThumps = 32;

        Engine() { for (int l = 0; l < kLanes; ++l) laneOn[l] = true; }

        void prepare (double sampleRate)
        {
            sr = sampleRate > 1000.0 ? sampleRate : 48000.0;
            (void) Sinc::get();
            lim.prepareBassSafe (sr);
            room.prepare (sr, 1.6, 90210u);
            room.setDiffusion (0.6);
            roomHp.highpass (sr, 160.0); rSize = -1.0;
            reset();
        }
        void reset()
        {
            for (auto& v : voices) v.live = false;
            for (auto& t : thumps) t.live = false;
            lim.reset(); room.reset(); roomHp.reset();
            active = 0; roomLeft = 0;
            level = levelTo; lastGain = 1.0;
        }
        int latency() const { return lim.latency(); }

        // follow live: Output, Ceiling, the room
        void setMaster (const float* p)
        {
            levelTo = kHeadroom * db (p[pLevel]); ceiling = db (p[pCeil]); lim.setCeiling (ceiling);
            const double r = p[pRoom] / 100.0, d = p[pDist] / 100.0;
            const double size = 0.45 + 0.75 * std::max (r, d), rt = 0.35 + 1.3 * std::max (r, d), damp = 6500.0 - 3500.0 * d;
            if (size != rSize || rt != rRt || damp != rDamp) { rSize = size; rRt = rt; rDamp = damp; room.set (size, rt, damp, 0.0); }   // (its lines stand still, so the same take always sounds the same and an export's layers add up to its mix)
        }

        // the plan's sounds from this sample on. `clean`: what still plays is faded out first
        void play (const Plan& p, double velocity, std::uint32_t bankSerial, bool clean)
        {
            tidy();
            if (clean) fadeAll (0.02);
            else if (active + p.n > kVoices - kMaxEvents) fadeAll (0.02);       // (only a drum roll of long actions gets here)
            const double vel = std::clamp (velocity, 0.0, 1.0);
            const long long hit0 = std::llround (p.hitTime * sr);
            for (int i = 0; i < p.n; ++i)
            {
                Voice* v = nullptr; for (auto& x : voices) if (! x.live) { v = &x; break; }
                if (v == nullptr) break;
                const Event& e = p.ev[i];
                v->live = true; list[(size_t) active++] = (std::uint8_t) (v - voices.data());
                v->serial = bankSerial; v->lane = e.lane; v->s = e.s;
                const double step = e.ratio * e.s->rate / sr;
                const long long anchor = std::llround ((p.hitTime + e.t) * sr);      // from now
                long long first = std::max (0ll, (long long) std::ceil ((p.hitTime + e.begin) * sr - 1.0e-6));
                double pos = e.at - (double) (anchor - first) * step;
                if (pos < 0.0) { const long long skip = (long long) std::ceil (-pos / step); first += skip; pos += (double) skip * step; }
                v->wait = first; v->pos = pos; v->step = step;
                v->glide = e.glide != 0.0 ? std::pow (2.0, e.glide / 12.0 / sr) : 1.0;
                v->kind = Sinc::kindFor (step * std::max (1.0, st (e.glide * (e.end - e.begin))));
                v->age = 0; v->last = std::max (1ll, std::llround ((p.hitTime + e.end) * sr) - first);
                v->in = (long long) (e.fadeIn * sr); v->outN = std::max (1ll, (long long) (e.fadeOut * sr));
                v->gain = e.gain * vel; v->pan = e.pan; v->panStep = (e.panTo - e.pan) / (double) v->last;
                v->narrow = 1.0; v->send = e.send;
                v->drive = e.drive; v->norm = 1.0 / std::max (1.0e-5f, e.s->peakAbs); v->shaper = 1.0 + 2.2 * e.drive;
                v->shaperOut = (0.75 + 0.25 / v->shaper) / (std::tanh (v->shaper) * v->norm);
                v->hp = e.hp > 0.0; if (v->hp) { v->f[0].highpass (sr, e.hp); v->f[1] = v->f[0]; v->f[0].reset(); v->f[1].reset(); }
                v->lp = e.lp > 0.0 && e.lp < 0.45 * sr; if (v->lp) { v->f[2].lowpass (sr, e.lp, 0.6); v->f[3] = v->f[2]; v->f[2].reset(); v->f[3].reset(); }
                v->sh = std::abs (e.shelf) > 0.05; if (v->sh) { shelf (v->f[4], 3200.0, e.shelf); v->f[5] = v->f[4]; v->f[4].reset(); v->f[5].reset(); }
                v->duck = e.duck; v->nHits = e.duck > 0.01 ? p.nHits : 0;
                for (int h = 0; h < v->nHits; ++h) v->hits[h] = (hit0 + std::llround (p.hit[h] * sr) - first) / sr;
                v->d0 = v->d1 = 1.0; v->kill = -1;
            }
            for (int i = 0; i < p.nThumps; ++i)
            {
                Boom* b = nullptr; for (auto& x : thumps) if (! x.live) { b = &x; break; }
                if (b == nullptr) break;
                const Thump& t = p.thump[i];
                b->live = true; b->lane = t.lane; b->wait = std::max (0ll, std::llround ((p.hitTime + t.t) * sr)); b->age = 0; b->phase = 0.0;
                b->gain = t.gain * vel; b->from = t.from; b->to = t.to; b->decay = t.decay; b->kill = -1;
            }
        }

        // one file by itself (the window's listen button)
        void audition (const Sample& s, double gain, std::uint32_t serial)
        {
            fadeAll (0.02);
            for (auto& v : voices) if (! v.live)
            {
                v = Voice(); v.live = true; list[(size_t) active++] = (std::uint8_t) (&v - voices.data()); v.serial = serial; v.s = &s; v.lane = -1;
                v.pos = std::floor (s.start); v.step = s.rate / sr; v.kind = Sinc::kindFor (v.step); v.gain = gain;
                v.last = std::max (1ll, (long long) ((s.end - v.pos) / v.step)); v.in = 0; v.outN = (long long) (0.004 * sr) + 1;
                break;
            }
        }

        void fadeAll (double sec)
        {
            const long long n = std::max (1ll, (long long) (sec * sr));
            for (auto& v : voices) if (v.live) { if (v.wait > 0) v.live = false; else if (v.kill < 0 || v.kill > n) { v.kill = n; v.killN = n; } }
            for (auto& b : thumps) if (b.live) { if (b.wait > 0) b.live = false; else if (b.kill < 0) { b.kill = n; b.killN = n; } }
            tidy();
        }

        // 8 channels: L R C LFE Ls Rs Lsr Rsr
        inline void process (double* o, bool surround, double lfe)
        {
            double L = 0.0, R = 0.0, sL = 0.0, sR = 0.0, sub = 0.0;
            for (int i = 0; i < active;)
                {
                    Voice& v = voices[list[(size_t) i]];
                    if (! v.live) { list[(size_t) i] = list[(size_t) --active]; continue; }
                    ++i;
                    if (v.wait > 0) { --v.wait; continue; }
                    double l, r; const bool on = v.lane < 0 || laneOn[v.lane];
                    v.tick (l, r, sr);
                    if (on) { L += l; R += r; sL += l * v.send; sR += r * v.send; }
                }
            for (auto& b : thumps)
                if (b.live)
                {
                    if (b.wait > 0) { --b.wait; continue; }
                    const double x = b.tick (sr);
                    if (laneOn[b.lane]) sub += x;
                }
            // the room is mono in and wide out; its lows stay out of it
            const double send = roomHp.process (0.5 * (sL + sR));
            if (std::abs (send) > 1.0e-7) roomLeft = (int) (sr * (rRt + 0.4));
            double wl = 0.0, wr = 0.0, line[8] {};
            if (roomLeft > 0) { --roomLeft; room.processMulti (send, line, wl, wr); }
            level += (levelTo - level) * (1.0 / (0.01 * sr));
            for (int c = 0; c < 8; ++c) o[c] = 0.0;
            o[0] = (L + sub + kWet * wl) * level; o[1] = (R + sub + kWet * wr) * level;
            if (surround) { o[3] = sub * lfe * level; for (int c = 0; c < 4; ++c) o[4 + c] = 0.6 * kWet * line[c] * level; }
            bool ok = true; for (int c = 0; c < 8; ++c) ok = ok && std::isfinite (o[c]);
            if (! ok) { reset(); for (int c = 0; c < 8; ++c) o[c] = 0.0; }        // (never seen; a bad number must not stay in the limiter)
            // the limiter's gain, read through a channel of its own (an export gives the same gain to every layer's file)
            if (! surround) o[7] = 1.0e-9;
            lim.process (o, 8);
            if (! surround) { lastGain = o[7] > 0.0 ? o[7] * 1.0e9 : 1.0; o[7] = 0.0; }
            else lastGain = lim.gainReduction();
        }

        bool finished() const { if (active > 0 || roomLeft > 0) return false; for (auto& b : thumps) if (b.live) return false; return true; }
        double gain() const { return lastGain; }
        int sounding() const { int n = 0; for (auto& v : voices) n += v.live && v.wait <= 0 ? 1 : 0; return n; }
        std::uint32_t oldestSerial (std::uint32_t now) const { std::uint32_t s = now; for (auto& v : voices) if (v.live) s = std::min (s, v.serial); return s; }
        void tidy() { for (int i = 0; i < active;) if (! voices[list[(size_t) i]].live) list[(size_t) i] = list[(size_t) --active]; else ++i; }
        void laneMask (unsigned m) { for (int l = 0; l < kLanes; ++l) laneOn[l] = ((m >> l) & 1u) != 0; }
        void poison() { double a, b; room.process (std::nan (""), a, b); roomLeft = 9999; }   // for tests: a bad number inside the engine

    private:
        static constexpr double kWet = 0.55, kHeadroom = 0.72;   // (so a big hit with everything on it leans on the ceiling, not into it)

        struct Voice
        {
            bool live = false, hp = false, lp = false, sh = false;
            const Sample* s = nullptr; std::uint32_t serial = 0; int lane = 0, kind = 0;
            long long wait = 0, age = 0, last = 0, in = 0, outN = 1, kill = -1, killN = 1;
            double pos = 0, step = 1, glide = 1, gain = 1, pan = 0, panStep = 0, narrow = 1, send = 0, drive = 0, duck = 0, d0 = 1, d1 = 1;
            double hits[kMaxHits] {}; int nHits = 0;
            sk::Biquad f[6];

            // how far a layer has stepped back `x` seconds after a hit (0 .. 1): it starts 14 ms before, stays 45 ms, lets go in 170
            static double dip (double x)
            {
                if (x <= -0.014 || x >= 0.215) return 0.0;
                const double u = x < 0.0 ? 1.0 + x / 0.014 : x < 0.045 ? 1.0 : 1.0 - (x - 0.045) / 0.170;
                return 0.5 - 0.5 * std::cos (sk::pi * u);
            }
            double duckAt (long long a, double rate) const
            {
                double m = 0.0; for (int h = 0; h < nHits; ++h) m = std::max (m, dip ((double) a / rate - hits[h]));
                return m > 0.0 ? std::pow (10.0, -duck * m / 20.0) : 1.0;
            }

            inline void tick (double& l, double& r, double rate)
            {
                if (pos >= (double) (s->len + 1)) { live = false; l = r = 0.0; return; }
                Sinc::get().read (kind, s->l(), s->stereo() ? s->r() : nullptr, pos, l, r);
                pos += step; if (glide != 1.0) step *= glide;
                if (drive > 0.01) { l = push (l); r = push (r); }
                if (hp) { l = f[0].process (l); r = f[1].process (r); }
                if (sh) { l = f[4].process (l); r = f[5].process (r); }
                if (lp) { l = f[2].process (l); r = f[3].process (r); }
                // the fades come after the filters, whose ringing would otherwise be cut off at the end
                double g = gain;
                if (age < in) g *= std::sin (0.5 * sk::pi * ((double) age + 0.5) / (double) in);
                const long long left = last - age;
                if (left < outN) g *= std::sin (0.5 * sk::pi * (double) left / (double) outN);
                if (kill >= 0) { g *= 0.5 - 0.5 * std::cos (sk::pi * (double) kill / (double) killN); if (--kill < 0) live = false; }
                if (nHits > 0)
                {
                    const int k = (int) (age & 15);
                    if (k == 0) { d0 = age == 0 ? duckAt (0, rate) : d1; d1 = duckAt (age + 16, rate); }
                    g *= d0 + (d1 - d0) * k / 16.0;
                }
                l *= g; r *= g;
                // balance: the far side falls, the near side stays
                const double pn = pan; pan += panStep;
                if (pn > 0.0) l *= 1.0 - pn; else if (pn < 0.0) r *= 1.0 + pn;
                if (++age >= last) live = false;
            }
            // a rounder, denser hit: the quiet parts come up, the top stays about where it was (on the file's own scale, so the
            // level of the layer does not change how hard it is driven)
            inline double push (double x) const { return std::tanh (shaper * x * norm) * shaperOut; }
            double norm = 1, shaper = 1, shaperOut = 1;
        };

        struct Boom
        {
            bool live = false; int lane = 0; long long wait = 0, age = 0, kill = -1, killN = 1;
            double phase = 0, gain = 0, from = 90, to = 45, decay = 0.2;
            inline double tick (double rate)
            {
                const double t = (double) age++ / rate;
                const double hz = to + (from - to) * std::exp (-t / 0.035);
                phase += hz / rate;
                double e = std::min (1.0, t / 0.003) * std::exp (-t / decay);
                const double endAt = 5.0 * decay; if (t > endAt - 0.02) e *= std::max (0.0, (endAt - t) / 0.02);
                if (kill >= 0) { e *= (double) kill / (double) killN; if (--kill < 0) live = false; }
                if (t >= endAt) live = false;
                const double x = std::sin (2.0 * sk::pi * phase);
                return gain * e * (x - 0.12 * x * x * x) ;
            }
        };

        void shelf (sk::Biquad& q, double f, double dB) const    // high shelf (RBJ, slope 0.7)
        {
            const double A = std::pow (10.0, dB / 40.0), w = 2.0 * sk::pi * std::min (f, 0.45 * sr) / sr, c = std::cos (w), al = std::sin (w) / 2.0 * std::sqrt ((A + 1.0 / A) * (1.0 / 0.7 - 1.0) + 2.0), g = 2.0 * std::sqrt (A) * al;
            const double a0 = (A + 1.0) - (A - 1.0) * c + g;
            q.b0 = A * ((A + 1.0) + (A - 1.0) * c + g) / a0; q.b1 = -2.0 * A * ((A - 1.0) + (A + 1.0) * c) / a0; q.b2 = A * ((A + 1.0) + (A - 1.0) * c - g) / a0;
            q.a1 = 2.0 * ((A - 1.0) - (A + 1.0) * c) / a0; q.a2 = ((A + 1.0) - (A - 1.0) * c - g) / a0;
        }

        double sr = 48000.0, level = 1.0, levelTo = 1.0, ceiling = 0.89, rSize = -1, rRt = 0.5, rDamp = 0, lastGain = 1.0;
        std::array<Voice, kVoices> voices;
        std::array<Boom, kThumps> thumps;
        bool laneOn[kLanes];
        std::array<std::uint8_t, kVoices> list {};    // the live voices
        int active = 0, roomLeft = 0;
        sk::Limiter lim;
        sk::Fdn8 room;
        sk::Biquad roomHp;
    };

    //==========================================================================
    class Dsp
    {
    public:
        // from the window: evPlay (velocity), evReroll, evStop, evAudition (container, place in the bank), evAgain (the take on show, once more)
        enum Ev { evPlay = 1, evReroll, evStop, evAudition, evAgain };

        struct View
        {
            Takes takes; double since = -1.0;          // seconds since the last trigger (-1: nothing played yet)
            int sounding = 0, triggers = 0, action = 0; float gr = 1.0f; bool busy = false;
        };

        Dsp() : lib (std::make_shared<Library>()) {}
        Dsp (const Dsp&) = delete;
        // Lock Randomness (and a restart after a bad sample) starts from the kit's clean copy: silence, and the first take of every
        // layer that is not locked. The containers, the settings and the seeds stay. Nothing is allocated.
        Dsp& operator= (const Dsp& o)
        {
            if (this != &o)
            {
                eng.reset(); sinceTrig = -1;
                for (int l = 0; l < kLanes; ++l) if (! locked (l)) take[l].store (0);
                fresh = true;
            }
            return *this;
        }

        void prepare (double sr) { rate = sr > 1000.0 ? sr : 48000.0; eng.prepare (rate); }
        void reset() { eng.reset(); sinceTrig = -1; }
        // The kit's seed. The same seed again (every prepare) changes nothing; a new one gives new takes to the layers that are not locked.
        void regenerate (unsigned int s)
        {
            if (s == kitSeed.load()) return;
            kitSeed.store (s);
            for (int l = 0; l < kLanes; ++l) if (! locked (l)) { seed[l].store (s); take[l].store (0); }
            fresh = true;
        }
        void setOutput (sk::OutMode m, double lfeSend) { surround = m == sk::OutMode::surround51 || m == sk::OutMode::surround71; lfe = lfeSend; }
        void setTransport (double, double, bool) {}
        void command (int) {}
        int getLatencySamples() const { return eng.latency(); }

        void setParams (const float* p)
        {
            if (const Bank* b = lib->take()) bank = b;
            std::memcpy (v, p, sizeof (v)); haveParams = true;
            if (stagedReady.load (std::memory_order_acquire))
            {
                for (int l = 0; l < kLanes; ++l) { seed[l].store (stagedSeed[l].load()); take[l].store (stagedTake[l].load()); }
                kitSeed.store (stagedKit.load()); stagedReady.store (false, std::memory_order_release); fresh = true;
            }
            eng.setMaster (v);
            if (bank != nullptr) lib->playing (eng.oldestSerial (bank->serial));
        }

        void midiEvent (int type, int, int d1, int d2)
        {
            if (type == 1 && d2 > 0)
            {
                const double x = d2 / 127.0;
                trigger (true, v[pCut] > 0.5f, 0.25 + 0.75 * x * x, v[pKeys] > 0.5f && d1 >= 36 && d1 < 36 + kActions ? d1 - 36 : -1);
            }
            else if (type == 3) eng.fadeAll (0.05);
        }

        void event (int type, float a, float b, float)
        {
            switch (type)
            {
                case evPlay:   trigger (true, true, a > 0.0f ? a : 1.0, -1); break;
                case evAgain:  trigger (false, true, 1.0, -1); break;
                case evReroll: advance(); trigger (false, true, 1.0, -1); break;
                case evStop:   eng.fadeAll (0.05); sinceTrig = -1; break;
                case evAudition:
                    if (bank != nullptr && (int) a >= 0 && (int) a < kLanes)
                    {
                        const int l = (int) a, i = (int) b; const auto& f = bank->pool (l, v[pStand] > 0.5f);
                        if (i >= 0 && i < (int) f.size()) { const auto& s = *f[(size_t) i]; eng.audition (s, 0.8 * (v[pMatch] > 0.5f ? s.gain : 1.0) * db (v[pLev + l]) , bank->serial); sinceTrig = -1; }
                    }
                    break;
                default: break;
            }
        }

        inline void process (double, double, double* o)
        {
            eng.process (o, surround, lfe);
            if (sinceTrig >= 0) ++sinceTrig;
        }

        void fillView (View& w) const
        {
            w.takes = takes(); w.since = sinceTrig < 0 ? -1.0 : (double) (sinceTrig - eng.latency()) / rate;
            w.sounding = eng.sounding(); w.triggers = triggers; w.action = lastAction; w.gr = (float) eng.gain(); w.busy = ! eng.finished();
        }
        bool finished() const { return eng.finished(); }

        // ---- any thread ----
        // the takes the window shows and the session keeps (a restore that has not been heard yet counts)
        Takes takes() const
        {
            Takes t; const bool st_ = stagedReady.load (std::memory_order_acquire);
            for (int l = 0; l < kLanes; ++l) { t.seed[l] = st_ ? stagedSeed[l].load() : seed[l].load(); t.take[l] = st_ ? stagedTake[l].load() : take[l].load(); }
            return t;
        }
        void restoreTakes (std::uint32_t kit, const Takes& t) const
        {
            stagedKit.store (kit); for (int l = 0; l < kLanes; ++l) { stagedSeed[l].store (t.seed[l]); stagedTake[l].store (t.take[l]); }
            stagedReady.store (true, std::memory_order_release);
        }
        Library& library() const { return *lib; }

        Engine& engine() { return eng; }     // for tests
        const Plan& lastPlan() const { return plan; }

    private:
        bool locked (int l) const { return haveParams && v[pLock + l] > 0.5f; }
        void advance() { for (int l = 0; l < kLanes; ++l) if (! locked (l)) take[l].store (take[l].load() + 1u); }
        void trigger (bool mayAdvance, bool clean, double velocity, int action)
        {
            if (bank == nullptr || ! haveParams) return;
            // the first play after opening, a restore or a new seed is the take on show; from then on each play is a new one
            if (mayAdvance && ! fresh && v[pVary] > 0.5f) advance();
            fresh = false;
            float w[kNumParams]; std::memcpy (w, v, sizeof (w));
            if (action >= 0) w[pAction] = (float) action;
            buildPlan (w, *bank, takes(), plan);
            eng.play (plan, velocity, bank->serial, clean);
            sinceTrig = 0; ++triggers; lastAction = (int) w[pAction];
        }

        std::shared_ptr<Library> lib;
        const Bank* bank = nullptr;
        Engine eng;
        Plan plan;
        float v[kNumParams] {}; bool haveParams = false, surround = false, fresh = true;
        double rate = 48000.0, lfe = 0.3; long long sinceTrig = -1; int triggers = 0, lastAction = 0;
        std::atomic<std::uint32_t> kitSeed { 0 };
        std::atomic<std::uint32_t> seed[kLanes] {}, take[kLanes] {};
        mutable std::atomic<std::uint32_t> stagedSeed[kLanes] {}, stagedTake[kLanes] {}, stagedKit { 0 };
        mutable std::atomic<bool> stagedReady { false };
    };
}
