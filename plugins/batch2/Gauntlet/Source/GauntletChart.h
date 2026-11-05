#pragma once

// Gauntlet 2.0 chart: the track you put through the plugin becomes the level.
//
// The input is split into four bands and hits are found in each one:
//   Wisp     highs (hats, the top)        onsets above the Wisp edge
//   Well     sustained energy (pads, voices, swells) in the mids: held notes
//   Brazier  the low end (kick)           onsets below the Brazier edge
//   Bones    the mid body (snare)         onsets around the Bones centre
// Every lane also extends a hit into a held note while its band keeps
// sounding. The audio is delayed by a lookahead (reported as latency), so the
// chart sees each hit that far ahead of the strike line. Prediction mode runs
// with no lookahead: it learns the bar-by-bar pattern and shows what is coming
// from earlier bars.
//
// Plain C++, no JUCE, no allocation after prepare(). Times are "output time"
// samples: the index of the input sample whose (delayed) audio is playing.

#include "SkDsp.h"
#include <array>
#include <cstdint>
#include <cmath>
#include <algorithm>
#include <limits>
#include <vector>

namespace gnt
{
    enum Lane { laneWisp = 0, laneWell, laneBrazier, laneBones, laneRune, kLanes = 4, kAllLanes = 5 };

    // Strike results
    enum Quality { qPending = -1, qPerfect = 0, qGood = 1, qLate = 2, qMiss = 3 };
    // Who struck a note
    enum By { byNone = 0, byPlayer, byTake, byFamiliar };

    //==========================================================================
    struct Note
    {
        long long t = 0, end = 0;       // the hit and the end of its hold (end == t: a tap)
        double beat = 0.0;              // the song position (beats) of the hit
        float vel = 0.0f;               // 0..1, relative to the lane's recent loudest
        uint32_t id = 0;
        bool used = false, hold = false, open = false, predicted = false, confirmed = false;
        // run state
        int8_t result = qPending, by = byNone;
        bool planned = false, famHit = false, famSlip = false;   // the Familiar's plan for it
        long long famAt = 0;
    };

    // The notes of every lane: a small pool per lane (unsorted; scan all).
    struct NoteBoard
    {
        static constexpr int kCap = 64;
        std::array<std::array<Note, kCap>, kAllLanes> lane {};
        uint32_t nextId = 1;

        void clear() { for (auto& l : lane) for (auto& n : l) n = Note {}; nextId = 1; }

        // a free slot (or the oldest note), filled in
        Note* add (int ln, long long t, long long end, float vel, bool predicted, int* slotOut = nullptr)
        {
            auto& l = lane[(size_t) ln];
            int k = -1;
            long long oldest = std::numeric_limits<long long>::max();
            for (int i = 0; i < kCap; ++i)
            {
                if (! l[(size_t) i].used) { k = i; break; }
                if (l[(size_t) i].t < oldest) { oldest = l[(size_t) i].t; k = i; }
            }
            auto& n = l[(size_t) k];
            n = Note {};
            n.used = true; n.t = t; n.end = end; n.vel = vel; n.predicted = predicted;
            n.id = nextId++;
            if (slotOut != nullptr) *slotOut = k;
            return &n;
        }

        // forget notes long gone past the strike line
        void retire (long long outNow, long long keep)
        {
            for (auto& l : lane)
                for (auto& n : l)
                    if (n.used && ! n.open && n.end + keep < outNow) n.used = false;
        }

        int nearPredicted (int ln, long long t, long long tol) const
        {
            int best = -1;
            long long bd = tol + 1;
            for (int i = 0; i < kCap; ++i)
            {
                const auto& n = lane[(size_t) ln][(size_t) i];
                if (n.used && n.predicted && ! n.confirmed)
                {
                    const long long d = std::llabs (n.t - t);
                    if (d < bd) { bd = d; best = i; }
                }
            }
            return best;
        }

        // a note by slot, if it is still the same note
        Note* get (int ln, int slot, uint32_t id)
        {
            if (slot < 0 || slot >= kCap) return nullptr;
            auto& n = lane[(size_t) ln][(size_t) slot];
            return n.used && n.id == id ? &n : nullptr;
        }
    };

