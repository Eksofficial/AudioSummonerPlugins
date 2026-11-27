#pragma once

// Gauntlet 2.0 engine: a rhythm run on your own track.
//
// The glue between the chart (GauntletChart.h: hits found in the input, the
// lookahead), the run (GauntletRun.h: judging, streak, rounds, perks, the
// Familiar, the takes) and the lanes (GauntletLanes.h: the sound).
//
//   input -> chart (sees the hits now) ----------------------> NoteBoard
//         -> lookahead delay (reported as latency) -> Well -> Brazier -> Bones
//            -> Wisp -> ??? -> Fury (width, bloom, drive, halo, the Fall, Tone)
//            -> Dry/Wet against the delayed input -> Width -> Output -> limiter
//
// Strikes come from the editor (evStrike), from the take and from the
// Familiar; each one is judged against the note at the strike line and
// throws its lane's gesture onto that hit. Everything that shapes the sound
// is a parameter (perks included). Plain C++, no JUCE, no allocation in
// process(); a render with the same seed, input, transport and take repeats
// sample for sample.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "GauntletParams.h"
#include "GauntletChart.h"
#include "GauntletLanes.h"
#include "GauntletRun.h"
#include <array>
#include <algorithm>
#include <string>
#include <cstdio>

namespace gnt
{
    class Dsp
    {
    public:
        static constexpr int kCtl = 16;                 // control rate (samples)
        static constexpr double kMaxLookSeconds = 3.0;  // 1 bar at 80 bpm; slower tempos clamp

        //======================================================================
        // What the editor draws (copied up to 120 times a second).
        struct View
        {
            static constexpr int kNotes = 24, kJournal = 64;
            struct NoteView
            {
                float in = 0;          // beats until it reaches the strike line (negative: gone past)
                float len = 0;         // hold length in beats (0 = a tap)
                float vel = 0;         // 0..1
                int8_t result = qPending, by = byNone;
                bool hold = false, open = false, predicted = false;
                uint32_t id = 0;
            };
            // the highway (unsorted within a lane; lane 4 = ??? in a boss round)
            std::array<std::array<NoteView, kNotes>, kAllLanes> notes {};
            std::array<int, kAllLanes> noteCount {};
            float aheadBeats = 1, bpm = 120, beat = 0;   // beat: song position at the strike line
            int latency = 0;                             // samples (lookahead + limiter)
            bool lookaheadPending = false;               // a new lookahead waits for the transport to stop
            bool playing = false, predicting = false;

            // lanes
            std::array<float, kAllLanes> meter {};
            std::array<int8_t, kAllLanes> owner {};      // Conductor::Owner (none, you, take, Familiar)
            std::array<int8_t, kAllLanes> lastResult {}; // Quality of the last strike or miss
            std::array<float, kAllLanes> resultAge {};   // seconds since it
            std::array<bool, kAllLanes> down {};
            float wellPath = 0.5f, wellCutoff = 18000;
            bool steering = false;
            float heat = 0; int heatTier = 0; bool overheat = false;
            int bonesCount = 0, runePlaying = 0, lastRune = 0; bool freezing = false;
            int echoes = 0;

            // streak and Fury
            int streak = 0, tier = 1;
            bool ascension = false, falling = false;
            float tone = 0;

            // round, trial, offer, score
            long long round = -1; float roundPos = 0;
            int trialKind = 0, trialLane = 0, trialCount = 0, trialTarget = 0, trialTotal = 0;
            bool trialDone = false, trialFailed = false;
            int lastStars = 0, roundsEnded = 0; float lastAcc = 0; bool lastCleared = false;
            bool offerOpen = false; std::array<int8_t, 3> offer { -1, -1, -1 }; int offerCount = 0;
            unsigned perks = 0;
            long long score = 0, roundScore = 0, lastRoundScore = 0, bestSong = 0, bestRound = 0;
            int bestStars = 0, bestStreak = 0;
            bool boss = false, devouring = false; float hunger = 0; int bossResult = 0;

