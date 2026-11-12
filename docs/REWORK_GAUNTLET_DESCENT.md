> Descent was dropped on 2026-11-12; only the Gauntlet part of this file is live.

# Rework designs: Gauntlet 2.0 and Descent 2.0

Status: design only, nothing built. Both are rewritten **in place** (same
names, folders, art style) and ship as **2.0.0**.

**The brief.** Very gamified effects. The old games were too simple and the
sound was boring. So the rule for both designs: *the game must be the
instrument*, and every game event must change the sound in a big, audible,
musical way. The track you put through the plugin is the game's input.

**What stays.** Gauntlet: line-art look, the four rites' sonic identities,
kit chrome. Descent: all sprites, rooms, map, relics, market, unlocks,
saving, the chain DSP. **What goes.** Gauntlet's four unrelated minigames and
"nothing plays unless you click". Descent's auto-battle and its numbers-only
combat.

---

# Gauntlet 2.0: a rhythm run on your own track

## The idea
The plugin listens to the audio coming in, finds the hits, and sends them at
you down four lanes. You strike them as they arrive. **Each strike throws an
effect onto that exact hit.** A missed note passes through clean (no
punishment sound: music first). Streaks build a multiplier that thickens the
whole sound. Your track *is* the level, so every song is a different
Gauntlet.

## Lanes (the four old rites become four lanes)
Incoming audio is split into bands and onsets are detected per band. Each
lane gets the hits of its band, so drums become notes without any MIDI.

| Lane | Hits come from | Your strike does | Held notes |
|---|---|---|---|
| **Wisp** (echo) | highs / hats / top | throws a burst of echoes on that hit: ping-pong, dotted, with a reversed ghost and a rune an octave up. Velocity sets feedback and length | hold = the echoes keep ringing and rise in pitch |
| **Well** (filter) | sustained energy: pads, vocals, swells | a resonant sweep that follows the shape of the note | the held note is a curved path; steer it with the mouse. The path is the cutoff and the vowel (formant morph) |
| **Brazier** (saturation) | kick / low end | heat. Each strike stokes the fire, and heat picks the tier: tube, fuzz, wavefold, then bitcrush; overheat chokes and spits | hold = stoke continuously |
| **Bones** (stutter) | snare / mid body | three strikes in a row cast a rune: reverse, ratchet, tape stop, pitch dive. Which rune depends on the pattern you played | hold = freeze the slice |

Controls: keys `D F J K` (one per lane) or click the lane. Sensitivity and
band split per lane in the drawer.

## How you can play in time (the latency question)
A plugin cannot see the future, so the plugin **delays the audio by a lookahead
and reports it to the host as latency** (the host compensates, so the track
stays in time). The onset detector sees hits that far ahead; they fall down
the lane and arrive exactly as you hear them. Lookahead: 1/2 beat, 1 beat,
2 beats, 1 bar. For zero latency (Live monitoring), **Prediction** mode
learns the bar-by-bar pattern and shows what is coming from earlier bars
(good for loop-based music, weaker on free material).

## It plays by itself when you do not
- **Familiar** (default on): an autoplayer strikes the lanes at a set skill
  (0 to 100%, with human-ish timing error). The plugin always sounds like an
  effect, never a toy waiting for clicks. Deterministic from the seed
  (Lock Randomness).
- **Takes**: everything you play is recorded as events on the song position
  (ppq) into one of four takes saved in the project. When you are not
  playing, the take plays back, so **renders and bounces match what you
  played**. Overdub per lane; clear a lane or a take.
- Offline render: no player, so the take plays; where a take is empty the
  Familiar fills in.

## The game around it
- **Timing**: Perfect / Good / Late, shown on the strike line. Perfect hits
  throw the strongest version.
- **Streak and Fury**: streak tiers 1x to 8x. Every tier adds a layer to the
  sound, not just volume: tier 2 widens, tier 3 adds a reverb bloom on
  strikes, tier 4 parallel drive, tier 6 octave halo, tier 8 **Ascension**:
  all lanes layer together for 8 beats. Break the streak and the sound
  **falls** (a short tape-stop style drop) before it resets.
