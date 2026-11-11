#pragma once

// Conflux: Manifestations (presets), Sacraments and help. The parameter table itself
// (enums, ParamInfo, targets, Bindings) is in ConfluxParamTable.h.

#include "ConfluxParamTable.h"

namespace cfx
{
    //==========================================================================
    // Manifestations (presets)
    enum SlotValue { sEmpty = 0, sVoid, sEcho, sCorr, sMany, sDist, sDisp, sVeil, sFrag, sSupp, sHalt, sStammer, sRend, sStill, sClang, sAether, sOrbit, sTremor, sReson, sGate };
    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "The Drowned Hours", { { pSlot0, sCorr }, { pSlot1, sEcho }, { pSlot2, sVoid }, { pSlot3, sVeil }, { pSlot4, sMany }, { pSlot5, sSupp }, { pSlot6, sFrag },
                                     { pEcTime, 380 }, { pVdDepth, 70 }, { pVdHunger, 55 }, { pVdHold, 40 }, { pVdMix, 50 }, { pEcMix, 45 }, { pFgMix, 20 },
                                     { pSg1T1, 3 }, { pSg1D1, 60 }, { pSg2T1, 16 }, { pSg2D1, 50 }, { pSg0T1, 7 }, { pSg0D1, 40 } } },
            { "Shattered Choir",   { { pSlot0, sFrag }, { pSlot1, sMany }, { pSlot2, sDisp }, { pSlot3, sEcho }, { pSlot4, sVoid }, { pSlot5, sSupp }, { pSlot6, sEmpty },
                                     { pFgDensity, 70 }, { pFgSize, 25 }, { pFgMix, 55 }, { pMnVoices, 85 }, { pMnMix, 60 }, { pEcSpawn, 15 }, { pEcMix, 35 },
                                     { pSg2T1, 16 }, { pSg2D1, 50 }, { pSg5T1, 24 }, { pSg5D1, 40 }, { pSg5Sync, 0 }, { pSg5Rate, 36 } } },
            { "Bent Hours",        { { pSlot0, sDist }, { pSlot1, sVoid }, { pSlot2, sEcho }, { pSlot3, sCorr }, { pSlot4, sVeil }, { pSlot5, sDisp }, { pSlot6, sSupp }, { pSlot7, sMany },
                                     { pDsDepth, 65 }, { pDsPull, 70 }, { pDsFeedback, 55 }, { pDsMix, 55 }, { pVdMix, 40 }, { pEcMix, 35 }, { pCoDrive, 30 }, { pMnMix, 35 },
                                     { pSg3T1, 21 }, { pSg3D1, 70 }, { pSg3Rate, 35 } } },
            { "Cathedral of Ash",  { { pSlot0, sCorr }, { pSlot1, sVoid }, { pSlot2, sVeil }, { pSlot3, sEmpty }, { pSlot4, sEmpty },
                                     { pCoDrive, 55 }, { pCoRot, 50 }, { pCoMix, 70 }, { pVdDepth, 85 }, { pVdHold, 55 }, { pVdBloom, 50 }, { pVdMix, 60 }, { pVlHide, 55 } } },
            { "Whisper Court",     { { pSlot0, sMany }, { pSlot1, sEcho }, { pSlot2, sVoid }, { pSlot3, sEmpty }, { pSlot4, sEmpty },
                                     { pMnVoices, 85 }, { pMnUnrest, 60 }, { pMnMix, 60 }, { pEcDrift, 50 }, { pEcDecay, 55 }, { pEcTime, 260 }, { pVdDepth, 50 }, { pVdMix, 35 },
                                     { pSg2T1, 16 }, { pSg2D1, 45 } } },
            { "Rot Garden",        { { pSlot0, sCorr }, { pSlot1, sEcho }, { pSlot2, sVeil }, { pSlot3, sEmpty }, { pSlot4, sEmpty },
                                     { pCoRot, 80 }, { pCoDrive, 50 }, { pEcDecay, 70 }, { pEcLife, 70 }, { pVlHide, 60 }, { pVlAperture, 65 },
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
                                     { pCoDrive, 60 }, { pVdHunger, 90 }, { pVdDepth, 80 }, { pVdHold, 60 }, { pVdMix, 65 }, { pSpTarget, 1 }, { pSpThresh, -22 },
                                     { pSg1T1, 2 }, { pSg1D1, 70 } } },
            { "Two Rooms",         { { pSlot0, sCorr }, { pSlot1, sEcho }, { pSlot2, sVoid }, { pSlot3, sEmpty }, { pSlot4, sEmpty },
                                     { pLane0, sMany }, { pLane1, sDisp }, { pLaneLevel, 60 }, { pCoDrive, 35 }, { pCoMix, 60 }, { pVdMix, 40 }, { pMnVoices, 85 }, { pMnMix, 70 } } },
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
                                     { pRdMode, 2 }, { pRdTear, 45 }, { pRdMix, 50 }, { pRdSync, 4 }, { pCoDrive, 35 }, { pCoMix, 60 }, { pVlHide, 50 },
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
                                     { pSpThresh, -20 }, { pSpRatio, 4 }, { pCoDrive, 45 }, { pCoMix, 55 }, { pGtThresh, -42 }, { pGtRange, -30 },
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
        };
        return p;
    }

    // the Grimoire's categories, one per factory Manifestation (same order as presets())
    inline const char* const kCategories[] = { "Ruin", "Choir", "Ruin", "Space", "Choir", "Ruin", "Motion", "Motion", "Space", "Motion", "Quiet", "Choir", "Space", "Space", "Choir", "Quiet",
                                               "Time", "Time", "Ruin", "Time", "Bells", "Space", "Motion", "Motion", "Bells", "Time", "Space", "Ruin", "Bells", "Choir" };
    inline const char* const kCategoryNames[] = { "Ruin", "Choir", "Space", "Motion", "Quiet", "Time", "Bells" };
    constexpr int kNumCategories = 7;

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
            { "Rotting Choir",     2, { iCorr, iMany, 0 },  { { pCoDrive, 45 }, { pCoRot, 70 }, { pCoMix, 70 }, { pMnVoices, 80 }, { pMnUnrest, 70 }, { pMnMix, 65 } } },
            { "Shattered Veil",    2, { iFrag, iVeil, 0 },  { { pFgDensity, 70 }, { pFgSize, 25 }, { pFgMix, 55 }, { pVlHide, 70 }, { pVlFocus, 70 } } },
            { "Bent Gate",         2, { iDist, iVoid, 0 },  { { pDsPull, 75 }, { pDsDepth, 65 }, { pDsMix, 55 }, { pVdDepth, 65 }, { pVdHunger, 60 }, { pVdMix, 50 } } },
            { "Hungry Hollow",     2, { iSupp, iVoid, 0 },  { { pSpTarget, 1 }, { pSpThresh, -24 }, { pSpRestraint, 85 }, { pVdHunger, 80 }, { pVdDepth, 75 }, { pVdMix, 60 } } },
            { "Ash Whisper",       3, { iCorr, iVeil, iEcho }, { { pCoRot, 65 }, { pVlHide, 55 }, { pEcDecay, 60 }, { pEcMix, 40 } } },
            { "Twin Moons",        2, { iDisp, iMany, 0 },  { { pPhPlanes, 80 }, { pPhDepth, 75 }, { pMnVoices, 75 }, { pMnSpread, 90 } } },
            { "The Last Echo",     3, { iEcho, iCorr, iVoid }, { { pEcLife, 80 }, { pEcDecay, 60 }, { pCoRot, 60 }, { pVdDepth, 85 }, { pVdHold, 50 } } },
            { "Frozen Choir",      2, { iStill, iAether, 0 }, { { pSlStretch, 2.0f }, { pSlSmear, 45 }, { pSlMix, 55 }, { pAeRise, 40 }, { pAeShine, 55 }, { pAeMix, 40 } } },
            { "Bell Chamber",      2, { iClang, iReson, 0 }, { { pClTune, 52 }, { pClPartials, 5 }, { pClMix, 35 }, { pRsBody, 0 }, { pRsRing, 55 }, { pRsMix, 40 } } },
            { "Spinning Pulse",    2, { iOrbit, iTremor, 0 }, { { pOrSync, 2 }, { pOrWidth, 70 }, { pTrSync, 4 }, { pTrDepth, 50 }, { pTrSmooth, 30 } } },
            { "Torn Rot",          2, { iRend, iCorr, 0 }, { { pRdMode, 2 }, { pRdTear, 40 }, { pRdMix, 50 }, { pCoDrive, 40 }, { pCoRot, 55 }, { pCoMix, 60 } } },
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
        return "";
    }
}
