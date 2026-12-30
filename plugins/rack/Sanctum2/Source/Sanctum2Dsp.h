#pragma once

// Sanctum 2's engine (plain C++). Input -> the six dials, in the order you put them (pPlace) -> Output -> Limit. Each dial runs the
// card you chose for it (SanctumModules*.h: the first Sanctum's cards, with their analog parts), set by Sanctum2Laws.h.
//  - A dial at 0 with its card untouched is skipped: the sound passes bit for bit.
//  - TRIM: the cards hear the sound at one level (its loudest parts at -6 dBFS), whatever the track's own level, and it goes back
//    after: a threshold or a drive means the same on a quiet recording as on a loud one.
//  - HOLD (Same Loudness): every dial comes out as loud as it went in (K-weighted), so turning it is heard as a change and not as
//    a level. A table of what each card does to the loudness (Sanctum2Levels.h) does most of it at once; a slow measurement the rest.
//  - Movement (Sanctum2Moves.h): every 32 samples the movers push their knobs, and the cards they touch are set again.
//  - A new card, another order, or the limiter's switch, fades the plugin out for 10 ms and back in.
//  - Latency: Scroll's heads (4 ms, while it is Dirt's card) and Measure's look-ahead (while it limits).

#include <cmath>
#include <algorithm>
#include <type_traits>
#include "SkSpatial.h"
#include "Sanctum2Params.h"
#include "Sanctum2Laws.h"
#include "Sanctum2Moves.h"
#include "Sanctum2Levels.h"
#include "SanctumModules.h"
#include "SanctumModules2.h"

namespace snc
{
    class Dsp
    {
    public:
        static constexpr bool kMonoAsStereo = true;
        static constexpr int kStages = kNumDials + 1;   // the six dials and the limiter
        static constexpr int kStrip = 256, kBands = 10, kRaw = 4096, kTick = 32;

        struct View
        {
            float peak[8] {};
            float peakDb = -120.0f;
            float latencyMs = 0.0f;
            int channels = 2;
            int card[kStages] {};             // as it plays now
            float on[kStages] {};             // how far each stage is in, 0..1
            float holdDb[kNumDials] {};       // what Same Loudness adds or takes
            float mod[kNumModules][4] {};     // each card's own readings
            float cut[an::Absolve::NB] {};
            float lufs = -70.0f;              // (Measure's screen)
            float before[kStages][kStrip] {}, after[kStages][kStrip] {};   // at each stage, the last five seconds or so: peaks, oldest first
            float raw[kStages][2][kRaw] {};   // Weight, Bite and Dirt: the last samples in and out, for their spectrum and wave
            int order[kNumDials] { 0, 1, 2, 3, 4, 5 };
            float move[kMovers] {}, phase[kMovers] {};   // where each mover stands, and how far round it is
            float inPeak = 0.0f, outPeak = 0.0f;
            double rate = 48000.0;
            // Listen: what came in since it was asked
            float band[kBands] {}, heardSec = 0.0f, heardPeak = 0.0f, heardRms = 0.0f, onsets = 0.0f, floorDb = -90.0f;
        };

        bool rawLevels = false;    // tests: no level kept at all (makes Sanctum2Levels.h)

        void prepare (double sr)
        {
            rate = sr > 0.0 ? sr : 48000.0;
            fall = std::pow (10.0, -1.0 / rate);
            for (int id = 1; id < kNumModules; ++id) with (id, [this] (auto& m) { m.prepare (rate); });
            strike2.prepare (rate); absolve2.prepare (rate); choir2.prepare (rate); shearP.prepare (rate);
            for (auto& e : eqx) e.prepare (rate);
            maxLat = maxLatencySamples() + 8;
            for (auto& d : dry) d.init (maxLat);
            for (auto& d : dirtDry) d.init ((int) (0.012 * rate));
            gIn.prepare (rate, 0.05); gOut.prepare (rate, 0.05); gSend.prepare (rate, 0.05); gDry.prepare (rate, 0.05);
            deltaFade.prepare (rate);
            step = 1.0 / (0.03 * rate); swapStep = 1.0 / (0.01 * rate);
            refUp = an::onePoleCoef (0.004, rate); refDown = an::onePoleCoef (14.0, rate); refQuick = an::onePoleCoef (0.08, rate); winLen = (int) (0.4 * rate);
            for (auto& h : hold) h.prepare (rate);
            bin = std::max (64, (int) (rate * 0.02));
            for (int b = 0; b < kBands; ++b) lb[b].set (an::Svf::bandpass, 50.0 * std::pow (2.0, b * 0.9), 1.1, 0.0, rate, false);
            shortC = an::onePoleCoef (0.004, rate); longC = an::onePoleCoef (0.12, rate); lufsC = an::onePoleCoef (1.0, rate);
            kl.prepare (rate);
            for (int s = 0; s < kStages; ++s) attach (cards[s]);
            haveParams = false;
            reset();
        }
        void reset()
        {
            for (int id = 1; id < kNumModules; ++id) with (id, [] (auto& m) { m.reset(); });
            strike2.reset(); absolve2.reset(); choir2.reset(); shearP.reset();
            for (auto& e : eqx) e.reset();
            for (auto& d : dry) d.clear();
            for (auto& d : dirtDry) d.clear();
            for (auto& h : hold) h.reset();
            for (auto& p : pk) p = 0.0;
            held = heldIn = 0.0; ref = kRef; swapGain = 1.0; settle = (int) rate; winAt = winN = 0; std::fill (winMax, winMax + kWin, 0.0); ms = 0.0; kl.reset();
            if (swapState != 0) { std::copy (pending, pending + kStages, cards); std::copy (orderNext, orderNext + kNumDials, order); swapState = 0; }
            for (int s = 0; s < kStages; ++s) eng[s] = engT[s];
            for (int s = 0; s < kStages; ++s) { std::fill (before[s], before[s] + kStrip, 0.0f); std::fill (after[s], after[s] + kStrip, 0.0f); bA[s] = bB[s] = 0.0; for (auto& q : raw[s]) std::fill (q, q + kRaw, 0.0f); }
            head = binN = rawAt = 0; tick = 0; env = 0.0;
            for (int s = 0; s < kMovers; ++s) { turn[s] = 0.0; move[s] = 0.0f; follow[s] = 0.0; }
            listenReset();
        }
        void regenerate (unsigned int s) { bench.birth.seed = an::hash32 (s ^ 0x5a17u); bench.birth.spread = 0.01; bench.birth.drift = 1.0; if (haveParams) push (false); }
        void setOutput (sk::OutMode, double) {}
        void command (int c) { if (c == 1) { listenReset(); listening = true; } else if (c == 2) listening = false; }
        int getLatencySamples() const { return latencyNow; }
        int maxLatencySamples() const { return (int) std::ceil (0.012 * rate); }

