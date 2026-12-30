#pragma once

// Scour engine: plain C++ (no JUCE). Extreme restoration and removal: nine modules, each with Remove (to 400 %), Delta and Ghost.
//
// The front pair of the track (or the one channel of a mono track) goes through two stages in the chosen Order:
//   the time stage (ScourTime.h): De-click and De-crackle on a predictive model, the hum notches; LT samples late (N / 2)
//   the spectral stage (ScourSpectral.h): Denoise, De-reverb, De-ess on one shared STFT; N samples late
// 0.8.0: the nine modules run in any order (ScourParams.h Chain). Modules that stand together share a stage where they can: the pre-stage's four
// in the order it runs them, De-click and Crackle & Hum either way round, and the spectral three in any order. So a chain is a row of
// units (Plan), each with its own delay: P for a pre-stage, LT for a time stage, N for a spectral one. The latency is their sum: P + LT + N in
// the eight ready-made Orders (67 ms at 44.1 / 48 kHz), more in one that pulls a stage apart (at worst 4 P + 2 LT + 3 N). Every module's removed part comes out of its stage lined up with the rest:
//   the main output = Original x a + Scoured x b + the sum of each module's removed part x its weight
//   Delta (any module; Keep in the code): only those modules' removed parts. Otherwise Morph: 0 the original, 50 the scoured sound plus the Ghosts in the
//   mix, 100 everything that was removed (straight lines in between).
//   Ghost Out on Channels 3-4: the Ghosts go to the track's third and fourth channels (in the host's order) and not into the mix.
// The other channels of a surround track pass through, delayed to stay in line. A change of the units (not of the
// spectral three among themselves) fades out, waits for the pipes to fill, and fades back in.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "SkMeter.h"
#include "ScourParams.h"
#include "ScourLearn.h"
#include "ScourPre.h"
#include "ScourSpectral.h"
#include "ScourTime.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>
#include <string>
#include <vector>

namespace scr
{
    // UI events (the dropped sound's print comes over in pieces)
    enum Event { evPrintBegin = 1, evPrintData = 2, evPrintEnd = 3, evClearPrint = 4 };

    // What changed: a spectrogram of everything the modules removed (the original minus the scoured sound, aligned), 16 columns a second, the last 10 s
    constexpr int kChgCols = 160, kChgBands = 48;
    struct ChangeMap
    {
        std::uint8_t cols[kChgCols][kChgBands] = {};
        int pos = 0;
        void prepare (double sr)
        {
            sr_ = sr; N = 1; while (N < (int) (sr / 12.0)) N <<= 1;
            hop = std::max (256, (int) (sr / 16.0));
            fft.init (N); win.assign ((size_t) N, 0.0); buf.assign ((size_t) N, 0.0); re.assign ((size_t) N, 0.0); im.assign ((size_t) N, 0.0);
            for (int i = 0; i < N; ++i) win[(size_t) i] = std::sqrt (0.5 - 0.5 * std::cos (6.283185307179586 * i / N));
            bandOf.assign ((size_t) (N / 2 + 1), -1);
            for (int k = 1; k <= N / 2; ++k)
            {
                const double f = (double) k * sr / N;
                if (f >= 30.0 && f < 20000.0) bandOf[(size_t) k] = std::min (kChgBands - 1, (int) (kChgBands * std::log (f / 30.0) / std::log (20000.0 / 30.0)));
            }
            reset();
        }
        void reset() { std::memset (cols, 0, sizeof cols); pos = 0; w = 0; cnt = 0; std::fill (buf.begin(), buf.end(), 0.0); }
        inline void push (double d)
        {
            buf[(size_t) w] = d; w = (w + 1) % N;
            if (++cnt >= hop) { cnt = 0; analyse(); }
        }
    private:
        void analyse()
        {
            for (int i = 0; i < N; ++i) { re[(size_t) i] = buf[(size_t) ((w + i) % N)] * win[(size_t) i]; im[(size_t) i] = 0.0; }
            fft.run (re.data(), im.data(), false);
            double acc[kChgBands] = {}; int cntB[kChgBands] = {};
            for (int k = 1; k <= N / 2; ++k)
            {
                const int b = bandOf[(size_t) k]; if (b < 0) continue;
                acc[b] += (re[(size_t) k] * re[(size_t) k] + im[(size_t) k] * im[(size_t) k]) / (0.5 * N); ++cntB[b];
            }
            for (int b = 0; b < kChgBands; ++b)
            {
                const double db = cntB[b] > 0 ? 10.0 * std::log10 (std::max (1.0e-20, acc[b] / cntB[b])) : -120.0;
                cols[pos][b] = (std::uint8_t) std::clamp ((int) std::lround ((db + 100.0) * (255.0 / 90.0)), 0, 255);
            }
            pos = (pos + 1) % kChgCols;
        }
        double sr_ = 48000.0; int N = 4096, hop = 3000, w = 0, cnt = 0;
        Fft fft; std::vector<double> win, buf, re, im; std::vector<int> bandOf;
    };

    // a chain as the stages that run it (0.8.0)
    struct Plan
    {
        enum Kind { kPre = 0, kTime, kSpec };
        struct Unit
        {
            int kind = kPre, inst = 0;              // which stage, and which copy of it
            unsigned mods = 0;                      // the modules in it (a bit each)
            bool clicksFirst = true;                // a time stage with both: De-click before the hum
            int spec[3] = {}, nSpec = 0;            // a spectral stage's modules, in turn
            bool has (int m) const { return ((mods >> m) & 1u) != 0; }
            bool same (const Unit& o) const { return kind == o.kind && inst == o.inst && mods == o.mods && clicksFirst == o.clicksFirst; }
        };
        Unit u[kModules]; int n = 0;

