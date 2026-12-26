#pragma once

// Cabal: Choir, one to eight singers. Plain C++, no JUCE.
// Source: a glottal pulse after the LF model (flow derivative, solved for no net flow), as band-limited tables for five open
// quotients (Open) with the vocal folds' soft or hard closing as a one-pole tilt (Tension), and breath that is let through while the
// folds are open (Air). Throat: five formants per singer side by side, the first one as a low-pass so the fundamental stays, moved
// up with the note when it would lie below it, as singers do. Each singer has their own pitch, vibrato, timing, throat and place.
// All eight run side by side in plain loops of 8. The level is held from the sum over the harmonics.
// Style: Sung; Chant, a low throat chant (every other closing of the folds is weaker and uneven, so a voice an octave under
// comes in, with little vibrato); Wail, a desert wail (the note is scooped from below, turns up and back, wide vibrato).

#include "SpiritRelic.h"

namespace cnc
{
    namespace choir
    {
        constexpr int kN = 8, kF = 5, kOpen = 5, kMips = 11, kLen = 2048, kHarm = 1024;
        struct Vowel { float hz[kF], db[kF], bw[kF]; };
        // bass, tenor, alto, high x I E A O U: the usual published singing formants
        inline const Vowel kVowel[4][5] = {
            { { {250,1750,2600,3050,3340},{0,-30,-16,-22,-28},{60,90,100,120,120} }, { {400,1620,2400,2800,3100},{0,-12,-9,-12,-18},{40,80,100,120,120} }, { {600,1040,2250,2450,2750},{0,-7,-9,-9,-20},{60,70,110,120,130} }, { {400,750,2400,2600,2900},{0,-11,-21,-20,-40},{40,80,100,120,120} }, { {350,600,2400,2675,2950},{0,-20,-32,-28,-36},{40,80,100,120,120} } },
            { { {290,1870,2800,3250,3540},{0,-15,-18,-20,-30},{40,90,100,120,120} }, { {400,1700,2600,3200,3580},{0,-14,-12,-14,-20},{70,80,100,120,120} }, { {650,1080,2650,2900,3250},{0,-6,-7,-8,-22},{80,90,120,130,140} }, { {400,800,2600,2800,3000},{0,-10,-12,-12,-26},{70,80,100,130,135} }, { {350,600,2700,2900,3300},{0,-20,-17,-14,-26},{40,60,100,120,120} } },
            { { {350,1700,2700,3700,4950},{0,-20,-30,-36,-60},{50,100,120,150,200} }, { {400,1600,2700,3300,4950},{0,-24,-30,-35,-60},{60,80,120,150,200} }, { {800,1150,2800,3500,4950},{0,-4,-20,-36,-60},{80,90,120,130,140} }, { {450,800,2830,3500,4950},{0,-9,-16,-28,-55},{70,80,100,130,135} }, { {325,700,2530,3500,4950},{0,-12,-30,-40,-64},{50,60,170,180,200} } },
            { { {270,2140,2950,3900,4950},{0,-12,-26,-26,-44},{60,90,100,120,120} }, { {350,2000,2800,3600,4950},{0,-20,-15,-40,-56},{60,100,120,150,200} }, { {800,1150,2900,3900,4950},{0,-6,-32,-20,-50},{80,90,120,130,140} }, { {450,800,2830,3800,4950},{0,-11,-22,-22,-50},{70,80,100,130,135} }, { {325,700,2700,3800,4950},{0,-16,-35,-40,-60},{50,60,170,180,200} } } };

        struct Glottis
        {
            std::vector<float> t = std::vector<float> ((size_t) (kOpen * kMips * (kLen + 1))); float mag[kOpen][kHarm + 1] = {}; static constexpr double kOq[kOpen] = { 0.32, 0.46, 0.6, 0.76, 0.94 };
            Glottis()
            {
                const int M = 4 * kLen; ash::Fft big, small; big.prepare (M); small.prepare (kLen); std::vector<double> re ((size_t) M), im ((size_t) M), a ((size_t) kLen), b ((size_t) kLen);
                for (int o = 0; o < kOpen; ++o)
                {
                    const double te = kOq[o], w = spec::kPi / (te * (0.74 - 0.04 * o)); double lo = -5 / te, hi = 60 / te;   // e^(at) sin (wt) whose sum is zero at the closing
                    auto net = [&] (double x) { return (std::exp (x * te) * (x * std::sin (w * te) - w * std::cos (w * te)) + w) / (x * x + w * w); };
                    for (int i = 0; i < 80; ++i) { const double m = 0.5 * (lo + hi); (net (m) > 0 ? lo : hi) = m; }
                    const double al = 0.5 * (lo + hi), top = -std::exp (al * te) * std::sin (w * te);
                    for (int i = 0; i < M; ++i) { const double x = (double) i / M - (1 - te); re[(size_t) i] = x > 0 ? std::exp (al * x) * std::sin (w * x) / top : 0; im[(size_t) i] = 0; }   // the folds close at phase 0
                    big.forward (re.data(), im.data());
                    for (int h = 0; h <= kHarm; ++h) mag[o][h] = h == 0 ? 0.0f : (float) (2.0 / M * std::sqrt (re[(size_t) h] * re[(size_t) h] + im[(size_t) h] * im[(size_t) h]));
                    for (int m = 0; m < kMips; ++m)
                    {
                        std::fill (a.begin(), a.end(), 0.0); std::fill (b.begin(), b.end(), 0.0);
                        for (int h = 1; h <= (kHarm >> m) && h < kLen / 2; ++h) { a[(size_t) h] = re[(size_t) h] / M; b[(size_t) h] = -im[(size_t) h] / M; a[(size_t) (kLen - h)] = a[(size_t) h]; b[(size_t) (kLen - h)] = -b[(size_t) h]; }
                        small.forward (a.data(), b.data()); float* p = &t[(size_t) ((o * kMips + m) * (kLen + 1))]; for (int i = 0; i <= kLen; ++i) p[i] = (float) a[(size_t) (i & (kLen - 1))];
                    }
                }
            }
            const float* at (int o, int m) const { return &t[(size_t) ((o * kMips + m) * (kLen + 1))]; }
            static const Glottis& get() { static const Glottis g; return g; }
        };
    }

