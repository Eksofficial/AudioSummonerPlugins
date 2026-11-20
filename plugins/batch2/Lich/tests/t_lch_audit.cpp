// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/batch2/Lich/Source plugins/batch2/Lich/tests/t_lch_audit.cpp
// Measures every preset and every stage on a synthetic speech-like voice: loudness against the input, peak, noise in silence,
// hiss (energy above 10 kHz), garble (periodicity). Synthetic numbers only.
#include "lch_audit.h"
using namespace lau;
static void line (const char* n, const Feat& f, const Feat* base = nullptr)
{
    printf ("%-34s dLUFS %+6.1f  peak %6.1f  floor %7.1f  tail %7.1f  roomGain %6.1f  hf10k %6.1f  per %.2f  cpu %4.1f%%%s\n", n, f.dLufs, f.peak, f.floorDb, f.tailDb, f.gapGain, f.hf, f.per, f.cpu, f.bad ? " NaN!" : "");
    (void) base;
}
int main (int argc, char** argv)
{
    const bool stages = argc > 1 && std::string (argv[1]) == "stages";
    const Voice clean = makeVoice (-300.0), noisy = makeVoice (-52.0);
    { const Feat in = [&] { Feat f; f.lufsIn = lufs (asD (clean.x)); return f; }(); printf ("input %.1f LUFS-ish, room room noise test at -52 dBFS\n", in.lufsIn); }
    if (! stages)
    {
        for (auto& pr : lch::presets()) line (pr.name, measure (presetVals (pr), clean, noisy, -52.0));
        return 0;
    }
    // stages one at a time on the default (Lich), each at a strong setting
    struct S { const char* n; int p; float v; int p2 = -1; float v2 = 0; };
    const S st[] = {
        { "default (Lich)", -1, 0 },
        { "Rasp 0", lch::pRasp, 0 }, { "Rasp 60", lch::pRasp, 60 },
        { "Dead 0", lch::pDead, 0 }, { "Dead 80", lch::pDead, 80 },
        { "Ribcage 80", lch::pRibcage, 80 },
        { "Rot 60", lch::pRot, 60 },
        { "Sub 60", lch::pSub, 60 }, { "Doubles 70 x4", lch::pDoubles, 70 }, { "Harmony 60", lch::pHarmony, 60 },
        { "Spirit 60", lch::pSpirit, 60 }, { "Chorus 60", lch::pChorus, 60 }, { "Tremble 60", lch::pTremble, 60 },
        { "Hex 50", lch::pHex, 50 }, { "Echo 40", lch::pEcho, 40 },
        { "Growl Fry 60", lch::pGrowl, 60, lch::pGrowlType, 0 }, { "Growl Death 60", lch::pGrowl, 60, lch::pGrowlType, 1 },
        { "Growl Roar 60", lch::pGrowl, 60, lch::pGrowlType, 2 }, { "Growl Gargle 60", lch::pGrowl, 60, lch::pGrowlType, 3 },
        { "Growl Hiss 60", lch::pGrowl, 60, lch::pGrowlType, 4 },
        { "Second Demon", lch::pSecond, 6 }, { "PreWhisper 80", lch::pPreWhisper, 80 }, { "Possess 60", lch::pPossess, 60 },
        { "Idle Breath", lch::pIdle, 1 }, { "Idle Snore", lch::pIdle, 4 }, { "Distance 60", lch::pDistance, 60 },
        { "Env Cave", lch::pEnv, 1 }, { "Clarity 60", lch::pClarity, 60 }, { "Slam 60", lch::pSlam, 60 },
        { "Pitch 0 Throat 0", lch::pPitch, 0, lch::pThroat, 0 }, { "Pitch -12 Throat -8", lch::pPitch, -12, lch::pThroat, -8 },
        { "Pitch +8 Throat +6", lch::pPitch, 8, lch::pThroat, 6 }, { "Mix 0 (dry only)", lch::pMix, 0 },
    };
    for (auto& s : st)
    {
        auto p = defaults();
        if (s.p >= 0) p[(size_t) s.p] = s.v;
        if (s.p2 >= 0) p[(size_t) s.p2] = s.v2;
        line (s.n, measure (p, clean, noisy, -52.0));
    }
    for (int c = 0; c < lch::kNumCreatures; ++c)
    {
        auto p = defaults(); p[lch::pCreature] = (float) c; p[lch::pPitch] = 0; p[lch::pThroat] = 0;
        line (lch::kCreatures[c], measure (p, clean, noisy, -52.0));
    }
}