        static int kindOf (int m) { return m == mNoise || m == mReverb || m == mEss ? kSpec : (m == mClick || m == mHum ? kTime : kPre); }
        static int preRank (int m) { return m == mClip ? 0 : (m == mBleed ? 1 : (m == mPlosive ? 2 : 3)); }   // the order inside one pre-stage
        static Plan of (const Chain& c)
        {
            Plan p; int nPre = 0, nTime = 0, last = -1;
            for (int i = 0; i < kModules; ++i)
            {
                const int m = c[(size_t) i], k = kindOf (m);
                const bool joins = p.n > 0 && p.u[p.n - 1].kind == k && (k != kPre || preRank (m) > last);
                if (! joins) { p.u[p.n] = Unit(); p.u[p.n].kind = k; p.u[p.n].inst = k == kPre ? nPre++ : (k == kTime ? nTime++ : 0); if (k == kTime) p.u[p.n].clicksFirst = m == mClick; ++p.n; }
                auto& x = p.u[p.n - 1];
                x.mods |= 1u << m;
                if (k == kSpec) x.spec[x.nSpec++] = m;
                if (k == kPre) last = preRank (m);
            }
            // the first spectral copy is Denoise's (it holds the prints and the noise it has followed)
            int next = 1;
            for (int i = 0; i < p.n; ++i) if (p.u[i].kind == kSpec) p.u[i].inst = p.u[i].has (mNoise) ? 0 : next++;
            // a stage with the hum alone counts as clicks first: its crackle repair runs before the notches
            for (int i = 0; i < p.n; ++i) if (p.u[i].kind == kTime && p.u[i].mods == (1u << mHum)) p.u[i].clicksFirst = true;
            return p;
        }
        bool sameUnits (const Plan& o) const { if (n != o.n) return false; for (int i = 0; i < n; ++i) if (! u[i].same (o.u[i])) return false; return true; }
        int latency (int P, int LT, int N) const { int L = 0; for (int i = 0; i < n; ++i) L += u[i].kind == kPre ? P : (u[i].kind == kTime ? LT : N); return L; }
        const Unit& with (int m) const { for (int i = 0; i < n; ++i) if (u[i].has (m)) return u[i]; return u[0]; }
    };
    // the latency of a chain, in samples
    inline int latencyOf (const Chain& c, double sr) { const int N = fftSizeFor (sr); return Plan::of (c).latency (PreStage::delayFor (sr), N / 2, N); }

    // one scoured channel pair (or one channel): the whole engine; the Dsp below runs one of these for every pair of the track
    class Dsp;
    class Core
    {
        friend class Dsp;
    public:
        int idx = 0;
        static constexpr int kBands = Spectral::kBands, kMaxBins = 4097;
        struct View
        {
            float inLevel = 0.0f, outLevel = 0.0f;
            float inDb[kBands] = {}, outDb[kBands] = {}, remDb[3][kBands] = {}, printDb[kBands] = {};   // remDb: Denoise, De-reverb, De-ess
            float rt[Spectral::kRt] = {};
            std::uint8_t chg[kChgCols][kChgBands] = {}; int chgPos = 0;          // what changed (newest column at chgPos - 1)
            float abGainDb = 0.0f; bool abOn = false;                              // A/B: the original's level match, and whether it is the one playing
            bool humLearning = false, humLearned = false, humLearnOk = false; float humLearnSec = 0.0f, humF0 = 50.0f; int humHarmonics = 8, humSerial = 0;
            float clipsPerSec = 0.0f, plRedDb = 0.0f, wnRedDb = 0.0f;   // De-clip: runs repaired a second; De-plosive and Wind: dB down now
            float esRedDb = 0.0f, humHz = 50.0f, clicksPerSec = 0.0f, cracklesPerSec = 0.0f, humRemoved = 0.0f;
            int harmonics = 0, source = 0, mask = 3, slots = 2;
            bool learning = false, learnedValid = false, droppedValid = false, ghostPairOk = false, flushing = false;
            float learnSec = 0.0f, latencyMs = 0.0f;
            double sr = 48000.0;
        };

        Core() { stage.assign ((size_t) kMaxBins, -200.0f); }

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            N = fftSizeFor (sr); LT = N / 2;
            for (auto& s : spec) s.prepare (sr, N);
            for (auto& t : clk) for (auto& c : t) c.prepare (sr, LT);
            for (auto& h : hum) h.prepare (sr);
            mains.prepare (sr);
            for (auto& q : pre) q.prepare (sr);
            P = pre[0].delay(); chg.prepare (sr); hl.prepare (sr);
            cAbG = 1.0 - std::exp (-1.0 / (0.3 * sr));
            const int L = maxLatencySamples();
            for (auto& d : origD) d.alloc (L);
            for (auto& a : remD) for (auto& d : a) d.alloc (L);
            for (auto& d : passD) d.alloc (L);
            for (auto& s : specD) for (auto& a : s) for (auto& d : a) d.alloc (L);
            for (auto& d : humD) d.alloc (LT);
            c10 = 1.0 - std::exp (-1.0 / (0.01 * sr));
            cached = false; humDirty = true;
            reset();
            if (staged.v.load (std::memory_order_acquire)) applyStaged();
        }
        void reset()
        {
            for (auto& s : spec) s.reset();
            for (auto& t : clk) for (auto& c : t) c.reset();
            for (auto& h : hum) h.reset();
            mains.reset();
            for (auto& q : pre) q.reset();
            chg.reset(); hl.reset(); mtO.reset(); mtB.reset(); abG = abGT = 1.0; abMix = abMixT; abCnt = 0;
            for (auto& d : origD) d.clear();
            for (auto& d : passD) d.clear();
            clearDelays();
            fade = 1.0; flush = 0; cur = want; L = cur.latency (P, LT, N); passFade = 1.0; fresh = true; stageSettings();
            aO = aOT; bC = bCT; for (int m = 0; m < kModules; ++m) { wTm[m] = wTmT[m]; wTg[m] = wTgT[m]; }
            gOut = gOutT; inPk = outPk = 0.0; statN = 0; humCnt = 0;
        }
        // the sound starts over; what was learned or dropped stays
        void restart() { reset(); for (auto& s : spec) s.restart(); cached = false; weightsDirty = true; humDirty = true; humCnt = 0; }
        void regenerate (unsigned int) {}
        void setOutput (sk::OutMode, double) {}
        void command (int) {}
        int getLatencySamples() const { return want.latency (P, LT, N); }
        int maxLatencySamples() const { return 4 * P + 2 * LT + 3 * N; }
        // the channels this core scours (b = -1: one channel), the ghost pair's channels (-1: none), and the track's mask
        void setChannels (int m, int a, int b, int g0, int g1)
        {
            mask = m == 0 ? 3 : m;
            int n = 0; for (int c = 0; c < 8; ++c) if ((mask >> c) & 1) ++n;
            slots = n; chA = a; chB = b < 0 ? 0 : b; stereo = b >= 0; gp0 = g0; gp1 = g1;
            weightsDirty = true;
        }