    class SpiritChoir final : public Spirit
    {
    public:
        void prepare (double rate, int) override { sr = rate; dt = kBlock / sr; glot = &choir::Glottis::get(); ear.prepare (sr); end.prepare (sr); start (NoteInfo(), nullptr, 1); }

        void start (const NoteInfo& ni, const LayerData*, std::uint32_t seed) override
        {
            info = ni; vel = velNow = spec::velGain (ni.velocity); effort = (std::clamp (ni.velocity, 0.0f, 1.0f) - 0.787f) * 0.35f; spec::Rng r; r.seed (seed); time = 0; endTime = 0; fresh = true; held = true; norm = -1; hz = ni.hz; ending = 0; normWait = 0; fmLast = 0;
            for (int k = 0; k < kN; ++k)
            {
                auto& s = one[k]; s = Singer(); s.late = k == 0 ? 0.0f : r.uni(); s.tune = (k == 0 ? 0.35f : 1.0f) * ((k & 1) ? 1.0f : -1.0f) * (0.35f + 0.65f * r.uni()); s.size = ((k + 1) & 2 ? 1.0f : -1.0f) * (0.3f + 0.7f * r.uni()) * (k == 0 ? 0.3f : 1.0f);
                s.rate = 1 + 0.13f * r.bip(); s.deep = 1 + 0.3f * r.bip(); s.vib = r.uni(); s.wait = 0.15f + 0.25f * r.uni(); s.place = k == 0 ? 0.0f : ((k & 1) ? 1.0f : -1.0f) * (float) ((k + 1) / 2) / 4.0f; s.loud = 1 - 0.25f * r.uni() * (k > 0); s.con = 99;
                phase[k] = r.next(); noise[k] = r.next(); odd[k] = 0; rough[k] = 1; incNow[k] = 0; gNow[k] = vNow[k] = nNow[k] = dNow[k] = 0; tilt[k] = hpf[k] = 0; pan[0][k] = pan[1][k] = 0; rnd[k] = r.next();
            }
            std::memset (s1, 0, sizeof s1); std::memset (s2, 0, sizeof s2); std::memset (bs, 0, sizeof bs); std::memset (co, 0, sizeof co); std::memset (g, 0, sizeof g); bodyCalls = 0; bodyFresh[0] = bodyFresh[1] = true; dcX[0] = dcX[1] = dcY[0] = dcY[1] = 0; tiltK = -1; openNow = -1;
            end.start(); ear.reset();
        }
        void release() override { if (held) { held = false; endTime = 0; } }
        void choke() override { end.choked = true; }
        bool silent() const override { return end.over(); }
        unsigned accepts() const override { return acStrike | acExcite | acFM | acBody; }
        void bands (float out[kBands]) const override { ear.get (out); }