        void setParams (const float* v)
        {
            const bool first = ! haveParams;
            if (! first && std::equal (v, v + kNumParams, prm)) return;
            bool turned = false;
            if (! first) for (int i = pDial0; i < pPlace0 && ! turned; ++i) if (i != pDelta && i != pWhat && v[i] != prm[i]) turned = true;
            std::copy (v, v + kNumParams, prm);
            haveParams = true;
            moving = mv::apply (prm, move, cur); route();
            int want[kStages];
            for (int d = 0; d < kNumDials; ++d) want[d] = pick (d, v[pCard0 + d]);
            want[kNumDials] = v[pLimit] > 0.5f ? pick (kNumDials, v[pLimCard]) : (int) mEmpty;
            int line[kNumDials];
            chainOrder (prm, line);
            if (first) { std::copy (want, want + kStages, cards); std::copy (line, line + kNumDials, order); std::copy (line, line + kNumDials, orderNext); for (int s = 0; s < kStages; ++s) attach (cards[s]); }
            else if (! std::equal (want, want + kStages, swapState == 0 ? cards : pending) || ! std::equal (line, line + kNumDials, orderNext)) { std::copy (want, want + kStages, pending); std::copy (line, line + kNumDials, orderNext); swapState = 1; }
            if (turned) for (auto& h : hold) h.hurry();
            push (first);
            if (first) { for (int s = 0; s < kStages; ++s) eng[s] = engT[s]; }
        }

        void setTransport (double tempo, double at, bool playing)
        {
            bpm = tempo > 1.0 ? tempo : 120.0;
            if (playing && ! plays) for (auto& t : turn) t = 0.0;   // a free mover starts its round where the playback starts
            plays = playing; ppq = at;
        }

