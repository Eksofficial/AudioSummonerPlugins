#pragma once

// Descent 2.0: the Ear (plain C++, no JUCE).
//
// The Ear listens to three copies of the sound during a fight:
//   clean  - your track as it came in,
//   ref    - your track with the enemy's curse on it (what the curse did),
//   out    - the cursed track after your chain (what you did about it).
// Every 1/16 it closes a step, every beat it closes a reading. Each copy is
// measured on the eight curse axes:
//   Boom / Mud / Harsh / Dull: low, low-mid, presence and air level against
//                              the mids (dB), from a 4th-order crossover tree
//                              at 113, 453, 1810 and 7240 Hz,
//   Flat:                      punch (how far the last bar's 1/16 steps stand out, mean |dB|),
//   Spiky:                     crest factor (RMS of the 1/16 peaks over the beat's RMS, dB),
//   Narrow:                    side against mid energy (dB),
//   Gated:                     how far the 1/16 envelope of the last bar has
//                              moved from the clean one (mean dB distance).
// For each axis the deviation from the clean copy is smoothed per beat, and
// leak = |out deviation| / |ref deviation|: 0 cured, 1 untouched, above 1 the
// chain made it worse (over-correcting past clean counts as deviation too).
// Deterministic: no randomness, everything follows the beat clock it is given.

#include "SkDsp.h"
#include <array>
#include <cmath>

namespace dsc
{
    // The eight curses are also the Ear's eight axes.
    enum Curse { cBoom = 0, cMud, cHarsh, cDull, cFlat, cSpiky, cNarrow, cGated, kNumCurses };
    inline const char* const kCurseNames[kNumCurses] = { "Boom", "Mud", "Harsh", "Dull", "Flat", "Spiky", "Narrow", "Gated" };
    inline const char* const kCurseBlurbs[kNumCurses] =
    {
        "swollen sub and low end", "a fog between 200 and 500 Hz", "piercing 3 to 6 kHz, pulsing", "a lid on the top",
        "squashed, lifeless", "clicky overshoots", "collapsed to mono", "chopped into holes",
    };
    // which way the curse pushes its axis (+1 up, -1 down); Gated is a distance (always +)
    inline const int kCurseSign[kNumCurses] = { 1, 1, 1, -1, -1, 1, -1, 1 };
    // below this (in the axis' units) the curse has nothing to bite on your track
    inline const float kMinDev[kNumCurses] = { 1.0f, 1.0f, 1.0f, 1.0f, 0.6f, 0.6f, 1.0f, 0.8f };

    constexpr int kEarBands = 10;   // octaves from 40 Hz
    inline double earBandHz (int b) { return 40.0 * std::pow (2.0, (double) b); }
    constexpr int kShares = 5;      // low, low-mid, mid, presence, air
    inline const char* const kShareNames[kShares] = { "low", "low-mid", "mid", "presence", "air" };

    // One beat's verdict (the game takes these; the bot makes its own).
    struct EarReading
    {
        int count = 0;                    // readings so far (one per beat)
        bool valid = false;               // false: silence, a jump in the song, offline, no fight
        std::array<float, kNumCurses> leak {};   // 0 cured, 1 untouched, >1 worse
        std::array<float, kNumCurses> ref {};    // what the curse did (axis units, signed)
        std::array<float, kNumCurses> out {};    // where your output is (axis units, signed)
        std::array<bool, kNumCurses> heard {};   // the curse is measurable on this track
    };

    // What one copy of the sound measures on a beat.
    struct EarMetrics
    {
        std::array<double, kShares> share {};    // energy shares (0..1)
        double low = 0, lowMid = 0, presence = 0, air = 0;   // dB: low and low-mid against the mids, presence and air against the rest
        double crest = 0, width = -30, loud = -100;
        double punch = 0;   // how far the 1/16 steps of the last bar stand out from its mean (mean |dB|)
        double holes = 0;   // the share of the last bar's 1/16 steps that are holes (kHoleDb under the bar's mean)
    };
    constexpr double kHoleDb = -12.0;

