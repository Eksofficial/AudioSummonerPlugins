#pragma once

// Hailstone's engine. Plain C++, no JUCE.
//
//   input -> (hit detector, 5 ms ahead) -> gate (On Hits) -> + Repeat -> one long tape
//   tape  -> 16 echo readers, each at its own delay, pitch, filter, surface and place -> bus
//   tape  -> up to 48 shards (Shatter): short, higher, quieter readings of the hit, thrown out where an echo lands -> bus
//   bus   -> stereo / binaural / 5.1 / 7.1 -> duck, mix with the dry -> look-ahead limiter
//
// An echo without pitch is a plain read at a whole number of samples: exact and cheap. A pitched echo is a tape read at another speed that
// starts again exactly at every hit (so an attack is never smeared, doubled or late) and, on longer sounds, jumps back or ahead to a place
// where the wave matches (searched on an 8 times decimated copy, then to the sample), so a held tone stays a clean tone at the right pitch.
// Latency: the limiter's 1.5 ms. The echo times count from the dry sound.

#include "SkSpatial.h"
#include "SkCapture.h"
#include "HailstonePattern.h"
#include <atomic>
#include <memory>

namespace hail
{
    using sk::clampd; using sk::dbToLin; using sk::OutMode; using sk::MaxOut; using sk::pi;

    // a state-variable filter (trapezoidal), stable while it moves
    struct Svf
    {
        double g = 0.5, k = 1.4, a1 = 0, a2 = 0, a3 = 0, s1 = 0, s2 = 0;
        void set (double sr, double hz, double q) { g = std::tan (pi * clampd (hz, 20.0, sr * 0.46) / sr); k = 1.0 / q; a1 = 1.0 / (1.0 + g * (g + k)); a2 = g * a1; a3 = g * a2; }
        void reset() { s1 = s2 = 0; }
        inline void run (double x, double& lp, double& bp) { const double v3 = x - s2; bp = a1 * s1 + a2 * v3; lp = s2 + a2 * s1 + a3 * v3; s1 = 2.0 * bp - s1; s2 = 2.0 * lp - s2; }
        inline double process (double x, int type) { double lp, bp; run (x, lp, bp); return type == 0 ? lp : type == 1 ? bp * k : x - k * bp - lp; }
    };

    // What a surface answers with: up to four partials. Frequencies for a middling stone; q, level; how much of the plain sound is left; where its top goes; what brings a noisy hit back to its level, dB.
    struct Surface { int n; double hz[4], q[4], lvl[4]; double plain, top, makeup; };
    inline constexpr Surface kSurfaces[6] = {
        { 0, {}, {}, {}, 1.0, 20000.0, 0.0 },
        { 3, { 620, 1480, 3300, 0 }, { 5, 6, 5, 1 }, { 1.0, 0.9, 0.7, 0 }, 0.30, 9000.0, 5.5 },          // stone: short, knocking
        { 4, { 1130, 2710, 4640, 7450 }, { 160, 210, 250, 260 }, { 1.0, 0.9, 0.8, 0.5 }, 0.22, 20000.0, 5.0 },   // metal: rings on
        { 3, { 290, 760, 1540, 0 }, { 11, 13, 9, 1 }, { 1.0, 0.8, 0.45, 0 }, 0.16, 4200.0, 11.0 },        // wood: hollow
        { 4, { 2350, 3900, 5870, 8800 }, { 90, 110, 120, 90 }, { 0.9, 1.0, 0.8, 0.6 }, 0.26, 20000.0, 2.5 },     // ice: high, glassy
        { 2, { 120, 270, 0, 0 }, { 2.2, 1.8, 1, 1 }, { 1.0, 0.6, 0, 0 }, 0.35, 620.0, 15.0 } };           // mud: a dull thump

    class Dsp
    {
    public:
        static constexpr int kShardsMax = 56, kPending = 192, kEvents = 512, kPatterns = 192;
        static constexpr double kSoundSeconds = 6.0, kCastSeconds = 8.0;
        enum Command { cmdPlay = 0, cmdArm, cmdCastArm, cmdStop };
        enum CastState { castIdle = 0, castArmed, castRecording, castReady };

        struct ShardView { int echo = -1; float age = 0, az = 0, dist = 0, level = 0; };
        struct HitView { float age = -1; uint32_t variation = 0; float level = 0; };
        struct View
        {
            int hits = 0, captures = 0, memVersion = 0, castState = 0, shards = 0; bool armed = false, recording = false, playing = false;
            uint32_t seed = 1, variation = 0; float bpm = 120, wet = 0, gr = 0, duck = 0, progress = 0;
            HitView hit[6]; ShardView shard[32];
            float land[kEchoes] {};    // 1 when an echo lands, falling
        };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            ahead = (int) std::lround (kMinDelay * sr);
            xf = (int) std::lround (0.001 * sr);
            tape.init ((int) ((kMaxSeconds * 1.02 + 1.6) * sr) + 4096);
            soft.init ((int) ((kMaxSeconds * 1.02 + 1.6) * sr) + 4096);
            coarse.assign ((size_t) (tape.size / 8), 0.0f);
            pre.init (ahead + 64);
            fir.assign (kFir, 0.0);
            {   // the soft tape's low-pass (a fifth of the sample rate): what a reader at more than 1.4 times the speed reads, so its highs do not fold
                double sum = 0; const int m = kFir / 2;
                for (int i = 0; i < kFir; ++i) { const double x = i - m, w = 0.42 + 0.5 * std::cos (pi * x / (m + 1)) + 0.08 * std::cos (2 * pi * x / (m + 1)); fir[(size_t) i] = w * (i == m ? 0.4 : std::sin (0.4 * pi * x) / (pi * x)); sum += fir[(size_t) i]; }
                for (auto& f : fir) f /= sum;
            }
            spatial.prepare (sr);
            for (auto& v : voice) v.bin.prepare (sr);
            limiter.prepare (sr);
            slotCap = (int) (kSoundSeconds * sr);
            memAudio_.assign ((size_t) slotCap, 0.0f); memMeta_.assign (3, 0.0f);
            capture.prepare (sr, kSoundSeconds); capture.setTidy (true);
            cast = std::make_shared<CastTake>(); cast->cap = (int) (kCastSeconds * sr); cast->l.assign ((size_t) cast->cap, 0.0f); cast->r.assign ((size_t) cast->cap, 0.0f); cast->rate = sr;
            fastRel = std::exp (-1.0 / (0.012 * sr)); slowUp = 1.0 - std::exp (-1.0 / (0.010 * sr)); slowDn = 1.0 - std::exp (-1.0 / (0.13 * sr));
            havePar = false;
            reset();
        }