        inline void processMulti (const double* in, int numIn, double* out)
        {
            const int n = std::min (numIn, 8);
            an::Frame f;
            f.n = std::max (1, n);
            if (--tick <= 0) { tick = kTick; moveOn(); }
            const double gi = gIn.next(), go = gOut.next();
            double top = 0.0;
            for (int c = 0; c < 8; ++c) { f.x[c] = c < n ? in[c] * gi : 0.0; if (c < n && f.use (c)) top = std::max (top, std::abs (f.x[c])); }
            // TRIM: where the loudest parts stand
            if (top > 1.0e-4)   // (silence leaves it where it was)
            {
                winMax[winAt] = std::max (winMax[winAt], top);
                if (++winN >= winLen) { winN = 0; winAt = (winAt + 1) % kWin; winMax[winAt] = 0.0; }
                double w = 0.0; for (double q : winMax) w = std::max (w, q);
                const bool early = settle > 0; if (early) --settle;   // the first second of sound finds the level quickly
                ref += (w > ref ? refUp : early ? refQuick : refDown) * (w - ref);
            }
            const double tr = std::clamp (kRef / std::max (1.0e-6, ref), 0.06, 16.0);
            env = std::max (env, top * tr);
            { const double t = top / std::max (1.0e-9, gi); heldIn = t > heldIn ? t : heldIn * fall; }
            if (listening) listen (f);

            for (int d : order) stage (d, f, tr);

            if (swapState == 1)
            {
                swapGain -= swapStep;
                if (swapGain <= 0.0) { swapGain = 0.0; rewire(); swapState = 2; }
            }
            else if (swapState == 2) { swapGain += swapStep; if (swapGain >= 1.0) { swapGain = 1.0; swapState = 0; } }
            const double sg = swapGain * swapGain * (3.0 - 2.0 * swapGain);

            for (int c = 0; c < n; ++c) f.x[c] *= go;
            const int lim = cards[kNumDials];
            note (kNumDials, 0, f);
            if (lim == mSeal) seal.process (f); else if (lim == mMeasure) measure.process (f);
            note (kNumDials, 1, f);
            const double dmx = deltaFade.next();
            double a1 = 0.0;
            for (int c = 0; c < 8; ++c)
            {
                double y = 0.0;
                if (c < n)
                {
                    dry[c].push (in[c]);
                    const double d = dry[c].readInt (latencyNow);
                    y = f.x[c];
                    if (dmx > 0.0) y -= dmx * d;
                    y *= sg;
                    if (! std::isfinite (y)) y = 0.0;
                    if (f.use (c)) a1 = std::max (a1, std::abs (y));
                }
                out[c] = y;
                const double a = std::abs (y);
                pk[c] = a > pk[c] ? a : pk[c] * fall;
            }
            held = a1 > held ? a1 : held * fall;
            { double l, r; an_fold (f, l, r); ms += lufsC * (kl.power (l, r) - ms); }
            rawAt = (rawAt + 1) & (kRaw - 1);
            if (++binN >= bin) { binN = 0; for (int s = 0; s < kStages; ++s) { before[s][head] = (float) bB[s]; after[s][head] = (float) bA[s]; bA[s] = bB[s] = 0.0; } head = (head + 1) % kStrip; }
            chans = n;
        }
        void process (double inL, double inR, double* out) { const double i2[2] = { inL, inR }; processMulti (i2, 2, out); }

        void fillView (View& v) const
        {
            for (int c = 0; c < 8; ++c) v.peak[c] = (float) std::min (1.0, pk[c]);
            v.peakDb = held > 1.0e-6 ? (float) (20.0 * std::log10 (held)) : -120.0f;
            v.latencyMs = (float) (1000.0 * latencyNow / rate);
            v.channels = chans;
            v.lufs = (float) std::max (-70.0, -0.691 + 10.0 * std::log10 (ms + 1.0e-12));
            for (int s = 0; s < kStages; ++s) { v.card[s] = cards[s]; v.on[s] = (float) eng[s]; }
            for (int d = 0; d < kNumDials; ++d) v.holdDb[d] = (float) an::linToDb (hold[d].g);
            for (int s = 0; s < kStages; ++s) for (int i = 0; i < kStrip; ++i) { v.before[s][i] = before[s][(head + i) % kStrip]; v.after[s][i] = after[s][(head + i) % kStrip]; }
            if (++viewN % 4 == 0)   // (about thirty times a second: it is the bigger half)
                for (int s : { (int) dWeight, (int) dBite, (int) dDirt }) for (int k = 0; k < 2; ++k)
                { std::copy (raw[s][k] + rawAt, raw[s][k] + kRaw, v.raw[s][k]); std::copy (raw[s][k], raw[s][k] + rawAt, v.raw[s][k] + kRaw - rawAt); }
            std::copy (order, order + kNumDials, v.order);
            for (int s = 0; s < kMovers; ++s) { v.move[s] = move[s]; v.phase[s] = (float) shown[s]; }
            v.inPeak = (float) heldIn; v.outPeak = (float) held; v.rate = rate;
            auto put = [&v] (int id, double a, double b = 0.0, double c = 0.0, double d = 0.0)
            { v.mod[id][0] = (float) a; v.mod[id][1] = (float) b; v.mod[id][2] = (float) c; v.mod[id][3] = (float) d; };
            for (int s = 0; s < kStages; ++s)
            {
                if (eng[s] <= 0.0) { put (cards[s], 0.0); continue; }
                switch (cards[s])
                {
                    case mVeil: put (mVeil, veil.meterHeat(), veil.meterGhost()); break;
                    case mLitany: put (mLitany, litany.meterSwing()); break;
                    case mHush: put (mHush, hush.meterCutDb()); break;
                    case mBinding: put (mBinding, binding.meterGrDb()); break;
                    case mBrand: put (mBrand, brand.meterHeat(), brand.meterHunger()); break;
                    case mUndertow: put (mUndertow, undertow.meterDb(), undertow.meterSub()); break;
                    case mApse: put (mApse, apse.meterLevel(), apse.meterGhost()); break;
                    case mMeasure: put (mMeasure, measure.grDb()); break;
                    case mVigil: put (mVigil, vigil.meterOpen()); break;
                    case mSeal: put (mSeal, seal.meterGrDb(), seal.meterWax()); break;
                    case mStrike: put (mStrike, strike.meterFlash(), strike.meterGainDb()); break;
                    case mChoir: put (mChoir, choir.meterVoice (0), choir.meterVoice (1), choir.meterVoice (2), choir.meterVoice (3)); break;
                    case mEchoes: put (mEchoes, echoes.meterLevel(), echoes.meterReel()); break;
                    case mGilding: put (mGilding, gilding.meterHeat(), gilding.meterSwing()); break;
                    case mShackle: put (mShackle, shackle.meterGrDb()); break;
                    case mCovenant: put (mCovenant, covenant.meterGrDb(), covenant.meterMidDb(), covenant.meterSideDb()); break;
                    case mScroll: put (mScroll, scroll.meterReel(), scroll.meterLevel(), scroll.meterDrop()); break;
                    case mShear: put (mShear, shear.meterIn(), shear.meterClip(), shear.meterOut()); break;
                    case mWings: put (mWings, wings.meterCorr(), wings.meterFlap()); break;
                    case mAbsolve: put (mAbsolve, absolve.work()); break;
                    case mPilgrim: put (mPilgrim, pilgrim.meterDistance(), pilgrim.meterSide()); break;
                    case mFlagellant: put (mFlagellant, flagellant.meterGrDb(), flagellant.meterGuilt(), flagellant.meterCandle(), flagellant.meterConfessing() ? 1.0 : 0.0); break;
                    default: break;
                }
            }
            for (int i = 0; i < an::Absolve::NB; ++i) v.cut[i] = (float) absolve.meterCut (i);
            const double hn = std::max (1.0, heard);
            for (int b = 0; b < kBands; ++b) v.band[b] = (float) (10.0 * std::log10 (lbE[b] / hn + 1.0e-12));
            v.heardSec = (float) (heard / rate); v.heardPeak = (float) hPeak; v.heardRms = (float) std::sqrt (hSum / hn); v.onsets = (float) (onsetN / std::max (0.5, heard / rate));
            v.floorDb = (float) an::linToDb (hFloor);
        }
        double stageOn (int s) const { return eng[s]; }

