> **Retired 2026-12-29** (last version 0.9.0). The code is in `retired/Carrion/`.

# Carrion (0.6.0)

Creature bodies in motion for games and film: the movement, not the voice (it pairs with Beastiary, Lich and Ono). Wings,
claws, scales, chitin, bone and flesh, every sound a physical model and nothing sampled. Sixteen pads of up to four layers,
loops that sound while their note is held, fly-bys and orbits round the listener, a short Hall and a true-peak limiter, out in
stereo, 5.1 or 7.1, and an export card that renders the chosen pad as variations, seamless loops or a Size or Effort ladder.
Group `instruments` (workflow `build-instruments.yml`, `workflow_dispatch` only). Kit instrument (`SkInstrument.h`): MIDI in,
VST3, code `Crrn`. Free, no licence key.

## Files
- `Source/CarrionCore.h`: small DSP parts: noise (scaled by the square root of 48000 / sample rate), filters, a delay arena,
  modal banks (modes above 0.45 of the sample rate are dropped, and the air takes the top octave off between 14 and 20 kHz),
  grain and bubble pools, stick-slip, force pulses, speaker layouts, the eight movements, a triple buffer.
- `Source/CarrionModels.h`, `Source/CarrionWings.h`, `Source/CarrionBodies.h`, `Source/CarrionPhysics.h`: the six bodies,
  each a model solved per sample.
  - **Wings** (Dragon membrane, Bat leather, Great feather, Crow feather, Moth), solved from the wing's motion: the force the wing
    puts on the air radiates as a dipole (the low whump grows with the wing); turbulent edge noise and the Aeolian tone off the
    bones or feather shafts follow the flow at each part of the wing; a membrane is a 2D mesh with tension that stiffens as it
    stretches, loaded by the air, and its snap at each turn comes out of the solve; feather vanes flutter past a critical speed and
    rub against each other by stick and slip as the wing opens and folds; big wings creak at the joint. A wing that takes off or
    flies by keeps beating as it leaves. The stroke rate follows the size: a dragon beats about once or
    twice a second, a crow four to six times, a bat about nine, a moth about seventeen. Actions: Flap, Takeoff, Hover (a loop),
    Glide (a loop), Land, Fly-by.
  - **Claws** on Stone, Wood, Bone, Metal or Earth: a keratin claw (a tapered cantilever with its own modes) against the
    surface's modes. A strike is Hertz contact solved implicitly every sample, two-sided, so the claw bends back as the surface
    gives and faster, heavier claws come out brighter and louder. A scrape is the claw's tip riding the surface's profile under
    the paw's load: it bounces over grit, catches on wood grain, squeals on metal (LuGre friction with a Stribeck dip) and tears
    grains loose. A footpad lands by Hunt-Crossley contact; a slash pushes air, sheds vortices, then three claws rake. Actions:
    Step, Scrape, Scramble (a loop), Slash.
  - **Scales** on Stone, Sand, Leaves or Water edge: a scaled belly dragged over the ground. Pebbles and clumps under it ride the
    scale edges with LuGre friction and ring the scales and the ground; sand grains knock together at a rate set by the
    frictional power; dry leaves buckle through as they are loaded; at a water edge the belly entrains Minnaert bubbles and pushes
    the water. The body moves in a travelling wave, so coils press down in turn. Actions: Slither (a loop), Coil (scale rubbing
    over scale under rising squeeze), Strike (the head through the air, the body sliding back, the jaws closing).
  - **Chitin** on the five surfaces: a stiff, light shell on jointed legs (beams with their own modes). Each footfall is a Hertz
    strike of a leg tip, the leg bending back and the force running up into the shell; a tarsus often slips after landing. Click
    is a click beetle's peg creaking in its latch, let go into the shell, the body hopping and landing. Actions: Skitter (a loop),
    Click, Leg stab (in earth the leg sinks and is dragged out), Mandible (blades closing, then grinding over their serrations).
  - **Bone** (Dry, Ancient, Fresh): a tube of fibers sharing a load (equal load sharing): the weakest gives, its load moves to the
    rest and breaks run on in avalanches, each a step of force into the bone's beam modes and a sharp crack; the modes sink as the
    bone loses stiffness. A snap goes all the way and the two halves ring on, higher. A joint creaks by LuGre stick and slip;
    five bones on cords swing into each other. Actions: Crack, Snap, Joint creak, Skeleton rattle (a loop).
  - **Flesh** (Raw, Rotten, Slime): a squeezed air pocket whose wet lips (a mass on a spring, held shut by adhesion) are forced
    open by its pressure and sucked shut by the Bernoulli flow, so it splutters out; tearing as fiber bundles failing one after
    another with liquid bridges popping; drops landing and entraining bubbles; a heavy wet mass landing (Hunt-Crossley), air
    bubbling out from under it and droplets falling again after their flight. Actions: Squelch, Tear, Gore drip, Wet impact.
  - The shared mechanics are in `Source/CarrionPhysics.h` (a surface profile, a tip with LuGre friction, Hertz grain clicks,
    buckling sheets, fiber bundles, swishes, Hunt-Crossley landings, impulses on their own sample), the claws to flesh in
    `Source/CarrionBodies.h`, the modal surfaces they strike in `Source/CarrionModels.h`. No sound is shaped noise.
  - Where a body is struck picks its modes. Struck near a node of its low modes it hardly sounds, so the mode shapes are scaled
    together to a typical energy: the mix of modes changes from play to play, the level stays within a few dB.
  - The models run at 44.1 or 48 kHz whatever the host rate: above 64 kHz the engine runs them at the rate divided by 2, 3 or 4
    and brings them up with a polyphase Kaiser sinc (16 taps a phase), so a sound is the same at every rate.
  - Every body, action and kind has a calibration gain (`calGain`), measured by `carrion_test calibrate` to -23 LUFS momentary
    maximum at the defaults, or to a 0 dBFS sample peak for the sharpest ones.
