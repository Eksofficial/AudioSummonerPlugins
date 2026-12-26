#pragma once

// Cabal: the noise engine. All synthesised from the layer's seed; no recording ships.
// Dials: 0 Colour (brown, pink, white, violet), 1 Grain, 2 Movement, 3 Low cut, 4 High cut, 5 Width, 6 Resonance, 7 Tone, 8 Key track, 9 Hum, 10 Wobble, 11 Speed.
// Option 0, the family: Colours (Grain: a coarse, held dirt; Movement: swells), Tape (dropouts; flutter), Vinyl (crackle; the once-a-turn swish),
// Space (sparkles; how far two bands of wind wander),
// Sand (how thick the grains are; how hard the gusts that drive them; Speed is how often they come).

#include "SpiritIdol.h"       // osc::Rng, Life, Tap and the small maths

namespace cnc
{
    struct SpiritNoise : Spirit
    {
        static constexpr int kSparks = 32;
        enum Family { nColours, nTape, nVinyl, nSpace, nSand };

        void prepare (double s, int) override { sr = s; life.prepare (s); tap.sr = s; }
        void start (const NoteInfo& ni, const LayerData*, std::uint32_t seed) override
        {
            info = ni; rng.seed (seed); life.start(); tap.reset();
            for (auto& c : ch) c = {};
            sparks = {}; nextSpark = 0; held = 0; hold[0] = hold[1] = 0; hum = 0; turn = rng.uni(); wobble = rng.uni();
            swell = {}; flutter = {}; wind[0] = {}; wind[1] = {};
            swell.to = rng.bi(); flutter.to = rng.bi(); wind[0].to = rng.bi(); wind[1].to = rng.bi(); dropLeft = 0; dropGain = 1; shown = 0; burst = 0;
            pendVel = ni.ownHit ? ni.velocity : -1; level = 0.5f + 0.5f * ni.velocity;
        }
        void release() override { life.released = true; }
        void choke() override { life.choke (false); }
        bool silent() const override { return life.released && life.still(); }
        unsigned accepts() const override { return acStrike | acExcite | acFM; }
        void bands (float out[kBands]) const override { tap.bands (out); }

