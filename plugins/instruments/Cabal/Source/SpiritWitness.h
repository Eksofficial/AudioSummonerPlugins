#pragma once

// Cabal, Witness: a sampler. Zones by key and velocity, slices or drums; start, end, loop with cross-fade; forward, reverse, ping-pong; stretch; grit.
//
// Reading is a 32-point windowed sinc (pass 0.42, stop 0.58 of the lower of the two rates). Played faster than the output can hold, the sinc widens to filter
// what would fold; beyond an octave it reads a halved copy. The built-in sound brings those copies with it; for the player's sounds they are made by
// analyseWitness (off the audio thread, into Recording::witnessAux). Without them it still works, with a longer and costlier sinc of up to 160 points.
//
// Options: 0 mode (keys, slices, drums), 1 play (forward, reverse, ping-pong), 2 loop, 3 robin (off, turn, random),
//   4 stretch method (grains; smooth = the phase vocoder of SpiritStretch.h, which hands back to grains under an FM tie).
//   keys: the zone for the key and velocity, tuned by its root. A Recording::rootHz close to the root key fine-tunes it.
//   slices: key 36 plays the first slice, 37 the second and so on, round again after the last; 16 equal ones when none are set. Not tuned, but bends.
//   drums: zones by key, each at its own pitch; it always plays to its end.
//   robin: with zones in groups 0, 1, 2 `turn` takes the next group with each note, `random` any; off plays the first group that fits.
// Start, End, Loop begin and Loop length are % of the sound (of the slice, in slices). Loop length 0 loops up to the end.
// Stretch 0 = off; else the length in %, whatever key is played: 100 keeps the length, 800 is eight times as long. Release 10 s = play on.

#include "CabalSimd.h"
#include "SpiritIdol.h"
#include "SpiritStretch.h"

namespace cnc
{
    struct WitnessCopies                            // the sound at 1/2, 1/4 .. of its rate
    {
        static constexpr std::uint64_t kMagic = 0x5769746e65737332ull; static constexpr int kMax = 6;
        std::uint64_t magic = kMagic; int n = 0; std::array<std::vector<float>, kMax> L, R;
        size_t bytes() const { size_t b = sizeof (*this); for (int i = 0; i < n; ++i) b += (L[(size_t) i].size() + R[(size_t) i].size()) * 4; return b; }
    };
    inline std::shared_ptr<const WitnessCopies> makeCopies (const Recording& r)
    {
        auto c = std::make_shared<WitnessCopies>(); const auto& t = osc::tapsLast();
        auto half = [&t] (const std::vector<float>& in) { const int n = (int) in.size() / 2 + 1, m = (int) in.size(); std::vector<float> o ((size_t) n); auto at = [&] (int i) { return i >= 0 && i < m ? in[(size_t) i] : 0.0f; }; for (int i = 0; i < n; ++i) { float y = 0.5f * at (2 * i); for (int j = 0; j < 16; ++j) y += t.c[j] * (at (2 * i - 2 * j - 1) + at (2 * i + 2 * j + 1)); o[(size_t) i] = y; } return o; };
        for (int k = 0; k < WitnessCopies::kMax; ++k) { const auto& a = k == 0 ? r.L : c->L[(size_t) k - 1]; if (a.size() < 256) break; c->L[(size_t) k] = half (a); if (r.R.size() == r.L.size()) c->R[(size_t) k] = half (k == 0 ? r.R : c->R[(size_t) k - 1]); c->n = k + 1; }
        return c;
    }
    inline std::shared_ptr<const void> analyseWitness (const Recording& r) { return std::static_pointer_cast<const void> (makeCopies (r)); }

    // Every plain value that belongs to one note. start() replaces it whole, so a used object cannot differ from a fresh one.
    struct WitnessNote
    {
        int fading = 0, mode = 0, play = 0, turn = 0; mutable int moving = 1; bool first = true, useSmooth = false, vocLive = false; float pendVel = -1, relGain = 1, hit = 1, fmOld = 0, hist[2] {}, pickRandom = 0, speedOld = -1000, velDial = 0.5f, relTime = 10;
        float hold = 0, heldL = 0, heldR = 0, low = 0, high = 0, lowWet = 0, highWet = 0, gritNow = 0, velGain = 0, dcXL = 0, dcXR = 0, dcYL = 0, dcYR = 0;
    };

