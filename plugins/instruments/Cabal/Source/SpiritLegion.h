#pragma once

// Cabal, Legion: 48 models in one menu; 40 from MIT-licensed code (Source/legion/, authors in legion/NOTICE.txt), Water rods (SpiritWaterRods.h) and the Forged and Gurdy models (SpiritOrganic.h) our own. Plain C++, no JUCE.
//
// The models were made for 48 kHz and blocks of 12 samples, with constants worked out for both, so they always run that way here and a windowed sinc brings the result
// to the host's rate: the same sound and the same tuning at every rate. At 48 kHz nothing is resampled. The sinc looks ahead, so there is no latency at the note's start.
// One arena a voice holds the chosen model and its buffers; another model is built in it when option 0 changes, inside a fade of 3 ms.
//
// Options: 0 the model (LegionModels.h). Colour, Timbre and Morph are the model's three main controls, renamed by model.
// Strike: 50 is neutral. Models with their own envelope are hit harder or softer; the others get a push, or a softer start.
// Decay: an extra fall by 60 dB over the time set, 20 s = none.
// Gate (option 1): 0 none, 1 Ping (every hit opens it and it falls), 2 Held (open while the key is down), on both outputs, before Blend.
// Options 2 and 3: the gate's Decay and Colour, in % from the middle (-50 to 50), so that 0 is the middle. The code is legion/lpg.h.

#include "LegionModels.h"
#include "SpiritIdol.h"
#include "legion/AllEngines.h"
#include "legion/lpg.h"
#include "SpiritWaterRods.h"
#include "SpiritOrganic.h"
#include <map>
#include <mutex>
#include <new>
#include <numeric>

namespace cnc
{
    namespace lgn
    {
        constexpr int kChunk = 12, kRing = 512, kMaxTaps = 48;
        constexpr double kRate = 48000.0;

        // 48 kHz to the host's rate: exact, because the two rates are a ratio of whole numbers
        struct Rates
        {
            int num = 1, den = 1, taps = 0;                 // each host sample moves num / den native samples on; taps 0 = nothing to do
            std::vector<float> h;                           // den rows of taps
            static std::shared_ptr<const Rates> get (double sr)
            {
                static std::mutex lock; static std::map<int, std::weak_ptr<const Rates>> had; const int hz = std::max (8000, (int) std::lround (sr)); const std::lock_guard<std::mutex> hold (lock);
                if (auto r = had[hz].lock()) return r;
                auto r = std::make_shared<Rates>(); const int g = std::gcd (hz, 48000); r->num = 48000 / g; r->den = hz / g;
                if (hz != 48000)
                {
                    r->taps = hz > 48000 ? 32 : kMaxTaps; const double cut = hz > 48000 ? 1.0 : 0.965 * hz / kRate, half = r->taps / 2; r->h.resize ((size_t) (r->den * r->taps));
                    auto bessel = [] (double x) { double s = 1, t = 1; for (int k = 1; k < 40; ++k) { t *= x * x / (4.0 * k * k); s += t; } return s; };
                    for (int p = 0; p < r->den; ++p)
                    {
                        double sum = 0; float* row = r->h.data() + p * r->taps;
                        for (int k = 0; k < r->taps; ++k)
                        {
                            const double x = k - (half - 1) - (double) p / r->den, w = std::fabs (x) < half ? bessel (8.0 * std::sqrt (1 - x * x / (half * half))) : 0.0, y = osc::kPi * x * cut;
                            const double v = w * (std::fabs (y) < 1e-9 ? 1.0 : std::sin (y) / y); row[k] = (float) v; sum += v;
                        }
                        for (int k = 0; k < r->taps; ++k) row[k] = (float) (row[k] / sum);
                    }
                }
                had[hz] = r; return r;
            }
        };