        void setParams (const float* v)
        {
            if (staged.v.load (std::memory_order_acquire)) applyStaged();
            if (cached && std::memcmp (v, last, sizeof last) == 0 && ! weightsDirty) return;
            std::memcpy (last, v, sizeof last); cached = true;
            auto& s = spec[0].set;   // (the other copies follow it: stageSettings)
            for (int m = 0; m < kModules; ++m)
            {
                on[m] = v[modOn (m)] > 0.5f && v[modBypass (m)] < 0.5f; remove[m] = std::max (0.0, (double) v[modRemove (m)] * 0.01);
                keep[m] = on[m] && v[modKeep (m)] > 0.5f;
                ghost[m] = on[m] && v[modGhost (m)] > kGhostOff + 0.05f ? std::pow (10.0, v[modGhost (m)] / 20.0) : 0.0;
                s.remove[m] = remove[m];
            }
            {
                auto& q = preSet;
                q.clipOn = on[mClip]; q.clipRemove = remove[mClip]; q.clipLevelDb = v[pCpLevel]; q.clipRunMs = v[pCpRun];
                q.plOn = on[mPlosive]; q.plRemove = remove[mPlosive]; q.plFreq = v[pPlFreq]; q.plSens = v[pPlSens] * 0.01;
                q.wnOn = on[mWind]; q.wnRemove = remove[mWind]; q.wnFreq = v[pWnFreq]; q.wnSens = v[pWnSens] * 0.01;
                q.blOn = on[mBleed]; q.blRemove = remove[mBleed]; q.blMaxDb = v[pBlMax]; q.blLenMs = v[pBlLen]; q.blSpeed = v[pBlSpeed] * 0.01;
            }
            abMixT = v[pAB] > 0.5f ? 1.0 : 0.0;
            {   // the hum learner: on starts listening, off reads what it heard
                const bool wantLearn = v[pHmLearn] > 0.5f;
                if (wantLearn && ! hl.isActive()) hl.begin();
                else if (! wantLearn && hl.isActive()) { hl.end(); humLearnOk = hl.ok; if (hl.ok) { learnedF0 = hl.f0; learnedHarm = hl.harmonics; humLearned = true; humDirty = true; } ++humSerial; }
            }
            morph = std::clamp ((double) v[pMorph] * 0.01, 0.0, 1.0);
            const int ord = std::clamp ((int) std::lround (v[pOrder]), 0, kOwnOrder);
            want = Plan::of (chainOf (ord, (int) std::lround (v[pChain])));
            if (fresh && ord == kOwnOrder) { cur = want; L = cur.latency (P, LT, N); }   // nothing has played yet: start in it (the ready-made ones keep the fade they always had)
            else for (int i = 0; i < cur.n; ++i)          // the spectral three among themselves change without a fade
                if (cur.u[i].kind == Plan::kSpec) for (int j = 0; j < want.n; ++j)
                    if (want.u[j].kind == Plan::kSpec && want.u[j].mods == cur.u[i].mods) std::copy (want.u[j].spec, want.u[j].spec + 3, cur.u[i].spec);
            ghostOut = (int) std::lround (v[pGhostOut]);
            gOutT = std::pow (10.0, v[pOutput] / 20.0);
            s.source = std::clamp ((int) std::lround (v[pNzSource]), 0, 2); s.learn = v[pNzLearn] > 0.5f; s.freeze = v[pNzFreeze] > 0.5f;
            s.smooth = v[pNzSmooth] * 0.01; s.floorDb = v[pNzFloor]; s.printTrimDb = v[pNzPrintTrim];
            s.tailMs = v[pRvTail]; s.decay = v[pRvDecay]; s.autoDecay = v[pRvAuto] > 0.5f; s.rvFloorDb = v[pRvFloor]; s.rvSmooth = v[pRvSmooth] * 0.01;
            s.esFreq = v[pEsFreq]; s.esRangeDb = v[pEsRange]; s.esSens = v[pEsSens] * 0.01;
            clickW = std::max (2, (int) std::lround (v[pClWidth] * 0.001 * sr));
            mainsSel = (int) std::lround (v[pHmMains]); humFine = v[pHmFine]; humHarm = (int) std::lround (v[pHmHarm]); humWidth = v[pHmWidth];
            crackle = v[pHmCrackle] * 0.01;
            humDirty = true;
            computeWeights();
            stageSettings();
            weightsDirty = false;
        }

        bool ghostActive() const { return ghostPairActive; }
        void event (int type, float a, float b, float c)
        {
            if (type == evPrintBegin) { stageSr = a; stageK = std::clamp ((int) b, 2, kMaxBins); std::fill (stage.begin(), stage.end(), -200.0f); }
            else if (type == evPrintData) { const int i = (int) a; if (i >= 0 && i < stageK) stage[(size_t) i] = b; if (i + 1 >= 0 && i + 1 < stageK) stage[(size_t) (i + 1)] = c; }
            else if (type == evPrintEnd) { if (stageK > 1 && stageSr > 1000.0) spec[0].setDropPrint (stage.data(), stageK, stageSr); }
            else if (type == evClearPrint) spec[0].clearPrints ((int) a);
        }