- `Source/CarrionBank.h`: the bodies, kinds and actions with their help, which actions loop and what each loop does on release,
  the sixteen factory pads, the pads as text (`carrion1;`, numbers in thousandths, locale-free).
- `Source/CarrionEngine.h`: 40 voice slots, at most 32 sounding (the oldest sounding voice fades out over 5 ms; a voice that just
  started or still waits on its Delay is never stolen), placement and movement (a pass delays the source by the travel time of
  sound, which gives the Doppler shift), the Hall (eight lines, about 0.35 to 2.5 seconds), Tone, Low Cut, Drive, Width, Volume,
  all smoothed, and a true-peak limiter at -1 dBTP: 8x interpolated peak detection (a 32-tap windowed sinc), the gain held over
  a 2 ms look-ahead and averaged over it, so it has settled fully before the peak leaves.
- `Source/CarrionDsp.h`: the kit's Dsp contract: parameters, MIDI on its exact sample, events from the window (play, let go,
  silence), the meters, the pads. The pads belong to the window: it keeps them with undo and redo, saves them with the session,
  and hands each change to the audio thread whole through a triple buffer (no lock, no queue).
- `Source/CarrionParams.h`: 8 parameters (Hall, Hall Size, Drive, Tone, Low Cut, Width, Velocity, Volume), 8 master presets
  (Lair, Dry and close, Cavern, Open sky, Crypt, Heavy and dark, Bright and near, Game ready), help.
- `Source/CarrionRender.h`: the export renders, no JUCE (the test runs them too): a shot, a seamless loop, a ladder, file names.
- `Source/CarrionHeft.h` (0.6.0): the master's Heft, Smash and Punch (see How it plays).
- `Source/CarrionProcessor.*`, `Source/CarrionEditor.*`: the plugin and the window: the house's wide Hand (`sk::ui::Editor`,
  frame 3, soft skin) in dried blood with old bone, a sigil drawn for each body (wings, talons, scales, a carapace, a bone, a
  drop). The plate holds the pads, "around you" and the chosen pad with its layer tabs; page "PAD AND LAYER" has I the body,
  II the creature, III the place; page "MASTER AND EXPORT" has I the hall, II the colour, III the finish, IV the export, in
  the order the sound goes through them.
- `tests/carrion_test.cpp`: the offline test (below).

## How it plays
- **Pads**: MIDI notes 36 to 51 (C1 to Eb2 with C3 = 60), any channel, and again every 16 notes. Velocity scaled by Velocity.
  Factory pads: Dragon takeoff, Dragon hover, Dragon land, Bat swarm flap, Crow flies off, Griffin fly-by, Claws on stone,
  Ghoul scramble, Serpent slither, Giant spider skitter, Bone snap, Skeleton rises, Wet tear, Gore drop, Wyrm coil, Moth at the
  lantern.
- **Loops** (Hover, Glide, Scramble, Slither, Skitter, Skeleton rattle) sound while the note (or the pad in the window) is held.
  Letting go plays the layer's release action, if it has one (a Hover or a Glide lands by default), or stops the loop.
- **Each layer**: body, kind or surface, action, release, Size, Effort (Speed for the bodies that move over the ground), Weight,
  Wetness, Distance, Variation, Level, Pitch, Delay, Direction, Movement (static, fly-bys left to right and right to left, front
  to back, back to front, overhead, orbits), on / off. **Each pad**: up to four layers, Copy to, Restore.
- **The window** also has Silence all, Restore, Bank (save, load as `.carrion` text, or restore all factory pads), and the
  header's Undo and Redo, which step through the pads and the master section as one history. Drag the ring to aim a layer.
- **Output**: stereo (binaural is taken as stereo), 5.1 or 7.1, following the track; the wings' whump and the ground's thump go
  to the LFE through the kit's LFE Send. Instruments in the kit take no quad.