    class SpiritWitness : public Spirit, private WitnessNote
    {
    public:
        // What plays with nothing loaded: a struck glass-and-reed tone on C4, calculated here.
        static const Recording& builtIn()
        {
            static const Recording r = []
            {
                Recording q; q.name = "Built-in tone"; q.sr = 48000; q.rootHz = 261.6255653; const int n = 48000 * 4; q.L.resize ((size_t) n); q.R.resize ((size_t) n); osc::Rng rng; rng.seed (77);
                struct P { double hz, amp, fall, pan, ph; }; std::vector<P> ps; for (int h = 1; h <= 18; ++h) for (int s = 0; s < 2; ++s) ps.push_back ({ q.rootHz * h * std::pow (2, (s ? 0.8 : -0.2) / 1200), (s ? 0.2 : 0.8) * std::pow (h, -1.25) * (h == 3 || h == 7 ? 1.4 : 1), 0.5 + 0.38 * h, (s ? 0.35 : -0.35) * (h > 1), rng.uni() * 0.1 });
                double pk = 0; std::vector<double> a ((size_t) n), b ((size_t) n);
                for (const auto& p : ps) { const double w = 2 * osc::kPi * p.hz / q.sr; for (int i = 0; i < n; ++i) { const double t = i / q.sr, y = p.amp * std::exp (-t * p.fall) * std::sin (w * i + p.ph * h2 (p.hz)); a[(size_t) i] += y * (1 - p.pan); b[(size_t) i] += y * (1 + p.pan); } }
                for (int i = 0; i < n; ++i) { const double t = i / q.sr, e = std::min (1.0, t / 0.0015) * osc::smooth01 ((float) ((4.0 - t) / 0.8)), k = 0.12 * std::exp (-t * 90) * rng.bi(); a[(size_t) i] = (a[(size_t) i] + k) * e; b[(size_t) i] = (b[(size_t) i] + k) * e; pk = std::max (pk, std::max (std::fabs (a[(size_t) i]), std::fabs (b[(size_t) i]))); }
                for (int i = 0; i < n; ++i) { q.L[(size_t) i] = (float) (a[(size_t) i] / pk); q.R[(size_t) i] = (float) (b[(size_t) i] / pk); }
                q.id = 0x436f6e636c617665ull; q.witnessAux = analyseWitness (q); return q;
            }();
            return r;
        }

        void prepare (double sampleRate, int) override
        {
            sr = sampleRate > 1000 ? sampleRate : 48000; table = &sinc(); (void) builtIn(); osc::twiddle(); life.prepare (sr); tap.sr = sr; fadeLen = std::max (8, (int) (0.003 * sr)); vocoder.prepare (sr); grainLen = (int) (0.07 * sr); dcA = (float) std::exp (-2 * osc::kPi * 4.0 / sr); start ({}, nullptr, 1);
        }
        void start (const NoteInfo& ni, const LayerData* layer, std::uint32_t seed) override
        {
            static_cast<WitnessNote&> (*this) = WitnessNote(); info = ni; ld = layer; rng.seed (seed); life.start(); tap.reset(); src = Source(); main = Player(); ghost = Player(); seam = Region(); lpL = lpR = hpL = hpR = Svf(); pickRandom = rng.uni(); turn = std::max (0, ni.turn);
        }
        void release() override { life.released = true; }
        void choke() override { life.choke (true); }
        bool silent() const override { return (life.released || main.ended || life.forGood) && fading <= 0 && pendVel < 0 && life.still(); }
        unsigned accepts() const override { return acStrike | acFM; }
        void bands (float out[kBands]) const override { tap.bands (out); }