        // the learned and dropped prints are saved with the session
        std::string saveExtra (bool header = true) const
        {
            std::string out = header ? "scour1\n" : "";
            const std::string sfx = idx > 0 ? "@" + std::to_string (idx) : std::string();
            char buf[48];
            auto line = [&] (const char* tag, int c)
            {
                std::vector<float> db; spec[0].printDb (c, db);
                std::snprintf (buf, sizeof buf, "%s%s %.1f %d", tag, sfx.c_str(), spec[0].printRate (c), (int) db.size()); out += buf;
                for (float x : db) { std::snprintf (buf, sizeof buf, " %.2f", (double) x); out += buf; }
                out += "\n";
            };
            if (spec[0].learnedValid) { line ("L0", 0); line ("L1", 1); }
            if (spec[0].dropValid && idx == 0) line ("D", 2);
            if (humLearned) { std::snprintf (buf, sizeof buf, "H%s %.4f %d\n", sfx.c_str(), learnedF0, learnedHarm); out += buf; }
            return out;
        }
        bool loadExtra (const std::string& text)
        {
            if (staged.v.load (std::memory_order_acquire)) return false;    // the last one is not taken in yet: the processor tries again
            std::istringstream is (text);
            std::string tag; is >> tag;
            const bool ours = tag == "scour1";                                  // anything else is taken as empty
            int got = 0; bool hasHum = false;
            while (ours && is >> tag)
            {
                if (tag[0] == 'H')   // the learned hum: H[@owner] f0 harmonics
                {
                    double f = 0.0; int hm = 0; is >> f >> hm;
                    const auto at2 = tag.find ('@'); const int ow = at2 != std::string::npos ? std::atoi (tag.c_str() + at2 + 1) : 0;
                    if (is && ow == idx && f >= 15.0 && f <= 500.0 && hm >= 1 && hm <= 40) { stHumF0 = f; stHumHarm = hm; hasHum = true; }
                    continue;
                }
                double r = 0.0; int k = 0; is >> r >> k;
                if (k < 2 || k > kMaxBins || r < 1000.0) break;
                std::vector<float> db ((size_t) k);
                for (auto& x : db) is >> x;
                if (! is) break;
                int owner = 0; const auto at = tag.find ('@');
                if (at != std::string::npos) { owner = std::atoi (tag.c_str() + at + 1); tag.resize (at); }
                if (tag == "L0" && owner == idx) { stL[0] = db; stSr = r; got |= 1; }
                else if (tag == "L1" && owner == idx) { stL[1] = db; stSr = r; got |= 2; }
                else if (tag == "D") { stD = db; stDSr = r; got |= 4; }
            }
            // a state is the whole set: what it does not hold is forgotten (a session without a print loads without one)
            pendLearned = (got & 3) == 3 ? 1 : 0;
            pendDrop = (got & 4) != 0 ? 1 : 0;
            pendHum = hasHum ? 1 : 0;
            if (got == 0 && ! hasHum && ! spec[0].learnedValid && ! spec[0].dropValid && ! humLearned) return true;   // nothing to bring or take away
            staged.v.store (1, std::memory_order_release);
            return true;
        }

        void fillView (View& vw) const
        {
            vw.inLevel = (float) std::min (1.0, inPk); vw.outLevel = (float) std::min (1.0, outPk);
            // the spectrum goes in at the first spectral stage of the chain and comes out of the last; each module's part is its own stage's
            const Spectral *first = nullptr, *last = nullptr;
            for (int i = 0; i < cur.n; ++i) if (cur.u[i].kind == Plan::kSpec) { last = &spec[(size_t) cur.u[i].inst]; if (first == nullptr) first = last; }
            const Spectral& sr2 = spec[(size_t) cur.with (mReverb).inst]; const Spectral& se = spec[(size_t) cur.with (mEss).inst];
            std::memcpy (vw.inDb, first->dIn, sizeof vw.inDb); std::memcpy (vw.outDb, last->dOut, sizeof vw.outDb);
            std::memcpy (vw.remDb[0], spec[0].dRem[0], sizeof vw.remDb[0]); std::memcpy (vw.remDb[1], sr2.dRem[1], sizeof vw.remDb[1]); std::memcpy (vw.remDb[2], se.dRem[2], sizeof vw.remDb[2]);
            std::memcpy (vw.printDb, spec[0].dPrint, sizeof vw.printDb);
            for (int b = 0; b < Spectral::kRt; ++b) vw.rt[b] = (float) sr2.rt[b];
            vw.esRedDb = (float) se.esRed; vw.humHz = (float) humF0; vw.harmonics = hum[0].harmonics();
            vw.clicksPerSec = (float) clkRate; vw.cracklesPerSec = (float) crkRate; vw.humRemoved = (float) humLevel;
            vw.source = spec[0].sourceInUse; vw.learning = spec[0].set.learn; vw.learnedValid = spec[0].learnedValid; vw.droppedValid = spec[0].dropValid;
            vw.learnSec = (float) (spec[0].learnFrames * (N / 4) / sr);
            vw.mask = mask; vw.slots = slots; vw.ghostPairOk = gp0 >= 0 || ghostPossible; vw.flushing = flush > 0 || fade < 1.0;
            std::memcpy (vw.chg, chg.cols, sizeof vw.chg); vw.chgPos = chg.pos; vw.abOn = abMixT > 0.5; vw.abGainDb = (float) (20.0 * std::log10 (std::max (1.0e-6, abGT)));
            vw.humLearning = hl.isActive(); vw.humLearned = humLearned; vw.humLearnOk = humLearnOk; vw.humLearnSec = (float) hl.seconds(); vw.humF0 = (float) learnedF0; vw.humHarmonics = learnedHarm; vw.humSerial = humSerial;
            vw.latencyMs = (float) (1000.0 * L / sr); vw.clipsPerSec = (float) clipRate; vw.plRedDb = (float) pre[cur.with (mPlosive).inst].plRedDb; vw.wnRedDb = (float) pre[cur.with (mWind).inst].wnRedDb; vw.sr = sr;
        }