            // takes
            int take = 0;
            bool recArmed = false, recording = false;
            std::array<std::array<int16_t, kAllLanes>, TakeBank::kTakes> takeNotes {};
            std::array<int, TakeBank::kTakes> takeSize {};
            uint32_t journalSeq = 0, journalAck = 0;     // 24-bit
            int journalCount = 0;                         // entries below (oldest first): the ones after journalAck
            std::array<TakeOp, kJournal> journal {};
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate; glPrimed = false;
            chart.prepare (sr);
            look.prepare (sr, kMaxLookSeconds);
            wisp.prepare (sr); well.prepare (sr); brazier.prepare (sr); bones.prepare (sr); rune.prepare (sr); fury.prepare (sr);
            limiter.prepare (sr);
            spatial.prepare (sr);
            objL.prepare (sr); objR.prepare (sr);
            objL.set (-0.52, 0.0, 2.0); objR.set (0.52, 0.0, 2.0);   // binaural: the stereo pair, at your ears
            look.setDelay (lookFor (lookIdx, predicting, anchorBpm));
            reset();
        }

        void reset()
        {
            chart.reset(); board.clear(); look.reset();
            wisp.reset(); well.reset(); brazier.reset(); bones.reset(); rune.reset(); fury.reset();
            limiter.reset();
            cond.reset (seed);
            n = 0; anchorN = 0; anchorBeat = 0.0; hostPlaying = false; everPlayed = false;
            wetAge = 0.0; wetQuiet = 10.0; wEnv = 0.0; dEnv = 0.0; tiltLpL = tiltLpR = 0.0; driftPh = 0.0; gEase = 1.0; gRelax = 1.0;
            lmIn = lmOut = 0.0; std::fill (std::begin (lmLo), std::end (lmLo), 0.0); std::fill (std::begin (lmSh), std::end (lmSh), 0.0); lmGain = lmTarget = 1.0;
            steerOn = false; steerVal = 0.5;
            downAt.fill (0);
            ctlCount = 0;
            dirty = true;
        }

        double limiterGain() const { return limiter.gainReduction(); }   // 1 = idle (offline tests)
        int getLatencySamples() const { return look.delay() + limiter.latency(); }
        int maxLatencySamples() const { return look.maxLength() + limiter.latency(); }

        void setOutput (sk::OutMode m, double lfe)
        {
            spatial.setLfe (lfe);
            if (m != spatial.mode()) { spatial.setMode (m); dirty = true; }
        }

        void regenerate (unsigned int newSeed)
        {
            seed = newSeed;
            rng.seed (newSeed);
            cond.setSeed (newSeed);
        }
        void command (int) {}

        // The host clock. While playing, the song position follows the host
        // (re-anchored only on a jump or a tempo change, so the clock does not
        // depend on the block size); stopped, it runs on by itself.
        void setTransport (double newBpm, double ppq, bool playing)
        {
            newBpm = sk::clampd (newBpm, 20.0, 400.0);
            const double predicted = beatAt (n);
            if (playing)
            {
                if (! hostPlaying || std::abs (ppq - predicted) > 1.0e-3 || newBpm != anchorBpm)
                {
                    anchorBeat = ppq; anchorN = n; anchorBpm = newBpm;
                }
            }
            else if (newBpm != anchorBpm)
            {
                anchorBeat = predicted; anchorN = n; anchorBpm = newBpm;
            }
            hostPlaying = playing;
        }

        //======================================================================
        // Editor events (audio thread, at the start of a block).
        void event (int type, float a, float b, float c)
        {
            const StepCtx cx = ctx();
            switch (type)
            {
                case evStrike:       break; // (player strikes are ignored) cond.playerStrike ((int) std::lround (a), b > 0.5f, board, cx); break;
                case evSteer:        break; // (the player does not steer)
                case evPickPerk:     cond.run.pick ((int) std::lround (a)); break;
                case evDismissOffer: cond.run.dismissOffer(); break;
                case evTakeRecord:   cond.setRecord (a > 0.5f, cx); break;
                case evTakeClear:    cond.clearTake ((int) std::lround (a), (int) std::lround (b)); break;
                case evNewRun:       cond.run.newSong(); break;
                case evTakeBegin:
                {
                    const int t = (int) std::lround (a);
                    if (t >= 0 && t < TakeBank::kTakes) { cond.keep.bank.clear (t); ++cond.keep.rev; }
                    break;
                }
                case evTakePut:
                {
                    const int tl = (int) std::lround (b), kv = (int) std::lround (c);
                    const int t = tl / 8, lane = tl % 8;
                    if (t < 0 || t >= TakeBank::kTakes || lane >= kAllLanes || kv < 0) break;
                    TakeEvent e; e.tick = (int64_t) std::llround ((double) a); e.lane = (uint8_t) lane;
                    e.kind = (uint8_t) std::min (kTakeKinds - 1, kv / 65536); e.value = (uint16_t) (kv % 65536);
                    cond.keep.bank.insert (t, e, cond.keep.bank.size (t));
                    ++cond.keep.rev;
                    break;
                }
                case evTakeSync:     cond.keep.seq = cond.keep.ack = (uint32_t) std::lround (a) & kSeqMask; cond.keep.ackAt = n; break;
                case evJournalAck:   cond.keep.acknowledge ((uint32_t) std::lround (a) & kSeqMask, n); break;
                case evRestoreBest:
                {
                    auto& k = cond.keep;
                    k.bestSong = std::max (k.bestSong, (long long) a);
                    k.bestRound = std::max (k.bestRound, (long long) b);
                    const int cv = (int) std::lround (c);
                    k.bestStars = std::max (k.bestStars, cv / 100000);
                    k.bestStreak = std::max (k.bestStreak, cv % 100000);
                    break;
                }
                default: break;
            }
        }