        void render (SpiritBlock& b) override
        {
            using namespace osc; mode = (int) (clampf (b.opt[0], 0, 2) + 0.5f); play = (int) (clampf (b.opt[1], 0, 2) + 0.5f); const bool loop = b.opt[2] >= 0.5f; const int robin = (int) (clampf (b.opt[3], 0, 2) + 0.5f);
            if (first) { choose (robin); hit = info.velocity; }
            velDial = clampf (b.dial[6], 0, 100) * 0.01f; relTime = clampf (b.dial[11], 0, 10); Region g = region (b, loop); const float sp = clampf (b.dial[2], -400, 400) * 0.01f, st = clampf (b.dial[10], 0, 800); const bool stretch = st >= 1.0f; const double same = src.rate / sr;
            auto pitchOf = [&] (int i) { const double hz = clampf (b.pitchHz[i], 1.0f, (float) (0.45 * sr)); return (mode == 0 ? hz / src.root : hz / std::max (1.0, (double) info.hz)) * same; };
            const double clock = stretch ? same * 100.0 / std::max (25.0f, st) : 0.0;       // how fast the place moves on when stretched, before Speed
            if (first) { first = false; main.begin (g, play, sp, stretch); if (! src.ok) main.ended = true; }
            else if (main.stretched != stretch && ! main.ended && fading <= 0) { ghost = main; if (vocLive) { ghost.switchTo (true); vocLive = false; } fading = fadeLen; main.switchTo (stretch); }

            float x[kBlock], y[kBlock], gx[kBlock], gy[kBlock]; int at = b.strikeAt >= 0 && b.strikeAt < kBlock ? b.strikeAt : -1; if (at >= 0) pendVel = b.strikeVel; int hitAt = -1;
            // FM moves the reading place: an index of 8 at the pitch of the sound itself
            float fmPos[kBlock + 1] {}; float fmMax = 0; const bool fm = b.fm != nullptr || fmOld != 0 || hist[0] != 0 || hist[1] != 0;
            if (fm) { const float k = (float) (kFmCycles * src.rate / src.root); for (int i = 0; i < kBlock; ++i) { const float v = b.fm ? clampf (b.fm[i], -4, 4) * k : 0.0f, u = 0.25f * (hist[1] + 2 * hist[0] + v); hist[1] = hist[0]; hist[0] = v; fmPos[i] = u; fmMax = std::max (fmMax, std::fabs (u - fmOld)); fmOld = u; } if (! b.fm && fmMax < 1.0e-6f) fmOld = hist[0] = hist[1] = 0; }
            useSmooth = b.opt[4] >= 0.5f && ! fm; if (vocLive && ! useSmooth) { main.switchTo (main.stretched); vocLive = false; }
            for (int i = 0; i < kBlock;)
            {
                if (pendVel >= 0 && (at < 0 || i >= at) && fading <= 0)
                {
                    ghost = main; if (vocLive) { ghost.switchTo (true); vocLive = false; } main = Player(); main.begin (g, play, sp, stretch); main.ended = ! src.ok; fading = fadeLen; hitAt = i; hit = std::max (0.05f, pendVel); pendVel = -1; at = -1; relGain = 1;
                }
                int e = kBlock; if (at > i) e = at; if (fading > 0) e = std::min (e, i + fading);
                run (main, g, pitchOf, clock, sp, fmPos, fmMax, i, e, x, y);
                if (fading > 0) { run (ghost, g, pitchOf, clock, sp, fmPos, fmMax, i, e, gx, gy); for (int k = i; k < e; ++k) { const float q = smooth01 (1.0f - (float) fading / (float) fadeLen), p = 1 - q; x[k] = x[k] * q + gx[k] * p; y[k] = y[k] * q + gy[k] * p; --fading; } }
                i = e;
            }
            shape (b, x, y);
            float m[kBlock], gain[kBlock]; for (int i = 0; i < kBlock; ++i) { dcYL = flush (dcA * (dcYL + x[i] - dcXL)); dcXL = x[i]; dcYR = flush (dcA * (dcYR + y[i] - dcXR)); dcXR = y[i]; m[i] = 0.5f * (dcYL + dcYR); b.outL[i] = dcYL; b.outR[i] = dcYR; }
            gains (b.outL, b.outR, gain, hitAt); for (int i = 0; i < kBlock; ++i) m[i] *= gain[i]; tap.write (m, kBlock);
        }

        void view (SpiritView& v) const override
        {
            v = SpiritView(); v.level = life.peak; const double n = std::max (1.0, src.len); v.pos = (float) (main.where() / n); auto put = [&] (double p, float l) { if (v.np < 64) { auto& q = v.pt[(size_t) v.np++]; q.x = osc::clampf ((float) (p / n), 0, 1); q.y = l; q.s = (float) src.zone; } };
            if (! main.ended && src.ok) { if (main.stretched && ! vocLive) for (const auto& q : main.grain) { if (q.on) put (q.pos, life.peak * main.window (q.t)); } else { put (main.pos, life.peak * (1 - main.mixNow)); if (main.mixNow > 0) put (main.partner, life.peak * main.mixNow); } }
            if (fading > 0 && ! ghost.ended) put (ghost.where(), life.peak * (float) fading / (float) fadeLen);
        }

    private:
        static constexpr float kGain = 0.30f;
        static double h2 (double x) { return std::fmod (x * 0.37, 6.28); }

        struct Sinc                                                     // one side of the windowed sinc, 512 steps per zero crossing, 16 of them
        {
            static constexpr int S = 512, Z = 16; float k[S * Z + 2]; float row[S + 1][2 * Z];
            Sinc()
            {
                auto i0 = [] (double x) { double s = 1, t = 1; for (int j = 1; j < 40; ++j) { t *= (x / (2 * j)) * (x / (2 * j)); s += t; } return s; };
                for (int i = 0; i <= S * Z + 1; ++i) { const double x = (double) i / S, r = std::min (1.0, x / Z), a = 0.985 * osc::kPi * x; k[i] = (float) (0.985 * (i == 0 ? 1 : std::sin (a) / a) * i0 (8.0 * std::sqrt (1 - r * r)) / i0 (8.0)); }
                k[S * Z] = k[S * Z + 1] = 0;
                for (int f = 0; f <= S; ++f) { double s = 0; for (int j = 0; j < 2 * Z; ++j) { row[f][j] = k[std::min (S * Z, std::abs ((j - Z + 1) * S - f))]; s += row[f][j]; } for (float& v : row[f]) v = (float) (v / s); }
            }
        };
        static const Sinc& sinc() { static const Sinc s; return s; }