    private:
        static constexpr double kRef = 0.5;

        static void an_fold (const an::Frame& f, double& l, double& r)
        {
            if (f.n == 1) { l = r = f.x[0]; return; }
            l = f.x[0]; r = f.x[1];
            if (f.n >= 6) { l += 0.7 * f.x[2] + f.x[4] + (f.n > 6 ? f.x[6] : 0.0); r += 0.7 * f.x[2] + f.x[5] + (f.n > 7 ? f.x[7] : 0.0); }
        }
        struct Loud
        {
            an::Svf shelf, hp;
            void prepare (double r) { shelf.set (an::Svf::highShelf, 1681.0, 0.71, 4.0, r, false); hp.set (an::Svf::highpass, 38.0, 0.5, 0.0, r, false); reset(); }
            void reset() { shelf.reset(); hp.reset(); }
            double power (const an::Frame& f)
            {
                double s = 0.0;
                if (f.n == 1) { const double y = hp.process (shelf.process (f.x[0], 0), 0); return 2.0 * y * y; }
                for (int c = 0; c < f.n; ++c) if (f.use (c)) { const double y = hp.process (shelf.process (f.x[c], c), c); s += y * y; }
                return s;
            }
            double power (double l, double r) { const double a = hp.process (shelf.process (l, 0), 0), b = hp.process (shelf.process (r, 1), 1); return a * a + b * b; }
        };
        // Same Loudness, for one dial
        struct Hold
        {
            Loud kd, kw;
            double ed = 1.0, ew = 1.0, now = 0.0, top = 0.0, slow = 1.0e-5, quick = 1.0e-4, nowC = 1.0e-3, topC = 1.0e-5, g = 1.0, gC = 1.0e-3, prior = 1.0, priorT = 1.0;
            int fast = 0, fastN = 24000, k = 0;
            void prepare (double r)
            {
                kd.prepare (r); kw.prepare (r);
                slow = an::onePoleCoef (1.6, r); quick = an::onePoleCoef (0.3, r); nowC = an::onePoleCoef (0.05, r); topC = an::onePoleCoef (6.0, r); gC = an::onePoleCoef (0.06, r); pkRel = std::exp (-1.0 / (1.5 * r)); capUp = an::onePoleCoef (0.08, r);
                fastN = (int) (0.6 * r); reset();
            }
            void reset() { kd.reset(); kw.reset(); start(); g = prior = priorT; }
            void start() { ed = ew = 0.004; now = top = 0.0; fast = fastN; corr = 1.0; pkD = 0.0; cap = 1.0; }
            void hurry() { fast = fastN; }
            double corr = 1.0;
            double pkD = 0.0, cap = 1.0, pkRel = 0.9999, capUp = 1.0e-4;
            // room: how far the dial may throw a peak past the tallest it was given in the last moments
            double next (const an::Frame& d, const an::Frame& w, bool same, bool raw, double room)
            {
                double td = 0.0, tw = 0.0;
                for (int c = 0; c < d.n; ++c) if (d.use (c)) { td = std::max (td, std::abs (d.x[c])); tw = std::max (tw, std::abs (w.x[c])); }
                pkD = td > pkD ? td : pkD * pkRel;
                prior += gC * (priorT - prior);
                const double pd = kd.power (d), pw = kw.power (w) * prior * prior;
                now += nowC * (pd - now);
                top = now > top ? now : top + topC * (now - top);
                if (now > 1.0e-7 && now > top * 3.0e-4)   // not in silence: a tail keeps its level
                {
                    const double c = fast > 0 ? quick : slow;
                    if (fast > 0) --fast;
                    ed += c * (pd - ed); ew += c * (pw - ew);
                }
                if (--k <= 0) { k = 16; corr = std::clamp (std::sqrt ((ed + 1.0e-9) / (ew + 1.0e-9)), 0.03, 16.0); }
                const double t = raw ? 1.0 : same ? prior * corr : std::max (1.0, prior);
                g += gC * (t - g);
                if (raw) return g;
                tw *= g;
                const double want = tw > room * pkD + 1.0e-4 ? room * pkD / tw : 1.0;
                cap = want < cap ? want : cap + capUp * (1.0 - cap);
                return g * cap;
            }
        };