        //======================================================================
        void setParams (const float* v)
        {
            // a state restore staged by loadExtra (message thread) lands here
            auto& k = cond.keep;
            if (k.stagedReady.load (std::memory_order_acquire))
            {
                k.bank.swapWith (k.staged);
                k.bestSong = std::max (k.bestSong, stBestSong); k.bestRound = std::max (k.bestRound, stBestRound);
                k.bestStars = std::max (k.bestStars, stBestStars); k.bestStreak = std::max (k.bestStreak, stBestStreak);
                k.seq = k.ack = stSeq & kSeqMask;
                ++k.rev;
                k.stagedReady.store (false, std::memory_order_release);
            }

            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (v[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = v[i]; }

            // the lookahead follows the tempo, but only moves while the transport is stopped
            const int li = std::max (0, std::min (3, (int) std::lround (v[pLookahead])));
            const bool pr = v[pPredict] > 0.5f;
            const int wantLook = lookFor (li, pr, anchorBpm);
            if (! hostPlaying || ! everPlayed) { look.setDelay (wantLook); lookIdx = li; predicting = pr; }
            lookPending = wantLook != look.delay();

            if (! changed && ! dirty) return;

            ws.echoSync = v[pRcSync] > 0.5f;
            ws.div = std::max (0, std::min (6, (int) std::lround (v[pRcDiv])));
            ws.echoMs = v[pRcEcho];
            wisp0.grainS = v[pRcGrain] * 0.001;
            wisp0.fb = v[pRcFeedback] / 100.0;
            wisp0.tone = v[pRcTone] / 100.0;
            wisp0.mix = v[pRcMix] / 100.0;

            Well::Settings w;
            w.type = std::max (0, std::min (2, (int) std::lround (v[pFsType])));
            w.range = v[pFsDepth] / 100.0; w.res = v[pFsRes] / 100.0; w.mix = v[pFsMix] / 100.0;
            w.choirPerk = v[pPerkChoir] > 0.5f;
            well.set (w);

            Brazier::Settings bz;
            bz.base = v[pCdHeat] / 100.0; bz.boil = v[pCdBoil] / 100.0; bz.cool = v[pCdCool];
            bz.tone = v[pCdTone] / 100.0; bz.mix = v[pCdMix] / 100.0;
            bz.kilnPerk = v[pPerkKiln] > 0.5f; bz.emberPerk = v[pPerkEmber] > 0.5f;
            brazier.set (bz);

            Bones::Settings bo;
            bo.smoothMs = v[pDcSmooth]; bo.mix = v[pDcMix] / 100.0; bo.doublePerk = v[pPerkDouble] > 0.5f;
            bones.set (bo);

            RuneVoice::Settings rs; rs.eat = v[pRnEat] / 100.0; rs.mix = v[pRnMix] / 100.0;
            rune.set (rs);

            Fury::Settings fs;
            fs.width = v[pFuryWidth] > 0.5f; fs.bloom = v[pFuryBloom] > 0.5f; fs.drive = v[pFuryDrive] > 0.5f;
            fs.halo = v[pFuryHalo] > 0.5f; fs.ascension = v[pAscension] > 0.5f; fs.fall = v[pFall] > 0.5f;
            fs.toneMove = v[pToneMove] / 100.0;
            fury.set (fs);

            const int sensP[4] = { pSensWisp, pSensWell, pSensBrazier, pSensBones };
            const int edgeP[4] = { pEdgeWisp, pEdgeWell, pEdgeBrazier, pEdgeBones };
            for (int l = 0; l < kLanes; ++l)
            {
                chart.setSensitivity (l, v[sensP[l]] / 100.0);
                chart.setBand (l, v[edgeP[l]]);
            }

            perks = 0;
            for (int p = 0; p < kNumPerks; ++p) if (v[pPerkGhost + p] > 0.5f) perks |= 1u << p;
            wisp0.ghostPerk = (perks & (1u << perkGhostEcho)) != 0;
            wisp0.tidePerk = (perks & (1u << perkPitchTide)) != 0;

            familiar = true;     // the Familiar always plays, at full skill; the player does not
            skill = 1.0;
            offsetS = v[pOffset] * 0.001;
            take = std::max (0, std::min (TakeBank::kTakes - 1, (int) std::lround (v[pTake])));

            width = v[pWidth] / 100.0;
            easeSec = v[pEaseIn]; relaxAmt = v[pRelax] / 100.0; relaxSec = std::max (2.0, (double) v[pRelaxTime]);
            tiltAmt = v[pTilt] / 100.0; duckAmt = v[pDuck] / 100.0; driftAmt = v[pDrift] / 100.0;
            timeActive = easeSec > 0.001 || relaxAmt > 0.001 || std::abs (tiltAmt) > 0.001 || duckAmt > 0.001 || driftAmt > 0.001;
            mainMix = v[pMix] / 100.0;
            outGain = sk::dbToLin (v[pOutput]);
            matchAmt = v[pLevelMatch] / 100.0;
            if (! glPrimed) { outS = outGain; matchS = matchAmt; glPrimed = true; }
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));

