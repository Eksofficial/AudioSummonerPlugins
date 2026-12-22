#pragma once

// Sanctum 0.4: the rack. Eight bays, any card in any bay (slot1..slot8; a card sits in one bay only, the lowest wins).
// Input -> Bays I to VI -> Bay VIII -> Output, in order. The Side Chapel (Bay VII) runs beside them: it hears the chain
// after Bay III and comes back before Bay VIII, as much as Blend says. A reverb there is a send; any other card there
// works in parallel (a parallel compressor, a parallel tape). Then MATCH and DELTA, both against the dry input, delayed
// to line up.
//
// When the cards change, the rack fades out over 10 ms, rewires (a card that comes in starts clean) and fades back in,
// so a swap never clicks.
//
// The frame: every bay has a Bench (SanctumModules.h): the rack's birth (the kit's seed for this instance, turned by
// Moon; how far the parts stray, by Age; how far a long session has worn them) and its power rail. A card that works
// hard, or plays loud, draws current: its rail sags, and its neighbours' a little, so the order of the cards changes how
// they sound, as it does in a real 500-series frame.
//
// Latency: the serial bays' (Scroll's heads, Measure's look-ahead), plus whatever lines the Side Chapel up with the
// chain (a Measure in the Side Chapel loses its look-ahead).

#include <cmath>
#include <algorithm>
#include <type_traits>
#include "SkSpatial.h"
#include "SkMeter.h"
#include "SanctumParams.h"
#include "SanctumModules.h"
#include "SanctumModules2.h"

namespace snc
{
    class Dsp
    {
    public:
        static constexpr bool kMonoAsStereo = true;    // a mono track comes in as a pair (SkProcessor.h): the right side was silent
        static constexpr int kBays = 8, kChapel = 6, kTapAfter = 2;

        struct View
        {
            float peak[8] {};       // per output channel, 0..1, falls 20 dB a second
            float rmsDb = -120.0f;  // the front pair, about 300 ms
            float peakDb = -120.0f; // the front pair's held peak
            float grDb = 0.0f;      // Binding's gain reduction (positive dB)
            float underDb = 0.0f;   // what Undertow does to the lows (dB, negative = held back)
            float veilHeat = 0.0f;  // how much Veil's drive adds (0..about 0.3)
            float matchDb = 0.0f;   // MATCH's gain (dB, -inf..+12; 0.15: both ways)
            float hushDb = 0.0f;    // what Hush takes off the top (positive dB)
            float brandHeat = 0.0f; // how much Brand adds (0..about 0.3)
            float apseLevel = 0.0f; // how much the room rings (linear)
            float lufs = -70.0f;    // short-term loudness of the output, LUFS
            float target = -18.0f;  // Measure's Target, LUFS
            float limDb = 0.0f;     // Measure's limiter gain reduction (positive dB)
            float latencyMs = 0.0f;
            int channels = 2;
            // 0.4
            int slot[8] {};                   // the card in each bay (ModuleId), as it plays now
            float mod[kNumModules][4] {};     // each card's own readings (see fillView)
            float cut[an::Absolve::NB] {};    // Absolve: the cut at each band, dB
            float sag[8] {};                  // each bay's rail: how far it has dipped, 0..1
            float wear = 0.0f;                // 0..1: how far this session has worn the parts
        };