        void process (double inL, double inR, double* o) { double i8[8] = { inL, inR }; processMulti (i8, 2, o); }

        void processMulti (const double* in, int, double* o)
        {
            if (humDirty || ++humCnt >= 2048) { humCnt = 0; humDirty = false; updateHum(); }
            // glides
            aO += (aOT - aO) * c10; bC += (bCT - bC) * c10; gOut += (gOutT - gOut) * c10;
            for (int m = 0; m < kModules; ++m) { wTm[m] += (wTmT[m] - wTm[m]) * c10; wTg[m] += (wTgT[m] - wTg[m]) * c10; }
            // a change of the units: fade out, empty the pipes, fade in
            fresh = false;
            if (! want.sameUnits (cur))
            {
                // (the channels that only pass keep playing unless their delay has to change with the latency)
                const double st = 1.0 / (0.01 * sr); const bool moves = want.latency (P, LT, N) != L;
                if (flush > 0) --flush;
                else
                {
                    fade -= st; if (moves) passFade -= st;
                    if (fade <= 0.0) { fade = 0.0; if (! moves || passFade <= 0.0) { if (moves) passFade = 0.0; adopt(); } }
                }
            }
            else if (flush > 0) --flush;
            else { if (fade < 1.0) fade = std::min (1.0, fade + 1.0 / (0.01 * sr)); if (passFade < 1.0) passFade = std::min (1.0, passFade + 1.0 / (0.01 * sr)); }

            const double xA = clean (in[chA]), xB = stereo ? clean (in[chB]) : 0.0;
            double ip = std::max (std::abs (xA), std::abs (xB));
            const int nch = stereo ? 2 : 1;
            mains.push (xA + xB);
            if (hl.isActive()) hl.push (xA + xB);
            double orig[2] = { origD[0].push (xA, L), origD[1].push (xB, L) };
            double cl[2] = { xA, xB }, rT[kModules][2] = {}, wm[2] = {}, wg[2] = {};
            const double tc = on[mClick] && remove[mClick] > 0.0 ? 8.0 / remove[mClick] : 0.0;
            const double tk = on[mHum] && crackle > 0.0 && remove[mHum] > 0.0 ? 6.0 / (crackle * remove[mHum]) : 0.0;
            const int maxCrk = std::max (3, (int) std::lround (0.0003 * sr));
            const bool clampLong = remove[mClick] > 2.0;
            const double humR = on[mHum] ? remove[mHum] : 0.0;
            // the units in turn; what each module removed waits (left samples) until the sound that went on has come out of the rest
            int left = L;
            for (int i = 0; i < cur.n; ++i)
            {
                const auto& un = cur.u[i];
                if (un.kind == Plan::kPre)
                {
                    left -= P;
                    double y[2] = {}, rem[4][2] = {};
                    pre[un.inst].push (cl, nch, y, rem);
                    static constexpr int modOf[4] = { mClip, mPlosive, mWind, mBleed };
                    for (int c = 0; c < nch; ++c) { cl[c] = y[c]; for (int k = 0; k < 4; ++k) if (un.has (modOf[k])) rT[modOf[k]][c] = remD[modOf[k]][c].push (rem[k][c], left); }
                }
                else if (un.kind == Plan::kTime)
                {
                    left -= LT;
                    const bool hasClick = un.has (mClick), hasHum = un.has (mHum);
                    const double tcU = hasClick ? tc : 0.0, tkU = hasHum ? tk : 0.0;
                    for (int c = 0; c < nch; ++c)
                    {
                        double y = 0.0, rC = 0.0, rK = 0.0, rH = 0.0;
                        auto& ck = clk[un.inst][c];
                        const bool notch = hasHum && (humR > 0.0 || hum[c].active());
                        if (un.clicksFirst)
                        {
                            double t; ck.push (cl[c], tcU, tkU, clickW, maxCrk, clampLong, t, rC, rK);
                            y = notch ? hum[c].process (t, rH) : t;
                        }
                        else
                        {
                            const double t = notch ? hum[c].process (cl[c], rH) : cl[c];
                            rH = humD[c].push (rH, LT);
                            ck.push (t, tcU, tkU, clickW, maxCrk, clampLong, y, rC, rK);
                        }
                        cl[c] = y;
                        if (hasClick) rT[mClick][c] = remD[mClick][c].push (rC, left);
                        if (hasHum) { rT[mHum][c] = remD[mHum][c].push (rH + rK, left); humLevel = std::max (humLevel * 0.99995, std::abs (rH)); }
                    }
                }
                else
                {
                    left -= N;
                    double sOut[2], m2[2], g2[2];
                    spec[(size_t) un.inst].push (cl[0], stereo ? cl[1] : 0.0, sOut, m2, g2);
                    for (int c = 0; c < nch; ++c) { cl[c] = sOut[c]; wm[c] += specD[un.inst][c][0].push (m2[c], left); wg[c] += specD[un.inst][c][1].push (g2[c], left); }
                }
            }
            for (int c = 0; c < 8; ++c) o[c] = 0.0;
            double op = 0.0, gh[2] = {}, yv[2] = {};
            for (int c = 0; c < nch; ++c)
            {
                double y = aO * orig[c] + bC * cl[c] + wm[c] + wTm[mClick] * rT[mClick][c] + wTm[mHum] * rT[mHum][c];
                double g = wg[c] + wTg[mClick] * rT[mClick][c] + wTg[mHum] * rT[mHum][c];
                for (int m = kOldModules; m < kModules; ++m) { y += wTm[m] * rT[m][c]; g += wTg[m] * rT[m][c]; }
                y *= gOut * fade; g *= gOut * fade;
                if (! std::isfinite (y) || ! std::isfinite (g)) { y = g = 0.0; bad = true; }
                yv[c] = y; gh[c] = g;
            }
            // A/B: the original at the scoured sound's loudness (K-weighted over 3 s), crossfaded over 10 ms
            mtB.process (yv[0], yv[1]); mtO.process (orig[0], orig[1]);
            if (++abCnt >= 256)
            {
                abCnt = 0;
                const double lb = mtB.shortTerm(), lo = mtO.shortTerm();
                if (lb > -70.0 && lo > -70.0) abGT = std::clamp (std::pow (10.0, (lb - lo) / 20.0), 0.03, 30.0);
            }
            abG += (abGT - abG) * cAbG; abMix += (abMixT - abMix) * c10; if (std::abs (abMix - abMixT) < 1.0e-5) abMix = abMixT;
            for (int c = 0; c < nch; ++c)
            {
                double y = yv[c];
                if (abMix > 0.0) y += abMix * (orig[c] * abG * fade - y);
                o[c == 0 ? chA : chB] = y; op = std::max (op, std::abs (y));
            }
            { double d = 0.0; for (int c = 0; c < nch; ++c) d += orig[c] - cl[c]; chg.push (clean (d / nch)); }
            // the other channels pass, in line
            for (int c = 0; c < 8; ++c)
            {
                if (c == chA || (stereo && c == chB) || ! ((mask >> c) & 1)) continue;
                o[c] = passD[c].push (clean (in[c]), L) * passFade;
            }
            if (ghostPairActive)
            {
                ghOut[0] = gh[0]; ghOut[1] = stereo ? gh[1] : gh[0];   // the Dsp adds them to the track's channels 3 and 4
                op = std::max ({ op, std::abs (gh[0]), std::abs (gh[1]) });
            }
            inPk = std::max (ip, inPk * 0.9997); outPk = std::max (op, outPk * 0.9997);
            if (bad) { bad = false; reset(); }
            // clicks and crackles a second, for the window
            if (++statN >= (int) (sr * 0.5))
            {
                statN = 0;
                int c1 = 0, c2 = 0; for (auto& t : clk) for (auto& k : t) { c1 += k.clicks; c2 += k.crackles; k.clicks = k.crackles = 0; }
                clkRate = 2.0 * c1; crkRate = 2.0 * c2; double cf = 0.0; for (auto& q : pre) { cf += q.clipsFound; q.clipsFound = 0.0; } clipRate = 2.0 * cf;
            }
        }