        void render (SpiritBlock& b) override
        {
            using namespace osc;
            auto pc = [&b] (int d) { return clampf (b.dial[d], 0, 100) * 0.01f; };
            const float colour = pc (0) * 3, grain = pc (1), move = pc (2), width = pc (5), reso = pc (6), track = pc (8), humAmt = pc (9), wob = pc (10);
            const int family = (int) (b.opt[0] + 0.5f);
            const float speed = clampf (b.dial[11], 0.05f, 8.0f), dt = (float) (kBlock / sr), fmNow = b.fm ? clampf (b.fm[kBlock - 1], -1, 1) : 0.0f;
            const float sw = swell.step (rng, speed * dt), fl = flutter.step (rng, 9.0f * dt), w0 = wind[0].step (rng, speed * 0.6f * dt), w1 = wind[1].step (rng, speed * 0.83f * dt);
            wobble += 0.7f * speed * dt; wobble -= std::floor (wobble); turn += 0.5555f * dt; turn -= std::floor (turn);
            const float wow = wob * std::sin (6.2831853f * wobble);

            // the slow level of each family
            float amp = 1;
            if (family == nColours) amp = 1 + move * 0.8f * sw;
            else if (family == nTape)
            {
                if (dropLeft <= 0 && rng.uni() < grain * grain * 6.0f * dt) { dropLeft = (int) (sr * (0.008 + 0.09 * rng.uni())); dropTo = 0.6f * rng.uni(); }
                amp = 1 + move * 0.5f * fl;
            }
            else if (family == nVinyl) amp = 1 + move * 0.7f * std::max (0.0f, std::sin (6.2831853f * turn));
            const float gust = 0.5f + 0.5f * sw, blow = gust * gust;
            if (family == nSand) amp = (1 - move) + move * 2.2f * blow;
            amp *= 1 + 0.35f * wow;

            const float key = exp2f_ (track * std::log2 (clampf (b.pitchHz[kBlock - 1], 16.0f, 8000.0f) / 261.63f));
            const float lowHz = clampf (b.dial[3], 20, 2000), highHz = clampf (b.dial[4] * exp2f_ (0.8f * wow - (family == nTape ? 0.3f * move * (0.5f - 0.5f * fl) : 0.0f)), 100.0f, (float) (0.45 * sr));
            const float hpC = 1 - std::exp (-6.2831853f * lowHz / (float) sr), lpC = 1 - std::exp (-6.2831853f * highHz / (float) sr);
            auto svf = [this] (float hz, float q, float& g, float& k, float& a1) { g = std::tan (3.14159265f * clampf (hz, 20.0f, (float) (0.45 * sr)) / (float) sr); k = 1.0f / q; a1 = 1.0f / (1 + g * (g + k)); };
            float rg, rk, ra; svf (clampf (b.dial[7], 40, 8000) * key * exp2f_ (2 * fmNow + 0.5f * wow), 1.5f + 40.0f * reso * reso, rg, rk, ra);
            const bool sand = family == nSand; const float grains = sand ? (60.0f + 6000.0f * grain * grain) * (1 - move + 2 * move * blow) / (float) sr : 0.0f;     // grains a sample
            float wg[2], wk[2], wa[2]; svf (sand ? 2400.0f * key * exp2f_ (1.4f * move * w0) : 380.0f * key * exp2f_ (2.2f * move * w0), sand ? 1.1f : 4.0f, wg[0], wk[0], wa[0]); svf (sand ? 5600.0f * key * exp2f_ (0.9f * move * w1) : 1500.0f * key * exp2f_ (1.8f * move * w1), sand ? 1.6f : 6.0f, wg[1], wk[1], wa[1]);
            const float dense = std::sqrt ((float) (sr / 48000.0)), slope = (float) (sr / 48000.0);
            auto pole = [this] (float hz) { return 1 - std::exp (-6.2831853f * hz / (float) sr); };
            const float bC = pole (40), p1 = pole (60), p2 = pole (600), p3 = pole (6000), tapeC = pole (1800), humInc = (float) (50.0 / sr);
            const float seg = clampf (colour, 0, 2.999f); const int lo = (int) seg; const float f = seg - (float) lo, gA = std::cos (1.5707963f * f), gB = std::sin (1.5707963f * f);
            const float side = std::sqrt (width), mid = std::sqrt (1 - width);
            const float holdHz = family == nColours && grain > 0.001f ? (float) sr * exp2f_ (-6.0f * grain) : (float) sr;
            // crackle and sparkles: how likely one is in a sample
            const float crack = family == nVinyl ? grain * grain * 260.0f / (float) sr : 0.0f, spark = family == nSpace ? grain * grain * 24.0f / (float) sr : 0.0f;

            float g[kBlock]; for (auto& v : g) v = 1;
            int hitAt = -1, burstAt = -1; float hitVel = 0;
            if (b.strikeAt >= 0 && b.strikeAt < kBlock) { hitAt = burstAt = b.strikeAt; hitVel = b.strikeVel; }
            const float burstFade = (float) std::exp (-1.0 / (0.09 * sr));
            if (pendVel >= 0) { if (hitAt < 0) { hitAt = 0; hitVel = pendVel * 0.25f; } pendVel = -1; }
            for (int i = 0; i < kBlock; ++i)
            {
                if (crack > 0 && rng.uni() < crack) add (0.15f + 0.85f * rng.uni() * rng.uni() * rng.uni(), 2000.0f + 6000.0f * rng.uni(), rng.bi() * width, 0.0006f, true);
                if (spark > 0 && rng.uni() < spark) add (0.1f + 0.25f * rng.uni(), (1800.0f + 6500.0f * rng.uni()) * (0.5f + 0.5f * key), rng.bi() * width, 0.05f + 0.4f * rng.uni(), false);
                float pop[2] = { 0, 0 };
                for (auto& s : sparks) if (s.a > 1.0e-4f)
                {
                    float x;
                    if (s.click) { x = s.a * rng.bi(); }
                    else { s.ph += s.inc; if (s.ph >= 1) s.ph -= 1; x = s.a * std::sin (6.2831853f * s.ph); }
                    s.a *= s.decay; pop[0] += x * (1 - std::max (0.0f, s.pan)); pop[1] += x * (1 + std::min (0.0f, s.pan));
                }
                if (dropLeft > 0) { --dropLeft; dropGain += (dropTo - dropGain) * 0.01f; } else dropGain += (1 - dropGain) * 0.002f;
                hum += humInc; hum -= std::floor (hum);
                const float buzz = humAmt * humAmt * 0.18f * (std::sin (6.2831853f * hum) + 0.5f * std::sin (18.849556f * hum) + 0.25f * std::sin (31.415927f * hum));

                if (i == burstAt) burst = 2.5f * std::fabs (hitVel); else burst *= burstFade;
                const float shared = rng.bi();
                held += holdHz / (float) sr; const bool take = held >= 1; if (take) held -= std::floor (held);
                float out[2];
                for (int c = 0; c < 2; ++c)
                {
                    auto& z = ch[c];
                    const float own = rng.bi(), white = (mid * shared + side * own) * dense;
                    // the four colours, at about the same loudness
                    z.brown += bC * (white - z.brown); z.pa += p1 * (white - z.pa); z.pb += p2 * (white - z.pb); z.pc += p3 * (white - z.pc);
                    const float col[4] = { z.brown * 6.8f, (z.pa + 0.316f * z.pb + 0.1f * z.pc + 0.03f * white) * 2.5f, white * 0.35f, (white - z.last) * slope * 0.25f }; z.last = white;
                    float x = col[lo] * gA + col[lo + 1] * gB;
                    if (holdHz < (float) sr) { if (take) hold[c] = x; x += (hold[c] - x) * std::min (1.0f, grain * 3); }
                    if (family == nTape) { z.tape += tapeC * (x - z.tape); x = (x + 1.2f * (x - z.tape)) * 0.75f * dropGain; }
                    else if (family == nVinyl) x = x * 0.3f + z.brown * 2.0f;
                    else if (family == nSpace)
                    {
                        float sum = 0;
                        for (int k = 0; k < 2; ++k)
                        {
                            const float v3 = x - z.w2[k], v1 = wa[k] * z.w1[k] + wa[k] * wg[k] * v3, v2 = z.w2[k] + wg[k] * v1;
                            z.w1[k] = flush (2 * v1 - z.w1[k]); z.w2[k] = flush (2 * v2 - z.w2[k]); sum += v1 * wk[k] * (k == 0 ? 2.6f : 2.0f);
                        }
                        x = 0.25f * x + sum;
                    }
                    else if (family == nSand)
                    {
                        float in = 0.3f * x;
                        if (rng.uni() < grains) { const float u = rng.uni(); in += rng.bi() * (0.6f + 5.0f * u * u * u); }
                        float sum = 0;
                        for (int k = 0; k < 2; ++k)
                        {
                            const float v3 = in - z.w2[k], v1 = wa[k] * z.w1[k] + wa[k] * wg[k] * v3, v2 = z.w2[k] + wg[k] * v1;
                            z.w1[k] = flush (2 * v1 - z.w1[k]); z.w2[k] = flush (2 * v2 - z.w2[k]); sum += v1 * wk[k] * (k == 0 ? 1.6f : 1.1f);
                        }
                        x = sum;
                    }
                    x = x * amp * (1 + burst) + pop[c] + buzz;
                    if (b.fm) x *= 1 + clampf (b.fm[i], -1, 1);
                    if (b.excite) x += clampf (b.excite[i], -1, 1) * 0.5f;
                    if (reso > 0)
                    {
                        const float v3 = x - z.r2, v1 = ra * z.r1 + ra * rg * v3, v2 = z.r2 + rg * v1; z.r1 = flush (2 * v1 - z.r1); z.r2 = flush (2 * v2 - z.r2);
                        x += (v1 * rk * (1.0f + 5.0f * reso) - x) * std::min (1.0f, reso * 1.4f);
                    }
                    z.h1 += hpC * (x - z.h1); x -= z.h1; z.h2 += hpC * (x - z.h2); x -= z.h2;
                    z.l1 = flush (z.l1 + lpC * (x - z.l1)); z.l2 = flush (z.l2 + lpC * (z.l1 - z.l2));
                    out[c] = z.l2 * level * 2.0f;
                    out[c] = out[c] / (1 + 0.3f * std::fabs (out[c]));
                }
                b.outL[i] = out[0]; b.outR[i] = out[1];
            }
            life.gains (g, kBlock, hitAt, hitVel);
            float peak = 0, mono[kBlock];
            for (int i = 0; i < kBlock; ++i)
            {
                b.outL[i] = clampf (b.outL[i] * g[i], -4, 4); b.outR[i] = clampf (b.outR[i] * g[i], -4, 4);
                peak = std::max (peak, std::max (std::fabs (b.outL[i]), std::fabs (b.outR[i]))); mono[i] = 0.5f * (b.outL[i] + b.outR[i]);
            }
            life.meter (peak, kBlock); tap.write (mono, kBlock); shown = family;
        }