        template <class... T> constexpr size_t largest() { size_t m = 0; for (size_t s : { sizeof (T)... }) if (s > m) m = s; return m; }
        #define CNC_LEGION_ALL legion::VirtualAnalogEngine, legion::VirtualAnalogVCFEngine, legion::WaveshapingEngine, legion::FMEngine, legion::AdditiveEngine, legion::WavetableEngine, legion::ChordEngine, legion::StringMachineEngine, \
            legion::SwarmEngine, legion::SawCombEngine, legion::NoiseEngine, legion::ParticleEngine, legion::ParticleBurstEngine, legion::GlissonEngine, legion::GendyEngine, legion::StringEngine, legion::ModalEngine, legion::BrassEngine, \
            legion::MetalworkEngine, legion::ShakersEngine, legion::ScannedEngine, legion::StruckBellEngine, legion::BassDrumEngine, legion::SnareDrumEngine, legion::HiHatEngine, legion::CymbalEngine, legion::SkinsEngine, legion::CircuitZapsEngine, \
            legion::SpeechEngine, legion::GrainEngine, legion::VosimEngine, legion::VowelFofEngine, legion::PulsarEngine, legion::SixOpEngine, legion::PhaseDistortionEngine, legion::WaveTerrainEngine, legion::ChiptuneEngine, legion::BytebeatEngine, \
            legion::ToyEngine, legion::LoopbackEngine, WaterRodsEngine, \
            OrganicEngine<okBlow>, OrganicEngine<okSwing>, OrganicEngine<okHorns>, OrganicEngine<okIron>, OrganicEngine<okHurdy>, OrganicEngine<okShawm>, OrganicEngine<okLute>
        constexpr size_t kObject = (largest<CNC_LEGION_ALL>() + 63) & ~(size_t) 63, kBuffer = 32768;

        template <class T> legion::Engine* make (void* at) { return new (at) T(); }                  // T() clears every member first: the originals live in memory that starts as zeros
        template <class... T> legion::Engine* build (int i, void* at) { static_assert (sizeof... (T) == kModels, "one engine for each model"); using F = legion::Engine* (*) (void*); static constexpr F f[] = { &make<T>... }; return f[i] (at); }

        struct Biquad { float a = 0, b = 0, c = 0, z1 = 0, z2 = 0;                                  // a two-pole filter that keeps its state while it is retuned
            void set (float hz) { const float g = (float) std::tan (osc::kPi * std::min (0.47, (double) hz / kRate)); a = 1 / (1 + g * (g + 1.41421356f)); b = g * a; c = g * b; }
            void run (float x, float& low, float& high) { const float v3 = x - z2, v1 = a * z1 + b * v3, v2 = z2 + b * z1 + c * v3; z1 = osc::flush (2 * v1 - z1); z2 = osc::flush (2 * v2 - z2); low = v2; high = x - 1.41421356f * v1 - v2; } };
    }

    // what one note holds beside the arena
    struct LegionNote
    {
        int model = -1, want = 0, fade = 0, held = 1, starting = 1; bool hit = true, waits = false, fmSeen = false, exSeen = false; float hitVel = 0.8f, vel = 0.8f; std::uint32_t random = 1;
        long long made = 0, told = 0; int pos = 0; long long at = 0;       // native samples made; native samples the ties are known for; the host's place
        float env = 1, soft = 0, note = -1000, drift = 1, tiltZ[2] {}, fmLast = 0, side1 = 0, side2 = 0, old[2] {}, gain = -1, mixB = 0, mixS = 0, tilt = 0, grit = 0, hz = 0, shaped[2] {}, semis = 60, pushZ = 1, even = 1; int count = 0;
        float ringL[lgn::kRing] {}, ringR[lgn::kRing] {}, fm[lgn::kRing] {}, ex[lgn::kRing] {}, all[2][61] {}; int allAt[2] {}; lgn::Biquad low[2], high[2];
        legion::LPGEnvelope gateEnv; legion::LowPassGate gate[2];
    };

    class SpiritLegion : public Spirit, private LegionNote
    {
    public:
        static unsigned acceptsOf (int model) { const int f = kModel[model].flags; return acStrike | (f & mfFm ? acFM : 0) | (f & mfExcite ? acExcite : 0); }

        void prepare (double sampleRate, int) override
        {
            sr = sampleRate > 1000 ? sampleRate : 48000; rates = lgn::Rates::get (sr); if (arena == nullptr) { arena = std::make_unique<Arena>(); arena->organic.reserve (kOrganicMemory); } legion::fm::OwnPatches(); osc::tapsLast(); osc::twiddle();
            life.prepare (sr); tap.sr = sr; start ({}, nullptr, 1);
        }
        void start (const NoteInfo& ni, const LayerData*, std::uint32_t seed) override
        {
            static_cast<LegionNote&> (*this) = LegionNote(); rng.seed (seed); random = rng.s; vel = ni.velocity; hitVel = vel; waits = ! ni.ownHit; drifter.start (rng); wander.start (rng); life.start(); tap.reset(); gateEnv.Init(); for (auto& q : gate) q.Init();
            skip = ni.unisonCount > 1 && ni.unison > 0 ? 1 + (int) (rng.uni() * 14) : 0;       // copies of a unison do not start in step
        }
        void release() override { life.released = true; held = 0; }
        void choke() override { life.choke (false); }
        bool silent() const override { return life.released && life.still(); }
        unsigned accepts() const override { return acceptsOf (model < 0 ? 0 : model); }
        void bands (float out[kBands]) const override { tap.bands (out); }

