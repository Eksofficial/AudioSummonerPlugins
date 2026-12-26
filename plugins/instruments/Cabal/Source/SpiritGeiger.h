#pragma once

// Cabal: the Geiger counter. Clicks at random times (a Poisson process from the layer's seed) ring a small tube and a small speaker.
// Closeness brings the source nearer: up to 100 times the rate, and louder. Everything is synthesised; no recording.
// Dials: 0 Rate, 1 Closeness, 2 Bursts, 3 Tube, 4 Ring, 5 Hardness, 6 Scatter, 7 Hiss, 8 Speaker, 9 Whine, 10 Width, 11 Key track.
// Option 0: Classic (clicks), Scintillator (each click a falling chirp), Alarm (a beeper joins and quickens with the rate).

#include "SpiritIdol.h"       // osc::Rng, Life, Tap and the small maths

namespace cnc
{
    struct SpiritGeiger : Spirit
    {
        static constexpr int kTubes = 4, kStrip = 256;

        void prepare (double s, int) override { sr = s; life.prepare (s); tap.sr = s; }
        void start (const NoteInfo& ni, const LayerData*, std::uint32_t seed) override
        {
            info = ni; rng.seed (seed); life.start(); tap.reset();
            for (auto& t : tube) t = {};
            env[0] = env[1] = hpNoise = 0; lo[0] = lo[1] = hp[0] = hp[1] = 0; whine = beep = 0; beepLeft = beepWait = 0; next = 0; cluster = clusterWait = 0;
            strip.fill (0); at = 0; bucket = 0; bucketPeak = 0; shownRate = 0;
            due = 0; pendVel = ni.ownHit ? ni.velocity : -1; level = 0.35f + 0.65f * ni.velocity;
        }
        void release() override { life.released = true; }
        void choke() override { life.choke (false); }
        bool silent() const override { return life.released && life.still(); }
        unsigned accepts() const override { return acStrike | acExcite | acFM; }
        void bands (float out[kBands]) const override { tap.bands (out); }

