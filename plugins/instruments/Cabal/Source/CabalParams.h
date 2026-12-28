#pragma once

// Cabal: ONE table of every control. Indices 0 .. kNumParams-1 are host parameters (ids fixed for good once released);
// kNumParams .. kNumControls-1 are "soft" controls: the same ParamInfo, saved in CabalState::soft, never shown to the host.
// The window, the matrix, presets, undo, randomise and MIDI learn all address a control by this one index.

#include "SkParams.h"
#include "CabalSpirit.h"
#include "LegionModels.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <deque>
#include <string>
#include <vector>

namespace cnc
{
    // ---- engine dials: host value 0..1, shown and handed to the engine in these units
    struct DialInfo { const char* name; float lo, hi, def; const char* unit; float centre; int decimals; };   // centre: value at 0.5 (0 = linear)
    enum { srcTab = 0, ownTab = 6 };
    inline const char* const kEngineName[kEngines + 1] = { "Relic", "Codex", "Dust", "Iron", "Strings", "Breath", "Choir", "Flame", "Idol", "Witness", "Legion", "Geiger", "Noise", "Empty" };
    inline const char* const kEngineKind[kEngines + 1] = { "Resynth", "Wavetable", "Granular", "Modal", "String", "Wind", "Vocal", "FM", "Analog", "Sampler", "Models", "Counter", "Noise", "" };
    inline const char* const kOwnTab[kEngines] = { "Partials", "Warp", "Grain", "Body", "String", "Reed", "Singers", "Operators", "Sync", "Zones", "Shape", "Tube", "Band" };

