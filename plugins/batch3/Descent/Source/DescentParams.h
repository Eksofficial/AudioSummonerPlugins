#pragma once

// Descent parameter table and presets.
//
// The sound is the chain: six slots (a module and its amount, played in
// order) plus the audition slot (what a reward card sounds like before you
// take it), the relics that change the sound (on/off), and the globals.
// The run itself (map, health, gold, levels, the other relics) is saved
// with the project; the parameters are what you hear, so renders match.

#include "SkParams.h"
#include <algorithm>

namespace dsc
{
    constexpr int kSlots = 6;          // the chain
    constexpr int kPreview = kSlots;   // the audition slot

    enum ParamIndex
    {
        pSlot0T, pSlot0A, pSlot1T, pSlot1A, pSlot2T, pSlot2A, pSlot3T, pSlot3A, pSlot4T, pSlot4A, pSlot5T, pSlot5A,
        pPreviewT, pPreviewA,
        pFifthBell, pDrummersSkull, pMoonMirror, pIronLung, pGoldenRatio, pChoirStone, pBlackCandle,
        pMix, pIntensity, pTone, pWidth, pOutput, pCeiling,
        // 2.0 (appended so older sessions and automation keep their places)
        pSlot0L, pSlot1L, pSlot2L, pSlot3L, pSlot4L, pSlot5L, pPreviewL,
        pCurseLevel, pQuietFights,
        kNumParams
    };
    inline int slotType (int s) { return pSlot0T + 2 * s; }
    inline int slotAmount (int s) { return pSlot0A + 2 * s; }
    inline int slotLevel (int s) { return pSlot0L + s; }   // s = kPreview: the audition's level

    // The parameters a run writes (the chain, its levels and the sound relics).
    inline bool isRunParam (int i)
    {
        return i < pPreviewT || (i >= pFifthBell && i <= pBlackCandle) || (i >= pSlot0L && i <= pSlot5L);
    }
    inline bool isAuditionParam (int i) { return i == pPreviewT || i == pPreviewA || i == pPreviewL; }

    inline const char* const kLevelNames[3] = { "I", "II", "III" };

    // The modules. Families decide what a module does in a fight.
    enum Family { famNone = 0, famDrive, famTime, famMotion, famSpace, famPitch, famFilter, famDynamics, famCurse, kNumFamilies };

    enum Module
    {
        mEmpty = 0,
        mEmberPact, mRottingFuzz, mBoneCrusher, mTwistedFold, mFever,
        mDamnedEcho, mGraveEcho, mChainSlap, mDeathRattle, mBackwardPrayer,
        mShudder, mWhispers, mSeasick, mWraithWind, mPhantasm,
        mBlackCathedral, mCrypt, mFallenChoir, mTwinSouls, mTheVoid,
        mDemonVoice, mImpVoice, mUnholyFifth, mPossession, mInfernalBells,
        mBloodletting, mBurialShroud, mRitualSweep, mTongues, mIronMaiden,
        mStrangle, mHeartbeat, mBoneSnap,
        mHiss, mWow, mMud, mCrackle, mSquash,
        kNumModules
    };
    constexpr int kFirstCurse = mHiss;

    inline const char* const kModuleNames[kNumModules] =
    {
        "Empty",
        "Ember Pact", "Rotting Fuzz", "Bone Crusher", "Twisted Fold", "Fever",
        "Damned Echo", "Grave Echo", "Chain Slap", "Death Rattle", "Backward Prayer",
        "Shudder", "Whispers", "Seasick", "Wraith Wind", "Phantasm",
        "Black Cathedral", "Crypt", "Fallen Choir", "Twin Souls", "The Void",
        "Demon Voice", "Imp Voice", "Unholy Fifth", "Possession", "Infernal Bells",
        "Bloodletting", "Burial Shroud", "Ritual Sweep", "Tongues", "Iron Maiden",
        "Strangle", "Heartbeat", "Bone Snap",
        "Blessing: Hiss", "Blessing: Wow", "Blessing: Mud", "Blessing: Crackle", "Blessing: Squash",
    };

    inline Family familyOf (int m)
    {
        if (m <= mEmpty || m >= kNumModules) return famNone;
        if (m <= mFever) return famDrive;
        if (m <= mBackwardPrayer) return famTime;
        if (m <= mPhantasm) return famMotion;
        if (m <= mTheVoid) return famSpace;
        if (m <= mInfernalBells) return famPitch;
        if (m <= mIronMaiden) return famFilter;
        if (m <= mBoneSnap) return famDynamics;
        return famCurse;
    }
    inline const char* const kFamilyNames[kNumFamilies] = { "", "Drive", "Time", "Motion", "Space", "Pitch", "Filter", "Dynamics", "Curse" };