        void render (SpiritBlock& b) override
        {
            using namespace choir; bodyCalls = 0;
            const float hz0 = spec::okHz (b.pitchHz != nullptr ? b.pitchHz[0] : info.hz); hz = hz0; const float count = std::clamp (b.dial[6], 1.0f, 8.0f);
            if (b.strikeAt >= 0 && b.strikeAt < kBlock) { end.strike(); vel = spec::velGain (b.strikeVel > 0 ? b.strikeVel : info.velocity); const int kind = (int) (nextRnd (0) >> 30); for (int k = 0; k < kN; ++k) { auto& s = one[k]; s.con = -0.25f * s.late * std::clamp (b.dial[8], 0.0f, 150.0f) * 0.001f; s.kind = kind; s.hit = 0.4f + 0.6f * std::clamp (b.strikeVel, 0.0f, 1.0f); } }
            // Consonant: each singer's own note opens with it, when they come in (a tied Strike still brings its own)
            const int say = std::clamp ((int) std::lround (b.opt[6]), 0, 4);
            if (fresh && say > 0 && info.ownHit) { const int kind = say < 4 ? say - 1 : (int) (nextRnd (0) % 3u); for (auto& s : one) { s.con = -s.late * std::clamp (b.dial[8], 0.0f, 150.0f) * 0.001f; s.kind = kind; s.hit = 0.4f + 0.6f * std::clamp (info.velocity, 0.0f, 1.0f); } }
            mouth (b, hz0);
            const float air = spec::pct (b.dial[4]), open = spec::pct (b.dial[2]) * (kOpen - 1.001f); if (openNow < 0) openNow = open;
            float tense = spec::pct (b.dial[5]) + effort; const int stop = std::clamp ((int) std::lround (b.opt[4]), 0, 2), style = std::clamp ((int) std::lround (b.opt[5]), 0, 2); const bool chant = style == 1, wail = style == 2;
            if (! held) { endTime += dt; ending = std::min (1.0f, ending + (float) (dt / 0.4)); tense -= (stop == 0 ? 0.25f : 0.1f) * ending; if (stop == 0) end.released = true; } else ending = 0;
            tense = std::clamp (tense + (chant ? 0.14f : wail ? 0.1f : 0.0f), 0.0f, 1.0f); tiltHz = 650.0f * std::exp2 (4.6f * tense); const float tk = (float) (1 - std::exp (-spec::kTau * std::min (0.4 * sr, (double) tiltHz) / sr)); if (tiltK < 0) tiltK = tk;
            const float voiced = std::sqrt (1 - air * air * air), breathy = 0.018f * air + 0.14f * air * air * air;

            // ---- each singer: pitch, vibrato, coming in and stopping
            float inc[kN], amp[kN], vo[kN], no[kN], di[kN]; const float scatter = std::clamp (b.dial[7], 0.0f, 50.0f), timing = std::clamp (b.dial[8], 0.0f, 150.0f) * 0.001f, depth = std::clamp (b.dial[10], 0.0f, 100.0f), rate = std::clamp (b.dial[11], 3.0f, 8.0f); const int onset = std::clamp ((int) std::lround (b.opt[3]), 0, 2);
            float mean = 0, w = 0; for (int k = 0; k < kN; ++k) { const float x = std::clamp (count - k, 0.0f, 1.0f); mean += one[k].tune * x; w += x; } mean = count > 1 ? mean / w : one[0].tune;
            const float wander = (float) std::exp (-dt / 0.09), stir = std::sqrt (3 * (1 - wander * wander)); bool any = false; double power = 0;
            for (int k = 0; k < kN; ++k)
            {
                auto& s = one[k]; const float in = std::clamp (count - k, 0.0f, 1.0f); const float t = (float) time - s.late * timing;
                s.stir = s.stir * wander + stir * ((float) (nextRnd (k) >> 8) / 8388608.0f - 1.0f); s.drift += (s.stir - s.drift) * (float) (dt / 0.03);
                s.vib += rate * s.rate * (float) dt; if (s.vib >= 1) s.vib -= 1;
                const float sway = std::clamp ((t - s.wait) / 0.45f, 0.0f, 1.0f), sine = std::sin ((float) spec::kTau * s.vib); float cents = scatter * (s.tune - mean) + s.drift * (0.5f + 0.16f * scatter) + (chant ? 0.3f : 1.0f) * depth * s.deep * sway * sine - 2.5f * scatter * std::exp (-std::max (0.0f, t) / 0.05f);
                if (wail)      // up into the note from below; then, now and again, a quick turn above it, and a vibrato that opens wide
                {
                    const float u = std::max (0.0f, t), at = u * s.rate + 0.07f * (float) k, slot = std::floor (at / 0.85f);
                    const float toss = std::fmod (std::fabs (std::sin (slot * 12.9898f + (float) k * 78.233f)) * 43758.547f, 1.0f);      // each turn comes a little early or late, and some not at all
                    const float turn = toss < 0.2f ? 1.0f : at - slot * 0.85f - 0.55f * toss;
                    cents += -380.0f * std::exp (-u / 0.13f) + 45.0f * sway * sine;
                    if (u > 0.45f && turn >= 0 && turn < 0.22f) cents += (turn < 0.11f ? 210.0f : -90.0f) * std::sin ((float) spec::kPi * std::fmod (turn, 0.11f) / 0.11f);
                }
                s.cents = cents; inc[k] = (float) std::min (2.0e9, hz0 * std::exp2 (cents / 1200.0) / sr * 4294967296.0);
                // coming in
                float voice = 0, breath = 0, hiss = 0;
                if (t >= 0) { const float x = t / (onset == 1 ? 0.007f : onset == 2 ? 0.2f : 0.075f), y = onset == 2 ? x - 0.35f : x + (float) (dt / 0.075); voice = y >= 1 ? 1 : y <= 0 ? 0 : y * y * (3 - 2 * y); breath = std::min (1.0f, t / 0.03f + 0.02f); if (onset == 2) breath += 6.0f * std::exp (-t / 0.09f) * std::min (1.0f, t / 0.03f) / (0.3f + 2 * air); if (onset == 1) hiss = 0.25f * std::exp (-t / 0.006f); }
                // stopping, each in their own time
                if (! held && stop > 0) { const float q = (float) endTime - 0.6f * s.late * timing; if (q > 0) { if (stop == 1) { voice *= std::exp (-q / 0.09f); breath = (breath + 5.0f * (1 - std::exp (-q / 0.08f)) / (0.3f + 2 * air)) * std::exp (-std::max (0.0f, q - 0.15f) / 0.16f); } else { const float c = std::max (0.0f, 1 - q / 0.03f); voice *= c * c; breath *= c; } } }
                // a consonant: a burst, the voice shut for a moment, then the mouth opens
                if (s.con < 1)
                {
                    s.con += (float) dt; const float c = s.con; if (c >= 0) { const float shut = c < 0.028f ? 0.06f : std::min (1.0f, 0.06f + (c - 0.028f) / 0.025f); voice *= 1 - s.hit * (1 - shut); hiss += s.hit * (s.kind == 0 ? 0.55f : 0.9f) * std::exp (-c / (s.kind == 2 ? 0.02f : 0.009f)); breath += s.hit * (6.0f + 4 * (s.kind == 1)) * std::exp (-c / 0.018f) / (0.3f + 2 * air); }
                }
                amp[k] = in * s.loud * (chant ? 1.25f : 1.0f) * (1 + 0.05f * sway * std::min (1.0f, depth / 30.0f) * sine); vo[k] = voice * voiced; no[k] = breath * std::max (breathy, 0.006f * (onset == 2 || stop == 1 || s.con < 0.5f)); di[k] = hiss * 0.5f; power += amp[k] * amp[k]; any = any || voice > 1.0e-5f || no[k] > 1.0e-7f || di[k] > 1.0e-6f;
                s.level = amp[k] * voice; s.latems = 1000 * s.late * timing;
            }
            level (count, hz0, openNow, voiced, breathy, (float) power);
            velNow += (vel - velNow) * 0.2f; for (int k = 0; k < kN; ++k) amp[k] *= norm * velNow;
            if (fresh) for (int k = 0; k < kN; ++k) { incNow[k] = inc[k]; vNow[k] = 0; nNow[k] = 0; dNow[k] = 0; gNow[k] = amp[k]; }

            // ---- the source of every singer
            float x[kBlock][kN]; const float f = hz0 * 1.03f * (b.fm != nullptr ? 2.0f : 1.0f); int mip = 0; while (mip < kMips - 1 && (float) (kHarm >> mip) * f > 0.47f * sr) ++mip;
            const float o1 = std::clamp (open, 0.0f, kOpen - 1.001f), dOpen = (o1 - openNow) / kBlock, dTilt = (tk - tiltK) / kBlock, back = 1.0f / hz0, inv = 1.0f / kBlock; float dI[kN], dV[kN], dN[kN], dD[kN]; for (int k = 0; k < kN; ++k) { dI[k] = (inc[k] - incNow[k]) * inv; dV[k] = (vo[k] - vNow[k]) * inv; dN[k] = (no[k] - nNow[k]) * inv; dD[k] = (di[k] - dNow[k]) * inv; }
            const float hpk = (float) (1 - std::exp (-spec::kTau * 2500.0 / sr)); float hiss[kBlock][kN]; const float shine = std::sqrt ((float) sr / 48000.0f);
            // singers who are out, and were, make no sound: their half of the group rests
            int lanes = kN; { bool rest = ! fresh; for (int k = 4; k < kN; ++k) rest = rest && amp[k] == 0 && pan[0][k] == 0 && pan[1][k] == 0; if (rest) { lanes = 4; std::memset (hiss, 0, sizeof hiss); } }
            for (int j = 0; j < kBlock; ++j)
            {
                const float rt = (b.pitchHz != nullptr ? spec::okHz (b.pitchHz[j]) : hz0) * back; openNow += dOpen; tiltK += dTilt; const int o = std::min (kOpen - 2, (int) openNow); const float ow = openNow - o; const float* A = glot->at (o, mip); const float* B = glot->at (o + 1, mip);
                float bend = 0; if (b.fm != nullptr) { const float q = b.fm[j]; bend = (q > -4 ? (q < 4 ? q : 4.0f) : -4.0f) * (spec::kFmIndex * 0.15915494f); } fmLast += (bend - fmLast) * 0.6f; if (std::abs (fmLast) < 1.0e-9f) fmLast = 0;
                const std::uint32_t off = (std::uint32_t) (std::int64_t) (fmLast * 4294967296.0f); const float oq = 0.32f + 0.155f * openNow, inOq = 1.0f / oq;
                float ex = 0; if (b.excite != nullptr) { ex = b.excite[j]; ex = (ex > -2 ? (ex < 2 ? ex : 2.0f) : -2.0f) * exNow; }
                using spec::V4; using spec::U4; const V4 zero = V4::all (0), one4 = V4::all (1), oq4 = V4::all (oq - 1.0f), io4 = V4::all (inOq), sh = V4::all (4.656612873e-10f * shine), tk4 = V4::all (tiltK), hp4 = V4::all (hpk), ex4 = V4::all (ex);
                for (int h = 0; h < lanes; h += 4)
                {
                    const V4 in = V4::at (incNow + h) + V4::at (dI + h); in.to (incNow + h);
                    std::uint32_t was[4]; std::memcpy (was, phase + h, sizeof was); const U4 now = U4::at (phase + h) + U4::whole (least (in * V4::all (rt), V4::all (2.0e9f))); now.to (phase + h); const U4 p = now + U4::all (off);
                    std::uint32_t at[4]; p.down<21>().to (at); float a0[4], a1[4], b0[4], b1[4]; for (int q = 0; q < 4; ++q) { const auto i = at[q]; a0[q] = A[i]; a1[q] = A[i + 1]; b0[q] = B[i]; b1[q] = B[i + 1]; }
                    const V4 fr = (p & U4::all (0x1fffffu)).real() * V4::all (1.0f / 2097152.0f), a = V4::at (a0) + (V4::at (a1) - V4::at (a0)) * fr, c = V4::at (b0) + (V4::at (b1) - V4::at (b0)) * fr, ph = p.down<8>().real() * V4::all (1.0f / 16777216.0f);
                    V4 src = a + (c - a) * V4::all (ow);
                    if (chant)      // the folds' cycles come in pairs, a strong one and a weak, uneven one; they change hands in the closed part
                    {
                        float give[4]; for (int q = 0; q < 4; ++q) { if (phase[h + q] < was[q]) { odd[h + q] ^= 1u; rough[h + q] = 0.86f + 0.28f * (float) (nextRnd (h + q) >> 8) / 16777216.0f; } give[q] = (odd[h + q] != 0 ? 0.36f : 1.0f) * rough[h + q]; }
                        src = src * V4::at (give);
                    }
                    U4 v = U4::at (noise + h); v.step(); v.to (noise + h); const V4 white = v.real() * sh;
                    V4 t = V4::at (tilt + h); t = t + (src - t) * tk4; t.to (tilt + h);
                    const V4 vn = V4::at (vNow + h) + V4::at (dV + h), nn = V4::at (nNow + h) + V4::at (dN + h), dn = V4::at (dNow + h) + V4::at (dD + h); vn.to (vNow + h); nn.to (nNow + h); dn.to (dNow + h);
                    const V4 y = (ph + oq4) * io4, gate = V4::all (0.35f) + above (y, zero, V4::all (2.6f) * y * (one4 - y), zero);      // breath comes through while the folds are open
                    (t * vn + white * gate * nn + ex4).to (x[j] + h); V4 lo = V4::at (hpf + h); lo = lo + (white - lo) * hp4; lo.to (hpf + h); ((white - lo) * dn).to (hiss[j] + h);
                }
            }
            // ---- the throats
            float y[kBlock][kN]; if (lanes < kN) std::memset (y, 0, sizeof y);
            if (fresh) for (int q = 0; q < kF; ++q) { std::memcpy (co[q][0], target[q][0], sizeof (float) * kN); std::memcpy (co[q][1], target[q][1], sizeof (float) * kN); std::memcpy (co[q][2], target[q][2], sizeof (float) * kN); std::memcpy (g[q], target[q][3], sizeof (float) * kN); }
            for (int h = 0; h < lanes; h += 4)                           // four throats at a time, their resonances side by side: none waits for another
            {
                using spec::V4; struct Res { V4 e1, e2, e3, eg, f1, f2, f3, fg, w1, w2; } m[kF]; const V4 in4 = V4::all (inv);
                for (int q = 0; q < kF; ++q)
                {
                    const float (&T)[4][kN] = target[q]; auto& r = m[q]; r.e1 = V4::at (co[q][0] + h); r.e2 = V4::at (co[q][1] + h); r.e3 = V4::at (co[q][2] + h); r.eg = V4::at (g[q] + h); r.w1 = V4::at (s1[q] + h); r.w2 = V4::at (s2[q] + h);
                    r.f1 = (V4::at (T[0] + h) - r.e1) * in4; r.f2 = (V4::at (T[1] + h) - r.e2) * in4; r.f3 = (V4::at (T[2] + h) - r.e3) * in4; r.fg = (V4::at (T[3] + h) - r.eg) * in4;
                }
                for (int j = 0; j < kBlock; ++j)
                {
                    const V4 xj = V4::at (x[j] + h); V4 yj = V4::at (hiss[j] + h);
                    for (int q = 0; q < kF; ++q)
                    {
                        auto& r = m[q]; r.e1 = r.e1 + r.f1; r.e2 = r.e2 + r.f2; r.e3 = r.e3 + r.f3; r.eg = r.eg + r.fg; const V4 v3 = xj - r.w2, v1 = r.e1 * r.w1 + r.e2 * v3, v2 = r.w2 + r.e2 * r.w1 + r.e3 * v3;
                        r.w1 = v1 + v1 - r.w1; r.w2 = v2 + v2 - r.w2; yj = yj + (q == 0 ? v2 : v1) * r.eg;
                    }
                    yj.to (y[j] + h);
                }
                for (int q = 0; q < kF; ++q) { m[q].w1.to (s1[q] + h); m[q].w2.to (s2[q] + h); }
            }
            for (int q = 0; q < kF; ++q)
            {
                std::memcpy (co[q][0], target[q][0], sizeof (float) * kN); std::memcpy (co[q][1], target[q][1], sizeof (float) * kN); std::memcpy (co[q][2], target[q][2], sizeof (float) * kN); std::memcpy (g[q], target[q][3], sizeof (float) * kN);
                for (int k = 0; k < kN; ++k) { if (std::abs (s1[q][k]) < 1.0e-15f) s1[q][k] = 0; if (std::abs (s2[q][k]) < 1.0e-15f) s2[q][k] = 0; }
            }
            // ---- out: every singer on their place
            const float spread = std::min (1.0f, (count - 1) / 2.0f) * 0.8f; float pl[kN], pr[kN], dl[kN], dr[kN];
            for (int k = 0; k < kN; ++k) { const float p = one[k].place * spread, l = amp[k] * std::sqrt (1 - p), r = amp[k] * std::sqrt (1 + p); if (fresh) { pan[0][k] = l; pan[1][k] = r; } pl[k] = pan[0][k]; pr[k] = pan[1][k]; dl[k] = (l - pl[k]) * inv; dr[k] = (r - pr[k]) * inv; pan[0][k] = l; pan[1][k] = r; }
            const float r = (float) (1.0 - spec::kTau * 10.0 / sr);
            for (int j = 0; j < kBlock; ++j)
            {
                float a[kN], c[kN]; for (int k = 0; k < kN; ++k) { pl[k] += dl[k]; pr[k] += dr[k]; a[k] = y[j][k] * pl[k]; c[k] = y[j][k] * pr[k]; }
                const float l = (a[0] + a[1]) + (a[2] + a[3]) + ((a[4] + a[5]) + (a[6] + a[7])), q = (c[0] + c[1]) + (c[2] + c[3]) + ((c[4] + c[5]) + (c[6] + c[7]));
                dcY[0] = l - dcX[0] + r * dcY[0]; dcX[0] = l; dcY[1] = q - dcX[1] + r * dcY[1]; dcX[1] = q; b.outL[j] = dcY[0]; b.outR[j] = dcY[1];
            }
            for (auto& d : dcY) if (std::abs (d) < 1.0e-15f) d = 0;
            for (int k = 0; k < kN; ++k) { if (std::abs (tilt[k]) < 1.0e-15f) tilt[k] = 0; if (std::abs (hpf[k]) < 1.0e-15f) hpf[k] = 0; }
            end.done = ! held && stop > 0 && ! any; end.run (b.outL, b.outR, kBlock); ear.run (b.outL, b.outR, kBlock); time += dt; fresh = false;
        }