        void render (SpiritBlock& b) override
        {
            using namespace osc;
            const float close = clampf (b.dial[1], 0, 100) * 0.01f, bursts = clampf (b.dial[2], 0, 100) * 0.01f, ring = clampf (b.dial[4], 0, 100) * 0.01f,
                        hard = clampf (b.dial[5], 0, 100) * 0.01f, scatter = clampf (b.dial[6], 0, 100) * 0.01f, hiss = clampf (b.dial[7], 0, 100) * 0.01f,
                        box = clampf (b.dial[8], 0, 100) * 0.01f, coil = clampf (b.dial[9], 0, 100) * 0.01f, width = clampf (b.dial[10], 0, 100) * 0.01f, track = clampf (b.dial[11], 0, 100) * 0.01f;
            const int kind = (int) (b.opt[0] + 0.5f);
            const float fmNow = b.fm ? clampf (b.fm[kBlock - 1], -1, 1) : 0.0f;
            // Tempo: a click on every beat division of the song, counted from the note's start, in place of the random ones
            static constexpr float kBeats[6] = { 1.0f, 0.5f, 1.0f / 3, 0.25f, 0.125f, 1.0f / 6 };     // 1/4, 1/8, 1/8 triplet, 1/16, 1/32, 1/16 triplet
            const int locked = std::max (0, std::min (6, (int) (b.opt[1] + 0.5f)));
            const float rate = locked > 0 ? clampf (b.bpm, 20.0f, 999.0f) / 60.0f / kBeats[locked - 1]
                                          : clampf (clampf (b.dial[0], 0.5f, 2000) * exp2f_ (6.643856f * close + 3 * fmNow), 0.25f, 4000.0f);    // 6.64 octaves = 100 times
            shownRate = rate;
            const float key = exp2f_ (track * std::log2 (clampf (b.pitchHz[kBlock - 1], 16.0f, 8000.0f) / 261.63f));
            const float tubeHz = clampf (clampf (b.dial[3], 400, 8000) * key, 60.0f, (float) (0.4 * sr));
            const float ringT = 0.0008f + 0.12f * ring * ring;                                     // seconds to -60 dB
            const float decay = (float) std::exp (-6.91 / (ringT * sr));
            const float tickDecay = (float) std::exp (-6.91 / ((0.0016f - 0.00145f * hard) * sr));
            for (int k = 0; k < kTubes; ++k)
            {
                auto& t = tube[k]; static const float off[kTubes] = { 0.0f, -0.31f, 0.43f, 1.21f };    // octaves from the tube's pitch, as Scatter opens
                t.hz = std::min (tubeHz * exp2f_ (off[k] * scatter), (float) (0.45 * sr)); if (kind != 1 || t.fall <= 0) t.fall = 0;
                const float w = 6.2831853f * t.hz / (float) sr; t.c = std::cos (w) * decay; t.s = std::sin (w) * decay;
            }
            const float lpC = 1 - std::exp (-6.2831853f * clampf (16000.0f * exp2f_ (-2.3f * box), 500.0f, (float) (0.45 * sr)) / (float) sr);
            const float hpC = 1 - std::exp (-6.2831853f * (20.0f * exp2f_ (5.2f * box)) / (float) sr);
            const float hissC = 1 - std::exp (-6.2831853f * 2500.0f / (float) sr);
            const float loud = level * (1.15f + 0.65f * close), step = rate / (float) sr, chirp = (float) std::exp (-1.0 / (0.02 * sr));
            const float whineInc = (float) (std::min (7400.0, 0.4 * sr) / sr), beepInc = (float) (std::min (2900.0f, (float) (0.4 * sr)) / sr);

            float g[kBlock]; for (auto& v : g) v = 1;
            int hitAt = -1; float hitVel = 0;
            if (b.strikeAt >= 0 && b.strikeAt < kBlock) { hitAt = b.strikeAt; hitVel = b.strikeVel; }
            float peak = 0;
            for (int i = 0; i < kBlock; ++i)
            {
                if (pendVel >= 0) { click (pendVel, scatter, width, kind); pendVel = -1; due = locked > 0 ? 1.0f : draw(); }
                if (i == hitAt) { click (hitVel, scatter, width, kind); cluster = 3 + (int) (6 * hitVel); clusterWait = 0; }
                due -= step;
                if (due <= 0)
                {
                    click (1.0f, scatter, width, kind); due += locked > 0 ? 1.0f : draw();
                    if (rng.uni() < 0.5f * bursts) cluster = 2 + (int) (rng.uni() * 6 * bursts);
                }
                if (cluster > 0 && --clusterWait <= 0) { click (0.85f, scatter, width, kind); --cluster; clusterWait = (int) (sr * (0.0012 + 0.008 * rng.uni())); }

                const float noise = rng.bi(); hpNoise += hissC * (noise - hpNoise); const float white = noise - hpNoise;
                float out[2] = { env[0] * noise * (0.35f + 0.55f * hard), 0 }; out[1] = env[1] * noise * (0.35f + 0.55f * hard);
                env[0] *= tickDecay; env[1] *= tickDecay;
                const float exc = b.excite ? clampf (b.excite[i], -1, 1) * 0.6f * (1 - decay) : 0.0f;
                for (auto& t : tube) for (int c = 0; c < 2; ++c)
                {
                    const float re = t.re[c], im = t.im[c];
                    t.re[c] = flush (re * t.c - im * t.s + exc); t.im[c] = flush (re * t.s + im * t.c);
                    out[c] += t.im[c] * (0.25f + 0.55f * ring);
                }
                if (kind == 1) for (auto& t : tube) if (t.fall > 0)
                {
                    t.fall *= chirp; if (t.fall < 0.01f) t.fall = 0;
                    const float w = 6.2831853f * std::min (t.hz * (1 + 1.6f * t.fall), (float) (0.45 * sr)) / (float) sr; t.c = std::cos (w) * decay; t.s = std::sin (w) * decay;
                }
                if (kind == 2)
                {
                    if (beepLeft > 0) { --beepLeft; beep += beepInc; beep -= std::floor (beep); const float q = std::sin (6.2831853f * beep) * 0.22f; out[0] += q; out[1] += q; }
                    if (--beepWait <= 0) { beepLeft = (int) (0.045 * sr); beepWait = (int) (sr / clampf (0.4f * std::sqrt (rate), 0.8f, 14.0f)); }
                }
                whine += whineInc; whine -= std::floor (whine);
                const float under = white * hiss * hiss * 0.12f + std::sin (6.2831853f * whine) * coil * coil * 0.08f;
                for (int c = 0; c < 2; ++c)
                {
                    float x = (out[c] + under) * loud;
                    lo[c] = flush (lo[c] + lpC * (x - lo[c])); hp[c] = flush (hp[c] + hpC * (lo[c] - hp[c])); x = (lo[c] - hp[c]) * (1 + 0.8f * box);
                    x = x / (1 + 0.35f * std::fabs (x));      // a little of the small amplifier, and never a runaway
                    (c == 0 ? b.outL : b.outR)[i] = x;
                }
            }
            life.gains (g, kBlock, hitAt, hitVel);
            for (int i = 0; i < kBlock; ++i)
            {
                b.outL[i] = clampf (b.outL[i] * g[i], -4, 4); b.outR[i] = clampf (b.outR[i] * g[i], -4, 4);
                peak = std::max (peak, std::max (std::fabs (b.outL[i]), std::fabs (b.outR[i])));
            }
            float mono[kBlock]; for (int i = 0; i < kBlock; ++i) mono[i] = 0.5f * (b.outL[i] + b.outR[i]);
            life.meter (peak, kBlock); tap.write (mono, kBlock);
            bucketPeak = std::max (bucketPeak, peak); bucket += kBlock;
            if (bucket >= (int) (sr * 0.008)) { strip[(size_t) at] = bucketPeak; at = (at + 1) % kStrip; bucket = 0; bucketPeak = 0; }
        }

