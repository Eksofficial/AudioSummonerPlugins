#pragma once

// Cabal: Dust, the granular engine. Plain C++, no JUCE.
// Up to 64 grains from a fixed pool read the layer's Recording (or the built-in sound). Every grain is read through a 32-point
// windowed sinc whose cutoff follows the speed, from a copy of the sound at half, a quarter ... of its rate when the speed is over
// two, so grains pitched up do not alias. Those copies, the loudness and the pitch come from analyseDust(), run off the audio thread.
// A cloud of more than 20 grains uses 16 points for the new ones.
// The level is held from the number of grains expected at once and the power of the window, so Density and Size keep it; where grains fall on
// each other in step (no Spray, a steady clock) a slow follower takes the difference out again.
//
// Option 5, Horde: 1 Curious, 2 Mischief, 3 Panic, 4 Fury, 5 Joy. The grains give way to Gnomicide's gnomes (GnomicideVoice.h: its
// syllables, vowels, babble, moods and phrases), here six of them. As Mimic they say pieces of the layer's sound, played high from where
// Position (with Scan and Spray) points, mixed with babble. Density sets how much they talk, Size the length of a syllable, Stereo how far
// apart they stand. A strike frightens them: a beat late they all shriek, hush, and sometimes one says "ow".
//
// Options 6, 7 and 8, a filter for each grain: 6 type (none, low, band, high), 7 cutoff (-50..50, 1 kHz at 0), 8 how far each grain's
// cutoff strays (%, up to three octaves either way). The Horde does not use them.

#include "SpiritRelic.h"
#include "GnomicideVoice.h"

namespace cnc
{
    namespace dust
    {
        constexpr int kGrains = 64, kTaps = 32, kFew = 16, kCrowd = 20, kPhases = 128, kCuts = 8, kWin = 512; constexpr std::uint32_t kMagic = 0x44555354;
        struct Analysis { std::uint32_t magic = kMagic; double rootHz = 0; float gain = 1; std::vector<std::vector<float>> L, R; };   // [0] = half the rate, [1] = a quarter ...; R empty = mono

        // sinc tables: 8 cutoffs from the full band down to half of it, 128 places between two samples (read with a line between them)
        template <int T> struct Sinc
        {
            std::vector<float> t = std::vector<float> ((size_t) (kCuts * (kPhases + 1) * T));
            Sinc()
            {
                for (int c = 0; c < kCuts; ++c) for (int p = 0; p <= kPhases; ++p)
                {
                    const double fc = std::exp2 (-(c == 0 ? 0.0 : c + 0.35) / kCuts) - (c == 0 ? 0.0 : T == kTaps ? 0.06 : 0.1), fr = (double) p / kPhases; double sum = 0; float* k = &t[(size_t) ((c * (kPhases + 1) + p) * T)];
                    for (int i = 0; i < T; ++i) { const double x = i - (T / 2 - 1) - fr, u = x / (T / 2), w = std::abs (u) < 1 ? 0.40243 + 0.49804 * std::cos (spec::kPi * u) + 0.09831 * std::cos (spec::kTau * u) + 0.00122 * std::cos (3 * spec::kPi * u) : 0, y = spec::kPi * x * fc; const double v = w * (std::abs (y) < 1.0e-9 ? 1 : std::sin (y) / y); k[i] = (float) v; sum += v; }
                    for (int i = 0; i < T; ++i) k[i] = (float) (k[i] / sum);
                }
            }
            static const Sinc& get() { static const Sinc s; return s; }
        };
    }