    //==========================================================================
    class EarProbe
    {
    public:
        static constexpr int kSteps = 16;

        static constexpr double kSplit[4] = { 113.0, 453.0, 1810.0, 7240.0 };

        void prepare (double sampleRate, bool withDisplay = true)
        {
            sr = sampleRate;
            display = withDisplay;
            for (int b = 0; b < kEarBands; ++b) bp[(size_t) b].bandpass (sr, std::min (earBandHz (b), sr * 0.45), 1.414);
            for (int k = 0; k < 4; ++k)
                for (int j = 0; j < 2; ++j) { xlp[(size_t) k][(size_t) j].lowpass (sr, std::min (kSplit[k], sr * 0.45), 0.7071); xhp[(size_t) k][(size_t) j].highpass (sr, std::min (kSplit[k], sr * 0.45), 0.7071); }
            fastC = 1.0 - std::exp (-1.0 / (0.09 * sr));
            reset();
        }
        void reset()
        {
            for (auto& f : bp) f.reset();
            for (auto& c : xlp) for (auto& f : c) f.reset();
            for (auto& c : xhp) for (auto& f : c) f.reset();
            acc.fill (0.0); fast.fill (1.0e-12);
            em = es = stepE = stepPk = 0.0;
            pkSum = 0.0; pkN = 0;
            steps.fill (0.0); stepN = 0; stepPos = 0;
            n = 0;
        }

        // full: also the axis bands (a fight); otherwise only the display spectrum and levels
        inline void process (double l, double r, bool full = true)
        {
            const double m = 0.5 * (l + r), s = 0.5 * (l - r);
            // the five axis bands (Linkwitz-Riley tree: lows split off first)
            if (full)
            {
                double x = m;
                for (int k = 0; k < 4; ++k)
                {
                    const double lo = xlp[(size_t) k][1].process (xlp[(size_t) k][0].process (x));
                    x = xhp[(size_t) k][1].process (xhp[(size_t) k][0].process (x));
                    acc[(size_t) k] += lo * lo;
                }
                acc[4] += x * x;
            }
            if (display)
                for (int b = 0; b < kEarBands; ++b)
                {
                    const double y = bp[(size_t) b].process (m);
                    fast[(size_t) b] += (y * y - fast[(size_t) b]) * fastC;
                }
            em += m * m; es += s * s;
            stepE += m * m;
            stepPk = std::max (stepPk, std::abs (m));
            ++n;
        }

        void closeStep()
        {
            steps[(size_t) stepPos] = stepE;
            stepPos = (stepPos + 1) % kSteps;
            stepN = std::min (kSteps, stepN + 1);
            pkSum += stepPk * stepPk; ++pkN;
            stepE = 0.0; stepPk = 0.0;
        }

        // the beat's metrics; clears the beat (not the step ring)
        EarMetrics closeBeat()
        {
            EarMetrics m;
            const double tiny = 1.0e-14;
            double tot = tiny;
            for (auto e : acc) tot += e;
            const double* s = acc.data();
            for (int k = 0; k < kShares; ++k) m.share[(size_t) k] = s[k] / tot;
            // the lows against the mids, the highs against everything else (dB)
            const double mid = s[2] + tiny;
            auto vsMid = [&] (double x) { return sk::clampd (10.0 * std::log10 ((x + tiny) / mid), -60.0, 30.0); };
            auto vsRest = [&] (double x) { return sk::clampd (10.0 * std::log10 ((x + tiny) / (tot - x + tiny)), -60.0, 30.0); };
            m.low = vsMid (s[0]); m.lowMid = vsMid (s[1]); m.presence = vsRest (s[3]); m.air = vsRest (s[4]);
            const double rms = std::sqrt (em / (double) std::max (1, n));
            const double pk = pkN > 0 ? std::sqrt (pkSum / (double) pkN) : 0.0;   // the steps' peaks, loud ones weigh more
            m.crest = rms > 1.0e-7 ? sk::clampd (20.0 * std::log10 (pk / rms), 0.0, 40.0) : 0.0;
            m.width = sk::clampd (10.0 * std::log10 ((es + tiny) / (em + tiny)), -30.0, 6.0);
            m.loud = 10.0 * std::log10 (em / (double) std::max (1, n) + 1.0e-12);
            acc.fill (0.0); em = es = 0.0; pkSum = 0.0; pkN = 0; n = 0;
            return m;
        }