    //==========================================================================
    class Chart
    {
    public:
        static constexpr int kPathShift = 6;          // path point every 64 samples
        static constexpr int kSlots = 64;             // prediction: 1/16 beat slots in a 4/4 bar

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            const int pathLen = (int) (10.0 * sr) >> kPathShift;
            pathSize = std::min (1 << 15, sk::nextPow2 (std::max (64, pathLen)));
            pathMask = pathSize - 1;
            path.fill (0.5f);
            fastK[laneWisp] = k (0.0015); fastK[laneBrazier] = k (0.004); fastK[laneBones] = k (0.002); fastK[laneRune] = k (0.002);
            fastRK[laneWisp] = k (0.012); fastRK[laneBrazier] = k (0.030); fastRK[laneBones] = k (0.015); fastRK[laneRune] = k (0.020);
            slowAK = k (0.040);
            slowRK[laneWisp] = k (0.070); slowRK[laneBrazier] = k (0.160); slowRK[laneBones] = k (0.220); slowRK[laneRune] = k (0.160);
            refrac[laneWisp] = 0.050; refrac[laneBrazier] = 0.090; refrac[laneBones] = 0.070; refrac[laneRune] = 0.090;
            lag[laneWisp] = 0.0010; lag[laneBrazier] = 0.0040; lag[laneBones] = 0.0018; lag[laneRune] = 0.0020;
            wEfK = k (0.010); wSustAK = k (0.150); wSustRK = k (0.030); wBrK = k (0.050);
            wPkDec = std::exp (-1.0 / (0.4 * sr));
            refDec = std::exp (-1.0 / (6.0 * sr));
            setBand (laneWisp, 7000.0); setBand (laneWell, 300.0); setBand (laneBrazier, 150.0); setBand (laneBones, 1000.0);
            setBand (laneRune, 40.0);
            reset();
        }

        void reset()
        {
            for (auto& b : bq) for (auto& f : b) f.reset();
            for (auto& d : det) d = Det {};
            fullFast = 0.0;
            well = WellDet {};
            path.fill (0.5f);
            pathWritten = -1;
            pred = Pred {};
        }

        // Band edges in Hz (Wisp: low edge; Well: low edge; Brazier: high edge; Bones: centre;
        // the Rune lane listens to the whole band above this).
        void setBand (int ln, double hz)
        {
            if (std::abs (edge[(size_t) ln] - hz) < 1e-6 && edgeSet[(size_t) ln]) return;
            edge[(size_t) ln] = hz; edgeSet[(size_t) ln] = true;
            auto& b = bq[(size_t) ln];
            switch (ln)
            {
                case laneWisp:    b[0].highpass (sr, hz, 0.707); b[1].highpass (sr, hz, 0.707); b[2].bypass(); b[3].bypass(); break;
                case laneWell:    b[0].highpass (sr, hz, 0.707); b[1].lowpass (sr, std::min (sr * 0.45, hz * 8.0), 0.707);
                                  b[2].highpass (sr, hz * 3.0, 0.707); b[3].bypass(); break;
                case laneBrazier: b[0].lowpass (sr, hz, 0.707); b[1].lowpass (sr, hz, 0.707); b[2].bypass(); b[3].bypass(); break;
                case laneRune:    b[0].highpass (sr, hz, 0.707); b[1].bypass(); b[2].bypass(); b[3].bypass(); break;
                default:          b[0].highpass (sr, hz / 3.5, 0.707); b[1].highpass (sr, hz / 3.5, 0.707);
                                  b[2].lowpass (sr, std::min (sr * 0.45, hz * 3.5), 0.707); b[3].highpass (sr, hz / 3.5, 0.707); break;
            }
        }

        // 0..1: 0 only the clearest hits, 1 everything.
        void setSensitivity (int ln, double s)
        {
            s = sk::clampd (s, 0.0, 1.0);
            if (ln == laneWell) wellThr = 0.70 - 0.45 * s;
            else ratioThr[(size_t) ln] = 14.0 * std::pow (1.8 / 14.0, s);   // 50 %: about 5
        }

