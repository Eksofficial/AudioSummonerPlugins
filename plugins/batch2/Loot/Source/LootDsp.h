#pragma once

// Loot DSP: any short sound becomes a pickup, gem, level-up or menu sound.
//
//   Kind      - the note pattern and the chime's timbre: Coin (the classic
//               two-note bling), Gem (glassy), Level Up (a major arpeggio),
//               Menu (one or two blips), Power-Up (a rising run), Heal (soft
//               major-seventh), Unlock (metallic) or Error (falling tritone)
//   Rarity    - how far the pattern goes and how big it gets: Common is a
//               blip, Legendary runs the whole pattern, lands on a held
//               chord, adds a thump and a wide shine
//   Your Sound - your sound (memory slot 0, saved with the session) played
//               on every note, pitched to it (folded into an octave so it
//               keeps its character) and allowed to ring. Drop a file, or Arm
//               and hit the input. With nothing loaded a small built-in
//               "tink" is used.
//   Chime, Sparkle, Shine (shimmer tail), Thump (sub) and 8-Bit (bit and
//               sample-rate crush) layer on top. Chime, Sparkle and Shine can
//               each be your own sound too (memory slots 1, 2 and 3): the
//               chime then plays it on every note, sparkles are tiny high
//               flecks of it, and the shine rings it out after the last note.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "SkTake.h"
#include "LootParams.h"
#include "LootTake.h"
#include <array>

namespace lot
{
    class Dsp
    {
    public:
        static constexpr int NV = 36, NS = 20, MAXN = 12, SLOTS = 4, NANS = 4;
        static constexpr double kMaxSeconds = 3.0;

        struct View
        {
            bool active = false, armed = false, recording = false, usingStarter = true;
            int kind = 0, rarity = 2, numNotes = 0, current = -1, playCount = 0, memVersion = 0;
            int armSlot = 0, captures = 0, lastCapSlot = 0;   // which memory slot an armed capture will fill; recordings so far; the slot of the last one
            bool chord = false;
            int answers = 0;   // Mythic's answer: notes after the closing chord
            std::array<int, 4> slotCaptures {};   // recordings so far, per slot (the window names them)
            std::array<float, MAXN> notes {};
            float t = 0, step = 0.07f, sampleSeconds = 0, level = 0, sparkle = 0;
            std::array<bool, 4> slotLoaded {};
            take::Take take;   // the take that plays, or the one PLAY will give
        };

        //======================================================================
        // The note pattern for a kind and rarity (semitones above the root).
        // Shared with the editor so the map always shows what will play.
        static int pattern (int kind, int rarity, std::array<float, MAXN>& out, bool& chord)
        {
            static const int base[8][MAXN] =
            {
                { 0, 5, 12, 17, 24, 29, 36, 41, 48, 53, 60, 65 },          // Coin
                { 0, 7, 12, 16, 19, 24, 28, 31, 36, 40, 43, 48 },          // Gem
                { 0, 4, 7, 12, 16, 19, 24, 28, 31, 36, 40, 43 },           // Level Up
                { 0, 7, 12, 19, 24, 31, 36, 43, 48, 55, 60, 67 },          // Menu
                { 0, 2, 4, 5, 7, 9, 11, 12, 14, 16, 17, 19 },              // Power-Up
                { 0, 4, 7, 11, 14, 16, 19, 23, 26, 28, 31, 35 },           // Heal
                { 0, 7, 12, 19, 24, 31, 36, 43, 48, 55, 60, 67 },          // Unlock
                { 6, 0, -6, -12, -18, -24, -30, -36, -42, -48, -54, -60 }, // Error
            };
            static const int counts[8][5] =
            {
                { 2, 3, 4, 5, 6 }, { 2, 3, 4, 6, 7 }, { 3, 4, 5, 6, 8 }, { 1, 2, 2, 3, 4 },
                { 4, 6, 8, 10, 12 }, { 2, 3, 4, 5, 6 }, { 2, 3, 4, 4, 5 }, { 2, 2, 3, 3, 4 },
            };
            kind = std::max (0, std::min (7, kind));
            rarity = std::max (0, std::min (4, rarity));
            const int n = counts[kind][rarity];
            for (int i = 0; i < MAXN; ++i) out[(size_t) i] = (float) base[kind][i];
            chord = rarity == 4 && kind != 3 && kind != 7;
            return n;
        }
        // Mythic's own gesture (3.0.0): after the closing chord (or the last note of Menu and Error) the last notes answer
        // an octave up, wide and quick. How many answer:
        static int answersFor (int kind, int rounded) { return rounded < 5 ? 0 : (kind == 3 || kind == 7 ? 2 : NANS); }

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            cap = (int) (kMaxSeconds * sr);
            mAudio.assign ((size_t) (SLOTS * cap), 0.0f);
            mMeta.assign ((size_t) (SLOTS * 3), 0.0f);
            makeStarter();
            recBuf.assign ((size_t) cap, 0.0f);
            int fl = 8192; while (fl < (int) (0.09 * sr)) fl *= 2;   // the Flavour's lines hold 90 ms at any rate (a 60 ms stutter)
            flavMask = fl - 1;
            for (auto& v : flavRing) v.assign ((size_t) fl, 0.0f);
            for (auto& v : flavHist) v.assign ((size_t) fl, 0.0f);
            preRing.init ((int) (0.05 * sr) + 16);
            shimRing.init ((int) (0.25 * sr));
            reverb.prepare (sr, 1.8, 90210u);
            limiter.prepare (sr);
            spatial.prepare (sr);
            fastEnv.set (sr, 0.0008, 0.03);
            slowEnv.set (sr, 0.03, 0.35);
            recEnv.set (sr, 0.002, 0.05);
            shimSh.setWindow (0.06 * sr);
            shimSh.setCents (1200.0);
            shimHp.c = sk::lpCoef (300.0, sr);
            subClick.highpass (sr, 1800.0, 0.7);
            reset();
        }

        void reset()
        {
            preRing.clear(); quietRoom(); limiter.reset();
            for (auto& v : voices) v.on = false;
            for (auto& s : sparks) s.on = false;
            playT = -1; armed = false; recording = false; recPending = 0; holdoff = 0;
            for (auto& t : subs) t.on = false;
            shineT = -1; shineRel = 0; cutLen = 0; lastV.fill (0.0); clearFlavour();
            for (auto& h : hold) h = 0.0;
            holdN = 0.0;
            tailG = 1.0;
            dirty = true;
        }

        int getLatencySamples() const { return limiter.latency(); }

        void setOutput (sk::OutMode m, double lfe)
        {
            spatial.setLfe (lfe);
            if (m != spatial.mode()) { spatial.setMode (m); dirty = true; }
        }