    // The slower copies, loudness and pitch of a sound. Off the audio thread; well under a second for 30 s.
    inline std::shared_ptr<const void> analyseDust (const Recording& rec, std::atomic<float>* progress)
    {
        auto out = std::make_shared<dust::Analysis>(); auto& a = *out; const size_t len = rec.L.size(); const bool stereo = rec.R.size() >= len && ! rec.R.empty();
        if (len < 64) { if (progress != nullptr) progress->store (1); return nullptr; }
        std::vector<float> mono (len); for (size_t i = 0; i < len; ++i) { mono[i] = stereo ? 0.5f * (rec.L[i] + rec.R[i]) : rec.L[i]; if (! std::isfinite (mono[i])) mono[i] = 0; }
        a.rootHz = rec.rootHz > 10 ? rec.rootHz : spec::detectPitch (mono, rec.sr, progress, 0.6f);
        std::vector<float> loud; const size_t hop = std::max ((size_t) 64, (size_t) (rec.sr * 0.02));
        for (size_t i = 0; i < len; i += hop) { double e = 0; const size_t n = std::min (hop, len - i); for (size_t j = i; j < i + n; ++j) { const double l = rec.L[j], r = stereo ? rec.R[j] : l; if (std::isfinite (l + r)) e += 0.5 * (l * l + r * r); } loud.push_back ((float) std::sqrt (e / n)); }
        std::sort (loud.begin(), loud.end()); a.gain = (float) (0.066 / std::max ({ 1.0e-5, (double) loud[(loud.size() - 1) * 9 / 10], 0.3 * loud.back() }));
        constexpr int H = 79; double h[2 * H + 1], sum = 0; for (int i = -H; i <= H; ++i) { const double x = i * spec::kPi * 0.463, w = 0.42 + 0.5 * std::cos (spec::kPi * i / (H + 1)) + 0.08 * std::cos (spec::kTau * i / (H + 1)); h[i + H] = w * (i == 0 ? 1 : std::sin (x) / x); sum += h[i + H]; }
        for (auto& x : h) x /= sum;
        for (int m = 0; m < 6; ++m)
        {
            for (int c = 0; c < (stereo ? 2 : 1); ++c)
            {
                const auto& x = m == 0 ? (c == 0 ? rec.L : rec.R) : (c == 0 ? a.L : a.R)[(size_t) m - 1]; const long n = (long) std::min (x.size(), m == 0 ? len : x.size()); std::vector<float> y ((size_t) ((n + 1) / 2));
                for (long i = 0; i < (long) y.size(); ++i) { double v = 0; for (long j = std::max (0L, 2 * i - H); j <= std::min (n - 1, 2 * i + H); ++j) v += x[(size_t) j] * h[j - 2 * i + H]; y[(size_t) i] = std::isfinite (v) ? (float) v : 0.0f; }
                (c == 0 ? a.L : a.R).push_back (std::move (y));
            }
            if (progress != nullptr) progress->store (0.6f + 0.4f * (float) (m + 1) / 6.0f);
        }
        return out;
    }

    class SpiritDust final : public Spirit
    {
    public:
        static std::shared_ptr<const Recording> builtIn()   // the built-in sound with its slower copies, made once
        {
            static const std::shared_ptr<const Recording> r = [] { auto c = std::make_shared<Recording> (*spec::builtInSound()); c->analysis = analyseDust (*c, nullptr); return std::shared_ptr<const Recording> (c); }();
            return r;
        }
        void prepare (double rate, int) override { sr = rate; fallback = builtIn(); sinc = dust::Sinc<dust::kTaps>::get().t.data(); sincFew = dust::Sinc<dust::kFew>::get().t.data(); ear.prepare (sr); end.prepare (sr); start (NoteInfo(), nullptr, 1); }

        void start (const NoteInfo& ni, const LayerData* ld, std::uint32_t seed) override
        {
            info = ni; rec = ld != nullptr && ld->sound != nullptr && ld->sound->L.size() >= 64 ? ld->sound.get() : fallback.get();
            const auto* a = static_cast<const dust::Analysis*> (rec->analysis.get()); an = a != nullptr && a->magic == dust::kMagic ? a : nullptr;
            len = (double) rec->L.size(); stereo = ! rec->R.empty() && rec->R.size() >= rec->L.size(); srIn = rec->sr > 1000 ? rec->sr : 48000; root = rec->rootHz > 10 ? rec->rootHz : an != nullptr && an->rootHz > 10 ? an->rootHz : 261.6256;
            gain = an != nullptr ? an->gain : glance();
            rng.seed (seed); frng.seed (seed * 2654435761u + 5u); for (auto& g : grain) g.on = false;
            end.start(); ear.reset(); vel = spec::velGain (ni.velocity); lastRand = rng.uni(); travel = 0; next = 0; burst = 0; burstNext = 0; pitchNow = -1000; fresh = true; shape[0] = shape[1] = shape[2] = -1; moving = false; scanAt = 0; blockHz = ni.hz;
            for (int c = 0; c < 2; ++c) dcX[c] = dcY[c] = 0;
            apart = pSum = pApart = 0; even = 1;
            gather (seed);
        }
        void release() override { end.released = true; }
        void choke() override { end.choked = true; }
        bool silent() const override { return end.over(); }
        unsigned accepts() const override { return acStrike | acFM; }
        void bands (float out[kBands]) const override { ear.get (out); }