        template <class F> void with (int id, F&& fn)
        {
            switch (id)
            {
                case mVeil: fn (veil); break;         case mLitany: fn (litany); break;     case mHush: fn (hush); break;
                case mBinding: fn (binding); break;   case mBrand: fn (brand); break;       case mUndertow: fn (undertow); break;
                case mApse: fn (apse); break;         case mMeasure: fn (measure); break;   case mVigil: fn (vigil); break;
                case mSeal: fn (seal); break;         case mStrike: fn (strike); break;     case mChoir: fn (choir); break;
                case mEchoes: fn (echoes); break;     case mGilding: fn (gilding); break;   case mShackle: fn (shackle); break;
                case mCovenant: fn (covenant); break; case mScroll: fn (scroll); break;     case mShear: fn (shear); break;
                case mWings: fn (wings); break;       case mAbsolve: fn (absolve); break;   case mPilgrim: fn (pilgrim); break;
                case mFlagellant: fn (flagellant); break;
                default: break;
            }
        }
        static int pick (int stage, float v) { const auto& c = cardsOf (stage); return c[(size_t) std::clamp ((int) std::lround (v), 0, (int) c.size() - 1)]; }
        void attach (int id) { with (id, [this] (auto& m) { m.attach (&bench); }); strike2.attach (&bench); absolve2.attach (&bench); choir2.attach (&bench); shearP.attach (&bench); for (auto& e : eqx) e.attach (&bench); }
        an::Litany* eqOf (int d) { return d == dWeight ? &eqx[0] : d == dBite ? &eqx[1] : d == dClose ? &eqx[2] : nullptr; }

        void restart (int d)   // a dial that comes in starts clean
        {
            with (cards[d], [] (auto& m) { m.reset(); });
            if (d == dPunch) { strike2.reset(); shearP.reset(); }
            if (d == dBite) absolve2.reset();
            if (d == dSpace) choir2.reset();
            if (auto* e = eqOf (d)) e->reset();
            hold[d].reset();
            pushDial (d, true);
        }

        void stage (int d, an::Frame& f, double tr)
        {
            const int id = cards[d];
            double& e = eng[d];
            const double t = engT[d];
            const bool delayed = id == mScroll;
            an::Frame x = f;
            const auto tell = [&] { note (d, 0, x); note (d, 1, f); };
            if (delayed) { const int L = scroll.latency(); for (int c = 0; c < f.n; ++c) { dirtDry[c].push (f.x[c]); x.x[c] = dirtDry[c].readInt (L); } }
            if (e <= 0.0 && t <= 0.0) { f = x; tell(); return; }
            if (e <= 0.0) restart (d);
            e = e < t ? std::min (t, e + step) : std::max (t, e - step);
            an::Frame w = f;
            for (int c = 0; c < f.n; ++c) w.x[c] *= tr;
            const Aux& a = aux[d];
            if (id == mApse)
            {
                an::Frame room;
                apse.process (w, room);
                const double s = gSend.next(), k = gDry.next();
                for (int c = 0; c < w.n; ++c) if (w.use (c)) w.x[c] = k * w.x[c] + s * room.x[c];
            }
            else with (id, [&w] (auto& m) { if constexpr (! std::is_same_v<std::decay_t<decltype (m)>, an::Apse>) m.process (w); });
            if (a.twice && id == mStrike) strike2.process (w);
            if (a.twice && id == mAbsolve) absolve2.process (w);
            if (a.twice && id == mChoir) choir2.process (w);
            if (a.strike) strike2.process (w);
            if (a.shear) shearP.process (w);
            if (a.eq) if (auto* q = eqOf (d)) q->process (w);
            const double back = 1.0 / tr;
            for (int c = 0; c < w.n; ++c) w.x[c] = std::isfinite (w.x[c]) ? w.x[c] * back : 0.0;
            const double g = hold[d].next (x, w, prm[pSame] > 0.5f, rawLevels, d == dPunch ? 2.2 : 1.5);
            const double m = e * e * (3.0 - 2.0 * e);
            for (int c = 0; c < f.n; ++c) f.x[c] = f.use (c) ? x.x[c] + m * (g * w.x[c] - x.x[c]) : x.x[c];
            tell();
        }