    inline const DialInfo kDial[kEngines][kDials] = {
        { {"Position",0,100,0,"%",0,0},{"Speed",-400,400,100,"%",0,0},{"Jitter",0,100,0,"%",0,0},{"Smooth",0,100,10,"%",0,0},{"Formant",-24,24,0,"st",0,1},{"Tone",100,20000,20000,"Hz",1400,0},
          {"Count",1,512,256,"",64,0},{"Tilt",-12,12,0,"dB",0,1},{"Stretch",-5,5,0,"%",0,2},{"Blur",0,100,0,"%",0,0},{"Breath",0,200,100,"%",0,0},{"Warmth",0,100,0,"%",0,0} },
        { {"Frame",0,127,0,"",0,1},{"Morph",0,100,0,"%",0,0},{"Spread",0,32,0,"",0,1},{"Jitter",0,100,0,"%",0,0},{"Low cut",0,128,0,"",16,0},{"High cut",200,20000,20000,"Hz",2000,0},
          {"Bend",-100,100,0,"%",0,0},{"Sync",1,16,1,"x",3,2},{"Fold",0,100,0,"%",0,0},{"Phase",0,360,0,"deg",0,0},{"Tilt",-12,12,0,"dB",0,1},{"Odd / Even",-100,100,0,"%",0,0} },
        { {"Position",0,100,20,"%",0,1},{"Spray",0,2000,200,"ms",200,0},{"Scan",-200,200,0,"%",0,0},{"Density",0.5f,400,20,"/s",20,1},{"Pitch",-24,24,0,"st",0,2},{"Stereo",0,100,60,"%",0,0},
          {"Size",2,1000,120,"ms",120,0},{"Fifths",0,100,0,"%",0,0},{"Octaves",0,100,0,"%",0,0},{"Tune",0,100,0,"ct",0,0},{"Volume",0,100,10,"%",0,0},{"Reverse",0,100,0,"%",0,0} },
        { {"Hardness",0,100,50,"%",0,0},{"Contact",0.1f,10,2,"ms",1.5f,1},{"Noise",0,100,10,"%",0,0},{"Decay",0.02f,30,3,"s",2,2},{"Damping",0,100,30,"%",0,0},{"Modes",8,64,32,"",0,0},
          {"Place",0,100,30,"%",0,0},{"Mic place",0,100,70,"%",0,0},{"Size",-24,24,0,"st",0,1},{"Stretch",-50,50,0,"%",0,0},{"Couple",0,100,10,"%",0,0},{"Stereo",0,100,50,"%",0,0} },
        { {"Place",0,50,18,"%",0,1},{"Force",0,100,50,"%",0,0},{"Width",0.2f,10,2,"mm",2,1},{"Scrape",0,100,10,"%",0,0},{"Pickup",0,50,25,"%",0,1},{"Body mix",0,100,60,"%",0,0},
          {"Decay",0.1f,30,4,"s",3,2},{"Damping",0,100,30,"%",0,0},{"Stiffness",0,100,15,"%",0,0},{"Buzz",0,100,0,"%",0,0},{"Size",-12,12,0,"st",0,1},{"Sympathy",0,100,20,"%",0,0} },
        { {"Pressure",0,10,2.5f,"kPa",2.5f,2},{"Vibrato",0,100,0,"ct",0,0},{"Length",-12,12,0,"st",0,1},{"Cone",0,100,50,"%",0,0},{"Bell",10,300,100,"mm",80,0},{"Holes",0,7,0,"",0,0},
          {"Stiffness",0,100,50,"%",0,0},{"Opening",0.1f,5,0.6f,"mm",0.8f,2},{"Damping",0,100,30,"%",0,0},{"Slap",0,100,10,"%",0,0},{"Hiss",0,100,15,"%",0,0},{"Growl",0,100,0,"%",0,0} },
        { {"Vowel",0,100,0,"%",0,0},{"Throat",-12,12,0,"st",0,1},{"Open",0,100,50,"%",0,0},{"Glide",0,1000,80,"ms",120,0},{"Air",0,100,20,"%",0,0},{"Tension",0,100,50,"%",0,0},
          {"Count",1,8,4,"",0,0},{"Scatter",0,50,8,"ct",0,0},{"Timing",0,150,30,"ms",0,0},{"Size mix",0,100,30,"%",0,0},{"Vibrato",0,100,20,"ct",0,0},{"Rate",3,8,5.2f,"Hz",0,1} },
        { {"Level 1",0,100,100,"%",0,0},{"Level 2",0,100,50,"%",0,0},{"Level 3",0,100,0,"%",0,0},{"Level 4",0,100,0,"%",0,0},{"Depth",0,100,50,"%",0,0},{"Feedback",0,100,0,"%",0,0},
          {"Ratio 1",0.25f,32,1,"x",2,2},{"Ratio 2",0.25f,32,1,"x",2,2},{"Ratio 3",0.25f,32,1,"x",2,2},{"Ratio 4",0.25f,32,1,"x",2,2},{"Drift",0,20,0,"ct",0,1},{"Key damp",0,100,30,"%",0,0} },
        { {"Shape 1",0,3,2,"",0,2},{"Level 1",0,100,80,"%",0,0},{"Shape 2",0,3,2,"",0,2},{"Level 2",0,100,0,"%",0,0},{"Sub",0,100,0,"%",0,0},{"Noise",0,100,0,"%",0,0},
          {"Width 1",5,95,50,"%",0,0},{"Tune 1",-36,36,0,"st",0,2},{"Width 2",5,95,50,"%",0,0},{"Tune 2",-36,36,0,"st",0,2},{"Colour",0,3,1,"",0,2},{"Drift",0,20,2,"ct",0,1} },
        { {"Start",0,100,0,"%",0,1},{"End",0,100,100,"%",0,1},{"Speed",-400,400,100,"%",0,0},{"Loop begin",0,100,0,"%",0,1},{"Loop length",0,100,0,"%",0,1},{"Crossfade",0,2000,20,"ms",150,0},
          {"Velocity",0,100,50,"%",0,0},{"Low cut",20,2000,20,"Hz",150,0},{"High cut",200,20000,20000,"Hz",2000,0},{"Grit",0,100,0,"%",0,0},{"Stretch",0,800,0,"%",100,0},{"Release",0,10,10,"s",1,2} },
        { {"Colour",0,100,50,"%",0,0},{"Timbre",0,100,50,"%",0,0},{"Morph",0,100,50,"%",0,0},{"Blend",0,100,0,"%",0,0},{"Drift",0,50,0,"ct",10,1},{"Tone",-12,12,0,"dB",0,1},
          {"Decay",0.02f,20,20,"s",1.5f,2},{"Strike",0,100,80,"%",0,0},{"Grit",0,100,0,"%",0,0},{"Spread",0,100,0,"%",0,0},{"Low cut",10,2000,10,"Hz",150,0},{"High cut",200,20000,20000,"Hz",2000,0} },
        { {"Rate",0.5f,2000,14,"/s",30,0},{"Closeness",0,100,0,"%",0,0},{"Bursts",0,100,15,"%",0,0},{"Tube",400,8000,2200,"Hz",2000,0},{"Ring",0,100,25,"%",0,0},{"Hardness",0,100,65,"%",0,0},
          {"Scatter",0,100,30,"%",0,0},{"Hiss",0,100,15,"%",0,0},{"Speaker",0,100,45,"%",0,0},{"Whine",0,100,0,"%",0,0},{"Width",0,100,30,"%",0,0},{"Key track",0,100,0,"%",0,0} },
        { {"Colour",0,100,40,"%",0,0},{"Grain",0,100,25,"%",0,0},{"Movement",0,100,30,"%",0,0},{"Low cut",20,2000,20,"Hz",200,0},{"High cut",200,20000,16000,"Hz",3000,0},{"Width",0,100,70,"%",0,0},
          {"Resonance",0,100,0,"%",0,0},{"Tone",40,8000,600,"Hz",600,0},{"Key track",0,100,0,"%",0,0},{"Hum",0,100,0,"%",0,0},{"Wobble",0,100,0,"%",0,0},{"Speed",0.05f,8,0.7f,"Hz",0.8f,0} },
    };
    // Breath: the last tab by kind (option 1). Same slots, other words and ranges.
    inline const char* const kBreathTab[3] = { "Reed", "Lips", "Jet" };
    inline const DialInfo kLips[6] = { {"Tension",60,1200,220,"Hz",260,0},{"Opening",0.1f,5,1.4f,"mm",1,2},{"Damping",0,100,30,"%",0,0},{"Buzz",0,100,30,"%",0,0},{"Hiss",0,100,15,"%",0,0},{"Growl",0,100,0,"%",0,0} };
    inline const DialInfo kJet[6]  = { {"Width",0,100,50,"%",0,0},{"Distance",2,15,6,"mm",0,1},{"Damping",0,100,30,"%",0,0},{"Chiff",0,100,20,"%",0,0},{"Hiss",0,100,25,"%",0,0},{"Growl",0,100,0,"%",0,0} };
    // Source tab by mode: bowed strings, lips and flute have their own first six
    inline const DialInfo kBowedSrc[6] = { {"Place",0,50,12,"%",0,1},{"Force",0,100,50,"%",0,0},{"Speed",1,100,20,"cm/s",20,0},{"Rosin",0,100,50,"%",0,0},{"Pickup",0,50,25,"%",0,1},{"Body mix",0,100,60,"%",0,0} };
    inline const DialInfo kLipsSrc[6]  = { {"Pressure",0,10,2.5f,"kPa",2.5f,2},{"Vibrato",0,100,0,"ct",0,0},{"Length",-12,12,0,"st",0,1},{"Cone",0,100,20,"%",0,0},{"Bell",10,300,110,"mm",80,0},{"Mute",0,100,0,"%",0,0} };
    inline const DialInfo kFluteSrc[6] = { {"Pressure",0,1.6f,0.4f,"kPa",0.4f,2},{"Vibrato",0,100,10,"ct",0,0},{"Length",-12,12,0,"st",0,1},{"Cone",0,100,0,"%",0,0},{"Bell",10,300,20,"mm",80,0},{"Holes",0,7,0,"",0,0} };
    // Legion: the first three dials are named by the model
    inline const DialInfo& legionDial (int model, int d)
    {
        struct Names { DialInfo i[kModels][3]; Names() { for (int m = 0; m < kModels; ++m) for (int k = 0; k < 3; ++k) i[m][k] = { kModel[m].dial[k], 0, 100, 50, "%", 0, 0 }; } };
        static const Names all; return all.i[model < 0 ? 0 : model >= kModels ? kModels - 1 : model][d];
    }
    // The first dial of Forged's four models picks one of a few things: its name, or nothing for any other dial
    inline const char* legionWord (const DialInfo* d, float v)
    {
        static const char* const blow[] = { "Steel", "Armour", "Wood", "Stone", "Body", "Glass", "Drum" }, * const swing[] = { "Blade", "Staff", "Chain", "Arrow", "Cloth", "Heavy" },
                               * const horns[] = { "Low brass", "Horns", "Machine" }, * const iron[] = { "Bowed", "Spin up", "Spin down", "Suck" };
        static const struct { const char* const* name; int n; } list[4] = { { blow, 7 }, { swing, 6 }, { horns, 3 }, { iron, 4 } };
        for (int m = 0; m < 4; ++m) if (d == &legionDial (kFirstOrganic + m, 0)) return list[m].name[std::max (0, std::min (list[m].n - 1, (int) (v * 0.01f * (float) list[m].n)))];
        return nullptr;
    }
    // mode = the layer's option 1 (sOpt + 0), rounded: Strings 0 plucked, 1 bowed; Breath 0 reed, 1 lips, 2 flute; Legion the model; ignored by the others
    inline const DialInfo& dialInfo (int engine, int d, int mode = 0)
    {
        if (engine == eStrings && mode == 1 && d < 6) return kBowedSrc[d];
        if (engine == eBreath && mode == 1) return d < 6 ? kLipsSrc[d] : kLips[d - 6];
        if (engine == eBreath && mode == 2) return d < 6 ? kFluteSrc[d] : kJet[d - 6];
        if (engine == eLegion && d < 3) return legionDial (mode, d);
        return kDial[engine < 0 || engine >= kEngines ? 0 : engine][d];
    }
    // normalised <-> own unit; a power curve through centre at 0.5
    inline float warp (float n, float lo, float hi, float c) { n = n < 0 ? 0 : n > 1 ? 1 : n; if (c <= lo || c >= hi) return lo + (hi - lo) * n; return lo + (hi - lo) * std::pow (n, std::log ((c - lo) / (hi - lo)) / std::log (0.5f)); }
    inline float unwarp (float v, float lo, float hi, float c) { float t = (v - lo) / (hi - lo); t = t < 0 ? 0 : t > 1 ? 1 : t; if (c <= lo || c >= hi) return t; return std::pow (t, std::log (0.5f) / std::log ((c - lo) / (hi - lo))); }