        // The ??? boss round: the fifth lane takes hits from the whole band.
        void setRuneLane (bool on) { runeOn = on; }

        // Feed one input sample. n = its index (output time of this hit once
        // delayed). spb = samples per beat; beat = the beat position of sample n.
        // predicting: zero-latency mode (merge into / learn the bar pattern).
        void process (double inL, double inR, long long n, double spb, double beat, bool predicting, NoteBoard& board)
        {
            const double m = 0.5 * (inL + inR);
            fullFast += (m * m - fullFast) * fastK[laneBones];
            for (int ln : { (int) laneWisp, (int) laneBrazier, (int) laneBones })
            {
                auto& b = bq[(size_t) ln];
                double x = b[1].process (b[0].process (m));
                if (ln == laneBones) x = b[3].process (b[2].process (x));
                drum (ln, x * x, n, spb, beat, predicting, board);
            }
            {
                auto& b = bq[laneWell];
                const double x = b[1].process (b[0].process (m));
                const double hi = b[2].process (x);
                wellStep (x * x, hi * hi, n, spb, beat, predicting, board);
            }
            if (runeOn)
            {
                auto& b = bq[laneRune];
                const double x = b[0].process (m);
                drum (laneRune, x * x, n, spb, beat, false, board);
            }
            if (predicting) predictStep (n, spb, beat, board);
        }

        // The Well's path (0 dark .. 1 bright) at output time t, if the chart has seen it.
        double pathAt (long long t) const
        {
            if (pathWritten < 0) return 0.5;
            long long i = t >> kPathShift;
            i = std::min (i, pathWritten);
            if (pathWritten - i >= pathSize - 2) i = pathWritten - pathSize + 2;
            return path[(size_t) (i & pathMask)];
        }

        // Prediction: the learned weight of a lane's slot (for the UI / tests).
        float slotWeight (int ln, int slot) const { return pred.w[(size_t) ln][(size_t) (slot & (kSlots - 1))]; }
        void forgetPattern() { pred = Pred {}; }

    private:
        double k (double tau) const { return 1.0 - std::exp (-1.0 / (tau * sr)); }

        struct Det
        {
            double fast = 0, slow = 0, ref = 1e-6, peak = 0;
            bool armed = true;
            long long last = -1000000000LL, peakUntil = 0;
            int slot = -1; uint32_t noteId = 0;
            double holdFloor = 0;
            bool cand = false;
            long long candT = 0, candEnd = 0, lowT = 0;
            double candBand = 0, candFull = 0, sincePk = 0;
        };
        struct WellDet
        {
            double ef = 0, sust = 0, pk = 0, ref = 1e-6, hiE = 0, loE = 0, noteMax = 0, bright = 0.5;
            long long rise = 0;
            bool on = false;
            int slot = -1; uint32_t noteId = 0;
        };
        struct Pred
        {
            std::array<std::array<float, kSlots>, kLanes> w {}, v {};
            std::array<std::array<bool, kSlots>, kLanes> seen {};
            long long bar = -1000000;
            long long nextSlot = -1;     // absolute slot index (bar*64 + slot) next to predict
            double lastBeat = -1e9;
        };

        static double velFrom (double peakE, double refE)
        {
            const double db = 10.0 * std::log10 (std::max (1e-12, peakE) / std::max (1e-12, refE));
            return sk::clampd (1.0 + db / 30.0, 0.1, 1.0);
        }