        // a: the last two seconds of clicks, oldest first. pos: the rate on a log scale. pt[0].x: the rate in clicks a second.
        void view (SpiritView& v) const override
        {
            v = SpiritView(); v.na = kStrip; v.level = life.peak;
            for (int i = 0; i < kStrip; ++i) v.a[(size_t) i] = osc::clampf (strip[(size_t) ((at + i) % kStrip)], 0, 1);
            v.pos = osc::clampf (std::log (std::max (0.5f, shownRate) / 0.5f) / std::log (8000.0f), 0, 1);
            v.np = 1; v.pt[0] = { shownRate, 0, 0, 0 };
        }

    private:
        struct Tube { float re[2] = {}, im[2] = {}, c = 0, s = 0, hz = 1000, fall = 0; };
        float draw() { return -std::log (std::max (1.0e-6f, rng.uni())); }       // the wait to the next click, in expected clicks
        void click (float vel, float scatter, float width, int kind)
        {
            const float amp = osc::clampf (vel, 0, 1) * (1 - 0.7f * scatter * rng.uni());
            const float pan = 0.5f + 0.5f * width * rng.bi(), l = std::sqrt (1 - pan) * 1.41421356f, r = std::sqrt (pan) * 1.41421356f;
            auto& t = tube[next]; next = (next + 1 + (int) (rng.next() % 3u)) % kTubes;
            t.re[0] += amp * l * 0.5f; t.re[1] += amp * r * 0.5f; env[0] = std::min (1.6f, env[0] + amp * l * 0.6f); env[1] = std::min (1.6f, env[1] + amp * r * 0.6f);
            for (int c = 0; c < 2; ++c) t.re[c] = osc::clampf (t.re[c], -1.5f, 1.5f);
            if (kind == 1) t.fall = 1;
        }

        double sr = 48000; NoteInfo info; osc::Rng rng; osc::Life life; osc::Tap tap;
        std::array<Tube, kTubes> tube {}; std::array<float, kStrip> strip {};
        float env[2] = {}, lo[2] = {}, hp[2] = {}, hpNoise = 0, whine = 0, beep = 0, due = 0, level = 1, pendVel = -1, bucketPeak = 0, shownRate = 0;
        int next = 0, cluster = 0, clusterWait = 0, beepLeft = 0, beepWait = 0, at = 0, bucket = 0;
    };
}