    // ---- host parameters
    enum LayerP { lDial = 0, lLevel = 12, lPan, lBalance, lDrive, lOct, lSemi, lFine, lKeyFollow, lA, lD, lS, lR, lUniVoices, lUniDetune, lUniBlend, lUniWidth, lMute, lSolo, kLayerP };
    enum FilterP { fCutoff, fReso, fDrive, fOwn, fMix, fPan, fLevel, fKey, kFilterP };
    enum Fx { xDrive, xChorus, xTransient, xEq, xComp, xTape, xDelay, xGrain, xAfter, xReverb, kFx };
    constexpr int kFxDials[kFx] = { 6, 8, 6, 27, 19, 6, 19, 6, 6, 8 };   // the last dial of each is Mix
    constexpr int fxFirst (int f) { int s = 0; for (int i = 0; i < f; ++i) s += kFxDials[i] + 1; return s; }   // each effect: On, then its dials
    // The effects' later dials, kept after every older control so that those keep their places. Every default leaves the older sound as it was.
    //   Drive: low, mid, high drive, low split, high split    Chorus: sync    Transient: attack 1-4, sustain 1-4    EQ: range 1-8, threshold 1-8
    //   Compressor: auto makeup    Tape stop: spin back    Delay: reverse 1-4, tone 1-4    Grain: pitch, feedback, sync    Afterimage: noise
    //   Reverb: freeze, shimmer, ducking
    constexpr int kFxMore[kFx] = { 5, 1, 8, 16, 1, 1, 8, 3, 1, 3 };
    constexpr int fxMoreFirst (int f) { int s = 0; for (int i = 0; i < f; ++i) s += kFxMore[i]; return s; }
    constexpr int kFxMoreAll = fxMoreFirst (kFx);
    enum EnvP { nDelay, nA, nHold, nD, nS, nR, nCurve, nVel, kEnvP };
    enum LfoP { oRate, oDepth, kLfoP };
    enum TieP { yOn, yAmount, yTone, yThresh, kTieP };