            // stereo out: the chain sits front left / right in surround and binaural
            spatial.place (panL, -0.52, 0.0, 1.0, 0.0);
            spatial.place (panR, 0.52, 0.0, 0.0, 1.0);
            dirty = false;
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            if (hostPlaying) everPlayed = true;
            const double beatIn = beatAt (n);
            const double spb = samplesPerBeat();

            chart.process (inL, inR, n, spb, beatIn, predicting, board);
            double l, r;
            look.process (inL, inR, l, r);
            if ((n & (kCtl - 1)) == 0) control (beatIn, spb);

            const double dl = l, dr = r;
            well.process (l, r);
            brazier.process (l, r);
            bones.process (l, r);
            wisp.process (l, r);
            rune.process (l, r);
            fury.process (l, r);

            if (timeActive) shapeWet (dl, dr, l, r);   // 1.11: Ease In, Relax, Tilt, Duck, Drift on what the effects add

            l = dl + (l - dl) * mainMix;
            r = dr + (r - dr) * mainMix;
            const double m = 0.5 * (l + r), sd = 0.5 * (l - r) * width;
            l = (m + sd); r = (m - sd);
            outS += (outGain - outS) * 0.0033; matchS += (matchAmt - matchS) * 0.0033;   // Output and Level Match glide (about 7 ms): a jump clicked
            const double gm = levelMatch (dl, dr, l, r);
            l *= outS * gm; r *= outS * gm;
            if (! std::isfinite (l) || ! std::isfinite (r)) { l = r = 0.0; }

            spatial.begin (bus);
            if (spatial.binaural())
            {
                objL.process (l, 0.6, bus.earL, bus.earR);
                objR.process (r, 0.6, bus.earL, bus.earR);
            }
            else
            {
                bus.add (l, panL);
                bus.add (r, panR);
            }
            spatial.render (bus, out);
            limiter.process (out, spatial.outputs());
            ++n;
        }