        void reset()
        {
            tape.clear(); soft.clear(); pre.clear(); std::fill (coarse.begin(), coarse.end(), 0.0f); coarseSum = 0;
            w = 0; evHead = 0; repHead = repTail = 0; lastLoud = -1; fast = slow = 0; hold = 0; gate = 0; fbLp = fbHp = 0; variation = 0; openFrom = openTo = -1; baseStamp = 0; softDue = 0; lastHit = -1000000; tapeEnv = 0;
            for (auto& s : patStamp) s = 0;
            for (auto& s : patVar) s = 0xffffffffu;
            stamp = 1;
            for (auto& v : voice) { v.reset(); }
            for (auto& s : shard) s.on = false;
            nPending = 0; spatial.reset(); limiter.reset(); duckEnv = 0; wetEnv = 0; playPos = -1; hits = 0; live = 0; idle = 0;
            shardRoll = Roll (seed + 5u);
            for (auto& s : shardLog) s = {};
            shardLogN = 0; first = true;
        }

        void regenerate (unsigned int s) { seed = s; ++stamp; shardRoll = Roll (seed + 5u); }
        int getLatencySamples() const { return limiter.latency(); }
        void setTransport (double b, double, bool) { b = b > 1.0 ? b : 120.0; if (std::abs (b - bpm) > 1.0e-6) { bpm = b; ++stamp; } }
        void setOutput (OutMode m, double lfe) { if (m != spatial.mode()) { spatial.setMode (m); for (auto& v : voice) { v.bin.reset(); v.panSet = false; } } spatial.setLfe (lfe); }

        void setParams (const float* p)
        {
            if (havePar && std::equal (p, p + kNumParams, par)) return;
            std::copy (p, p + kNumParams, par); havePar = true; ++stamp;
            duckAmt = p[pDuck]; const double m = p[pMix] * 0.01;
            dryG = std::min (1.0, 2.0 * (1.0 - m)); wetG = std::min (1.0, 2.0 * m) * dbToLin (p[pEcho]); outG = dbToLin (p[pOutput]);
            limiter.setCeiling (dbToLin (p[pCeiling]));
            onHits = p[pTrigger] > 0.5f; gateLen = (int) (p[pHitLen] * 0.001 * sr);
            ratio = 3.2 - 1.9 * std::pow (p[pSens] * 0.01, 0.8); floorLvl = 0.02 * std::pow (0.02, p[pSens] * 0.01);
            repeat = p[pRepeat] * 0.01; shatter = p[pShatter] * 0.01;
        }

        // ---- the sound for PLAY and the export (the kit's memory), and ARM
        int memSlots() const { return 1; }
        int memSlotCap() const { return slotCap; }
        std::vector<float>& memAudio() { return memAudio_; }
        std::vector<float>& memMeta() { return memMeta_; }
        const std::vector<float>& memAudio() const { return memAudio_; }
        const std::vector<float>& memMeta() const { return memMeta_; }
        void memorySwapped() { playPos = -1; ++memVersion; }
        void setCaptureAllowed (bool b) { captureAllowed = b; }
        void command (int c)
        {
            if (c == cmdPlay) { playPos = memMeta_.size() >= 3 && memMeta_[2] > 0.0f ? 0 : -1; }
            else if (c == cmdStop) playPos = -1;
            else if (c == cmdArm) capture.toggle();
            else if (c == cmdCastArm && cast)
            {
                const int s = cast->state.load();
                if (s == castArmed || s == castRecording) cast->state.store (castIdle);
                else { cast->n = 0; cast->quiet = 0; cast->state.store (castArmed); }
            }
        }
        // message thread: the recorded rhythm, once castState is castReady (the audio thread no longer writes it then)
        bool copyCast (std::vector<float>& l, std::vector<float>& r, double& rate) const
        {
            if (! cast || cast->state.load (std::memory_order_acquire) != castReady) return false;
            l.assign (cast->l.begin(), cast->l.begin() + cast->n); r.assign (cast->r.begin(), cast->r.begin() + cast->n); rate = cast->rate; return true;
        }
        void clearCast() const { if (cast) { int s = castReady; cast->state.compare_exchange_strong (s, castIdle); } }