    constexpr int pLayers = 0;
    constexpr int pFilters = pLayers + kLayers * kLayerP;
    constexpr int pFilterBalance = pFilters + 2 * kFilterP;
    constexpr int pMacros = pFilterBalance + 1;
    constexpr int pPadX = pMacros + 8, pPadY = pPadX + 1, pCloseness = pPadX + 2, pPadSpread = pPadX + 3, pPadSmooth = pPadX + 4, pPadFloor = pPadX + 5, pPadDepth = pPadX + 6;
    constexpr int pFx = pPadX + 7;
    constexpr int pSendA = pFx + fxFirst (kFx), pReturnA = pSendA + 1, pSendB = pSendA + 2, pReturnB = pSendA + 3, pFxMix = pSendA + 4, pFxOut = pSendA + 5;
    constexpr int pEnvs = pSendA + 6;              // ENV 2 to 4
    constexpr int pLfos = pEnvs + 3 * kEnvP;
    constexpr int pMain = pLfos + 6 * kLfoP, pCeiling = pMain + 1;
    constexpr int pTies = pCeiling + 1;
    constexpr int pRows = pTies + kTies * kTieP;   // matrix amounts
#if CABAL_FX
    constexpr int pSpread = pRows + kRows;         // the two filters' stereo spread (the Wide morph type)
    constexpr int pModAmount = pSpread + 2;      // how much the modulators move things, all of it at once (added after the spreads)
    constexpr int pInput = pSpread + 3;          // the effect's own, after everything the two share: the instrument skips them by their ids
    enum { pInLevel = pInput, pInPan, pInFilter, pInMute, pInSolo, pInTrig, pInThresh, pInHold, pInMix, kInputEnd };
    constexpr int pFxMore = kInputEnd;
#else
    constexpr int pSpread = pRows + kRows;         // the two filters' stereo spread (the Wide morph type)
    constexpr int pModAmount = pSpread + 2;        // how much the modulators move things, all of it at once (added after the spreads)
    constexpr int pFxMore = pSpread + 3;
#endif
    constexpr int kNumParams = pFxMore + kFxMoreAll;