        void prepare (double sr)
        {
            rate = sr > 0.0 ? sr : 48000.0;
            fall = std::pow (10.0, -20.0 / 20.0 / rate);       // 20 dB a second
            rmsC = 1.0 - std::exp (-1.0 / (0.3 * rate));
            for (int id = 1; id < kNumModules; ++id) with (id, [this] (auto& m) { m.prepare (rate); });
            match.prepare (rate); loud.prepare (rate);
            maxLat = maxLatencySamples() + 8;
            for (auto& d : dry) d.init (maxLat);
            for (auto& d : alignMain) d.init (maxLat);
            for (auto& d : alignChap) d.init (maxLat);
            gIn.prepare (rate, 0.05); gOut.prepare (rate, 0.05); gBlend.prepare (rate, 0.05);
            matchFade.prepare (rate); deltaFade.prepare (rate); chapelFade.prepare (rate);
            swapStep = 1.0 / (0.01 * rate);
            envRel = std::exp (-1.0 / (0.08 * rate));
            sagUp = an::onePoleCoef (0.06, rate / an::kCtl);
            sagDown = an::onePoleCoef (0.5, rate / an::kCtl);
            ripStep = 2.0 * an::kPi * 120.0 / rate;
            for (int b = 0; b < kBays; ++b) attachBench (b);
            if (haveParams) push (true);
            reset();
        }
        void reset()
        {
            for (auto& p : pk) p = 0.0;
            ms = 0.0; hold = 0.0;
            for (int id = 1; id < kNumModules; ++id) with (id, [] (auto& m) { m.reset(); });
            match.reset(); loud.reset();
            for (auto& d : dry) d.clear();
            for (auto& d : alignMain) d.clear();
            for (auto& d : alignChap) d.clear();
            for (auto& e : bayEnv) e = 0.0;
            for (auto& b : bench) { b.sag = 0.0; b.ripple = 0.0; }
            if (swapState != 0) { std::copy (pending, pending + kBays, slots); applySlots (true); }
            swapState = 0; swapGain = 1.0; ctl = 0; ripPh = 0.0;
        }
        // the kit's seed for this instance: the rack's birth certificate (saved with the session)
        void regenerate (unsigned int s) { seed = s; rebirth(); }
        void setParams (const float* v)
        {
            const bool first = ! haveParams;
            std::copy (v, v + kNumParams, prm);
            haveParams = true;
            int want[kBays];
            bool seen[kNumModules] {};
            for (int b = 0; b < kBays; ++b)
            {
                int id = std::clamp ((int) std::lround (v[slot1 + b]), 0, kNumModules - 1);
                if (id != mEmpty && seen[id]) id = mEmpty;   // a card in two bays stays in the lower one
                seen[id] = true;
                want[b] = id;
            }
            if (first) { std::copy (want, want + kBays, slots); applySlots (true); }
            else if (! std::equal (want, want + kBays, swapState == 0 ? slots : pending))
            {
                std::copy (want, want + kBays, pending);
                swapState = 1;   // fade out, then rewire (in the audio)
            }
            const int moon = (int) std::lround (v[gMoon]), age = (int) std::lround (v[gAge]);
            if (moon != lastMoon || age != lastAge) { lastMoon = moon; lastAge = age; rebirth(); }
            push (first);
        }
        void setOutput (sk::OutMode, double) {}
        void command (int) {}
        int getLatencySamples() const { return latencyNow; }
        int maxLatencySamples() const { return (int) std::ceil (0.012 * rate); }

        inline void processMulti (const double* in, int numIn, double* out)
        {
            const int n = std::min (numIn, 8);
            an::Frame f;
            f.n = std::max (1, n);
            const double gi = gIn.next(), go = gOut.next();
            for (int c = 0; c < 8; ++c) f.x[c] = c < n ? in[c] * gi : 0.0;

            if (ctl-- <= 0) { ctl = an::kCtl - 1; frame(); }   // the frame's power, every few samples
            ripPh += ripStep; if (ripPh > 2.0 * an::kPi) ripPh -= 2.0 * an::kPi;

            an::Frame tap;
            for (int b = 0; b < kBays; ++b)
            {
                if (b == kChapel) continue;
                if (b == kBays - 1) returnChapel (f, tap, n);
                runSerial (slots[b], f);
                bayLevel (b, f);
                if (b == kTapAfter) tap = f;
            }

            // a swap: the rack fades out, rewires, fades back in
            if (swapState == 1)
            {
                swapGain -= swapStep;
                if (swapGain <= 0.0) { swapGain = 0.0; std::copy (pending, pending + kBays, slots); applySlots (false); swapState = 2; }
            }
            else if (swapState == 2) { swapGain += swapStep; if (swapGain >= 1.0) { swapGain = 1.0; swapState = 0; } }
            const double sg = swapGain * swapGain * (3.0 - 2.0 * swapGain);

            for (int c = 0; c < n; ++c) f.x[c] *= go * sg;
            double d[8] {};   // the dry input, delayed as far as the chain is
            for (int c = 0; c < n; ++c) { dry[c].push (in[c]); d[c] = dry[c].readInt (latencyNow) * sg; }
            // MATCH: against the raw input, so Input works as a drive into the chain at the same loudness
            const double mg = match.next (d, f.x, n);
            const double mm = matchFade.next();
            const double g = 1.0 + mm * (mg - 1.0);
            matchDb = an::linToDb (g);
            // the loudness screen reads what leaves the rack (after Output and MATCH, before DELTA)
            loud.process (n > 0 ? f.x[0] * g : 0.0, n > 1 ? f.x[1] * g : (n > 0 ? f.x[0] * g : 0.0));
            const double dmx = deltaFade.next();
            for (int c = 0; c < 8; ++c)
            {
                double y = c < n ? f.x[c] * g : 0.0;
                if (c < n && dmx > 0.0) y = y - dmx * d[c];   // DELTA: only what the chain changes
                if (! std::isfinite (y)) y = 0.0;
                out[c] = y;
                const double a = std::abs (y);
                pk[c] = a > pk[c] ? a : pk[c] * fall;
            }
            chans = n;
            const double l = n > 0 ? out[0] : 0.0, r = n > 1 ? out[1] : l;
            ms += rmsC * (0.5 * (l * l + r * r) - ms);
            const double a = std::max (std::abs (l), std::abs (r));
            hold = a > hold ? a : hold * fall;
        }
        void process (double inL, double inR, double* out) { const double i2[2] = { inL, inR }; processMulti (i2, 2, out); }

