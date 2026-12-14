#pragma once

// Conflux: Manifestations (presets), Sacraments and help. The parameter table itself
// (enums, ParamInfo, targets, Bindings) is in ConfluxParamTable.h.

#include "ConfluxParamTable.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace cfx
{
    //==========================================================================
    // Manifestations (presets)
    enum SlotValue { sEmpty = 0, sVoid, sEcho, sCorr, sMany, sDist, sDisp, sVeil, sFrag, sSupp, sHalt, sStammer, sRend, sStill, sClang, sAether, sOrbit, sTremor, sReson, sGate };
    // ---- 1.13: fuller Manifestations ----
    // Most of the first Manifestations ran three or four Invocations and no lane. enrichPresets() gives each of them (except Init)
    // a ring of six and a lane of two, adding Invocations that suit its category at their own settings; addRichPresets() appends
    // new Manifestations written with a full ring and a full lane.
    inline int slotDefault (int slot)  { return (int) std::lround (kParams[slot].def); }
    inline void setPreset (std::vector<std::pair<int, float>>& v, int param, float value)
    {
        for (auto& e : v) if (e.first == param) { e.second = value; return; }
        v.push_back ({ param, value });
    }
    inline float getPreset (const std::vector<std::pair<int, float>>& v, int param)
    {
        for (auto& e : v) if (e.first == param) return e.second;
        return kParams[param].def;
    }
    // what each category likes to add (ring first, then lane), by SlotValue
    inline void categoryAdds (int cat, std::vector<int>& ring, std::vector<int>& lane)
    {
        switch (cat)
        {
            case 0: ring = { sRend, sTremor, sGate, sDisp, sVeil };       lane = { sReson, sAether, sClang };  break;   // Ruin
            case 1: ring = { sAether, sVeil, sDisp, sOrbit, sSupp };      lane = { sFrag, sReson, sStill };    break;   // Choir
            case 2: ring = { sAether, sOrbit, sVeil, sDisp, sSupp };      lane = { sMany, sReson, sStill };    break;   // Space
            case 3: ring = { sTremor, sOrbit, sDisp, sVeil, sSupp };      lane = { sClang, sAether, sFrag };   break;   // Motion
            case 4: ring = { sVeil, sAether, sSupp, sOrbit, sDisp };      lane = { sStill, sReson, sMany };    break;   // Quiet
            case 5: ring = { sStill, sHalt, sFrag, sVeil, sSupp };        lane = { sAether, sMany, sReson };   break;   // Time
            default: ring = { sReson, sClang, sVeil, sAether, sSupp };    lane = { sMany, sStill, sAether };   break;   // Bells
        }
    }
    inline void enrichPresets (std::vector<sk::Preset>& v);
    inline void addRichPresets (std::vector<sk::Preset>& v);
    inline void enrichSettings (std::vector<sk::Preset>& v);

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p = [] {
        std::vector<sk::Preset> v =
        {
            { "Init", { { pSlot0, sEmpty }, { pSlot1, sEmpty }, { pSlot2, sEmpty }, { pSlot3, sEmpty }, { pSlot4, sEmpty }, { pSlot5, sEmpty }, { pSlot6, sEmpty }, { pSlot7, sEmpty },
                        { pLane0, sEmpty }, { pLane1, sEmpty }, { pLane2, sEmpty } } },
            { "The Drowned Hours", { { pSlot0, sCorr }, { pSlot1, sEcho }, { pSlot2, sVoid }, { pSlot3, sVeil }, { pSlot4, sMany }, { pSlot5, sSupp }, { pSlot6, sFrag },
                                     { pEcTime, 380 }, { pVdDepth, 70 }, { pVdHunger, 55 }, { pVdHold, 40 }, { pVdMix, 50 }, { pEcMix, 45 }, { pFgMix, 20 },
                                     { pSg1T1, 3 }, { pSg1D1, 60 }, { pSg2T1, 16 }, { pSg2D1, 50 }, { pSg0T1, 7 }, { pSg0D1, 40 } } },
            { "Shattered Choir",   { { pSlot0, sFrag }, { pSlot1, sMany }, { pSlot2, sDisp }, { pSlot3, sEcho }, { pSlot4, sVoid }, { pSlot5, sSupp }, { pSlot6, sEmpty },
                                     { pFgDensity, 70 }, { pFgSize, 25 }, { pFgMix, 55 }, { pMnVoices, 85 }, { pMnMix, 60 }, { pEcSpawn, 15 }, { pEcMix, 35 },
                                     { pSg2T1, 16 }, { pSg2D1, 50 }, { pSg5T1, 24 }, { pSg5D1, 40 }, { pSg5Sync, 0 }, { pSg5Rate, 36 } } },
            { "Bent Hours",        { { pSlot0, sDist }, { pSlot1, sVoid }, { pSlot2, sEcho }, { pSlot3, sCorr }, { pSlot4, sVeil }, { pSlot5, sDisp }, { pSlot6, sSupp }, { pSlot7, sMany },
                                     { pDsDepth, 65 }, { pDsPull, 70 }, { pDsFeedback, 55 }, { pDsMix, 55 }, { pVdMix, 40 }, { pEcMix, 35 }, { pCoDrive, 15 }, { pMnMix, 35 },
                                     { pSg3T1, 21 }, { pSg3D1, 70 }, { pSg3Rate, 35 } } },
            { "Cathedral of Ash",  { { pSlot0, sCorr }, { pSlot1, sVoid }, { pSlot2, sVeil }, { pSlot3, sEmpty }, { pSlot4, sEmpty },
                                     { pCoDrive, 28 }, { pCoRot, 25 }, { pCoMix, 49 }, { pVdDepth, 85 }, { pVdHold, 55 }, { pVdBloom, 50 }, { pVdMix, 60 }, { pVlHide, 55 } } },
            { "Whisper Court",     { { pSlot0, sMany }, { pSlot1, sEcho }, { pSlot2, sVoid }, { pSlot3, sEmpty }, { pSlot4, sEmpty },
                                     { pMnVoices, 85 }, { pMnUnrest, 60 }, { pMnMix, 60 }, { pEcDrift, 50 }, { pEcDecay, 55 }, { pEcTime, 260 }, { pVdDepth, 50 }, { pVdMix, 35 },
                                     { pSg2T1, 16 }, { pSg2D1, 45 } } },
            { "Rot Garden",        { { pSlot0, sCorr }, { pSlot1, sEcho }, { pSlot2, sVeil }, { pSlot3, sEmpty }, { pSlot4, sEmpty },
                                     { pCoRot, 40 }, { pCoDrive, 25 }, { pEcDecay, 70 }, { pEcLife, 70 }, { pVlHide, 60 }, { pVlAperture, 65 },
                                     { pSg1T1, 12 }, { pSg1D1, 40 } } },
            { "Hollow Pulse",      { { pSlot0, sSupp }, { pSlot1, sVoid }, { pSlot2, sEcho }, { pSlot3, sEmpty }, { pSlot4, sEmpty },
                                     { pSpTarget, 1 }, { pSpThresh, -26 }, { pSpRatio, 8 }, { pSpRestraint, 85 }, { pVdDepth, 75 }, { pVdHunger, 70 }, { pVdMix, 60 },
                                     { pSg0T1, 1 }, { pSg0D1, 45 } } },
            { "The Undertow",      { { pSlot0, sDisp }, { pSlot1, sDist }, { pSlot2, sVoid }, { pSlot3, sEmpty }, { pSlot4, sEmpty },
                                     { pPhRate, 12 }, { pPhDepth, 80 }, { pPhPlanes, 75 }, { pDsMass, 80 }, { pDsPull, 60 }, { pVdDepth, 70 }, { pVdMix, 50 } } },
            { "Fragments of a Prayer", { { pSlot0, sFrag }, { pSlot1, sVeil }, { pSlot2, sEcho }, { pSlot3, sVoid }, { pSlot4, sEmpty },
                                     { pFgSource, 60 }, { pFgMix, 60 }, { pFgSize, 45 }, { pFgScatter, 60 }, { pVlHide, 55 }, { pEcMix, 45 }, { pVdMix, 40 } } },
            { "Eclipse",           { { pSlot0, sVeil }, { pSlot1, sVoid }, { pSlot2, sDisp }, { pSlot3, sEmpty }, { pSlot4, sEmpty },
                                     { pVlHide, 70 }, { pVlFocus, 75 }, { pVdDepth, 80 }, { pVdBloom, 45 }, { pPhDepth, 70 },
                                     { pSg3T1, 27 }, { pSg3D1, 70 }, { pSg3Rate, 26 } } },
            { "Quiet Haunt",       { { pSlot0, sVoid }, { pSlot1, sEcho }, { pSlot2, sEmpty }, { pSlot3, sEmpty }, { pSlot4, sEmpty },
                                     { pVdMix, 30 }, { pVdDepth, 55 }, { pEcMix, 25 }, { pEcSpawn, 45 }, { pEcDrift, 40 } } },
            { "Choir of Many",     { { pSlot0, sMany }, { pSlot1, sDisp }, { pSlot2, sVoid }, { pSlot3, sEmpty }, { pSlot4, sEmpty },
                                     { pMnVoices, 100 }, { pMnSpread, 90 }, { pMnMix, 70 }, { pPhPlanes, 80 }, { pPhMix, 45 }, { pVdMix, 40 } } },
            { "Starved Gods",      { { pSlot0, sCorr }, { pSlot1, sVoid }, { pSlot2, sSupp }, { pSlot3, sVeil }, { pSlot4, sEmpty },
                                     { pCoDrive, 30 }, { pVdHunger, 90 }, { pVdDepth, 80 }, { pVdHold, 60 }, { pVdMix, 65 }, { pSpTarget, 1 }, { pSpThresh, -22 },
                                     { pSg1T1, 2 }, { pSg1D1, 70 } } },
            { "Two Rooms",         { { pSlot0, sCorr }, { pSlot1, sEcho }, { pSlot2, sVoid }, { pSlot3, sEmpty }, { pSlot4, sEmpty },
                                     { pLane0, sMany }, { pLane1, sDisp }, { pLaneLevel, 60 }, { pCoDrive, 18 }, { pCoMix, 42 }, { pVdMix, 40 }, { pMnVoices, 85 }, { pMnMix, 70 } } },
            { "Eclipsed Choir",    { { pSlot0, sMany }, { pSlot1, sVeil }, { pSlot2, sVoid }, { pSlot3, sEmpty }, { pSlot4, sEmpty },
                                     { pEclGate, 100 }, { pSg3Rate, 23 }, { pSg2T1, 16 }, { pSg2D1, 80 }, { pSg1T1, 27 }, { pSg1D1, 70 }, { pSg4T1, 3 }, { pSg4D1, 60 },
                                     { pMnVoices, 80 }, { pVdDepth, 75 }, { pVdMix, 55 } } },
            { "Open Covenant",     { } },
            // 1.3 / 1.4: the time, matter, space and form Invocations
            { "Tape Funeral",      { { pSlot0, sHalt }, { pSlot1, sEcho }, { pSlot2, sVoid }, { pSlot3, sEmpty }, { pSlot4, sEmpty },
                                     { pHtMode, 1 }, { pHtUseSeq, 1 }, { pHtSeq, 32896 }, { pHtStop, 0.35f }, { pHtWind, 0.3f }, { pHtWow, 25 }, { pHtFlutter, 15 },
                                     { pEcSync, 3 }, { pEcMix, 30 }, { pEcSpawn, 10 }, { pVdDepth, 60 }, { pVdMix, 35 },
                                     { pSg2T1, targetIndex (pHtWow) }, { pSg2D1, 40 } } },
            { "Stuttering Saint",  { { pSlot0, sStammer }, { pSlot1, sFrag }, { pSlot2, sAether }, { pSlot3, sEmpty }, { pSlot4, sEmpty },
                                     { pStDiv, 2 }, { pStTrig, 1 }, { pStMix, 55 }, { pStGate, 30 }, { pStPitch, 0 }, { pFgMix, 30 }, { pFgDensity, 40 },
                                     { pAeMix, 30 }, { pAeRise, 40 }, { pAeDecay, 55 },
                                     { pSg5T1, targetIndex (pAeShine) }, { pSg5D1, 50 }, { pSg5Sync, 1 } } },
            { "Rent Veil",         { { pSlot0, sRend }, { pSlot1, sCorr }, { pSlot2, sVeil }, { pSlot3, sEmpty }, { pSlot4, sEmpty },
                                     { pRdMode, 2 }, { pRdTear, 45 }, { pRdMix, 50 }, { pRdSync, 4 }, { pCoDrive, 18 }, { pCoMix, 42 }, { pVlHide, 50 },
                                     { pSg2T1, targetIndex (pRdScratch) }, { pSg2D1, 45 }, { pSg2Shape, 1 }, { pSg2Sync, 3 } } },
            { "Frozen Hours",      { { pSlot0, sEcho }, { pSlot1, sStill }, { pSlot2, sAether }, { pSlot3, sEmpty }, { pSlot4, sEmpty },
                                     { pEcMix, 35 }, { pEcTime, 450 }, { pSlStretch, 2.0f }, { pSlSmear, 50 }, { pSlMix, 55 }, { pSlGrain, 120 },
                                     { pAeMix, 35 }, { pAeRise, 35 }, { pAeDecay, 65 },
                                     { pSg3T1, targetIndex (pSlSmear) }, { pSg3D1, 50 }, { pSg3Rate, 30 } } },
            { "Bell Foundry",      { { pSlot0, sClang }, { pSlot1, sReson }, { pSlot2, sVoid }, { pSlot3, sEmpty }, { pSlot4, sEmpty },
                                     { pClTune, 48 }, { pClPartials, 5 }, { pClColour, 55 }, { pClMix, 35 }, { pClDecay, 45 },
                                     { pRsBody, 0 }, { pRsKey, 0 }, { pRsScale, 0 }, { pRsRing, 55 }, { pRsMix, 35 }, { pVdDepth, 55 }, { pVdMix, 30 },
                                     { pSg0T1, targetIndex (pClColour) }, { pSg0D1, 40 } } },
            { "Glass Ascension",   { { pSlot0, sMany }, { pSlot1, sAether }, { pSlot2, sOrbit }, { pSlot3, sEmpty }, { pSlot4, sEmpty },
                                     { pMnVoices, 70 }, { pMnMix, 45 }, { pAeRise, 55 }, { pAeShine, 60 }, { pAeMix, 45 }, { pAeDecay, 70 },
                                     { pOrRate, 0.15f }, { pOrWidth, 55 }, { pOrMix, 100 },
                                     { pMacro3, 40 }, { pMc3T1, targetIndex (pAeShine) }, { pMc3D1, 35 }, { pMc3T2, targetIndex (pAeDecay) }, { pMc3D2, 25 } } },
            { "Circling Gods",     { { pSlot0, sDisp }, { pSlot1, sOrbit }, { pSlot2, sTremor }, { pSlot3, sEmpty }, { pSlot4, sEmpty },
                                     { pPhDepth, 60 }, { pPhMix, 50 }, { pOrSync, 2 }, { pOrWidth, 70 }, { pTrSync, 4 }, { pTrDepth, 45 }, { pTrShape, 0 },
                                     { pPadX, 40 }, { pPadY, 40 }, { pPd0T, targetIndex (pOrWidth) }, { pPd0D, 40 }, { pPd0Axis, 0 },
                                     { pPd1T, targetIndex (pTrDepth) }, { pPd1D, 40 }, { pPd1Axis, 1 } } },
            { "The Pulse Below",   { { pSlot0, sSupp }, { pSlot1, sCorr }, { pSlot2, sGate }, { pSlot3, sTremor }, { pSlot4, sEmpty },
                                     { pSpThresh, -20 }, { pSpRatio, 4 }, { pCoDrive, 22 }, { pCoMix, 38 }, { pGtThresh, -42 }, { pGtRange, -30 },
                                     { pTrUseSeq, 1 }, { pTrSeq, 47787 }, { pTrDepth, 55 }, { pTrSmooth, 30 } } },
            { "Choked Bells",      { { pSlot0, sEcho }, { pSlot1, sClang }, { pSlot2, sGate }, { pSlot3, sVoid }, { pSlot4, sEmpty },
                                     { pEcMix, 40 }, { pEcTime, 300 }, { pClTune, 60 }, { pClMix, 40 }, { pClStrike, 70 }, { pGtThresh, -38 }, { pGtRange, -36 },
                                     { pVdMix, 30 }, { pSg6T1, targetIndex (pClColour) }, { pSg6D1, 50 }, { pSgOmenSrc, 3 } } },
            { "Monastery Tape",    { { pSlot0, sMany }, { pSlot1, sHalt }, { pSlot2, sVoid }, { pSlot3, sEmpty }, { pSlot4, sEmpty },
                                     { pHtMode, 0 }, { pHtSpeed, 100 }, { pHtWow, 45 }, { pHtFlutter, 30 }, { pMnVoices, 75 }, { pMnMix, 50 },
                                     { pVdDepth, 70 }, { pVdMix, 40 }, { pSg2T1, targetIndex (pHtFlutter) }, { pSg2D1, 35 } } },
            { "Shimmer Hollow",    { { pSlot0, sVoid }, { pSlot1, sAether }, { pSlot2, sEmpty }, { pSlot3, sEmpty }, { pSlot4, sEmpty },
                                     { pVdDepth, 65 }, { pVdMix, 35 }, { pAeRise, 45 }, { pAeShine, 55 }, { pAeMix, 40 }, { pAeInterval, 0 },
                                     { pSg7T1, targetIndex (pAeShine) }, { pSg7D1, 50 }, { pSg7Sync, 1 },
                                     { pSgCurve0, 20 }, { pSgCurve1, 60 }, { pSgCurve2, 85 }, { pSgCurve3, 50 }, { pSgCurve4, 30 }, { pSgCurve5, 70 }, { pSgCurve6, 40 }, { pSgCurve7, 15 } } },
            { "Glitch Liturgy",    { { pSlot0, sStammer }, { pSlot1, sRend }, { pSlot2, sGate }, { pSlot3, sEmpty }, { pSlot4, sEmpty },
                                     { pStTrig, 0 }, { pStDiv, 2 }, { pStUseSeq, 1 }, { pStLen, 0 }, { pStSeq0, 37449 }, { pStMix, 50 },
                                     { pRdMode, 1 }, { pRdTear, 35 }, { pRdMix, 45 }, { pGtThresh, -45 },
                                     { pMacro0, 35 }, { pMc0T1, targetIndex (pRdTear) }, { pMc0D1, 40 }, { pMc0T2, targetIndex (pStGate) }, { pMc0D2, 40 } } },
            { "Resonant Dark",     { { pSlot0, sReson }, { pSlot1, sVeil }, { pSlot2, sVoid }, { pSlot3, sEmpty }, { pSlot4, sEmpty },
                                     { pLane0, sClang }, { pLaneLevel, 45 },
                                     { pRsBody, 1 }, { pRsKey, 2 }, { pRsScale, 0 }, { pRsRing, 60 }, { pRsMix, 40 }, { pVlHide, 45 }, { pVlAperture, 55 },
                                     { pVdDepth, 70 }, { pVdMix, 40 }, { pClTune, 38 }, { pClMix, 50 } } },
            { "Spinning Choir",    { { pSlot0, sMany }, { pSlot1, sOrbit }, { pSlot2, sEcho }, { pSlot3, sEmpty }, { pSlot4, sEmpty },
                                     { pLane0, sTremor }, { pLaneLevel, 50 }, { pTrSync, 5 }, { pTrDepth, 60 },
                                     { pMnVoices, 80 }, { pMnMix, 55 }, { pOrRate, 0.3f }, { pOrWidth, 65 }, { pEcMix, 30 },
                                     { pSg4T1, targetIndex (pMnUnrest) }, { pSg4D1, 45 } } },
            // ---- 1.5: quieter, cleaner Rituals (little or no distortion)
            { "Soft Choir Hall",   { { pSlot0, sMany }, { pSlot1, sVoid }, { pSlot2, sAether }, { pSlot3, sEmpty }, { pSlot4, sEmpty }, { pSlot5, sEmpty }, { pSlot6, sEmpty }, { pSlot7, sEmpty },
                                     { pMnVoices, 70 }, { pMnMix, 55 }, { pVdDepth, 60 }, { pVdMix, 40 }, { pVdBloom, 40 } } },
            { "Slow Tide",         { { pSlot0, sEcho }, { pSlot1, sVeil }, { pSlot2, sVoid }, { pSlot3, sEmpty }, { pSlot4, sEmpty }, { pSlot5, sEmpty }, { pSlot6, sEmpty }, { pSlot7, sEmpty },
                                     { pEcTime, 520 }, { pEcDrift, 40 }, { pEcMix, 40 }, { pVlHide, 40 }, { pVdMix, 40 } } },
            { "Glass Room",        { { pSlot0, sDisp }, { pSlot1, sMany }, { pSlot2, sVoid }, { pSlot3, sEmpty }, { pSlot4, sEmpty }, { pSlot5, sEmpty }, { pSlot6, sEmpty }, { pSlot7, sEmpty },
                                     { pDsDepth, 40 }, { pDsMix, 40 }, { pMnVoices, 50 }, { pMnMix, 45 }, { pVdDepth, 45 }, { pVdMix, 35 } } },
            { "Distant Chapel",    { { pSlot0, sVeil }, { pSlot1, sEcho }, { pSlot2, sVoid }, { pSlot3, sEmpty }, { pSlot4, sEmpty }, { pSlot5, sEmpty }, { pSlot6, sEmpty }, { pSlot7, sEmpty },
                                     { pVlHide, 60 }, { pEcTime, 410 }, { pEcMix, 35 }, { pVdDepth, 75 }, { pVdHold, 50 }, { pVdMix, 55 } } },
            { "Breathing Walls",   { { pSlot0, sSupp }, { pSlot1, sVoid }, { pSlot2, sEcho }, { pSlot3, sEmpty }, { pSlot4, sEmpty }, { pSlot5, sEmpty }, { pSlot6, sEmpty }, { pSlot7, sEmpty },
                                     { pVdDepth, 55 }, { pVdMix, 45 }, { pEcMix, 30 }, { pSg2T1, 16 }, { pSg2D1, 35 } } },
            { "Night Garden",      { { pSlot0, sFrag }, { pSlot1, sMany }, { pSlot2, sVoid }, { pSlot3, sEcho }, { pSlot4, sEmpty }, { pSlot5, sEmpty }, { pSlot6, sEmpty }, { pSlot7, sEmpty },
                                     { pFgDensity, 45 }, { pFgSize, 40 }, { pFgMix, 40 }, { pMnMix, 40 }, { pVdMix, 40 }, { pEcMix, 30 } } },
            { "Still Water",       { { pSlot0, sEcho }, { pSlot1, sVoid }, { pSlot2, sEmpty }, { pSlot3, sEmpty }, { pSlot4, sEmpty }, { pSlot5, sEmpty }, { pSlot6, sEmpty }, { pSlot7, sEmpty },
                                     { pEcTime, 330 }, { pEcMix, 30 }, { pVdDepth, 50 }, { pVdMix, 35 } } },
            { "Slow Orbit", { { pSlot0, sMany }, { pSlot1, sOrbit }, { pSlot2, sVoid }, { pSlot3, sEmpty }, { pSlot4, sEmpty }, { pSlot5, sEmpty }, { pSlot6, sEmpty }, { pSlot7, sEmpty },
                                     { pMnVoices, 60 }, { pMnMix, 45 }, { pOrRate, 0.1f }, { pOrWidth, 60 }, { pOrMix, 100 }, { pVdMix, 40 } } },
            { "Breath of Bells", { { pSlot0, sClang }, { pSlot1, sReson }, { pSlot2, sAether }, { pSlot3, sEmpty }, { pSlot4, sEmpty }, { pSlot5, sEmpty }, { pSlot6, sEmpty }, { pSlot7, sEmpty },
                                     { pClTune, 52 }, { pClMix, 30 }, { pClDecay, 55 }, { pRsRing, 45 }, { pRsMix, 30 }, { pAeMix, 35 }, { pAeDecay, 60 } } },
            { "Half-Remembered", { { pSlot0, sEcho }, { pSlot1, sStammer }, { pSlot2, sVoid }, { pSlot3, sEmpty }, { pSlot4, sEmpty }, { pSlot5, sEmpty }, { pSlot6, sEmpty }, { pSlot7, sEmpty },
                                     { pStDiv, 3 }, { pStTrig, 1 }, { pStMix, 40 }, { pEcMix, 35 }, { pEcTime, 360 }, { pVdMix, 40 } } },
            { "Tape Lullaby", { { pSlot0, sHalt }, { pSlot1, sVeil }, { pSlot2, sVoid }, { pSlot3, sEmpty }, { pSlot4, sEmpty }, { pSlot5, sEmpty }, { pSlot6, sEmpty }, { pSlot7, sEmpty },
                                     { pHtWow, 30 }, { pHtFlutter, 20 }, { pVlHide, 35 }, { pVdMix, 40 }, { pVdDepth, 55 } } },
            { "Pulse Garden", { { pSlot0, sTremor }, { pSlot1, sMany }, { pSlot2, sVoid }, { pSlot3, sEmpty }, { pSlot4, sEmpty }, { pSlot5, sEmpty }, { pSlot6, sEmpty }, { pSlot7, sEmpty },
                                     { pTrDepth, 40 }, { pTrSync, 4 }, { pMnMix, 40 }, { pVdMix, 40 } } },
            { "Gated Cathedral", { { pSlot0, sGate }, { pSlot1, sVoid }, { pSlot2, sEcho }, { pSlot3, sEmpty }, { pSlot4, sEmpty }, { pSlot5, sEmpty }, { pSlot6, sEmpty }, { pSlot7, sEmpty },
                                     { pGtThresh, -40 }, { pGtRange, -24 }, { pVdDepth, 70 }, { pVdMix, 50 }, { pEcMix, 30 } } },
            { "Stretched Prayer", { { pSlot0, sStill }, { pSlot1, sMany }, { pSlot2, sAether }, { pSlot3, sEmpty }, { pSlot4, sEmpty }, { pSlot5, sEmpty }, { pSlot6, sEmpty }, { pSlot7, sEmpty },
                                     { pSlStretch, 3.0f }, { pSlSmear, 60 }, { pSlMix, 55 }, { pSlGrain, 140 }, { pMnMix, 40 }, { pAeMix, 40 } } },
            { "Shimmering Veil", { { pSlot0, sVeil }, { pSlot1, sAether }, { pSlot2, sVoid }, { pSlot3, sEmpty }, { pSlot4, sEmpty }, { pSlot5, sEmpty }, { pSlot6, sEmpty }, { pSlot7, sEmpty },
                                     { pVlHide, 45 }, { pAeMix, 40 }, { pAeRise, 40 }, { pAeShine, 50 }, { pAeDecay, 60 }, { pVdMix, 35 } } },
            { "Rend and Return", { { pSlot0, sRend }, { pSlot1, sEcho }, { pSlot2, sVoid }, { pSlot3, sEmpty }, { pSlot4, sEmpty }, { pSlot5, sEmpty }, { pSlot6, sEmpty }, { pSlot7, sEmpty },
                                     { pRdMode, 2 }, { pRdTear, 35 }, { pRdMix, 40 }, { pRdSync, 4 }, { pEcMix, 30 }, { pVdMix, 40 } } },
            { "Choir in a Well", { { pSlot0, sMany }, { pSlot1, sEcho }, { pSlot2, sVoid }, { pSlot3, sEmpty }, { pSlot4, sEmpty }, { pSlot5, sEmpty }, { pSlot6, sEmpty }, { pSlot7, sEmpty },
                                     { pMnVoices, 80 }, { pMnMix, 55 }, { pEcTime, 240 }, { pEcMix, 25 }, { pVdDepth, 80 }, { pVdMix, 55 } } },
            { "Wide Open Sky", { { pSlot0, sAether }, { pSlot1, sVoid }, { pSlot2, sOrbit }, { pSlot3, sEmpty }, { pSlot4, sEmpty }, { pSlot5, sEmpty }, { pSlot6, sEmpty }, { pSlot7, sEmpty },
                                     { pAeMix, 45 }, { pAeRise, 50 }, { pAeDecay, 70 }, { pVdDepth, 60 }, { pVdMix, 40 }, { pOrRate, 0.08f }, { pOrWidth, 50 }, { pOrMix, 80 } } },
            { "Breaths Between", { { pSlot0, sSupp }, { pSlot1, sEcho }, { pSlot2, sVoid }, { pSlot3, sEmpty }, { pSlot4, sEmpty }, { pSlot5, sEmpty }, { pSlot6, sEmpty }, { pSlot7, sEmpty },
                                     { pSpThresh, -24 }, { pSpRatio, 3 }, { pEcMix, 30 }, { pEcTime, 280 }, { pVdMix, 40 } } },
        };
        enrichPresets (v);
        addRichPresets (v);
        enrichSettings (v);
        return v;
        } ();
        return p;
    }

    // the Grimoire's categories, one per factory Manifestation (same order as presets())
    inline const char* const kCategories[] = { "Quiet",
                                               "Ruin", "Choir", "Ruin", "Space", "Choir", "Ruin", "Motion", "Motion", "Space", "Motion", "Quiet", "Choir", "Space", "Space", "Choir", "Quiet",
                                               "Time", "Time", "Ruin", "Time", "Bells", "Space", "Motion", "Motion", "Bells", "Time", "Space", "Ruin", "Bells", "Choir",
                                               "Choir", "Space", "Space", "Quiet", "Quiet", "Space", "Quiet",
                                               "Motion", "Bells", "Time", "Time", "Motion", "Space", "Time", "Space", "Time", "Choir", "Space", "Quiet",
                                               // the new full Manifestations (1.13)
                                               "Ruin", "Choir", "Ruin", "Space", "Motion", "Quiet", "Motion", "Ruin", "Bells", "Choir", "Ruin", "Motion", "Ruin", "Space", "Bells", "Space", "Time", "Space", "Choir", "Motion" };
    inline const char* const kCategoryNames[] = { "Ruin", "Choir", "Space", "Motion", "Quiet", "Time", "Bells" };
    constexpr int kNumCategories = 7;

    // ---- 1.13.1: the old Manifestations set only a few settings of each Invocation they run. enrichSettings() gives every Invocation a
    // Manifestation uses (ring or lane) the settings it leaves alone (Void Dark, Decay Tone / Mode / Crush / Fold, The Many Lag / Detune /
    // Harmonise, Displacement Stages, Veil Colour, Fragmentation Pitch / Reverse / Scramble, Suppression Attack / Release, Stammer Slice /
    // Swing, Rend Scratch / Rate / Bits / Smear / Zone, Stillness Pitch / Position / Width, Clang Fine / Spread / Follow, Aether Size / Dark /
    // Pre-delay / Width / Interval, Orbit Shape / Phase / Smooth / Offset, Tremor Offset / Smooth / Shape, Resonators Damp / Spread / Detune /
    // Excite, Gate Hold / Release / Look / Filter). Each value is a first guess in the middle of its range, varied by a hash of the
    // Manifestation's name so that no two sound alike; settings a Manifestation already sets are never touched. Not heard.
    inline void enrichSettings (std::vector<sk::Preset>& v)
    {
        for (size_t n = 1; n < v.size(); ++n)                 // 0 is Init
        {
            auto& vals = v[n].values;
            uint32_t base = 2166136261u;
            for (const char* c = v[n].name; *c; ++c) base = (base ^ (uint32_t) (unsigned char) *c) * 16777619u;
            auto h = [base] (int salt)
            {
                uint32_t x = base ^ ((uint32_t) (salt + 1) * 2654435761u);
                x ^= x >> 15; x *= 2246822519u; x ^= x >> 13; x *= 3266489917u; x ^= x >> 16;
                return (float) (x & 0xffffu) / 65535.0f;
            };
            auto has = [&] (int p) { for (auto& e : vals) if (e.first == p) return true; return false; };
            auto put = [&] (int p, float value) { if (! has (p)) vals.push_back ({ p, value }); };
            auto putI = [&] (int p, float value) { put (p, (float) std::lround (value)); };
            bool on[kNumInv + 2] = {};
            for (int i = 0; i < 8; ++i) on[(int) std::lround (getPreset (vals, pSlot0 + i))] = true;
            for (int i = 0; i < 3; ++i) on[(int) std::lround (getPreset (vals, pLane0 + i))] = true;
            int k = 0;
            if (on[sVoid])   putI (pVdDark, 35 + 30 * h (k++));
            if (on[sCorr])
            {
                putI (pCoPurify, 10 + 30 * h (k++)); putI (pCoTone, 40 + 40 * h (k++));
                const float drive = getPreset (vals, pCoDrive);
                putI (pCoMode, drive >= 40 ? (h (k++) < 0.5f ? 3 : 4) : (h (k++) < 0.5f ? 0 : 2));
                putI (pCoBias, (h (k++) - 0.5f) * 40); putI (pCoCrush, 15 + 30 * h (k++)); putI (pCoFold, 15 + 30 * h (k++));
            }
            if (on[sMany])
            {
                putI (pMnLag, 15 + 40 * h (k++)); putI (pMnDetune, 15 + 35 * h (k++));
                if (h (k++) > 0.6f) { putI (pMnHarm, 20 + 30 * h (k++)); putI (pMnKey, (float) std::min (11, (int) (12 * h (k++)))); putI (pMnScale, (float) std::min (5, (int) (6 * h (k++)))); }
            }
            if (on[sDisp])   putI (pPhStages, 30 + 40 * h (k++));
            if (on[sVeil])   putI (pVlColour, 30 + 40 * h (k++));
            if (on[sFrag])
            {
                static const float semis[] = { -12.f, -7.f, -5.f, 0.f, 0.f, 5.f, 7.f, 12.f };
                putI (pFgPitch, semis[std::min (7, (int) (8 * h (k++)))]);
                if (h (k++) > 0.7f) putI (pFgReverse, 20 + 25 * h (k++));
                if (h (k++) > 0.5f) putI (pFgScramble, 10 + 20 * h (k++));
            }
            if (on[sSupp])   { put (pSpAttack, std::round ((4 + 12 * h (k++)) * 10.0f) / 10.0f); putI (pSpRelease, 100 + 200 * h (k++)); }
            if (on[sStammer]) { putI (pStSlice, 60 + 40 * h (k++)); putI (pStSwing, 10 * (float) std::min (4, (int) (5 * h (k++)))); }
            if (on[sRend])   { putI (pRdScratch, (h (k++) - 0.5f) * 60); putI (pRdRate, 30 + 40 * h (k++)); putI (pRdBits, 20 + 30 * h (k++));
                               putI (pRdSmear, 10 + 30 * h (k++)); putI (pRdZone, (float) std::min (6, (int) (7 * h (k++)))); }
            if (on[sStill])  { static const float semis[] = { -12.f, -7.f, 0.f, 0.f, 0.f, 5.f, 7.f, 12.f };
                               putI (pSlPitch, semis[std::min (7, (int) (8 * h (k++)))]); putI (pSlPos, 60 * h (k++)); putI (pSlWidth, 50 + 40 * h (k++)); }
            if (on[sClang])  { putI (pClFine, (h (k++) - 0.5f) * 40); putI (pClSpread, 10 + 30 * h (k++)); if (h (k++) > 0.6f) putI (pClFollow, 30 + 30 * h (k++)); }
            if (on[sAether]) { putI (pAeSize, 40 + 40 * h (k++)); putI (pAeDark, 20 + 50 * h (k++)); putI (pAePre, 10 + 60 * h (k++));
                               putI (pAeWidth, 60 + 40 * h (k++)); putI (pAeInterval, (float) std::min (3, (int) (4 * h (k++)))); }
            if (on[sOrbit])  { putI (pOrShape, (float) std::min (3, (int) (4 * h (k++)))); putI (pOrPhase, 100 * h (k++)); putI (pOrSmooth, 20 + 40 * h (k++)); putI (pOrOffset, (h (k++) - 0.5f) * 40); }
            if (on[sTremor]) { putI (pTrOffset, 50 * h (k++)); putI (pTrSmooth, 10 + 40 * h (k++)); putI (pTrShape, (float) std::min (3, (int) (4 * h (k++)))); }
            if (on[sReson])  { putI (pRsDamp, 25 + 40 * h (k++)); putI (pRsSpread, 30 + 50 * h (k++)); putI (pRsDetune, 5 + 25 * h (k++)); putI (pRsExcite, 30 + 50 * h (k++)); }
            if (on[sGate])   { putI (pGtHold, 20 + 80 * h (k++)); putI (pGtRelease, 60 + 200 * h (k++)); putI (pGtLook, 70 + 30 * h (k++)); putI (pGtFilter, 60 + 120 * h (k++)); }
        }
    }

    inline void enrichPresets (std::vector<sk::Preset>& v)
    {
        for (size_t n = 1; n < v.size(); ++n)                 // 0 is Init
        {
            auto& vals = v[n].values;
            int cat = 0;
            for (int c = 0; c < kNumCategories; ++c) if (std::strcmp (kCategories[n], kCategoryNames[c]) == 0) cat = c;
            std::vector<int> addRing, addLane;
            categoryAdds (cat, addRing, addLane);
            int ring[8], lane[3], nr = 0, nl = 0;
            auto has = [&] (int inv) { for (int i = 0; i < nr; ++i) if (ring[i] == inv) return true; for (int i = 0; i < nl; ++i) if (lane[i] == inv) return true; return false; };
            for (int i = 0; i < 8; ++i) { const int x = (int) std::lround (getPreset (vals, pSlot0 + i)); if (x != sEmpty) ring[nr++] = x; }
            for (int i = 0; i < 3; ++i) { const int x = (int) std::lround (getPreset (vals, pLane0 + i)); if (x != sEmpty) lane[nl++] = x; }
            for (int a : addRing) if (nr < 6 && ! has (a)) ring[nr++] = a;
            for (int a : addLane) if (nl < 2 && ! has (a)) lane[nl++] = a;
            for (int a : addRing) if (nl < 2 && ! has (a)) lane[nl++] = a;
            for (int i = 0; i < 8; ++i) setPreset (vals, pSlot0 + i, (float) (i < nr ? ring[i] : sEmpty));
            for (int i = 0; i < 3; ++i) setPreset (vals, pLane0 + i, (float) (i < nl ? lane[i] : sEmpty));
            bool hasLevel = false; for (auto& e : vals) if (e.first == pLaneLevel) hasLevel = true;
            if (! hasLevel) setPreset (vals, pLaneLevel, 55.0f);
        }
    }

    // a Manifestation with a full ring (eight) and a full lane (three)
    inline sk::Preset richPreset (const char* name, std::initializer_list<int> ring, std::initializer_list<int> lane, float laneLevel,
                                  std::vector<std::pair<int, float>> extra)
    {
        sk::Preset p { name, {} };
        int i = 0; for (int r : ring) p.values.push_back ({ pSlot0 + i++, (float) r });
        for (; i < 8; ++i) p.values.push_back ({ pSlot0 + i, (float) sEmpty });
        i = 0; for (int l : lane) p.values.push_back ({ pLane0 + i++, (float) l });
        for (; i < 3; ++i) p.values.push_back ({ pLane0 + i, (float) sEmpty });
        p.values.push_back ({ pLaneLevel, laneLevel });
        for (auto& e : extra) p.values.push_back (e);
        return p;
    }

    inline void addRichPresets (std::vector<sk::Preset>& v)
    {
        v.push_back (richPreset ("Throne of Bone", { sSupp, sCorr, sDist, sEcho, sVoid, sReson, sVeil, sTremor }, { sClang, sAether, sMany }, 55,
            { { pCoDrive, 38 }, { pCoRot, 22 }, { pDsDepth, 60 }, { pDsMix, 45 }, { pEcTime, 420 }, { pEcMix, 40 }, { pVdDepth, 80 }, { pVdHold, 55 }, { pVdMix, 55 }, { pRsRing, 70 }, { pRsMix, 40 }, { pTrDepth, 35 }, { pClMix, 40 }, { pAeMix, 35 }, { pMnMix, 35 } }));
        v.push_back (richPreset ("Choir of the Drowned", { sMany, sDisp, sEcho, sAether, sVeil, sVoid, sOrbit, sSupp }, { sFrag, sStill, sReson }, 50,
            { { pMnVoices, 90 }, { pMnSpread, 90 }, { pMnMix, 65 }, { pPhPlanes, 75 }, { pPhMix, 45 }, { pEcMix, 38 }, { pAeRise, 55 }, { pAeMix, 45 }, { pVdDepth, 85 }, { pVdMix, 55 }, { pOrWidth, 60 }, { pOrRate, 0.2f }, { pFgMix, 30 }, { pSlMix, 40 }, { pRsMix, 30 } }));
        v.push_back (richPreset ("Cathedral Collapse", { sCorr, sRend, sFrag, sVoid, sVeil, sDisp, sGate, sSupp }, { sClang, sEcho, sMany }, 60,
            { { pCoDrive, 45 }, { pCoMix, 60 }, { pFgDensity, 70 }, { pFgMix, 45 }, { pVdDepth, 90 }, { pVdBloom, 60 }, { pVdMix, 65 }, { pPhDepth, 70 }, { pGtThresh, -45 }, { pGtRange, -24 }, { pClMix, 45 }, { pEcMix, 45 }, { pMnMix, 40 } }));
        v.push_back (richPreset ("Frozen Sanctum", { sEcho, sStill, sAether, sVeil, sVoid, sOrbit, sSupp, sDisp }, { sMany, sReson, sFrag }, 50,
            { { pEcTime, 520 }, { pEcMix, 40 }, { pSlStretch, 3.0f }, { pSlSmear, 60 }, { pSlMix, 60 }, { pAeRise, 50 }, { pAeShine, 65 }, { pAeMix, 50 }, { pVdDepth, 85 }, { pVdMix, 55 }, { pOrRate, 0.12f }, { pRsMix, 40 }, { pMnMix, 45 }, { pFgMix, 35 },
              { pSg0T1, targetIndex (pSlSmear) }, { pSg0D1, 40 }, { pSg0Rate, 25 } }));
        v.push_back (richPreset ("Machine Hymn", { sStammer, sGate, sCorr, sDist, sTremor, sEcho, sVoid, sSupp }, { sClang, sReson, sAether }, 55,
            { { pCoDrive, 40 }, { pCoMix, 55 }, { pDsDepth, 55 }, { pDsMix, 50 }, { pTrSync, 4 }, { pTrDepth, 55 }, { pGtThresh, -40 }, { pEcMix, 35 }, { pVdMix, 45 }, { pClMix, 40 }, { pRsMix, 45 }, { pAeMix, 30 } }));
        v.push_back (richPreset ("Seance", { sVeil, sMany, sEcho, sVoid, sDisp, sTremor, sAether, sSupp }, { sStill, sFrag, sOrbit }, 55,
            { { pVlHide, 60 }, { pMnVoices, 80 }, { pMnUnrest, 65 }, { pMnMix, 55 }, { pEcDrift, 50 }, { pEcMix, 40 }, { pVdDepth, 80 }, { pVdMix, 50 }, { pPhMix, 40 }, { pTrDepth, 30 }, { pAeMix, 40 }, { pSlMix, 45 }, { pFgMix, 30 }, { pOrWidth, 60 } }));
        v.push_back (richPreset ("Tidal Hex", { sOrbit, sDisp, sDist, sEcho, sVoid, sTremor, sVeil, sSupp }, { sAether, sMany, sHalt }, 50,
            { { pOrRate, 0.25f }, { pOrWidth, 80 }, { pPhDepth, 70 }, { pPhMix, 55 }, { pDsDepth, 65 }, { pDsPull, 70 }, { pDsMix, 55 }, { pEcMix, 40 }, { pVdMix, 45 }, { pTrSync, 5 }, { pTrDepth, 40 }, { pAeMix, 35 }, { pMnMix, 40 } }));
        v.push_back (richPreset ("Black Mass", { sCorr, sHalt, sEcho, sVoid, sDist, sVeil, sSupp, sGate }, { sReson, sClang, sFrag }, 55,
            { { pCoDrive, 50 }, { pCoMix, 65 }, { pEcTime, 600 }, { pEcMix, 45 }, { pVdDepth, 90 }, { pVdHunger, 60 }, { pVdMix, 60 }, { pDsMix, 45 }, { pRsRing, 75 }, { pRsMix, 45 }, { pClMix, 35 }, { pFgMix, 35 }, { pGtThresh, -48 } }));
        v.push_back (richPreset ("Glass Cathedral", { sMany, sAether, sClang, sReson, sVoid, sVeil, sOrbit, sSupp }, { sEcho, sStill, sDisp }, 50,
            { { pMnVoices, 85 }, { pMnMix, 50 }, { pAeRise, 60 }, { pAeShine, 75 }, { pAeMix, 55 }, { pClTune, 72 }, { pClPartials, 6 }, { pClMix, 40 }, { pRsRing, 70 }, { pRsMix, 45 }, { pVdDepth, 80 }, { pVdMix, 50 }, { pOrWidth, 55 }, { pEcMix, 40 }, { pSlMix, 40 } }));
        v.push_back (richPreset ("Wraith Chorus", { sFrag, sMany, sDisp, sAether, sVoid, sVeil, sTremor, sSupp }, { sEcho, sOrbit, sReson }, 55,
            { { pFgDensity, 65 }, { pFgSize, 30 }, { pFgMix, 50 }, { pMnVoices, 90 }, { pMnMix, 60 }, { pPhPlanes, 70 }, { pPhMix, 45 }, { pAeMix, 45 }, { pVdDepth, 80 }, { pVdMix, 50 }, { pTrDepth, 30 }, { pEcMix, 40 }, { pRsMix, 35 } }));
        v.push_back (richPreset ("Ashen Procession", { sGate, sCorr, sTremor, sEcho, sVoid, sReson, sVeil, sSupp }, { sMany, sClang, sStill }, 55,
            { { pGtThresh, -42 }, { pGtRange, -28 }, { pCoDrive, 32 }, { pCoMix, 50 }, { pTrSync, 4 }, { pTrDepth, 55 }, { pEcTime, 380 }, { pEcMix, 40 }, { pVdDepth, 75 }, { pVdMix, 50 }, { pRsRing, 65 }, { pRsMix, 40 }, { pMnMix, 40 }, { pClMix, 35 }, { pSlMix, 40 } }));
        v.push_back (richPreset ("Void Engine", { sDist, sCorr, sDisp, sVoid, sEcho, sRend, sSupp, sGate }, { sAether, sStammer, sReson }, 50,
            { { pDsDepth, 70 }, { pDsMass, 75 }, { pDsFeedback, 60 }, { pDsMix, 60 }, { pCoDrive, 40 }, { pCoMix, 55 }, { pPhDepth, 70 }, { pPhMix, 50 }, { pVdDepth, 85 }, { pVdMix, 55 }, { pEcMix, 40 }, { pAeMix, 40 }, { pRsMix, 40 }, { pGtThresh, -44 } }));
        v.push_back (richPreset ("Shrine of Static", { sRend, sStammer, sCorr, sVeil, sEcho, sVoid, sTremor, sSupp }, { sFrag, sMany, sClang }, 55,
            { { pCoDrive, 36 }, { pCoMix, 55 }, { pVlHide, 55 }, { pEcMix, 40 }, { pVdDepth, 75 }, { pVdMix, 50 }, { pTrDepth, 50 }, { pFgDensity, 70 }, { pFgMix, 45 }, { pMnMix, 40 }, { pClMix, 35 } }));
        v.push_back (richPreset ("Moonlit Ritual", { sOrbit, sMany, sAether, sEcho, sVoid, sVeil, sSupp, sDisp }, { sReson, sStill, sTremor }, 50,
            { { pOrRate, 0.15f }, { pOrWidth, 70 }, { pMnVoices, 80 }, { pMnMix, 50 }, { pAeRise, 55 }, { pAeShine, 60 }, { pAeMix, 45 }, { pEcMix, 38 }, { pVdDepth, 85 }, { pVdMix, 55 }, { pPhMix, 40 }, { pRsMix, 40 }, { pSlMix, 40 }, { pTrDepth, 30 } }));
        v.push_back (richPreset ("Grave Bells", { sClang, sReson, sEcho, sVoid, sCorr, sVeil, sGate, sSupp }, { sAether, sMany, sHalt }, 55,
            { { pClTune, 45 }, { pClPartials, 6 }, { pClDecay, 65 }, { pClMix, 55 }, { pRsRing, 75 }, { pRsMix, 50 }, { pEcTime, 450 }, { pEcMix, 40 }, { pVdDepth, 85 }, { pVdMix, 55 }, { pCoDrive, 25 }, { pCoMix, 40 }, { pAeMix, 40 }, { pMnMix, 35 } }));
        v.push_back (richPreset ("Hollow Crown", { sVoid, sVeil, sEcho, sDisp, sMany, sAether, sTremor, sSupp }, { sCorr, sReson, sFrag }, 50,
            { { pVdDepth, 90 }, { pVdHunger, 60 }, { pVdBloom, 50 }, { pVdMix, 60 }, { pVlHide, 55 }, { pEcMix, 40 }, { pPhMix, 45 }, { pMnMix, 50 }, { pAeMix, 45 }, { pTrDepth, 35 }, { pCoDrive, 30 }, { pCoMix, 40 }, { pRsMix, 40 }, { pFgMix, 30 } }));
        v.push_back (richPreset ("Dead Signal", { sCorr, sRend, sHalt, sStammer, sGate, sEcho, sVoid, sSupp }, { sDist, sFrag, sClang }, 55,
            { { pCoDrive, 55 }, { pCoMix, 70 }, { pEcMix, 35 }, { pVdMix, 40 }, { pDsMix, 50 }, { pFgMix, 45 }, { pClMix, 35 }, { pGtThresh, -40 } }));
        v.push_back (richPreset ("Wide Heaven", { sMany, sDisp, sOrbit, sAether, sEcho, sVoid, sVeil, sSupp }, { sStill, sReson, sFrag }, 50,
            { { pMnVoices, 100 }, { pMnSpread, 100 }, { pMnMix, 60 }, { pPhPlanes, 85 }, { pPhMix, 50 }, { pOrWidth, 85 }, { pOrRate, 0.18f }, { pAeRise, 65 }, { pAeShine, 80 }, { pAeMix, 55 }, { pVdDepth, 85 }, { pVdMix, 55 }, { pSlMix, 45 }, { pRsMix, 35 }, { pFgMix, 30 } }));
        v.push_back (richPreset ("Subterranean Choir", { sSupp, sCorr, sMany, sEcho, sVoid, sVeil, sDisp, sOrbit }, { sReson, sClang, sAether }, 55,
            { { pSpThresh, -22 }, { pSpRatio, 5 }, { pCoDrive, 30 }, { pCoMix, 45 }, { pMnVoices, 85 }, { pMnMix, 55 }, { pEcTime, 500 }, { pEcMix, 40 }, { pVdDepth, 90 }, { pVdMix, 55 }, { pPhMix, 40 }, { pOrRate, 0.1f }, { pRsRing, 70 }, { pRsMix, 45 }, { pClMix, 35 }, { pAeMix, 35 } }));
        v.push_back (richPreset ("Prayer Machine", { sGate, sTremor, sStammer, sEcho, sMany, sVoid, sVeil, sSupp }, { sClang, sAether, sReson }, 55,
            { { pGtThresh, -38 }, { pTrSync, 5 }, { pTrDepth, 60 }, { pTrShape, 0 }, { pEcMix, 40 }, { pMnVoices, 75 }, { pMnMix, 50 }, { pVdDepth, 75 }, { pVdMix, 50 }, { pClMix, 40 }, { pAeMix, 40 }, { pRsMix, 45 } }));
    }

    //==========================================================================
    // Sacraments: fixed pairs or trios of Invocations with their settings. The editor
    // places them in the first free slots (taking them from wherever they were) and
    // sets their controls; the Bindings between them are switched on.
    struct Sacrament
    {
        const char* name;
        int n;
        int parts[3];                                   // Inv values
        std::vector<std::pair<int, float>> values;      // control settings
    };

    inline const std::vector<Sacrament>& sacraments()
    {
        static const std::vector<Sacrament> s =
        {
            { "Drowned Cathedral", 2, { iEcho, iVoid, 0 },  { { pEcTime, 420 }, { pEcSpawn, 20 }, { pEcMix, 55 }, { pVdDepth, 80 }, { pVdHold, 45 }, { pVdBloom, 35 }, { pVdMix, 60 } } },
            { "Rotting Choir",     2, { iCorr, iMany, 0 },  { { pCoDrive, 22 }, { pCoRot, 35 }, { pCoMix, 49 }, { pMnVoices, 80 }, { pMnUnrest, 70 }, { pMnMix, 65 } } },
            { "Shattered Veil",    2, { iFrag, iVeil, 0 },  { { pFgDensity, 70 }, { pFgSize, 25 }, { pFgMix, 55 }, { pVlHide, 70 }, { pVlFocus, 70 } } },
            { "Bent Gate",         2, { iDist, iVoid, 0 },  { { pDsPull, 75 }, { pDsDepth, 65 }, { pDsMix, 55 }, { pVdDepth, 65 }, { pVdHunger, 60 }, { pVdMix, 50 } } },
            { "Hungry Hollow",     2, { iSupp, iVoid, 0 },  { { pSpTarget, 1 }, { pSpThresh, -24 }, { pSpRestraint, 85 }, { pVdHunger, 80 }, { pVdDepth, 75 }, { pVdMix, 60 } } },
            { "Ash Whisper",       3, { iCorr, iVeil, iEcho }, { { pCoRot, 32 }, { pVlHide, 55 }, { pEcDecay, 60 }, { pEcMix, 40 } } },
            { "Twin Moons",        2, { iDisp, iMany, 0 },  { { pPhPlanes, 80 }, { pPhDepth, 75 }, { pMnVoices, 75 }, { pMnSpread, 90 } } },
            { "The Last Echo",     3, { iEcho, iCorr, iVoid }, { { pEcLife, 80 }, { pEcDecay, 60 }, { pCoRot, 30 }, { pVdDepth, 85 }, { pVdHold, 50 } } },
            { "Frozen Choir",      2, { iStill, iAether, 0 }, { { pSlStretch, 2.0f }, { pSlSmear, 45 }, { pSlMix, 55 }, { pAeRise, 40 }, { pAeShine, 55 }, { pAeMix, 40 } } },
            { "Bell Chamber",      2, { iClang, iReson, 0 }, { { pClTune, 52 }, { pClPartials, 5 }, { pClMix, 35 }, { pRsBody, 0 }, { pRsRing, 55 }, { pRsMix, 40 } } },
            { "Spinning Pulse",    2, { iOrbit, iTremor, 0 }, { { pOrSync, 2 }, { pOrWidth, 70 }, { pTrSync, 4 }, { pTrDepth, 50 }, { pTrSmooth, 30 } } },
            { "Torn Rot",          2, { iRend, iCorr, 0 }, { { pRdMode, 2 }, { pRdTear, 40 }, { pRdMix, 50 }, { pCoDrive, 20 }, { pCoRot, 28 }, { pCoMix, 42 } } },
        };
        return s;
    }

    //==========================================================================
    inline const char* help (int p)
    {
        switch (p)
        {
            case pSlot0: case pSlot1: case pSlot2: case pSlot3: case pSlot4: case pSlot5: case pSlot6: case pSlot7:
                return "Which Invocation stands in this place on the ring. Sound travels clockwise round the ring, in at the top and out at the top. An Invocation can stand in the ring once.";
            case pVdDepth:  return "How deep the Void is: the size of the space and how much of the sound is sent into it.";
            case pVdHunger: return "How much the Void eats the dry sound while it is loud. The tail stays and the source is swallowed.";
            case pVdHold:   return "How long the Void keeps what it swallowed. At the top it hangs for many seconds.";
            case pVdBloom:  return "The tail swells in after the sound, as if it was coming back from a long way off.";
            case pVdDark:   return "How much of the highs the Void absorbs. Low is bright, high is dark.";
            case pVdMix:    return "Dry to Void.";
            case pEcTime:   return "The time between the ghosts.";
            case pEcSpawn:  return "How hard a hit must be to spawn ghosts. At 0 everything echoes, like an ordinary delay. Higher and only the hits are echoed.";
            case pEcLife:   return "How many ghosts follow and how long they last.";
            case pEcDrift:  return "Every ghost ages: it drifts in pitch more and more the later it comes.";
            case pEcDecay:  return "Older ghosts also dull and break up into noise.";
            case pEcMix:    return "Dry to ghosts.";
            case pCoDrive:  return "How hard the sound pushes into the damaged curve.";
            case pCoRot:    return "How fast the curve rots while sound passes through. The more it rots the more broken the sound.";
            case pCoPurify: return "How fast the rot heals when the sound is quiet. The PURIFY button heals it at once.";
            case pCoTone:   return "The highs left after the damage.";
            case pCoMix:    return "Dry to Decay.";
            case pMnVoices: return "How many voices there are. The number also follows how much is going on in the sound.";
            case pMnUnrest: return "How much the voices drift and argue with each other.";
            case pMnSpread: return "How far across the stereo field the voices stand.";
            case pMnLag:    return "How far behind some of the voices fall.";
            case pMnMix:    return "Dry to choir.";
            case pDsDepth:  return "How far the comb can be dragged.";
            case pDsMass:   return "How heavy the comb is. Heavy bends slowly and keeps moving; light follows at once.";
            case pDsPull:   return "How much the outside force (a Sigil or the Void's Hollow) drags the comb.";
            case pDsFeedback: return "Resonance of the comb. Negative hollows the sound out instead.";
            case pDsMix:    return "Dry to Disturbance.";
            case pPhStages: return "How many all-pass stages: few is gentle, many is deep.";
            case pPhRate:   return "How fast the sound moves between planes.";
            case pPhPlanes: return "How far apart the planes are: the sweep also moves the sound between middle and sides.";
            case pPhDepth:  return "How wide the sweep is.";
            case pPhMix:    return "Dry to Displacement.";
            case pVlAperture: return "How open the Veil is. Closed hides the highs.";
            case pVlHide:   return "How much of the loudest parts of the sound the Veil conceals.";
            case pVlColour: return "The tint of what is left: dark to bright.";
            case pVlFocus:  return "How selective the Veil is: only the very loudest band, or many.";
            case pVlMix:    return "Dry to Veil.";
            case pFgSource: return "Where the grains come from: the sound going through (0), or the ghosts of the Echo (100).";
            case pFgSize:   return "How long each fragment is.";
            case pFgDensity: return "How many fragments there are.";
            case pFgScatter: return "How far back in time the fragments are taken from, and how widely they are placed.";
            case pFgPitch:  return "Pitch of the fragments, in semitones.";
            case pFgMix:    return "Dry to fragments.";
            case pSpThresh: return "Where Suppression begins to hold the sound back.";
            case pSpRatio:  return "How hard it holds.";
            case pSpAttack: return "How quickly it grips.";
            case pSpRelease: return "How quickly it lets go.";
            case pSpRestraint: return "How much of the effect is applied.";
            case pSpTarget: return "What is restrained: the whole Ritual, or the effect of just one Invocation, with the detector listening to that Invocation.";
            case pMix:      return "Dry to the whole Ritual.";
            case pOutput:   return "Output level.";
            case pCeiling:  return "Maximum output level (look-ahead limiter).";
            default: break;
        }
        switch (p)
        {
            case pLane0: case pLane1: return "A parallel lane: these Invocations process the input on their own and are added to the ring's sound. An Invocation already standing in the ring is ignored here.";
            case pLaneLevel: return "How loud the parallel lane is added to the ring.";
            case pBleed: return "How much each Invocation is stirred by the Omens of its neighbours on the ring. 0 keeps them apart.";
            case pEclGate: return "How much the Eclipse Sigil opens and closes the other five: at 100% they only act while the Eclipse is open.";
            default: break;
        }
        if (p >= pBind0 && p < pBind0 + kBinds) return kBindDefs[p - pBind0].text;
        for (int s = 0; s < kSigils; ++s)
        {
            if (p == sigRateParam (s)) return "How fast the Sigil moves (when it is not synced).";
            if (p == sigShapeParam (s)) return "The shape of the Sigil's movement: smooth, random, stepped, or a drawn curve (Scribe).";
            if (p == sigSyncParam (s)) return "Free, or locked to a beat division of the host tempo.";
            for (int k = 0; k < 3; ++k)
            {
                if (p == sigTargetParam (s, k)) return "A control this Sigil drives.";
                if (p == sigDepthParam (s, k)) return "How far it pushes that control, up or down.";
            }
        }
        {
            // the rest, by id
            const char* id = kParams[p].id;
            if (std::strcmp (id, "pat1Len") == 0) return "How many of the 16 steps Pattern 1 plays before it starts over (1 to 16): 12 makes a pattern that drifts against the bar.";
            if (std::strcmp (id, "pat1Rot") == 0) return "Slides Pattern 1's steps along, so the same pattern starts later.";
            if (std::strcmp (id, "pat1Chance") == 0) return "The chance that each lit step of Pattern 1 actually plays (the same chances every run of the song). 100 plays them all.";
            if (std::strcmp (id, "pat1Shape") == 0) return "The shape of a lit step of Pattern 1: Gate (flat), Rise, Fall or a short Pulse. Only for a Pattern that drives a control.";
            if (std::strcmp (id, "pat2Len") == 0) return "How many of the 16 steps Pattern 2 plays before it starts over (1 to 16): 12 makes a pattern that drifts against the bar.";
            if (std::strcmp (id, "pat2Rot") == 0) return "Slides Pattern 2's steps along, so the same pattern starts later.";
            if (std::strcmp (id, "pat2Chance") == 0) return "The chance that each lit step of Pattern 2 actually plays (the same chances every run of the song). 100 plays them all.";
            if (std::strcmp (id, "pat2Shape") == 0) return "The shape of a lit step of Pattern 2: Gate (flat), Rise, Fall or a short Pulse. Only for a Pattern that drives a control.";
            if (std::strcmp (id, "pat3Len") == 0) return "How many of the 16 steps Pattern 3 plays before it starts over (1 to 16): 12 makes a pattern that drifts against the bar.";
            if (std::strcmp (id, "pat3Rot") == 0) return "Slides Pattern 3's steps along, so the same pattern starts later.";
            if (std::strcmp (id, "pat3Chance") == 0) return "The chance that each lit step of Pattern 3 actually plays (the same chances every run of the song). 100 plays them all.";
            if (std::strcmp (id, "pat3Shape") == 0) return "The shape of a lit step of Pattern 3: Gate (flat), Rise, Fall or a short Pulse. Only for a Pattern that drives a control.";
            if (std::strcmp (id, "pat1Mask") == 0) return "The 16 steps of Pattern 1: click or drag to light them.";
            if (std::strcmp (id, "pat1Drive") == 0) return "What Pattern 1 drives: Off, the Stammer's steps, the Halt's stops, the Tremor's shape, or any control.";
            if (std::strcmp (id, "pat1Target") == 0) return "The control Pattern 1 pushes up and down with its steps.";
            if (std::strcmp (id, "pat1Depth") == 0) return "How far Pattern 1 pushes that control on a lit step.";
            if (std::strcmp (id, "pat1Div") == 0) return "The length of one step of Pattern 1, as a beat division.";
            if (std::strcmp (id, "pat1Smooth") == 0) return "Rounds the edges of Pattern 1's steps, so a control glides instead of jumping.";
            if (std::strcmp (id, "pat2Mask") == 0) return "The 16 steps of Pattern 2: click or drag to light them.";
            if (std::strcmp (id, "pat2Drive") == 0) return "What Pattern 2 drives: Off, the Stammer's steps, the Halt's stops, the Tremor's shape, or any control.";
            if (std::strcmp (id, "pat2Target") == 0) return "The control Pattern 2 pushes up and down with its steps.";
            if (std::strcmp (id, "pat2Depth") == 0) return "How far Pattern 2 pushes that control on a lit step.";
            if (std::strcmp (id, "pat2Div") == 0) return "The length of one step of Pattern 2, as a beat division.";
            if (std::strcmp (id, "pat2Smooth") == 0) return "Rounds the edges of Pattern 2's steps, so a control glides instead of jumping.";
            if (std::strcmp (id, "pat3Mask") == 0) return "The 16 steps of Pattern 3: click or drag to light them.";
            if (std::strcmp (id, "pat3Drive") == 0) return "What Pattern 3 drives: Off, the Stammer's steps, the Halt's stops, the Tremor's shape, or any control.";
            if (std::strcmp (id, "pat3Target") == 0) return "The control Pattern 3 pushes up and down with its steps.";
            if (std::strcmp (id, "pat3Depth") == 0) return "How far Pattern 3 pushes that control on a lit step.";
            if (std::strcmp (id, "pat3Div") == 0) return "The length of one step of Pattern 3, as a beat division.";
            if (std::strcmp (id, "pat3Smooth") == 0) return "Rounds the edges of Pattern 3's steps, so a control glides instead of jumping.";
            if (std::strcmp (id, "lane3") == 0) return "A fourth place in the parallel lane.";
            if (std::strcmp (id, "echoSync") == 0) return "Free, or the Echo's time locked to a beat division of the tempo.";
            if (std::strcmp (id, "corrMode") == 0) return "How Decay breaks the sound: Curve (a soft saturation), Bits (a lost-bits crush), Circuit (an overdriven circuit), Fold (a wavefolder) or Mangle (all of them, unevenly).";
            if (std::strcmp (id, "corrBias") == 0) return "Pushes the waveform off centre before it is bent, for lopsided, even-harmonic grit.";
            if (std::strcmp (id, "corrCrush") == 0) return "How many bits are lost in Bits and Mangle. Low is gentle, high is gritty.";
            if (std::strcmp (id, "corrFold") == 0) return "How far the wave is folded back on itself in Fold and Mangle.";
            if (std::strcmp (id, "manyHarm") == 0) return "How much the voices are tuned to harmonies of the Key and Scale (a choir), instead of only detuned.";
            if (std::strcmp (id, "manyKey") == 0) return "The key the harmonies are tuned to.";
            if (std::strcmp (id, "manyScale") == 0) return "The scale the harmonies are tuned to.";
            if (std::strcmp (id, "manyDetune") == 0) return "How far the voices are detuned from one another.";
            if (std::strcmp (id, "distSync") == 0) return "Free, or the sweep locked to a beat division of the tempo.";
            if (std::strcmp (id, "dispSync") == 0) return "Free, or the sweep locked to a beat division of the tempo.";
            if (std::strcmp (id, "fragReverse") == 0) return "How many of the fragments play backwards.";
            if (std::strcmp (id, "fragFreeze") == 0) return "Holds a moment of the sound and keeps scattering it.";
            if (std::strcmp (id, "fragScramble") == 0) return "How far the fragments are shuffled out of order.";
            if (std::strcmp (id, "haltSpeed") == 0) return "The tape's speed. Below 100% it slows the sound down and drops its pitch; above it winds the sound up.";
            if (std::strcmp (id, "haltStop") == 0) return "How long the tape takes to stop, in seconds.";
            if (std::strcmp (id, "haltMode") == 0) return "How the Halt works: Manual (the switch stops it), Tape Stop (stops and winds up in time), Reverse, or Fwd-Rev (forward, then reverse).";
            if (std::strcmp (id, "haltWow") == 0) return "A slow wobble of the tape's speed.";
            if (std::strcmp (id, "haltFlutter") == 0) return "A fast, fine wobble of the tape's speed.";
            if (std::strcmp (id, "haltMix") == 0) return "Dry to Halt.";
            if (std::strcmp (id, "haltSwitch") == 0) return "Stops the tape by hand (and winds it up again). Automate it to stop the tape at a set point.";
            if (std::strcmp (id, "haltWind") == 0) return "How long the tape takes to wind back up to speed, in seconds.";
            if (std::strcmp (id, "haltUseSeq") == 0) return "Use the 16-step pattern to stop and start the tape in time, instead of the hand switch.";
            if (std::strcmp (id, "haltSeq") == 0) return "The 16 steps: lit steps stop the tape, the others let it run.";
            if (std::strcmp (id, "stamDiv") == 0) return "The length of each repeat, as a beat division of the tempo.";
            if (std::strcmp (id, "stamSlice") == 0) return "How much of each repeat is played, from a short click to the whole slice.";
            if (std::strcmp (id, "stamPitch") == 0) return "The pitch of the repeats, up or down.";
            if (std::strcmp (id, "stamGate") == 0) return "Cuts a gap after each repeat, for a chopped, rhythmic stutter.";
            if (std::strcmp (id, "stamTrig") == 0) return "What starts the Stammer: Always, On Hits (loud hits in the input) or Switch (the switch below).";
            if (std::strcmp (id, "stamMix") == 0) return "Dry to Stammer.";
            if (std::strcmp (id, "stamSwitch") == 0) return "Starts the stutter by hand. Automate it to stutter at a set point.";
            if (std::strcmp (id, "stamSwing") == 0) return "Delays every second repeat, for a swung feel.";
            if (std::strcmp (id, "stamUseSeq") == 0) return "Use the pattern to decide which steps stutter.";
            if (std::strcmp (id, "stamLen") == 0) return "The number of steps in the pattern (1 to 16).";
            if (std::strcmp (id, "stamSeq1") == 0) return "Steps 1 to 4 of the pattern.";
            if (std::strcmp (id, "stamSeq2") == 0) return "Steps 5 to 8 of the pattern.";
            if (std::strcmp (id, "stamSeq3") == 0) return "Steps 9 to 12 of the pattern.";
            if (std::strcmp (id, "stamSeq4") == 0) return "Steps 13 to 16 of the pattern.";
            if (std::strcmp (id, "rendZone") == 0) return "Which seventh of the last two seconds Rend reads from (1 is the newest).";
            if (std::strcmp (id, "rendMode") == 0) return "What Rend does to the sound: Reverse, Skip (jumps), Tear, Bit Shift, Pitch Drop or Freeze.";
            if (std::strcmp (id, "rendTear") == 0) return "How likely an event is at each tick.";
            if (std::strcmp (id, "rendScratch") == 0) return "A DJ scratch: how fast, and which way, a head dragged across the zone reads (a Sigil or the pad can move it).";
            if (std::strcmp (id, "rendRate") == 0) return "How often Rend can strike, when it is not synced.";
            if (std::strcmp (id, "rendMix") == 0) return "Dry to Rend.";
            if (std::strcmp (id, "rendBits") == 0) return "The bit depth of a Bit Shift event: lower is coarser.";
            if (std::strcmp (id, "rendSmear") == 0) return "How much the torn pieces run into each other.";
            if (std::strcmp (id, "rendSync") == 0) return "Free, or Rend locked to a beat division of the tempo.";
            if (std::strcmp (id, "stillStretch") == 0) return "How long the sound is stretched. 1x is its own speed; above that it hangs in the air.";
            if (std::strcmp (id, "stillFreeze") == 0) return "Holds the sound still, like a photograph of one moment.";
            if (std::strcmp (id, "stillGrain") == 0) return "The length of the grains the sound is stretched with, in ms. Short is buzzy, long is smooth.";
            if (std::strcmp (id, "stillSmear") == 0) return "How much the grains blur into each other.";
            if (std::strcmp (id, "stillPitch") == 0) return "Transposes the stretched sound.";
            if (std::strcmp (id, "stillMix") == 0) return "Dry to Stillness.";
            if (std::strcmp (id, "stillSync") == 0) return "Free, or the freeze locked to a beat division of the tempo.";
            if (std::strcmp (id, "stillPos") == 0) return "Where in the recent past the frozen moment is taken from.";
            if (std::strcmp (id, "stillWidth") == 0) return "How wide the stretched sound is in the stereo field.";
            if (std::strcmp (id, "clangTune") == 0) return "The pitch of the bell that rings the sound (a ring modulator whose carrier is a struck bell).";
            if (std::strcmp (id, "clangPartials") == 0) return "How many partials the bell has. More is a richer, more metallic ring.";
            if (std::strcmp (id, "clangColour") == 0) return "The brightness of the bell's partials.";
            if (std::strcmp (id, "clangFollow") == 0) return "How much the Echo's ghosts bend the bell's pitch.";
            if (std::strcmp (id, "clangDecay") == 0) return "How long the bell rings.";
            if (std::strcmp (id, "clangMix") == 0) return "Dry to Clang.";
            if (std::strcmp (id, "clangFine") == 0) return "A fine tuning of the bell, in cents.";
            if (std::strcmp (id, "clangSpread") == 0) return "How far the partials are detuned from one another.";
            if (std::strcmp (id, "clangStrike") == 0) return "How hard the bell is struck: a soft ring or a hard clang.";
            if (std::strcmp (id, "aethRise") == 0) return "How slowly the shimmer swells in after the sound.";
            if (std::strcmp (id, "aethShine") == 0) return "How much of the shimmer is pitched up.";
            if (std::strcmp (id, "aethDecay") == 0) return "How long the shimmer tail lasts.";
            if (std::strcmp (id, "aethSize") == 0) return "The size of the space the shimmer lives in.";
            if (std::strcmp (id, "aethDark") == 0) return "How much of the highs the shimmer absorbs.";
            if (std::strcmp (id, "aethMix") == 0) return "Dry to Aether.";
            if (std::strcmp (id, "aethInterval") == 0) return "The interval the shimmer is pitched at: Octave, Fifth, Octave + Fifth or Two Octaves.";
            if (std::strcmp (id, "aethPre") == 0) return "A delay before the shimmer begins.";
            if (std::strcmp (id, "aethWidth") == 0) return "How wide the shimmer is in the stereo field.";
            if (std::strcmp (id, "orbitRate") == 0) return "How fast the sound circles round you (turns per second, or per beat when synced).";
            if (std::strcmp (id, "orbitSync") == 0) return "Free, or the orbit locked to a beat division of the tempo.";
            if (std::strcmp (id, "orbitWidth") == 0) return "How far it swings from side to side.";
            if (std::strcmp (id, "orbitShape") == 0) return "The shape of the movement: Sine, Triangle, Square or Random.";
            if (std::strcmp (id, "orbitPhase") == 0) return "Where in the circle it starts.";
            if (std::strcmp (id, "orbitMix") == 0) return "Dry to Orbit.";
            if (std::strcmp (id, "orbitSmooth") == 0) return "Smooths the movement so it never clicks.";
            if (std::strcmp (id, "orbitOffset") == 0) return "Shifts the right side of the orbit against the left.";
            if (std::strcmp (id, "tremRate") == 0) return "How fast the volume trembles.";
            if (std::strcmp (id, "tremSync") == 0) return "Free, or the tremor locked to a beat division of the tempo.";
            if (std::strcmp (id, "tremDepth") == 0) return "How deep the tremor goes.";
            if (std::strcmp (id, "tremShape") == 0) return "The shape of each tremble: Sine, Square, Saw or Random.";
            if (std::strcmp (id, "tremOffset") == 0) return "Shifts the right side of the tremor against the left, for a stereo flutter.";
            if (std::strcmp (id, "tremMix") == 0) return "Dry to Tremor.";
            if (std::strcmp (id, "tremSmooth") == 0) return "Smooths the edges of the tremble.";
            if (std::strcmp (id, "tremUseSeq") == 0) return "Use the 16-step pattern as the shape of the tremor.";
            if (std::strcmp (id, "tremSeq") == 0) return "The 16 steps of the tremor pattern.";
            if (std::strcmp (id, "resBody") == 0) return "The body that rings: Bell, Chamber or Strings.";
            if (std::strcmp (id, "resKey") == 0) return "The note the bodies are tuned to.";
            if (std::strcmp (id, "resScale") == 0) return "The scale the bodies are tuned to.";
            if (std::strcmp (id, "resRing") == 0) return "How long the bodies ring.";
            if (std::strcmp (id, "resDamp") == 0) return "How quickly the highs of the ring die away.";
            if (std::strcmp (id, "resMix") == 0) return "Dry to Resonators.";
            if (std::strcmp (id, "resSpread") == 0) return "How far the bodies are spread across the scale.";
            if (std::strcmp (id, "resDetune") == 0) return "How far the bodies are detuned from one another.";
            if (std::strcmp (id, "resExcite") == 0) return "How hard the sound strikes the bodies.";
            if (std::strcmp (id, "gateThresh") == 0) return "The level below which the Gate closes.";
            if (std::strcmp (id, "gateHold") == 0) return "How long the Gate stays open after the sound falls below the threshold.";
            if (std::strcmp (id, "gateRelease") == 0) return "How slowly the Gate closes.";
            if (std::strcmp (id, "gateRange") == 0) return "How far the Gate turns the sound down when closed.";
            if (std::strcmp (id, "gateLook") == 0) return "A short look-ahead, so the Gate opens just before a hit.";
            if (std::strcmp (id, "gateMix") == 0) return "Dry to Gate.";
            if (std::strcmp (id, "gateFilter") == 0) return "The Gate listens only above this frequency, so rumble does not hold it open.";
            if (std::strcmp (id, "gateFlip") == 0) return "Turns the Gate round: it passes the quiet and cuts the loud.";
            if (std::strcmp (id, "sigOmenSrc") == 0) return "Which Omen the Augur Sigil follows: the first or second Omen of one Invocation on the ring.";
            if (std::strcmp (id, "syncHost") == 0) return "Takes the tempo from your host. Off: the free tempo below.";
            if (std::strcmp (id, "bpm") == 0) return "The free tempo, used when Sync To Host is off.";
            if (std::strcmp (id, "masLow") == 0) return "A gentle boost or cut of the lows, after the whole Ritual.";
            if (std::strcmp (id, "masMid") == 0) return "A gentle boost or cut of the mids, after the whole Ritual.";
            if (std::strcmp (id, "masHigh") == 0) return "A gentle boost or cut of the highs, after the whole Ritual.";
            if (std::strcmp (id, "masMidFreq") == 0) return "The centre of the mid band.";
            if (std::strcmp (id, "masPan") == 0) return "Moves the whole Ritual left or right.";
            if (std::strcmp (id, "masWidth") == 0) return "Narrows or widens the whole Ritual. 100% leaves it as it is.";
            if (std::strcmp (id, "link") == 0) return "Links the left and right channels so they are processed together.";
            if (std::strcmp (id, "padX") == 0) return "The pad's horizontal position. It moves everything assigned to its X axis.";
            if (std::strcmp (id, "padY") == 0) return "The pad's vertical position. It moves everything assigned to its Y axis.";
            if (std::strcmp (id, "sigCurve1") == 0) return "The curve the Scribe Sigil plays (8 points, drawn by hand).";
            if (std::strcmp (id, "sigCurve2") == 0) return "The curve for Sigil 2 when it is a Scribe (8 points, drawn by hand).";
            if (std::strcmp (id, "sigCurve3") == 0) return "The curve for Sigil 3 when it is a Scribe (8 points, drawn by hand).";
            if (std::strcmp (id, "sigCurve4") == 0) return "The curve for Sigil 4 when it is a Scribe (8 points, drawn by hand).";
            if (std::strcmp (id, "sigCurve5") == 0) return "The curve for Sigil 5 when it is a Scribe (8 points, drawn by hand).";
            if (std::strcmp (id, "sigCurve6") == 0) return "The curve for Sigil 6 when it is a Scribe (8 points, drawn by hand).";
            if (std::strcmp (id, "sigCurve7") == 0) return "The curve for Sigil 7 when it is a Scribe (8 points, drawn by hand).";
            if (std::strcmp (id, "sigCurve8") == 0) return "The curve for Sigil 8 when it is a Scribe (8 points, drawn by hand).";
            if (std::strcmp (id, "macro1") == 0) return "Macro 1: one knob that moves the two controls assigned to it, each by its own amount.";
            if (std::strcmp (id, "macro1T1") == 0) return "The control Macro 1 moves (choose one of the Invocations that stand in your Ritual).";
            if (std::strcmp (id, "macro1D1") == 0) return "How far Macro 1 pushes that control, up or down.";
            if (std::strcmp (id, "macro1T2") == 0) return "The control Macro 1 moves (choose one of the Invocations that stand in your Ritual).";
            if (std::strcmp (id, "macro1D2") == 0) return "How far Macro 1 pushes that control, up or down.";
            if (std::strcmp (id, "macro2") == 0) return "Macro 2: one knob that moves the two controls assigned to it, each by its own amount.";
            if (std::strcmp (id, "macro2T1") == 0) return "The control Macro 2 moves (choose one of the Invocations that stand in your Ritual).";
            if (std::strcmp (id, "macro2D1") == 0) return "How far Macro 2 pushes that control, up or down.";
            if (std::strcmp (id, "macro2T2") == 0) return "The control Macro 2 moves (choose one of the Invocations that stand in your Ritual).";
            if (std::strcmp (id, "macro2D2") == 0) return "How far Macro 2 pushes that control, up or down.";
            if (std::strcmp (id, "macro3") == 0) return "Macro 3: one knob that moves the two controls assigned to it, each by its own amount.";
            if (std::strcmp (id, "macro3T1") == 0) return "The control Macro 3 moves (choose one of the Invocations that stand in your Ritual).";
            if (std::strcmp (id, "macro3D1") == 0) return "How far Macro 3 pushes that control, up or down.";
            if (std::strcmp (id, "macro3T2") == 0) return "The control Macro 3 moves (choose one of the Invocations that stand in your Ritual).";
            if (std::strcmp (id, "macro3D2") == 0) return "How far Macro 3 pushes that control, up or down.";
            if (std::strcmp (id, "macro4") == 0) return "Macro 4: one knob that moves the two controls assigned to it, each by its own amount.";
            if (std::strcmp (id, "macro4T1") == 0) return "The control Macro 4 moves (choose one of the Invocations that stand in your Ritual).";
            if (std::strcmp (id, "macro4D1") == 0) return "How far Macro 4 pushes that control, up or down.";
            if (std::strcmp (id, "macro4T2") == 0) return "The control Macro 4 moves (choose one of the Invocations that stand in your Ritual).";
            if (std::strcmp (id, "macro4D2") == 0) return "How far Macro 4 pushes that control, up or down.";
            if (std::strcmp (id, "pad1T") == 0) return "A control the pad moves (choose one of the Invocations that stand in your Ritual).";
            if (std::strcmp (id, "pad1D") == 0) return "How far the pad pushes that control.";
            if (std::strcmp (id, "pad1Axis") == 0) return "Which way of the pad moves it: X (across), Y (up and down), or both.";
            if (std::strcmp (id, "pad2T") == 0) return "A control the pad moves (choose one of the Invocations that stand in your Ritual).";
            if (std::strcmp (id, "pad2D") == 0) return "How far the pad pushes that control.";
            if (std::strcmp (id, "pad2Axis") == 0) return "Which way of the pad moves it: X (across), Y (up and down), or both.";
            if (std::strcmp (id, "pad3T") == 0) return "A control the pad moves (choose one of the Invocations that stand in your Ritual).";
            if (std::strcmp (id, "pad3D") == 0) return "How far the pad pushes that control.";
            if (std::strcmp (id, "pad3Axis") == 0) return "Which way of the pad moves it: X (across), Y (up and down), or both.";
            if (std::strcmp (id, "pad4T") == 0) return "A control the pad moves (choose one of the Invocations that stand in your Ritual).";
            if (std::strcmp (id, "pad4D") == 0) return "How far the pad pushes that control.";
            if (std::strcmp (id, "pad4Axis") == 0) return "Which way of the pad moves it: X (across), Y (up and down), or both.";
            if (std::strcmp (id, "pad5T") == 0) return "A control the pad moves (choose one of the Invocations that stand in your Ritual).";
            if (std::strcmp (id, "pad5D") == 0) return "How far the pad pushes that control.";
            if (std::strcmp (id, "pad5Axis") == 0) return "Which way of the pad moves it: X (across), Y (up and down), or both.";
        }
        return "";
    }
}