        //======================================================================
        void process (double inL, double inR, double* out)
        {
            // ---- the sound held for PLAY joins the input
            if (cast && cast->state.load (std::memory_order_relaxed) != castIdle) recordCast (inL, inR);
            if (capture.process (0.5 * (inL + inR), captureAllowed, memAudio_.data(), memMeta_.data(), slotCap)) ++memVersion;   // every sample, armed or not: it learns the noise of the track
            if (playPos >= 0)
            {
                const double s = playPos < slotCap ? memAudio_[(size_t) playPos] : 0.0; inL += s; inR += s;
                if (++playPos >= (int) memMeta_[0]) playPos = -1;
            }

            if ((w & 31) == 0) control();

            // ---- the hit detector hears the sound 5 ms before the tape does
            const double x = 0.5 * (inL + inR), ax = std::abs (x);
            pre.push (x);
            fast = std::max (ax, fast * fastRel);
            slow += (fast - slow) * (fast > slow ? slowUp : slowDn);
            if (hold > 0) --hold;
            if (hold == 0 && fast > floorLvl && fast > slow * ratio) newHit();
            // the gate of On Hits: open from the hit for Hit Length (in tape time)
            double tg = 1.0;
            if (onHits) tg = w >= openFrom && w < openTo ? 1.0 : 0.0;
            gate += (tg - gate) * (tg > gate ? 0.2 : gateRel);
            // ---- the tape
            const double xd = pre.readInt (ahead) * gate;
            double fb = 0.0;
            if (repeatNow > 1.0e-4)
            {
                const double r = tape.readInt (periodSmp - 1) * repeatNow;
                fbLp += (r - fbLp) * fbC; fbHp += (fbLp - fbHp) * fbH; fb = fbLp - fbHp;
            }
            const double tw = xd + fb;
            tape.push (tw);
            if (std::abs (tw) > 1.0e-6) lastLoud = w;
            coarseSum += tw; if ((w & 7) == 7) { coarse[(size_t) ((w >> 3) & (int64_t) (coarse.size() - 1))] = (float) (coarseSum * 0.125); coarseSum = 0; }
            // the soft tape lags the tape by half its filter; its readers know
            if (needSoft) { double s = tape.readInt (kFir / 2) * fir[kFir / 2]; for (int i = 0; i < kFir / 2; ++i) s += (tape.readInt (i) + tape.readInt (kFir - 1 - i)) * fir[(size_t) i]; soft.push (s); }
            else soft.push (tape.readInt (kFir / 2));
            // Repeat: a hit on the tape comes round again
            if (repHead != repTail && repEvent[repTail & 63].pos <= w)
            {
                const auto r = repEvent[repTail & 63]; ++repTail;
                if (repeatNow > 1.0e-4) { pushEvent (r); auto n = r; n.pos += periodSmp; n.level *= (float) repeatNow; if (n.level > 0.012f && repHead - repTail < 63) repEvent[repHead++ & 63] = n; }
            }
            // a held sound has no hits: Shatter breaks a piece off it every so often
            tapeEnv = std::max (std::abs (tw), tapeEnv * 0.9995);
            if (shatter > 0.0 && ! onHits && w >= softDue)
            {
                softDue = w + (int64_t) (sr * (0.09 + 0.10 * shardRoll.uni()));
                if (tapeEnv > 0.002 && w - lastHit > (int64_t) (0.3 * sr)) pushEvent ({ w, variation, (float) std::min (1.0, tapeEnv), true });
            }

            // ---- the echoes
            sk::Bus bus; spatial.begin (bus);
            bool any = false;
            for (int i = 0; i < kEchoes; ++i) any |= runVoice (i, bus);
            while (nPending > 0 && pending[0].due <= w) { startShard (pending[0]); popPending(); }
            if (live > 0) for (auto& s : shard) if (s.on) { runShard (s, bus); any = true; }
            if (any) idle = 0; else if (idle < 1 << 20) ++idle;

            // ---- out
            double o[MaxOut] = {};
            if (idle < 16384) spatial.render (bus, o);
            const double da = std::max (std::abs (inL), std::abs (inR));
            duckEnv += (da - duckEnv) * (da > duckEnv ? duckUp : duckDn);
            const double wg = wetNow * duckNow;
            double wpk = 0.0;
            for (int c = 0; c < MaxOut; ++c) { o[c] *= wg; wpk = std::max (wpk, std::abs (o[c])); }
            wetEnv = std::max (wpk, wetEnv * 0.9997);
            o[0] += inL * dryNow; o[1] += inR * dryNow;
            for (int c = 0; c < MaxOut; ++c) o[c] *= outNow;
            limiter.process (o, MaxOut);
            for (int c = 0; c < MaxOut; ++c) out[c] = o[c];
            ++w;
        }

        void fillView (View& v) const
        {
            v.hits = hits; v.captures = capture.captures; v.memVersion = memVersion; v.castState = cast ? cast->state.load() : 0; v.armed = capture.armed; v.recording = capture.recording; v.playing = playPos >= 0;
            v.progress = cast && v.castState == castRecording ? (float) cast->n / (float) std::max (1, cast->cap) : capture.progress();
            v.seed = seed; v.variation = variation; v.bpm = (float) bpm; v.wet = (float) wetEnv; v.gr = (float) (-20.0 * std::log10 (std::max (1.0e-4, limiter.gainReduction()))); v.duck = (float) (-20.0 * std::log10 (std::max (1.0e-3, duckNow))); v.shards = live;
            for (auto& h : v.hit) h.age = -1.0f;
            int n = 0;
            for (int64_t k = evHead - 1; k >= 0 && k > evHead - kEvents && n < 6; --k)
            {
                const auto& e = event[k & (kEvents - 1)]; if (e.soft) continue;
                const double age = (double) (w - e.pos - ahead) / sr; if (age > kMaxSeconds + 1.0) break;
                v.hit[n].age = (float) std::max (0.0, age); v.hit[n].variation = e.variation; v.hit[n].level = e.level; ++n;
            }
            for (int i = 0; i < kEchoes; ++i) v.land[i] = voice[i].landed > 0 ? (float) std::exp (-(double) (w - voice[i].landed) / (0.16 * sr)) * voice[i].landLevel : 0.0f;
            for (int i = 0; i < 32; ++i)
            {
                const auto& s = shardLog[(size_t) ((shardLogN - 1 - i) & 63)];
                v.shard[i] = {}; if (s.at <= 0) continue;
                const double age = (double) (w - s.at) / sr; if (age > 0.6) continue;
                v.shard[i] = { s.echo, (float) age, (float) s.az, (float) s.dist, (float) s.level };
            }
        }

        // for the tests and the export
        const Pattern& patternOf (uint32_t var) { return pattern (var); }
        int liveShards() const { return live; }
        double shardEnergyShare() const { return shatter * shatter * 0.9; }
        bool quiet() const { return idle > (int) (0.05 * sr) && nPending == 0 && w - lastLoud > (int64_t) ((kMaxSeconds * 1.02 + 0.7) * sr) && playPos < 0; }
        // everything the tape still holds has been read by the last echo
        bool finished() const
        {
            if (playPos >= 0 || nPending > 0 || live > 0) return false;
            double last = 0.0; for (auto& v : voice) last = std::max (last, (double) v.dTape + 0.12 * sr);
            return w - lastLoud > (int64_t) last && idle > (int) (0.02 * sr);
        }