- **Heft, Smash and Punch** (0.6.0, the master's card II, after the Hall; `Source/CarrionHeft.h`): the owner found Carrion weak next
  to Forged, so the master has Forged's finishing chain plus a weight stage. **Heft** (default 50 %) adds the creature's weight under
  every pad: a sub an octave below the mix's own low end (35 to 160 Hz; a flip-flop on that band's zero crossings, shaped by its
  envelope and smoothed into a sine-like wave) and two chest resonances (62 and 104 Hz) that the low end rings, in mono on the front
  speakers (and so in the LFE), before the tone and drive. It is not a layer's Weight, which sets that creature's mass. **Smash**
  (30 %) brings three bands toward -16 dB after the low cut, so tails, breath and the room come up. **Punch** (35 %) is a
  slow-attack compressor with the volume, so the front of each hit comes through. At the defaults the factory pads have about 6 dB
  more under 120 Hz and are about 2.5 LU louder, still within 4 LU of each other; all three at 0 is the 0.5.0 sound.
- **Presets** change the master section only; the pads are saved with the session. Lair, Dry and close, Cavern, Open sky, Crypt,
  Heavy and dark, Bright and near, Game ready, and since 0.6.0 Colossus (Heft 95), In your face (everything at 70) and Light and
  airy (Heft 10); each sets its own Heft, Smash and Punch.
- **Export** (the chosen pad, in the background, stereo 24-bit at the session's rate, through the master as set): Variations (1
  to 16 files, each play new; a loop pad is held three seconds and let go, so its release is in the file), Loops (the pad's loop
  layers as seamless loops of about 2 to 12 seconds: a hovering wing is cut to whole strokes and closed with a short equal-gain
  crossfade, any other loop with an equal-power one), Size or Effort ladder (five files, every layer moved by -30, -15, 0, +15
  and +30). Names like `Carrion_DragonTakeoff_03.wav`, `Carrion_DragonHover_Loop01.wav`, `Carrion_BoneSnap_Size2.wav`. One chip
  drags every file of the newest export onto a track (right-click: save copies in a folder). Export folders: the newest 24 are kept, and
  every folder you dragged out or saved is kept too.

## Checked offline (synthetic, no listening)
`carrion_test` (7911 checks; the last run, beside another test, passed all but the worst-case CPU check below):
- All 106 bodies, actions and kinds at 44.1, 48 and 96 kHz, at the defaults and driven hard (Volume 150, Drive 100, Size,
  Effort and Weight 1, Level 1.5, Wetness 1): finite, worst true peak -1.21 dBTP, worst DC 0.0012 of the RMS.
- Factory pads in stereo, 5.1 and 7.1 at 48 kHz and stereo at 44.1 and 96 kHz (0.6.0, Heft, Smash and Punch at their defaults):
  -22.6 to -19.1 LUFS momentary maximum (3.5 LU apart), worst true peak -1.52 dBTP, at most 2.06 dB apart between sample rates; unused speakers silent, the LFE fed in 5.1 and
  7.1.
- Heft, Smash and Punch (0.6.0): Heft at 50 % adds 4.4 dB under 120 Hz on average over the factory pads and makes none more than
  2.0 LU louder; all three at full with Volume and Drive at full in 7.1: finite, worst true peak -1.39 dBTP.
- Every pad repeats bit for bit with its seed and differs with another. From play to play (six seeds, Variation 0) a layer's
  level moves at most 8.4 dB (Claws Slash on Bone).
- Host blocks of 1 to 1024 samples give the same output; a note one sample later starts one sample later; latency 144 samples at
  48 kHz (32 for the engine's blocks, 112 for the limiter), the first sound exactly there. No allocation in process(), with MIDI
  in 7.1 or with window edits and a restored bank. Window edits, undo, redo and a bank file reach the engine.
- 26 loop exports (every loop action and every factory loop pad, 44.1 and 48 kHz): the step across the seam is at most 0.81 of
  the 99.9th percentile step inside the loop, and the level does not jump there (a loop with no stroke is cut where its level
  runs on evenly).
- Strokes per second from the model: dragon 1.83 to 1.50 over Size 0.8 to 1.0, crow 5.7 at its pad settings (4.0 calm and a little bigger, 7.0 at full Effort), bat 9.5, moth 17.
- 60 three-layer hits in a burst: at most 32 voices; 42 layers at once: 32 start, none of them stolen; a Dragon hover let go
  lands and then ends.
- Worst case, 32 moving layers holding loops: 62 to 67 % of one core in stereo at 48 kHz, about 70 % in 7.1, 77 % in stereo at
  96 kHz, and 91 to 113 % in 7.1 at 96 kHz on the shared test machine (its timings swing by about a fifth from run to run; 0.3.0
  measured 77 to 101 % there). The heaviest factory pad (Wyrm coil) takes about 11 % at 48 kHz.
- Pads as text: factory round trip exact, every range end exact, locale-free; 4000 garbage texts never crash or load a value out
  of range; a foreign text keeps the pads.

Preset audit (0.8.1, `tests/preset_audit.cpp`, synthetic, each master preset over the sixteen factory pads, stereo 48 kHz): no preset is
silent, worst true peak -1.66 dBTP, mean loudness -22.5 to -19.2 LUFS between presets. "Dry and close" (Drive 0) played Bone Snap 10 dB
under the other presets (-30.4 against -20.4 LUFS): at Drive 0 to 3 the crack is about 17 dB over the limiter, which holds it down; its
Drive is 5 now (pad 10 -21.4 LUFS, every pad within 3.5 LU). The export card now renders with the window's Heft, Smash and Punch (it
used their defaults).
