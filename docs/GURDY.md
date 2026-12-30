> **Retired 2026-12-29** (last version 0.8.0). The code is in `retired/Gurdy/`; Cabal still plays its hurdy-gurdy, shawm and lute from there.

# Gurdy (0.5.0)

A medieval groovebox where every sound is synthesized, nothing sampled: eight instruments, a drone, a kit of twelve drums and foley
sounds, eight held punch-in effects and four patterns of up to 64 steps each, with a chain (0.5.0: the groovebox reworked, see "Patterns"). Group `instruments` (new; workflow `build-instruments.yml`, `workflow_dispatch`
only), Build Set 4 by hand (85). Kit instrument (`SkInstrument.h`): MIDI in, stereo out, VST3. Free or paid is not decided; no licence key.

## Where it came from
A browser prototype (the handoff, then called Vellum: `dsp.js`, `page.html`, `index.html`). `reference/dsp.js` is an unchanged copy of its engine and
the source of truth for the sound. The prototype's plan asks for VST3, AU, CLAP and standalone; this repo builds VST3 only, so the others are
not here.

## Files
- `Source/GurdyEngine.h`: the engine, ported line for line from `dsp.js` (no JUCE). The prototype works in blocks of 32 samples, and so does
  the port, with the same order of operations, the same float storage and a seeded mulberry32 in place of `Math.random`. All voice and buffer
  memory is made in `prepare()`; nothing allocates on the audio thread. Since 0.2.0 the engine fixes the prototype's faults (below);
  `Engine::proto = true` keeps the prototype's behaviour and is set only by `tests/reference_render.cpp`, so `reference.sh` still checks the port.