        // tie Vocode: a sound through this mouth, at about its own level. Up to two channels a block.
        void bodyFilter (const float* in, float* out, int n) override
        {
            using namespace choir; const int c = std::min (1, bodyCalls++); float sum = 1.0e-6f, G[kF], C[kF][3];
            for (int q = 0; q < kF; ++q)
            {
                const float F = std::min ((float) (0.45 * sr), nowHz[q]), w = (float) std::tan (spec::kPi * F / sr), k = std::max (0.06f, 1.4f * nowBw[q] / nowHz[q]); C[q][0] = 1 / (1 + w * (w + k)); C[q][1] = w * C[q][0]; C[q][2] = w * C[q][1];
                const float a = std::exp2 (nowDb[q] / 6.0206f) * std::sqrt (nowHz[q] / nowHz[0]); G[q] = a * k * ((q & 1) ? -1.0f : 1.0f); sum += a * a * k * std::min (1.0f, 900.0f / nowHz[q]);
            }
            const float make = 1.6f / std::sqrt (sum); const bool fr = bodyFresh[c]; bodyFresh[c] = false; if (fr) for (int q = 0; q < kF; ++q) { bco[c][q][0] = C[q][0]; bco[c][q][1] = C[q][1]; bco[c][q][2] = C[q][2]; bco[c][q][3] = G[q] * make; }
            float buf[kBlock]; for (int at = 0; at < n; at += kBlock)
            {
                const int m = std::min (kBlock, n - at); for (int j = 0; j < m; ++j) { buf[j] = in[at + j]; out[at + j] = 0; }
                for (int q = 0; q < kF; ++q)
                {
                    float* z = bs[c][q]; float* e = bco[c][q]; const float d0 = (C[q][0] - e[0]) / m, d1 = (C[q][1] - e[1]) / m, d2 = (C[q][2] - e[2]) / m, d3 = (G[q] * make - e[3]) / m;
                    for (int j = 0; j < m; ++j) { e[0] += d0; e[1] += d1; e[2] += d2; e[3] += d3; const float v3 = buf[j] - z[1], v1 = e[0] * z[0] + e[1] * v3, v2 = z[1] + e[1] * z[0] + e[2] * v3; z[0] = 2 * v1 - z[0]; z[1] = 2 * v2 - z[1]; out[at + j] += (q == 0 ? v2 : v1) * e[3]; }
                    if (std::abs (z[0]) < 1.0e-15f) z[0] = 0;
                    if (std::abs (z[1]) < 1.0e-15f) z[1] = 0;
                }
            }
        }