        void drum (int ln, double e, long long n, double spb, double beat, bool predicting, NoteBoard& board)
        {
            auto& d = det[(size_t) ln];
            Note* cur = board.get (ln, d.slot, d.noteId);
            const double before = d.fast;
            d.fast += (e - d.fast) * (e > d.fast ? fastK[(size_t) ln] : fastRK[(size_t) ln]);
            // the attack starts where the band stopped falling (or was still near its bed)
            if (d.fast <= before || d.fast < 1.5 * d.slow) d.lowT = n;
            d.slow += (d.fast - d.slow) * (d.fast > d.slow ? slowAK : slowRK[(size_t) ln]);
            d.ref = std::max (d.ref * refDec, d.fast);
            const double ratio = d.fast / (d.slow + 1e-12);
            const double floorE = std::max (2.0e-7, d.ref * 0.004);

            // velocity: the peak of the next 15 ms
            if (n < d.peakUntil)
            {
                d.peak = std::max (d.peak, d.fast);
                if (cur != nullptr) { cur->vel = (float) velFrom (d.peak, d.ref); d.holdFloor = d.peak * 0.18; }
            }
            // a hold: the band keeps sounding
            if (cur != nullptr && cur->open)
            {
                if (n >= d.peakUntil && d.fast < d.holdFloor)
                    closeNote (*cur, spb);
                else
                {
                    cur->end = n;
                    if ((double) (n - cur->t) > 8.0 * spb) { cur->open = false; cur->hold = true; }   // two bars at most
                }
            }

            // a candidate onset waits a few ms: it becomes a note only if the
            // band carried a fair share of the whole sound over that time (a
            // kick's click is not a snare; a hat's edge is not a snare either)
            if (d.cand)
            {
                d.candBand = std::max (d.candBand, d.fast);
                d.candFull = std::max (d.candFull, fullFast);
                if (n >= d.candEnd)
                {
                    d.cand = false;
                    if (d.candBand >= minShare[(size_t) ln] * d.candFull)
                    {
                        if (cur != nullptr && cur->open) closeNote (*cur, spb);
                        const long long t = d.candT;
                        const float v = (float) velFrom (d.candBand, d.ref);
                        d.peak = d.candBand;
                        d.peakUntil = d.candT + (long long) (0.015 * sr);
                        Note* nt = nullptr;
                        int slot = -1;
                        if (predicting)
                        {
                            learn (ln, beat - (double) (n - t) / spb, v);
                            slot = board.nearPredicted (ln, t, (long long) (0.05 * sr));
                            if (slot >= 0)
                            {
                                nt = &board.lane[(size_t) ln][(size_t) slot];
                                nt->confirmed = true; nt->vel = v;
                            }
                        }
                        if (nt == nullptr) nt = board.add (ln, t, t, v, false, &slot);
                        nt->open = true;
                        nt->end = n;
                        nt->beat = beat - (double) (n - t) / spb;
                        d.slot = slot; d.noteId = nt->id;
                        d.holdFloor = d.candBand * 0.18;
                    }
                }
            }

            const long long gap = (long long) (refrac[(size_t) ln] * sr);
            // ready again once the band has fallen well back from the last hit
            // (a sound still swelling in is not a new hit)
            d.sincePk = std::max (d.sincePk, d.fast);
            if (! d.armed && d.fast < 0.35 * d.sincePk && n - d.last > gap) d.armed = true;
            // an onset: a jump against the band's own recent level, or (over a
            // sustained bed such as a pad) a clear excess over it
            const double thr = ratioThr[(size_t) ln];
            const bool jump = ratio > thr || (ratio > 1.0 + 0.25 * thr && d.fast - d.slow > 0.45 * d.ref);
            if (d.armed && ! d.cand && jump && d.fast > floorE && n - d.last > gap)
            {
                d.armed = false;
                d.last = n;
                d.cand = true;
                d.sincePk = d.fast;
                d.candT = std::max (d.lowT, n - (long long) (0.012 * sr));
                d.candEnd = n + (long long) (confirmS[(size_t) ln] * sr);
                d.candBand = d.fast;
                d.candFull = fullFast;
            }
        }

        static void closeNote (Note& nt, double spb)
        {
            nt.open = false;
            nt.hold = (double) (nt.end - nt.t) > 0.5 * spb;
            if (! nt.hold) nt.end = nt.t;
        }