        void regenerate (unsigned int newSeed)
        {
            curSeed = newSeed; seedStreams();
            if (takeWanted) { takeWanted = false; startPlay(); } else freshSeed = true;
        }

        void command (int c)
        {
            if (c == cmdPlay) { seedStreams(); startPlay(); }   // PLAY is always the take you drag out; RESEED gives another
            else if (c == cmdPlayTake)
            {   // the window sends a new seed, then this: if the seed is not here yet, the play waits for it (it could play the old take)
                if (freshSeed) { freshSeed = false; seedStreams(); startPlay(); } else takeWanted = true;
            }
            else if (c == cmdArm) armFor (0);
            else if (c >= cmdArmChime && c <= cmdArmShine) armFor (c - cmdArmChime + 1);
            else if (c == cmdDisarm) { armed = false; recording = false; recPending = 0; }
            else if (c == cmdForget) { if (mMeta.size() >= 3) { mMeta[0] = mMeta[1] = mMeta[2] = 0.0f; ++memVersion; } }
        }

        // Arm the capture for a memory slot (0 your sound, 1 chime, 2 sparkle, 3 shine).
        // Arming the slot that is already armed cancels; another slot just re-aims it.
        void armFor (int slot)
        {
            if (armed && capSlot == slot) { armed = false; recording = false; recPending = 0; return; }
            armed = true; recording = false; recPending = 0; capSlot = slot;
        }

        // ---- your sound (saved with the session) ----
        int memSlots() const { return SLOTS; }
        int memSlotCap() const { return cap; }
        std::vector<float>& memAudio() { return mAudio; }
        std::vector<float>& memMeta() { return mMeta; }
        // false while the session is being saved (a block or two) or while Lock Randomness is on: a take is made in a buffer of its
        // own and waits for its slot, so a save neither ends it nor touches the old sound
        void setCaptureAllowed (bool b) { captureAllowed = b; }
        void memorySwapped()
        {
            if ((int) mAudio.size() < SLOTS * cap || (int) mMeta.size() < SLOTS * 3)
            {
                mAudio.assign ((size_t) (SLOTS * cap), 0.0f);
                mMeta.assign ((size_t) (SLOTS * 3), 0.0f);
            }
            recording = false; recPending = 0;
            cutLoot();
            ++memVersion;
            updateSeedGain();
            measureSlots();
        }

        bool usingStarter() const { return mMeta.size() < 3 || mMeta[0] < 32.0f; }