        // what a stage was given and what it made of it, for the window
        void note (int s, int side, const an::Frame& f)
        {
            double top = 0.0, sum = 0.0;
            for (int c = 0; c < f.n; ++c) if (f.use (c)) { top = std::max (top, std::abs (f.x[c])); if (c < 3) sum += f.x[c]; }
            auto& b = side == 0 ? bB[s] : bA[s];
            b = std::max (b, top);
            if (s == dWeight || s == dBite || s == dDirt) raw[s][side][rawAt] = (float) (f.n == 1 ? sum : 0.5 * sum);
        }

        // Movement: which stage each moved knob belongs to
        void route()
        {
            std::fill (touched, touched + kNumDials, false); touchedOut = false;
            if (! moving) return;
            for (int s = 0; s < kMovers; ++s) for (int r = 0; r < kRoutes; ++r)
            {
                const int to = (int) std::lround (prm[moveParam (s, mvTo0 + r)]) - 1;
                if (mv::kindOf (prm, s) == kNothing || ! movable (to) || prm[moveParam (s, mvAmt0 + r)] == 0.0f) continue;
                if (to < kNumDials) touched[to] = true;
                else if (to == pOutput) touchedOut = true;
                else for (int d = 0; d < kNumDials; ++d) { const auto g = moduleRange (pick (d, prm[pCard0 + d])); if ((to > g.first && to <= g.last) || to == g.twist) touched[d] = true; }
            }
        }
        void moveOn()
        {
            const double dt = kTick / rate;
            const double level = std::clamp (1.0 + 20.0 * std::log10 (std::max (1.0e-6, 2.0 * env)) / 36.0, 0.0, 1.0);   // 0 is 36 dB under its loudest
            env = 0.0;
            for (int s = 0; s < kMovers; ++s)
            {
                const float* q = prm + moveParam (s, 0);
                const int kind = (int) std::lround (q[mvKind]);
                if (kind == kNothing) { move[s] = 0.0f; continue; }
                if (kind == kFollow)
                {
                    const double ms1 = level > follow[s] ? q[mvRise] : q[mvFall];
                    follow[s] += (1.0 - std::exp (-dt / (0.001 * ms1))) * (level - follow[s]);
                    move[s] = (float) follow[s]; shown[s] = follow[s];
                    continue;
                }
                const double beats = kSyncBeats[std::clamp ((int) std::lround (q[mvSync]), 0, 12)];
                turn[s] += beats > 0.0 ? dt * bpm / 60.0 / beats : dt * q[mvRate];
                const double at = beats > 0.0 && plays ? ppq / beats : turn[s];
                const double whole = std::floor (at), ph = at - whole;
                shown[s] = ph;
                const float to = kind == kDraw ? mv::drawn (prm, s, ph) : mv::wave ((int) std::lround (q[mvShape]), ph, (unsigned int) (long long) whole, s);
                move[s] += (float) (1.0 - std::exp (-dt / 0.003)) * (to - move[s]);   // (a jump takes 3 ms, so a square does not click)
            }
            ppq += plays ? dt * bpm / 60.0 : 0.0;
            if (! moving) return;
            mv::apply (prm, move, cur);
            if (touchedOut) gOut.t = an::dbToLin (cur[pOutput]);
            for (int d = 0; d < kNumDials; ++d) if (touched[d]) pushDial (d, false);
        }

        void rewire()
        {
            for (int s = 0; s < kStages; ++s)
            {
                if (cards[s] == pending[s]) continue;
                cards[s] = pending[s];
                attach (cards[s]);
                if (s < kNumDials) { eng[s] = 0.0; }
                else with (cards[s], [] (auto& m) { m.reset(); });
            }
            std::copy (orderNext, orderNext + kNumDials, order);
            for (auto& d : dirtDry) d.clear();
            push (true);
        }

        void push (bool snapNow)
        {
            gIn.t = an::dbToLin (prm[pInput]); gOut.t = an::dbToLin (cur[pOutput]);
            deltaFade.set (prm[pDelta] > 0.5f);
            if (snapNow) { gIn.snap (gIn.t); gOut.snap (gOut.t); deltaFade.snap(); }
            for (int d = 0; d < kNumDials; ++d) pushDial (d, false);
            const float* v = prm;
            auto on = [v] (int i) { return v[i] > 0.5f; };
            if (cards[kNumDials] == mSeal) seal.set ({ on (seIn), v[seGain], v[seCeil], v[seRel], v[seWax] }, snapNow);
            if (cards[kNumDials] == mMeasure) measure.set ({ on (lmIn), (int) std::lround (v[lmTarget]), v[lmGain], v[lmCeil], v[lmRel], v[lmLook], on (lmTp), false, v[lmIron] }, snapNow);
            eng[kNumDials] = engT[kNumDials] = cards[kNumDials] != mEmpty ? 1.0 : 0.0;
            latencyNow = std::min (maxLat - 4, (cards[dDirt] == mScroll ? scroll.latency() : 0) + (cards[kNumDials] == mMeasure ? measure.latency() : 0));
        }