        void fillView (View& v) const
        {
            for (int c = 0; c < 8; ++c) v.peak[c] = (float) std::min (1.0, pk[c]);
            v.rmsDb = ms > 1.0e-12 ? (float) (10.0 * std::log10 (ms)) : -120.0f;
            v.peakDb = hold > 1.0e-6 ? (float) (20.0 * std::log10 (hold)) : -120.0f;
            auto live = [this] (int id, int inParam) { return present[id] && prm[inParam] > 0.5f; };
            v.grDb = live (mBinding, cpIn) ? (float) binding.meterGrDb() : 0.0f;
            v.underDb = live (mUndertow, unIn) ? (float) undertow.meterDb() : 0.0f;
            v.veilHeat = live (mVeil, vlIn) ? (float) veil.meterHeat() : 0.0f;
            v.matchDb = (float) matchDb;
            v.hushDb = live (mHush, hsIn) ? (float) hush.meterCutDb() : 0.0f;
            v.brandHeat = live (mBrand, brIn) ? (float) brand.meterHeat() : 0.0f;
            v.apseLevel = present[mApse] ? (float) apse.meterLevel() : 0.0f;
            v.lufs = (float) std::max (-70.0, loud.shortTerm());
            static const float targets[4] = { -14.0f, -16.0f, -18.0f, -23.0f };
            v.target = targets[std::clamp ((int) std::lround (prm[lmTarget]), 0, 3)];
            v.limDb = live (mMeasure, lmIn) ? (float) measure.grDb() : 0.0f;
            v.latencyMs = (float) (1000.0 * latencyNow / rate);
            v.channels = chans;

            for (int b = 0; b < kBays; ++b) { v.slot[b] = slots[b]; v.sag[b] = (float) bench[b].sag; }
            v.wear = (float) birth.wear;
            auto put = [&v] (int id, double a, double b = 0.0, double c = 0.0, double d = 0.0)
            { v.mod[id][0] = (float) a; v.mod[id][1] = (float) b; v.mod[id][2] = (float) c; v.mod[id][3] = (float) d; };
            put (mVeil, veil.meterHeat(), veil.meterGhost());
            put (mLitany, litany.meterSwing());
            put (mHush, hush.meterCutDb());
            put (mBinding, binding.meterGrDb());
            put (mBrand, brand.meterHeat(), brand.meterHunger());
            put (mUndertow, undertow.meterDb(), undertow.meterSub());
            put (mApse, apse.meterLevel(), apse.meterGhost());
            put (mMeasure, measure.grDb());
            put (mVigil, vigil.meterOpen());
            put (mSeal, seal.meterGrDb(), seal.meterWax());
            put (mStrike, strike.meterFlash(), strike.meterGainDb());
            put (mChoir, choir.meterVoice (0), choir.meterVoice (1), choir.meterVoice (2), choir.meterVoice (3));
            put (mEchoes, echoes.meterLevel(), echoes.meterReel());
            put (mGilding, gilding.meterHeat(), gilding.meterSwing());
            put (mShackle, shackle.meterGrDb());
            put (mCovenant, covenant.meterGrDb(), covenant.meterMidDb(), covenant.meterSideDb());
            put (mScroll, scroll.meterReel(), scroll.meterLevel(), scroll.meterDrop());
            put (mShear, shear.meterIn(), shear.meterClip(), shear.meterOut());
            put (mWings, wings.meterCorr(), wings.meterFlap());
            put (mAbsolve, absolve.work());
            put (mPilgrim, pilgrim.meterDistance(), pilgrim.meterSide());
            put (mFlagellant, flagellant.meterGrDb(), flagellant.meterGuilt(), flagellant.meterCandle(), flagellant.meterConfessing() ? 1.0 : 0.0);
            for (int i = 0; i < an::Absolve::NB; ++i) v.cut[i] = (float) absolve.meterCut (i);
        }

