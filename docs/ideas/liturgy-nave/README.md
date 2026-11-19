# Liturgy "The Nave" (idea, not built)

An alternative Liturgy window from the 2026-11-19 redesign exploration (not used; the wide Hand stays). `liturgy-nave.png` is the picture, `liturgy-nave.html` its mockup (open it from this folder so the fonts load). It is an HTML approximation, not a JUCE render.

The idea: the window follows the sound.
- **Threshold (top):** Awakening as one long track marked human / stirring / awake / machine (the words the gear already shows), with Generated, Tuned Voice and Mix under it, the great gear as the readout, Delta Solo and gear icons, IN and OUT meters.
- **Five arched bays in signal order:** I The Voice (Voice list, Tuned Voice, Robot, Shift, Formant, Depth, the 20 bands), II The Key (twelve notes on a ring with the scale's chord lit, Scale, Octave, Intone), III The Choir (Vocoder, Cant and Rite Choir as three lanes, each a level slider with its live activity glowing under it, and its own controls: Carrier; Cadence, Gate, REROLL; Detune, Unison), IV The Ruin (Metal, Crush, Might, Glitch, Rate, Chance, Sync, a tear strip), V The Vault (Chamber, Room, Output, Ceiling, an output meter with the ceiling line).
- **Needs:** a new editor layout and four custom widgets (pitch ring, zoned Awakening track, lane fader with activity, arched bay). The live meters use fields `Dsp::View` already has (`in`, `level`, `vocoder`, `cant`, `choir`, `glitch`, `glitchCount`); no DSP, parameter or preset change. Drops the six pictured cards and the four small gears. The tear strip's source is unchecked.
- **Cost:** breaks from the other Hand plugins' look; would fit after the shared UI rebuild. Representative first section if ever built: bay III (the choir lanes).