        void pushDial (int d, bool snapNow)
        {
            const int id = cards[d];
            const float x = cur[pDial0 + d] / 100.0f;
            float* v = eff;
            const auto rg = moduleRange (id);
            for (int i = rg.first; i <= rg.last; ++i) v[i] = cur[i];
            if (rg.twist >= 0) v[rg.twist] = cur[rg.twist];
            const bool in = cur[rg.first] > 0.5f;
            const double t = ! in ? 0.0 : handSet (id, cur) || (moving && touched[d]) ? 1.0 : std::min (1.0, (double) std::abs (x) / 0.06);
            if (t <= 0.0 && ! snapNow) { engT[d] = 0.0; return; }   // on its way out: the card keeps its settings while it fades
            engT[d] = t;
            aux[d] = law (id, x, v);
            const Aux& a = aux[d];
            // the level this card is known to cost or add
            {
                const float p = (x + 1.0f) * 4.0f;
                const int i = std::clamp ((int) p, 0, 7);
                const float db = kLevel[id][i] + (p - (float) i) * (kLevel[id][i + 1] - kLevel[id][i]);
                hold[d].priorT = an::dbToLin (-db);
                if (snapNow) hold[d].prior = hold[d].g = hold[d].priorT;
            }
            auto on = [v] (int i) { return v[i] > 0.5f; };
            auto ch = [v] (int i) { return (int) std::lround (v[i]); };
            const bool s = snapNow;
            switch (id)
            {
                case mVeil:     veil.set ({ true, v[vlHp], v[vlLp], ch (vlSlope), v[vlDrive], v[vlHaunt] }, s); break;
                case mLitany:   litany.set ({ true, v[eqHg], v[eqHf], v[eqPg], v[eqPf], v[eqBg], v[eqBf], v[eqLg], v[eqLf], ch (eqShape) == 1, v[eqSwing] }, s); break;
                case mHush:     hush.set ({ true, v[hsFreq], v[hsAmt], on (hsAuto), on (hsListen), v[hsMercy] }, s); break;
                case mBinding:  binding.set ({ true, ch (cpChar), v[cpThr], v[cpRatio], v[cpAtt], v[cpRel], v[cpMake], on (cpAuto), on (cpSchp), v[cpTremble] }, s); break;
                case mBrand:    brand.set ({ true, ch (brType), v[brDrive], v[brTone], v[brMix], on (brAuto), v[brHunger] }, s); break;
                case mUndertow: undertow.set ({ true, v[unWeight], v[unTune], v[unRoom], v[unPull] }, s); break;
                case mApse:     apse.set ({ true, ch (rvRoom), v[rvSize], v[rvDecay], v[rvPre], v[rvMix], on (rvDuck), on (rvFreeze), v[rvSeance] }, s);
                                gSend.t = a.send; gDry.t = a.dry; if (s) { gSend.snap (a.send); gDry.snap (a.dry); } break;
                case mVigil:    vigil.set ({ true, v[vgThr], v[vgRange], v[vgRel], v[vgDarken], v[vgKey] }, s); break;
                case mStrike:   strike.set ({ true, v[stAttack], v[stSustain], v[stSpeed], v[stAnvil], v[stTune] }, s);
                                strike2.set ({ true, v[stAttack], v[stSustain], v[stSpeed], 0.0, v[stTune] }, s); break;
                case mChoir:    choir.set ({ true, ch (chVoices) + 1, v[chRate], v[chDepth], v[chWidth], v[chAge], v[chMix] }, s);
                                choir2.set ({ true, ch (chVoices) + 1, v[chRate] * 0.71, v[chDepth], v[chWidth], v[chAge], v[chMix] * 0.6 }, s); break;
                case mEchoes:   echoes.set ({ true, v[ecTime], v[ecFb], v[ecTone], v[ecWear], v[ecScatter], on (ecPing), v[ecMix] }, s); break;
                case mGilding:  gilding.set ({ true, v[gdLowBoost], v[gdLowAtten], ch (gdLowFreq), v[gdHighBoost], ch (gdHighFreq), v[gdHighAtten] }, s); break;
                case mShackle:  shackle.set ({ true, v[shSqueeze], ch (shSpeed), v[shStrain], v[shRattle], v[shMix] }, s); break;
                case mCovenant: covenant.set ({ true, v[cvThr], ch (cvRatio), ch (cvAttack), ch (cvRelease), v[cvMix], on (cvOath) }, s); break;
                case mScroll:   scroll.set ({ true, v[scDrive], v[scWow], v[scFlutter], v[scBump], v[scHiss], ch (scSpeed), v[scAge] }, s); break;
                case mShear:    shear.set ({ true, ch (srType), v[srInput], v[srCeil], v[srOutput], v[srShatter] }, s); break;
                case mWings:    wings.set ({ true, v[wgWidth], v[wgBass], v[wgFlap], v[wgRate], on (wgMono), a.spread }, s); break;
                case mAbsolve:  absolve.set ({ true, v[abDepth], ch (abFocus), v[abSpeed], v[abSharp], a.push }, s); absolve2.set ({ true, v[abDepth] * 0.7, ch (abFocus), v[abSpeed], v[abSharp], a.push }, s); break;
                case mPilgrim:  pilgrim.set ({ true, v[pgDistance], v[pgAir], v[pgWander], v[pgSide] }, s); break;
                case mFlagellant: flagellant.set ({ true, v[flVow], v[flPenance], v[flOmen], v[flAbsolution], v[flTithe], v[flCommunion], v[flVeil],
                                                    ch (flVoice), ch (flHeresy), on (flSacrifice), on (flConfession) }, s); break;
                default: break;
            }
            if (a.strike) strike2.set ({ true, a.attack, a.sustain, 8.0, 0.0, 220.0 }, s);
            if (a.shear) shearP.set ({ true, 0, 0.0, a.clip, 0.0, 0.0 }, s);
            if (auto* q = eqOf (d)) if (a.eq) q->set ({ true, a.hg, a.hf, a.pg, a.pf, a.bg, a.bf, a.lg, a.lf, false, 0.0 }, s);
        }