    private:
        // the cards, by number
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
        double workOf (int id) { double w = 0.0; with (id, [&w] (auto& m) { w = m.work(); }); return w; }
        int latencyOf (int id) const
        {
            if (id == mMeasure) return measure.latency();
            if (id == mScroll) return scroll.latency();
            return 0;
        }

        // a card in a serial bay
        void runSerial (int id, an::Frame& f)
        {
            if (id == mEmpty) return;
            if (id == mApse)
            {
                // a room in the chain: the room against the sound, as Mix says (in the Side Chapel it is a send)
                an::Frame wet;
                apse.process (f, wet);
                const double fm = apse.inMix();
                for (int c = 0; c < f.n; ++c) f.x[c] = (1.0 - fm) * f.x[c] + wet.x[c];
                return;
            }
            with (id, [&f] (auto& m)
            {
                if constexpr (! std::is_same_v<std::decay_t<decltype (m)>, an::Apse>) m.process (f);
            });
        }

        // the Side Chapel comes back here, before Bay VIII
        void returnChapel (an::Frame& f, const an::Frame& tap, int n)
        {
            const double bl = gBlend.next();
            const double cf = chapelFade.next();   // the chapel card's IN key: out, it adds nothing (it used to add a dry copy)
            const int id = slots[kChapel];
            an::Frame wet;
            wet.n = tap.n;
            if (id == mApse) apse.process (tap, wet);
            else if (id != mEmpty) { wet = tap; runSerial (id, wet); }
            if (id != mEmpty) bayLevel (kChapel, wet);
            for (int c = 0; c < n; ++c)
            {
                alignMain[c].push (f.x[c]);
                alignChap[c].push (wet.x[c]);
                f.x[c] = alignMain[c].readInt (dMain) + (id != mEmpty && f.use (c) ? bl * cf * alignChap[c].readInt (dChap) : 0.0);   // the LFE stays out of the chapel
            }
        }

        void bayLevel (int b, const an::Frame& f)
        {
            double a = 0.0;
            for (int c = 0; c < f.n; ++c) a = std::max (a, std::abs (f.x[c]));
            bayEnv[b] = a > bayEnv[b] ? a : bayEnv[b] * envRel;
        }

        // the frame's power: a bay draws by how loud it plays and how hard its card works; its rail sags with its own
        // draw and a little with its neighbours'
        void frame()
        {
            double draw[kBays] {};
            double total = 0.0;
            for (int b = 0; b < kBays; ++b)
            {
                if (slots[b] == mEmpty) continue;
                const double lvl = std::clamp ((an::linToDb (bayEnv[b] + 1.0e-9) + 18.0) / 18.0, 0.0, 1.5);
                draw[b] = 0.5 * lvl + 0.6 * workOf (slots[b]);
                total += draw[b];
            }
            for (int b = 0; b < kBays; ++b)
            {
                const double nb = (b > 0 ? draw[b - 1] : 0.0) + (b < kBays - 1 ? draw[b + 1] : 0.0);
                const double t = std::clamp (0.5 * draw[b] + 0.2 * nb, 0.0, 1.2);
                bench[b].sag += (t > bench[b].sag ? sagUp : sagDown) * (t - bench[b].sag);
                bench[b].ripple = std::sin (ripPh) * bench[b].sag;
            }
            // over a long session the parts wear on (Worn and Relic racks only, faster when the rack works hard)
            static const double perHour[4] = { 0.0, 0.0, 0.6, 1.2 };
            const double w = perHour[std::clamp (lastAge, 0, 3)];
            if (w > 0.0)
            {
                birth.wear = std::min (1.0, birth.wear + w * (0.3 + 0.7 * std::min (1.0, total / 3.0)) * an::kCtl / (3600.0 * rate));
                for (auto& b : bench) b.birth.wear = birth.wear;
            }
        }

