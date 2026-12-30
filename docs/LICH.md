# Lich

Your voice, undead. In `plugins/batch2/Lich`, wide Hand window with four cards. Paid (40 USD, product `lich`). Mono, stereo, binaural,
5.1, 7.1. Version 4.0.0 is a new engine with 34 controls in place of 3.x's 66.

## Why 3.x sounded rough
The roughness was in the pitch shift itself, before any effect. It cuts the voice into its pulses and lays them down again, and two
things went wrong: the pulse marks took the strongest peak of either side of the wave, so they jumped between the two sides, and the
pitch they went by was about 20 ms late. On low voices the bare shift was almost as noisy as it was tonal. Then Growl, Rasp, Hex, Rot
and the rest were stacked on top of that, and every preset leaned on them.

## Signal path
input -> Clean (leveller, gentle expander, de-esser) -> a ring every voice reads -> Voice with Growl, Breath, Under, Beast, Idle -> the
creature's tone and Chest -> Pack, Echo, Room -> Distance -> matched to your own loudness -> Mix -> limiter.
Latency 74 ms (66 ms look-ahead and the 8 ms limiter).

## The parts
- **Voice**: marks on one side of the wave only, each matched by correlation to the one before; the pitch is read for the moment it
  belongs to. Going down, the pulses are wide enough to leave no gaps. Unvoiced sound is laid down at uneven steps, so there is no flutter.
  Size moves the throat on its own. Alive adds the small unevenness of a real throat.
- **Growl** (Growl, Snarl, Rattle, Wet): some pulses are weaker than others, only above the note itself, so the note stays steady. It
  grows when you push.
- **Under**: a second, larger throat one or two octaves down, on the same pulses. No synthesised sine.
- **Breath**: noise through 22 bands that follow your words; at 100 only the whisper is left.
- **Pack**: one to six more throats, each with its own size, timing and place, at the pitch you choose.
- **Creature**: broad tone only, nothing that rings. The Construct holds one note.
- **Beast**: up to four of your recordings, cut to your words. **Idle**: breathing between words.
- **Anything Else** (Input): for sounds that are not one voice; overlapping pieces lined up by correlation, no pitch reading.

## Gone from 3.x
Rasp, The Dead, Rot and Rot Over Time, Harmony, Spirit, Chorus, Tremble, Hex, Pre-Whisper, Possession, Second Voice, Tier, Size
(steps), Mouth, Clarity, Creature amount, Slam, Squash, Punch, Crunch, Glue, Weight, Polish, Gate, De-Ess, Auto Level, Pitch Tracking.
What did a useful job lives on inside another control: Rasp and Growl are one, Second Voice and Sub are Under, Doubles, Harmony and The
Dead are Pack, Spirit and Hiss are Breath, the clean-up is Clean. Hiding Rot and Hex was a choice: they were the harshest of them.

## Old sessions
A 3.x session or user preset has no `clean`. `lch::upgrade()` (`LichParams.h`) turns its 66 values into the nearest 34, Tier and Size
steps included; it keeps the idea of the sound, not the sound. The ids kept from 3.x mean the same thing (`throat` is Size, `ribcage`
Chest, `organic` Alive, `sub` Under, `doubles` Pack). Recordings of the Beast and the take load as before.

## Creatures
Since 4.1.0, picking one in the window's list sets its whole voice: Pitch, Size, Chest, Alive, Growl and its kind, Breath, Under and its depth,
Pack, How Many, Pack Pitch and Loose (`lch::creatureVoice`). Before, a pick changed only a broad tone, and at the same settings all twelve played at
the same pitch with the same throat (Lich and Eldritch 0.6 dB apart over the long-term spectrum of a synthetic voice). Picking again puts the
voice back. Room, Distance, Echo, the Beast, Mix and Output are left alone. Presets and sessions set their own values, and host automation of
Creature still changes only the tone.

## The window
The creatures, the figure and WHAT YOU HEAR on the plate: one bar for each part, a dot that switches it off and back on, drag a bar to set
it; Voice is a meter. The Beast and Takes keys open their pages in the same panel (`HearPanel`; the takes keep rendering while hidden). The
gear holds Clean, Variation, Spread, Ceiling, Echo Time and Repeats, Idle and the listening settings. Drag the figure for Pitch and Size.

## Test
`tests/t_lich4.cpp`: every preset, every rate and layout, how clean the shifted voice is, that no control clicks when it moves, the Beast and the
takes, old sessions, CPU. On synthetic voices; the engine was also measured on seven recordings while it was built. The heaviest preset
used about 7 % of a core at 48 kHz.