    constexpr int layerP (int l, int p) { return pLayers + l * kLayerP + p; }
    constexpr int filterP (int f, int p) { return pFilters + f * kFilterP + p; }
    constexpr int fxOn (int f) { return pFx + fxFirst (f); }
    constexpr int fxP (int f, int d) { return pFx + fxFirst (f) + 1 + d; }
    constexpr int fxM (int f, int d) { return pFxMore + fxMoreFirst (f) + d; }
    constexpr int eqBand (int b, int k) { return fxP (xEq, b * 3 + k); }        // k: freq, gain (slope on the cut bands), Q; then Scale, Output, Mix
    constexpr int delayLine (int n, int k) { return fxP (xDelay, n * 3 + k); }  // k: time, level, pan; then Feedback, Low cut, High cut, Ducking, Waver, Width, Mix
    constexpr int envP (int e, int p) { return pEnvs + (e - 1) * kEnvP + p; }   // e 1..3 = ENV 2..4 (ENV 1 is the layer's own amp envelope)
    constexpr int lfoP (int n, int p) { return pLfos + n * kLfoP + p; }
    constexpr int tieP (int t, int p) { return pTies + t * kTieP + p; }
    constexpr int spreadP (int f) { return pSpread + f; }

    // ---- soft controls
    enum LayerS { sEngine, sOpt, sDelay = sOpt + kOpts, sHold, sCurve, sVel, sAmpSync, sAmpLoop, sToF1, sToF2, sToFx, sToDir, sRoot, sStartRand, sKeyLo, sKeyHi, sVelLo, sVelHi, sAzimuth, sDistance, sWidth, sLfe, sRouteNotes, sFromDelay, sSub, sSubOct, sSubShape, sSubDrive, kLayerS };
    enum FilterS { gOn, gType, kFilterS };
    enum LfoS { hShape, hSync, hFeel, hPhase, hRise, hDelay, hSmooth, hMode, hPerVoice, kLfoS };
    enum RndS { rRate, rSpread, rSmooth, rBias, rSeed, rSteps, rSync, kRndS };
    enum SeqS { qSteps, qRate, qSwing, qSmooth, qDepth, qPhase, qFeel, qBoth, qPerVoice, kSeqS };
    enum TieS { zDial4, zAttack, zHold, zRelease, zVel, zBefore, zAfter, zOwn, zWidth, zPick, zNotes, zLowCut, zDelay, zStereo, zMute, kTieS };
    enum FxS { vLane, vA, vB, vC, vLow, vHigh, kFxS };   // lane 0 Main, 1 Send A, 2 Send B; vA..vC the effect's type and switches (fxOptNames); vLow, vHigh: the band split, Hz
    enum Global { uRouting, uMatch, uFiltQuality, uDriveQuality, uPoly, uVoices, uSteal, uSameNote, uGlide, uDrift, uSpread, uVelCurve, uBendUp, uA4,
                  uMpe, uMpeBend, uMpeChannels, uLive, uRender, uModFine, uPartials, uCpuLimit, uStopSilent, uSameRandom,
                  uPadMode, uPadLength, uPadSpeed, uPadRepeat, uPadStart, uPadFollowX, uPadFollowY,
                  uChordOn, uKey, uMode, uChord, uVoicing, uStrum, uStrumDir, uChordSpread, uTilt, uHuman,
                  uArpOn, uStepOn, uArpOrder, uArpRate, uArpFeel, uArpSteps, uArpOct, uArpGate, uArpSwing, uArpRepeat, uLatch, uRetrig, uTempoOwn, uTempo, uPattern, uChainOn, uNextBar,
                  uNotesTo, uStutOn, uStutKey, uStutGrid, uStutBars, uStutNext, uStutAlways, uStutTone, uStutFade, uStutStop, uStutMix,
                  uFollowPad, uFarDull, uSaveLink, uAnalog, uWeight, uRoom, uWidth,
                  uEpic, uBass, uSubGrit, uSubTune, uSubDrop, uSubDecay, uPunch, uTail, uTailTime, uClip, uSwellWait, uSwellLevel, uPlantRate, uPlantSense, uPlantSmooth, uPlantSeed, uSubFilter, uMonoLow, kGlobal };      // uEpic..uClip: CabalEpic.h; the swell: CabalSwell.h