        // the rack is born (again): the seed, turned by the moon; how far its parts stray, by its age
        void rebirth()
        {
            static const double spread[4] = { 0.005, 0.01, 0.025, 0.04 }, drift[4] = { 0.6, 1.0, 1.5, 2.2 };
            const int age = std::clamp (lastAge < 0 ? 1 : lastAge, 0, 3);
            const uint32_t moon = (uint32_t) std::max (0, lastMoon);
            birth.seed = an::hash32 ((uint32_t) seed ^ an::hash32 (moon * 0x9e3779b9u + 0x51u));
            birth.spread = spread[age];
            birth.drift = drift[age];
            if (age < 2) birth.wear = 0.0;
            for (auto& b : bench) b.birth = birth;
            if (haveParams) push (false);   // the cards read their parts again
        }

        void attachBench (int b) { with (slots[b], [this, b] (auto& m) { m.attach (&bench[b]); }); }

        // the cards in place: who plays, the benches, the latency
        void applySlots (bool initial)
        {
            bool now[kNumModules] {};
            for (int b = 0; b < kBays; ++b) now[slots[b]] = true;
            for (int id = 1; id < kNumModules; ++id)
            {
                if (now[id] && ! present[id] && ! initial) with (id, [] (auto& m) { m.reset(); });   // a card that comes in starts clean
                if (! now[id]) with (id, [] (auto& m) { m.attach (nullptr); });
                present[id] = now[id];
            }
            for (int b = 0; b < kBays; ++b) attachBench (b);
            for (auto& d : alignMain) d.clear();
            for (auto& d : alignChap) d.clear();
            if (haveParams) push (false);   // a Measure in the Side Chapel loses its look-ahead
            else updateLatency();
            chapelFade.snap();
        }

        void updateLatency()
        {
            int serial = 0, between = 0;
            for (int b = 0; b < kBays; ++b)
            {
                if (b == kChapel) continue;
                serial += latencyOf (slots[b]);
                if (b > kTapAfter && b < kBays - 1) between += latencyOf (slots[b]);
            }
            const int chap = latencyOf (slots[kChapel]);
            dMain = std::max (0, chap - between);
            dChap = std::max (0, between - chap);
            latencyNow = std::min (maxLat - 4, serial + dMain);
        }