        void render (SpiritBlock& b) override
        {
            using namespace lgn; want = modelIndex (b.opt[0]); hz = osc::clampf (b.pitchHz[kBlock - 1], 4.0f, 20000.0f);
            const int hitAt = b.strikeAt >= 0 && b.strikeAt < kBlock ? b.strikeAt : -1; if (hitAt >= 0) { hit = true; waits = false; hitVel = b.strikeVel; env = 1; }
            hear (b);
            const int num = rates->num, den = rates->den, taps = rates->taps, ahead = taps / 2; float l[kBlock], r[kBlock], g[kBlock];
            const long long end = at + ((long long) pos + (long long) num * (kBlock - 1)) / den + ahead + 1; while (made < end) chunk (b);
            for (int i = 0; i < kBlock; ++i)
            {
                if (taps == 0) { l[i] = ringL[at & (kRing - 1)]; r[i] = ringR[at & (kRing - 1)]; ++at; continue; }
                const float* h = rates->h.data() + pos * taps; const long long from = at - ahead + 1; const int f = (int) (from & (kRing - 1)); float x[kMaxTaps], y[kMaxTaps]; const float *pl = ringL + f, *pr = ringR + f;
                if (f + taps > kRing) { for (int k = 0; k < taps; ++k) { x[k] = ringL[(f + k) & (kRing - 1)]; y[k] = ringR[(f + k) & (kRing - 1)]; } pl = x; pr = y; }
                using spec::V4; V4 a = V4::all (0), c = a; for (int k = 0; k < taps; k += 4) { const V4 w = V4::at (h + k); a = a + V4::at (pl + k) * w; c = c + V4::at (pr + k) * w; }
                l[i] = spec::sum4 (a); r[i] = spec::sum4 (c); pos += num; at += pos / den; pos %= den;
            }
            const bool own = (kModel[model].flags & mfOwnEnd) != 0; for (auto& v : g) v = 1; life.gains (g, kBlock, own ? -1 : hitAt, b.strikeVel); if (own && hitAt >= 0) { life.shutFor = 0; life.closing = false; }
            float p = 0, m[kBlock]; for (int i = 0; i < kBlock; ++i) { b.outL[i] = l[i] * g[i]; b.outR[i] = r[i] * g[i]; m[i] = 0.5f * (b.outL[i] + b.outR[i]); p = std::max (p, std::max (std::fabs (b.outL[i]), std::fabs (b.outR[i]))); }
            life.meter (p, kBlock); tap.write (m, kBlock);
        }

        void view (SpiritView& v) const override        // a: the wave just heard, up to four cycles from an upward crossing; b: its spectrum
        {
            v = SpiritView(); v.na = v.nb = 256; v.level = life.peak; v.pos = (float) std::max (0, model); static constexpr int N = osc::Tap::N;
            const float cycle = (float) sr / std::max (20.0f, hz), len = osc::clampf (4 * cycle, 64.0f, (float) (N - 2) * 0.6f); auto x = [this] (int i) { return tap.r[(size_t) ((tap.w + i) & (N - 1))]; };
            int from = N - 2 - (int) len; for (int i = from, stop = std::max (1, from - (int) std::min (cycle * 1.1f, (float) from)); i > stop; --i) if (x (i - 1) <= 0 && x (i) > 0) { from = i; break; }
            for (int i = 0; i < 256; ++i) { const float q = (float) from + len * (float) i / 256; const int k = (int) q; v.a[(size_t) i] = x (k) + (x (k + 1) - x (k)) * (q - (float) k); }
            tap.spectrum (v.b.data(), 256);
        }
        const char* fault() const { return arena->low ? "buffer" : nullptr; }     // for the tests

    private:
        struct Arena { alignas (64) unsigned char object[lgn::kObject]; alignas (64) unsigned char buffer[lgn::kBuffer]; fgd::Arena organic; legion::Engine* engine = nullptr; bool low = false; };   // organic: the delay memory of the Forged and Gurdy models
        std::unique_ptr<Arena> arena; std::shared_ptr<const lgn::Rates> rates; double sr = 48000; osc::Rng rng; osc::Wander drifter, wander; osc::Life life; osc::Tap tap; int skip = 0;

