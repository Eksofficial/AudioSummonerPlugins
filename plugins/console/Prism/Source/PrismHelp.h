#pragma once

// The hover texts.

#include "PrismParams.h"

namespace prm
{
    inline const char* help (int i)
    {
        if (i >= pGround0 && i < pTime0) return "One point of the ground. Draw the whole ground on the glass with Drop a Stone.";
        if (i >= pTime0 && i < pLevel0) return "When this echo comes, as a share of Length. Drag across the glass in TIME to draw all 16, or drag a stone on the time line.";
        if (i >= pLevel0 && i < pSemi0) return "How loud this echo is: 40 dB from top to bottom, off at the very bottom.";
        if (i >= pSemi0 && i < pCut0) return "This echo's pitch, -24 to +24 semitones. The scale key pulls it to a scale or a chord.";
        if (i >= pCut0 && i < pRes0) return "This echo's filter frequency. A low-pass at the top is open: no filter.";
        if (i >= pRes0 && i < pType0) return "This echo's filter resonance.";
        if (i >= pType0 && i < pAz0) return "This echo's filter: low-pass, band-pass or high-pass.";
        if (i >= pAz0 && i < pDist0) return "Which way this echo comes from: 0 in front, 90 right, -90 left, 180 behind.";
        if (i >= pDist0) return "How far away this echo is: quieter and duller with distance.";
        switch (i)
        {
            case pFeedback: return "Sends echoes back into the delay, so they come round again, pitched and filtered once more each time. 0 = each echo once. In a long pattern that fades out, Repeat is heard more.";
            case pFeed:     return "What Feedback sends back. Last Echo: only the latest echo, so a pitch on it climbs step by step. All Echoes: the whole pattern, a thicker wash. In a pattern that fades out the last echo is quiet: choose All Echoes, or use Repeat All.";
            case pFbTone:   return "The high cut inside the feedback loop: lower makes each pass darker.";
            case pReverse:  return "Turns the echoes backwards, one after another from the first.";
            case pGrain:    return "How long a piece each reversed echo plays backwards.";
            case pWobble:   return "Tape wow: every echo's time drifts a little, on its own.";
            case pWobRate:  return "How fast the wobble moves.";
            case pHold:     return "Stops new sound going in and repeats the last pattern length of the delay until you switch it off. The loop keeps the length it started with.";
            case pPurge:    return "Clears the echoes that are still sounding and empties the delay. Your settings stay.";
            case pDuckAtk:  return "How fast Duck turns the echoes down.";
            case pDuckRel:  return "How fast the echoes come back after the sound stops.";
            case pGDist:    return "The game Distance, the same on every console: quieter, duller and more room as the source moves away.";
            case pSource:   return "What makes the echoes. Draw: the 16 echoes you draw. Drop a Stone: a stone thrown over the ground you draw; every landing is an echo, its time, level, brightness and place from the real impact. The Pitch and Filter lanes work in both.";
            case pCount:    return "How many echoes, 1 to 16.";
            case pLength:   return "The time of the last echo: stretches or squeezes the drawn pattern. With Drop a Stone it counts only with Tempo Sync, which makes the last landing fall on it.";
            case pSync:     return "The length follows the host's tempo (Synced Length). With Drop a Stone the whole fall is fitted to it.";
            case pDiv:      return "The pattern's length in notes, with Tempo Sync on.";
            case pGrid:     return "Pulls every echo to the nearest of this many equal steps of the length. With Drop a Stone the window then marks where the stone really landed.";
            case pTighten:  return "Squeezes the pattern, whatever its shape, until the echoes stand so close that they fuse into a tone at Tone.";
            case pTone:     return "The pitch the echoes fuse into when Tighten is at 100 %.";
            case pRepeat:   return "Plays the whole pattern again and again, each time quieter by this much. With Tighten up it makes the tone ring longer.";
            case pPitch:    return "Moves all 16 echoes up or down. 0 with nothing drawn costs no CPU.";
            case pPitchAmt: return "How far the drawn pitches reach: 0 flattens them, 200 % doubles them, below 0 turns them upside down.";
            case pSet:      return "Pulls the drawn pitches to a scale or chord (0 = the sound's own pitch).";
            case pFilter:   return "Moves all 16 filter frequencies up or down in octaves.";
            case pStartX:   return "Where the stone is let go, from left to right. Drag the stone on the glass.";
            case pStartY:   return "How high the stone is let go.";
            case pLaunch:   return "How hard the stone is thrown. 0 = dropped. Drag the arrow's tip on the glass.";
            case pAngle:    return "Which way it is thrown: 0 right, 90 up, 180 left, -90 down.";
            case pGravity:  return "How hard the ground pulls: low is slow and floating (the moon is 0.17 g), high is quick and hard.";
            case pBounce:   return "How much of its speed the stone keeps when it lands. About 85 % is lifelike: the Surface then decides (metal bounces on, mud stops it), and hard hits give back less. High: many landings that speed up into a buzz.";
            case pSize:     return "How big the stone is, 2 to 20 cm. Big: it skips small dips and strikes the edges of steps, the surface rings lower and the landings are duller. Small: high and bright.";
            case pHard:     return "How hard the stone is. Soft stones land dull; with Drop a Stone a slow landing is duller than a fast one.";
            case pWalls:    return "Walls at both ends of the ground, which the stone strikes and bounces off. Off: it leaves over the edge and the echoes end.";
            case pShape:    return "How uneven the stone is. 0: round, it bounces evenly and is the safest to automate. Higher: corners kick it up or drop it flat, it spins and clatters, and a small change of any control can change every later bounce.";
            case pOldStone: return "The stone of 4.0 and 4.1: a point that bounces the same on every surface. Sessions saved with them keep it.";
            case pSkip:     return "The sound itself is the first landing, and the echoes are the landings after it. Off: the sound is the throw, and the first echo comes when the stone has fallen.";
            case pSurface:  return "What the echoes land on: it rings with your sound, drawn or dropped. With Drop a Stone it also decides how the stone bounces, grips and slides.";
            case pSurfAmt:  return "How much of the surface's own ring you hear in each echo.";
            case pShatter:  return "Echoes break where they land into smaller, higher, shorter pieces thrown around them. Past 35 % the pieces bounce on; at the top one hit becomes a field of debris.";
            case pPieces:   return "How many pieces each echo breaks into.";
            case pScatter:  return "How long the pieces keep falling after the landing.";
            case pShards:   return "How much higher the pieces sound than the echo they came from.";
            case pSpread:   return "How wide the echoes are placed: 0 all in front, 100 % as drawn, 200 % twice the angle.";
            case pRotate:   return "Turns every echo's place around you.";
            case pDistance: return "Radius: how far the drawn distances reach. 0 brings every echo close.";
            case pTrigger:  return "Every Sound: everything on the track is echoed. On Hits: only a piece of each hit (Hit Length) is let into the echoes, so a bed or a tail is not.";
            case pSens:     return "How small a hit still counts, for On Hits, the falling stones, Humanise and pitched attacks.";
            case pHitLen:   return "On Hits: how much of each hit is echoed.";
            case pHuman:    return "Every hit gets its own small changes in time, level, pitch and place; with Drop a Stone each hit is a slightly different throw, and the window shows the one you heard last.";
            case pFreeze:   return "Holds one Humanise variation: every hit gets the same one. RE-ROLL finds another.";
            case pDuck:     return "Turns the echoes down while the sound itself is playing.";
            case pMix:      return "Dry to echoes only. At 50 % both are at full level.";
            case pEcho:     return "The level of the echoes alone.";
            case pOutput:   return "The level of everything, before the ceiling.";
            case pCeiling:  return "The look-ahead limiter's ceiling. Presets leave it alone.";
            default:        return "";
        }
    }
}