        void view (SpiritView& v) const override
        {
            using namespace choir; v.na = 128; v.nb = 64; v.np = kN;
            for (int i = 0; i < v.na; ++i) { const float f = 80.0f * std::pow (62.5f, i / 127.0f); v.a[(size_t) i] = std::clamp (1 + 20 * std::log10 (throat (f) + 1.0e-6f) / 60, 0.0f, 1.0f); }
            float top = 1.0e-9f; for (int h = 1; h <= 64; ++h) { v.b[(size_t) h - 1] = h * hz < 0.47f * sr ? source (h) * throat (h * hz) : 0; top = std::max (top, v.b[(size_t) h - 1]); }
            for (int h = 0; h < 64; ++h) v.b[(size_t) h] = std::clamp (1 + 20 * std::log10 (v.b[(size_t) h] / top + 1.0e-6f) / 60, 0.0f, 1.0f);
            for (int k = 0; k < kN; ++k) v.pt[(size_t) k] = { one[k].cents, one[k].latems, one[k].level * (float) (end.fade * end.damp), 0 };
            v.pos = vowel; v.level = end.peak;
        }

    private:
        static constexpr int kN = choir::kN, kF = choir::kF;
        struct Singer { float late = 0, tune = 0, size = 0, rate = 1, deep = 1, vib = 0, wait = 0, place = 0, loud = 1, stir = 0, drift = 0, con = 99, hit = 0, cents = 0, level = 0, latems = 0; int kind = 0; };
        std::uint32_t nextRnd (int k) { std::uint32_t v = rnd[k]; v ^= v << 13; v ^= v >> 17; v ^= v << 5; return rnd[k] = v; }