    private:
        static constexpr int kFir = 47;
        struct Event { int64_t pos = 0; uint32_t variation = 0; float level = 0; bool soft = false; };
        struct CastTake { std::vector<float> l, r; int cap = 0, n = 0, quiet = 0; double rate = 48000, peak = 0; std::atomic<int> state { castIdle }; };

        struct Voice
        {
            // where it reads: absolute tape positions
            double a = 0, b = 0, rate = 1, rateB = 1; int fade = 0, fadeLen = 1; bool linear = true;
            int dTape = 0;                      // the echo's delay on the tape (its time less the 5 ms the tape is late)
            int64_t next = 0, lastEv = -1, landed = 0, dueOf = -1, duePos = 0; int dueD = 0; uint32_t dueStamp = 0; bool muted = false; uint32_t var = 0;
            double gain = 0, tGain = 0, cut = 18000, res = 0.2; int type = 0; bool open = true; double fComp = 1;
            double landLevel = 0;
            Svf f; Svf part[4]; double partG[4] = {}; int nPart = 0; double plain = 1, tPlain = 1, partMix = 0, tPartMix = 0;
            double b1 = 0, b2 = 0, bright = 1;
            sk::Pan pan, tPan; bool panSet = false; double az = 0, el = 0, dist = 1;
            sk::BinObj bin; int tail = 0; uint32_t stamp = 0; bool on = false;
            double mute = 1, dip = 1; bool dipping = false; int surf = 0;
            void reset() { a = b = 0; fade = 0; next = 0; lastEv = -1; landed = 0; dueOf = -1; dueStamp = 0; muted = false; gain = 0; f.reset(); for (auto& p : part) p.reset(); b1 = b2 = 0; panSet = false; tail = 0; stamp = 0; on = false; mute = 1; dip = 1; dipping = false; surf = 0; dTape = 0; var = 0; bin.reset(); }
        };
        struct Shard { bool on = false, dying = false; double r = 0, rate = 1, env = 0, dec = 0.999, att = 0, attC = 1, g = 0, plain = 1; Svf f, ring; int type = 2; double ringG = 0; sk::Pan pan; double lv = 0; int left = 0; };
        struct Pend { int64_t due = 0, pos = 0; int echo = 0; double rate = 1, g = 0, tau = 0.05, az = 0, el = 0, dist = 1, hz = 500; bool soft = false; float roll = 0; };
        struct Log { int64_t at = 0; int echo = 0; double az = 0, dist = 0, level = 0; };

        //------------------------------------------------------------------ hits
        void newHit()
        {
            // the hit began a little before it was noticed: the first sample of the last 3 ms above a tenth of it
            int back = 0; const int look = std::min (ahead - 2 * xf, (int) (0.003 * sr));
            for (int k = look; k > 0; --k) if (std::abs (pre.readInt (k)) > fast * 0.1) { back = k; break; }
            hold = (int) (0.045 * sr); ++hits;
            if (hits > 1 && par[pFreeze] < 0.5f) ++variation;
            Event e { w + ahead - back, variation, (float) std::min (1.0, fast), false };
            pushEvent (e);
            if (repeatNow > 1.0e-4 && repHead - repTail < 63) { auto r = e; r.pos += periodSmp; r.level *= (float) repeatNow; repEvent[repHead++ & 63] = r; }
            if (w >= openTo) openFrom = e.pos - xf;
            openTo = e.pos + gateLen; slow = std::max (slow, fast * 0.6);
        }
        void pushEvent (const Event& e)
        {
            // kept in the order of the tape (a repeat may fall just before a new hit)
            int64_t k = evHead++;
            while (k > 0 && k > evHead - 8 && event[(k - 1) & (kEvents - 1)].pos > e.pos && ! seen (k - 1)) { event[k & (kEvents - 1)] = event[(k - 1) & (kEvents - 1)]; --k; }
            event[k & (kEvents - 1)] = e; if (! e.soft) lastHit = std::max (lastHit, e.pos);
            for (auto& v : voice) if (evHead - v.next > kEvents - 2) v.next = evHead - kEvents + 2;
        }
        bool seen (int64_t k) const { for (auto& v : voice) if (v.next > k) return true; return false; }

        const Pattern& pattern (uint32_t var)
        {
            if (par[pHuman] <= 0.0f) var = 0;
            const size_t k = var % kPatterns;
            if (patVar[k] != var || patStamp[k] != stamp) { makePattern (par, bpm, seed, var, pats[k], flight); patVar[k] = var; patStamp[k] = stamp; }
            return pats[k];
        }

        //------------------------------------------------------------------ every 32 samples
        void control()
        {
            if (! havePar) return;
            const double c = first ? 1.0 : 1.0 - std::exp (-32.0 / (0.012 * sr));
            dryNow += (dryG - dryNow) * c; wetNow += (wetG - wetNow) * c; outNow += (outG - outNow) * c;
            duckUp = 1.0 - std::exp (-1.0 / (0.004 * sr)); duckDn = 1.0 - std::exp (-1.0 / (0.16 * sr));
            const double over = clampd ((20.0 * std::log10 (duckEnv + 1.0e-6) + 42.0) / 26.0, 0.0, 1.0), dt = dbToLin (-duckAmt * over);
            duckNow += (dt - duckNow) * (first ? 1.0 : 1.0 - std::exp (-32.0 / (0.006 * sr)));
            dipStep = 1.0 / (0.003 * sr);
            gateRel = 1.0 - std::exp (-1.0 / (0.006 * sr));
            if (baseStamp != stamp)   // the Repeat's time is the pattern's as set, not one variation's
            {
                baseStamp = stamp; std::copy (par, par + kNumParams, flat); flat[pHuman] = 0.0f;
                Pattern pn; makePattern (flat, bpm, seed, 0, pn, flight); basePeriod = pn.period;
            }
            const int per = std::max (ahead + 2 * xf, (int) std::lround (basePeriod * sr));
            if (per != periodSmp)   // the Repeat moves to its new time: its hits follow the tape
            {
                if (repeatNow > 0.001 && ! first) { repeatNow = std::max (0.0, repeatNow - 0.08); if (repeatNow < 0.002) periodSmp = per; }
                else periodSmp = per;
                if (periodSmp == per) repTail = repHead;
            }
            else repeatNow += (repeat - repeatNow) * c;
            fbC = 1.0 - std::exp (-2.0 * pi * 11000.0 / sr); fbH = 1.0 - std::exp (-2.0 * pi * 25.0 / sr);
            needSoft = shatter > 0.0;
            for (int i = 0; i < kEchoes; ++i) controlVoice (i, needSoft);
            first = false;
        }