        void wellStep (double e, double eHi, long long n, double spb, double beat, bool predicting, NoteBoard& board)
        {
            auto& w = well;
            w.ef += (e - w.ef) * wEfK;
            w.sust += (w.ef - w.sust) * (w.ef > w.sust ? wSustAK : wSustRK);
            w.pk = std::max (w.ef, w.pk * wPkDec);
            w.ref = std::max (w.ref * refDec, w.sust);
            w.hiE += (eHi - w.hiE) * wBrK;
            w.loE += (e - w.loE) * wBrK;
            const double floorE = std::max (1.0e-6, w.ref * 0.01);
            if (w.ef < floorE * 0.5) w.rise = n;

            // the path: brightness and level of the band
            const double bright = std::sqrt (sk::clampd (w.hiE / (w.loE + 1e-12) * 3.0, 0.0, 1.0));
            const double level = std::sqrt (sk::clampd (w.sust / (w.ref + 1e-12), 0.0, 1.0));
            w.bright = 0.55 * bright + 0.45 * level;
            const long long pi = n >> kPathShift;
            if (pi != pathWritten)
            {
                if (pathWritten < 0) pathWritten = pi - 1;
                while (pathWritten < pi) { ++pathWritten; path[(size_t) (pathWritten & pathMask)] = (float) w.bright; }
            }

            const double ratio = w.sust / (w.pk + 1e-12);
            Note* cur = board.get (laneWell, w.slot, w.noteId);
            const bool alive = cur != nullptr;
            if (! w.on)
            {
                if (ratio > wellThr && w.sust > floorE * 2.0)
                {
                    w.on = true;
                    w.noteMax = w.sust;
                    const long long t = std::max (w.rise, n - (long long) (0.6 * sr));
                    int slot = -1;
                    Note* nt = board.add (laneWell, t, n, (float) sk::clampd (0.4 + 0.6 * level, 0.1, 1.0), false, &slot);
                    nt->open = true; nt->hold = true; nt->confirmed = predicting;
                    nt->beat = beat - (double) (n - t) / spb;
                    w.slot = slot; w.noteId = nt->id;
                }
            }
            else
            {
                w.noteMax = std::max (w.noteMax * wPkDec, w.sust);
                const bool tooLong = alive && (double) (n - cur->t) > 8.0 * spb;
                if (w.sust < w.noteMax * 0.12 || w.sust < floorE || tooLong || ! alive)
                {
                    w.on = false;
                    if (alive)
                    {
                        cur->open = false;
                        cur->end = std::max (cur->t + 1, n - (long long) (0.03 * sr));
                    }
                    if (tooLong) w.rise = n;
                }
                else cur->end = n;
            }
        }

        // Prediction ------------------------------------------------------------
        void learn (int ln, double beatOfHit, float v)
        {
            const double inBar = beatOfHit / 4.0;
            const long long bar = (long long) std::floor (inBar);
            int slot = (int) std::lround ((inBar - (double) bar) * kSlots);
            if (slot >= kSlots) slot -= kSlots;
            pred.seen[(size_t) ln][(size_t) slot] = true;
            auto& vv = pred.v[(size_t) ln][(size_t) slot];
            vv = vv <= 0.0f ? v : 0.6f * vv + 0.4f * v;
        }

        void predictStep (long long n, double spb, double beat, NoteBoard& board)
        {
            // a jump in the song: start the lookahead again
            if (beat < pred.lastBeat - 0.01 || beat > pred.lastBeat + 1.0) pred.nextSlot = -1;
            pred.lastBeat = beat;

            const long long bar = (long long) std::floor (beat / 4.0);
            if (bar != pred.bar)
            {
                if (pred.bar > -1000000 && bar == pred.bar + 1)
                    for (int ln = 0; ln < kLanes; ++ln)
                        for (int s = 0; s < kSlots; ++s)
                        {
                            auto& w = pred.w[(size_t) ln][(size_t) s];
                            w = 0.55f * w + (pred.seen[(size_t) ln][(size_t) s] ? 0.45f : 0.0f);
                        }
                for (auto& sl : pred.seen) sl.fill (false);
                pred.bar = bar;
            }

            // what is due in the next beat
            const double slotBeats = 4.0 / kSlots;
            const long long horizon = (long long) std::floor ((beat + 1.0) / slotBeats);
            if (pred.nextSlot < 0) pred.nextSlot = (long long) std::floor (beat / slotBeats) + 2;
            while (pred.nextSlot <= horizon)
            {
                const long long a = pred.nextSlot++;
                const int s = (int) (((a % kSlots) + kSlots) % kSlots);
                const double atBeat = (double) a * slotBeats;
                const long long t = n + (long long) std::llround ((atBeat - beat) * spb);
                for (int ln : { (int) laneWisp, (int) laneBrazier, (int) laneBones })
                    if (pred.w[(size_t) ln][(size_t) s] >= 0.5f)
                        board.add (ln, t, t, std::max (0.2f, pred.v[(size_t) ln][(size_t) s]), true)->beat = atBeat;
            }
        }