        // ---- Listen: bands, hits, level and floor of what comes in, from the moment it is asked
        void listenReset() { for (auto& q : lbE) q = 0.0; for (auto& q : lb) q.reset(); heard = hPeak = hSum = onsetN = shortE = longE = 0.0; hFloor = 1.0; wait = 0; listening = false; }
        void listen (const an::Frame& f)
        {
            double l, r;
            an_fold (f, l, r);
            const double x = 0.5 * (l + r), a = std::abs (x);
            shortE += shortC * (a - shortE); longE += longC * (a - longE);
            if (a < 3.0e-4 && longE < 3.0e-4) return;   // silence does not count
            heard += 1.0; hPeak = std::max (hPeak, a); hSum += x * x;
            hFloor = std::min (hFloor * (1.0 + 0.2 / rate), std::max (1.0e-5, longE));
            if (wait > 0) --wait; else if (shortE > 3.0 * longE && shortE > 0.02 * hPeak) { onsetN += 1.0; wait = (int) (0.08 * rate); }
            for (int b = 0; b < kBands; ++b) { const double q = lb[b].process (x, 0); lbE[b] += q * q; }
        }

        double rate = 48000.0, fall = 0.9999, step = 0.001, swapStep = 0.002, swapGain = 1.0;
        static constexpr int kWin = 10;
        double winMax[kWin] {}; int winAt = 0, winN = 0, winLen = 19200;
        double pk[8] {}, held = 0.0, ref = kRef, refUp = 0.001, refDown = 1.0e-6, refQuick = 1.0e-4, ms = 0.0, lufsC = 1.0e-5;
        int chans = 2, swapState = 0, settle = 0, maxLat = 600, latencyNow = 0;
        float prm[kNumParams] {}, cur[kNumParams] {}, eff[kNumParams] {};   // as set, with the movers' push, and with the dials' laws
        bool haveParams = false;
        int cards[kStages] { mUndertow, mLitany, mStrike, mBrand, mShackle, mApse, mEmpty }, pending[kStages] {};
        double eng[kStages] {}, engT[kStages] {};
        Aux aux[kNumDials];
        Hold hold[kNumDials];
        Loud kl;
        an::Bench bench;
        an::Veil veil; an::Litany litany; an::Hush hush; an::Binding binding; an::Brand brand; an::Undertow undertow;
        an::Apse apse; an::Measure measure; an::Vigil vigil; an::Seal seal; an::Strike strike, strike2; an::Choir choir, choir2; an::Echoes echoes;
        an::Gilding gilding; an::Shackle shackle; an::Covenant covenant; an::Scroll scroll; an::Shear shear, shearP; an::Wings wings;
        an::Absolve absolve, absolve2; an::Pilgrim pilgrim; an::Flagellant flagellant; an::Litany eqx[3];
        an::Line dry[8], dirtDry[8];
        an::Glide gIn, gOut, gSend, gDry;
        an::InFade deltaFade;
        float before[kStages][kStrip] {}, after[kStages][kStrip] {}, raw[kStages][2][kRaw] {};
        int head = 0, binN = 0, bin = 960, rawAt = 0;
        mutable unsigned int viewN = 0;
        double bA[kStages] {}, bB[kStages] {}, heldIn = 0.0;
        int order[kNumDials] { 0, 1, 2, 3, 4, 5 }, orderNext[kNumDials] { 0, 1, 2, 3, 4, 5 };
        // Movement
        bool moving = false, touched[kNumDials] {}, touchedOut = false, plays = false;
        int tick = 0;
        float move[kMovers] {};
        double turn[kMovers] {}, follow[kMovers] {}, shown[kMovers] {}, env = 0.0, bpm = 120.0, ppq = 0.0;
        bool listening = false;
        an::Svf lb[kBands];
        double lbE[kBands] {}, heard = 0.0, hPeak = 0.0, hSum = 0.0, onsetN = 0.0, shortE = 0.0, longE = 0.0, shortC = 0.01, longC = 0.001, hFloor = 1.0;
        int wait = 0;
    };
}