- `Source/GurdyDsp.h`: the kit's Dsp contract around the engine: parameters, MIDI, the host clock, events from the window, the scope, and
  the patterns saved with the session (`saveExtra` / `loadExtra`, text starting `gurdy3;` since 0.5.0; `gurdy2;` from 0.2.0 to 0.4.0 and
  `gurdy1;` from 0.1.0 still load, and 0.4.0 reads a gurdy3 pattern's first sixteen steps).
- `Source/GurdyParams.h`: 55 parameters, 37 presets (the first five, Estampie to Empty, set the pattern on show; 32 songs since 0.5.0), help text.
- `Source/GurdyGen.h` (0.5.0): the pattern generator: drum parts in ten styles, melodies in six, Vary, Thin, and whole songs (four
  patterns and a chain) from a recipe; the 32 factory songs' recipes. Deterministic for a seed, no allocation, so a preset builds its song
  on the audio thread.
- `Source/GurdyExport.h`: plain C++, no audio thread: the pattern or chain as a Standard MIDI File, and the offline stem render.
- `Source/GurdyProcessor.h`: user presets that carry the patterns, undo and redo of pattern edits, the MIDI and stem files.
- `Source/GurdyEditor.*`: the window (since 0.3.0 on the kit's `sk::ui::Editor`, see "The window"): the pattern plate, six cards, the
  grid, chain, held pads, tempo boxes, drag-out chips and the stem controls are Gurdy's own components in `gdy::ui`.
- `tests/`: `reference.sh` (the port against `dsp.js`), `gurdy_test.cpp` (the plugin's own checks), the reference script and renderers.

## How it plays
- **Instrument** (8): Lute, Hurdy-gurdy, Shawm, Bagpipe, Recorder, Herald horn, Chant, Bells. Each has four shape controls (32 parameters,
  only the chosen instrument's four show), so switching instruments keeps each one's settings.
- **Key, Mode, Octave**: twelve keys, six modes (Dorian, Phrygian, Lydian, Mixolydian, Aeolian, Ionian), three octaves. The ten melody pads
  and the pattern's melody row are scale degrees, so they follow the key and mode.
- **Drone** on the root and fifth, with its own level. It always tunes to 48 + the key's root (0.1.0 could play an octave higher after a restart).
- **Kit**: frame drum, frame slap, battle tom, tabor, tambourine, clapper, hooves, handbell, anvil, sword clash, huzzah, dragon, with Kit
  pitch, Kit decay and Kit level. A pad plays louder the higher up it is clicked (foot 0.25, top 1.0).
- **Punch-ins** (held): Repeat 1/8, 1/16, 1/32, Sink, Rise, Tape stop, Cathedral, Crush. Each crossfades in and out over 5 ms.
- **Effects**: Reverb and Size (the crypt), Echo and Repeats (the well), Consort (ensemble), Drive (the hearth, level matched), Volume.
- **Playing** (new in 0.2.0; since 0.3.0 Bend range and Mod wheel are behind the gear on the plate, Bells damping is on card I): Bend
  range (0 to 24 semitones, default 2), Mod wheel to (Off or one of the instrument's four shape controls, default Shape 1; the wheel pushes
  that control towards 100 %), Bells damping (0 to 100 %, default 0: a bell rings out after note-off as before; higher damps it on
  note-off). These three and Clock and Play are kept when a preset loads.
- **Patterns** (reworked in 0.5.0): four patterns, A to D, twelve drum rows and a melody row (a degree, a hold or a rest).
  - **Length**: 1 to 64 steps per pattern (default 16). Steps past the length are kept and come back when it grows. The Length menu
    also has Double it (copies the steps into the new half) and Halve it.
  - **Step**: each pattern has its own step, 1/8, 1/16 (default), 1/16 triplet or 1/32. A bar is 8, 16, 24 or 32 steps.
  - The grid shows sixteen steps at a time; the four numbers above the row names pick the page (faint past the length). While the pattern
    plays the page follows the playhead, unless the mouse is on the grid or a page was picked in the last 4 seconds.
  - Step numbers over the grid; beats are marked (every 2, 4, 6 or 8 steps by the step).
  - A drum cell: click on or off, drag along a row. A melody cell: click steps up through rest, hold, 1 to 10 (Shift+click steps down),
    drag up or down or turn the mouse wheel.
  - **Right-click any step** for its menu: off, hit or accented hit (a drum), rest, hold, the degree list with note names and Accent (the
    melody), and how the step plays: **Chance** (always, 75, 50 or 25 %), **Repeats** (once to 4 times, spread evenly through the step,
    a ratchet) and, for the melody, **Octave** (as written, up or down). An accented step plays 1.3 times as loud. On the grid an accent is a
    notch in the corner, a chance makes the cell paler, repeats are ticks along its foot and an octave a bar at its top or foot.
  - **Generate** (on the strip): a new riff (drums and melody), new drums in a style (March, Reel, Estampie, Tavern, Battle, Processional,
    Sparse, Gallop, Forge, Ritual), a new melody in a style (Steady, Running, Leaping, Call and answer, Ostinato, Slow chant), Vary it,
    Thin it into a break, or a new song (A a riff, B it varied, C a break, D the peak, and a chain), at the pattern's length and step. How
    busy (Calm, Lively, Wild) sets how many ghost notes, repeats, chances and fills it writes. Undo brings back what was there.
  - The A to D buttons pick the pattern. While the pattern plays, the change waits for the end of the pattern playing (the button blinks,
    the display says "X next bar"). "Copy to" copies the shown pattern, its length and step included, to another. Clear keeps the length and step.
  - **Chain**: a row of 16 slots under the grid (click to cycle empty, A to D; Shift+click back; right-click for a menu). With Chain on,
    each pattern, at its own length, plays once and the chain moves to the next filled slot. On the host clock a loop or jump places the
    chain as if every pattern had the length of the one playing (so with patterns of one length it follows the bar number as before); in
    free run it moves on one slot a pattern.
  - **Undo / Redo** (the arrows on the plate, Ctrl or Cmd+Z, Ctrl or Cmd+Shift+Z or Y): every cell edit, Clear, Copy to, chain edits, a recording pass and a preset
    that replaces patterns, up to 100 steps. Mouse wheel turns on one cell count as one step. The header's arrows undo control moves, as
    in every house plugin; the keys undo whichever kind of edit came last.
  - **Record**: while Record is on and the pattern runs, pads and MIDI write into the pattern, quantised to the nearest step of the pattern on show (a hit in
    the second half of a step goes to the next). Channel 10 goes to the drum rows; other channels write the melody row, each note moved to the
    nearest degree of the mode and folded by octaves into the ten degrees. Velocity 112 or more writes an accent.
  - Clock **Follow host** (default): the pattern plays while the host plays, at the host's tempo and on its bar. The step is worked out from
    the host's position for every sample of the block, so steps land on the first sample at or after their time whatever the block size.
    Play then reads "Pattern on" / "Pattern off" (it only arms the pattern) and the Tempo box is read-only and shows the host's tempo.
  - Clock **Free run**: Play / Stop starts it at Tempo, on its own. Swing moves the odd 16ths in both.
  - The patterns, the chain and the pattern playing are saved with the session.
- **Presets**: a factory preset sets the sound and the patterns. The first five (Estampie, Processional, Tavern, Ride out, Empty) set the
  pattern on show, 16 steps as before. The 32 songs (0.5.0: Tavern brawl, Dungeon crawl, Boss approaches, Village morning, Dragon's lair,
  Market square, Siege engine, Coronation, Funeral march, Night watch, Goblin chase, Elven grove, Harvest dance, Pirate reel, Monastery,
  War drums, Victory fanfare, Smithy, Crusade, Witch's hut, Caravan, Throne room, Jester, Lullaby, Highland, Shrine, Arena, Plague cart,
  Bandit camp, Hall of kings, Skirmish, Clockwork tower) set all four patterns and turn the chain on: 2 or 4 bars at 1/8, 1/16, 1/16 triplets
  or 1/32, with chances, repeats and octaves, each with its own instrument, key, mode and tempo. If you have edited a pattern since it was loaded or saved, the window asks
  first: load the preset's patterns, keep yours and load only the sound, or cancel. **User presets save the four patterns and the chain
  too** ("Save as new (with patterns)"); there is no separate .gurdy file. A user preset saved by 0.1.0 has no patterns and leaves yours alone.
- **Drag out** (card VI):
  - **MIDI**: drag the chip into the DAW to get the shown pattern (or, with Chain on, the whole chain) as a type-1 MIDI file at the
    current tempo with swing, each pattern at its own length and step, repeats written out, octaves applied and a step with a chance written
    as if it plays: a melody track (channel 1, at the instrument's key, mode and octave, holds lengthen notes, accents velocity
    127) and a kit track (channel 10, note 36 + pad, the same map Gurdy plays). Right-click shows the folder.
  - **Stems**: pick 1, 2, 4 or 8 bars and the host's tempo or the Tempo box, press Render stems. A background thread renders the pattern
    (or chain) offline with its own copy of the engine: five 24-bit WAVs, full mix, drums, melody, drone and FX returns (reverb, echo,
    consort and the punch-in path), at the host's sample rate. It renders the loop once to fill the reverb and echo tails, then keeps the
    second pass, so the files loop seamlessly. Progress shows on the button (press again to stop). Then drag the Stems chip into the DAW.
    Files go to the user's application data folder, `Audio Summoner/Renders/Gurdy` (on macOS under Application Support). Gurdy has no
    multi-output bus (the kit instrument is stereo out only), which is why stems are files.
- **MIDI**:
  - Channel 10: from note 36 the twelve pads, again every octave; 35 (GM kick) plays the frame drum, 34 (metronome bell) the handbell,
    32 and 33 (metronome clicks) the clapper; 24 to 31 hold the punch-ins; 12 to 15 pick pattern A to D (at the next bar while playing).
  - Every other channel plays the instrument at the note played, velocity 0.3 to 1. Pitch bend (Bend range), mod wheel (CC 1, Mod wheel to),
    sustain pedal (CC 64), Reset All Controllers (CC 121).
  - All Notes Off (CC 123) releases the notes (and the punch-ins on channel 10); All Sound Off (CC 120) silences everything with a 5 ms fade, tails
    included, and lets go of the punch-ins.
- Events from MIDI and the window take effect at the next 32-sample block (0.73 ms at 44.1 kHz). Latency 0.

## The window (0.3.0)
The house's wide Hand (`EditorSpec::frame = 3`, soft skin) with Gurdy's own accent, rose madder (`d0606e`) on dark oak, vellum for the
melody's cells. Design size 900 x 624; it opens at 1.35 (the grid is dense), shrinks to 0.85 and grows from the corner.
- **Plate: the pattern**, always in view. A strip on the left: the pattern's Undo and Redo, the gear (Bend range, Mod wheel moves, the MIDI
  map), the expand button; A to D, Chain, Copy to, Record, Clear, Generate, On (Play / Stop in free run), Length, Step, Follow host or
  Free run, Tempo and Swing (drag up or down; read-only while following the host) and a status line ("Step 5 of 32, B next bar", "Waits
  for the host to play").
  Then the grid: twelve drum rows, the melody row (taller, the degree in each cell, holds as a bar), step numbers with beats and the
  playhead, the page numbers in the corner (0.5.0), and the 16-slot chain under it. The expand button fills the window with a larger grid and strip; press it again to go back.
- **Cards, in the order the sound flows**:
  - I The voice: the instrument (its name and wave in the art), its four shape controls, Bells damping (dimmed unless Bells).
  - II The mode: the ten melody pads (note names), Key, Mode, Octave, Drone and Drone level.
  - III The kit: the twelve pads (louder higher up), Kit pitch, Kit decay, Kit level.
  - IV The hall: Consort, Reverb, Size, Echo, Repeats, Drive.
  - V The punch-ins: the eight held pads, numbered 1 to 8 (MIDI notes 24 to 31 on channel 10).
  - VI The out: a scope, Volume, Drag MIDI, bars and tempo source for stems, Render stems (progress and Stop on the button), Drag stems.
- Footer: the pattern (and chain), voice, key and mode; the tempo and whether it is the host's.
- The preset bar is the house one; picking a factory preset after editing a pattern still asks first.

## Changes from the prototype (0.2.0)
The prototype's own faults, found by the 2026-12-12 audit, are fixed in the plugin and kept only under `Engine::proto` for the reference test:
- A host re-prepare (buffer or rate change) no longer resets the pattern to Estampie; the factory pattern loads once, in the constructor.
- Tape stop starts from the newest sample and fades in, so it never plays stale audio from the ring.
- Punch-ins crossfade in and out over 5 ms; the Cathedral's return and feedback ramp; Sink and Rise start from a clear filter and hold
  their cutoff while fading out.
- Shawm and Bagpipe voices carry no DC (the pulse's mean is taken off, then a 10 Hz blocker per voice).
- Gains and mixes are smoothed per sample; the echo time glides when the tempo changes.
- Drive crossfades in and is level matched.
- The lute's string loop uses a first-order Thiran allpass and compensates its loop filter, so every note decays at its design time and
  high notes keep sounding, at every sample rate.
- The drone always tunes to 48 + root.
- Stolen voices, a retriggered Huzzah or Dragon and Panic fade out over 3 ms instead of stopping dead.
- The host clock is counted per sample from the transport, so output does not depend on the host's block size.
- Smaller: a factory preset's pattern is staged and applied on the audio thread (no unlocked write); huge numbers in a saved pattern
  are clamped; a newer pattern format is read as far as this version knows it; GM note 35 no longer plays the Dragon; All Sound Off silences.

## Checks (offline, synthetic input)
- `tests/reference.sh`: the same 46 s script (each instrument, the whole kit, the pattern with swing, a scale change, all punch-ins, 40 bells
  stealing voices, a panic) rendered by `dsp.js` (node) and by the C++ engine with `proto` on. Largest difference: -121.6 dBFS at 44.1 kHz,
  -139.6 dBFS at 48 kHz, bit-exact at 96 kHz; no NaN or infinity.
- `tests/gurdy_test.cpp`: every instrument from MIDI, kit and punch-ins on channel 10, the same seed gives the same sound, the host clock,
  host stop, free run, pattern off, presets, the saved patterns round trip (gurdy2 and gurdy1), Lock Randomness, Record, the voice cap
  (32); since 0.2.0 one check per audit bug (B1 to B11) and per new feature (Bells damping, bend, mod wheel, sustain, record from MIDI,
  patterns and chain, pattern change by MIDI note, accent, MIDI file, stems, cancel). CPU on one core with the Estampie pattern, drone, a
  held four-note chord and all effects: 4.5 % at 44.1 kHz, 4.8 % at 48, 9.0 % at 96, 17.5 % at 192.
- The audit harness (22.05 to 192 kHz, host blocks of 1 to 2048, fuzz, allocation counter) was rerun on 0.2.0: no NaN, no allocation on
  the audio path, output identical across block sizes, step onsets on the first sample at or after their time.
- 0.5.0 adds: the gurdy3 text round trip with a 40-step 1/16T pattern, its extras and a step past the length, and cut texts; gurdy2
  (0.4.0's text) still loads; the host clock counts 64-step patterns at 1/8, 1/16 and 1/32; a chain of a 1/16 and a 1/8 pattern
  plays each for its bar and a loop to the start plays A step 0; free run wraps a 48-step 1/16T pattern; a step repeated four times hits
  again a quarter of a step on; 25 % chance plays some of 64 hits; a melody step an octave up sounds 1200 cents up; the generator repeats
  for a seed; all 32 songs load four patterns of 16 steps or more and a chain and play 4 s finite and under 0 dBFS; the old presets
  still set one 16-step pattern; the MIDI file of a song's chain has a note-on for every hit and repeat. `reference.sh` unchanged
  (the prototype's path is untouched).
- Window (0.3.0; 0.5.0 redrawn with Generate, Length and Step): drawn on Linux with the screenshot harness at 1.35 (1215 x 842): no layout faults. Not yet built for a DAW.

## Known limits
- Lute notes above about note 90 are up to 5 or 6 cents sharp (the allpass's tuning error at high pitch).
- At transport start with 1-sample host blocks the first step can be up to 19 samples late (the engine renders 32 samples ahead).

## To do
- A build to play it in a DAW: hear the fixes, try drag and drop of MIDI and stems, the preset question, undo keys, host loops with the chain.
- Free or paid, and a licence product if paid.
- AU, CLAP and standalone, if wanted (the repo is VST3 only).