    private:
        struct Delay
        {
            std::vector<double> b; int n = 1, w = 0;
            void alloc (int len) { n = len + 2; b.assign ((size_t) n, 0.0); w = 0; }
            void clear() { std::fill (b.begin(), b.end(), 0.0); w = 0; }
            inline double push (double x, int d) { b[(size_t) w] = x; const double y = b[(size_t) (w >= d ? w - d : w - d + n)]; if (++w >= n) w = 0; return y; }
        };
        static double clean (double x) { return std::isfinite (x) ? x : 0.0; }

        void clearDelays()
        {
            for (auto& a : remD) for (auto& d : a) d.clear();
            for (auto& q : specD) for (auto& a : q) for (auto& d : a) d.clear();
            for (auto& d : humD) d.clear();
        }

        // the new units take over (the sound is faded out)
        void adopt()
        {
            const Plan was = cur; cur = want; L = cur.latency (P, LT, N);
            // a pre-stage that stays first with the same modules plays on; the others start empty, with what they have learned
            const bool preStays = cur.u[0].kind == Plan::kPre && cur.u[0].same (was.u[0]);
            const int bl0 = was.with (mBleed).inst, bl1 = cur.with (mBleed).inst, rv0 = was.with (mReverb).inst, rv1 = cur.with (mReverb).inst;
            if (bl0 != bl1) pre[bl0].swapLeak (pre[bl1]);                   // (nothing is allocated here)
            for (int i = preStays ? 1 : 0; i < 4; ++i) pre[i].flushAudio();
            for (auto& s : spec) s.flushAudio();                            // (the noise the tracker has learned stays)
            if (rv0 != rv1) spec[(size_t) rv1].takeRoom (spec[(size_t) rv0]);
            for (auto& t : clk) for (auto& c : t) c.reset();
            for (auto& h : hum) h.reset();
            for (auto& d : origD) d.clear();
            clearDelays();
            stageSettings();
            for (int i = 0; i < cur.n; ++i) if (cur.u[i].kind == Plan::kSpec && ! cur.u[i].same (was.with (cur.u[i].spec[0]))) { auto& s = spec[(size_t) cur.u[i].inst]; s.settle(); s.clearRemoved(); }
            flush = preStays ? L - P : L;
        }

        // hand every copy of a stage its own modules
        void stageSettings()
        {
            for (int i = 0; i < 4; ++i)
            {
                auto q = preSet; bool in[4] = {};
                for (int k = 0; k < cur.n; ++k) if (cur.u[k].kind == Plan::kPre && cur.u[k].inst == i) { in[0] = cur.u[k].has (mClip); in[1] = cur.u[k].has (mPlosive); in[2] = cur.u[k].has (mWind); in[3] = cur.u[k].has (mBleed); }
                q.clipOn = q.clipOn && in[0]; q.plOn = q.plOn && in[1]; q.wnOn = q.wnOn && in[2]; q.blOn = q.blOn && in[3];
                pre[i].set = q;
            }
            for (int i = 1; i < 3; ++i) { spec[(size_t) i].set = spec[0].set; spec[(size_t) i].set.nOrder = 0; spec[(size_t) i].set.learn = false; }
            for (int k = 0; k < cur.n; ++k)
            {
                if (cur.u[k].kind != Plan::kSpec) continue;
                auto& s = spec[(size_t) cur.u[k].inst].set;
                s.nOrder = cur.u[k].nSpec; std::copy (cur.u[k].spec, cur.u[k].spec + 3, s.order);
                for (int m = 0; m < kModules; ++m) s.on[m] = on[m] && (cur.u[k].has (m) || cur.u[k].nSpec == 3);
            }
        }