        struct Source { bool ok = false; const Recording* r = nullptr; const WitnessCopies* c = nullptr; double rate = 48000, root = 261.6, len = 0; int zone = 0; };
        struct Region { double s = 0, e = 0, ls = 0, le = 0, xf = 0; bool loop = false; float blend = 1; double fin = 0, fout = 0; float gain = 1; double ratio = 1; bool rev = false; };           // samples of the sound; blend: how alike both sides of the seam are

        struct Grain { bool on = false; double pos = 0; float t = 0; };
        struct Player
        {
            double pos = 0, partner = 0; int dir = 1, turns = 0; bool ended = false, stretched = false; float mixNow = 0, in = 1; Grain grain[2]; int clock = 0, next = 0;
            static float window (float t) { return t <= 0 || t >= 1 ? 0.0f : t < 0.5f ? osc::smooth01 (2 * t) : osc::smooth01 (2 - 2 * t); }     // two of them half apart add up to 1
            double where() const { return pos; }
            void begin (const Region& g, int play, float speed, bool st) { dir = (play == 1) != g.rev ? -1 : 1; const bool back = (speed < 0) != (dir < 0); pos = back ? g.e - 1 : g.s; if (g.s > 0.5 || back) in = 0; switchTo (st); }
            void switchTo (bool st) { stretched = st; if (st) { grain[0] = { true, pos, 0.5f }; grain[1] = { true, pos, 0.0f }; next = 0; } }
        };

        void choose (int robin)
        {
            src = Source(); const Recording* r = nullptr; double root = 60; int which = 0;
            if (ld && ! ld->zones.empty())
            {
                const int vel = std::max (1, std::min (127, (int) (info.velocity * 127 + 0.5f))), key = info.note; std::array<int, 3> hitIn { -1, -1, -1 };
                for (int i = 0; i < (int) ld->zones.size(); ++i) { const auto& z = ld->zones[(size_t) i]; if (! z.sound || z.sound->L.size() < 2) continue; if (mode != 1 && (key < z.keyLo || key > z.keyHi || vel < z.velLo || vel > z.velHi)) continue; auto& h = hitIn[(size_t) std::max (0, std::min (2, z.robin))]; if (h < 0) h = i; }
                int have[3], n = 0; for (int i = 0; i < 3; ++i) if (hitIn[(size_t) i] >= 0) have[n++] = hitIn[(size_t) i];
                if (n == 0) return;                                       // no zone here: this key is silent
                which = have[robin == 0 ? 0 : robin == 1 ? turn % n : std::min (n - 1, (int) (pickRandom * (float) n))]; r = ld->zones[(size_t) which].sound.get(); root = ld->zones[(size_t) which].root;
            }
            else if (ld && ld->sound && ld->sound->L.size() >= 2) { r = ld->sound.get(); if (r->rootHz > 0) root = std::floor (69 + 12 * std::log2 (r->rootHz / 440) + 0.5); }
            else { r = &builtIn(); }
            src.r = r; src.ok = true; src.zone = which; src.rate = r->sr > 1000 ? r->sr : 48000; src.len = (double) r->L.size(); src.root = 440 * std::pow (2.0, (root - 69) / 12);
            if (r->rootHz > 0 && std::fabs (12 * std::log2 (r->rootHz / src.root)) < 0.6) src.root = r->rootHz;
            if (r->witnessAux) { const auto* c = static_cast<const WitnessCopies*> (r->witnessAux.get()); if (c->magic == WitnessCopies::kMagic) src.c = c; }
        }