        //======================================================================
        void fillView (View& vw) const
        {
            const StepCtx c = ctx();
            const double spb = samplesPerBeat();
            vw.bpm = (float) anchorBpm; vw.beat = (float) c.lineBeat;
            vw.latency = getLatencySamples();
            vw.lookaheadPending = lookPending;
            vw.playing = hostPlaying; vw.predicting = predicting;
            vw.aheadBeats = predicting ? 1.0f : (float) (look.active() / spb);

            for (int ln = 0; ln < kAllLanes; ++ln)
            {
                int k = 0;
                for (const auto& nt : board.lane[(size_t) ln])
                {
                    if (! nt.used || k >= View::kNotes) continue;
                    const double in = (double) (nt.t - c.outNow) / spb;
                    if (in < -0.5 || in > vw.aheadBeats + 0.25) continue;
                    auto& o = vw.notes[(size_t) ln][(size_t) k++];
                    o.in = (float) in; o.len = (float) ((double) (nt.end - nt.t) / spb); o.vel = nt.vel;
                    o.result = nt.result; o.by = nt.by; o.hold = nt.hold || nt.open; o.open = nt.open; o.predicted = nt.predicted && ! nt.confirmed;
                    o.id = nt.id;
                }
                vw.noteCount[(size_t) ln] = k;
                vw.owner[(size_t) ln] = (int8_t) cond.owner (ln, c);
                vw.lastResult[(size_t) ln] = (int8_t) cond.lastResult (ln);
                vw.resultAge[(size_t) ln] = (float) ((double) (c.outNow - cond.lastResultAt (ln)) / sr);
                vw.down[(size_t) ln] = cond.laneDown (ln);
            }
            vw.meter = { (float) wisp.level(), (float) well.level(), (float) brazier.level(), (float) bones.level(), (float) (cond.run.bossNow ? 1.0 - cond.run.hunger : 0.0) };
            vw.wellPath = (float) wellPath; vw.wellCutoff = (float) well.cutoff(); vw.steering = steerOn;
            vw.heat = (float) std::min (1.0, brazier.heatNow()); vw.heatTier = brazier.tier(); vw.overheat = brazier.choking();
            vw.bonesCount = bones.strikesTowardRune(); vw.runePlaying = bones.runePlaying(); vw.lastRune = bones.lastRuneCast(); vw.freezing = bones.freezing();
            vw.echoes = wisp.activeThrows();

            const auto& run = cond.run;
            vw.streak = run.streak; vw.tier = run.tier;
            vw.ascension = cond.ascending (c.outNow); vw.falling = fury.isFalling(); vw.tone = (float) fury.toneNow();
            vw.round = run.round;
            vw.roundPos = (float) sk::frac (c.lineBeat / Timing::roundBeats);
            vw.trialKind = run.trial.kind; vw.trialLane = run.trial.lane; vw.trialCount = run.trial.count;
            vw.trialTarget = run.trial.target; vw.trialTotal = run.trial.total; vw.trialDone = run.trial.done; vw.trialFailed = run.trial.failed;
            vw.lastStars = run.lastStars; vw.lastAcc = (float) run.lastAcc; vw.lastCleared = run.lastCleared; vw.roundsEnded = run.roundEnded;
            vw.offerOpen = run.offerOpen; vw.offerCount = run.offerCount;
            for (int i = 0; i < 3; ++i) vw.offer[(size_t) i] = (int8_t) run.offer[(size_t) i];
            vw.perks = perks;
            vw.score = run.songScore; vw.roundScore = run.stats.score; vw.lastRoundScore = run.lastRoundScore;
            const auto& k = cond.keep;
            vw.bestSong = k.bestSong; vw.bestRound = k.bestRound; vw.bestStars = k.bestStars; vw.bestStreak = k.bestStreak;
            vw.boss = run.bossNow; vw.hunger = (float) run.hunger; vw.bossResult = run.bossResult; vw.devouring = rune.devouring();

            vw.take = take; vw.recArmed = k.recArmed; vw.recording = cond.isRecording();
            for (int t = 0; t < TakeBank::kTakes; ++t)
            {
                vw.takeSize[(size_t) t] = k.bank.size (t);
                for (int l = 0; l < kAllLanes; ++l) vw.takeNotes[(size_t) t][(size_t) l] = (int16_t) std::min (32767, k.bank.laneCount (t, l));
            }
            vw.journalSeq = k.seq; vw.journalAck = k.ack;
            const int pend = (int) std::min<uint32_t> ((uint32_t) View::kJournal, k.pendingOps());
            vw.journalCount = pend;
            for (int i = 0; i < pend; ++i)
            {
                const uint32_t s = (k.ack + 1 + (uint32_t) i) & kSeqMask;
                vw.journal[(size_t) i] = k.journal[(size_t) (s % Keep::kJournal)];
            }
        }