    constexpr int sLayers = kNumParams;
    constexpr int sFilters = sLayers + kLayers * kLayerS;
    constexpr int sEnvs = sFilters + 2 * kFilterS;          // ENV 2..4: sync, loop
    constexpr int sLfos = sEnvs + 3 * 2;
    constexpr int sRnds = sLfos + 6 * kLfoS;
    constexpr int sSeqs = sRnds + 2 * kRndS;
    constexpr int sTies = sSeqs + 2 * kSeqS;
    constexpr int sFx = sTies + kTies * kTieS;
    constexpr int sEqType = sFx + kFx * kFxS;               // 8 bands: type; then 8: channel (L R, Mid, Side)
    constexpr int sGlobal = sEqType + 16;
#if CABAL_FX
    enum InputS { iNote, iPitch, iVel, iAzimuth, iDistance, iWidth, iLfe, kInputS };
    constexpr int sInput = sGlobal + kGlobal, sSends = sInput + kInputS;
    constexpr int inputS (int s) { return sInput + s; }
#else
    constexpr int sSends = sGlobal + kGlobal;
#endif
    // each layer's own Send A and Send B: last in the list, so that nothing before them moved
    constexpr int sTone = sSends + 2 * kLayers, kNumControls = sTone + kLayers;      // then each layer's own filter
    constexpr int kNumSoft = kNumControls - kNumParams;

