#pragma once

// Bonecrawl DSP: your five pieces of gear are the effect chain on your track
// (one affix each), and the fight is heard in a stone room: swings, hits and
// deaths cut from your own track, bone clatter, demon growls (your track
// pitched down and driven), loot chimes, coins, level-up fanfares.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "SkAffix.h"
#include "BonecrawlParams.h"
#include <array>

namespace bcr
{
    class Dsp
    {
    public:
        static constexpr int NV = 24, NG = 6;
        static constexpr double kBattleTop = 0.31622776601683794;   // Battle Sounds at 100 %: -10 dB (1.19.0; it was 0 dB, well over the track)

        struct View
        {
            float level = 0, inLevel = 0;
            int onsets = 0;
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            chain.prepare (sr);
            inRing.init ((int) (1.2 * sr));
            reverb.prepare (sr, 2.2, 5150u);
            reverb.setDiffusion (0.6);
            reverb.set (1.5, 1.9, 3500.0, 0.6);
            limiter.prepare (sr);
            spatial.prepare (sr);
            fastEnv.set (sr, 0.0008, 0.03);
            slowEnv.set (sr, 0.03, 0.35);
            lvlEnv.set (sr, 0.01, 0.3);
            reset();
        }

        void reset()
        {
            chain.reset(); inRing.clear(); reverb.reset(); limiter.reset();
            for (auto& v : voices) v.on = false;
            for (auto& g : grains) g.on = false;
            holdoff = 0;
            dirty = true;
        }

        int getLatencySamples() const { return limiter.latency(); }
        void setOutput (sk::OutMode m, double lfe) { spatial.setLfe (lfe); if (m != spatial.mode()) { spatial.setMode (m); dirty = true; } }
        void regenerate (unsigned int newSeed) { rng.seed (newSeed); }
        void command (int) {}
        void setTransport (double newBpm, double beats, bool playing) { chain.setSongPosition (beats, playing); if (std::abs (newBpm - bpm) > 0.01) { bpm = newBpm; dirty = true; } }

        // the fight, from the editor: (event, a, b = pan -1..1)
        void event (int type, float a, float b, float)
        {
            const double pan = b;
            switch (type)
            {
                case evSwing:  noise (0.0, 0.01, 0.08, 0.14, 700.0, 2600.0, 0.5, pan); grain (2.0, 0.06, 0.25, pan, 0.0); break;
                case evHit:
                    tone (140.0, 0.09, 0.9, pan, 0.0); tone (2200.0, 0.02, 0.3, pan, 0.0);
                    grain (a > 0.5f ? 1.5 : 0.8, 0.08, a > 0.5f ? 0.7 : 0.45, pan, 1.5);
                    if (a > 0.5f) tone (3100.0, 0.2, 0.25, pan, 0.0);   // a crit rings
                    break;
                case evDie:
                    if (a < 0.5f) for (int k = 0; k < 8; ++k) tone (rng.range (800.0, 2600.0), rng.range (0.03, 0.08), 0.25, pan + rng.bip() * 0.2, k * 0.045 + rng.uni() * 0.02);
                    else
                    {
                        grain (0.5, a > 1.5f ? 1.2 : 0.6, a > 1.5f ? 1.0 : 0.8, pan, 4.0);   // a growl made of your track
                        tone (55.0, 0.4, 1.0, pan, 0.0);
                    }
                    break;
                case evLoot:
                {
                    const int r = std::max (0, std::min (5, (int) a));
                    static const double sc[6] = { 0, 4, 7, 12, 16, 19 };
                    for (int k = 0; k <= r + 1 && k < 6; ++k) tone (880.0 * std::pow (2.0, sc[k] / 12.0), 0.4 + 0.1 * r, 0.22, pan, k * 0.06);
                    break;
                }
                case evCoin:   tone (4200.0, 0.08, 0.18, pan, 0.0); tone (5600.0, 0.06, 0.12, pan, 0.03); break;
                case evLevel:  for (int k = 0; k < 5; ++k) tone (523.0 * std::pow (2.0, (k * 3 + (k > 2 ? 1 : 0)) / 12.0), 0.8, 0.25, 0.0, k * 0.08); break;
                case evHurt:   tone (90.0, 0.15, 0.9, pan, 0.0); noise (0.0, 0.0, 0.05, 0.08, 500.0, 500.0, 1.0, pan); break;
                case evRoar:   grain (0.45, 1.5, 1.0, pan, 5.0); grain (0.6, 1.4, 0.7, -pan, 5.0); tone (40.0, 1.0, 0.8, 0.0, 0.0); break;
                case evStairs: for (int k = 0; k < 4; ++k) tone (110.0, 0.12, 0.6, 0.0, k * 0.28); break;
                case evPotion: noise (0.0, 0.02, 0.2, 0.3, 380.0, 520.0, 3.0, 0.0); for (int k = 0; k < 4; ++k) tone (2400.0 + 500.0 * k, 0.2, 0.12, 0.0, 0.25 + k * 0.05); break;
                case evWhirl:  noise (0.0, 0.08, 0.3, 0.5, 500.0, 3000.0, 0.7, 0.0); grain (1.5, 0.3, 0.5, 0.0, 1.0); break;
                default: break;
            }
        }