        void push (bool snapNow)
        {
            const float* v = prm;
            auto on = [v] (int i) { return v[i] > 0.5f; };
            auto ch = [v] (int i) { return (int) std::lround (v[i]); };
            veil.set ({ on (vlIn), v[vlHp], v[vlLp], ch (vlSlope), v[vlDrive], v[vlHaunt] }, snapNow);
            litany.set ({ on (eqIn), v[eqHg], v[eqHf], v[eqPg], v[eqPf], v[eqBg], v[eqBf], v[eqLg], v[eqLf], ch (eqShape) == 1, v[eqSwing] }, snapNow);
            binding.set ({ on (cpIn), ch (cpChar), v[cpThr], v[cpRatio], v[cpAtt], v[cpRel], v[cpMake], on (cpAuto), on (cpSchp), v[cpTremble] }, snapNow);
            undertow.set ({ on (unIn), v[unWeight], v[unTune], v[unRoom], v[unPull] }, snapNow);
            hush.set ({ on (hsIn), v[hsFreq], v[hsAmt], on (hsAuto), on (hsListen), v[hsMercy] }, snapNow);
            brand.set ({ on (brIn), ch (brType), v[brDrive], v[brTone], v[brMix], on (brAuto), v[brHunger] }, snapNow);
            apse.set ({ on (rvIn), ch (rvRoom), v[rvSize], v[rvDecay], v[rvPre], v[rvMix], on (rvDuck), on (rvFreeze), v[rvSeance] }, snapNow);
            const bool lowLat = on (pLowLat) || slots[kChapel] == mMeasure;
            measure.set ({ on (lmIn), ch (lmTarget), v[lmGain], v[lmCeil], v[lmRel], v[lmLook], on (lmTp), lowLat, v[lmIron] }, snapNow);
            vigil.set ({ on (vgIn), v[vgThr], v[vgRange], v[vgRel], v[vgDarken], v[vgKey] }, snapNow);
            seal.set ({ on (seIn), v[seGain], v[seCeil], v[seRel], v[seWax] }, snapNow);
            strike.set ({ on (stIn), v[stAttack], v[stSustain], v[stSpeed], v[stAnvil], v[stTune] }, snapNow);
            choir.set ({ on (chIn), ch (chVoices) + 1, v[chRate], v[chDepth], v[chWidth], v[chAge], v[chMix] }, snapNow);
            echoes.set ({ on (ecIn), v[ecTime], v[ecFb], v[ecTone], v[ecWear], v[ecScatter], on (ecPing), v[ecMix] }, snapNow);
            gilding.set ({ on (gdIn), v[gdLowBoost], v[gdLowAtten], ch (gdLowFreq), v[gdHighBoost], ch (gdHighFreq), v[gdHighAtten] }, snapNow);
            shackle.set ({ on (shIn), v[shSqueeze], ch (shSpeed), v[shStrain], v[shRattle], v[shMix] }, snapNow);
            covenant.set ({ on (cvIn), v[cvThr], ch (cvRatio), ch (cvAttack), ch (cvRelease), v[cvMix], on (cvOath) }, snapNow);
            scroll.set ({ on (scIn), v[scDrive], v[scWow], v[scFlutter], v[scBump], v[scHiss], ch (scSpeed), v[scAge] }, snapNow);
            shear.set ({ on (srIn), ch (srType), v[srInput], v[srCeil], v[srOutput], v[srShatter] }, snapNow);
            wings.set ({ on (wgIn), v[wgWidth], v[wgBass], v[wgFlap], v[wgRate], on (wgMono) }, snapNow);
            absolve.set ({ on (abIn), v[abDepth], ch (abFocus), v[abSpeed], v[abSharp] }, snapNow);
            pilgrim.set ({ on (pgIn), v[pgDistance], v[pgAir], v[pgWander], v[pgSide] }, snapNow);
            flagellant.set ({ on (flIn), v[flVow], v[flPenance], v[flOmen], v[flAbsolution], v[flTithe], v[flCommunion], v[flVeil],
                              ch (flVoice), ch (flHeresy), on (flSacrifice), on (flConfession) }, snapNow);
            updateLatency();
            gBlend.t = v[pBlend] / 100.0;
            gIn.t = an::dbToLin (v[pInput]); gOut.t = an::dbToLin (v[pOutput]);
            matchFade.set (on (pMatch)); deltaFade.set (on (pDelta));
            { const int cid = slots[kChapel]; chapelFade.set (cid == mEmpty || cid == mApse || on (moduleRange (cid).first)); }   // Apse's own IN already silences its send
            if (snapNow) { chapelFade.snap(); gBlend.snap (gBlend.t); gIn.snap (gIn.t); gOut.snap (gOut.t); matchFade.snap(); deltaFade.snap(); }
        }

        double rate = 48000.0, fall = 0.9995, rmsC = 0.0001;
        double pk[8] {}, ms = 0.0, hold = 0.0, matchDb = 0.0;
        int chans = 2;
        float prm[kNumParams] {};
        bool haveParams = false;

        an::Veil veil; an::Litany litany; an::Hush hush; an::Binding binding; an::Brand brand; an::Undertow undertow;
        an::Apse apse; an::Measure measure;
        an::Vigil vigil; an::Seal seal; an::Strike strike; an::Choir choir; an::Echoes echoes; an::Gilding gilding;
        an::Shackle shackle; an::Covenant covenant; an::Scroll scroll; an::Shear shear; an::Wings wings;
        an::Absolve absolve; an::Pilgrim pilgrim; an::Flagellant flagellant;

        int slots[kBays] { mVeil, mLitany, mHush, mBinding, mBrand, mUndertow, mApse, mMeasure };
        int pending[kBays] { mVeil, mLitany, mHush, mBinding, mBrand, mUndertow, mApse, mMeasure };
        bool present[kNumModules] {};
        int swapState = 0;
        double swapGain = 1.0, swapStep = 0.002;

        an::Birth birth;
        an::Bench bench[kBays];
        double bayEnv[kBays] {}, envRel = 0.9995, sagUp = 0.1, sagDown = 0.01, ripPh = 0.0, ripStep = 0.0;
        unsigned int seed = 0x5a17u;
        int lastMoon = -1, lastAge = -1, ctl = 0;

        int maxLat = 600, latencyNow = 0, dMain = 0, dChap = 0;
        sk::LoudMeter loud;
        an::Line dry[8], alignMain[8], alignChap[8];
        an::Glide gBlend, gIn, gOut;
        an::Match match;
        an::InFade matchFade, deltaFade, chapelFade;
    };
}