        Region region (const SpiritBlock& b, bool loop)
        {
            using osc::clampf; Region g; if (! src.ok) return g; double a = 0, z = src.len; SliceFx own;
            if (mode == 1)
            {
                const int k = info.note - 36; float s0, s1; if (ld && ! ld->slices.empty()) { const int n = (int) ld->slices.size(), i = ((k % n) + n) % n; if (i < (int) ld->sliceFx.size()) own = ld->sliceFx[(size_t) i]; s0 = ld->slices[(size_t) i]; s1 = i + 1 < n ? ld->slices[(size_t) i + 1] : 1.0f; } else { const int i = ((k % 16) + 16) % 16; s0 = (float) i / 16; s1 = (float) (i + 1) / 16; }
                a = clampf (s0, 0, 1) * src.len; z = clampf (s1, 0, 1) * src.len; if (z < a + 32) z = std::min (src.len, a + 32);
            }
            const double n = z - a, least = std::min (n, 64.0); g.s = a + n * clampf (b.dial[0], 0, 100) * 0.01; g.e = a + n * clampf (b.dial[1], 0, 100) * 0.01; if (g.s > z - least) g.s = z - least; if (g.e < g.s + least) g.e = g.s + least;
            g.loop = loop; if (! own.flat()) { g.rev = own.reverse; g.gain = std::pow (10.0f, clampf (own.gain, -24, 12) / 20); g.ratio = std::pow (2.0, clampf (own.tune, -24, 24) / 12.0); g.fin = (g.e - g.s) * clampf (own.attack, 0, 100) * 0.01; g.fout = (g.e - g.s) * clampf (own.release, 0, 100) * 0.01; }
            const double lb = a + n * clampf (b.dial[3], 0, 100) * 0.01, ll = n * clampf (b.dial[4], 0, 100) * 0.01; g.ls = std::min (std::max (g.s, lb), g.e - 16); g.le = ll > 0.01 ? std::min (g.e, g.ls + std::max (16.0, ll)) : g.e;
            // The cross-fade needs sound outside the loop. Where there is not enough before it (after it, backwards), the loop itself gives way.
            const double len = g.le - g.ls; g.xf = std::min (clampf (b.dial[5], 0, 2000) * 0.001 * src.rate, 0.5 * len); if (play == 2) g.xf = 0;
            if (loop && g.xf > 0) { const bool back = (b.dial[2] < 0) != ((play == 1) != g.rev); if (! back) { const double lack = g.xf - g.ls; if (lack > 0) g.ls += lack; } else { const double lack = g.le + g.xf - src.len; if (lack > 0) g.le -= lack; } g.xf = std::min (g.xf, 0.9 * (g.le - g.ls)); }
            if (loop && g.xf > 1) { if (std::fabs (g.ls - seam.ls) > 0.5 || std::fabs (g.le - seam.le) > 0.5 || std::fabs (g.xf - seam.xf) > 0.5) { g.blend = alike (g); seam = g; } else g.blend = seam.blend; }
            return g;
        }
        // how alike the sound is on both sides of the seam: 1 = the same (plain fade), 0 = strangers (equal-power fade)
        float alike (const Region& g) const
        {
            const auto& x = src.r->L; const int n = (int) x.size(), step = std::max (1, (int) (g.xf / 256)); double ab = 0, aa = 0, bb = 0;
            for (int i = 0; i < 256 && i * step < (int) g.xf; ++i) { const int p = (int) (g.le - g.xf) + i * step, q = (int) (g.ls - g.xf) + i * step; if (p < 0 || q < 0 || p >= n || q >= n) continue; ab += (double) x[(size_t) p] * x[(size_t) q]; aa += (double) x[(size_t) p] * x[(size_t) p]; bb += (double) x[(size_t) q] * x[(size_t) q]; }
            return aa * bb > 1.0e-12 ? osc::clampf ((float) (ab / std::sqrt (aa * bb)), 0, 1) : 0.0f;
        }

        // the sound at place p, read at `step` samples of the sound per output sample
        void read (double p, float step, float& l, float& r) const
        {
            const std::vector<float>*L = &src.r->L, *R = src.r->R.size() == src.r->L.size() ? &src.r->R : nullptr; int lev = 0;
            if (src.c) while (step > 1.9f && lev < src.c->n) { ++lev; step *= 0.5f; p *= 0.5; }
            if (lev > 0) { L = &src.c->L[(size_t) lev - 1]; if (R) R = &src.c->R[(size_t) lev - 1]; }
            l = r = 0; const int n = (int) L->size(); if (! (p > -200 && p < n + 200)) return; const int i = (int) std::floor (p); const float f = (float) (p - i);
            float w[160]; int m, i0;
            if (step <= 1.02f)
            {
                m = 32; i0 = i - 15; const float q = f * Sinc::S; int j = (int) q; if (j >= Sinc::S) j = Sinc::S - 1; const float u = q - (float) j; const float *a = table->row[j], *b = table->row[j + 1]; const auto uu = spec::V4::all (u); for (int k = 0; k < 32; k += 4) { const auto x = spec::V4::at (a + k); (x + (spec::V4::at (b + k) - x) * uu).to (w + k); }
            }
            else
            {
                const int half = std::min (80, (int) (16 * step) + 1); m = 2 * half; i0 = i - half + 1; const float shrink = 1.0f / step; float sum = 0;
                const float edge = 16.0f * step > 80.0f ? 1.0f / 80.0f : 0.0f;                        // cut short: close the ends with a window of its own
                using spec::V4; using spec::U4; static const float four[4] = { 0, 1, 2, 3 }; const V4 one = V4::all (1), zero = V4::all (0), sc = V4::all (shrink * Sinc::S), lim = V4::all ((float) (Sinc::S * Sinc::Z)), ed = V4::all (edge), first = V4::at (four) + V4::all ((float) (1 - half) - f);
                V4 total = zero;
                for (int k = 0; k < m; k += 4)      // four weights at a time; what lies past the last one is left out below
                {
                    const V4 d = (first + V4::all ((float) k)).abs(), x = d * sc; const U4 j = U4::whole (least (x, lim)); std::uint32_t at[4]; j.to (at); float a[4], b[4]; for (int q = 0; q < 4; ++q) { const int z = std::min ((int) at[q], Sinc::S * Sinc::Z - 1); a[q] = table->k[z]; b[q] = table->k[z + 1]; }
                    const V4 lo = V4::at (a); V4 v = above (lim, x, lo + (V4::at (b) - lo) * (x - j.real()), zero); if (edge > 0) { const V4 e = least (one, d * ed), h = one - e * e; v = v * h * h; }
                    if (k + 4 > m) { float t[4]; v.to (t); for (int q = m - k; q < 4; ++q) t[q] = 0; v = V4::at (t); }
                    v.to (w + k); total = total + v;
                }
                sum = spec::sum4 (total); if (sum > 1.0e-6f) { const V4 g = V4::all (1 / sum); for (int k = 0; k < m; k += 4) (V4::at (w + k) * g).to (w + k); }
            }
            int k0 = 0, k1 = m; if (i0 < 0) k0 = std::min (m, -i0); if (i0 + m > n) k1 = std::max (k0, n - i0);
            auto sum = [&] (const float* s) { auto a = spec::V4::all (0); int k = k0; for (; k + 4 <= k1; k += 4) a = a + spec::V4::at (w + k) * spec::V4::at (s + k); float y = spec::sum4 (a); for (; k < k1; ++k) y += w[k] * s[k]; return y; };
            l = sum (L->data() + i0); r = R ? sum (R->data() + i0) : l;
        }