        void render (SpiritBlock& b) override
        {
            for (int i = 0; i < kBlock; ++i) b.outL[i] = b.outR[i] = 0;
            window (b);
            if (const int mood = (int) std::lround (std::clamp (b.opt[5], 0.0f, 5.0f)); mood > 0) { horde (b, mood - 1); return; }
            // ---- the speed of a grain at the note's pitch, for each sample
            const float st = std::clamp (b.dial[4], -24.0f, 24.0f), from = pitchNow < -999 ? st : pitchNow; pitchNow = st;
            float speed[kBlock]; const double k0 = std::exp2 (from / 12.0) * srIn / (root * sr), k1 = std::exp2 (st / 12.0) * srIn / (root * sr); double sum = 0;
            for (int i = 0; i < kBlock; ++i)
            {
                const double hz = spec::okHz (b.pitchHz != nullptr ? b.pitchHz[i] : info.hz); double v = hz * (k0 + (k1 - k0) * (i + 1) / kBlock); sum += v;
                if (b.fm != nullptr) { const float f = b.fm[i]; v *= 1.0f + 1.5f * (f > -2.0f ? (f < 2.0f ? f : 2.0f) : -2.0f); }
                speed[i] = (float) v;
            }
            const double mean = std::max (1.0e-6, sum / kBlock); blockHz = (float) mean;

            // ---- when the next grains start
            const double size = std::clamp (b.dial[6], 2.0f, 1000.0f) * 0.001 * sr, wantGap = sr / std::clamp (b.dial[3], 0.5f, 400.0f), gap = std::max (wantGap, size / 56.0); const bool steady = std::lround (b.opt[1]) == 1;
            const double over = size / gap; level = (float) (1.0 / std::sqrt (winPower * std::sqrt (1.0 + over * over)));
            const float pos = spec::pct (b.dial[0]); travel += std::clamp (b.dial[2], -200.0f, 200.0f) * 0.01 * kBlock / sr * srIn / len; travel -= std::floor (travel);
            const int mode = (int) std::lround (b.opt[0]); double at = pos + travel; if (mode == 1) at += lastRand; else if (mode == 2) at += (info.note - 60) / 60.0;
            if (at < 0 || at > 1) at -= std::floor (at);
            scanAt = (float) at;
            if (next > gap * 1.7) next = gap * (steady ? 1.0 : 0.35 + 1.3 * rng.uni());
            if (! end.done)
            {
                while (next < kBlock) { spawn (b, next, at, mean, size, 1.0f); next += gap * (steady ? 1.0 : 0.35 + 1.3 * rng.uni()); }
                next -= kBlock;
                if (b.strikeAt >= 0 && b.strikeAt < kBlock) { end.strike(); vel = spec::velGain (b.strikeVel > 0 ? b.strikeVel : info.velocity); burst = 4 + (int) (8 * std::clamp (b.strikeVel, 0.0f, 1.0f)); burstNext = b.strikeAt; }
                while (burst > 0 && burstNext < kBlock) { spawn (b, burstNext, at, mean, size, 0.6f + 0.35f / (float) std::sqrt (1.0 + over)); --burst; burstNext += sr * (0.001 + 0.007 * rng.uni()); }
                if (burst > 0) burstNext -= kBlock;
            }
            for (auto& g : grain) if (g.on) { if (g.few) play<dust::kFew> (g, sincFew, speed, b.outL, b.outR); else play<dust::kTaps> (g, sinc, speed, b.outL, b.outR); }
            // ---- the sum against its grains one by one
            double sumP = 0; for (int i = 0; i < kBlock; ++i) { if (! (std::abs (b.outL[i]) < 1.0e4f)) b.outL[i] = 0; if (! (std::abs (b.outR[i]) < 1.0e4f)) b.outR[i] = 0; }   // (a broken sample in the file)
            if (! (apart < 1.0e8)) apart = 0;
            for (int i = 0; i < kBlock; ++i) sumP += b.outL[i] * b.outL[i] + b.outR[i] * b.outR[i];
            { const double k = kBlock / (0.12 * sr); pSum += (sumP - pSum) * k; pApart += (apart - pApart) * k; apart = 0; if (pSum < 1.0e-20) pSum = 0; if (pApart < 1.0e-20) pApart = 0; }
            const double off = 0.5 * std::log ((pApart + 1.0e-9) / (pSum + 1.0e-9)), ease = off > 0.35 ? off - 0.35 : off < -0.35 ? off + 0.35 : 0; const float to = (float) std::exp (std::clamp (ease, -1.4, 1.2)), d = (to - even) / kBlock;
            for (int i = 0; i < kBlock; ++i) { even += d; b.outL[i] *= even; b.outR[i] *= even; }
            // ---- no DC (a slowed grain can hold some), the ending
            float* const ch[2] = { b.outL, b.outR }; const float r = (float) (1.0 - spec::kTau * 6.0 / sr);
            for (int c = 0; c < 2; ++c) { for (int j = 0; j < kBlock; ++j) { const float x = ch[c][j]; const float y = x - dcX[c] + r * dcY[c]; dcX[c] = x; dcY[c] = y; ch[c][j] = y; } if (std::abs (dcY[c]) < 1.0e-15f) dcY[c] = 0; }
            end.run (b.outL, b.outR, kBlock); ear.run (b.outL, b.outR, kBlock); fresh = false;
        }