    inline const char* moduleBlurb (int m)
    {
        static const char* const b[kNumModules] =
        {
            "",
            "tape drive: warm saturation", "fuzz: buzzing and gated", "bitcrush: fewer bits, lower rate", "wavefolder: glassy grit", "exciter: new highs from the old",
            "echo: ping-pong, dotted 1/8", "tape echo: dark, wobbling", "slapback: one quick bounce", "stutter: a gate on the 16ths", "reverse: the last beat, backwards",
            "tremolo on the 8ths", "auto-pan on the beat", "vibrato: pitch wobble", "flanger: a jet in the sky", "phaser: sweeping notches",
            "reverb: a vast hall", "reverb: a small dark room", "shimmer: an octave-up tail", "chorus: two voices drifting", "stereo widener",
            "pitch: an octave down", "pitch: an octave up", "pitch: a fifth up", "detune: doubled, slightly out", "ring modulator",
            "low cut: bleeds the lows out", "low-pass: under a shroud", "resonant filter swept on the bar", "formant: a vowel that talks", "comb filter: a metal tube",
            "compressor: chokes the peaks", "pump: ducks on the beat", "transient shaper: sharper hits",
            "a hero's blessing: tape hiss", "a hero's blessing: slow pitch sag", "a hero's blessing: muddy low mids", "a hero's blessing: dust and clicks", "a hero's blessing: no punch left",
        };
        return m > mEmpty && m < kNumModules ? b[m] : "";
    }