        // keeps the place inside the sound or the loop; false when it has run out
        bool keep (Player& p, const Region& g) const
        {
            if (g.loop)
            {
                const double len = std::max (1.0, g.le - g.ls);
                if (play == 2) { for (int k = 0; k < 4 && (p.pos >= g.le || (p.pos < g.ls && p.turns > 0)); ++k) { if (p.pos >= g.le) { p.pos = std::max (g.ls, 2 * g.le - p.pos - 1.0e-6); } else { p.pos = std::min (g.le - 1, 2 * g.ls - p.pos); } p.dir = -p.dir; ++p.turns; } if (p.pos < g.s) { p.pos = std::min (g.le - 1, 2 * g.s - p.pos); p.dir = -p.dir; ++p.turns; } }
                else if (moving > 0) { if (p.pos >= g.le) { p.pos -= len; if (p.pos >= g.le || p.pos < g.ls) p.pos = g.ls + std::fmod (std::max (0.0, p.pos - g.ls), len); } }
                else if (p.pos < g.ls) { p.pos += len; if (p.pos < g.ls || p.pos >= g.le) p.pos = g.le - 1 - std::fmod (std::max (0.0, g.ls - p.pos), len); }
                return true;
            }
            if (play == 2 && p.turns == 0 && (moving > 0 ? p.pos >= g.e - 1 : p.pos <= g.s)) { p.pos = moving > 0 ? std::max (g.s, 2 * (g.e - 1) - p.pos) : std::min (g.e - 1, 2 * g.s - p.pos); p.dir = -p.dir; p.turns = 1; return true; }
            return moving > 0 ? p.pos < g.e - 1 : p.pos > g.s;
        }