        // where the mouth is going, and how fast (Glide); the filters of every singer for the end of this block
        void mouth (const SpiritBlock& b, float f0)
        {
            using namespace choir; const float v = spec::pct (b.dial[0]), size = std::exp2 (std::clamp (b.dial[1], -12.0f, 12.0f) / 12.0f); const int range = std::clamp ((int) std::lround (b.opt[0]), 0, 3), from = std::clamp ((int) std::lround (b.opt[1]), 0, 4), to = std::clamp ((int) std::lround (b.opt[2]), 0, 4);
            const float glide = std::clamp (b.dial[3], 0.0f, 1000.0f) * 0.001f, k = (float) (1 - std::exp (-dt / (0.003 + glide * 0.4))); const auto& A = kVowel[range][from]; const auto& B = kVowel[range][to]; static constexpr float rest[kF] = { 500, 1450, 2500, 3400, 4500 };
            for (int q = 0; q < kF; ++q)
            {
                const float th = std::log2 (A.hz[q]) + (std::log2 (B.hz[q]) - std::log2 (A.hz[q])) * v, td = A.db[q] + (B.db[q] - A.db[q]) * v, tb = A.bw[q] + (B.bw[q] - A.bw[q]) * v;
                if (fresh) { lh[q] = glide > 0.001f ? th + 0.45f * (std::log2 (rest[q]) - th) : th; nowDb[q] = td; nowBw[q] = tb; } else { lh[q] += (th - lh[q]) * k; nowDb[q] += (td - nowDb[q]) * k; nowBw[q] += (tb - nowBw[q]) * k; }
            }
            vowel = fresh ? v : vowel + (v - vowel) * k; sizeNow = fresh ? size : sizeNow + (size - sizeNow) * std::min (1.0f, (float) (dt / 0.01));
            float base[kF]; for (int q = 0; q < kF; ++q) base[q] = std::exp2 (lh[q]) * sizeNow;
            const float c = one[0].con; if (c >= 0 && c < 0.3f) { const float x = one[0].hit * std::exp (-c / 0.035f); base[0] *= 1 - 0.55f * x; base[1] += ((one[0].kind == 0 ? 900.0f : one[0].kind == 1 ? 1800.0f : 2300.0f) * sizeNow - base[1]) * 0.6f * x; }
            place (base, f0, nowHz); const float mix = spec::pct (b.dial[9]) * 3.0f / 12.0f; float hzs[kF], raw[kF];
            for (int s = 0; s < kN; ++s)
            {
                const float z = std::exp2 (one[s].size * mix); for (int q = 0; q < kF; ++q) raw[q] = base[q] * z; place (raw, f0, hzs);
                for (int q = 0; q < kF; ++q)
                {
                    const float F = std::min ((float) (0.45 * sr), hzs[q]), kq = width (q, hzs[q]), x = (float) spec::kPi * F / (float) sr, x2 = x * x, w = x < 0.8f ? x * (1 + x2 * (0.3333333f + x2 * (0.1333333f + x2 * (0.0539683f + x2 * 0.0218695f)))) : std::tan (x);
                    const float a1 = 1 / (1 + w * (w + kq)); target[q][0][s] = a1; target[q][1][s] = w * a1; target[q][2][s] = w * w * a1; target[q][3][s] = peak (q, hzs[q], hzs[0]) * kq;
                }
            }
        }
        // the first formant never falls below the note, and the others keep their order
        static void place (const float* in, float f0, float* out) { const float lift = f0 * 1.04f; float last = 0; for (int q = 0; q < kF; ++q) { const float f = q == 0 ? std::pow (std::pow (in[0], 8.0f) + std::pow (lift, 8.0f), 0.125f) : std::max (in[q], last * 1.1f); out[q] = f; last = f; } }
        float width (int q, float f) const { return std::max (0.028f, nowBw[q] * 1.15f / f) + (q == 0 ? 0.02f : 0.0f); }
        // a formant's level against a source that falls by 6 dB an octave and is tilted as in a middling voice; signs alternate so the valleys between stay filled
        float peak (int q, float f, float f1) const { const float t = f / 3200.0f, t1 = f1 / 3200.0f; return std::exp2 (nowDb[q] / 6.0206f) * f / f1 * std::sqrt ((1 + t * t) / (1 + t1 * t1)) * ((q & 1) ? -1.0f : 1.0f); }
        // the mean throat at a frequency
        float throat (float f) const
        {
            float re = 0, im = 0; for (int q = 0; q < kF; ++q) { const float F = nowHz[q], k = width (q, F), x = f / F, dr = 1 - x * x, di = k * x, m = 1 / (dr * dr + di * di + 1.0e-9f), a = peak (q, F, nowHz[0]) * k; if (q == 0) { re += a * dr * m; im -= a * di * m; } else { re += a * x * di * m; im += a * x * dr * m; } }
            return std::sqrt (re * re + im * im);
        }
        float source (int h) const { const int o = std::min (choir::kOpen - 2, (int) std::max (0.0f, openNow)); const float w = std::max (0.0f, openNow) - o, m = h > choir::kHarm ? 0 : glot->mag[o][h] + (glot->mag[o + 1][h] - glot->mag[o][h]) * w, t = h * hz / tiltHz; return m / std::sqrt (1 + t * t); }

