#pragma once

// Legion: what each bank (and each of the four beds) looks for when it is pointed at a
// folder (SkFolder.h). The words are matched in file and folder names; the ranges are first guesses.

#include "LegionParams.h"
#include "SkFolder.h"

namespace lgn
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
        add (bSteps,  "step,footstep,foot,walk,march,boot,stomp,tread,gravel,mud,stride",
                      "hoof,horse",
                      Prof().sec (0.05f, 3).attack (0, 0.03f).low (0.1f, 0.8f).tonal (0, 0.5f).hits (1, 6), "FSTP,FOLYFs,FOLYFt,FOLYStep,FOOT");
        add (bGear,   "armor,armour,mail,chain,plate,cloth,leather,gear,rustle,buckle,clink,jingle,equipment,sheath,scabbard,belt",
                      "",
                      Prof().sec (0.1f, 3).bright (0.3f, 1).tonal (0, 0.5f).hits (1, 10), "ARMR,CLTH,LTHR,CHAIN,CHN,FOLYArm,FOLYGear,FOLYProp,METLJing,METLRtl,KEYS");
        add (bFight,  "fight,clash,sword,steel,melee,blade,shield,parry,clang,swing,hit,combat,punch,weapon",
                      "",
                      Prof().sec (0.1f, 3).attack (0, 0.04f).bright (0.15f, 1).hits (1, 6), "FGHT,WEAP,METLImpt,METLClang,IMPTMet,SWRD");
        add (bVoices, "voice,shout,scream,yell,grunt,groan,cry,charge,soldier,male,warcry,battlecry",
                      "crowd,horn,choir,walla",
                      Prof().sec (0.25f, 3).tonal (0.3f, 1).steady (0.1f, 0.8f).hits (1, 4), "VOX,HUMNScr,HUMNShout,HUMNYell,HUMNGrnt,HUMNVox,FGHTGrnt");
        add (bDrums,  "drum,tom,taiko,timpani,bodhran,tabor,snare",
                      "",
                      Prof().sec (0.15f, 3).attack (0, 0.03f).tonal (0.25f, 1).low (0.3f, 1), "MUSCDrum,MUSCPerc,MUSCTaik,MUSCTimp,DRUM,PERC");
        add (bHorns,  "horn,trumpet,bugle,carnyx,fanfare,brass,conch,signal",
                      "hoof",
                      Prof().sec (0.7f, 3).attack (0.02f, 0.6f).tonal (0.6f, 1).steady (0.35f, 1).hits (1, 2), "HORN,MUSCHorn,MUSCBras,MUSCTrmp,MUSCBugl,MUSCFnfr,BRAS,TRPT,DSGNHorn,DSGNBras");
        add (bCamp,   "camp,tent,hammer,anvil,forge,cook,pot,pan,chop,wood,saw,horse,whinny,neigh,cart,wagon,bucket,rope,barrel",
                      "",
                      Prof().sec (0.15f, 3).tonal (0, 0.8f).hits (1, 8), "TOOL,HAMM,ROPE,WOODChp,WOODImp,METLAnv,FOLYProp,ANMLHors,ANMLHrs,VEHCart,VEHWagn,CERMPot,DOORWood,CAMP");
        // the beds are one tile each, loops of two seconds or more
        const int b = kBankFirst[bBeds];
        t.push_back ({ b + bedFire, 1, { "Beds: fire", "fire,campfire,crackle,flame,burn,bonfire,embers", "",
                                         Prof().sec (2).tonal (0, 0.4f).bright (0.3f, 1), "FIRE" } });
        t.push_back ({ b + bedTalk, 1, { "Beds: talk", "talk,murmur,chatter,walla,conversation,crowd,voices,people", "shout,scream,roar",
                                         Prof().sec (2).steady (0.4f, 1).tonal (0, 0.6f), "CRWDWalla,CRWDMurm,CRWDTalk,CRWDChat,CRWDCamp,VOXWalla,VOXGrp,AMBCrwd" } });
        t.push_back ({ b + bedBeasts, 1, { "Beds: beasts", "animal,beast,dog,wolf,bird,cattle,howl,cow,sheep,insect,frog,night,creature", "",
                                           Prof().sec (2), "ANML,BIRD,INSC,CREA,AMBNght,AMBFrst,AMBJung,AMBSwmp" } });
        t.push_back ({ b + bedAir, 1, { "Beds: air", "wind,air,ambience,ambient,breeze,atmos,atmosphere,room tone,roomtone,outdoor,gust,drone", "",
                                        Prof().sec (2).steady (0.5f, 1).tonal (0, 0.5f).hits (1, 2), "WIND,WNDS,AMBWind,AMBForst,AMBOutd,AMBRoom,AMBTone,AMBMntn,AMBFld,AMBDsrt,AMBSnow,AMBPlns" } });
        return t;
    }
}