        template <class PitchFn> void run (Player& p, const Region& g, const PitchFn& pitchOf, double clock, float speed, const float* fm, float fmMax, int i0, int i1, float* x, float* y)
        {
            using namespace osc; if (p.ended) { for (int i = i0; i < i1; ++i) x[i] = y[i] = 0; return; }
            const float speedFrom = speedOld < -900 ? speed : speedOld;
            for (int i = i0; i < i1; ++i)
            {
                const float sp = speedFrom + (speed - speedFrom) * (float) (i + 1) / kBlock; const double pitch = pitchOf (i) * std::fabs (sp) * g.ratio; const int way = (sp < 0 ? -1 : 1) * p.dir; moving = way; const double move = (p.stretched ? clock * std::fabs (sp) : pitch) * way; const float step = (float) pitch + fmMax; float l = 0, r = 0; p.mixNow = 0;
                if (! p.stretched)
                {
                    read (p.pos + fm[i], step, l, r);
                    if (g.loop && g.xf > 1)
                    {
                        float q = 0; double o = 0; const double len = g.le - g.ls; if (way > 0 && p.pos > g.le - g.xf) { q = (float) ((p.pos - (g.le - g.xf)) / g.xf); o = p.pos - len; } else if (way < 0 && p.pos < g.ls + g.xf) { q = (float) ((g.ls + g.xf - p.pos) / g.xf); o = p.pos + len; }
                        if (q > 0) { q = clampf (q, 0, 1); float l2, r2; read (o + fm[i], step, l2, r2); const float a = sin1 (0.25f * (1 - q)), b = sin1 (0.25f * q), k = 1 / std::sqrt (1 + 2 * g.blend * a * b); l = (l * a + l2 * b) * k; r = (r * a + r2 * b) * k; p.mixNow = q; p.partner = o; }
                    }
                }
                else if (useSmooth && &p == &main) smooth (p, g, pitch, way, step, l, r);
                else
                {
                    const float dt = 1.0f / (float) grainLen; for (auto& q : p.grain) if (q.on) { const float w = Player::window (q.t); if (w > 0) { float a, b; read (q.pos + fm[i], step, a, b); l += w * a; r += w * b; } q.pos += pitch * way; q.t += dt; if (q.t >= 1) q.on = false; }
                    if (! p.grain[p.next].on) { auto& q = p.grain[p.next]; const auto& o = p.grain[1 - p.next]; q.on = true; q.t = std::max (0.0f, o.on ? o.t - 0.5f : 0.0f); q.pos = o.on ? align (p.pos, o.pos) : p.pos; p.next = 1 - p.next; }
                }
                // a cut in the middle of a sound gets a short edge, so that it does not click
                float e = 1; if (! g.loop) { const double rate = std::max (1.0e-6, std::fabs (move)), left = way > 0 ? g.e - 1 - p.pos : p.pos - g.s; if (! (play == 2 && p.turns == 0)) e = clampf ((float) (left / (rate * 0.002 * sr)), 0, 1); }
                if (p.in < 1) { e *= smooth01 (p.in); p.in += (float) (1 / (0.0012 * sr)); }
                if (g.gain != 1 || g.fin > 0 || g.fout > 0) { const double in_ = way > 0 ? p.pos - g.s : g.e - 1 - p.pos, out_ = way > 0 ? g.e - 1 - p.pos : p.pos - g.s; if (g.fin > 0) e *= clampf ((float) (in_ / g.fin), 0, 1); if (g.fout > 0) e *= clampf ((float) (out_ / g.fout), 0, 1); e *= g.gain; }
                x[i] = l * e; y[i] = r * e; p.pos += move;
                if (! keep (p, g)) { p.ended = true; for (int k = i + 1; k < i1; ++k) x[k] = y[k] = 0; break; }
            }
            if (i1 == kBlock && &p == &main) speedOld = speed;
        }
        // one sample of the smooth stretch. The window laid at p reads on from p at the note's own pitch, so a note opens on the sound as it is.
        void smooth (const Player& p, const Region& g, double pitch, int way, float step, float& l, float& r)
        {
            const int n = vocoder.size(), hop = vocoder.step(); const double ahead = pitch * way * (n / 2);
            auto lay = [&] (double centre)
            {
                vocoder.frame ([&] (int k, float& a, float& b)
                {
                    double q = centre + (double) (k - n / 2) * pitch * way;
                    if (g.loop) { const double len = std::max (1.0, g.le - g.ls); if (way > 0 && q >= g.le) q = g.ls + std::fmod (q - g.ls, len); else if (way < 0 && q < g.ls) q = g.le - std::fmod (g.ls - q, len); }
                    else if (q < g.s || q >= g.e) { a = b = 0; return; }
                    read (q, step, a, b);
                });
            };
            if (! vocLive)          // the three windows that would already be sounding
            {
                vocoder.reset(); vocLive = true;
                for (int j = 3; j >= 0; --j) lay (p.pos + ahead - pitch * way * (j * hop));
            }
            else if (vocoder.due()) lay (p.pos + ahead);
            vocoder.next (l, r);
        }
        // where a new grain starts: near `want`, at the place that carries on most smoothly from where the other grain is reading
        double align (double want, double from) const
        {
            const auto& x = src.r->L; const int n = (int) x.size(), reach = (int) (0.006 * src.rate), len = (int) (0.010 * src.rate), base = (int) from; if (base < 0 || base + len >= n || n < 4 * len) return want;
            const int stride = std::max (1, len / 96), hop = std::max (1, reach / 90); double best = -1e9; int at = 0;
            auto score = [&] (int d) { const int q = (int) want + d; if (q < 0 || q + len >= n) return -1.0e9; double ab = 0, bb = 1e-9; for (int k = 0; k < len; k += stride) { const double u = x[(size_t) (base + k)], v = x[(size_t) (q + k)]; ab += u * v; bb += v * v; } return ab / std::sqrt (bb); };
            for (int d = -reach; d <= reach; d += hop) { const double s = score (d) * (1 - 0.05 * std::abs (d) / reach); if (s > best) { best = s; at = d; } }
            const int mid = at; for (int d = mid - hop + 1; d < mid + hop; ++d) { const double s = score (d); if (s > best) { best = s; at = d; } }
            return best > -1.0e8 ? std::floor (want) + at + (from - std::floor (from)) : want;
        }

