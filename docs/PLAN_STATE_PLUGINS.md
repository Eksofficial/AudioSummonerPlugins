# Plan: plugins whose sound remembers (2026-11-21)

**Decisions (2026-11-21):** Fracture (1) and the Reaver Momentum (9) are built (Fracture 1.0.0, Reaver 1.7.0). Signalworn (7) and Malfunction (12) become one plugin (a degrading signal or machine on a timeline; generated static is allowed), not started. Emotion (5) goes into Masquerade, not started. Loot Rarity (6) not started. Aftermath (3) is dropped. From Elsewhere (10) only the impossible doors are built, in Atlas 1.5.0, clearly marked on the plan. The text below is the plan as first written.

Status: plan only, no code. Everything here processes sound you give it (a hit, a machine loop, a voice, a pickup). Nothing is generated from nothing; where a plugin needs a little noise or a click it says so. Numbers are first guesses; nothing is auditioned.

## The shared idea, and its one limit
A DAW instance cannot know what a game did. "Memory" therefore comes in three forms, the same in every plugin below:
1. **State that advances inside the plugin** (hits counted, a timeline walked), reset when the transport starts so a render is repeatable.
2. **A control you or Puppeteer drive** (Damage, Health, Integrity, Emotion). In the game these become one middleware parameter (RTPC).
3. **A stage ladder export** (SAVE STAGES): the same sound rendered at 5 to 8 steps of the control, named and length-matched, to wire to that parameter. This is what actually ships.

New kit helper (opt-in, `SkStages.h`): a curve editor over a length (drawn with the mouse, walked by the host position or a Play button) and the stage-ladder renderer (same seed for every stage, so the stages feel like one object). Existing plugins do not change.

All three new plugins: group `cantrips3` (Rites), kit editor, licence products later (free first), Summoner Link on (the state is a Link signal and the main control is a Link target). To add each: its folder, CMake line, workflow input, `gen-build-sets.py`, VERSIONS row, doc section, VST3 categories, `descriptions.cmake`.