        //======================================================================
        // Persistence, ready for a kit hook (message thread). saveExtra() reads
        // the takes while the audio thread may write them: call it under a lock
        // the audio thread only try-enters (as the kit does for memory), or
        // from the editor's mirror instead. loadExtra() stages the takes; the
        // audio thread swaps them in at the next block.
        std::string saveExtra() const
        {
            const auto& k = cond.keep;
            std::string s = k.bank.save();
            char b[128];
            std::snprintf (b, sizeof (b), "#B%lld,%lld,%d,%d#S%u", k.bestSong, k.bestRound, k.bestStars, k.bestStreak, (unsigned) k.seq);
            return s + b;
        }
        bool loadExtra (const std::string& s)
        {
            auto& k = cond.keep;
            if (k.stagedReady.load (std::memory_order_acquire)) return false;
            const size_t hb = s.find ("#B");
            if (! k.staged.load (s.substr (0, hb))) return false;
            stBestSong = stBestRound = 0; stBestStars = stBestStreak = 0; stSeq = 0;
            if (hb != std::string::npos)
            {
                long long a = 0, bb = 0; int c = 0, d = 0; unsigned q = 0;
                if (std::sscanf (s.c_str() + hb, "#B%lld,%lld,%d,%d#S%u", &a, &bb, &c, &d, &q) >= 4)
                {
                    stBestSong = a; stBestRound = bb; stBestStars = c; stBestStreak = d; stSeq = q;
                }
            }
            k.stagedReady.store (true, std::memory_order_release);
            return true;
        }

        // for tests and the editor's offline checks
        const NoteBoard& notes() const { return board; }
        const Conductor& conductor() const { return cond; }
        int lookaheadSamples() const { return look.delay(); }

    private:
        struct WispParams { bool echoSync = true; int div = 4; double echoMs = 375.0; };

        double beatAt (long long idx) const { return anchorBeat + (double) (idx - anchorN) * anchorBpm / (60.0 * sr); }
        double samplesPerBeat() const { return 60.0 / anchorBpm * sr; }

        int lookFor (int idx, bool pred, double bpm) const
        {
            if (pred) return 0;
            const double s = kLookBeats[std::max (0, std::min (3, idx))] * 60.0 / bpm;
            return (int) std::lround (std::min (s, kMaxLookSeconds) * sr);
        }

        StepCtx ctx() const
        {
            StepCtx c;
            const double spb = samplesPerBeat();
            const int L = look.active();
            c.now = n;
            c.outNow = n - L;
            c.lineBeat = beatAt (n) - (double) L / spb;
            c.lineTick = (int64_t) std::floor (c.lineBeat * Timing::ticksPerBeat);
            c.playing = hostPlaying;
            c.spb = spb; c.sr = sr;
            c.familiar = familiar; c.skill = skill; c.take = take; c.offsetS = offsetS;
            c.predicting = predicting; c.perks = perks;
            return c;
        }

        double echoSeconds() const
        {
            const double d[7] = { 2.0, 1.0, 1.5, 0.5, 0.75, 1.0 / 3.0, 0.25 };
            const double s = ws.echoSync ? d[ws.div] * 60.0 / anchorBpm : ws.echoMs * 0.001;
            return sk::clampd (s, 0.005, 4.3);
        }

        //======================================================================
        void control (double, double spb)
        {
            const StepCtx c = ctx();
            cond.step (board, c);
            const auto& run = cond.run;
            const bool asc = cond.ascending (c.outNow);
            const int voicing = voicingFor (run.tier);

            for (int i = 0; i < cond.actions(); ++i)
            {
                const Action& a = cond.action (i);
                switch (a.type)
                {
                    case acGesture:
                    {
                        Gesture g; g.vel = a.vel; g.quality = a.quality; g.voicing = voicing; g.holdLen = std::max (0.0, a.holdLen);
                        laneGesture (a.lane, g, a.by, spb);
                        downAt[(size_t) a.lane] = c.outNow;
                        if (asc && a.scored)
                        {
                            // Ascension: every lane answers every strike
                            Gesture e = g; e.vel = g.vel * 0.6;
                            for (int l = 0; l < kLanes; ++l) if (l != a.lane) laneGesture (l, e, byNone, spb);
                        }
                        if (a.scored) fury.strike (a.vel, a.quality);
                        const bool runeAwake = run.bossNow || (perks & (1u << perkRune));
                        if (runeAwake && a.scored && (a.quality == qPerfect || a.lane == laneRune)) rune.bite (a.vel, spb);
                        break;
                    }
                    case acSteer:    steerOn = true; steerVal = sk::clampd (a.value, 0.0, 1.0); break;
                    case acSteerOff: steerOn = false; break;
                    case acMiss:
                        if (a.by == byPlayer) fury.miss();
                        if (a.lane == laneBones) bones.missed();
                        break;
                    case acFall: fury.fall (spb); break;
                    default: break;
                }
            }
            cond.drained();

            // held keys (past an eighth of a beat): the lanes' hold gestures
            const long long holdMin = (long long) (spb / 8.0);
            auto held = [&] (int l) { return cond.laneDown (l) && c.outNow - downAt[(size_t) l] > holdMin; };
            wisp.setHeld (held (laneWisp));
            well.setHeld (held (laneWell) || steerOn);
            brazier.setHeld (held (laneBrazier));
            bones.setHeld (held (laneBones), spb);

            // the lanes at control rate
            Wisp::Settings w = wisp0;
            w.echoS = echoSeconds();
            w.tideStep = w.tidePerk ? std::min (7, run.tier - 1) : 0;
            wisp.set (w);
            wellPath = steerOn ? steerVal : chart.pathAt (c.outNow);
            wisp.control (kCtl);
            well.control (kCtl, wellPath);
            brazier.control (kCtl, rng);
            bones.control (kCtl);

            const bool runePerk = (perks & (1u << perkRune)) != 0;
            chart.setRuneLane (run.bossNow);
            rune.setState (run.bossNow || runePerk, run.bossNow ? run.hunger : 0.0, (run.tier - 1) / 7.0);
            if (cond.run.devourNow) { rune.devourNow(); cond.run.devourNow = false; }
            rune.control (kCtl);

            fury.setTier (run.tier);
            fury.setAscension (asc);
            fury.control (kCtl);

            if (++ctlCount >= 64) { ctlCount = 0; board.retire (c.outNow, (long long) (0.6 * sr)); }
        }