        double surfaceGain (int sf, double amt) const { return dbToLin (amt * (kSurfaces[sf].makeup + 7.0 * (par[pSize] * 0.01 - 0.35))); }
        // An echo's delay on the tape. A reader that runs fast needs a head start, so an echo pitched up comes no earlier than 5 ms + 12 ms x (speed - 1).
        int delayOf (const Echo& e) const
        {
            const double r = std::abs (e.semis) < 0.004 ? 1.0 : std::pow (2.0, e.semis / 12.0);
            return std::max (r > 1.0 ? (int) ((r - 1.0) * 0.012 * sr) + kFir / 2 + 8 : 0, (int) std::lround (e.t * sr) - ahead);
        }
        // jump: be there at once; filterNow: the filter too (at a hit), the rest glides
        void aim (Voice& v, const Echo& e, int i, bool jump, bool filterNow)
        {
            v.dipping = false; v.surf = (int) (par[pSurface] + 0.5f);
            v.on = e.on; v.tGain = e.on ? e.gain * sk::distanceGain (e.dist - 1.0, 4.0, 0.9) * (1.0 - 0.55 * shatter) : 0.0;
            v.rate = std::abs (e.semis) < 0.004 ? 1.0 : std::pow (2.0, e.semis / 12.0);
            v.dTape = delayOf (e);
            // the filter: open when it is a low-pass at the top
            const bool open = e.type == 0 && e.cut >= 17900.0;
            const double c = jump || filterNow || v.open ? 1.0 : 0.25;
            if (! open) { v.cut *= std::pow (e.cut / v.cut, c); v.res += (e.res - v.res) * c; const double Q = 0.6 * std::pow (24.0, v.res); v.f.set (sr, v.cut, Q); v.fComp = e.type == 1 ? std::min (2.8, std::pow (std::max (0.6, Q) / 0.6, 0.55)) : Q > 0.9 ? std::pow (0.9 / Q, 0.35) : 1.0; if (v.type != e.type || v.open) v.f.reset(); v.type = e.type; }
            v.open = open;
            v.landLevel = e.on ? std::min (1.0, e.gain) : 0.0;
            // the surface
            const int sf = std::max (0, std::min (5, (int) (par[pSurface] + 0.5f))); const auto& s = kSurfaces[sf]; const double amt = sf == 0 ? 0.0 : par[pSurfAmt] * 0.01;
            v.nPart = s.n; v.tPartMix = amt; v.tPlain = 1.0 - amt * (1.0 - s.plain);
            const double tune = std::pow (2.0, (0.35 - par[pSize] * 0.01) * 2.4 + e.semis / 24.0) * (1.0 + 0.05 * std::sin (i * 2.399 + (double) (seed % 97u)));
            for (int k = 0; k < s.n; ++k) { v.part[k].set (sr, clampd (s.hz[k] * tune, 40.0, sr * 0.42), s.q[k]); v.partG[k] = s.lvl[k] * std::pow (s.q[k], 0.45); }
            if (sf > 0) v.tGain *= surfaceGain (sf, amt);
            if (jump) v.gain = v.tGain;
            v.bright = 1.0 - std::exp (-2.0 * pi * std::min (std::min (e.bright, sr * 0.45), amt > 0.0 ? 20000.0 * std::pow (s.top / 20000.0, amt) : 20000.0) / sr);
            if (e.bright >= 17000.0 && (amt == 0.0 || s.top >= 19000.0)) v.bright = 1.0;
            // the place
            v.az = e.az; v.el = e.el; v.dist = e.dist;
            if (spatial.binaural()) v.bin.set (sk::wrapPi (e.az), e.el, e.dist);
            else { spatial.placePan (v.tPan, sk::wrapPi (e.az), e.el, clampd (std::sin (e.az), -1.0, 1.0)); if (jump || ! v.panSet) { v.pan = v.tPan; v.panSet = true; } }
        }

        void controlVoice (int i, bool& soft_)
        {
            auto& v = voice[i];
            if (v.stamp != stamp && (v.fade == 0 || v.stamp == 0 || idle > 256))   // (a jump under way is finished first)
            {
                const auto& e = pattern (v.var).e[i];
                const int sf = (int) (par[pSurface] + 0.5f);
                const bool open = e.type == 0 && e.cut >= 17900.0, other = (open != v.open || (! open && e.type != v.type) || (sf != v.surf && (sf > 0 || v.partMix > 1.0e-3)));
                if (other && v.stamp != 0 && idle <= 256 && v.dip > 0.0) { v.dipping = true; return; }   // another kind of filter or surface: out for 3 ms, change, in again
                v.dipping = false; v.surf = sf;
                const int was = v.dTape; const double wr = v.rate; const bool fresh = v.stamp == 0 || idle > 256;   // nothing sounds: simply be there
                aim (v, e, i, fresh, false);
                if (fresh) { v.a = (double) (w - v.dTape); v.fade = 0; v.mute = 1; v.muted = false; }
                else if (v.dTape != was || (wr != v.rate && v.rate == 1.0)) { v.b = v.a; v.rateB = wr; v.a = (double) (w - v.dTape); v.fade = v.fadeLen = (int) (0.012 * sr); v.linear = true; }
                if (fresh || v.open || std::abs (std::log (v.cut / e.cut)) + std::abs (v.res - e.res) < 0.004) v.stamp = stamp;   // else the filter is still gliding: again next time
            }
            if (v.on && v.rate > 1.4) soft_ = true;
        }