        void view (SpiritView& v) const override
        {
            v.na = v.nb = v.np = 0; v.pos = scanAt; v.level = end.peak;
            for (const auto& x : syl) if (x.on && x.wait <= 0 && v.np < 64) v.pt[(size_t) v.np++] = { (float) (wrap (x.origin + (x.n - x.delay) * srIn / sr) / len), x.pan, 1.0f - (float) x.n / (float) x.len, 12.0f };
            for (const auto& g : grain) if (g.on && g.wait <= 0 && v.np < 64) v.pt[(size_t) v.np++] = { (float) std::clamp (g.pos / len, 0.0, 1.0), g.pan, winAt (g.age * g.inc) * g.amp / std::max (1.0e-6f, level * gain), 12.0f * std::log2 (g.ratio) + pitchNow };
        }
        int playing() const { int n = 0; for (auto& g : grain) n += g.on; for (auto& v : syl) n += v.on; return n; }

    private:
        // ---- the Horde
        static constexpr int kGnomes = 6, kSyl = 18;
        static constexpr double kMimic = 0.6, kBabble = 0.35, kSqueak = 0.6, kLoud = 0.04;   // Gnomicide's defaults; kLoud: its input level, "loud enough"
        static constexpr double kSay[5] = { 0.8, 0.6, 0.34, 0.28, 0.62 };   // the moods brought near each other
        struct Gnomeling : gnm::voice::Syllable { double origin = 0; float gl = 1, gr = 1, pan = 0; int wait = 0; };   // origin: where in the sound it began

        double wrap (double p) const { p = std::fmod (p, len); return p < 0 ? p + len : p; }

        void gather (std::uint32_t seed)
        {
            hseed = seed; said = 1; hrng.seed (seed); frightIn = -1; frightT = quietT = 0; owT = -1; duck = 1;
            for (auto& v : syl) v = Gnomeling();
            for (int i = 0; i < kGnomes; ++i) { speaker[(size_t) i] = {}; speaker[(size_t) i].left = 2 + hrng.below (5); speaker[(size_t) i].wait = i == 0 ? 0.0 : hrng.range (0.02, 0.35); }   // they talk from the start of the note
        }

        // one syllable from gnome g, `at` samples into the block (Gnomicide's say())
        void say (const SpiritBlock& b, const gnm::voice::Mood& M, int g, int kind, double lenS, double loud, double glide, int at, bool phrased)
        {
            namespace gv = gnm::voice;
            Gnomeling* v = nullptr; for (auto& x : syl) if (! x.on) { v = &x; break; }
            if (v == nullptr) { v = &syl[0]; for (auto& x : syl) if ((double) x.n / x.len > (double) v->n / v->len) v = &x; }   // steal the oldest
            const bool words = kind == gv::kTalk || kind == gv::kGiggle;
            const double jit = hrng.bip(), tune = hrng.bip();
            const double st = gv::pitch (5.0 + 12.0 * kSqueak, M, gv::gnomeSt (g, hseed), jit, words, kMimic, kind) + std::clamp (b.dial[4], -24.0f, 24.0f) + std::clamp (b.dial[9], 0.0f, 100.0f) * 0.01 * tune;
            const int pulses = 3 + hrng.below (4);
            v->begin (sr, kind, st, glide, lenS, pulses);
            // where in the sound: a phrase carries on through it (Mimic), the others take a piece from just before
            const double now = here + hrng.bip() * 0.5 * std::clamp (b.dial[1], 0.0f, 2000.0f) * 0.001 * srIn, back = v->need() + hrng.uni() * 1.2 * sr;
            v->origin = now - back * srIn / sr;
            if (words)
            {
                double pos = now - hrng.range (0.05, 0.6) * srIn;
                if (phrased)
                {
                    auto& s = speaker[(size_t) g];
                    if (s.cursor < 0) s.cursor = wrap (now - hrng.range (0.4, 1.0) * srIn);
                    pos = s.cursor;
                    s.cursor = wrap (s.cursor + v->len * 0.5 * (v->rate + v->rateEnd) * bend * srIn / sr);
                }
                v->origin = pos;
            }
            v->origin = wrap (v->origin); v->delay = 0; v->plain = words ? kMimic : 0.0; v->norm = gain * 1.2;
            v->throat (sr, M, st, kBabble, kSqueak, kLoud, gv::vowelFor (kind, hrng));
            v->f0 *= root / 261.6256;   // (the speed follows the note from the sound's root; the babble from middle C)
            v->gain = vel * loud * M.loud * kSay[said];
            v->pan = (float) (gv::gnomeAz (g, hseed) * spec::pct (b.dial[5])); v->gl = std::sqrt (1 - v->pan); v->gr = std::sqrt (1 + v->pan);
            v->wait = at; v->on = true;
        }