        void laneGesture (int lane, const Gesture& g, int by, double spb)
        {
            switch (lane)
            {
                case laneWisp:    wisp.strike (g, 4.0 * spb); break;
                case laneWell:    well.strike (g, spb); break;
                case laneBrazier: brazier.strike (g, spb); break;
                case laneBones:
                {
                    const int count = bones.strikesTowardRune();
                    bones.strike (g, spb);
                    const bool cast = bones.strikesTowardRune() == 0 && count == 2 && bones.runePlaying() != 0;
                    if (cast)
                    {
                        cond.run.runeCast (by == byPlayer || by == byTake);
                        if (perks & (1u << perkBoneEcho)) { Gesture e = g; e.vel = std::min (1.0, g.vel + 0.2); wisp.strike (e, 4.0 * spb); }
                    }
                    break;
                }
                default: break;   // the ??? lane bites (in control)
            }
        }

        //======================================================================
        double sr = 48000.0;
        unsigned int seed = 1;
        sk::Rng rng;

        // clock
        long long n = 0, anchorN = 0;
        double anchorBeat = 0.0, anchorBpm = 120.0;
        bool hostPlaying = false, everPlayed = false;

        // chart and run
        Chart chart;
        NoteBoard board;
        Lookahead look;
        Conductor cond;
        int lookIdx = 1;
        bool predicting = false, lookPending = false;

        // lanes
        Wisp wisp; Well well; Brazier brazier; Bones bones; RuneVoice rune; Fury fury;
        Wisp::Settings wisp0;
        WispParams ws;
        bool steerOn = false;
        double steerVal = 0.5, wellPath = 0.5;
        std::array<long long, kAllLanes> downAt {};
        int ctlCount = 0;

        // settings
        std::array<float, kNumParams> last {};
        bool dirty = true, familiar = true;
        double skill = 0.6, offsetS = 0.0;
        int take = 0;
        unsigned perks = 0;
        double width = 1.0, mainMix = 1.0, outGain = 1.0, outS = 1.0, matchS = 1.0; bool glPrimed = false;
        // 1.11: time and colour on the wet signal
        bool timeActive = false;
        double easeSec = 0.0, relaxAmt = 0.0, relaxSec = 16.0, tiltAmt = 0.0, duckAmt = 0.0, driftAmt = 0.0;
        double wetAge = 0.0, wetQuiet = 10.0, wEnv = 0.0, dEnv = 0.0, tiltLpL = 0.0, tiltLpR = 0.0, driftPh = 0.0, gEase = 1.0, gRelax = 1.0;