        //------------------------------------------------------------------ the readers
        inline double readAt (double pos, double rate) const
        {
            // pos: absolute tape position (sample w is the newest)
            const bool s = rate > 1.4;
            const auto& r = s ? soft : tape;
            const double p = s ? pos + kFir / 2 : pos;
            const int64_t k = (int64_t) std::floor (p);
            if (k + 2 > w || k < 1 || k < w - tape.size + 8) { if (k > w || k < 0 || k < w - tape.size + 8) return 0.0; return r.buf[(size_t) (k & r.mask)]; }
            const double f = p - (double) k;
            const double y1 = r.buf[(size_t) (k & r.mask)];
            if (f == 0.0) return y1;
            const double y0 = r.buf[(size_t) ((k - 1) & r.mask)], y2 = r.buf[(size_t) ((k + 1) & r.mask)], y3 = r.buf[(size_t) ((k + 2) & r.mask)];
            const double c1 = 0.5 * (y2 - y0), c2 = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3, c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2);
            return ((c3 * f + c2) * f + c1) * f + y1;
        }

        // Where the wave looks most like it does at the reader now, between 'lo' and 'hi' samples behind the head.
        double match (double from, double lo, double hi, double& quality) const
        {
            const int64_t c0 = (int64_t) (from / 8.0), cw = (w >> 3) - 1; const int64_t m = (int64_t) coarse.size() - 1;
            const int len = std::max (24, (int) (0.014 * sr / 8.0));
            auto cz = [&] (int64_t k) { return k < 0 ? 0.0 : (double) coarse[(size_t) (k & m)]; };
            double best = -2.0; int64_t bk = -1; double ea = 1.0e-12;
            for (int j = 0; j < len; ++j) { const double a = cz (c0 - j); ea += a * a; }
            const int64_t kLo = std::max<int64_t> ((int64_t) (((double) w - hi) / 8.0), len + 2), kHi = std::min (cw, (int64_t) (((double) w - lo) / 8.0));
            for (int64_t k = kHi; k >= kLo; --k)
            {
                double s = 0, eb = 1.0e-12;
                for (int j = 0; j < len; ++j) { const double a = cz (c0 - j), b = cz (k - j); s += a * b; eb += b * b; }
                const double q = s / std::sqrt (ea * eb) - 0.0004 * (double) (kHi - k);
                if (q > best) { best = q; bk = k; }
            }
            if (bk < 0) { quality = 0; return (double) w - lo; }
            // to the sample, on the tape itself
            const double shift0 = (double) (bk - c0) * 8.0; const int n = (int) (0.007 * sr); double y[21]; int bj = 0; double by = -1e30;
            for (int d = -10; d <= 10; ++d)
            {
                double s = 0, eb = 1.0e-12; const int64_t f0 = (int64_t) from;
                for (int j = 0; j < n; j += 2) { const double a = tape.buf[(size_t) ((f0 - j) & tape.mask)], b = tape.buf[(size_t) ((f0 + (int64_t) shift0 + d - j) & tape.mask)]; s += a * b; eb += b * b; }
                y[d + 10] = s / std::sqrt (eb); if (y[d + 10] > by) { by = y[d + 10]; bj = d; }
            }
            double fr = 0.0; if (bj > -10 && bj < 10) { const double l = y[bj + 9], c = y[bj + 10], r = y[bj + 11], den = l - 2.0 * c + r; if (den < -1.0e-12) fr = clampd (0.5 * (l - r) / den, -0.5, 0.5); }
            quality = best;
            return from + shift0 + bj + fr;
        }

        inline bool runVoice (int i, sk::Bus& bus)
        {
            auto& v = voice[i];
            // a hit reaches this echo: start again exactly on it
            while (v.next < evHead)
            {
                const auto& ev = event[v.next & (kEvents - 1)];
                if (v.dueOf != v.next || v.dueStamp != stamp || v.duePos != ev.pos) { v.dueOf = v.next; v.dueStamp = stamp; v.duePos = ev.pos; v.dueD = delayOf (pattern (ev.variation).e[i]); }
                const int d = v.dueD;
                if (w < ev.pos + d - (ev.soft ? 0 : xf)) break;
                ++v.next;
                const Echo& e = pattern (ev.variation).e[i];
                if (! ev.soft)
                {
                    const double wasRate = v.rate, at = v.a;
                    if (ev.variation != v.var || v.stamp != stamp) { aim (v, e, i, false, true); v.var = ev.variation; v.stamp = stamp; }
                    const double to = (double) ev.pos + (double) (w - (ev.pos + d)) * v.rate;
                    if (std::abs (to - at) > 1.0e-6 || wasRate != v.rate) { v.rateB = wasRate; v.b = v.muted ? -1.0e9 : at; v.a = to; v.fade = v.fadeLen = xf; v.linear = true; }
                    v.muted = false; v.mute = 1.0; v.lastEv = ev.pos;
                    if (e.on) v.landed = w + xf;
                }
                if (shatter > 0.0 && e.on) breakUp (i, e, ev, ev.pos + d);
            }

            const bool reads = (int64_t) v.a <= lastLoud + 4 || v.fade > 0;
            if (! reads || (! v.on && v.gain < 1.0e-6)) { if (v.tail <= 0) { v.a = v.rate == 1.0 ? v.a + 1.0 : (double) (w + 1 - v.dTape); return false; } --v.tail; }
            else v.tail = (int) (0.9 * sr);

            double x = 0.0;
            if (reads)
            {
                x = readAt (v.a, v.rate);
                if (v.fade > 0)
                {
                    const double u = 1.0 - (double) v.fade / v.fadeLen, h = v.linear ? u * u * (3.0 - 2.0 * u) : std::sin (u * pi * 0.5), g = v.linear ? 1.0 - h : std::cos (u * pi * 0.5);
                    x = x * h + readAt (v.b, v.rateB) * g; v.b += v.rateB; --v.fade;
                }
                if (v.muted) { v.mute = std::max (0.0, v.mute - 1.0 / (0.002 * sr)); x *= v.mute; }
            }
            v.a += v.rate;
            if (v.rate != 1.0 && v.fade == 0 && ! v.muted) keepNear (v);

            v.gain += (v.tGain - v.gain) * 0.008; v.plain += (v.tPlain - v.plain) * 0.004; v.partMix += (v.tPartMix - v.partMix) * 0.004;
            if (v.bright < 1.0) { v.b1 += (x - v.b1) * v.bright; v.b2 += (v.b1 - v.b2) * v.bright; x = v.b2; } else v.b1 = v.b2 = x;
            if (! v.open) x = v.f.process (x, v.type) * v.fComp;
            double y = x * v.plain;
            if (v.partMix > 1.0e-4) { double s = 0; for (int k = 0; k < v.nPart; ++k) { double lp, bp; v.part[k].run (x, lp, bp); s += bp * v.part[k].k * v.partG[k]; } y += s * v.partMix; }
            if (v.dipping) v.dip = std::max (0.0, v.dip - dipStep); else if (v.dip < 1.0) v.dip = std::min (1.0, v.dip + dipStep);
            y *= v.gain * v.dip;
            if (spatial.binaural()) v.bin.process (y, 1.0, bus.earL, bus.earR);
            else { for (int c = 0; c < bus.n; ++c) { v.pan.g[c] += (v.tPan.g[c] - v.pan.g[c]) * 0.008; bus.v[c] += y * v.pan.g[c]; } }
            return true;
        }

        // A pitched reader drifts from its delay. Before it runs out of tape, or strays too far, it jumps to a matching place near its delay.
        void keepNear (Voice& v)
        {
            const double behind = (double) w - v.a, r = v.rate, far = 0.085 * sr;
            double len = 0.008 * sr;
            bool go = false; double lo = v.dTape;
            if (r > 1.0)
            {
                const double need = (r - 1.0) * len + kFir / 2 + 4;
                go = behind < std::max ((double) v.dTape - far, need);
                lo = std::max (lo, need + (r - 1.0) * 0.012 * sr);
                // it must not reach the next hit before its time
                if (v.next < evHead)
                {
                    const auto& ev = event[v.next & (kEvents - 1)];
                    const double leftTape = (double) ev.pos - xf - v.a, leftTime = (double) (ev.pos + v.dTape - xf - w);
                    if (! ev.soft && leftTape < 0.011 * sr * r)
                    {
                        if (leftTime < 0.014 * sr) { if (leftTape < 0.0026 * sr * r && leftTime > leftTape / r) v.muted = true; return; }
                        go = true;
                        lo = std::max (lo, v.dTape + 0.014 * sr * r - leftTime);
                        len = std::max (8.0, std::min (len, leftTape / r - 1.0));
                    }
                }
                if (go && behind < need) len = std::max (8.0, (behind - kFir / 2 - 3) / (r - 1.0));
            }
            else go = behind > v.dTape + far;
            if (! go) return;
            double hi = lo + 0.019 * sr;
            if (v.lastEv >= 0) hi = std::min (hi, std::max (lo + 8.0, (double) (w - v.lastEv) - 0.004 * sr));   // and not play the last attack twice
            double q = 0; const double to = match (v.a, lo, hi, q);
            v.b = v.a; v.rateB = r; v.a = to; v.fade = v.fadeLen = std::max (6, (int) len); v.linear = q > 0.6;
        }

        //------------------------------------------------------------------ shatter
        // A landing breaks into pieces: a share of its energy, thrown out in time, pitch and place. Nearer the end they are higher, shorter, quieter.
        void breakUp (int i, const Echo& e, const Event& ev, int64_t due)
        {
            const double g0 = e.gain * sk::distanceGain (e.dist - 1.0, 4.0, 0.9);
            if (g0 < 0.004 || nPending > kPending - 24) return;
            Roll r (seed * 31u + (uint32_t) i * 7717u + ev.variation * 101u + (uint32_t) (ev.soft ? (shardRoll.uni() * 65535.0) : 0.0));
            const int n = std::max (1, (int) (par[pPieces] + 0.5f));
            const double spreadS = par[pScatter] * 0.001;
            // each piece may hop on, once or twice, at high amounts
            const double hop = clampd ((shatter - 0.35) / 0.65, 0.0, 1.0);
            double share[8], sum = 0; for (int k = 0; k < n; ++k) { share[k] = 0.35 + 0.65 * r.uni(); sum += share[k]; }
            const double energy = shardEnergyShare() * (ev.soft ? 0.5 : 1.0) * 2.2;
            for (int k = 0; k < n; ++k)
            {
                const double small = r.uni();                       // 1 = the smallest
                Pend p; p.echo = i; p.pos = ev.pos; p.soft = ev.soft;
                p.rate = std::min (6.0, (std::abs (e.semis) < 0.004 ? 1.0 : std::pow (2.0, e.semis / 12.0)) * std::pow (2.0, par[pShards] * (0.35 + 0.95 * small) / 12.0));
                p.tau = (0.070 - 0.048 * small) * std::pow (1.0 / p.rate, 0.25) * (1.0 + 0.6 * shatter);
                p.g = g0 * std::sqrt (energy * share[k] / sum) * (1.0 - 0.35 * small);
                p.hz = 180.0 * p.rate * (1.0 + 2.0 * small);
                p.az = e.az + (0.35 + 1.3 * shatter) * std::min (1.0, par[pSpread] * 0.02) * r.bip(); p.el = e.el + 0.3 * r.uni(); p.dist = e.dist; p.roll = (float) r.uni();
                double at = 0.004 + spreadS * std::pow (r.uni(), 1.7), gap = spreadS * (0.25 + 0.5 * r.uni());
                for (int h = 0; h < 3; ++h)
                {
                    p.due = due + (int64_t) (at * sr);
                    addPending (p);
                    if (r.uni() >= hop) break;
                    at += gap; gap *= 0.62; p.g *= 0.62; p.tau *= 0.8;
                }
            }
        }
        void addPending (const Pend& p)
        {
            if (nPending >= kPending || p.g < 0.0015) return;
            int k = nPending++;
            while (k > 0 && pending[k - 1].due > p.due) { pending[k] = pending[k - 1]; --k; }
            pending[k] = p;
        }
        void popPending() { --nPending; for (int k = 0; k < nPending; ++k) pending[k] = pending[k + 1]; }

        void startShard (const Pend& p)
        {
            Shard* s = nullptr;
            for (auto& q : shard) if (! q.on) { s = &q; break; }
            if (s == nullptr)   // the budget is spent: the quietest gives way if it is quieter than this one, with no click since it is faded first
            {
                Shard* low = &shard[0]; for (auto& q : shard) if (q.lv < low->lv) low = &q;
                low->dying = true; return;
            }
            ++live;
            *s = Shard(); s->on = true;
            s->rate = p.rate; s->r = (double) p.pos - (p.soft ? 0.0 : 0.0006 * sr * p.rate);
            // it may not overtake the tape
            const double behind = (double) w - s->r - kFir / 2 - 4;
            const double longest = p.rate > 1.0 ? behind / (p.rate - 1.0) : 1.0e9;
            const double tau = std::min (p.tau, longest / (3.0 * sr));
            if (tau < 0.002) { s->on = false; --live; return; }
            s->left = (int) std::min (longest - 32.0, tau * 4.6 * sr);
            s->env = 1.0; s->dec = std::exp (-1.0 / (tau * sr)); s->att = 0.0; s->attC = 1.0 / ((p.soft ? 0.006 : 0.0006) * sr);
            s->g = p.g; s->lv = p.g;
            const int sf = std::max (0, std::min (5, (int) (par[pSurface] + 0.5f))); const auto& su = kSurfaces[sf]; const double amt = sf == 0 ? 0.0 : par[pSurfAmt] * 0.01;
            s->f.set (sr, sf == 5 ? 900.0 : p.hz, 0.75); s->type = sf == 5 ? 0 : 2;
            if (amt > 0.0)
            {
                const int k = std::min (su.n - 1, (int) (p.roll * su.n));
                s->ring.set (sr, clampd (su.hz[k] * std::pow (p.rate, 0.8) * std::pow (2.0, (0.35 - par[pSize] * 0.01) * 2.4), 60.0, sr * 0.4), su.q[k]);
                s->ringG = amt * std::pow (su.q[k], 0.45); s->plain = 1.0 - 0.75 * amt; s->g *= std::sqrt (surfaceGain (sf, amt));
            }
            spatial.placePan (s->pan, sk::wrapPi (p.az), p.el, clampd (std::sin (p.az), -1.0, 1.0));
            auto& l = shardLog[(size_t) (shardLogN++ & 63)]; l.at = w; l.echo = p.echo; l.az = p.az; l.dist = p.dist; l.level = std::min (1.0, p.g * 2.0);
        }
        inline void runShard (Shard& s, sk::Bus& bus)
        {
            double x = readAt (s.r, s.rate); s.r += s.rate;
            s.att = std::min (1.0, s.att + s.attC); s.env *= s.dying ? 0.99 : s.dec;
            const double fadeOut = s.left < 64 ? s.left / 64.0 : 1.0;
            x = s.f.process (x, s.type) * s.env * s.att * fadeOut;
            double y = x * s.plain;
            if (s.ringG > 0.0) { double lp, bp; s.ring.run (x, lp, bp); y += bp * s.ring.k * s.ringG * fadeOut; }
            s.lv = s.g * s.env;
            bus.add (y * s.g, s.pan);
            if (--s.left <= 0 || s.lv < 1.0e-5) { s.on = false; --live; }
        }

        //------------------------------------------------------------------ cast
        void recordCast (double l, double r)
        {
            auto& c = *cast; const int s = c.state.load (std::memory_order_relaxed);
            const double a = std::max (std::abs (l), std::abs (r));
            if (s == castArmed) { if (a < 0.004) return; c.n = 0; c.quiet = 0; c.peak = 0; c.state.store (castRecording, std::memory_order_relaxed); }
            else if (s != castRecording) return;
            c.l[(size_t) c.n] = (float) l; c.r[(size_t) c.n] = (float) r; ++c.n;
            c.peak = std::max (c.peak, a); if (a < std::max (0.001, c.peak * 0.01)) ++c.quiet; else c.quiet = 0;
            if (c.n >= c.cap || c.quiet > (int) (1.2 * sr)) c.state.store (castReady, std::memory_order_release);
        }

        double sr = 48000.0, bpm = 120.0;
        int ahead = 240, xf = 48;
        float par[kNumParams] = {}; bool havePar = false, first = true;
        unsigned int seed = 1; uint32_t stamp = 1, variation = 0;

        sk::Ring tape, soft, pre; std::vector<float> coarse; double coarseSum = 0; std::vector<double> fir; bool needSoft = false;
        int64_t w = 0, lastLoud = -1, softDue = 0, lastHit = -1000000; double tapeEnv = 0;
        double fast = 0, slow = 0, fastRel = 0, slowUp = 0, slowDn = 0, ratio = 2, floorLvl = 0.001; int hold = 0, hits = 0;
        double gate = 0, gateRel = 0.01, dipStep = 0.01; int64_t openFrom = -1, openTo = -1; int gateLen = 0; bool onHits = false;
        double repeat = 0, repeatNow = 0, fbLp = 0, fbHp = 0, fbC = 1, fbH = 0; int periodSmp = 48000;
        double duckAmt = 0, duckEnv = 0, duckNow = 1, duckUp = 0, duckDn = 0, dryG = 1, wetG = 1, outG = 1, dryNow = 1, wetNow = 1, outNow = 1, wetEnv = 0, shatter = 0;

        Event event[kEvents]; int64_t evHead = 0;
        Event repEvent[64]; int64_t repHead = 0, repTail = 0;
        Flight flight; float flat[kNumParams] = {}; uint32_t baseStamp = 0; double basePeriod = 1.0;
        Pattern pats[kPatterns]; uint32_t patStamp[kPatterns] = {}, patVar[kPatterns] = {};
        Voice voice[kEchoes];
        Shard shard[kShardsMax]; int live = 0, idle = 0; Pend pending[kPending]; int nPending = 0; Roll shardRoll { 1 };
        std::array<Log, 64> shardLog {}; int shardLogN = 0;

        sk::Spatial spatial; sk::Limiter limiter;
        std::vector<float> memAudio_, memMeta_; int slotCap = 0, memVersion = 0, playPos = -1; bool captureAllowed = false; sk::Capture capture;
        std::shared_ptr<CastTake> cast;
    };
}