        void horde (SpiritBlock& b, int mood)
        {
            namespace gv = gnm::voice;
            const double dt = kBlock / sr, talk = std::sqrt (std::clamp (b.dial[3], 0.5f, 400.0f) / 20.0f), sylK = std::clamp (std::clamp (b.dial[6], 2.0f, 1000.0f) / 120.0f, 0.35f, 4.0f);
            travel += std::clamp (b.dial[2], -200.0f, 200.0f) * 0.01 * dt * srIn / len; travel -= std::floor (travel);
            const int mode = (int) std::lround (b.opt[0]); double at = spec::pct (b.dial[0]) + travel; if (mode == 1) at += lastRand; else if (mode == 2) at += (info.note - 60) / 60.0;
            if (at < 0 || at > 1) at -= std::floor (at);
            scanAt = (float) at; here = at * len;
            bend = std::clamp (spec::okHz (b.pitchHz != nullptr ? b.pitchHz[0] : info.hz) / root, 1.0 / 32.0, 16.0);
            if (! end.done)
            {
                // a fright: a beat late they all shriek, then hush, and perhaps an "ow" (Gnomicide's scatter() and scream())
                if (b.strikeAt >= 0 && b.strikeAt < kBlock) { end.strike(); vel = spec::velGain (b.strikeVel > 0 ? b.strikeVel : info.velocity); frightIn = hrng.range (0.08, 0.22); frightT = 2.0 + 1.2 * hrng.uni(); }
                said = frightT > 0 ? 2 : mood;   // (shrieks are Panic's)
                const gv::Mood& M = gv::mood (frightT > 0 ? 2 : mood);
                if (frightT > 0) frightT -= dt;
                if (frightIn > 0 && (frightIn -= dt) <= 0)
                {
                    for (int i = 0; i < kGnomes; ++i) { const double sec = hrng.range (0.1, 0.22), glide = hrng.range (1.05, 1.3); say (b, M, i, gv::kShriek, sec * sylK, 1.1, glide, 0, false); speaker[(size_t) i].left = 0; }
                    quietT = hrng.range (0.7, 1.4);
                    owT = hrng.chance (0.5) ? quietT + hrng.range (0.1, 0.4) : -1.0;
                }
                if (quietT > 0) { quietT -= dt; duck += (0.05 - duck) * 0.1; }   // (0.1 a block of 32: Gnomicide's 0.2 a block of 64)
                else duck += (1.0 - duck) * dt / 1.5;
                if (owT > 0 && (owT -= dt) <= 0) say (b, M, hrng.below (kGnomes), gv::kOw, 0.35 * sylK, 1.3, 0.75, 0, false);
                for (int i = 0; i < kGnomes; ++i)
                {
                    auto& s = speaker[(size_t) i];
                    s.wait -= dt * talk * duck;
                    if (s.wait > 0) continue;
                    gv::phrase (s, M, hrng, 1.0 + 0.15 * kGnomes, sylK, [&] (int kind, double sec, double loud, double glide) { say (b, M, i, kind, sec, loud, glide, 0, true); });
                }
            }
            const float* xL = rec->L.data(); const float* xR = stereo ? rec->R.data() : nullptr; const long n = (long) rec->L.size(); const double step = srIn / sr;
            for (auto& v : syl)
            {
                if (! v.on) continue;
                for (int i = v.wait; i < kBlock && v.on; ++i)
                {
                    const float y = (float) v.tick (sr, kLoud, hrng, bend, [&] (double delay)
                    {
                        const double p = wrap (v.origin + (v.n - delay) * step); const long k = std::min ((long) p, n - 1), j = k + 1 < n ? k + 1 : 0; const float f = (float) (p - (double) k);
                        float x = xL[k] + f * (xL[j] - xL[k]); if (xR != nullptr) x = 0.5f * (x + xR[k] + f * (xR[j] - xR[k]));
                        return std::abs (x) < 1.0e4f ? (double) x : 0.0;
                    });
                    b.outL[i] += y * v.gl; b.outR[i] += y * v.gr;
                }
                v.wait = std::max (0, v.wait - kBlock);
            }
            float* const ch[2] = { b.outL, b.outR }; const float r = (float) (1.0 - spec::kTau * 60.0 / sr);
            for (int c = 0; c < 2; ++c) { for (int j = 0; j < kBlock; ++j) { const float x = ch[c][j]; const float y = x - dcX[c] + r * dcY[c]; dcX[c] = x; dcY[c] = y; ch[c][j] = y; } if (std::abs (dcY[c]) < 1.0e-15f) dcY[c] = 0; }
            end.run (b.outL, b.outR, kBlock); ear.run (b.outL, b.outR, kBlock); fresh = false;
        }