---
## 1. Fracture: an impact that remembers every hit
**Input:** your impact sample on the track (or Input Hits: the same detector as Reaver and Temper).
**State:** a damage grid (5 x 5 cells, 0 = whole, 1 = broken) plus a global damage. A hit lands on a cell (Position, or random with Scatter), adds Wear x the hit's level to that cell and Radius cells round it. Repair heals.
**What damage does to the sample** (all done to the input's own audio):
- **Holes:** seeded notches in the spectrum (the object's lost modes) that deepen and widen with damage; the cell chosen picks which ones.
- **Detune:** partials drift by a few cents to a quarter tone (the STFT of Aether's engine, Live quality, with a seeded per-peak offset), so ringing metal goes sour.
- **Brittle / dusty:** highs tilt up then fall away; ring time shortens; dull thud replaces the ring.
- **Rattle:** a loose part: short seeded micro-delays (0.3 to 4 ms) with feedback and a level-dependent clip, growing with damage.
- **Debris:** grains of the hit's own tail scattered after it (Density, Size follow damage).
- **Collapse:** at 1 the tail is replaced by scattered grains of the sample over 0.5 to 2 s (Shatter), once; then the object is Broken until Repair.
**Controls:** Material (Wood, Ceramic, Metal, Stone, Ice, Bone, Plastic: sets how each of the above grows), Wear, Brittleness, Rattle, Holes, Debris, Detune, Position, Radius, Scatter, REPAIR, Seed, Dry, Output, Ceiling. Card: a cracked tile that grows lines per cell.
**Export:** SAVE STAGES (Whole, Scuffed, Cracked, Failing, Shatter; or 8 steps) from one hit, same seed.
**Offline tests (synthetic struck bar and noise-burst hit):** tail length, spectral centroid, notch depth, partial drift in cents against damage; same seed same output; hit counter and Repair; shatter fires once; NaN; CPU. Cannot say it sounds like a real crate: audition on real wood, metal, stone hits.

## 7. Signalworn: a radio with a history
**Input:** a voice, a line, or any sound sent through a comms device.
**Chain:** Device (Handheld, Helmet, Field phone, Intercom, Scanner, Ship comms: band limit, speaker and mic resonance, light saturation) -> Integrity (the main control, 1 clean to 0 dead) -> out.
**What falling Integrity does:**
- **Band and level:** the passband narrows, AGC pumps, the low end goes first when Battery is low.
- **Static:** shaped noise (or YOUR STATIC: drop a recording of real hiss or interference, saved with the session) that rises; crackle bursts at Interference rate.
- **Dropouts:** packets lost: the sound is muted, held (the last 20 to 80 ms repeated) or garbled (short-time freeze) at a rate that grows.
- **Codec:** sample-rate hold, bit loss, vocoder-like garble.
- **Battery:** the speed sags (a slow pitch droop through Aether's engine), then the power-down: pitch falls, filter closes, one click.
- **Squelch:** open and close clicks and tail from the input's own level (optional, default on for Handheld).
**Timeline:** the Integrity curve over a length, drawn on the card ("clean, then intermittent, then a dead line at the boss"), walked by the host position or a Play button; or leave it free and automate Integrity.
**Controls:** Device, Integrity, Battery, Interference, Dropouts, Garble, Static, Squelch, Distance (range loss), Seed, YOUR STATIC, Dry, Output, Ceiling.
**Export:** SAVE LADDER: the same line at six Integrity steps, clean to dead.
**Tests:** band edges per device, dropout rate against Integrity, noise floor, power-down curve, same seed same output, NaN, CPU. Real voices to audition.

## 12. Malfunction: a machine's whole life
**Input:** a machine loop (engine, generator, elevator, turret, reactor) or a hit.
**Control:** Health (1 healthy to 0 dead) on a five-stage scale (Healthy, Stressed, Degraded, Failing, Catastrophic) and a **Scar** latch: the worst Health reached sets a floor that Repair can only lift by Scar's amount (a repaired engine recovers, a reactor that melted stays marked).
**What falling Health does:**
- **Wear:** wow and flutter (a modulated delay), a speed sag, highs lost, harmonics added (waveshaper).
- **Misfires:** the loop stutters: a gate with a seeded rhythm, the gap filled by a held grain of the loop; rate and depth grow.
- **Loose parts:** a rattle (comb plus a resonant ring on every transient).
- **Electrical:** an AM flicker at mains rate, crackle taken from the loop's own high band, level surges.
- **Overheat:** a tracking whine (a resonator that climbs).
- **Death:** spin-down: the loop falls in pitch (Aether's engine, down to -24 st) with the filter closing, then a Hold of silence. Looks like a Catastrophic one-shot, not a loop.
**Timeline:** as Signalworn.
**Export:** SAVE STAGES: five loopable files (equal length, crossfaded seams) plus the death one-shot, named for Wwise or FMOD.
**Tests:** flutter depth, misfire rate and gap fill against Health, Scar floor on Repair, loop seam level, spin-down curve, NaN, CPU. Aether's 21 ms latency is reported (Live quality).

---
## 5 -> a mode in Masquerade: Emotion
Why Masquerade: it already owns the voice's pitch steadiness, wobble, breath, tone, intonation, timing and rate, in both the Takes and the Live mode. Tell would be a second plugin doing the same things.
**Add (appended parameters, so old sessions open):** an Emotion card with five axes: Calm - Panicked, Healthy - Injured, Fresh - Exhausted, Friendly - Hostile, Confident - Fearful (each -1 to +1), and Intensity. A table maps the axes to the existing controls plus three new ones inside the PSOLA engine: **Tremor** (3 to 7 Hz on pitch and level), **Roughness** (period and amplitude jitter) and **Creak** (every other period quieter and lower). Panic: faster, higher, more wobble, more breath. Exhausted: slower, lower, more breath, less steadiness. Injured: tremor, creak, uneven timing. Hostile: harder tone, less breath. Fearful: tremor, higher, quieter.
One Puppeteer macro on Intensity drives several Masquerade instances (a crowd, a player and a creature) together. It is for voices; footsteps and breaths are out of scope here.
**Tests:** each axis moves the measured quantities (pitch variation, rate, breath ratio, jitter) the right way on a synthetic voice; Intensity 0 is the old sound bit for bit. Unproven on real voices (as Masquerade's Pitch Steadiness still is).

## 6 -> Loot: a rarity continuum
Today: Kind (8), Rarity (5 steps), Your Sound, Chime, Sparkle, Shimmer, Sub, Retro.
**Add (appended, MINOR):** **Rarity Blend** (-100 to +100 %, between the chosen step and its neighbour, so 0.73 Epic-to-Legendary exists); **Mythic** appended to the Rarity list; **Flavour** (Pure, Cursed, Corrupted, Divine, Ancient) acting on Your Sound and the layers: Cursed (a minor second down, darker, a slow tremolo, a reversed breath before it), Corrupted (bit and sample-rate loss, a stutter of its own audio), Divine (airy octave and fifth shimmer, a long soft tail), Ancient (dusty, narrower, wow, longer).
**Export:** SAVE LADDER: Common to Mythic of one Kind with one seed, so they read as one object.
**Tests:** the continuum is monotonic in loudness, brightness and layer count; each Flavour changes its measured quantity; Pure and 0 blend are the old sound bit for bit.

## 9 -> Reaver: Momentum
Today: a swing path, Loop / On Hit / Scrub triggers, Kinetic, Suction, Gap.
**Add (a Momentum page, appended):** the plugin counts swings inside a **Combo Window** (0.5 to 6 s). **Momentum** (0 to 100 %) raises with the combo: speed up, weight (lows) up, edge up. **Fatigue** raises with swing density: lower speed, longer Gap, softer edge, a breath of effort at the swing's end. **Alternate** (Off, Left-Right, Random) flips or varies the arc per swing, seeded. State shows as a bar on the card, resets on play, and is a Link signal (Combo, Fatigue).
**Export:** SAVE COMBO: a chain of 3 or 5 swings with the state building, one file.
**Tests:** speed, low energy and gap against combo count; Fatigue after 12 swings in 3 s; same seed same chain; Momentum 0 is the old sound bit for bit.

---
## 3 -> your reverbs: Memory (Aftermath)
Where: **Hollow** (the tail) and **Atlas** (each room has Hollow's tail), through the shared room link; Masonry does not need it.
**How:** a per-band residue (the seven bands of `SkRoom.h`) fed by the energy of what the room hears. It decays over **Haunt** (1 to 60 s) and is read three ways, all small:
1. the tail's decay in the bands with residue is longer (the room holds the pressure of what happened),
2. the tail is darker or brighter by Scar (Dull, Bright) after a loud event,
3. a faint **Ghost**: the residue's spectrum is fed back into the tail at -30 dB or lower, so the room hums with its past.
**Controls (off by default, so nothing sounds different):** Memory (amount), Haunt, Scar (Longer, Darker, Brighter), Ghost, FORGET. A residue bar per band on the window. In Atlas each room has its own residue and a door that is open lets some leak into the next room.
**Tests:** after a loud burst the decay time rises in the loud bands and returns over Haunt; Memory 0 is bit for bit; stable at long Haunt; NaN.
Honest limit: this is a believable effect, not acoustics; no real room does it. It will be judged by ear.

## 10 -> your reverbs: Rules (Elsewhere), in Atlas
Where: **Atlas** (it has the rooms, doors and a moving listener); a Breathing control in Hollow too. Opt-in per room.
**Rules, each a small addition to what exists:**
1. **Breathing:** the room's size and decay swell slowly (0.05 to 0.5 Hz, Depth in %), so a cave breathes.
2. **Pre-echo:** the reflections lead the direct sound by up to 80 ms (the direct sound is delayed instead, which adds that latency; reported to the host). A hallway that answers before you speak.
3. **Fear (any 0 to 1 control, a Link target):** raises absorption on the bright bands and lengthens the tail; drives everything above too.
4. **Listener heading:** which echoes are strong follows the way the listener faces (the 24 image sources are weighted by angle), so turning your head changes the room.
5. **Impossible doors:** a door's far side opens into a different room than its position says (a door-to-room link table): walk through and the space is not where the map says. The path walks through the link.
6. **Odd distance:** a custom roll-off curve per room (it can rise, or hold flat, then drop).
**Tests:** each rule off is bit for bit; Breathing rate and depth in the decay time; Pre-echo lead against the direct; Fear raises T60 and lowers the bright band; a linked door's output comes from the target room; no clicks when a rule is switched on (smoothed). Atlas's transmission numbers are still first guesses and this adds more.

---
## Order
1. Reaver Momentum and Loot Rarity Blend (small, appended parameters, the engines exist).
2. Fracture (the main new idea; builds `SkStages.h`).
3. Signalworn, then Malfunction (they share the timeline and the Aether power-down).
4. Masquerade Emotion (needs real voices to tune; try after Signalworn).
5. Atlas Rules, then Memory in Hollow and Atlas (the largest change to the audited rooms; do last, with the room-audit tests rerun).
Each step: bump the VERSION, add a VERSIONS line, test offline, and give you a build list to run on request only.