        struct Svf { float a = 0, b = 0; void run (float x, float g, float k, float& lo, float& hi) { const float h = 1 / (1 + g * (g + k)); hi = (x - (g + k) * a - b) * h; const float bp = g * hi + a; a = osc::flush (g * hi + bp); lo = g * bp + b; b = osc::flush (g * bp + lo); } };

        void shape (const SpiritBlock& b, float* x, float* y)          // grit, low cut, high cut
        {
            using osc::clampf; const float gr = clampf (b.dial[9], 0, 100) * 0.01f, lc = clampf (b.dial[7], 20, 2000), hc = clampf (b.dial[8], 200, 20000);
            if (gr > 0 || gritNow > 0)
            {
                for (int i = 0; i < kBlock; ++i)
                {
                    const float g = gritNow + (gr - gritNow) * (float) (i + 1) / kBlock, wet = std::min (1.0f, g * 8), wait = (float) (sr / 48000.0) * (1 + 15 * g * g), steps = osc::exp2f_ (11 - 8.5f * g); hold += 1;
                    if (hold >= wait) { hold -= wait; if (hold > wait) hold = 0; const float d = 1 + 2 * g; auto q = [&] (float v) { v = clampf (v * d, -3, 3); v = v / (1 + 0.35f * std::fabs (v)) * (1 + 0.35f) / (1 + 0.5f * g); const float s = v * steps; return (s < 0 ? -std::floor (0.5f - s) : std::floor (s + 0.5f)) / steps; }; heldL = q (x[i]); heldR = q (y[i]); }
                    x[i] += (heldL - x[i]) * wet; y[i] += (heldR - y[i]) * wet;
                }
                gritNow = gr;
            }
            auto tune = [&] (float hz) { return (float) std::tan (osc::kPi * std::min (0.45 * sr, (double) hz) / sr); }; const float gl = tune (lc), gh = tune (hc), wl = osc::smooth01 ((lc - 20) / 5), wh = osc::smooth01 ((20000 - hc) / 2000);
            if (low == 0) { low = gl; high = gh; lowWet = wl; highWet = wh; }
            const bool doL = wl > 0 || lowWet > 0, doH = wh > 0 || highWet > 0;
            if (doL || doH) for (int i = 0; i < kBlock; ++i)
            {
                const float f = (float) (i + 1) / kBlock; float lo, hi;
                if (doL) { const float g = low + (gl - low) * f, w = lowWet + (wl - lowWet) * f; hpL.run (x[i], g, 1.4142f, lo, hi); x[i] += (hi - x[i]) * w; hpR.run (y[i], g, 1.4142f, lo, hi); y[i] += (hi - y[i]) * w; }
                if (doH) { const float g = high + (gh - high) * f, w = highWet + (wh - highWet) * f; lpL.run (x[i], g, 1.4142f, lo, hi); x[i] += (lo - x[i]) * w; lpR.run (y[i], g, 1.4142f, lo, hi); y[i] += (lo - y[i]) * w; }
            }
            low = gl; high = gh; lowWet = wl; highWet = wh;
        }

        void gains (float* l, float* r, float* gain, int hitAt)     // velocity, release, strike and choke; the same for both sides
        {
            const float v = velDial, vg = 1 - v + v * hit * std::sqrt (hit); if (velGain <= 0) velGain = vg; float p = 0;
            const float rel = relTime < 9.95f && life.released && mode != 2 ? (float) std::exp (-6.9 / (std::max (0.003f, relTime) * sr)) : 1.0f; for (int i = 0; i < kBlock; ++i) { relGain *= rel; gain[i] = kGain * (velGain + (vg - velGain) * (float) (i + 1) / kBlock) * relGain; } if (relGain < 1.0e-5f) relGain = 0; velGain = vg;
            life.gains (gain, kBlock, hitAt, 0.0f); for (int i = 0; i < kBlock; ++i) { l[i] = osc::clampf (l[i] * gain[i], -4, 4); r[i] = osc::clampf (r[i] * gain[i], -4, 4); p = std::max (p, std::max (std::fabs (l[i]), std::fabs (r[i]))); } life.meter (p, kBlock);
        }

        double sr = 48000; int fadeLen = 144, grainLen = 3360; const Sinc* table = nullptr; NoteInfo info; const LayerData* ld = nullptr; osc::Rng rng; osc::Life life; osc::Tap tap;
        Source src; Player main, ghost; Region seam; SmoothStretch vocoder; Svf lpL, lpR, hpL, hpR; float dcA = 0.999f;
    };
}