        std::array<gnm::voice::Speaker, kGnomes> speaker {}; std::array<Gnomeling, kSyl> syl {}; sk::Rng hrng; unsigned int hseed = 1;
        int said = 1; double here = 0, bend = 1, frightIn = -1, frightT = 0, quietT = 0, owT = -1, duck = 1;

        struct Grain { bool on = false, edge = false, few = false; double pos = 0, age = 0, wait = 0; float inc = 0, ratio = 1, dir = 1, gl = 1, gr = 1, amp = 1, pan = 0;
            int filt = 0; float a1 = 0, a2 = 0, a3 = 0, s[2][2] = {}; };     // filt: 0 none, 1 low-pass, 2 band-pass, 3 high-pass

        // the loudness from a few glances, when nobody has read the sound beforehand
        float glance() const
        {
            const size_t n = rec->L.size(); double top = 0; for (int k = 0; k < 48; ++k) { const size_t at = (n - std::min (n, (size_t) 96)) * (size_t) k / 47; double e = 0; const size_t m = std::min (n - at, (size_t) 96); for (size_t i = at; i < at + m; ++i) { const float x = rec->L[i]; if (std::isfinite (x)) e += x * x; } top = std::max (top, std::sqrt (e / (double) m)); }
            return (float) (0.075 / std::max (1.0e-4, top));
        }

        // the window: rise, flat, fall. A change glides over a few blocks, so grains that are sounding do not jump.
        void window (const SpiritBlock& b)
        {
            const float kind = std::round (std::clamp (b.opt[2], 0.0f, 3.0f)), hold = std::clamp (b.opt[3], 0.0f, 100.0f), skew = std::clamp (b.opt[4], -100.0f, 100.0f);
            if (kind != shape[0] || hold != shape[1] || skew != shape[2])
            {
                shape[0] = kind; shape[1] = hold; shape[2] = skew; moving = true; const float h = 0.96f * hold * 0.01f, s = 0.5f + 0.48f * skew * 0.01f, free = 1 - h; float rise = free * s, fall = free * (1 - s);
                if (kind == 1) { const float e = 0.05f; rise = e * 2 * s; fall = e * 2 * (1 - s); }
                else if (kind == 2) { rise = 0.015f + 0.2f * std::max (0.0f, skew * 0.01f); fall = (1 - rise) * (1 - h); }
                else if (kind == 3) { fall = 0.015f + 0.2f * std::max (0.0f, -skew * 0.01f); rise = (1 - fall) * (1 - h); }
                rise = std::max (rise, 0.004f); fall = std::max (fall, 0.004f);
                for (int i = 0; i <= dust::kWin; ++i)
                {
                    const float x = (float) i / dust::kWin; float y = 1; auto cosine = [] (float t) { return 0.5f - 0.5f * std::cos ((float) spec::kPi * std::clamp (t, 0.0f, 1.0f)); }; auto pluck = [] (float t) { t = std::clamp (t, 0.0f, 1.0f); return (std::exp (-4.5f * t) - 0.011109f) / 0.988891f; };
                    if (x < rise) y = kind == 3 ? pluck (1 - x / rise) : cosine (x / rise); else if (x > 1 - fall) y = kind == 2 ? pluck (1 - (1 - x) / fall) : cosine ((1 - x) / fall);
                    winTo[i] = y;
                }
                winTo[0] = winTo[dust::kWin] = 0;
            }
            if (! moving && ! fresh) return;
            float most = 0; double p = 0; const float k = fresh ? 1.0f : 0.15f; for (int i = 0; i <= dust::kWin; ++i) { const float d = winTo[i] - win[i]; win[i] += d * k; most = std::max (most, std::abs (d)); p += win[i] * win[i]; }
            win[dust::kWin + 1] = 0; winPower = p / dust::kWin; if (most < 1.0e-4f || fresh) { moving = false; for (int i = 0; i <= dust::kWin; ++i) win[i] = winTo[i]; }
        }
        float winAt (double x) const { if (! (x >= 0 && x < 1)) return 0; const float y = (float) x * dust::kWin; const int i = (int) y; return win[i] + (win[i + 1] - win[i]) * (y - i); }