- **Rounds**: the song is cut into rounds of 8 bars (follows the transport,
  or the free-running clock when stopped). Each round has a trial ("hit 12
  of 16 on Brazier", "no Late on Well", "reach 4x"). Clear it, then pick one
  of three **perks** that change how a lane sounds: *Ghost Echo* (a Perfect
  leaves an echo that repeats next bar), *Pitch Tide* (combo transposes the
  wisps up a scale), *Kiln* (Brazier tiers one step higher), *Double Cast*
  (Bones runes play twice), and so on. Perks last the song and are saved as
  parameters, so they are audible in renders.
- **Score and stars** per round and per song, best kept per project.
- **The ???** returns as a boss: if you clear three rounds with 90%+, the
  fifth lane (the Hungering Rune) wakes and takes the whole band for one
  round. Old presets that used it keep working as a perk.

## Making the sound less boring
Each lane gets **three voicings by streak tier** instead of one effect with a
knob, and strikes are one-shot *gestures* (a swell, a throw, a drop) rather
than a parameter nudge. Details per lane are in the table; global bits:
Fury Width, Fury Bloom (reverb), a Fall drop, and a **Tone** that darkens
with misses and opens with Perfects.

## Parameters and state
- Remove `slot1..4` and per-game parameters that no longer apply. Keep ids for
  what survives (echo time/feedback/tone, filter type/range/resonance, Mix,
  Width, Output, Ceiling) so old automation lands in the right place.
- New: lookahead, prediction on/off, familiar skill, per-lane sensitivity and
  band edge, perk choices, fury layers on/off.
- State tree: four takes (event lists), best scores, perks, round position.
- Old projects open with Familiar on at 60% and all lanes active. Presets:
  rebuilt as "lane mixes" (Echo Hall, Meat Grinder, Glitch Run...) plus the
  three old Hungering Rune presets mapped to the Rune perk.

## Code plan
New plain-C++ pieces, no JUCE, each testable offline:
- `GauntletChart.h`: band split, onset detector, lookahead delay line, note
  and hold extraction, prediction.
- `GauntletLanes.h`: the four lane voices and their tiers (reuse the existing
  Svf, echo grains, saturators, stutter slicer).
- `GauntletRun.h`: timing windows, streak, rounds, trials, perks, score,
  Familiar, takes.
- `GauntletDsp.h` slimmed to glue. `GauntletEditor` redrawn as the lane view
  (line-art highway, four lanes, strike line, streak flame). The old
  `GauntletGames.h` is deleted.

## Offline tests (no JUCE)
- Synthetic drum loop plus a pad: onsets land in the right lanes, within a
  few ms of truth, with no double triggers.
- Takes: play a scripted performance, re-render, byte-identical output.
- Every lane x tier x velocity: no NaN, no clipping past the ceiling, CPU
  under budget; seeds repeat.
- Latency reported equals actual delay (null test against a pure delay).

## Phases
1. Chart and lanes with Familiar only (hear it work, no UI).
2. Lane UI, input, timing, streak and Fury.
3. Takes and record/playback.
4. Rounds, trials, perks, score; the Rune boss.
5. Presets, help text, docs, `VERSIONS.md` 2.0.0.

---

# Descent 2.0: the enemies are mix problems

## The idea
Each enemy **curses your sound**. The Goblin King makes it boomy, the Archer
makes it harsh, the Cleric makes it flat. You are really hearing it, because
the curse is a real effect on your track during the fight. Your chain of
rites is the cure. An analyser compares what comes out with the clean input;
**damage is how well you undo the curse.** To win you actually fix the
sound, so a winning build sounds good, and the chain you finish with is a
real, useful one.

## The curses (eight afflictions, each a real effect and a measurement)
| Curse | Sounds like | Measured as | Cures come from (examples) |
|---|---|---|---|
| **Boom** | swollen sub and low end | low band share vs input | Bloodletting, Strangle, Iron Maiden |
| **Mud** | 200 to 500 Hz fog | low-mid share | Bloodletting, Ritual Sweep, Tongues |
| **Harsh** | piercing 3 to 6 kHz, pulsing | presence share | Burial Shroud, Strangle, Possession |
| **Dull** | lid on the top | air share | Fever, Ember Pact, Rotting Fuzz, Infernal Bells |
| **Flat** | squashed, lifeless | crest factor | Bone Snap, Heartbeat |
| **Spiky** | clicky overshoots | crest too high | Strangle, Ember Pact |
| **Narrow** | collapsed to mono | stereo width | Twin Souls, The Void, Whispers |
| **Gated** | chopped into holes | envelope holes at 1/16 | Grave Echo, Black Cathedral, Fallen Choir |

Cures are **not hard-coded**: any rite that moves the measurement the right
way helps (a Drive on a Dull enemy works, on a Harsh one it hurts). Only the
afflicted axes are scored, so you are free to colour everything else.
Over-correcting past the clean value counts as deviation, so you cannot win
by slamming a rite to the maximum.

## A fight, bar by bar
- **Intent**: the enemy shows what it will do **one bar ahead** ("Archer:
  HARSH x2 next bar", with the curse icon), like Slay the Spire.
- **Curse lands** on bar 1 of the next phrase and rides the beat (arrows are
  pulses on the beat, the Rat Swarm is crackly gating, the Barbarian rages
  up in steps).
- **Your chain** answers passively. The better the cure, the faster the
  enemy's HP falls, measured each beat.
- **Invoke** (new): you also act. Every slot has a hotkey (1 to 6) or click.
  Invoke spends 1 of 3 **Resolve** pips (they refill on the beat) and boosts
  that rite for one bar with a signature gesture (an echo throw, a reverse
  swell, a filter sweep). **On the beat is a Perfect**: double effect.
  Invoking the right family inside the intent window **parries** the next
  curse hit.
- **Your blood** drains by how much of the curse leaks through.
- Existing systems stay: Sacrifice (charge, double damage), heroes' blessings
  (they leave a real bad effect in your chain until you purge it), family
  bonus (2 or 3 rites of one family empower it), relics, armour (reduces
  damage taken), difficulties.

## Boss phases
Bosses switch curses between phases and stack them, so they ask for a
different chain mid-fight: Goblin King (Boom, then Mud, then Crush surge),
Inquisitor (Dull, Narrow, then Harsh on a purge), Chosen One (all eight, one
per phase, ending as a combined mix problem). The finale is *mixing your
track clean under pressure*.

## Enemy to curse table (the 24 existing enemies)
| Enemy | Curse | Enemy | Curse |
|---|---|---|---|
| Goblin Cutpurse | Dull | Drowned Ghoul | Mud |
| Skeleton Archer | Harsh pulses | Skeleton Mage | Narrow |
| Goblin Shaman | Mud (heals: curse comes back) | Village Priest | Gated + blessing |
| Bone Rat Swarm | Gated | Squire | Flat |
| Rattling Skeleton | Spiky | Bog Troll | Boom (regrows) |
| Grave Knight | Flat + Boom | Paladin | Dull + blessings |
| Goblin Warchief | Spiky, enraging | Lich's Herald | Narrow + Gated |
| **Goblin King** | Boom, Mud, surge | **Inquisitor** | Dull, Narrow, Harsh |
| Knight | Flat | Ranger | Harsh (never misses) |
| Cleric | Flat, heals | Bard | Gated + blessings |
| Barbarian | Spiky, enraging | Champion | Boom + Dull |
| Archmage | Narrow, unravels one rite | **Chosen One** | all eight |

## Run shape
- **Act I is the run**: 8 floors, about 10 minutes. Acts II and III are
  deeper descents unlocked by clearing Act I (the existing acts, content
  unchanged). Dying ends the run and the chain stays on your track.
- Each floor fight lasts **8 bars**; the transport clock is used if playing,
  otherwise the last tempo. Optional **Floor Clock** mode: playing the song
  descends, so the run follows your arrangement.
- Map, market, events, altars, relics, unlocks, Daily Descent, Sandbox and
  Bind the Build all stay.

## The Ear (UI)
A pixel spectrum and meters in the Pit: ghost trace of the clean input, live
trace of your output, the afflicted band glowing, and a "curse leaking" gauge.
It is the "why am I taking damage" answer and teaches mixing by playing.

## Sound: making rites bigger
- Rites gain **audible levels**: level II widens the effect, level III adds
  a second voice (Grave Echo III adds a pitched ghost repeat, Ember Pact III
  adds a tape-saturated parallel, Possession III a detuned choir).
- Curses are theatrical (Archer volleys panned L to R, the Rat Swarm is a
  granular scrabble, the King's surge is a sub drop) and they exit with a
  cleanse flourish when the enemy dies.

## Safety for real use
- **Offline render / bounce** (`isNonRealtime`): curses are not applied and
  fights pause, so a bounce is the chain you built.
- **Quiet Fights** (OUTPUT page): the curse is applied only to the analysis
  copy, so the track you hear is not ruined while the game plays out on a
  hidden copy. Default: curses are heard.
- **Curse Level** knob caps the curse depth for gentle listening.
- Everything that shapes the sound stays a parameter; the curse state is not
  saved in renders.

## Balance by data, not by listening
Rendering a full run through the analyser is too slow for thousands of bot
runs, so we build a **remedy table** offline once: for each rite x level x
curse, the measured cure fraction on synthetic test signals (pink noise and
drum loops). The bot and the balance sim use the table; the plugin uses real
live measurement. Test goal: at least three rites from different families
cure each curse; no single rite cures more than half of the curses; win rate
and floor-by-floor HP curves as before (about 1 in 10 on Cultist, a person
who reads intent does better). A UI hint ("Oracle", an unlock) can show the
table's best cure for the intent.

## Code plan
- `DescentEar.h` (new, plain C++): band shares, crest, width, hole counter,
  smoothed per beat; tested on synthetic audio.
- `DescentCurse.h` (new): the eight curse effects, depth control, intent
  schedule, boss phases.
- `DescentGame.h`: new fight core (intent, resolve, invoke, parry, damage
  from the ear); map, rewards, relics and saving mostly unchanged.
- `DescentDsp.h`: curse stage before the chain (heard or analysis-only),
  invoke boosts and gestures, level III voices.
- `DescentEditor`: intent display, resolve pips, Ear, invoke hotkeys. Sprite
  and room code unchanged.

## Offline tests
- Each curse in isolation: measurable on the axis, no NaN, bounded levels.
- Remedy table: every rite x level x curse; check the goals above.
- Analyser: known signals give known readings; deterministic for a seed.
- Full-run bot with the table: win rate and fight length per difficulty.
- Bounce path: curses off, chain output equals the Sandbox chain.

## Phases
1. Ear plus the eight curses, tested offline.
2. Fight core on the Ear (bot-playable), remedy table, balance.
3. Invoke, parry, intent, Resolve.
4. Boss phases and the 24-enemy table.
5. UI (Ear, intent, pips), level III voices, shorter run and ascension.
6. Docs and `VERSIONS.md` 2.0.0.

---

# Shared notes
- No kit change is required. If the Ear or the lane highway is wanted by
  other plugins later, lift them into the kit as opt-in headers.
- Both plugins stay free (no licence product).
- Nothing here has been auditioned; the numbers (lookahead options, tiers,
  curse depths, perk list) are starting points to tune from your listening
  notes.
- Order: build whichever you pick first. Suggested: Descent's Ear and
  curses first (pure DSP, easiest to test and most likely to feel different),
  then Gauntlet's chart and lanes.
