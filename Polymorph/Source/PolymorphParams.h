#pragma once

// Polymorph parameter table and presets.

#include "SkParams.h"

namespace poly
{
    enum ParamIndex
    {
        pMenagerie, pVocalize, pMutate,
        pDry, pOutput, pCeiling,
        pSqueakMode,
        pFlock,                 // which creatures: a fixed, repeatable flock (or Random)
        kNumParams
    };

    enum Command { cmdBackfire = 0 };
    enum Event
    {
        evZap = 0,      // a = animal index
        evMove = 1,     // a = animal index, b/c = new home in scene pixels
        evGolden = 2    // the golden unicorn was caught
    };

    // The paddock in scene pixels (224 x 126), shared by the editor and the engine:
    // where an animal stands sets its pan and loudness, the pond and the fairy ring change its voice.
    namespace field
    {
        constexpr float xMin = 36.0f, xMax = 214.0f, yMin = 54.0f, yMax = 120.0f;
        constexpr float pondX = 190.0f, pondY = 110.0f, pondRx = 25.0f, pondRy = 9.0f;
        constexpr float ringX = 72.0f, ringY = 112.0f, ringRx = 13.0f, ringRy = 5.0f;

        inline bool inPond (float x, float y, float pad = 0.0f)
        {
            const float dx = (x - pondX) / (pondRx + pad), dy = (y - pondY) / (pondRy + pad * 0.5f);
            return dx * dx + dy * dy < 1.0f;
        }
        inline bool inRing (float x, float y, float pad = 0.0f)
        {
            const float dx = (x - ringX) / (ringRx + pad), dy = (y - ringY) / (ringRy + pad * 0.5f);
            return dx * dx + dy * dy < 1.0f;
        }
    }

    enum FlockKind { fkRandom = 0, fkPasture, fkBullfrogs, fkHenhouse, fkWoolly, fkSnails, fkPigsty, fkDragons, kNumFlocks };
    inline const char* const kFlock[] = { "Random", "Pasture", "Bullfrogs", "Henhouse", "Woolly", "Snail Trail", "Pigsty", "Dragons" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont   ("menagerie",  "Menagerie",    2.0f, 30.0f, 1.0f, 12.0f, 0, "", 12.0f),
        sk::cont   ("vocalize",   "Vocalize",     0.0f, 100.0f, 1.0f, 80.0f, 0, "%"),
        sk::cont   ("mutate",     "Mutate",       0.0f, 100.0f, 1.0f, 45.0f, 0, "%"),
        sk::cont   ("dry",        "Dry",          0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("output",     "Output",       -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",    "Ceiling",      -24.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::toggle ("squeak",     "Rubber Squeak Mode", false),
        sk::choice ("flock",      "Flock",        kFlock, 1),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Apprentice Pasture", { { pFlock, fkPasture } } },
            { "Swamp of Bullfrogs", { { pFlock, fkBullfrogs }, { pMenagerie, 20.0f }, { pVocalize, 90.0f }, { pMutate, 20.0f } } },
            { "Frantic Henhouse",   { { pFlock, fkHenhouse }, { pMenagerie, 25.0f }, { pVocalize, 85.0f }, { pMutate, 70.0f } } },
            { "Sluggish Snail Trail", { { pFlock, fkSnails }, { pMenagerie, 6.0f }, { pVocalize, 70.0f }, { pMutate, 10.0f } } },
            { "Dragon Aviary",      { { pFlock, fkDragons }, { pMenagerie, 8.0f }, { pVocalize, 95.0f }, { pMutate, 80.0f } } },
            { "Rubber Paddock",     { { pFlock, fkPasture }, { pSqueakMode, 1.0f }, { pVocalize, 100.0f } } },
            { "Barnyard Chorus",    { { pFlock, fkPasture }, { pMenagerie, 28.0f }, { pVocalize, 70.0f }, { pMutate, 35.0f }, { pDry, 20.0f } } },
            { "Pigsty Guttural",    { { pFlock, fkPigsty }, { pMenagerie, 10.0f }, { pVocalize, 80.0f }, { pMutate, 15.0f }, { pOutput, 2.0f } } },
            { "Rubber Henhouse",    { { pFlock, fkHenhouse }, { pSqueakMode, 1.0f }, { pMenagerie, 22.0f }, { pVocalize, 90.0f }, { pMutate, 75.0f } } },
            { "Woolly Choir",       { { pFlock, fkWoolly }, { pMenagerie, 14.0f }, { pVocalize, 85.0f }, { pMutate, 40.0f } } },
            { "Subtle Animal Voice",{ { pFlock, fkPasture }, { pMenagerie, 5.0f }, { pVocalize, 35.0f }, { pMutate, 15.0f }, { pDry, 60.0f } } },
            { "Random Zoo",         { { pFlock, fkRandom }, { pMenagerie, 16.0f }, { pMutate, 60.0f } } }
        };
        return p;
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pMenagerie: return "Menagerie: how many creatures graze in the paddock (2 to 30). Each one gives your track its own treatment: bleat, sub squelch, stutter, sludge, grit or shimmer.";
            case pVocalize:  return "Vocalize: how much animal there is in what you hear. Turn it up for the creatures, down to let your track through (Dry in the drawer adds the untouched track).";
            case pMutate:    return "Mutate: how wild the pitch shifts and formant detuning are when creatures are zapped.";
            case pFlock: return "Which creatures live in the paddock. Pasture is a balanced mix; Bullfrogs, Henhouse, Woolly, Snail Trail, Pigsty and Dragons are mostly one species (so the herd bonus is on); Random rolls a new mix. Fixed flocks are the same every time. Zapping or Backfire change them until you pick a flock again.";
            case pSqueakMode: return "Rubber Squeak Mode: turns every creature into a high-pitched rubber version of itself.";
            default: return "Polymorph: zap animals to make them solo, drag them around to mix them (left/right pans, front is louder), drop them in the pond (underwater) or the fairy ring (backwards), and catch the golden unicorn.";
        }
    }
}