        double sr = 48000.0;
        std::array<std::array<sk::Biquad, 4>, kAllLanes> bq {};
        std::array<double, kAllLanes> edge {}, ratioThr { 5.0, 0.0, 5.0, 5.0, 4.0 }, fastK {}, refrac {}, lag {};
        std::array<bool, kAllLanes> edgeSet {};
        bool runeOn = false;
        std::array<double, kAllLanes> minShare { 0.004, 0.0, 0.15, 0.06, 0.0 };
        // an onset is confirmed (or dropped) after this long
        std::array<double, kAllLanes> confirmS { 0.004, 0.0, 0.010, 0.006, 0.006 };
        double fullFast = 0.0;
        std::array<double, kAllLanes> slowRK {}, fastRK {};
        double slowAK = 0, wEfK = 0, wSustAK = 0, wSustRK = 0, wBrK = 0, wPkDec = 0.9999, refDec = 0.99999;
        double wellThr = 0.45;
        std::array<Det, kAllLanes> det {};
        WellDet well;
        std::array<float, 1 << 15> path {};
        int pathSize = 1 << 15, pathMask = (1 << 15) - 1;
        long long pathWritten = -1;
        Pred pred;
    };

    //==========================================================================
    // The lookahead: the audio is delayed so the chart sees each hit this far
    // ahead of the strike line. The engine reports the delay as latency (the
    // host compensates). A change of length dips for a few ms (no click) and
    // is meant to be made while the transport is stopped.
    class Lookahead
    {
    public:
        static constexpr int kFade = 128;

        void prepare (double sampleRate, double maxSeconds)
        {
            maxLen = std::max (1, (int) std::ceil (maxSeconds * sampleRate));
            size = sk::nextPow2 (maxLen + 2);
            mask = size - 1;
            bufL.assign ((size_t) size, 0.0f);
            bufR.assign ((size_t) size, 0.0f);
            reset();
        }
        void reset()
        {
            std::fill (bufL.begin(), bufL.end(), 0.0f);
            std::fill (bufR.begin(), bufR.end(), 0.0f);
            pos = 0; fade = 0; cur = want; started = false;
        }

        // the delay in samples (0 .. maxLength())
        void setDelay (int samples) { want = std::max (0, std::min (maxLen, samples)); if (! started) cur = want; }
        int delay() const { return want; }      // what is (or is about to be) reported
        int active() const { return cur; }      // what the audio has right now
        int maxLength() const { return maxLen; }

        inline void process (double inL, double inR, double& outL, double& outR)
        {
            started = true;
            bufL[(size_t) pos] = (float) inL;
            bufR[(size_t) pos] = (float) inR;
            double g = 1.0;
            if (cur != want || fade > 0)
            {
                // fade out, switch, fade back in
                if (cur != want)
                {
                    if (++fade >= kFade) { cur = want; }
                    g = 1.0 - (double) fade / kFade;
                }
                else { --fade; g = 1.0 - (double) fade / kFade; }
            }
            const int rp = (pos - cur) & mask;
            outL = bufL[(size_t) rp] * g;
            outR = bufR[(size_t) rp] * g;
            pos = (pos + 1) & mask;
        }

    private:
        std::vector<float> bufL, bufR;
        int size = 16, mask = 15, pos = 0, maxLen = 1, cur = 0, want = 0, fade = 0;
        bool started = false;
    };
}