        void spawn (const SpiritBlock& b, double when, double at, double mean, double size, float loud)
        {
            // every grain draws the same number of random values, whatever the dials say
            const float r0 = rng.bip(), r1 = rng.uni(), r2 = rng.uni(), r3 = rng.uni(), r4 = rng.uni(), r5 = rng.bip(), r6 = rng.uni(), r7 = rng.uni(), r8 = rng.bip(); Grain* g = nullptr; int busy = 0; for (auto& x : grain) { busy += x.on; if (! x.on && g == nullptr) g = &x; }
            if (g == nullptr) return;
            float ratio = std::exp2 (r5 * std::clamp (b.dial[9], 0.0f, 100.0f) / 1200.0f); if (r1 < spec::pct (b.dial[7])) ratio *= r2 < 0.65f ? 1.5f : 0.75f; if (r3 < spec::pct (b.dial[8])) ratio *= r4 < 0.5f ? 2.0f : 0.5f;
            const float vary = spec::pct (b.dial[10]) * 24.0f * 0.11512925f, even = vary > 0.01f ? (1 - std::exp (-2 * vary)) / (2 * vary) : 1.0f; const double wide = size * mean * ratio, span = std::min (wide, 0.98 * len);   // a grain never outruns the sound: it is cut shorter instead
            double p = at * len + r0 * 0.5 * std::clamp (b.dial[1], 0.0f, 2000.0f) * 0.001 * srIn; const double room = len - span; if (room > 1) { p -= std::floor (p / len) * len; if (p > room) p = p < len - 0.5 * span ? room : std::fmod (p, room); } else p = 0;
            g->on = true; g->few = busy > dust::kCrowd; g->dir = r7 < spec::pct (b.dial[11]) ? -1.0f : 1.0f; g->pos = g->dir < 0 ? std::min (len - 1, p + span) : p; g->edge = room < span * 0.5 + 64 || p < span * 0.5 || p > len - 1.6 * span; g->age = 0; g->wait = when; g->inc = (float) (wide / span / size); g->ratio = ratio;
            g->amp = vel * gain * level * loud * std::exp (-vary * r6) / std::sqrt (even); g->pan = r8 * spec::pct (b.dial[5]); g->gl = std::sqrt (1 - g->pan); g->gr = std::sqrt (1 + g->pan);
            // the grain's own filter: Cutoff is the middle (1 kHz at 0), Scatter throws each grain up to three octaves off it. It draws from its own dice.
            g->filt = std::clamp ((int) std::lround (b.opt[6]), 0, 3);
            if (g->filt > 0)
            {
                const double hz = std::clamp (1000.0 * std::exp2 (std::clamp (b.opt[7], -50.0f, 50.0f) / 12.5 + 3.0 * frng.bip() * spec::pct (b.opt[8])), 30.0, 0.45 * sr), w = std::tan (spec::kPi * hz / sr), k = 0.7;
                g->a1 = (float) (1.0 / (1.0 + w * (w + k))); g->a2 = (float) w * g->a1; g->a3 = (float) w * g->a2; g->s[0][0] = g->s[0][1] = g->s[1][0] = g->s[1][1] = 0;
            }
        }