        // a: the spectrum, 20 Hz to 20 kHz. pt: the newest crackles and sparkles (x: pan 0..1, y: pitch 0..1, s: level, t: 0 crackle, 1 sparkle). pos: the family.
        void view (SpiritView& v) const override
        {
            v = SpiritView(); v.na = 192; v.level = life.peak; v.pos = (float) shown; tap.spectrum (v.a.data(), v.na);
            for (const auto& s : sparks) if (s.a > 0.003f && v.np < 32) v.pt[(size_t) v.np++] = { 0.5f + 0.5f * s.pan, s.y, std::min (1.0f, s.a), s.click ? 0.0f : 1.0f };
        }

    private:
        struct Chan { float brown = 0, pa = 0, pb = 0, pc = 0, last = 0, tape = 0, w1[2] = {}, w2[2] = {}, r1 = 0, r2 = 0, h1 = 0, h2 = 0, l1 = 0, l2 = 0; };
        struct Wander { float from = 0, to = 0, t = 0; float step (osc::Rng& r, float cycles) { t += cycles; if (t >= 1) { t -= std::floor (t); from = to; to = r.bi(); } return from + (to - from) * osc::smooth01 (t); } };
        struct Spark { float a = 0, decay = 0, ph = 0, inc = 0, pan = 0, y = 0; bool click = true; };
        void add (float amp, float hz, float pan, float seconds, bool click)
        {
            auto& s = sparks[(size_t) nextSpark]; nextSpark = (nextSpark + 1) % kSparks;
            const float at = std::min (hz, (float) (0.45 * sr));
            s = { amp, (float) std::exp (-6.91 / (seconds * sr)), 0, at / (float) sr, pan, osc::clampf (std::log (at / 1800.0f) / 1.8f, 0, 1), click };
        }

        double sr = 48000; NoteInfo info; osc::Rng rng; osc::Life life; osc::Tap tap;
        std::array<Chan, 2> ch {}; std::array<Spark, kSparks> sparks {}; Wander swell, flutter, wind[2];
        float burst = 0, held = 0, hold[2] = {}, hum = 0, turn = 0, wobble = 0, level = 1, pendVel = -1, dropGain = 1, dropTo = 1;
        int nextSpark = 0, dropLeft = 0, shown = 0;
    };
}
