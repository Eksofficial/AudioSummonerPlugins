#pragma once

namespace prm
{
    inline const char* help (int i)
    {
        if (i >= pTime0 && i < pLevel0)   return "This echo earlier or later than its place in the pattern, up to half a step either way.";
        if (i >= pLevel0 && i < pPitch0)  return "How loud this echo is.";
        if (i >= pPitch0 && i < pFilter0) return "This echo's pitch in semitones. In Cascade and Adrift each echo feeds the next, so the steps add up.";
        if (i >= pFilter0 && i < pPlace0) return "This echo's filter: below 0 darker (low-pass), above 0 thinner (high-pass).";
        if (i >= pPlace0)                 return "Where this echo sits: 0 is in front, 90 to the right, 180 behind. Width scales it.";
        switch (i)
        {
            case pMode:     return "How the delay behaves. Fade: a change of time crossfades (no pitch bend). Doppler: it glides, so the pitch bends like tape. Shimmer: every repeat comes back Interval higher. De-Shimmer: Interval lower.";
            case pRouting:  return "How the echoes are joined. Parallel: all of them read one tape, and the whole pattern repeats. Ping Pong: each repeat of the pattern swaps sides. Cascade: each echo feeds the next, so pitch and reverse add up along the way. Adrift: Cascade that also crosses sides and slowly wanders.";
            case pSync:     return "The time follows the song's tempo.";
            case pTime:     return "The length of the pattern: the last echo lands here, and the pattern repeats from here. While Tempo Sync is on, the Note sets it.";
            case pDiv:      return "Used with Tempo Sync: the length of the pattern (T is a triplet, a dot makes it half as long again). A note longer than 4.3 seconds is halved.";
            case pEchoes:   return "How many echoes make the pattern, 1 to 8. With one it is a plain delay.";
            case pPattern:  return "How the echoes are spaced: 0 is a tight strum, 50 an even rhythm, 100 an uneven one.";
            case pFeedback: return "How much comes round again. At 100 it never dies away (it is soft-limited, so it will not run away).";
            case pReverse:  return "Turns the echoes backwards one after another: 100 reverses all of them.";
            case pInterval: return "The step of Shimmer (up) and De-Shimmer (down), in semitones. 12 is an octave, 7 a fifth.";
            case pColour:   return "One effect inside the loop, so it bites deeper on every repeat: Dark, Thin, Crush, Warm, Fold, Distort, or the ring of Stone, Metal, Wood or Ice.";
            case pDepth:    return "How much of the Colour.";
            case pGrain:    return "The length of the reversed grains. Short is glassy, long is a clear reversed phrase.";
            case pWidth:    return "How far apart the echoes sit. 0 puts them all in the middle.";
            case pWobble:   return "A slow waver in the delay time, like a worn tape.";
            case pWobRate:  return "How fast the Wobble moves.";
            case pGlide:    return "In Doppler mode, how long a change of time takes to glide.";
            case pHumanize: return "Lets each echo's time wander a little, so the pattern is not machine-exact.";
            case pDuck:     return "The echoes stay low while the sound plays and swell up in the gaps.";
            case pDuckAtk:  return "How fast the echoes duck.";
            case pDuckRel:  return "How fast the echoes come back.";
            case pDuckKey:  return "What the duck listens to in the incoming sound: all of it, only the lows, the middle or the highs.";
            case pDuckSens: return "How easily the duck is set off.";
            case pFreeze:   return "Beat repeat: nothing new goes in, and the last pattern's length of echoes goes round. Change Time while it holds to repeat a shorter or longer piece.";
            case pFrzBars:  return "Lets go of Freeze after this many bars (0 holds until you turn it off).";
            case pPurge:    return "Empties the delay at once.";
            case pTail:     return "What the echoes do when the song stops: ring out, cut, or fade.";
            case pFade:     return "How long Fade takes.";
            case pMix:      return "The dry sound is full up to 50 %, the echoes are full from 50 %.";
            case pOutput:   return "Output level.";
            case pCeiling:  return "Maximum output level (look-ahead limiter).";
            case pPath:     return "The echoes' path round the room: Fixed, Circle (turns on by Step every pattern), Bounce (swings) or Random (a new place every pattern).";
            case pStep:     return "How far the Echo Path moves them, in degrees.";
            case pDistance: return "How far from the middle of the room the echoes sit. 0 spreads them over every speaker.";
            case pRearLvl:  return "The level of the rear speakers (5.1 and 7.1).";
            case pGDist:    return "How far the sound is from the listener, the same on every console: 0 is untouched, 100 is 32 m.";
            default:        return "";
        }
    }
}