        // 1.12 Level Match: the chain's loudness follows your own (delayed) sound's. Both are measured the same way (a slow mean square
        // behind a 90 Hz high-pass), and the gain that brings the chain to the input is smoothed (down quickly, up slowly) and limited
        // to -18 .. +9 dB and aimed 0.7 dB under it, so a preset can be as busy as it likes without jumping out louder than the track. At Dry/Wet 0 it is unity.
        double matchAmt = 1.0, lmIn = 0.0, lmOut = 0.0, lmGain = 1.0, lmTarget = 1.0;
        double lmLo[4] {}, lmSh[4] {};   // per channel (in L, in R, out L, out R): the ~90 Hz and ~2 kHz low-passes
        inline double lmWeigh (int c, double x)
        {
            lmLo[c] += 0.0117 * (x - lmLo[c]);
            const double h = x - lmLo[c];
            lmSh[c] += 0.23 * (h - lmSh[c]);
            return h + 0.58 * (h - lmSh[c]);                // +4 dB above ~2 kHz, like K-weighting
        }
        inline double levelMatch (double dl, double dr, double l, double r)
        {
            const double a = lmWeigh (0, dl), b = lmWeigh (1, dr), c = lmWeigh (2, l), d = lmWeigh (3, r);
            const double k = 1.0 / (0.8 * sr);
            lmIn += (0.5 * (a * a + b * b) - lmIn) * k; lmOut += (0.5 * (c * c + d * d) - lmOut) * k;
            if ((n & (kCtl - 1)) == 0)
            {
                if (lmIn > 1.0e-9 && lmOut > 1.0e-10) lmTarget = std::max (0.125, std::min (2.8, 0.92 * std::sqrt (lmIn / lmOut)));   // 0.92: a little under your own level
                const double g = lmTarget < lmGain ? 0.003 : 0.00015;                     // per control block: ~0.1 s down, ~2 s up
                lmGain += (lmTarget - lmGain) * g;
            }
            return matchS > 0.001 ? std::pow (lmGain, matchS) : 1.0;
        }

        // What the effects add (the chain output minus your own delayed sound) is shaped before it is mixed in: it eases in after a quiet
        // stretch, sinks the longer it has been playing, is tilted dark or bright, ducks under your own hits, and drifts across the field.
        inline void shapeWet (double dl, double dr, double& l, double& r)
        {
            double wl = l - dl, wr = r - dr;
            const double a = 0.5 * (std::abs (wl) + std::abs (wr));
            wEnv += (a - wEnv) * (a > wEnv ? 0.01 : 0.0004);
            // time: once per control block (16 samples)
            if ((n & (kCtl - 1)) == 0)
            {
                const double dt = kCtl / sr;
                if (wEnv < 2.0e-4) { wetQuiet += dt; if (wetQuiet > 1.5) wetAge = 0.0; }
                else { wetQuiet = 0.0; wetAge += dt; }
                if (everPlayed && ! hostPlaying) wetAge = 0.0;
                const double u = easeSec > 0.001 ? std::min (1.0, wetAge / easeSec) : 1.0;
                const double te = u * u * (3.0 - 2.0 * u);
                const double tr = relaxAmt > 0.001 ? std::pow (10.0, -18.0 * relaxAmt * (1.0 - std::exp (-wetAge / relaxSec)) / 20.0) : 1.0;
                gEase += (te - gEase) * 0.02; gRelax += (tr - gRelax) * 0.02;
            }
            double g = gEase * gRelax;
            if (duckAmt > 0.001)
            {
                const double d = std::max (std::abs (dl), std::abs (dr));
                dEnv += (d - dEnv) * (d > dEnv ? 0.02 : 0.0005);
                g *= 1.0 - duckAmt * 0.85 * std::min (1.0, dEnv * 4.0);
            }
            wl *= g; wr *= g;
            if (std::abs (tiltAmt) > 0.001)
            {
                const double k = 0.12;   // about 1.3 kHz at 44.1 to 48 kHz
                tiltLpL += (wl - tiltLpL) * k; tiltLpR += (wr - tiltLpR) * k;
                const double gl = std::pow (10.0, -tiltAmt * 9.0 / 20.0), gh = std::pow (10.0, tiltAmt * 9.0 / 20.0);
                wl = tiltLpL * gl + (wl - tiltLpL) * gh; wr = tiltLpR * gl + (wr - tiltLpR) * gh;
            }
            if (driftAmt > 0.001)
            {
                driftPh += 0.17 / sr; if (driftPh >= 1.0) driftPh -= 1.0;
                const double s = std::sin (6.283185307179586 * driftPh) * driftAmt * 0.7;
                wl *= 1.0 - s; wr *= 1.0 + s;
            }
            l = dl + wl; r = dr + wr;
        }

        // staged restore (loadExtra)
        long long stBestSong = 0, stBestRound = 0;
        int stBestStars = 0, stBestStreak = 0;
        unsigned stSeq = 0;

        // output
        sk::Spatial spatial;
        sk::Bus bus;
        sk::Pan panL, panR;
        sk::BinObj objL, objR;
        sk::Limiter limiter;
    };
}
