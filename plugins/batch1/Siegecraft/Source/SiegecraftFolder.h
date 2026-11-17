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
        auto add = [&t] (int bank, const char* kw, const char* avoid, Prof p)
        {
            t.push_back ({ kBankFirst[bank], kBankCount[bank], { kBankNames[bank], kw, avoid, p } });
        };
        add (bSteel,  "sword,steel,clash,clang,blade,shield,parry,metal,armor,armour,weapon,axe,mace,dagger,swordfight",
                      "wind,voice,crowd",
                      Prof().sec (0.1f, 2.5f).attack (0, 0.03f).tonal (0, 0.7f).bright (0.25f, 1).hits (1, 6));
        add (bFlight, "arrow,whistle,whoosh,flyby,fly by,flyover,projectile,shell,incoming,bolt,swish,missile,volley",
                      "voice",
                      Prof().sec (0.3f, 3).attack (0.02f, 3).tonal (0, 0.6f).steady (0.2f, 0.8f).hits (1, 1.5f));
        add (bImpact, "impact,thud,hit,slam,smash,crash,thump,body,punch,blow,land",
                      "",
                      Prof().sec (0.15f, 3).attack (0, 0.03f).low (0.25f, 1).tonal (0, 0.6f).hits (1, 2));
        add (bHoof,   "hoof,hooves,horse,gallop,canter,trot,cavalry,riders",
                      "",
                      Prof().sec (0.2f, 3).attack (0, 0.04f).tonal (0, 0.5f).hits (1, 16));
        add (bSiege,  "cannon,catapult,trebuchet,siege,ballista,explosion,blast,boom,artillery,mortar,bombard",
                      "",
                      Prof().sec (0.6f, 3).attack (0, 0.06f).low (0.35f, 1).decay (0.4f, 3));
        add (bVoice,  "voice,shout,scream,yell,grunt,groan,cry,charge,soldier,male,warcry,battlecry",
                      "crowd,horn,choir,walla",
                      Prof().sec (0.25f, 3).tonal (0.3f, 1).steady (0.1f, 0.8f).hits (1, 4));
        add (bDrum,   "drum,tom,taiko,timpani,bodhran,tabor,snare",
                      "",
                      Prof().sec (0.15f, 3).attack (0, 0.03f).tonal (0.25f, 1).low (0.3f, 1));
        add (bHorn,   "horn,trumpet,bugle,carnyx,fanfare,brass,conch,signal",
                      "hoof",
                      Prof().sec (0.7f, 3).attack (0.02f, 0.6f).tonal (0.6f, 1).steady (0.35f, 1).hits (1, 2));
        add (bCrowd,  "crowd,roar,mob,army,battle,ambience,ambient,walla,cheer,horde,melee,chant",
                      "",
                      Prof().sec (1.5f).tonal (0, 0.5f).steady (0.35f, 1).hits (1, 3));
        return t;
    }
}