        // the step envelope of the last bar, oldest first, relative to its mean (dB)
        void profile (std::array<double, kSteps>& p) const
        {
            double mean = 1.0e-14;
            for (auto e : steps) mean += e;
            mean /= (double) kSteps;
            for (int k = 0; k < kSteps; ++k)
            {
                const double e = steps[(size_t) ((stepPos + k) % kSteps)];
                p[(size_t) k] = sk::clampd (10.0 * std::log10 ((e + 1.0e-14) / mean), -60.0, 10.0);
            }
        }
        bool barFull() const { return stepN >= kSteps; }

        // display spectrum (dB, fast)
        float bandDb (int b) const { return (float) sk::clampd (10.0 * std::log10 (fast[(size_t) b] + 1.0e-12), -120.0, 12.0); }

    private:
        double sr = 48000.0, fastC = 0.001;
        bool display = true;
        std::array<sk::Biquad, kEarBands> bp;
        std::array<std::array<sk::Biquad, 2>, 4> xlp, xhp;
        std::array<double, kShares> acc {};
        std::array<double, kEarBands> fast {};
        double em = 0, es = 0, stepE = 0, stepPk = 0, pkSum = 0;
        int pkN = 0, n = 0;
        std::array<double, kSteps> steps {};
        int stepN = 0, stepPos = 0;
    };

    //==========================================================================
    class Ear
    {
    public:
        void prepare (double sampleRate) { sr = sampleRate; clean.prepare (sr); ref.prepare (sr, false); out.prepare (sr); reset(); }
        void reset()
        {
            clean.reset(); ref.reset(); out.reset();
            lastStep = lastBeat = INT64_MIN_GUARD;
            primed = 0;
            smRef.fill (0.0); smOut.fill (0.0); first = true;
            reading = EarReading();
            mClean = mOut = EarMetrics();
        }

        // pos: the song position in beats. haveRef: a curse is being measured.
        inline void process (double cl, double cr, double rl, double rr, double ol, double orr, double pos, bool haveRef)
        {
            const long long step = (long long) std::floor (pos * 4.0);
            if (step != lastStep)
            {
                const bool jump = lastStep != INT64_MIN_GUARD && step != lastStep + 1;
                if (jump || lastStep == INT64_MIN_GUARD)
                {
                    // a jump in the song: start over (the partial beat is thrown away)
                    clean.reset(); ref.reset(); out.reset();
                    primed = 0; first = true;
                    if (jump) { reading.valid = false; ++reading.count; }
                }
                else
                {
                    clean.closeStep(); ref.closeStep(); out.closeStep();
                    if ((step & 3) == 0) closeBeat (haveRef);
                }
                lastStep = step;
            }
            if (haveRef && ! refOn) { ref.reset(); primed = 0; }   // a fight starts: the ref copy wakes
            refOn = haveRef;
            clean.process (cl, cr, haveRef);
            if (haveRef) ref.process (rl, rr);   // no fight: the ref copy sleeps (it reads as clean)
            out.process (ol, orr, haveRef);
        }

        const EarReading& last() const { return reading; }
        const EarMetrics& cleanMetrics() const { return mClean; }
        const EarMetrics& outMetrics() const { return mOut; }
        float cleanBandDb (int b) const { return clean.bandDb (b); }
        float outBandDb (int b) const { return out.bandDb (b); }