        //======================================================================
        void setParams (const float* v)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (v[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = v[i]; }
            if (! changed && ! dirty) return;
            int types[kSlots];
            float amts[kSlots];
            for (int s = 0; s < kSlots; ++s)
            {
                types[s] = std::max (0, std::min (sk::affix::kNumTypes - 1, (int) std::lround (v[slotType (s)])));
                amts[s] = v[slotAmount (s)] / 100.0f;
            }
            chain.set (types, amts, bpm, kSlots);
            const int gl = (int) (0.02 * sr);
            mix.to (v[pMix] / 100.0, gl);
            battle.to (kBattleTop * v[pBattle] / 100.0, gl);
            outGain.to (sk::dbToLin (v[pOutput]), gl);
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));
            dirty = false;
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            const double mono = 0.5 * (inL + inR);
            inRing.push (mono);
            const double f = fastEnv.process (mono), s = slowEnv.process (mono);
            inLvl = lvlEnv.process (mono);
            if (holdoff > 0) --holdoff;
            if (holdoff == 0 && f > 0.04 && f > s * 2.3) { ++onsets; holdoff = (int) (0.15 * sr); }

            double l = inL, r = inR;
            const double mx = mix.next(), bt = battle.next(), og = outGain.next();
            chain.process (l, r);
            l = inL + (l - inL) * mx;
            r = inR + (r - inR) * mx;

            spatial.begin (bus);
            double send = 0.0;
            for (auto& v : voices)
            {
                if (! v.on) continue;
                if (v.wait > 0) { --v.wait; continue; }
                const double t = v.n / sr;
                double y;
                if (v.noise)
                {
                    const double k = std::min (1.0, t / v.len);
                    if ((v.n & 31) == 0) v.bp.bandpass (sr, v.f + (v.f2 - v.f) * k, v.q);
                    const double e = (t < v.att ? t / v.att : std::exp (-(t - v.att) / v.decay)) * std::min (1.0, (v.len - t) / 0.01);   // fades over its last 10 ms
                    y = v.bp.process (rng.bip()) * e * v.amp;
                    if (t > v.len) v.on = false;
                }
                else
                {
                    v.ph += v.f / sr; if (v.ph >= 1.0) v.ph -= 1.0;
                    y = sk::sin01 (v.ph) * std::exp (-t / v.decay) * std::min (1.0, v.n / (0.001 * sr)) * v.amp;
                    if (t > v.decay * 6.0) v.on = false;
                }
                ++v.n;
                y *= bt;
                bus.add (y, v.pan);
                send += y;
            }
            for (auto& g : grains)
            {
                if (! g.on) continue;
                if (g.wait > 0) { --g.wait; continue; }
                const double u = (double) g.n / g.len;
                g.delay -= g.rate - 1.0;
                double y = inRing.read (std::max (1.0, g.delay)) * std::sin (sk::pi * u) * g.amp * g.norm;
                if (g.drive > 0.0) y = std::tanh (y * (1.0 + g.drive)) / (1.0 + 0.25 * g.drive);
                y *= bt;
                bus.add (y, g.pan);
                send += y;
                if (++g.n >= g.len) g.on = false;
            }
            double o[8], rl, rr;
            reverb.processMulti (send * 0.35, o, rl, rr);
            spatial.reverb (bus, o, rl, rr);