        template <int T> void play (Grain& g, const float* sincs, const float* speed, float* L, float* R)
        {
            int j = 0; if (g.wait > 0) { if (g.wait >= kBlock) { g.wait -= kBlock; return; } j = (int) std::ceil (g.wait); g.age = j - g.wait; if (j < kBlock) g.pos += g.age * speed[j] * g.ratio * g.dir; g.wait = 0; }
            const double run = std::abs ((double) blockHz * g.ratio); int m = 0; double scale = run; const int mips = an != nullptr ? (int) an->L.size() : 0; while (scale >= 2 && m < mips) { scale *= 0.5; ++m; }
            const int c = scale <= 1.0005 ? 0 : std::min (dust::kCuts - 1, (int) std::ceil (std::log2 (scale) * dust::kCuts - 0.35)); const float* table = sincs + c * (dust::kPhases + 1) * T; const double down = 1.0 / (double) (1 << m);
            const auto& sL = m == 0 ? rec->L : an->L[(size_t) m - 1]; const float* xL = sL.data(); const float* xR = ! stereo ? nullptr : m == 0 ? rec->R.data() : an->R[(size_t) m - 1].data(); const int n = (int) sL.size();
            float sumApart = 0;
            for (; j < kBlock; ++j)
            {
                const double x = g.age * g.inc; if (x >= 1) { g.on = false; break; }
                float a = winAt (x) * g.amp; if (g.edge) { const double left = g.dir * speed[j] > 0 ? len - g.pos : g.pos; if (left < 128) a *= (float) std::max (0.0, left / 128); }
                const double p = g.pos * down; const int i = (int) (p + 4096.0) - 4096; const float f = (float) ((p - i) * dust::kPhases); const int q = std::min (dust::kPhases - 1, (int) f); const float w = f - q; const float* k0 = table + q * T; const float* k1 = k0 + T; const int first = i - (T / 2 - 1);
                float yL = 0, yR = 0;
                if (a > 0 && first > -T && first < n)
                {
                    float t[2][T]; const float* rL = xL + first; const float* rR = xR != nullptr ? xR + first : nullptr;
                    if (first < 0 || first + T > n)   // over an end of the sound: silence out there
                    {
                        for (int s = 0; s < T; ++s) { const bool in = first + s >= 0 && first + s < n; t[0][s] = in ? xL[first + s] : 0; t[1][s] = in && xR != nullptr ? xR[first + s] : 0; }
                        rL = t[0]; if (xR != nullptr) rR = t[1];
                    }
                    using spec::V4; const V4 ww = V4::all (w); V4 a0 = V4::all (0), a1 = a0; auto at = [&] (int s) { const V4 v = V4::at (k0 + s); return v + (V4::at (k1 + s) - v) * ww; };
                    if (rR == nullptr) { for (int s = 0; s < T; s += 8) { a0 = a0 + V4::at (rL + s) * at (s); a1 = a1 + V4::at (rL + s + 4) * at (s + 4); } yL = yR = spec::sum4 (a0 + a1); }
                    else { for (int s = 0; s < T; s += 4) { const V4 k = at (s); a0 = a0 + V4::at (rL + s) * k; a1 = a1 + V4::at (rR + s) * k; } yL = spec::sum4 (a0); yR = spec::sum4 (a1); }
                }
                if (g.filt > 0)
                {
                    float* const y[2] = { &yL, &yR };
                    for (int c = 0; c < 2; ++c)
                    {
                        const float x = *y[c], v3 = x - g.s[c][1], v1 = g.a1 * g.s[c][0] + g.a2 * v3, v2 = g.s[c][1] + g.a2 * g.s[c][0] + g.a3 * v3;
                        g.s[c][0] = 2 * v1 - g.s[c][0]; g.s[c][1] = 2 * v2 - g.s[c][1];
                        *y[c] = g.filt == 1 ? v2 : g.filt == 2 ? v1 * 1.4f : x - 0.7f * v1 - v2;
                    }
                }
                yL *= a * g.gl; yR *= a * g.gr; L[j] += yL; R[j] += yR; sumApart += yL * yL + yR * yR; g.pos += speed[j] * g.ratio * g.dir; g.age += 1;
            }
            apart += sumApart;
        }
        double sr = 48000, srIn = 48000, len = 1, root = 261.6256, travel = 0, next = 0, burstNext = 0, winPower = 0.375, apart = 0, pSum = 0, pApart = 0; std::shared_ptr<const Recording> fallback; const Recording* rec = nullptr; const dust::Analysis* an = nullptr; const float* sinc = nullptr; const float* sincFew = nullptr;
        NoteInfo info; spec::Rng rng, frng; spec::Ending end; spec::Ear ear; std::array<Grain, dust::kGrains> grain {}; float win[dust::kWin + 2] = {}, winTo[dust::kWin + 2] = {}, shape[3] = { -1, -1, -1 };
        float gain = 1, vel = 1, level = 1, lastRand = 0, pitchNow = 0, scanAt = 0, blockHz = 1, even = 1, dcX[2] = {}, dcY[2] = {}; int burst = 0; bool stereo = false, fresh = true, moving = false;
    };
}