    constexpr int layerS (int l, int s) { return sLayers + l * kLayerS + s; }
    constexpr int filterS (int f, int s) { return sFilters + f * kFilterS + s; }
    constexpr int envS (int e, int s) { return sEnvs + (e - 1) * 2 + s; }
    constexpr int lfoS (int n, int s) { return sLfos + n * kLfoS + s; }
    constexpr int rndS (int n, int s) { return sRnds + n * kRndS + s; }
    constexpr int seqS (int n, int s) { return sSeqs + n * kSeqS + s; }
    constexpr int tieS (int t, int s) { return sTies + t * kTieS + s; }
    constexpr int fxS (int f, int s) { return sFx + f * kFxS + s; }
    constexpr int glob (int g) { return sGlobal + g; }
    constexpr int layerSend (int l, int k) { return sSends + l * 2 + k; }
    constexpr int layerTone (int l) { return sTone + l; }

    // ---- modulation sources (matrix source and via)
    enum Source { mNone, mVel, mKey, mPress, mSlide, mWheel, mEnv1, mLfo1 = mEnv1 + 4, mRnd1 = mLfo1 + 6, mSeq1 = mRnd1 + 2, mLayer1 = mSeq1 + 2, mMacro1 = mLayer1 + 8, mGest1 = mMacro1 + 8, mFlyAngle = mGest1 + 4, mFlyDistance, mFlySpeed, mFlyCloseness, mPlant1, mPlant4 = mPlant1 + 3, kSources };
    enum Family { famPlayed, famEnv, famLfo, famRnd, famSeq, famLayer, famMacro, famGesture };
    inline int familyOf (int s) { return s >= mPlant1 ? famRnd : s >= mGest1 ? famGesture : s >= mMacro1 ? famMacro : s >= mLayer1 ? famLayer : s >= mSeq1 ? famSeq : s >= mRnd1 ? famRnd : s >= mLfo1 ? famLfo : s >= mEnv1 ? famEnv : famPlayed; }

    // Can a matrix row move it? Of Random's and Steps' settings only those that can change while they run: Random rate (while not synced), spread (its depth) and smooth;
    // Steps rate, swing, smooth and depth. The window must not offer the others as targets.
    inline bool routable (int c)
    {
        if (c >= sRnds && c < sSeqs) { const int k = (c - sRnds) % kRndS; return k == rRate || k == rSpread || k == rSmooth; }
        if (c >= sSeqs && c < sTies) { const int k = (c - sSeqs) % kSeqS; return k == qRate || k == qSwing || k == qSmooth || k == qDepth; }
        if (c >= sGlobal + uPlantRate && c <= sGlobal + uPlantSeed) return false;      // the Plant's own settings
        if (c >= sSends) return false;                                                  // read as they stand: nothing moves them
        if (c == pModAmount) return false;                                              // it scales the rows themselves
        return true;
    }

    // Summoner Link carries 384 controls (SkLink.h) and Cabal has 615: what Puppeteer cannot move. The matrix amounts and the ties (Cabal's own ways of
    // moving things), and what is set once per sound: a layer's octave, key follow, unison voices, mute and solo, the effects' On (their Mix is carried),
    // and the finer dials of the EQ, the compressor, the transient shaper and Env 2 to 4.
    inline bool linkSkips (int c)
    {
        if (c < pFilters) { const int k = c % kLayerP; return k == lOct || k == lKeyFollow || k == lUniVoices || k == lMute || k == lSolo; }
        if (c >= pTies && c < pSpread) return true;
        if (c >= pEnvs && c < pLfos) { const int k = (c - pEnvs) % kEnvP; return k == nDelay || k == nHold || k == nCurve || k == nVel; }
        for (int f = 0; f < kFx; ++f) if (c == fxOn (f)) return true;
        if (c >= fxP (xComp, 7) && c < fxP (xComp, 18)) return true;       // the two splits and the three bands
        if (c >= fxM (xDrive, 3) && c < fxM (xComp, 1)) return true;       // the drive's splits, chorus sync, the transient's bands, the EQ's ranges and thresholds, auto makeup
        return (c >= fxM (xDelay, 0) && c < fxM (xDelay, 4)) || c == fxM (xGrain, 2);      // reverse, grain sync
    }

    const sk::ParamInfo* controls();                        // CabalTable.h: kNumControls entries
    inline const sk::ParamInfo& control (int i) { return controls()[i]; }
}