        void load (int m)
        {
            std::memset (arena->buffer, 0, sizeof arena->buffer); legion_util::BufferAllocator a; a.Init (arena->buffer, lgn::kBuffer); arena->engine = lgn::build<CNC_LEGION_ALL> (m, arena->object);
            arena->engine->post_processing_settings.resting_twist = 0.5f; arena->engine->Init (&a); if (m >= kFirstOrganic) static_cast<OrganicBase*> (arena->engine)->memory = &arena->organic; arena->low = a.free() < 1024; arena->engine->LoadUserData (nullptr); arena->engine->Reset(); model = m; hit = true; starting = 1; fade = 0; gain = -1; note = -1;
        }

        // the ties, brought to 48 kHz: FM as how far the phase moves in each native sample, Excite by straight lines. Both arrive about half a millisecond late.
        void hear (const SpiritBlock& b)
        {
            using namespace lgn; if (b.fm) fmSeen = true; if (b.excite) exSeen = true; if (! fmSeen && ! exSeen) return;
            const long long base = at + kChunk + rates->taps / 2 + 2; if (told < base - kRing / 2 || told > base + kRing / 2) { told = base; fmLast = old[0] = old[1] = 0; }
            const double step = sr / kRate, first = (double) pos / rates->den; auto read = [] (const float* s, float before, double t) { if (s == nullptr) return 0.0f; if (t < 0) return before + (s[0] - before) * (float) (t + 1); const int k = std::min (kBlock - 1, (int) t); const float y = s[k]; return k + 1 < kBlock ? y + (s[k + 1] - y) * (float) (t - k) : y; };
            for (;; ++told)
            {
                const double t = ((double) (told - base) - first) * step - 1; if (t >= kBlock - 1) break; const int k = (int) (told & (kRing - 1));
                const float v = osc::clampf (read (b.fm, old[0], std::max (-1.0, t)), -4, 4); fm[k] = osc::clampf ((v - fmLast) * osc::kFmCycles, -0.45f, 0.45f); fmLast = v; ex[k] = osc::clampf (read (b.excite, old[1], std::max (-1.0, t)), -4, 4);
            }
            old[0] = b.fm ? b.fm[kBlock - 1] : 0; old[1] = b.excite ? b.excite[kBlock - 1] : 0;
        }

        static float logCosh (float x) { x = std::fabs (x); return x + std::log1p (std::exp (-2 * x)); }