    inline const char* const kRelicNames[] = { "Profane Bell", "Drummer's Skull", "Blood Moon", "Iron Lung", "Black Sigil", "Choir of Bones", "Black Candle" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("slot1",     "Slot 1",          kModuleNames, mEmberPact),
        sk::cont   ("slot1Amt",  "Slot 1 Amount",   0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::choice ("slot2",     "Slot 2",          kModuleNames, mCrypt),
        sk::cont   ("slot2Amt",  "Slot 2 Amount",   0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::choice ("slot3",     "Slot 3",          kModuleNames, mEmpty),
        sk::cont   ("slot3Amt",  "Slot 3 Amount",   0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("slot4",     "Slot 4",          kModuleNames, mEmpty),
        sk::cont   ("slot4Amt",  "Slot 4 Amount",   0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("slot5",     "Slot 5",          kModuleNames, mEmpty),
        sk::cont   ("slot5Amt",  "Slot 5 Amount",   0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("slot6",     "Slot 6",          kModuleNames, mEmpty),
        sk::cont   ("slot6Amt",  "Slot 6 Amount",   0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("audition",  "Audition",        kModuleNames, mEmpty),
        sk::cont   ("auditionAmt", "Audition Amount", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::toggle ("fifthBell",     "Relic: Profane Bell", false),
        sk::toggle ("drummersSkull", "Relic: Drummer's Skull", false),
        sk::toggle ("moonMirror",    "Relic: Blood Moon", false),
        sk::toggle ("ironLung",      "Relic: Iron Lung", false),
        sk::toggle ("goldenRatio",   "Relic: Black Sigil", false),
        sk::toggle ("choirStone",    "Relic: Choir of Bones", false),
        sk::toggle ("blackCandle",   "Relic: Black Candle", false),
        sk::cont   ("mix",       "Mix",             0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("intensity", "Intensity",       0.0f, 150.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("tone",      "Tone",            -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("width",     "Width",           0.0f, 200.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("output",    "Output",          -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",   "Ceiling",         -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::choice ("slot1Lvl",  "Slot 1 Level",    kLevelNames, 0),
        sk::choice ("slot2Lvl",  "Slot 2 Level",    kLevelNames, 0),
        sk::choice ("slot3Lvl",  "Slot 3 Level",    kLevelNames, 0),
        sk::choice ("slot4Lvl",  "Slot 4 Level",    kLevelNames, 0),
        sk::choice ("slot5Lvl",  "Slot 5 Level",    kLevelNames, 0),
        sk::choice ("slot6Lvl",  "Slot 6 Level",    kLevelNames, 0),
        sk::choice ("auditionLvl", "Audition Level", kLevelNames, 0),
        sk::cont   ("curseLevel", "Curse Level",    0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::toggle ("quietFights", "Quiet Fights",  false),
    };

    // Factory presets are finished builds (they open in Sandbox, your run waits).
    inline const std::vector<sk::Preset>& presets()
    {
        // a rite's amount above 100 means a level: 1xx = II, 2xx = III (amount = the rest)
        auto chain = [] (std::initializer_list<std::pair<int, float>> mods, std::vector<std::pair<int, float>> extra = {})
        {
            std::vector<std::pair<int, float>> v;
            int s = 0;
            for (auto& m : mods)
            {
                const int lv = (int) (m.second / 100.0f);
                v.push_back ({ slotType (s), (float) m.first }); v.push_back ({ slotAmount (s), m.second - 100.0f * (float) lv });
                v.push_back ({ slotLevel (s), (float) std::min (2, lv) });
                ++s;
            }
            for (; s < kSlots; ++s) { v.push_back ({ slotType (s), 0.0f }); v.push_back ({ slotAmount (s), 0.0f }); v.push_back ({ slotLevel (s), 0.0f }); }
            v.insert (v.end(), extra.begin(), extra.end());
            return v;
        };
        static const std::vector<sk::Preset> p =
        {
            { "First Steps",          chain ({ { mEmberPact, 30 }, { mCrypt, 30 } }) },
            { "Crypt Walker",         chain ({ { mBloodletting, 25 }, { mEmberPact, 45 }, { mGraveEcho, 50 }, { mCrypt, 60 } }) },
            { "Sunken Choir",         chain ({ { mBurialShroud, 35 }, { mTwinSouls, 50 }, { mFallenChoir, 70 }, { mBlackCathedral, 55 } }, { { pChoirStone, 1 } }) },
            { "Profane Bells",           chain ({ { mDamnedEcho, 60 }, { mFallenChoir, 40 }, { mTheVoid, 50 } }, { { pFifthBell, 1 } }) },
            { "Loudness Knight",      chain ({ { mBoneSnap, 50 }, { mRottingFuzz, 45 }, { mStrangle, 70 }, { mFever, 35 } }, { { pIronLung, 1 } }) },
            { "Drummer's Pit",        chain ({ { mEmberPact, 60 }, { mHeartbeat, 55 }, { mChainSlap, 40 }, { mCrypt, 35 } }, { { pDrummersSkull, 1 } }) },
            { "Blood Moon Machine",      chain ({ { mRitualSweep, 60 }, { mWhispers, 50 }, { mPhantasm, 45 }, { mDamnedEcho, 35 } }, { { pMoonMirror, 1 } }) },
            { "Broken Radio",         chain ({ { mBloodletting, 55 }, { mBoneCrusher, 50 }, { mInfernalBells, 25 }, { mDeathRattle, 40 } }) },
            { "Underworld",           chain ({ { mDemonVoice, 55 }, { mEmberPact, 40 }, { mBurialShroud, 40 }, { mBlackCathedral, 50 } }) },
            { "Blessed and Haunted",         chain ({ { mGraveEcho, 55 }, { mSeasick, 30 }, { mBackwardPrayer, 45 }, { mCrypt, 45 }, { mHiss, 50 } }, { { pBlackCandle, 1 } }) },
            { "Glass Cathedral",      chain ({ { mTwistedFold, 30 }, { mUnholyFifth, 45 }, { mFallenChoir, 65 }, { mTheVoid, 60 } }, { { pChoirStone, 1 } }) },
            { "Black Sigil",         chain ({ { mTongues, 60 }, { mTwinSouls, 40 }, { mDamnedEcho, 40 } }, { { pGoldenRatio, 1 } }) },
            // 2.0: builds with levelled rites (II widens, III adds a second voice)
            { "Ghost Repeats",        chain ({ { mBloodletting, 20 }, { mGraveEcho, 255 }, { mTwinSouls, 140 }, { mCrypt, 40 } }) },
            { "Ember Choir",          chain ({ { mEmberPact, 250 }, { mPossession, 260 }, { mBlackCathedral, 145 } }) },
            { "Cured",                chain ({ { mBloodletting, 130 }, { mBurialShroud, 120 }, { mStrangle, 140 }, { mFever, 130 }, { mTheVoid, 135 }, { mGraveEcho, 135 } }) },
        };
        return p;
    }

    inline const char* help (int p)
    {
        if (p >= pSlot0T && p <= pSlot5A)
            return (p - pSlot0T) % 2 == 0 ? "A rite in your chain. The chain plays in order, slot 1 first. In a run, the run fills these; in Sandbox you choose."
                                          : "How strong this rite is. In a run it comes from its rarity and level.";
        switch (p)
        {
            case pPreviewT: case pPreviewA: return "The reward you are auditioning: heard at the end of the chain until you take it or move on.";
            case pFifthBell: return "Relic (Profane Bell): every echo rings a fifth up.";
            case pDrummersSkull: return "Relic (Drummer's Skull): the drive rites follow your track's hits.";
            case pMoonMirror: return "Relic (Blood Moon): every moving rite locks to your song's beat and bar.";
            case pIronLung: return "Relic (Iron Lung): a gentle glue compressor at the end of the chain.";
            case pGoldenRatio: return "Relic (Black Sigil): the rite in slot 1 is a quarter stronger.";
            case pChoirStone: return "Relic (Choir of Bones): the Fallen Choir rings an octave and a fifth up.";
            case pBlackCandle: return "Relic (Black Candle): the heroes' blessings sound half as strong.";
            case pMix: return "How much of the chain you hear against your dry track.";
            case pIntensity: return "Scales every rite in the chain at once.";
            case pTone: return "Tilts the chain's output darker or brighter.";
            case pWidth: return "Narrows or widens the chain's output.";
            case pOutput: return "Output level.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            case pSlot0L: case pSlot1L: case pSlot2L: case pSlot3L: case pSlot4L: case pSlot5L:
                return "The rite's level. II widens it, III adds a second voice (a pitched ghost repeat, a tape-saturated parallel, a detuned choir...). In a run, empowering sets it.";
            case pPreviewL: return "The audition's level.";
            case pCurseLevel: return "How deep the enemies' curses go in what you hear (fights only). The game still scores the full curse on a hidden copy, so turning it down never makes a fight easier.";
            case pQuietFights: return "Quiet Fights: the curse is only put on a hidden copy that the game listens to, so your track is not ruined while you play. Off: you hear the curse. Curses never reach an offline render or bounce.";
            default: return "";
        }
    }
}