        void computeWeights()
        {
            ghostPairActive = ghostOut == 1 && gp0 >= 0;
            const bool toPair = ghostOut == 1 && (gp0 >= 0 || ghostPossible);   // no third and fourth channel on the track: the Ghosts stay in the mix (as the window says)
            bool keepAny = false; for (int m = 0; m < kModules; ++m) keepAny = keepAny || keep[m];
            double wM[kModules], wG[kModules];
            for (int m = 0; m < kModules; ++m)
            {
                const double gl = ghost[m];
                const double gMix = toPair ? 0.0 : gl, gPair = toPair ? gl : 0.0;
                wG[m] = gPair;
                if (keepAny) wM[m] = keep[m] ? 1.0 : 0.0;
                else if (morph <= 0.5) wM[m] = 2.0 * morph * gMix;
                else { const double t = 2.0 * (morph - 0.5); wM[m] = (1.0 - t) * gMix + t * (on[m] ? 1.0 : 0.0); }
            }
            if (keepAny) { aOT = 0.0; bCT = 0.0; }
            else if (morph <= 0.5) { aOT = 1.0 - 2.0 * morph; bCT = 2.0 * morph; }
            else { aOT = 0.0; bCT = 1.0 - 2.0 * (morph - 0.5); }
            auto& s = spec[0].set;
            for (int m = 0; m < kModules; ++m) { s.wMain[m] = wM[m]; s.wGhost[m] = wG[m]; wTmT[m] = wM[m]; wTgT[m] = wG[m]; }
            s.ghostPair = ghostPairActive;
        }

        void updateHum()
        {
            const bool learned = mainsSel == 3 && humLearned;
            const double base = learned ? learnedF0 : (mainsSel == 1 ? 50.0 : (mainsSel == 2 ? 60.0 : (mains.sixty() ? 60.0 : 50.0)));
            humF0 = std::max (20.0, base + humFine);
            for (auto& h : hum) h.set (humF0, learned ? learnedHarm : humHarm, humWidth, on[mHum] ? remove[mHum] : 0.0);
        }

        void applyStaged()
        {
            if (spec[0].bins() < 2) return;
            if (pendLearned == 1 && stL[0].size() > 1 && stL[1].size() > 1)
            {
                spec[0].setLearnedPrint (0, stL[0].data(), (int) stL[0].size(), stSr);
                spec[0].setLearnedPrint (1, stL[1].data(), (int) stL[1].size(), stSr);
            }
            else if (pendLearned == 0) spec[0].clearPrints (1);
            if (pendDrop == 1 && stD.size() > 1) spec[0].setDropPrint (stD.data(), (int) stD.size(), stDSr);
            else if (pendDrop == 0) spec[0].clearPrints (2);
            if (pendHum == 1) { learnedF0 = stHumF0; learnedHarm = stHumHarm; humLearned = true; humDirty = true; }
            else if (pendHum == 0 && humLearned) { humLearned = false; humDirty = true; }
            pendLearned = pendDrop = pendHum = -1;
            staged.v.store (0, std::memory_order_release);
        }