        void chunk (const SpiritBlock& b)                                            // 12 samples at 48 kHz
        {
            using namespace lgn; using osc::clampf; if (model < 0) load (want); else if (model != want && ++fade > 12) load (want);
            const auto& md = kModel[model]; auto& e = *arena->engine; const float* d = b.dial; float x[kChunk] {}, y[kChunk] {}, off[kChunk], force[kChunk];
            if (count++ % 4 == 0) { const float dr = clampf (d[4], 0, 50); drift = osc::exp2f_ (drifter.step (rng, 0.0007f) * dr / 1200); }
            legion::EngineParameters p; const float hard = clampf (d[7], 0, 100) * 0.01f; if (hz != note) { note = hz; semis = 69 + 12 * std::log2 (hz / 440.0f); even = md.slope == 0 ? 1.0f : std::pow (10.0f, md.slope * clampf ((semis - 60) / 12, -3, 3) / 20); }
            p.note = semis + (drift == 1 ? 0.0f : 12 * std::log2 (drift)); p.harmonics = clampf (d[0], 0, 100) * 0.01f; p.timbre = clampf (d[1], 0, 100) * 0.01f; p.morph = clampf (d[2], 0, 100) * 0.01f;
            p.accent = clampf (hard * (0.6f + 0.5f * hitVel), 0, 0.999f); p.twist = e.post_processing_settings.resting_twist; p.chord_set_option = 0;
            const bool own = (md.flags & mfOwnEnd) != 0, strike = hit && (own ? ! waits : starting != 0); p.trigger = (strike ? legion::TRIGGER_RISING_EDGE : 0) | (md.flags & mfDrone ? legion::TRIGGER_UNPATCHED : own && held && ! waits ? legion::TRIGGER_HIGH : 0);      // waits: a tie gives the first hit of a model that rings out
            const bool pluck = hit && ! waits;                                                  // the gate opens on the note, or on the tie that gives the first hit
            if (hit) { pushZ = 1; if (! own) soft = 0; } hit = false; starting = 0;
            const int from = (int) (made & (kRing - 1));
            if ((fmSeen && (md.flags & mfFm)) || (md.flags & mfOnePath)) { for (int i = 0; i < kChunk; ++i) { const int k = (from + i) & (kRing - 1); off[i] = made + i < told ? fm[k] : 0; } p.frequency_offset = off; }
            const float deaf = md.flags & mfDeaf ? 0.45f + p.accent : 1.0f; if (deaf != 1) { float& to = md.dial[1][0] == 'S' ? p.timbre : p.morph; to = clampf (to + 0.5f * (p.accent - 0.55f), 0, 1); }
            if (md.dial[0][0] == 'L' && md.dial[1][0] == 'B') { static const float flat[7] = { 9, 7, 9.5f, 14.7f, 13.5f, 12.6f, 9.7f }; const float q = clampf ((p.note - 24) / 12, 0, 5.999f), w = q - (float) (int) q, h = p.harmonics; p.note += 0.01f * ((flat[(int) q] + (flat[(int) q + 1] - flat[(int) q]) * w) * clampf (1 - (h - 0.5f) * 2.6f, 0, 1) + std::max (0.0f, 0.5f - h) * 18 * clampf (q - 2, 0, 1)); p.twist = std::min (0.5f, p.harmonics); p.harmonics = std::max (0.0f, 2 * p.harmonics - 1); }      // Brass, Lip: up to 50 it opens on the played note, above that it climbs the overtones
            e.excite = nullptr; if (exSeen && (md.flags & mfExcite)) { for (int i = 0; i < kChunk; ++i) force[i] = made + i < told ? 0.25f * ex[(from + i) & (kRing - 1)] : 0; e.excite = force; }
            if (model >= 40)
            {
                const float ea = clampf (b.opt[4] / 50.0f, -1, 1), eb = clampf (b.opt[5] / 50.0f, -1, 1);
                if (model == 40) { auto& w = static_cast<WaterRodsEngine&> (e); w.extraA = ea; w.extraB = eb; } else { auto& o = static_cast<OrganicBase&> (e); o.extraA = ea; o.extraB = eb; }
            }
            legion_util::Random::Seed (random); bool enveloped = own; do { e.Render (p, x, y, kChunk, &enveloped); p.trigger &= ~legion::TRIGGER_RISING_EDGE; } while (skip-- > 0 && ! own); skip = 0; random = legion_util::Random::state();

            if (const int gated = (int) (b.opt[1] + 0.5f); gated > 0)      // the low-pass gate, the same numbers as the model it comes from: blocks of 12 at 48 kHz
            {
                const float len = clampf (0.5f + b.opt[2] * 0.01f, 0, 1), colour = clampf (0.5f + b.opt[3] * 0.01f, 0, 1);
                const float fast = 0.05f * std::exp2 (-8 * len), tail = 0.005f * std::exp2 (colour - 6 * len) - fast;
                if (gated == 1) { if (pluck) gateEnv.Trigger(); gateEnv.ProcessPing (std::min (1.0f, hz * 24.0f / (float) kRate), 1.0f, fast, tail, colour); }
                else gateEnv.ProcessLP (held && ! waits ? 1.0f : 0.0f, fast, tail, colour);
                gate[0].Process (gateEnv.gain(), gateEnv.frequency(), gateEnv.hf_bleed(), x, kChunk); gate[1].Process (gateEnv.gain(), gateEnv.frequency(), gateEnv.hf_bleed(), y, kChunk);
            }

            // main and auxiliary, side, tilt, grit, the two cuts, decay
            const float toB = clampf (d[3], 0, 100) * 0.01f, toS = clampf (d[9], 0, 100) * 0.01f, toT = clampf (d[5], -18, 18), toG = clampf (d[8], 0, 100) * 0.01f; if (gain < 0) { mixB = toB; mixS = toS; tilt = toT; grit = toG; gain = 0; }
            const float decay = clampf (d[6], 0.01f, 20), fall = decay >= 19.99f ? 1.0f : (float) std::exp (-6.9078 / (decay * kRate)); const float softTo = 1, softK = hard >= 0.5f || own ? 1.0f : (float) (1 / (1 + (0.5f - hard) * 2 * 0.03 * kRate));
            const float push = own ? 1.0f : 1.0f + std::max (0.0f, hard - 0.5f) * 1.6f; const float kk = 1.0f / kChunk, b0 = mixB, s0 = mixS, g0 = grit, t0 = tilt; mixB += (toB - mixB) * 0.2f; mixS += (toS - mixS) * 0.2f; grit += (toG - grit) * 0.2f; tilt += (toT - tilt) * 0.2f;
            if (mixS < 1e-5f) mixS = 0; if (grit < 1e-4f) grit = 0; if (std::fabs (tilt) < 1e-3f) tilt = 0;
            const float lowHz = clampf (d[10], 10, 5000), highHz = clampf (d[11], 100, 20000), keep = clampf ((highHz - 15000) / 5000, 0, 1); for (auto& f : low) f.set (lowHz); if (keep < 1) for (auto& f : high) f.set (highHz);
            const float bright = std::pow (10.0f, tilt / 40), dark = 1 / bright; const bool wide = s0 > 0 || mixS > 0;
            const float fadeTo = model != want ? std::max (0.0f, 1 - (float) (fade + 1) / 12) : 1.0f, fade0 = model != want ? std::max (0.0f, 1 - (float) fade / 12) : 1.0f; float peak = 0;
            for (int i = 0; i < kChunk; ++i)
            {
                const float t = (float) (i + 1) * kk, mb = b0 + (mixB - b0) * t, ms = s0 + (mixS - s0) * t; float a = clampf (x[i], -16, 16) * md.gain * even, u = clampf (y[i], -16, 16) * md.auxGain * even; if (! (a == a)) a = 0; if (! (u == u)) u = 0; if (md.flags & mfOneOut) u = 0.25f * osc::sin1 (1.7f * a); a *= deaf; u *= deaf;
                float mid = a + (u - a) * mb, side = 0;
                if (wide)       // half the difference of the two outputs and a phase-turned copy, above 150 Hz; left plus right is always the plain sound
                {
                    float q = mid; for (int k = 0; k < 2; ++k) { const int len = k == 0 ? 37 : 61; float& z = all[k][allAt[k]]; const float o = z - 0.6f * q; z = osc::flush (q + 0.6f * o); allAt[k] = allAt[k] + 1 < len ? allAt[k] + 1 : 0; q = o; }
                    side = ms * (0.5f * (a - u) + 0.45f * q); side1 = osc::flush (side1 + (side - side1) * 0.0194f); side -= side1;
                }
                env *= fall; soft += (softTo - soft) * softK; const float level = env * soft * (1 + (push - 1) * env2()) * (fade0 + (fadeTo - fade0) * t); float ch[2] = { mid + side, mid - side };
                for (int c = 0; c < (wide ? 2 : 1); ++c)
                {
                    float s = ch[c]; if (tilt != 0 || t0 != 0) { tiltZ[c] = osc::flush (tiltZ[c] + (s - tiltZ[c]) * 0.1f); s = tiltZ[c] * dark + (s - tiltZ[c]) * bright; }
                    if (grit > 0 || g0 > 0) { const float gr = g0 + (grit - g0) * t, dv = 1 + 23 * gr * gr, in = s * 3 * dv, was = shaped[c]; shaped[c] = in; const float df = in - was, o = std::fabs (df) > 0.02f ? (logCosh (in) - logCosh (was)) / df : std::tanh (0.5f * (in + was)); s += (o * (0.33f / (1 + 0.25f * (dv - 1) / 6)) - s) * std::min (1.0f, gr * 8); } else shaped[c] = s * 3;
                    float lo, hi; low[c].run (s, lo, hi); s = hi; if (keep < 1) { high[c].run (s, lo, hi); s = lo + (s - lo) * keep; } s *= level;
                    if (s > 0.5f || s < -0.5f) { const float w = s > 0 ? 0.5f : -0.5f; s = w + 0.35f * std::tanh ((s - w) / 0.35f); }
                    ch[c] = s;
                }
                if (! wide) { ch[1] = ch[0]; tiltZ[1] = tiltZ[0]; shaped[1] = shaped[0]; low[1] = low[0]; high[1] = high[0]; }
                const int k = (from + i) & (kRing - 1); ringL[k] = ch[0]; ringR[k] = ch[1]; peak = std::max (peak, std::fabs (ch[0]));
            }
            if (env < 1e-6f) env = 0; made += kChunk;
        }
        float env2() { return pushZ *= 0.99977f; }                                   // the push at the start: gone after about 90 ms
    };
}