        //======================================================================
        void setParams (const float* v)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (v[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = v[i]; }
            if (! changed && ! dirty) return;

            kind      = std::max (0, std::min (7, (int) std::lround (v[pKind])));
            rarityF   = std::clamp ((double) std::lround (v[pRarity]) + v[pRarityBlend] / 100.0, 0.0, 5.0);   // 0..5: Mythic is 5; the blend moves it between two
            rarity    = std::clamp ((int) std::lround (rarityF), 0, 4);                                          // the note pattern
            flavour   = std::clamp ((int) std::lround (v[pFlavour]), 0, 4);
            flavAmt   = v[pFlavourAmt] / 100.0;
            rootRat   = std::pow (2.0, v[pRoot] / 12.0);
            step      = v[pSpeed] * 0.001;
            seedLv    = v[pSeed] / 100.0;
            chimeLv   = v[pChime] / 100.0;
            sparkleLv = v[pSparkle] / 100.0;
            shineLv   = v[pShimmer] / 100.0;
            subLv     = v[pSub] / 100.0;
            retro     = v[pRetro] / 100.0;
            inputTrig = v[pTrigger] > 0.5f;
            width     = v[pWidth] / 100.0;
            dryAmt    = v[pDry] / 100.0;
            outGain   = sk::dbToLin (v[pOutput]);
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));
            const double rk = rarityF / 4.0;
            reverb.set (1.0 + 0.6 * rk, 0.6 + 2.4 * rk + 1.5 * shineLv, 9000.0, 1.0);
            spatial.place (centre, 0.0, 0.0, 0.7071, 0.7071);
            holdN = (1.0 + (double) std::lround (7.0 * retro * retro)) * sr / 48000.0;   // the hold in time: N samples at 48 kHz
            bits = std::pow (2.0, 15.0 - 11.0 * retro);
            updateSeedGain();
            dirty = false;
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            freshSeed = false;
            const double mono = 0.5 * (inL + inR);
            preRing.push (mono);
            const double fe = fastEnv.process (mono), se = slowEnv.process (mono);
            if (holdoff > 0) --holdoff;
            const bool onset = holdoff <= 0 && fe > 0.015 && fe > se * 2.0;
            if (onset) holdoff = (int) (0.12 * sr);

            // capture: Arm, then the next hit becomes your sound
            sinceAllowed = captureAllowed ? 0 : std::min (sinceAllowed + 1, 1 << 28);
            if (recPending > 0) installTake();
            else if (recording) recordSample (mono, onset);
            else if (armed && onset && sinceAllowed < (int) (0.5 * sr)) startRecording();   // (a save is a block or two; Lock Randomness lasts)
            else if (inputTrig && onset && ! armed) startPlay();

            spatial.begin (bus);
            spatial.begin (tailBus);
            double send = 0.0;

            if (playT >= 0)
            {
                // fire the notes on schedule
                while (nextNote < numEv && playT >= evT[(size_t) nextNote])
                {
                    const int cn = numNotes + (chord ? 1 : 0);
                    if (nextNote < numNotes) startNote (nextNote, false);
                    else if (nextNote < cn)
                    {
                        for (int k = std::max (0, numNotes - 4); k < numNotes; ++k) startNote (k, true);
                        if (answers > 0) startThump (0.85);   // Mythic lands twice
                    }
                    else startAnswer (nextNote - cn);
                    ++nextNote;
                }

                // sparkles while it plays
                if (sparkleLv > 0.0 && playT < sparkleUntil && rng.chance (sparkleLv * (6.0 + 16.0 * rarityF) / sr))
                    spawnSpark (0.6);

                for (auto& v : voices)
                {
                    if (! v.on) continue;
                    double s = voiceSample (v);
                    if (v.rel > 0) { s *= (double) v.rel / relLen; if (--v.rel == 0) v.on = false; }   // an old note fading under a new play
                    bus.add (s, v.pan);
                    send += s;
                }
                for (auto& sp : sparks)
                {
                    if (! sp.on) continue;
                    const double t = (double) sp.n / sr;
                    sp.ph += sp.f / sr;
                    if (sp.ph >= 1.0) sp.ph -= 1.0;
                    const double tone = slotLen (2) > 0 ? slotSmp (2, sp.pos) * slotGain (2) : sk::sin01 (sp.ph);
                    sp.pos += sp.inc;
                    const double s = tone * std::exp (-t / sp.decay) * std::min (1.0, t * 4000.0) * sp.amp;
                    bus.add (s, sp.pan);
                    send += s * 1.5;
                    if (++sp.n >= sp.len) sp.on = false;
                }
                // thump
                for (auto& th : subs)
                {
                    if (! th.on) continue;
                    const double t = (double) th.n / sr;
                    th.ph += (38.0 + 50.0 * std::exp (-t * 18.0)) * rootRat / sr;
                    if (th.ph >= 1.0) th.ph -= 1.0;
                    double s = (sk::sin01 (th.ph) * std::exp (-t / 0.22) + (&th == &subs[(size_t) subNow] ? subClick.process (t < 0.004 ? rng.bip() : 0.0) * 0.3 : 0.0)) * th.amp;
                    if (th.rel > 0) { s *= (double) th.rel / relLen; if (--th.rel == 0) th.on = false; }   // an old thump fading under a new play
                    bus.add (s, centre);
                    if (++th.n > (long long) (1.2 * sr)) th.on = false;
                }

                // 8-bit: hold and quantise every channel
                if (retro > 0.001)
                {
                    holdCount += 1.0;
                    if (holdCount >= holdN)
                    {
                        holdCount -= holdN;
                        if (holdCount >= 1.0) holdCount = 0.0;   // the hold got shorter: start again
                        for (int i = 0; i < bus.n; ++i) hold[(size_t) i] = std::round (bus.v[i] * bits) / bits;
                    }
                    const double m = std::min (1.0, retro * 1.6);
                    for (int i = 0; i < bus.n; ++i) bus.v[i] += (hold[(size_t) i] - bus.v[i]) * m;
                }

                // your own shine sound rings out after the last note, into the shimmer
                if (shineT >= 0)
                {
                    double sh = slotSmp (3, shinePos) * slotGain (3) * shineLv * 0.9;
                    bool faded = false;
                    if (shineRel > 0) { sh *= (double) shineRel / relLen; faded = --shineRel == 0; }
                    shinePos += rootRat;
                    bus.add (sh, centre);
                    send += sh * 1.6;
                    if (faded || ++shineT > (long long) slotLen (3)) { shineT = -1; shineRel = 0; }
                }

                // the shine
                const double back = shimSh.process (shimRing, 1.0);
                const double loop = std::tanh ((back - shimHp.process (back)) * shineLv * (0.25 + 0.15 * rarityF));
                double lines[8], rL = 0.0, rR = 0.0;
                reverb.processMulti (send * (0.15 + 0.6 * shineLv) + loop, lines, rL, rR);
                shimRing.push (0.5 * (rL + rR));
                const double rk = 0.3 + 0.8 * shineLv;
                for (auto& l : lines) l *= rk;
                spatial.reverb (tailBus, lines, rL * rk, rR * rk);
                tailLevel = 0.9995 * tailLevel + 0.0005 * std::abs (rL + rR);
                level = 0.999 * level + 0.001 * std::abs (send);

                ++playT;
                if (playT > endT)
                {
                    fadeGain = 1.0 - (double) (playT - endT) / (0.4 * sr);
                    if (fadeGain <= 0.0 || (tailLevel < 1.0e-6 && level < 1.0e-6)) finishPlay();
                }
            }

            if (tailG < 1.0) { tailBus.scaleAll (tailG); tailG = std::min (1.0, tailG + tailGStep); }
            bus.mix (tailBus);
            if (flavour > 0 && flavAmt > 0.0) touch (bus);
            bus.scaleAll (outGain * (playT >= 0 ? fadeGain : 0.0));
            for (int i = 0; i < bus.n; ++i) lastV[(size_t) i] = bus.v[i];
            if (cutLen > 0)
            {   // a new sound arrived while the loot rang: its last value eases to zero over 5 ms instead of stopping dead
                const double u = (double) cutLen / cutFrom, g = u * u * (3.0 - 2.0 * u);
                for (int i = 0; i < bus.n; ++i) bus.v[i] += cutV[(size_t) i] * g;
                --cutLen;
            }
            const double dg = glidePass (dryAmt);
            bus.dryL = inL * dg;
            bus.dryR = inR * dg;
            spatial.render (bus, out);
            limiter.process (out, spatial.outputs());
        }

        // ---- Flavour (2.2.0): what has touched the loot, on every channel of the loot bus (the dry input is not touched) ----
        void touch (sk::Bus& b)
        {
            const double a = flavAmt, t = (double) flavT / sr;
            ++flavT;
            const int mask = flavMask;
            const int n = std::min (b.n, 8);
            const double tau2 = 2.0 * 3.14159265358979;
            if (flavour == 4 || flavour == 3 || flavour == 1)
            {   // a modulated delay (wow, chorus or the cursed wobble): written first, read from here
                for (int i = 0; i < n; ++i) flavRing[(size_t) i][(size_t) (flavW & mask)] = (float) b.v[i];
            }
            for (int i = 0; i < n; ++i)
            {
                double x = b.v[i];
                auto tap = [&] (double delaySamples) -> double
                {
                    const double rp = (double) flavW - delaySamples; const double fl = std::floor (rp); const int k = (int) fl; const double f = rp - fl;
                    return (1.0 - f) * flavRing[(size_t) i][(size_t) (k & mask)] + f * flavRing[(size_t) i][(size_t) ((k + 1) & mask)];
                };
                switch (flavour)
                {
                    case 1:   // Cursed: darker, a slow tremble, a wobbling copy beating against it
                    {
                        x *= 1.0 - 0.4 * a * (0.5 + 0.5 * std::sin (tau2 * 4.5 * t));
                        x += 0.35 * a * (tap (0.004 * sr * (1.0 + 0.45 * std::sin (tau2 * 0.35 * t + (double) i))) - x);
                        flavLp[(size_t) i] += (1.0 - std::exp (-tau2 * (9000.0 - 6200.0 * a) / sr)) * (x - flavLp[(size_t) i]); x = flavLp[(size_t) i];
                        break;
                    }
                    case 2:   // Corrupted: a lower sample rate and fewer bits, and now and then a stutter of the last 60 ms
                    {
                        const double hf = (1.0 + 5.0 * a) * sr / 48000.0, lv = std::pow (2.0, 12.0 - 7.0 * a);   // the hold in time (samples at 48 kHz)
                        if (i == 0) { flavHold += 1.0; if (flavHold >= hf) flavHold -= hf; }
                        if (flavHold < 1.0) flavSrc[(size_t) i] = std::round (x * lv) / lv;
                        x = flavSrc[(size_t) i];
                        break;
                    }
                    case 3:   // Divine: air above 4 kHz and a slow chorus
                    {
                        flavLp[(size_t) i] += (1.0 - std::exp (-tau2 * 4000.0 / sr)) * (x - flavLp[(size_t) i]);
                        const double air = x - flavLp[(size_t) i];
                        const double c1 = tap (0.008 * sr * (1.0 + 0.25 * std::sin (tau2 * 0.23 * t + (double) i))), c2 = tap (0.011 * sr * (1.0 + 0.25 * std::sin (tau2 * 0.31 * t + 2.0 + (double) i)));
                        x += 0.6 * a * air + 0.45 * a * (0.5 * (c1 + c2) - x);
                        break;
                    }
                    case 4:   // Ancient: dull, worn by a slow wow, with a little dust
                    {
                        x += a * (tap (0.006 * sr * (1.0 + 0.5 * a * std::sin (tau2 * 0.7 * t + (double) i))) - x);
                        flavLp[(size_t) i] += (1.0 - std::exp (-tau2 * (10000.0 - 7000.0 * a) / sr)) * (x - flavLp[(size_t) i]); x = flavLp[(size_t) i];
                        if (i == 0)
                        {   // the dust lies on the loot: it fades with it
                            const double lv = std::abs (b.v[0]) + (n > 1 ? std::abs (b.v[1]) : 0.0);
                            dustEnv = std::max (lv, dustEnv * std::exp (-1.0 / (0.15 * sr)));
                            if (flavNoise() < 16.0 * a / sr) flavDust = (flavNoise() * 2.0 - 1.0) * std::min (0.05, 0.25 * dustEnv);
                            flavDust *= std::exp (-6966.0 / sr);
                        }
                        x += flavDust;
                        break;
                    }
                    default: break;
                }
                b.v[i] = x;
            }
            if (flavour == 2)
            {   // the stutter: the last 60 ms over and over, for a moment. Never before the first note has been heard, at least once in
                // every play, and the line is not written while it repeats (so it does repeat)
                const int len = (int) (0.06 * sr);
                if (flavStut <= 0 && playT >= 0 && playT >= stutAt && playT < endT)
                {
                    flavStut = flavStutLen = (int) ((0.1 + 0.25 * flavNoise()) * sr);
                    stutAt = playT + flavStut + (long long) ((0.12 - std::log (std::max (1.0e-4, flavNoise())) / (2.5 * a)) * sr);
                }
                if (flavStut > 0)
                {
                    const int idx = (int) ((flavH - len + ((flavStutLen - flavStut) % len)) & mask);
                    for (int i = 0; i < n; ++i) b.v[i] = flavHist[(size_t) i][(size_t) idx];
                    --flavStut;
                }
                else
                {
                    for (int i = 0; i < n; ++i) flavHist[(size_t) i][(size_t) (flavH & mask)] = (float) b.v[i];
                    ++flavH;
                }
            }
            ++flavW;
        }
        double flavNoise() { flavR = flavR * 1664525u + 1013904223u; return (double) (flavR >> 8) * (1.0 / 16777216.0); }

        bool finished() const { return playT < 0; }
        double playLengthSeconds() const { return (double) endT / sr + 0.4; }

        void fillView (View& vw) const
        {
            vw.active = playT >= 0;
            vw.armed = armed; vw.recording = recording || recPending > 0; vw.usingStarter = usingStarter();
            vw.kind = kind; vw.rarity = rarity;
            vw.numNotes = pattern (kind, rarity, vw.notes, vw.chord);
            vw.take = tk;
            vw.answers = answersFor (kind, (int) std::lround (rarityF));
            vw.current = playT >= 0 ? nextNote - 1 : -1;
            vw.playCount = playCount; vw.memVersion = memVersion;
            vw.armSlot = capSlot; vw.captures = captures; vw.lastCapSlot = lastCapSlot; vw.slotCaptures = slotCaptures;
            vw.t = playT >= 0 ? (float) (playT / sr) : 0.0f;
            vw.step = (float) step;
            vw.sampleSeconds = (float) (seedLen() / sr);
            vw.level = (float) std::min (1.0, level * 10.0);
            int ns = 0;
            for (const auto& s : sparks) ns += s.on ? 1 : 0;
            vw.sparkle = (float) ns / NS;
            vw.slotLoaded = { ! usingStarter(), slotLen (1) > 0, slotLen (2) > 0, slotLen (3) > 0 };
        }

    private:
        struct Voice
        {
            bool on = false, chordVoice = false;
            int n = 0, len = 1, chimeLen = 1, seedLen = 0, rel = 0;   // rel: samples left of a retrigger's fade-out (0 = none)
            double semi = 0, seedPos = 0, seedInc = 1, ph = 0, mph = 0, f = 880, amp = 1, att = 64, chimePos = 0, chimeInc = 1, bright = 1;
            sk::Pan pan;
        };
        struct Thump { bool on = false; int rel = 0; long long n = 0; double ph = 0, amp = 0; };
        struct Spark { bool on = false; int n = 0, len = 1; double ph = 0, f = 6000, decay = 0.05, amp = 0.1, pos = 0, inc = 2; sk::Pan pan; };

        long long noteAt (int k) const
        {
            if (k < numNotes) return (long long) (k * step * sr);
            return (long long) ((numNotes * step + step * 0.6) * sr);   // the closing chord
        }
        double answerGap() const { return std::clamp (step * 0.6, 0.045, 0.09); }

        // Every PLAY starts the random streams from the seed, so it is exactly the take you drag out (Input Hits runs on: no two alike).
        void seedStreams()
        {
            rng.seed (curSeed);
            take::seedVary (vary, curSeed);
            tk = take::of (curSeed); firstOfSeed = true;
            flavR = curSeed * 1597334677u + 12345u;
        }
        void clearFlavour()
        {
            for (auto& v : flavRing) std::fill (v.begin(), v.end(), 0.0f);
            for (auto& v : flavHist) std::fill (v.begin(), v.end(), 0.0f);
            flavLp.fill (0.0); flavSrc.fill (0.0);
            flavStut = 0; flavDust = dustEnv = flavHold = 0.0;
        }
        // The sounds under the ringing loot are gone: everything stops, and process() eases the last value to zero.
        void cutLoot()
        {
            if (playT >= 0) { cutV = lastV; cutFrom = cutLen = std::max (1, (int) (0.005 * sr)); }
            finishPlay();
            clearFlavour();
        }
        // What a take's colour does here. The gain keeps the notes as loud as in the other takes: it goes by how strong your sound and
        // the chime are in this loot (measured per Kind; a loaded sound by its own level).
        take::Look lookOf (int colour) const
        {
            static const double tinkOver[8] = { 1.9, -1.0, 2.3, -0.2, 2.2, 0.8, -1.8, 3.3 };   // the built-in tink over the built-in chime, dB
            const double chimeRef = sk::dbToLin (-tinkOver[kind]);
            const double y = seedLv * (usingStarter() ? 1.0 : slotRms[0] * kOwnRef), c = chimeLv * (slotLen (1) > 0 ? slotRms[1] * kOwnRef * 0.73 : chimeRef);
            const bool both = std::min (y, c) > 0.12 * std::max (y, c);   // (nothing to swap when one of them is nearly off)
            take::Look k; double shrink = 1.0;   // shrink: how much louder or softer the length makes a built-in sound
            switch (colour)
            {
                case take::chimeLeads: if (both) k = { 1.45, 0.45, 1.0, 1.4, 1.0, false }; else k.bright = 1.7; break;
                case take::yoursLeads: if (both) k = { 0.35, 1.4, 1.0, 0.7, 1.08, false }; else k.bright = 0.3; break;
                case take::plucked:    k.length = 0.5; k.bright = 1.4; shrink = 0.83; break;
                case take::ringing:    k.length = 1.7; k.bright = 0.6; shrink = 1.12; break;
                default:               k.octave = true; k.bright = 0.8; k.gain = 0.87; break;
            }
            const double y2 = y * k.yours * (usingStarter() ? shrink : 1.0), c2 = c * k.chime * (slotLen (1) > 0 ? 1.0 : shrink);
            k.gain *= std::clamp (std::sqrt ((y * y + c * c + 1.0e-9) / (y2 * y2 + c2 * c2 + 1.0e-9)), 0.5, 2.8);
            static const double trim[8][take::kColours] =
            {   // what is left, measured over all presets, dB (Coin to Error)
                { -0.7, 0.2, 0.9, -1.1, 0.1 },
                { 0.1, -0.1, 0.7, -1.2, -0.1 },
                { -1.5, 0.3, 0.4, -0.5, 0.1 },
                { 0.5, 0.3, 1.5, -0.9, 0.6 },
                { -0.8, 0.3, 0.5, -0.6, 0.3 },
                { -0.6, 0.3, 0.3, -0.6, 0.2 },
                { 0.5, -1.1, 1.1, -1.7, -0.1 },
                { -1.4, -0.4, 0.9, -1.2, 0.7 },
            };
            k.gain *= sk::dbToLin (trim[kind][colour]);
            return k;
        }
        // how strong a loaded sound is once its peak is levelled: the RMS of its first quarter of a second
        void measureSlots()
        {
            for (int s = 0; s < 2; ++s)
            {
                const int n = std::min (slotLen (s), (int) (0.25 * sr)); double e = 0.0;
                const float* d = mAudio.data() + (size_t) s * (size_t) cap;
                for (int i = 0; i < n; ++i) e += (double) d[i] * d[i];
                slotRms[(size_t) s] = n > 0 ? std::sqrt (e / (0.25 * sr)) * slotGain (s) : 0.0;
            }
        }
        void startThump (double k)
        {
            if (subAmp * k <= 0.01 || kind == 3) return;
            int best = 0;
            for (int i = 0; i < (int) subs.size(); ++i)
            {
                if (! subs[(size_t) i].on) { best = i; break; }
                if (subs[(size_t) i].n > subs[(size_t) best].n) best = i;
            }
            for (auto& th : subs) if (th.on && th.rel == 0) th.rel = relLen;
            subs[(size_t) best] = { true, 0, 0, 0.0, subAmp * k };
            subNow = best;
        }

        int seedLen() const { return usingStarter() ? (int) starter.size() : (int) mMeta[0]; }

        // the other layers' own sounds (slots 1..3); 0 = not loaded
        int slotLen (int s) const { return (int) mMeta.size() >= (s + 1) * 3 && mMeta[(size_t) (s * 3)] >= 32.0f ? (int) mMeta[(size_t) (s * 3)] : 0; }
        double slotGain (int s) const { const double pk = mMeta.size() >= (size_t) ((s + 1) * 3) ? (double) mMeta[(size_t) (s * 3 + 1)] : 0.0; return pk > 1.0e-4 ? 0.6 / pk : 1.0; }
        inline double slotSmp (int s, double pos) const
        {
            const int n = slotLen (s);
            if (n == 0 || pos < 0.0 || pos >= n - 1) return 0.0;
            const float* d = mAudio.data() + (size_t) s * (size_t) cap;
            const int i = (int) pos;
            const double fr = pos - i;
            return d[i] + (d[i + 1] - d[i]) * fr;
        }
        // a note's pitch folded into one octave (so your sound keeps its character)
        static double folded (double semi) { return semi - 12.0 * std::floor (semi / 12.0); }

        inline double seedSmp (double pos) const
        {
            const float* d = usingStarter() ? starter.data() : mAudio.data();
            const int n = seedLen();
            if (pos < 0.0 || pos >= n - 1) return 0.0;
            const int i = (int) pos;
            const double fr = pos - i;
            return d[i] + (d[i + 1] - d[i]) * fr;
        }

        void updateSeedGain()
        {
            const double pk = usingStarter() ? 0.8 : (mMeta.size() >= 3 ? (double) mMeta[1] : 0.0);
            seedGain = pk > 1.0e-4 ? 0.6 / pk : 1.0;
        }

        void makeStarter()
        {
            const int n = (int) (0.3 * sr);
            starter.assign ((size_t) n, 0.0f);
            double ph = 0.0;
            for (int i = 0; i < n; ++i)
            {
                const double t = i / sr;
                ph += 1046.5 / sr;
                const double s = sk::sin01 (ph) * 0.7 + sk::sin01 (ph * 2.76) * 0.25 * std::exp (-t * 30.0);
                starter[(size_t) i] = (float) (s * std::min (1.0, t * 2000.0) * std::exp (-t * 14.0) * 0.8);
            }
        }

        void startPlay()
        {
            // PLAY again (or the next hit with Input Hits) while it rings: the notes still sounding fade out over
            // 20 ms and the shine and room ring on under the new play, instead of stopping on the spot
            relLen = std::max (1, (int) (0.02 * sr));
            const bool again = playT >= 0;
            // caught in the closing fade: what still rings starts from where that fade had got to (no jump up)
            const int relFrom = std::max (1, (int) std::lround ((again ? fadeGain : 1.0) * relLen));
            if (again && fadeGain < 1.0) { tailG = std::max (0.0, fadeGain); tailGStep = (1.0 - tailG) / relLen; }
            numNotes = pattern (kind, rarity, notes, chord);
            answers = answersFor (kind, (int) std::lround (rarityF));
            // a take of the new kind (LootTake.h): its melody, rhythm and what leads. PLAY starts from the seed; each Input Hit after it rolls on
            run = notes; look = {};
            if (take::isNew (curSeed))
            {
                tk = take::draw (vary, firstOfSeed ? -1 : tk.melody);
                take::melody (kind, tk.melody, numNotes, notes);
                look = lookOf (tk.colour);
            }
            firstOfSeed = false;
            // and in every take: a few cents, a little loose timing, its own balance and brightness, left to right or right to left
            takeTune = std::pow (2.0, vary.bip() * 6.0 / 1200.0);
            takeSeed = sk::dbToLin (vary.bip() * 1.5); takeChime = sk::dbToLin (vary.bip() * 1.0);
            takeBright = (1.0 + 0.3 * vary.bip()) * look.bright; takeSide = vary.bip() < 0.0 ? -1.0 : 1.0;
            numEv = numNotes + (chord ? 1 : 0);
            const double loose = std::min (0.06 * step, 0.006);
            for (int k = 0; k < numEv; ++k) evT[(size_t) k] = (tk.isNew && k < numNotes ? (long long) (take::when (tk.rhythm, k, numNotes, step) * step * sr) : noteAt (k)) + (k == 0 ? 0 : (long long) (vary.bip() * loose * sr));
            const double ansFrom = (double) noteAt (chord ? numNotes : numNotes - 1) / sr + std::max (0.2, 1.8 * step);
            for (int k = 0; k < answers; ++k) evT[(size_t) numEv++] = (long long) ((ansFrom + k * answerGap()) * sr);
            playT = 0;
            nextNote = 0;
            fadeGain = 1.0;
            ++playCount;
            for (auto& v : voices)
            {
                if (again && v.on) { v.rel = v.rel == 0 ? relFrom : std::min (v.rel, relFrom); }
                else { v.on = false; v.rel = 0; }
            }
            if (! again) clearFlavour();
            flavStut = 0;
            const double last = answers > 0 ? ansFrom + answers * answerGap() : (numNotes + (chord ? 1.0 : 0.0)) * step;
            {   // Corrupted: the first stutter falls somewhere in the run, after the first note has been heard
                const double from = std::clamp (step, 0.09, 0.2), to = std::max (from + 0.08, last);
                stutAt = (long long) ((from + (to - from) * flavNoise()) * sr);
            }
            const double tail = chord ? 1.4 + 0.5 * rarityF : step * 1.5 + 0.25;
            sparkleUntil = (long long) ((last + tail * 0.7) * sr);
            endT = (long long) ((last + tail + 0.4 + (0.6 + 2.4 * rarityF / 4.0 + 1.5 * shineLv) * shineLv * 1.1) * sr);
            if (! usingStarter()) endT = std::max (endT, (long long) ((last + std::min (1.2, seedLen() / sr)) * sr));
            if (slotLen (3) > 0) endT = std::max (endT, (long long) ((last + slotLen (3) / sr / rootRat + 0.5) * sr));
            if (again && shineT >= 0) shineRel = shineRel == 0 ? relFrom : std::min (shineRel, relFrom);
            else { shineT = -1; shineRel = 0; }
            const double subK[6] = { 0.15, 0.3, 0.5, 0.8, 1.0, 1.25 };
            const int rb = std::min (4, (int) std::floor (rarityF)); const double rf = rarityF - (double) rb;
            subAmp = subLv * (subK[rb] + rf * (subK[rb + 1] - subK[rb])) * 0.9;
            for (auto& th : subs) if (th.on) th.rel = th.rel == 0 ? relFrom : std::min (th.rel, relFrom);
            startThump (1.0);
            level = tailLevel = 0.0;
        }

        // the room and everything with a phase, back to the start: the next play is the same take again
        void quietRoom()
        {
            reverb.restart(); shimRing.clear(); shimSh.phi = 0.0; shimHp.s = 0.0; subClick.reset();
            hold.fill (0.0); holdCount = 0.0; flavT = 0;
        }

        void finishPlay()
        {
            playT = -1;
            tailG = 1.0;
            quietRoom();
            for (auto& v : voices) v.on = false;
            for (auto& s : sparks) s.on = false;
            for (auto& t : subs) t.on = false;
            shineT = -1; shineRel = 0;
        }

        void startNote (int k, bool chordVoice, double up = 0.0)
        {
            Voice* v = nullptr;
            for (auto& c : voices) if (! c.on) { v = &c; break; }
            if (v == nullptr) { v = &voices[0]; for (auto& c : voices) if (c.rel > 0 ? v->rel == 0 || c.rel < v->rel : v->rel == 0 && c.n > v->n) v = &c; }   // (the one nearest its end)
            v->on = true;
            v->rel = 0;
            v->chordVoice = chordVoice;
            v->semi = (chordVoice ? run : notes)[(size_t) k] + up;   // (the closing chord is the same in every take)
            v->n = 0;
            const double noteS = chordVoice ? 1.3 + 0.5 * rarityF : step * (1.3 + 0.45 * rarityF) + 0.07;
            v->len = (int) (noteS * (chordVoice ? 1.0 : look.length) * sr);
            v->chimeLen = v->len;
            v->att = (kind == 5 ? 0.012 : 0.0015) * sr;
            const double ratio = rootRat * std::pow (2.0, v->semi / 12.0);
            const double fold = rootRat * std::pow (2.0, folded (v->semi) / 12.0);
            v->seedInc = (usingStarter() ? ratio * (kind == 3 ? 1318.5 : 880.0) / 1046.5 : fold) * takeTune;   // 3.0.0: the tink sounds the chime's note (it was a minor third above)
            v->seedPos = 0.0;
            v->chimeInc = fold * (kind == 7 ? 0.5 : 1.0) * takeTune;
            v->chimePos = 0.0;
            // your own sound may ring on past the note (up to 1.2 s)
            v->seedLen = usingStarter() ? 0 : (int) std::min (1.2 * sr, seedLen() / std::max (0.25, v->seedInc));
            if (! chordVoice && look.length < 1.0) v->seedLen = (int) (v->seedLen * 0.6);
            if (k == numNotes - 1 && ! chordVoice && nextNote < numNotes && slotLen (3) > 0) { shineT = 0; shinePos = 0.0; shineRel = 0; }
            const double baseHz = kind == 7 ? 220.0 : (kind == 3 ? 1318.5 : 880.0);
            v->f = baseHz * ratio * takeTune;
            v->bright = takeBright;
            while (v->f > 9000.0) v->f *= 0.5;
            v->ph = v->mph = 0.0;
            v->amp = (chordVoice ? 0.55 : 1.0) * (k == 0 && ! chordVoice ? 1.0 : sk::dbToLin (vary.bip() * 0.8));
            if (! chordVoice) v->amp *= look.gain;
            // the run climbs across the stereo field
            const double pos = numNotes > 1 ? ((double) k / (numNotes - 1) * 2.0 - 1.0) * takeSide : 0.0;
            const double pan = chordVoice ? pos * 0.6 * width : pos * 0.7 * width;
            double gl, gr;
            sk::panGains (pan, gl, gr);
            spatial.place (v->pan, pan * 1.1, 0.0, gl, gr);
            // a little burst of sparkle on each note
            const double heap = chordVoice || ! tk.isNew || tk.glitter == take::spread ? 1.0 : (k == (tk.glitter == take::onFirst ? 0 : numNotes - 1) ? numNotes : 0.0);
            const int burst = (int) std::lround (sparkleLv * (1.0 + rarityF) * (chordVoice ? 0.5 : 1.0) * heap);
            for (int i = 0; i < burst; ++i) spawnSpark (1.0);
            lastVoice = (int) (v - voices.data());
            if (look.octave && ! chordVoice && up == 0.0) startOctave (*v);
        }

        // the octave colour: the note again, an octave up and quieter
        void startOctave (const Voice& from)
        {
            for (auto& c : voices)
            {
                if (c.on) continue;
                c = from;
                c.f *= 2.0; while (c.f > 9000.0) c.f *= 0.5;
                c.seedInc *= 2.0; c.chimeInc *= 2.0; c.seedLen /= 2;
                c.amp *= 0.5;
                return;
            }
        }

        // one note of Mythic's answer: the last notes again, an octave up (Error keeps falling), left and right by turns
        void startAnswer (int k)
        {
            const int from = std::max (0, numNotes - answers);
            startNote (std::min (from + k, numNotes - 1), false, kind == 7 ? 0.0 : 12.0);
            Voice& v = voices[(size_t) lastVoice];
            v.amp *= 0.62;
            v.len = v.chimeLen = (int) (0.9 * sr);
            const double pan = std::clamp ((k & 1 ? 0.95 : -0.95) * takeSide * width, -1.0, 1.0);
            double gl, gr;
            sk::panGains (pan, gl, gr);
            spatial.place (v.pan, pan * 1.6, 0.35, gl, gr);
        }

        void spawnSpark (double ampK)
        {
            for (auto& s : sparks)
            {
                if (s.on) continue;
                s.on = true; s.n = 0; s.ph = 0.0;
                s.f = rng.range (4200.0, 11500.0);
                s.decay = rng.range (0.02, 0.09) * (1.0 + 0.3 * rarityF);
                s.len = (int) (s.decay * 6.0 * sr);
                s.amp = sparkleLv * rng.range (0.06, 0.15) * ampK;
                if (slotLen (2) > 0)
                {
                    // a tiny high fleck of your sparkle sound
                    s.inc = std::pow (2.0, rng.range (0.5, 2.0));
                    s.pos = rng.range (0.0, std::max (1.0, slotLen (2) - s.len * s.inc - 2.0));
                    s.amp *= 2.5;
                }
                const double pan = rng.bip() * std::min (1.0, width);
                double gl, gr;
                sk::panGains (pan, gl, gr);
                spatial.place (s.pan, pan * 1.4, rng.range (0.0, 0.7), gl, gr);
                return;
            }
        }

        inline double voiceSample (Voice& v)
        {
            const double t = (double) v.n / sr;
            const double u = (double) v.n / v.chimeLen;
            double env = 0.0;
            if (v.n < v.chimeLen)
            {
                env = std::min (1.0, v.n / std::max (1.0, v.att));
                env *= std::exp (-u * (v.chordVoice ? 3.5 : 4.5));
                if (u > 0.85) env *= (1.0 - u) / 0.15;
            }

            // your sound, pitched to the note: the starter tink follows the chime's
            // envelope; your own sound rings out on its own
            double s;
            if (v.seedLen > 0)
            {
                const double su = (double) v.n / v.seedLen;
                const double senv = v.n < v.seedLen ? std::min (1.0, v.n / 48.0) * (su > 0.8 ? (1.0 - su) / 0.2 : 1.0) * std::exp (-su * 1.2) : 0.0;
                s = seedSmp (v.seedPos) * seedGain * seedLv * takeSeed * 1.1 * senv * v.amp;
            }
            else s = seedSmp (v.seedPos) * seedGain * seedLv * takeSeed * 0.8 * env * v.amp;
            v.seedPos += v.seedInc;
            double layered = 0.0;

            // the chime: your own chime sound, pitched to the note
            if (chimeLv > 0.001 && slotLen (1) > 0)
            {
                layered += slotSmp (1, v.chimePos) * slotGain (1) * chimeLv * 0.8;
                v.chimePos += v.chimeInc;
            }
            // or the built-in chime, in this kind's timbre
            else if (chimeLv > 0.001)
            {
                double c = 0.0;
                const double f = v.f * (kind == 4 ? 1.0 + 0.012 * sk::sin01 (t * 6.0) : 1.0);
                v.ph += f / sr;
                if (v.ph >= 1.0) v.ph -= 1.0;
                const double p = v.ph;
                switch (kind)
                {
                    case 0: case 4: case 7:   // square-ish: odd harmonics
                        c = sk::sin01 (p) + (sk::sin01 (p * 3.0) / 3.0 + sk::sin01 (p * 5.0) / 5.0 + sk::sin01 (p * 7.0) / 7.0) * v.bright;
                        c *= kind == 7 ? 0.5 : 0.45;
                        break;
                    case 1: case 6:           // glassy / metallic FM
                    {
                        const double ratio = kind == 1 ? 2.76 : 3.5;
                        v.mph += f * ratio / sr;
                        if (v.mph >= 1.0) v.mph -= 1.0;
                        const double index = ((kind == 1 ? 0.25 : 0.45) * std::exp (-t * 6.0) + 0.05) * v.bright;
                        c = sk::sin01 (p + index * sk::sin01 (v.mph)) * 0.6;
                        break;
                    }
                    case 2:                   // brassy: a few harmonics, darker
                        c = (sk::sin01 (p) + (0.5 * sk::sin01 (p * 2.0) + 0.33 * sk::sin01 (p * 3.0) + 0.2 * sk::sin01 (p * 4.0)) * v.bright) * 0.4;
                        break;
                    case 5:                   // soft
                        c = (sk::sin01 (p) + 0.3 * v.bright * sk::sin01 (p * 2.0)) * 0.5;
                        break;
                    default:                  // menu blip
                        c = (sk::sin01 (p) + 0.15 * v.bright * sk::sin01 (p * 2.0)) * 0.6;
                        break;
                }
                layered += c * chimeLv * 0.5;
            }
            if (++v.n >= std::max (v.len, v.seedLen)) v.on = false;
            if (tk.isNew && ! v.chordVoice) { s *= look.yours; layered *= look.chime; }
            return s * 1.15 + layered * takeChime * env * v.amp * 1.15;
        }

        void startRecording()
        {
            recording = true;
            recLen = 0;
            recPeak = 0.0;
            quiet = 0;
            // a few milliseconds from before the hit, so its attack is kept
            const int pre = (int) (0.008 * sr);
            for (int i = pre - 1; i >= 0; --i) writeRec (preRing.readInt (i));
        }

        void writeRec (double x)
        {
            if (recLen >= cap) return;
            recBuf[(size_t) recLen++] = (float) x;
            recPeak = std::max (recPeak, std::abs (x));
        }

        void recordSample (double x, bool onset)
        {
            writeRec (x);
            const double e = recEnv.process (x);
            if (recLen > (int) (0.08 * sr) && e < recPeak * 0.004) ++quiet; else quiet = 0;
            // a hit ends when it dies away, when the next hit starts, or after 1.5 s
            const bool nextHit = onset && recLen > (int) (0.15 * sr);
            if (recLen >= std::min (cap, (int) (1.5 * sr)) || quiet > (int) (0.15 * sr) || nextHit)
            {
                recording = false;
                // the next hit's first moment is not part of this one: end 12 ms before it was heard
                const int heard = nextHit ? recLen - (int) (0.012 * sr) : recLen;
                if (nextHit)
                {
                    recPeak = 0.0;
                    for (int i = 0; i < heard; ++i) recPeak = std::max (recPeak, (double) std::abs (recBuf[(size_t) i]));
                }
                takeLen = sk::take::tidy (recBuf.data(), nullptr, heard, recPeak, 0.0, sr, false);
                recPending = std::max (1, (int) (4.0 * sr));   // (Lock Randomness switched on during the hit: the take is dropped after 4 s)
                installTake();
            }
        }

        // The finished take goes into its slot as soon as the memory is ours.
        void installTake()
        {
            if (! captureAllowed) { if (--recPending == 0) armed = false; return; }
            recPending = 0;
            armed = false;
            cutLoot();   // what still rings plays from this slot
            std::copy (recBuf.begin(), recBuf.begin() + takeLen, mAudio.begin() + (long) capSlot * cap);
            mMeta[(size_t) (capSlot * 3)] = (float) takeLen;
            mMeta[(size_t) (capSlot * 3 + 1)] = (float) recPeak;
            mMeta[(size_t) (capSlot * 3 + 2)] = 1.0f;
            lastCapSlot = capSlot;
            ++captures; ++slotCaptures[(size_t) capSlot];
            ++memVersion;
            updateSeedGain();
            measureSlots();
            seedStreams();
            startPlay();   // play it straight back as loot
        }

        //======================================================================
        double sr = 48000.0;
        int cap = 192000;
        std::vector<float> mAudio, mMeta, starter, recBuf;
        sk::Rng rng, vary;   // sparkles and the thump's click; what makes one take differ from the next
        unsigned int curSeed = 1;
        std::array<std::vector<float>, 8> flavRing, flavHist;   // the Flavour's delay lines and the stutter's
        int flavMask = 8191;
        std::array<double, 8> flavLp {}, flavSrc {};
        int flavW = 0, flavH = 0, flavStut = 0, flavStutLen = 0; long long flavT = 0, stutAt = 0; double flavHold = 0.0, flavDust = 0.0, dustEnv = 0.0; uint32_t flavR = 12345u;
        sk::Env fastEnv, slowEnv, recEnv;
        sk::Ring preRing;
        int holdoff = 0, recLen = 0, quiet = 0, memVersion = 0, playCount = 0, capSlot = 0, captures = 0, lastCapSlot = 0, recPending = 0, takeLen = 0, sinceAllowed = 1 << 28;
        std::array<int, 4> slotCaptures {};
        double recPeak = 0.0;
        bool armed = false, recording = false, captureAllowed = true, inputTrig = false, dirty = true, chord = false;
        std::array<float, kNumParams> last {};

        int kind = 0, rarity = 2, numNotes = 0, nextNote = 0, flavour = 0;
        double rarityF = 2.0, flavAmt = 0.6;
        double rootRat = 1, step = 0.07, seedLv = 0.7, chimeLv = 0.6, sparkleLv = 0.5, shineLv = 0.4, subLv = 0.35, retro = 0;
        // the dry level glides over 10 ms (it clicked when switched); the first value is taken at once
        double passG = -1.0;
        inline double glidePass (double to) { const double st = 100.0 / sr; if (passG < 0.0) passG = to; else passG += std::max (-st, std::min (st, to - passG)); return passG; }
        double width = 1, dryAmt = 1, outGain = 1, seedGain = 1, bits = 32768.0;
        std::array<float, MAXN> notes {};

        long long playT = -1, endT = 0, sparkleUntil = 0, shineT = -1;
        std::array<long long, MAXN + 1 + NANS> evT {};   // when each note, the chord and the answer fall
        int numEv = 0, answers = 0, subNow = 0, cutLen = 0, cutFrom = 1;
        double takeTune = 1, takeSeed = 1, takeChime = 1, takeBright = 1, takeSide = 1;
        std::array<double, sk::MaxV> lastV {}, cutV {};
        std::array<Thump, 4> subs {};
        int lastVoice = 0;
        take::Take tk; take::Look look; std::array<float, MAXN> run {};   // this take; run: the Kind's own notes
        static constexpr double kOwnRef = 13.5;   // slotRms 1/13.5 is as loud as the built-in tink
        std::array<double, 2> slotRms {};
        bool firstOfSeed = true, freshSeed = false, takeWanted = false;
        double shinePos = 0.0;
        int relLen = 960, shineRel = 0;   // a retrigger's fade of the old notes and your own shine
        double tailG = 1.0, tailGStep = 0.0;   // the room's way back up from a closing fade a retrigger caught
        double fadeGain = 1, subAmp = 0, level = 0, tailLevel = 0;
        std::array<Voice, NV> voices {};
        std::array<Spark, NS> sparks {};
        sk::Biquad subClick;
        sk::Pan centre;

        std::array<double, sk::MaxV> hold {};
        double holdN = 1.0, holdCount = 0.0;

        sk::Ring shimRing;
        sk::Shifter shimSh;
        sk::Lp1 shimHp;
        sk::Fdn8 reverb;
        sk::Spatial spatial;
        sk::Bus bus, tailBus;
        sk::Limiter limiter;
    };
}