        double sr = 48000.0;
        int N = 2048, LT = 1024;
        float last[kNumParams] = {};
        bool cached = false, weightsDirty = true, humDirty = true, bad = false;
        int mask = 3, slots = 2, chA = 0, chB = 1, gp0 = -1, gp1 = -1; bool stereo = true;
        std::vector<Spectral> spec { 3 };          // Denoise's is always the first; the others run when an order splits the three
        Clicks clk[2][2];                          // [copy][channel]
        Hum hum[2];
        MainsGuess mains;
        PreStage pre[4]; PreStage::Set preSet; int P = 154; double clipRate = 0.0;
        ChangeMap chg; HumLearn hl; bool humLearned = false, humLearnOk = false; double learnedF0 = 50.0; int learnedHarm = 8, humSerial = 0;
        sk::LoudMeter mtO, mtB; double abMix = 0.0, abMixT = 0.0, abG = 1.0, abGT = 1.0, cAbG = 0.001; int abCnt = 0;
        Delay remD[kModules][2];                   // what each module removed, waiting for the rest of the chain
        Delay origD[2], passD[8], specD[3][2][2], humD[2];
        // settings
        bool on[kModules] = {}, keep[kModules] = {};
        double remove[kModules] = {}, ghost[kModules] = {};
        double morph = 0.5; int ghostOut = 0; bool ghostPairActive = false;
        double gOutT = 1.0, gOut = 1.0, aOT = 0.0, aO = 0.0, bCT = 1.0, bC = 1.0, c10 = 0.01;
        double wTmT[kModules] = {}, wTm[kModules] = {}, wTgT[kModules] = {}, wTg[kModules] = {};
        int clickW = 96, mainsSel = 0, humHarm = 8, humCnt = 0; double humFine = 0.0, humWidth = 2.0, crackle = 0.0, humF0 = 50.0, humLevel = 0.0;
        Plan cur = Plan::of (chainOf (0, 0)), want = cur;   // the units running now, and the ones asked for
        int L = 3226; bool fresh = true; double passFade = 1.0, fade = 1.0; int flush = 0;
        double ghOut[2] = {};
        bool ghostPossible = false;
        double inPk = 0.0, outPk = 0.0, clkRate = 0.0, crkRate = 0.0; int statN = 0;
        // prints coming in
        std::vector<float> stage; double stageSr = 0.0; int stageK = 0;
        std::vector<float> stL[2], stD; double stSr = 48000.0, stDSr = 48000.0; int pendLearned = -1, pendDrop = -1;   // -1 nothing staged, 0 forget, 1 take
        double stHumF0 = 50.0; int stHumHarm = 8, pendHum = -1;
        struct Flag   // copyable (the kit copies the engine for Lock Randomness)
        {
            std::atomic<int> v { 0 };
            Flag() = default;
            Flag (const Flag& o) : v (o.v.load()) {}
            Flag& operator= (const Flag& o) { v.store (o.v.load()); return *this; }
        };
        Flag staged;
    };

    // The saved text (saveExtra) with its dropped print replaced, or with every print taken out. The window hands these back to the
    // processor, so a dropped file is kept even when the host is not running audio.
    inline std::string withoutPrints (const std::string& text, bool learnedToo)
    {
        std::istringstream is (text);
        std::string line, out = "scour1\n";
        while (std::getline (is, line))
        {
            if (line.empty() || line == "scour1") continue;
            if (line[0] == 'D' || (learnedToo && line[0] == 'L')) continue;
            out += line; out += '\n';
        }
        return out;
    }
    inline std::string withDropPrint (const std::string& text, const std::vector<float>& db, double sr)
    {
        std::string out = withoutPrints (text, false);
        char buf[48];
        std::snprintf (buf, sizeof buf, "D %.1f %d", sr, (int) db.size()); out += buf;
        for (float x : db) { std::snprintf (buf, sizeof buf, " %.2f", (double) x); out += buf; }
        out += "\n";
        return out;
    }

    // the engine the kit sees: a Core for every pair of the track (front, centre, surround, rear), the LFE passing through
    class Dsp
    {
    public:
        using View = Core::View;
        static constexpr int kBands = Core::kBands, kMaxBins = Core::kMaxBins;
        Dsp() { cores.resize (4); for (int i = 0; i < 4; ++i) cores[(size_t) i].idx = i; }

        // Lock Randomness restarts the engine in place: the kit's clean copy held no prints and wiped them
        static constexpr bool kRestartsInPlace = true;
        void restart() { for (auto& c : cores) c.restart(); }

        void prepare (double sr) { for (auto& c : cores) c.prepare (sr); }
        void reset() { for (auto& c : cores) c.reset(); }
        void regenerate (unsigned int) {}
        void setOutput (sk::OutMode, double) {}
        void command (int) {}
        int getLatencySamples() const { return cores[0].getLatencySamples(); }
        int maxLatencySamples() const { return cores[0].maxLatencySamples(); }
        void setParams (const float* v) { for (auto& c : cores) c.setParams (v); }
        void event (int type, float a, float b, float c) { for (auto& k : cores) k.event (type, a, b, c); }
        std::string saveExtra() const
        {
            std::string s = cores[0].saveExtra (true);
            for (int j = 1; j < nJobs; ++j) s += cores[(size_t) j].saveExtra (false);
            return s;
        }
        bool loadExtra (const std::string& text)
        {
            bool ok = true;
            for (auto& c : cores) ok = c.loadExtra (text) && ok;
            return ok;
        }
        void fillView (View& vw) const { cores[0].fillView (vw); vw.slots = nSlots; vw.mask = mask; }

        void setLayoutMask (int m)
        {
            mask = m == 0 ? 3 : m;
            int list[8], n = 0;
            for (int c = 0; c < 8; ++c) if ((mask >> c) & 1) list[n++] = c;
            nSlots = n;
            const int g0 = n >= 4 ? list[2] : -1, g1 = n >= 4 ? list[3] : -1;
            nJobs = 0;
            for (int c = 0; c < 8; ++c) owner[c] = -1;
            auto job = [&] (int a, int b)
            {
                owner[a] = nJobs; if (b >= 0) owner[b] = nJobs;
                cores[(size_t) nJobs].setChannels (mask, a, b, nJobs == 0 ? g0 : -1, nJobs == 0 ? g1 : -1);
                ++nJobs;
            };
            auto has = [&] (int c) { return (mask >> c) & 1; };
            if (has (0) && has (1)) job (0, 1); else if (has (0)) job (0, -1); else if (has (1)) job (1, -1);
            if (has (2)) job (2, -1);
            if (has (4) && has (5)) job (4, 5); else if (has (4)) job (4, -1); else if (has (5)) job (5, -1);
            if (has (6) && has (7)) job (6, 7); else if (has (6)) job (6, -1); else if (has (7)) job (7, -1);
            if (nJobs == 0) job (list[0], -1);   // only an LFE: scour it
            for (int j = 0; j < nJobs; ++j) cores[(size_t) j].ghostPossible = g0 >= 0;
            gp0 = nJobs > 0 ? g0 : -1; gp1 = g1;
        }

        void process (double inL, double inR, double* o) { double i8[8] = { inL, inR }; processMulti (i8, 2, o); }
        void processMulti (const double* in, int n, double* o)
        {
            double t[4][8];
            for (int j = 0; j < nJobs; ++j) cores[(size_t) j].processMulti (in, n, t[j]);
            for (int c = 0; c < 8; ++c) o[c] = ((mask >> c) & 1) ? t[owner[c] >= 0 ? owner[c] : 0][c] : 0.0;
            if (cores[0].ghostActive() && gp0 >= 0)   // the Ghosts join whatever the track already carries on its channels 3 and 4
            {
                o[gp0] += cores[0].ghOut[0]; o[gp1] += cores[0].ghOut[1];
            }
        }

    private:
        std::vector<Core> cores;
        int mask = 3, nSlots = 2, nJobs = 1, gp0 = -1, gp1 = -1, owner[8] = {};
    };
}