        // the loudness these singers would have, summed over the harmonics; the output is brought to one level from it
        void level (float count, float f0, float, float voiced, float breathy, float power)
        {
            if (--normWait > 0 && ! fresh) { norm += (normTo - norm) * (float) (1 - std::exp (-dt / (normTo < norm ? 0.003 : 0.02))); return; }
            normWait = sr > 60000 ? 8 : 4; const int all = std::max (1, std::min (choir::kHarm, (int) (std::min (6000.0f, 0.45f * (float) sr) / f0))); const float step = std::max (1.0f, all / 56.0f); double p = 0;
            for (float h = 1; h <= all; h += step) { const int i = (int) h; const float a = source (i) * throat (i * f0); p += 0.5 * a * a * step; }
            double n = 0; for (int q = 0; q < kF; ++q) { const float F = nowHz[q], a = peak (q, F, nowHz[0]); n += a * a * width (q, F) * F * spec::kPi / 48000.0 * 0.333 * 0.35; }
            normTo = (float) (0.078 / std::sqrt ((p * voiced * voiced + n * breathy * breathy) * std::max (0.05f, power) + 1.0e-10)); normTo = std::min (normTo, 95.0f); (void) count;
            exNow = (float) std::min (0.4, 0.078 * 1.1 / std::sqrt (n * 8.6 * std::max (0.05f, power) + 1.0e-10) / normTo);   // tie Excite is as loud whatever the voice does
            norm = fresh || norm < 0 ? normTo : norm + (normTo - norm) * (float) (1 - std::exp (-dt / (normTo < norm ? 0.003 : 0.02)));
        }