        // the axis value of one copy (exposed for tests and the table builder)
        static double axis (const EarMetrics& m, int c)
        {
            switch (c)
            {
                case cBoom: return m.low;
                case cMud: return m.lowMid;
                case cHarsh: return m.presence;
                case cDull: return m.air;
                case cFlat: return m.punch;
                case cSpiky: return m.crest;
                case cNarrow: return m.width;
                default: return 0.0;
            }
        }

    private:
        static constexpr long long INT64_MIN_GUARD = -(1LL << 62);

        void closeBeat (bool haveRef)
        {
            auto c = clean.closeBeat(), o = out.closeBeat();
            auto rf = refOn ? ref.closeBeat() : c;
            ++reading.count;
            ++primed;
            // gating distance over the last bar of 1/16 steps
            double dRefG = 0.0, dOutG = 0.0;
            if (clean.barFull() && (! refOn || ref.barFull()))
            {
                std::array<double, EarProbe::kSteps> pc {}, pr {}, po {};
                clean.profile (pc); out.profile (po);
                if (refOn) ref.profile (pr); else pr = pc;
                int hc = 0, ho = 0;
                for (int k = 0; k < EarProbe::kSteps; ++k)
                {
                    dRefG += std::abs (pr[(size_t) k] - pc[(size_t) k]); dOutG += std::abs (po[(size_t) k] - pc[(size_t) k]);
                    hc += pc[(size_t) k] < kHoleDb ? 1 : 0; ho += po[(size_t) k] < kHoleDb ? 1 : 0;
                    // punch: how far the steps stand out from the bar (a hole counts no deeper than -30 dB)
                    c.punch += std::abs (std::max (-30.0, pc[(size_t) k])); rf.punch += std::abs (std::max (-30.0, pr[(size_t) k])); o.punch += std::abs (std::max (-30.0, po[(size_t) k]));
                }
                dRefG /= EarProbe::kSteps; dOutG /= EarProbe::kSteps;
                c.punch /= EarProbe::kSteps; rf.punch /= EarProbe::kSteps; o.punch /= EarProbe::kSteps;
                c.holes = (double) hc / EarProbe::kSteps; o.holes = (double) ho / EarProbe::kSteps;
            }
            mClean = c; mOut = o;
            const double k = first ? 1.0 : 0.6;
            first = false;
            for (int a = 0; a < kNumCurses; ++a)
            {
                const double dr = a == cGated ? dRefG : axis (rf, a) - axis (c, a);
                const double dout = a == cGated ? dOutG : axis (o, a) - axis (c, a);
                smRef[(size_t) a] += (dr - smRef[(size_t) a]) * k;
                smOut[(size_t) a] += (dout - smOut[(size_t) a]) * k;
                reading.ref[(size_t) a] = (float) smRef[(size_t) a];
                reading.out[(size_t) a] = (float) smOut[(size_t) a];
                // only a deviation the curse's way counts as the curse being there
                const double push = smRef[(size_t) a] * (a == cGated ? 1.0 : (double) kCurseSign[a]);
                const bool heard = push >= kMinDev[a];
                reading.heard[(size_t) a] = heard;
                reading.leak[(size_t) a] = heard ? (float) std::min (3.0, std::abs (smOut[(size_t) a]) / std::abs (smRef[(size_t) a])) : 0.5f;
            }
            // silence (or the first beat after a jump) is not a fair fight
            reading.valid = haveRef && primed >= 2 && c.loud > -60.0;
        }

        double sr = 48000.0;
        EarProbe clean, ref, out;
        long long lastStep = INT64_MIN_GUARD, lastBeat = INT64_MIN_GUARD;
        int primed = 0;
        bool first = true, refOn = false;
        std::array<double, kNumCurses> smRef {}, smOut {};
        EarReading reading;
        EarMetrics mClean, mOut;
    };
}