            bus.scaleAll (og);
            bus.dryL = l * og;
            bus.dryR = r * og;
            spatial.render (bus, out);
            limiter.process (out, spatial.outputs());
            lvl = std::max (lvl * 0.9997, std::abs (out[0]) + std::abs (out[1]));
            peakIn = std::max (peakIn * 0.99998, std::abs (mono));
        }

        void fillView (View& vw) const
        {
            vw.level = (float) std::min (1.0, lvl);
            vw.inLevel = (float) std::min (1.0, inLvl * 10.0);
            vw.onsets = onsets;
        }

    private:
        struct Voice { bool on = false, noise = false; int n = 0, wait = 0; double f = 440, f2 = 440, q = 1, ph = 0, decay = 0.1, att = 0, len = 0.1, amp = 1; sk::Biquad bp; sk::Pan pan; };
        struct Grain { bool on = false; int n = 0, len = 1, wait = 0; double delay = 0, rate = 1, amp = 1, norm = 1, drive = 0; sk::Pan pan; };

        Voice& freeVoice() { for (auto& v : voices) if (! v.on) return v; return voices[(size_t) rng.below (NV)]; }

        void tone (double f, double decay, double amp, double pan, double delayS)
        {
            auto& v = freeVoice();
            v = Voice();
            v.on = true; v.f = f; v.decay = decay; v.amp = amp; v.wait = (int) (delayS * sr);
            spatial.placePan (v.pan, sk::clampd (pan, -1.0, 1.0) * 1.1, 0.0, sk::clampd (pan, -1.0, 1.0));
        }
        void noise (double delayS, double att, double decay, double len, double f0, double f1, double q, double pan)
        {
            auto& v = freeVoice();
            v = Voice();
            v.on = true; v.noise = true; v.att = att; v.decay = decay; v.len = len; v.f = f0; v.f2 = f1; v.q = q; v.amp = 0.8; v.wait = (int) (delayS * sr);
            v.bp.bandpass (sr, f0, q);
            spatial.placePan (v.pan, sk::clampd (pan, -1.0, 1.0) * 1.1, 0.0, sk::clampd (pan, -1.0, 1.0));
        }
        // a piece of your track, at a rate (2 = an octave up), driven
        void grain (double rate, double lenS, double amp, double pan, double drive)
        {
            Grain* g = &grains[0];
            for (auto& q : grains) if (! q.on) { g = &q; break; }
            g->on = true; g->n = 0; g->wait = 0;
            g->len = std::max (64, (int) (lenS * sr));
            g->rate = rate;
            const double need = g->len * std::max (0.0, rate - 1.0) + 8.0;
            g->delay = std::min ((double) inRing.size - 8.0, need + rng.uni() * 0.3 * sr);
            g->amp = amp; g->drive = drive;
            g->norm = 0.5 / std::max (0.05, peakIn);
            spatial.placePan (g->pan, sk::clampd (pan, -1.0, 1.0) * 1.1, 0.0, sk::clampd (pan, -1.0, 1.0));
        }

        double sr = 48000.0, bpm = 120.0;
        sk::Rng rng;
        std::array<float, kNumParams> last {};
        bool dirty = true;
        sk::affix::Glide mix, battle, outGain;
        double lvl = 0, inLvl = 0, peakIn = 0.1;
        int holdoff = 0, onsets = 0;
        sk::affix::Chain chain;
        sk::Ring inRing;
        sk::Env fastEnv, slowEnv, lvlEnv;
        std::array<Voice, NV> voices;
        std::array<Grain, NG> grains;
        sk::Fdn8 reverb;
        sk::Spatial spatial;
        sk::Bus bus;
        sk::Limiter limiter;
    };
}