        double sr = 48000, dt = 0.00067, time = 0, endTime = 0; const choir::Glottis* glot = nullptr; NoteInfo info; spec::Ending end; spec::Ear ear; Singer one[kN];
        std::uint32_t phase[kN] = {}, noise[kN] = {}, odd[kN] = {}; float rough[kN] = {}; std::uint32_t rnd[kN] = {}; float incNow[kN] = {}, vNow[kN] = {}, nNow[kN] = {}, dNow[kN] = {}, gNow[kN] = {}, tilt[kN] = {}, hpf[kN] = {}, pan[2][kN] = {};
        float s1[kF][kN] = {}, s2[kF][kN] = {}, co[kF][3][kN] = {}, g[kF][kN] = {}, target[kF][4][kN] = {}; float lh[kF] = {}, nowHz[kF] = { 500, 1450, 2500, 3400, 4500 }, nowDb[kF] = {}, nowBw[kF] = { 80, 90, 120, 130, 140 }, bs[2][kF][2] = {}, bco[2][kF][4] = {}, dcX[2] = {}, dcY[2] = {};
        float vel = 1, velNow = 1, effort = 0, hz = 261, vowel = 0, sizeNow = 1, norm = -1, normTo = 1, tiltHz = 3000, tiltK = -1, openNow = -1, ending = 0, fmLast = 0, exNow = 0.3f; int normWait = 0, bodyCalls = 0; bool fresh = true, held = true, bodyFresh[2] = { true, true };
    };
}
