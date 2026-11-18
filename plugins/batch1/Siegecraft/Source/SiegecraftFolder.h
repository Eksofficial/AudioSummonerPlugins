#pragma once

// Siegecraft: what each bank looks for when it is pointed at a folder (SkFolder.h).
// The words are matched in file and folder names; the ranges are first guesses.

#include "SiegecraftParams.h"
#include "SkFolder.h"

namespace sgc
{
    inline std::vector<sk::folder::Target> folderTargets()
    {
        using sk::folder::Prof;
        std::vector<sk::folder::Target> t;
        // ucs: CatID prefixes of the Universal Category System (category + sub-category short codes, such as
        // CRWDWalla or DSGNStngr); a UCS-named file is placed by these first, the words and ranges come after.
        // The prefixes are from memory of the UCS list: send a few CatIDs from your library to check them.
        auto add = [&t] (int bank, const char* kw, const char* avoid, Prof p, const char* ucs)
        {
            t.push_back ({ kBankFirst[bank], kBankCount[bank], { kBankNames[bank], kw, avoid, p, ucs } });
        };
        add (bSteel,  "sword,steel,clash,clang,blade,shield,parry,metal,armor,armour,weapon,axe,mace,dagger,swordfight",
                      "wind,voice,crowd",
                      Prof().sec (0.1f, 2.5f).attack (0, 0.03f).tonal (0, 0.7f).bright (0.25f, 1).hits (1, 6), "WEAPSwrd,WEAPAxe,WEAPKnif,WEAPPole,WEAPBlnt,WEAPArmr,WEAPMisc,FGHTImpt,FGHTMisc,METLImpt,METLFric,METLTonl,CHAINImpt");
        add (bFlight, "arrow,whistle,whoosh,flyby,fly by,flyover,projectile,shell,incoming,bolt,swish,missile,volley",
                      "voice",
                      Prof().sec (0.3f, 3).attack (0.02f, 3).tonal (0, 0.6f).steady (0.2f, 0.8f).hits (1, 1.5f), "WHSH,SWSH,WEAPArro,WEAPBow,BLLTBy,BLLTRico,DSGNWhsh");
        add (bImpact, "impact,thud,hit,slam,smash,crash,thump,body,punch,blow,land",
                      "",
                      Prof().sec (0.15f, 3).attack (0, 0.03f).low (0.25f, 1).tonal (0, 0.6f).hits (1, 2), "DSGNImpt,DSGNStngr,MUSCStngr,FGHTBf,FGHTImpt,ROCKImpt,WOODImpt,DIRTImpt,BLLTImpt,DESTRCrsh,DESTRClpse");
        add (bHoof,   "hoof,hooves,horse,gallop,canter,trot,cavalry,riders",
                      "",
                      Prof().sec (0.2f, 3).attack (0, 0.04f).tonal (0, 0.5f).hits (1, 16), "FEETHors,ANMLHors,FEETAnml,MOVEAnml");
        add (bSiege,  "cannon,catapult,trebuchet,siege,ballista,explosion,blast,boom,artillery,mortar,bombard",
                      "",
                      Prof().sec (0.6f, 3).attack (0, 0.06f).low (0.35f, 1).decay (0.4f, 3), "GUNCano,GUNArtl,EXPLReal,EXPLDsgn,EXPLMisc,WEAPSiege,DSGNBoom,DSGNRmbl");
        add (bVoice,  "voice,shout,scream,yell,grunt,groan,cry,charge,soldier,male,warcry,battlecry",
                      "crowd,horn,choir,walla",
                      Prof().sec (0.25f, 3).tonal (0.3f, 1).steady (0.1f, 0.8f).hits (1, 4), "VOXEfrt,VOXScrm,VOXMale,VOXFem,VOXCry,VOXReac,VOXHist,VOXMisc");
        add (bDrum,   "drum,tom,taiko,timpani,bodhran,tabor,snare",
                      "",
                      Prof().sec (0.15f, 3).attack (0, 0.03f).tonal (0.25f, 1).low (0.3f, 1), "MUSCPerc,MUSCTnprc");
        add (bHorn,   "horn,trumpet,bugle,carnyx,fanfare,brass,conch,signal",
                      "hoof",
                      Prof().sec (0.7f, 3).attack (0.02f, 0.6f).tonal (0.6f, 1).steady (0.35f, 1).hits (1, 2), "HORNTrad,HORNAir,HORNCele,HORNMisc,MUSCBrass,DSGNBram");
        add (bCrowd,  "crowd,roar,mob,army,battle,ambience,ambient,walla,cheer,horde,melee,chant",
                      "",
                      Prof().sec (1.5f).tonal (0, 0.5f).steady (0.35f, 1).hits (1, 3), "CRWDBatl,CRWDAngr,CRWDCheer,CRWDApls,CRWDWalla,CRWDMisc,CRWDPanic,CRWDReac,CRWDLoop,CRWDCele,CRWDLaff,MOVECrwd,AMBWar");
        return t;
    }
}
