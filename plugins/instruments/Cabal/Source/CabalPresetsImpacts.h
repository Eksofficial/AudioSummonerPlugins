#pragma once
// Cabal: factory presets, impacts. How they are written: CabalPresets.h
// Each is a timeline: the crack, the weight under it, the body of the thing, then what falls off it. The line with Epic and Bass is the big stage.
namespace cnc::factory
{
    inline const char* const kImpacts[] = {
R"(Vault Door
A latch clacks, the hinge grinds, then the slab slams home in a stone hall. Try Weight and Hall.
metal, heavy, door, hall
main -5.8
layer Latch: Legion / Scrap metal, Object 30, Hardness 85, Damping 80, octave 1, mix -7, level 4.2, amp 0.001 0.09 0 0.04, to effects
layer Hinge: Strings / Bowed / Wire, Force 85, Speed 8, Rosin 85, octave -1, mix -12, level 6.0, delay 0.02, starts at delay, amp 0.03 0.12 0 0.04, to effects
layer Crack: Legion / Snare drum, Noise 85, Shell 20, Decay 12, Strike 95, Spread 65, mix -4, level 1.4, delay 0.15, starts at delay, amp 0.001 0.08 0 0.03, to effects
layer Slab: Iron / Plate / Armour / Hammer, Hardness 62, Decay 4, Damping 35, Size -9, Noise 20, Couple 40, mix 0, level 6.0, delay 0.15, starts at delay, amp 0.001 1.8 0 0.6, to f1
layer Punch: Legion / Bass drum, Attack 60, Brightness 45, Decay 62, Strike 90, octave -2, mix 0, level 3.2, delay 0.15, starts at delay, amp 0.001 0.5 0 0.1, to direct
layer Sub: Idol, Shape 1 0, Level 1 100, Level 2 0, octave -3, semitone 4, mix -2, level -2.5, delay 0.155, starts at delay, amp 0.006 1.6 0 0.3, to direct
layer Grit: Legion / Shakers, Object 70, Shake 55, Decay 65, Spread 80, mix -12, level 0.5, delay 0.34, starts at delay, amp 0.04 0.9 0 0.2, to effects
env 2: attack 0.001, decay 0.11, sustain 0, delay 0.155
route env 2 > Sub.Tune 1 to 17
filter 1: State low-pass, cutoff 7000, reso 5
fx Drive: Tape, amount 3
fx Transient: Full range, attack 3
fx Reverb: Hall, size 60, decay 3.4, high decay 0.35, mix 22
gesture 2.4: once, key C3
macro Weight: Sub.level by +5, Punch.level by +4, Slab.Size to -16
macro Muffle: f1.cutoff to 180, Drive.tone to 700, Crack.level by -14
macro Hall: Reverb.mix to 55, Reverb.decay to 8
macro Rust: Hinge.level by +12, Hinge.drive to 14, Hinge.decay to 0.7, Hinge.Force to 100
macro Rattle: Latch.decay to 0.9, Latch.Damping to 10, Latch.level by +8, Latch.drive to 14, Latch.octave to 0, Grit.level by +6
macro Ring: Slab.Decay to 9, Slab.Damping to 10, Slab.decay to 4
macro Grind: Drive.amount to 30, Drive.output to -8
macro Drop: Slab.fine to -100, Sub.semitone to -3
random 2: rate 4.50, smooth 70, seed 94
route random 2 > Latch.fine 8, both
route random 2 > Slab.fine -9, both
set Epic 61, Tail 45, Scale 5, Clip 35
set Drift 8, Voice spread 12
set Bass 48, Sub tune 40, Drop 16, Length 0.6, Punch 85
set Voices 5
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set OTT 48
)",
R"(Bone Break
A fibre ticks, the bone snaps over a meaty thud, and splinters follow. Try short scales up the keys.
bone, crack, dry, gore
main 0.6
layer Fibre: Iron / Bar / Bone / Stick, Hardness 95, Contact 0.2, Decay 0.05, Damping 75, Noise 45, octave 1, mix -8, level -5.8, amp 0 0.06 0 0.03
layer Snap: Iron / Bar / Bone / Stick, Hardness 95, Contact 0.3, Decay 0.14, Damping 65, Noise 55, mix 0, level 2.0, delay 0.028, starts at delay, amp 0 0.2 0 0.1
layer Joint: Legion / Hand drum, Skin 80, Hit 75, Damping 70, semitone -5, mix -3, level -4.7, delay 0.028, starts at delay, amp 0 0.22 0 0.1
layer Thud: Legion / Bass drum, Attack 40, Brightness 30, Decay 40, octave -1, mix -1, level -8.3, delay 0.03, starts at delay, amp 0.001 0.2 0 0.06, to direct
layer Splinters: Legion / Droplets, Scatter 90, Density 85, Chord 80, octave 2, mix -10, level -8.6, delay 0.09, starts at delay, amp 0.002 0.3 0 0.12, Low cut 700
layer Flesh: Idol, Level 1 25, Shape 1 0, Noise 90, Colour 0.6, octave -1, mix -12, level -14.1, delay 0.035, starts at delay, amp 0.002 0.18 0 0.1
tie Snap > Flesh ring 55
filter 1: Struck body, cutoff 900, reso 45, character 70, mix 45
fx Transient: Highs, attack 6, sustain -4
fx Compressor: threshold -24, ratio 4, attack 4, release 80, makeup 4
fx Reverb: Room, size 6, decay 0.4, mix 10
gesture 0.6: once, key C3
macro Splinters: Splinters.level by +7, Splinters.decay to 0.8
macro Wet: Flesh.level by +12, Flesh.Colour to 0
macro Marrow: f1.cutoff to 280, f1.mix to 80
macro Pulp: Snap.Hardness to 5, Snap.Contact to 10, Snap.level by -8, Splinters.High cut to 1500
macro Limb: Snap.Size to -14, Joint.octave to -1, Thud.octave to -2, Thud.level by +3, Bass to 28
macro Room: Reverb.mix to 55, Reverb.decay to 1.6
macro Twist: Snap>Flesh.amount to 100, Joint.Skin to 10, Fibre.level by +8
macro Ring: Snap.Decay to 1, Snap.decay to 1, Snap.Damping to 10
random 2: rate 5, smooth 40, seed 61
route random 2 > Snap.fine 30, both
route random 2 > Joint.fine -20, both
set Bass 48, Sub tune 62, Drop 14, Length 0.3, Punch 85, Epic 58, Scale 1, Clip 45
set Drift 12, Voice spread 12
route velocity > Snap.level 22
route velocity > Joint.level 22
route velocity > f1.cutoff 35
fx Drive: Tape, amount 4
fx Delay: Stones: Cavern Collapse, mix 10
set OTT 48
)",
R"(Fallen Bell
A great bell hits the floor, rocks once and cracks as it rings. Try low keys and turn Crack.
bell, metal, tower, cracked
main -5.1
layer Floor: Legion / Bass drum, Attack 55, Brightness 40, Decay 55, octave -2, mix -1, level 0.9, amp 0.001 0.7 0 0.2, to direct
layer Lip: Legion / Scrap metal, Object 70, Hardness 90, Damping 60, mix -4, level 6.0, amp 0 0.25 0 0.1
layer Bell: Iron / Bell / Bronze / Hammer / Rings on, Hardness 70, Decay 7, Damping 22, Size -12, Modes 40, mix 0, level 2.9, amp 0.001 6 0 4
layer Tower: Legion / Tower bell, Detune 62, Ring 75, Brightness 45, octave -1, mix -8, level 6.0, amp 0.004 5 0 3
layer Rubble: Legion / Shakers, Object 45, Shake 70, Decay 70, Spread 90, mix -13, level -2.9, delay 0.09, starts at delay, amp 0.03 1.1 0 0.3, to effects
layer Rock: Iron / Bell / Bronze / Hammer / Rings on, Hardness 55, Decay 1.6, Damping 35, Size -10, semitone 1, mix -7, level -2.0, delay 0.42, starts at delay, amp 0.001 1.4 0 0.6
layer Settle: Legion / Hand drum, Skin 30, Hit 50, Damping 55, octave -2, mix -6, level 4.5, delay 0.42, starts at delay, amp 0.001 0.4 0 0.1, to direct
tie Bell > Tower ring 45, bias 30
tie Floor > Tower duck 60, threshold -32, release 500
filter 1: State notch, cutoff 1500, reso 40, character 20
fx Chorus: Comb, delay 6, feedback 40, mix 12
fx Reverb: Cave, size 70, decay 5, mix 20
lfo 1: Sine, rate 3.1, rise 0.5
route lfo 1 > f1.cutoff 9, both
gesture 3.5: once, key C3
macro Crack: Bell>Tower.amount to 100, Bell.Stretch to 25
macro Clang: Lip.drive to 18, Lip.decay to 2.5, Lip.Damping to 0, Lip.Blend to 100, Lip.octave to 1, Lip.release to 2, Bell.Hardness to 100, Bell.Contact to 0.2
macro Tower: Floor>Tower.amount to 0, Tower.drive to 14, Tower.octave to -2
macro Cavern: Reverb.mix to 60, Reverb.decay to 14
macro Damp: Bell.Damping to 75, Bell.Decay to 0.6, Rock.Damping to 75
macro Sway: f1.character to 100, Chorus.depth to 20, Chorus.rate to 5, Chorus.mix to 60
macro Giant: Bell.Size to -22, Tower.octave to -2, Bass to 60, Length to 4
macro Comb: Chorus.mix to 90, Chorus.feedback to 92
random 2: rate 5.50, smooth 70, seed 259
route random 2 > Lip.fine 9, both
route random 2 > Bell.fine -7, both
set Bass 50, Sub tune 40, Drop 10, Length 2.2, Punch 85, Epic 58, Scale 7, Clip 30
set Drift 10, Voice spread 12
set Voices 10
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Transient: Full range, attack 3, sustain 2
fx Drive: Tape, amount 4
set OTT 48
)",
R"(Boulder Drop
A boulder lands, the stone splits, and gravel runs off it over a low rumble. Try Gravel and low keys.
stone, rock, debris, earth
main -2.7
layer Stone: Iron / Drum / Stone / Hammer, Hardness 80, Contact 0.6, Decay 0.3, Noise 70, Size -12, Damping 60, velocity 85, mix -2, level 6.0, amp 0 0.3 0 0.1
layer Knock: Legion / Hand drum, Skin 40, Hit 70, Damping 55, Strike 95, octave -2, Spread 65, velocity 80, mix -1, level -0.3, amp 0.001 0.5 0 0.1, to effects
layer Punch: Legion / Bass drum, Attack 60, Brightness 30, Decay 66, Strike 95, octave -2, semitone -3, velocity 80, mix 0, level -3.5, amp 0.001 0.55 0 0.1, to direct
layer Split: Iron / Plate / Stone / Stick, Hardness 90, Decay 0.15, Damping 55, Noise 50, mix -6, level 5.8, delay 0.075, starts at delay, amp 0 0.14 0 0.05, to effects
layer Gravel: Legion / Scrap metal, Object 10, Hardness 45, Damping 95, octave 1, pan -30, mix -9, level -8.4, delay 0.15, starts at delay, amp 0.001 0.3 0 0.1
layer Pebbles: Legion / Shakers, Object 55, Shake 75, Decay 80, Spread 80, mix -9, level 2.2, delay 0.3, starts at delay, amp 0.04 1.4 0 0.3, to f1
layer Rumble: Legion / Falling grains, Scatter 55, Grains 55, Direction 5, octave -2, Spread 90, mix -7, level -7.8, delay 0.06, starts at delay, amp 0.06 1.8 0 0.4, to effects
tie Punch > Rumble duck 55, threshold -26, release 180
filter 1: OTA low-pass 24, cutoff 5200, drive 6
filter 2: Struck body, cutoff 700, reso 30, character 55, mix 0
fx Compressor: threshold -24, ratio 3, attack 10, release 180, makeup 4
fx Reverb: Cave, size 40, decay 2.2, high decay 0.3, mix 15
gesture 2.2: once, key C3
macro Gravel: Gravel.level by +8, Pebbles.level by +8, Gravel.drive to 14, Pebbles.drive to 12, Gravel.decay to 1.2
macro Size: Stone.Size to -24, Knock.semitone to -6, Pebbles.octave to -2, Gravel.octave to -1
macro Crater: Bass to 50, Length to 3, Sub tune to 32, Rumble.level by +5
macro Canyon: Reverb.mix to 55, Reverb.decay to 7
macro Hollow: f2.reso to 85, f2.cutoff to 260, f2.mix to 100
macro Crisp: Stone.Hardness to 100, Stone.Contact to 0.2, f1.cutoff to 14000, Stone.Damping to 5, Split.level by +7
macro Roll: Gravel.decay to 1.5, Pebbles.decay to 4, Rumble.decay to 4
macro Crush: Knock.drive to 24, Punch.drive to 14, f1.drive to 24, f1.level to -5
random 1: rate 23
route random 1 > Gravel.pan 50, both
random 2: rate 4.25, smooth 53, seed 283
route random 2 > Stone.fine 9, both
route random 2 > Knock.fine -9, both
route random 2 > Pebbles.level 3, both
set Bass 48, Sub tune 40, Drop 17, Length 1.2, Punch 85, Epic 58, Scale 4, Clip 35
set Drift 9, Voice spread 12
set Voices 6
fx Transient: Full range, attack 3, sustain 2
fx Drive: Tape, amount 4
set OTT 48
)",
R"(Pane and Shards
A window frame thumps, the pane bursts, and the pieces find the floor. Try high keys and Shards.
glass, shatter, bright, debris
main -1.0
layer Frame: Legion / Bass drum, Attack 45, Brightness 35, Decay 30, octave -1, mix -5, level 1.3, amp 0.001 0.2 0 0.06, to direct
layer Crack: Iron / Plate / Glass / Stick, Hardness 100, Contact 0.2, Noise 60, Decay 0.35, Damping 25, Size 0, mix 0, level 6.0, amp 0 0.5 0 0.3
layer Burst: Legion / Hi-hat, Noise 90, Brightness 80, Decay 55, mix -5, level 3.8, amp 0 0.28 0 0.2
layer Shards: Legion / Struck body, Material 85, Brightness 80, Damping 45, octave 2, Spread 80, mix -5, level 5.4, delay 0.07, starts at delay, amp 0.02 1.1 0 0.6
layer Pieces: Iron / Bar / Glass / Stick, Hardness 90, Decay 0.25, Damping 20, Size 9, octave 1, mix -8, level 1.1, delay 0.4, starts at delay, amp 0.001 1.2 0 0.4, to effects
layer Tinkle: Legion / Sparks, Scatter 95, Density 62, Filter 80, level -20, delay 0.12, amp 0.05 1.4 0 0.6, mute
tie Tinkle > Shards strike 85, threshold -40, own 0, hold 45, before 18
tie Tinkle > Pieces strike 80, threshold -40, own 40, hold 60, before 14
tie Crack > Burst ring 60, bias 40
random 1: rate 21, spread 100
route random 1 > Shards.semitone 70, both
route random 1 > Shards.pan 60, both
route random 1 > Pieces.pan -70, both
route random 1 > Pieces.semitone 20, both
filter 1: State high-pass, cutoff 260, reso 10
fx Transient: Highs, attack 7
fx Grain: size 45, density 40, scatter 260, octaves 40, mix 18
fx Reverb: Room, size 14, decay 1.1, mix 15
gesture 1.8: once, key C3
macro Shards: Tinkle.Density to 90, Shards.level by +5, Pieces.level by +5
macro Thick: Crack.Size to -12, f1.cutoff to 90, Frame.level by +5, Bass to 45
macro Swarm: Grain.mix to 75, Grain.scatter to 1200
macro Hall: Reverb.mix to 60, Reverb.decay to 5
macro Ring: Shards.Damping to 10, Crack.Decay to 1.4, Crack.decay to 1.8
macro Crunch: Burst.High cut to 4000, Burst.octave to -2, Burst.level by 12, Burst.decay to 1.8, Burst.Grit to 90
macro Lift: Shards.octave to 4, Crack.Size to 16
macro Dull: Crack.Hardness to 10, Crack.Contact to 6, Shards.High cut to 2200, Burst.High cut to 2000
random 2: rate 5.50, smooth 67, seed 773
route random 2 > Crack.fine 7, both
route random 2 > Burst.fine -6, both
set Bass 48, Sub tune 68, Drop 16, Length 0.25, Punch 85, Epic 58, Scale 2, Clip 30
set Drift 12, Voice spread 12
set Voices 7
fx Drive: Soft clip, amount 14
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set OTT 48
)",
R"(Low Verdict
A trailer hit: a huge drum, a brass braam opening over it and a choir rising behind. Add Judges.
trailer, brass, choir, huge
main -7.6
layer Boom: Legion / Bass drum, Attack 30, Brightness 45, Decay 85, octave -2, mix 0, level -0.3, amp 0.001 2.4 0 1, to direct
layer Hit: Iron / Drum / Skin / Hammer, Hardness 55, Noise 40, Decay 1.2, Size -10, mix -2, level 6.0, amp 0 1.2 0 0.4, to effects
layer Braam: Breath / Lips, Pressure 4.5, Buzz 70, Growl 40, octave -2, voices 2, detune 14, mix -1, level 3.3, amp 0.03 2.6 0 0.9, to f1
layer Horns: Breath / Lips, Pressure 4, Buzz 65, Growl 35, octave -1, semitone 7, mix -8, level -7.9, delay 0.03, starts at delay, amp 0.08 2.3 0 0.9, to f1
layer Judges: Choir / Bass / Hard / from O / to A, Count 6, Scatter 22, Tension 75, octave -1, mix -6, level -2.0, delay 0.15, starts at delay, amp 0.2 2.4 0 1.2, to effects
layer Aftershock: Legion / Falling grains, Scatter 60, Grains 65, Direction 10, octave -3, Spread 80, mix -10, level -5.9, delay 0.25, starts at delay, amp 0.15 2.6 0 0.8, to effects
tie Hit > Braam excite 40, own 100
tie Boom > Braam duck 50, threshold -30, release 300, attack 5
tie Braam > Judges vocode 30, bands 20
filter 1: Ladder low-pass 24, cutoff 700, reso 18, drive 6, key follow 40
env 2: attack 0.12, decay 2.0, sustain 0
route env 2 > f1.cutoff to 4200
fx Drive: Tube, amount 3
fx Reverb: Hall, size 75, decay 5, mix 22
gesture 3.2: once, key C3, pitch 0:1 0.04:0 0.6:0 1:-1
macro Judges: Judges.level by +12
macro Horns: Horns.level by +8, Horns.Growl to 90
macro Weight: Bass to 75, Boom.level by +4, Boom.Decay to 100, Boom.decay to 5
macro Doom: Drive.amount to 26, Drive.output to -9
macro Dread: f1.cutoff to 250, f1.reso to 60
macro Hall: Reverb.decay to 14, Reverb.mix to 55
macro Skin: Hit.Decay to 4, Hit.drive to 16, Hit.Noise to 100, Hit.Hardness to 100, Hit.decay to 3
macro Fall: Braam.fine to -100, Horns.fine to -100, Judges.fine to -100, Sub tune to 30
random 2: rate 5.25, smooth 45, seed 149
route random 2 > Braam.fine 8, both
route random 2 > Horns.fine -9, both
set Bass 60, Sub tune 38, Drop 12, Length 3, Punch 85, Epic 71, Scale 7, Clip 35
set Drift 9, Voice spread 9
set Voices 6
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Transient: Full range, attack 3, sustain 2
fx Delay: Stones: Debris Field, mix 10
set OTT 48
)",
R"(Frost Anvil
A hammer on frozen steel: the blow, the ring, then ice spraying off and settling. Try Ice.
metal, ice, ringing, smith
main -3.0
layer Face: Iron / Bar / Steel / Hammer / Side 13, Hardness 88, Contact 0.4, Decay 2.2, Damping 18, Place 12, octave 1, velocity 80, mix -1, level -1.2, amp 0 2 0 1.2
layer Horn: Flame / Algorithm 2 / Phase reset, Ratio 1 1, Ratio 2 3.53, Ratio 3 7.1, Level 2 70, Level 3 45, Depth 60, octave 1, mix -9, level -13.6, amp 0 1.1 0 0.5, op2 0:1 0.5:0.2 1:0
layer Block: Legion / Hand drum, Skin 20, Hit 55, Damping 65, octave -1, velocity 80, mix -1, level 6.0, amp 0 0.3 0 0.2
layer Stump: Legion / Bass drum, Attack 50, Brightness 35, Decay 40, octave -1, mix -3, level -3.6, amp 0.001 0.25 0 0.08, to direct
layer Ice: Legion / Tuned noise, Filter 85, Clock 92, Resonance 60, octave 2, mix -10, level -9.9, delay 0.03, starts at delay, amp 0.01 0.6 0 0.3, to effects
layer Frost: Legion / Droplets, Scatter 85, Density 65, Chord 80, Blend 100, Spread 100, octave 2, mix -12, level -11.5, delay 0.14, starts at delay, amp 0.05 1.1 0 0.4, to effects
tie Face > Horn fm 35, range 6
tie Block > Face strike 80, own 100
tie Face > Ice ring 80, dry 20
filter 1: Phaser 8, cutoff 2800, reso 45, character 60, mix 35
fx EQ: Bell 3200 3 1.4, Low shelf 120 2 0.7
fx Delay: Clean, ms, 1 time 0.14, 1 level 60, 2 time 0.31, 2 level 35, 1 pan -60, 2 pan 60, feedback 25, mix 13
fx Reverb: Plate, size 20, decay 2.2, mix 16
env 2: attack 0, decay 1.2, sustain 0
route env 2 > f1.cutoff to 7000
gesture 1.8: once, key C3
macro Ice: Ice.level by +10, Ice.decay to 2.5, Frost.level by +8
macro Heat: Face>Horn.amount to 100, Face>Horn.range to 16, Horn.Depth to 100, Horn.Level 3 to 100, Horn.level by +8, Horn.drive to 10
macro Anvil: Face.Size to -17, Block.level by +5, Stump.level by +4, Bass to 45
macro Sweep: f1.reso to 90, f1.mix to 100
macro Echo: Delay.mix to 60, Delay.feedback to 72
macro Muted: Face.Decay to 0.12, Horn.decay to 0.12, Face.Damping to 85
macro Bend: Face.Stretch to 38, Horn.Ratio 2 to 5.1
macro Plate: Reverb.mix to 65, Reverb.decay to 7
random 2: rate 5.50, smooth 42, seed 578
route random 2 > Face.fine 7, both
route random 2 > Horn.fine -8, both
route random 2 > Ice.level 3, both
set Bass 48, Sub tune 44, Drop 14, Length 0.6, Punch 85, Epic 58, Scale 3, Clip 35
set Drift 9, Voice spread 12
set Voices 8
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Transient: Full range, attack 3, sustain 2
fx Drive: Tape, amount 4
set OTT 48
)",
R"(Timber Crash
The beam creaks, snaps, hits the floor, and planks land after it in a cloud of dust. Try Creak.
wood, break, structure, debris
main -0.4
layer Creak: Strings / Bowed / Gut, Speed 3, Force 95, Rosin 95, Place 8, Size -8, octave -2, mix -7, level 6.0, amp 0.01 0.28 0 0.03, to effects
layer Snap: Iron / Bar / Wood / Stick, Hardness 95, Contact 0.3, Decay 0.5, Noise 60, mix -5, level -5.6, delay 0.27, starts at delay, amp 0.001 0.14 0 0.04, to effects
layer Beam: Iron / Bar / Wood / Hammer, Hardness 60, Contact 1.6, Decay 3, Damping 15, Noise 40, Size -13, Couple 60, mix 0, level -2.8, delay 0.29, starts at delay, amp 0.001 0.9 0 0.2, to f1
layer Thud: Legion / Bass drum, Attack 45, Brightness 30, Decay 55, Strike 90, octave -2, velocity 80, mix 0, level -7.9, delay 0.32, starts at delay, amp 0.001 0.45 0 0.08, to direct
layer Floor: Idol, Shape 1 0, Level 1 100, Level 2 0, octave -3, semitone 6, mix -5, level -19.3, delay 0.325, starts at delay, amp 0.008 0.9 0 0.2, to direct
layer Plank A: Legion / Struck body, Material 18, Brightness 45, Damping 80, octave -1, pan -45, mix -6, level -7.7, delay 0.56, starts at delay, amp 0.001 0.3 0 0.1, to f1
layer Plank B: Legion / Struck body, Material 22, Brightness 55, Damping 82, octave -1, semitone 5, pan 45, mix -8, level -10.8, delay 0.82, starts at delay, amp 0.001 0.25 0 0.1, to f1
layer Dust: Legion / Shakers, Object 70, Shake 50, Decay 70, Spread 90, mix -11, level -11.3, delay 0.4, starts at delay, amp 0.1 1.6 0 0.4, to effects
env 2: attack 0.001, decay 0.09, sustain 0, delay 0.325
route env 2 > Floor.Tune 1 to 17
filter 1: Pipe, cutoff 420, reso 35, character 40, mix 20
filter 2: State low-pass, cutoff 9000
fx Transient: Lows, attack 5, sustain 3
fx Reverb: Room, size 30, decay 1.1, mix 14
gesture 2.4: once, key C3
macro Creak: Creak.level by +8, Creak.drive to 9, Creak.decay to 0.7
macro Planks: Plank A.level by +6, Plank B.level by +8
macro Barn: Reverb.mix to 55, Reverb.size to 50, Reverb.decay to 3
macro Hollow: f1.mix to 100, f1.reso to 80
macro Dry rot: Beam.Hardness to 5, Beam.Contact to 8, f2.cutoff to 500, Snap.level by -10
macro Trunk: Beam.Size to -23, Plank A.octave to -2, Floor.semitone to 2, Floor.level by +4
macro Dust: Dust.level by +10
macro Snap: Snap.level by +6, Beam.Contact to 0.1, Beam.Hardness to 100, Beam.Noise to 100, Beam.Size to 3
random 2: rate 4.00, smooth 42, seed 309
route random 2 > Beam.fine 6, both
route random 2 > Plank A.fine -15, both
set Epic 58, Scale 3.5, Clip 40
set Drift 10, Voice spread 8
set Bass 48, Sub tune 40, Drop 16, Length 0.6, Punch 85
set Voices 7
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Drive: Tape, amount 4
set OTT 48
)",
R"(Hull Strike
Something heavy meets a ship from outside; the plates sing and groan under the water. Try Depth and Sing.
metal, ship, underwater, groan
main -5.8
layer Thud: Legion / Bass drum, Attack 25, Brightness 20, Decay 75, octave -2, mix 0, level 2.1, amp 0.001 1.5 0 0.6, to direct
layer Clang: Legion / Scrap metal, Object 30, Hardness 70, Damping 40, octave -1, mix -6, level 1.1, amp 0 0.35 0 0.1
layer Plates: Iron / Plate / Steel / Mallet / Rings on, Hardness 30, Contact 5, Decay 6, Damping 40, Size -18, Couple 85, Modes 48, mix -1, level 6.0, amp 0.001 5 0 3
layer Groan: Legion / Spring web, Structure 40, Path 65, Fold 30, octave -1, mix -9, level 2.7, delay 0.35, starts at delay, amp 0.6 3 0 1.5
layer Rivets: Legion / Scrap metal, Object 10, Hardness 40, Damping 55, semitone 5, mix -10, level -5.4, delay 0.55, starts at delay, amp 0 0.5 0 0.3
layer Water: Legion / Droplets, Scatter 70, Density 40, Chord 20, octave -2, Spread 90, mix -14, level -0.8, delay 0.2, starts at delay, amp 0.3 2.6 0 1
tie Thud > Plates excite 60, own 80, release 200
tie Groan > Plates excite 50, focus 60, own 100
tie Plates > Groan vocode 60, bands 24, formant 3
lfo 1: Sine, rate 0.35
route lfo 1 > Groan.Path 25, both
route lfo 1 > Plates.fine 30, both
filter 1: Ladder low-pass 12, cutoff 1700, reso 22
fx Chorus: Ensemble, rate 0.2, depth 6, mix 20
fx Reverb: Cave, size 60, decay 6, low decay 1.4, high decay 0.25, mix 24
gesture 4: once, key C3, pitch 0:0 0.4:-1.5 0.7:0.5 1:-3
macro Depth: f1.cutoff to 220, Thud.level by +4, Bass to 75, Sub tune to 28
macro Sing: Groan.level by +6, Groan>Plates.amount to 100
macro Web: Plates>Groan.amount to 0, Groan.level by +7, Groan.Fold to 95, Groan.octave to 1
macro Flood: Reverb.mix to 65, Reverb.high decay to 0.1, Water.level by +8
macro Dry dock: Reverb.mix to 0, f1.cutoff to 8000, Water.level by -30
macro Buckle: Plates.Stretch to 40, Plates.Hardness to 80, Rivets.level by +8
macro Drift: Chorus.depth to 20, Chorus.mix to 70
macro Short: Plates.decay to 0.25, Groan.decay to 0.3, Thud.decay to 0.3, Length to 0.5, Tail to 0
random 2: rate 5.50, smooth 61, seed 516
route random 2 > Thud.fine 7, both
route random 2 > Rivets.level 5, both
set Bass 48, Sub tune 56, Drop 8, Length 1.4, Punch 85
set Drift 9, Voice spread 9
set Voices 7
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Transient: Full range, attack 3, sustain 2
fx Drive: Tape, amount 4
set Epic 58, OTT 48, Clip 45
)",
R"(Wet Blow
A fist into something soft: a tight punch, the wet of it, and a few drops after. Try Gristle.
punch, flesh, fight, close
main -2.4
layer Cloth: Legion / Shakers, Object 80, Shake 60, Decay 60, velocity 80, mix -10, level 6.0, amp 0.005 0.08 0 0.05
layer Slap: Legion / Hand drum, Skin 45, Hit 90, Damping 70, velocity 80, mix -3, level 6.0, amp 0 0.12 0 0.08
layer Punch: Legion / Bass drum, Attack 60, Brightness 35, Decay 32, octave -2, semitone 5, velocity 80, mix 0, level 3.1, amp 0.001 0.2 0 0.06, to direct
layer Body: Idol, Shape 1 0.3, Level 1 100, Tune 1 7, Noise 12, Colour 0.2, octave -2, velocity 85, mix -4, level -4.0, amp 0.002 0.22 0 0.12
layer Wet: Legion / Grain vowel, Ratio 60, Formant 35, Width 80, octave -2, mix -6, level 3.3, delay 0.012, starts at delay, amp 0.004 0.22 0 0.12
layer Drops: Legion / Droplets, Scatter 70, Density 80, Chord 10, mix -13, level -8.0, delay 0.09, starts at delay, amp 0.005 0.28 0 0.1, to effects
tie Cloth > Wet vocode 40, bands 14, release 120
tie Slap > Body fm 45, range 5, tone 3000
env 2: attack 0, decay 0.07, sustain 0, curve 70
route env 2 > Body.Tune 1 to 28
route env 2 > Wet.Formant to 90
filter 1: Vowel Ah to Oh, cutoff 600, reso 35, character 25, mix 35
fx Drive: Soft clip, amount 5
fx Compressor: threshold -18, ratio 4, attack 8, release 70, makeup 3
fx Reverb: Room, size 4, decay 0.25, mix 8
gesture 0.5: once, key C3
macro Gristle: Cloth.level by +6, Cloth.drive to 14, Cloth.decay to 0.4, Cloth.Decay to 80, Drops.level by +7
macro Heavy: Body.octave to -3, Body.decay to 0.5, Bass to 55, Length to 0.6, Sub tune to 42
macro Mouth: f1.mix to 100, f1.reso to 85, Wet.level by +10
macro Slap: Slap.level by +7, Slap.drive to 14, Slap.decay to 0.6, Slap.Damping to 5, Slap.Skin to 100
macro Ribs: Slap>Body.amount to 100, Slap>Body.range to 14
macro Alley: Reverb.mix to 50, Reverb.size to 16, Reverb.decay to 1.4
macro Far: f1.mix to 100, f1.cutoff to 150, Slap.High cut to 900, Cloth.High cut to 900, Drive.tone to 900
macro Smash: Drive.amount to 32, Drive.output to -10
random 2: rate 4.75, smooth 51, seed 161
route random 2 > Slap.fine 20, both
route random 2 > Body.fine -20, both
route random 2 > Drops.level 5, both
set Bass 50, Sub tune 44, Drop 22, Length 0.25, Punch 85, Epic 58, Scale 0.8, Clip 45
set Drift 10, Voice spread 12
fx Transient: Full range, attack 3, sustain 2
fx Delay: Stones: Stair Boulder, mix 10
set OTT 48
)",
R"(Broken Harp
A frame of strings thrown down the stairs: the crash, two more tumbles, and the wires ringing on.
strings, piano, frame, tonal
main -2.3
layer Frame: Iron / Plate / Wood / Hammer, Hardness 70, Decay 0.6, Noise 35, Size -10, mix -1, level 6.0, amp 0 0.8 0 0.4
layer Weight: Legion / Bass drum, Attack 60, Brightness 30, Decay 45, octave -2, mix -2, level -5.9, amp 0.001 0.45 0 0.1, to direct
layer Wires: Strings / Plucked / Wire / Two / Ring / Apart 35, Force 90, Decay 7, Stiffness 45, Buzz 55, Sympathy 80, octave -1, voices 3, detune 45, mix -3, level -6.2, amp 0 5 0 3
layer Low: Strings / Plucked / Steel / Ring, Force 100, Scrape 50, Decay 9, Stiffness 30, Place 6, octave -2, semitone 1, mix -5, level -1.1, amp 0 5 0 3
layer Pick: Legion / Plucked string, Stiffness 85, Brightness 75, Damping 50, semitone 6, mix -6, level -12.7, amp 0 2 0 1
layer Stair: Iron / Plate / Wood / Hammer, Hardness 75, Decay 0.25, Noise 40, Size -5, pan -40, mix -5, level 4.7, delay 0.29, starts at delay, amp 0 0.35 0 0.1
layer Landing: Iron / Plate / Wood / Hammer, Hardness 60, Decay 0.6, Noise 35, Size -14, pan 30, mix -3, level 3.3, delay 0.66, starts at delay, amp 0 0.7 0 0.3
tie Frame > Wires excite 90, own 50
tie Frame > Low strike 85, own 0, threshold -45
tie Wires > Pick ring 40
tie Landing > Wires strike 80, own 100, threshold -36
filter 1: Comb plus, cutoff 310, reso 40, character 45, mix 22
fx Delay: Dark, ms, 1 time 0.09, 1 level 70, 2 time 0.17, 2 level 60, 1 pan -80, 2 pan 80, feedback 18, mix 12
fx Reverb: Plate, size 30, decay 3.5, mix 20
gesture 3: once, key C3, pitch 0:0 0.15:-0.7 0.4:0.4 1:-2
macro Damper: Wires.decay to 0.12, Low.decay to 0.2, Pick.decay to 0.1, Wires.release to 0.05
macro Bent: Wires.Stiffness to 100, Low.Stiffness to 90, Wires.detune to 100
macro Buzz: Wires.Buzz to 100, Low.Buzz to 90
macro Frame: Frame.level by +5, Frame.Size to -20, Frame.Decay to 2, Frame.decay to 2, Landing.level by +5
macro Comb: f1.mix to 100, f1.reso to 85
macro Ghosts: Reverb.mix to 70, Reverb.decay to 12
macro Pick: Pick.level by +7, Pick.drive to 16, Pick.octave to 1, Wires>Pick.amount to 100
macro Flutter: Delay.mix to 60, Delay.feedback to 80
random 2: rate 4.00, smooth 40, seed 227
route random 2 > Frame.fine 7, both
route random 2 > Wires.fine -6, both
route random 2 > Pick.level 3, both
set Bass 48, Sub tune 44, Drop 14, Length 0.9, Punch 85, Epic 58, Scale 4, Clip 30
set Drift 9, Voice spread 14
set Voices 5
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Transient: Full range, attack 3, sustain 2
fx Drive: Tape, amount 4
set OTT 48
)",
R"(Static Fist
An electric blow: a punch and a falling zap, arcs crackling out of it and the air frying behind.
electric, spark, sci-fi, hard
main -6.9
layer Zap: Legion / Zaps, Circuit 70, Dive 85, Tail 40, velocity 85, mix -2, level 6.0, amp 0 0.35 0 0.2
layer Punch: Legion / Bass drum, Attack 70, Brightness 40, Decay 42, octave -1, velocity 85, mix 0, level 4.3, amp 0.001 0.3 0 0.08, to direct
layer Core: Idol / Sync / FM 45, Shape 1 3, Shape 2 2, Level 1 60, Level 2 80, Tune 1 7, Tune 2 0, Sub 60, octave -2, velocity 80, mix -4, level 1.8, amp 0 0.55 0 0.3
layer Arc: Legion / Byte music, Term 1 65, Term 2 40, Formula 72, octave 1, mix -9, level 6.0, delay 0.06, starts at delay, amp 0.01 0.8 0 0.3, to f2
layer Fizz: Legion / Sparks, Scatter 70, Density 85, Filter 90, drive 14, octave 3, velocity 80, mix -9, level 6.0, delay 0.02, starts at delay, amp 0.001 1 0 0.4, to f2
layer Fry: Legion / Tuned noise, Filter 70, Clock 80, Resonance 45, Spread 90, octave 1, mix -14, level -4.8, delay 0.2, starts at delay, amp 0.06 0.9 0 0.3, to effects
tie Zap > Core fm 60, range 11, own 100
tie Fizz > Arc ring 60, rectify 50
env 2: attack 0, decay 0.18, sustain 0, curve 50
route env 2 > Core.Tune 1 to 34
filter 1: Crushed ladder, cutoff 5200, reso 20, character 45
filter 2: Telephone, cutoff 2600, reso 30, character 40, mix 75
set filter routing Parallel
steps 1: rate 1/32, values 1 0.2 0.8 0 1 0.6 0 0.9
route steps 1 > Arc.level -30
route steps 1 > Fry.level -18
fx Drive: Diode, amount 5, mix 60
fx Delay: Crushed, ms, Ping-pong, 1 time 0.12, 1 level 70, feedback 40, mix 15
fx Reverb: Spring, size 12, decay 1.5, mix 12
gesture 1.4: once, key C3
macro Arc: Arc.level by +8, Arc.drive to 12, Arc.decay to 2.5
macro Dive: Zap.Dive to 10, Core.Tune 2 to -24
macro Volts: Zap>Core.amount to 100, Zap>Core.range to 16, Core.Tune 2 to 24, Core.decay to 1
macro Bits: f1.character to 95
macro Spring: Reverb.mix to 65, Reverb.decay to 5
macro Repeat: Delay.mix to 60, Delay.feedback to 85
macro Ground: Core.level by +8, Core.Sub to 100, f1.cutoff to 700, Bass to 80, Length to 1.6
macro Burn: Drive.amount to 32, Drive.output to -8
random 2: rate 4.50, smooth 70, seed 497
route random 2 > Zap.fine 9, both
route random 2 > Core.fine -7, both
route random 2 > Fizz.level 5, both
set Bass 60, Sub tune 44, Drop 24, Length 0.6, Punch 85, Epic 58, Scale 2.5, Clip 40
set Drift 9, Voice spread 12
set Voices 11
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Transient: Full range, attack 3, sustain 2
set OTT 48
)",
R"(Thunder Step
Near thunder: the sky tears, a double clap lands on the earth, then it rolls away. Try Rain.
thunder, storm, sky, huge
main -7.2
layer Tear: Idol, Level 1 0, Noise 100, Colour 0.2, velocity 80, mix -2, level -5.9, amp 0 0.45 0 0.2, to f1
layer Clap: Legion / Snare drum, Noise 90, Shell 20, Decay 45, octave -1, Grit 25, velocity 90, mix -2, level -2.8, amp 0 0.35 0 0.2
layer Echo clap: Legion / Snare drum, Noise 100, Shell 10, Decay 35, pan -35, mix -7, level -5.1, delay 0.14, starts at delay, amp 0 0.3 0 0.2
layer Earth: Legion / Bass drum, Attack 10, Brightness 20, Decay 90, octave -3, semitone 5, key follow 40, velocity 80, mix -1, level 6.0, amp 0.001 2.5 0 1, to direct
layer Roll: Legion / Wandering wave, Points 85, Height walk 90, Time walk 80, octave -4, mix -3, level 4.2, delay 0.14, starts at delay, amp 0.3 3.6 0 1.5, to f1
layer Far off: Legion / Falling grains, Scatter 60, Grains 65, Direction 10, octave -2, Spread 90, mix -7, level -6.5, delay 0.7, starts at delay, amp 0.5 3 0 1, to effects
tie Clap > Roll duck 60, threshold -34, release 700
tie Tear > Earth fm 30, range 4, tone 800
random 1: rate 7, smooth 60
route random 1 > Roll.level -22
route random 1 > Far off.level -18
route random 1 > Roll.pan 45, both
filter 1: OTA low-pass 12, cutoff 6500, drive 5
env 2: attack 0.02, decay 2.5, sustain 0, curve 40
route env 2 > f1.cutoff -45, offset -100
fx Delay: Dark, ms, 1 time 0.7, 1 level 60, 2 time 1.1, 2 level 45, 3 time 1.7, 3 level 35, 1 pan -70, 2 pan 60, feedback 15, mix 18
fx Reverb: Cave, size 80, decay 4.5, high decay 0.3, low decay 1.4, mix 22
gesture 4.5: once, key C3
macro Near: Clap.level by +6, Clap.drive to 18, Clap.Grit to 100, Tear.level by +4
macro Roll: Roll.level by +6, Far off.level by +7
macro Far: Delay.high cut to 500, Clap.level by -19, Echo clap.level by -19, Tear.level by -12
macro Rain: Tear.decay to 5, Tear.Colour to 2.5, Tear.level by +5
macro Valley: Delay.mix to 60, Delay.feedback to 60
macro Sky: Reverb.mix to 65, Reverb.decay to 18, Scale to 12
macro Quake: Earth.level by +8, Tear>Earth.amount to 100, Bass to 70, Sub tune to 28, Length to 6
macro Brief: Roll.decay to 0.4, Tear.decay to 0.15, Earth.decay to 0.4, Far off.decay to 0.2, Length to 0.5, Tail to 0
random 2: rate 5.00, smooth 64, seed 819
route random 2 > Clap.fine 5, both
route random 2 > Tear.fine -7, both
route random 2 > Earth.level 3, both
set Bass 60, Sub tune 34, Drop 10, Length 3.5, Punch 85, Epic 74, Scale 9, Clip 35
set Drift 9, Voice spread 14
set Voices 7
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Transient: Full range, attack 3, sustain 2
fx Drive: Tape, amount 4
set OTT 48
)",
R"(Choir Slam
A wall of voices cut by a war drum and left in the vault. Try fifths, and Vowel by hand.
voices, dark, ritual, tonal
main -5.7
layer Drum: Iron / Drum / Skin / Mallet, Hardness 60, Contact 2, Decay 1, Size -9, Noise 25, velocity 80, mix -1, level 2.0, amp 0 1 0 0.5
layer Punch: Legion / Bass drum, Attack 55, Brightness 35, Decay 62, octave -2, velocity 80, mix 0, level 0.1, amp 0.001 0.6 0 0.1, to direct
layer Men: Choir / Bass / Hard / Chant / from A / to U, Count 8, Scatter 26, Timing 15, Tension 85, octave -1, mix -2, level 1.7, amp 0.002 1.4 0 0.6, to f1
layer Women: Choir / Alto / Hard / from E / to A, Count 5, Scatter 18, Air 45, Timing 10, mix -7, level -3.6, amp 0.002 1.0 0 0.5, to f1
layer Breath: Legion / Snare drum, Noise 95, Shell 55, Decay 60, mix -12, level -10.1, amp 0 0.4 0 0.2
layer Ghost: Choir / High / Breath / from O / to U, Count 4, Air 80, Glide 700, mix -13, level -10.9, delay 0.5, starts at delay, amp 0.4 1.8 0 0.8, to effects
layer Horns: Legion / War horns, Section 10, Blow 80, Growl 65, mix -4, level -0.2, octave -1, velocity 80, amp 0.002 1.6 0 0.6, to f1
layer War drum: Legion / Forged blow, Material 93, Size 88, Ring 45, mix -1, level 2.0, octave -1, velocity 80, amp 0.001 1.4 0 0.5
tie Breath > Men vocode 30, bands 28
tie Drum > Men duck 40, threshold -30, release 120
tie Drum > Women strike 70, own 100
tie Men > Women ring 25, bias 60
env 2: attack 0, decay 0.8, sustain 0
route env 2 > Men.Vowel to 100
route env 2 > Women.Vowel to 80
filter 1: Vowel Ee to Oo, cutoff 1100, reso 25, mix 25
fx Compressor: threshold -22, ratio 4, attack 12, release 110, makeup 4
fx Afterimage: fade 4, smear 55, focus -44, mix 25
fx Reverb: Hall, size 65, decay 4.5, mix 24
gesture 2.2: once, key C3, pitch 0:2 0.05:0 0.6:0 1:-1
macro Vowel: f1.cutoff to 3500, f1.mix to 100
macro Crowd: Women.level by +9, Women.Scatter to 50, Men.Scatter to 50
macro Drum: Drum.level by +5, Drum.Size to -18, Punch.level by +4, Bass to 55
macro Whisper: Breath>Men.amount to 100, Women.Air to 100, Breath.level by +8
macro Image: Afterimage.mix to 90, Afterimage.fade to 12
macro Vault: Reverb.mix to 65, Reverb.decay to 13, Ghost.level by +8
macro Throat: Men.Throat to -11, Women.Throat to -10
macro Cut: Men.decay to 0.15, Women.decay to 0.12, Ghost.level by -30, Tail to 0
random 2: rate 6.00, smooth 46, seed 272
route random 2 > Drum.fine 6, both
route random 2 > Men.fine -8, both
route random 2 > Breath.level 3, both
set Bass 48, Sub tune 40, Drop 14, Length 1.6, Punch 85, Epic 68, Scale 7, Clip 30
set Drift 11, Voice spread 9
set Voices 5
fx Transient: Full range, attack 3, sustain 2
fx Drive: Tape, amount 4
fx Delay: Stones: Into The Pit, mix 10
set OTT 48
)",
R"(Coffin Lid
The lid slams on a box of air, rebounds, then nails complain and dirt trickles. Try Nails.
wood, box, close, horror
main -0.1
layer Lid: Iron / Plate / Wood / Hand, Hardness 40, Contact 2.5, Decay 0.25, Damping 55, Size -8, Noise 15, velocity 80, mix 0, level 6.0, amp 0 0.4 0 0.25
layer Hollow: Legion / Bass drum, Attack 30, Brightness 25, Decay 35, octave -1, velocity 80, mix -2, level -3.1, amp 0.001 0.3 0 0.08, to direct
layer Air: Breath / Flute, Pressure 0.5, Hiss 60, Chiff 80, octave -2, mix -9, level -7.3, amp 0.003 0.35 0 0.25
layer Knock: Legion / Struck body, Material 12, Brightness 30, Damping 75, octave -1, mix -5, level 1.7, delay 0.14, starts at delay, amp 0 0.4 0 0.2
layer Nails: Strings / Bowed / Steel, Speed 9, Force 88, Rosin 90, Place 5, Buzz 20, octave 1, mix -13, level -9.7, delay 0.34, starts at delay, amp 0.08 0.4 0 0.2
layer Soil: Legion / Shakers, Object 70, Shake 45, Decay 70, Spread 90, mix -15, level -3.6, delay 0.42, starts at delay, amp 0.08 0.8 0 0.3, to effects
tie Lid > Air excite 80, own 30
tie Air > Lid vocode 30, bands 12, formant -4
tie Nails > Knock excite 60, tone 5000
filter 1: Pipe, cutoff 160, reso 55, character 10, mix 40
fx EQ: Low shelf 90 3 0.7, Bell 380 3 1.5, High shelf 7000 -4 0.7
fx Reverb: Room, size 9, decay 0.55, mix 13
lfo 1: Triangle, rate 6, rise 0.2
route lfo 1 > Nails.Speed 14, both
gesture 1.4: once, key C3, pitch 0:0 0.2:0 0.7:2 1:-1
macro Nails: Nails.level by +9, Nails.decay to 1.2
macro Coffin: f1.reso to 90, f1.mix to 95
macro Earth: EQ.3 gain to -18, EQ.1 gain to 12, Lid.Hardness to 10, Soil.level by +8
macro Crypt: Reverb.mix to 60, Reverb.size to 45, Reverb.decay to 4
macro Second: Knock.level by +6, Knock.drive to 12, Knock.decay to 1.2, Knock.Damping to 45
macro Breath: Air.level by +7, Air.decay to 0.9
macro Child: Lid.Size to 8, Knock.octave to 1, f1.cutoff to 500, Bass to 0
macro Rattle: Knock.Damping to 10, Knock.decay to 1.5
random 2: rate 4.75, smooth 53, seed 963
route random 2 > Lid.fine 8, both
route random 2 > Air.fine -6, both
route random 2 > Knock.level 4, both
set Bass 48, Sub tune 44, Drop 12, Length 0.45, Punch 85, Epic 58, Scale 1.5, Clip 30
set Drift 11, Voice spread 10
set Voices 8
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Transient: Full range, attack 3, sustain 2
fx Drive: Tape, amount 4
set OTT 48
)",
R"(Pressure Burst
A valve lets go: a chest thump, a white jet of air, a late whistle and spitting drops. Try Jet.
air, steam, valve, industrial
main -0.4
layer Pop: Iron / Drum / Steel / Stick, Hardness 80, Contact 0.6, Decay 0.3, Noise 70, Size -5, velocity 85, mix -2, level 6.0, amp 0 0.3 0 0.2
layer Chest: Legion / Folded sine, Curve 30, Fold 10, Lean 40, octave -3, semitone 7, velocity 80, mix 0, level -8.7, amp 0.001 0.45 0 0.2, to direct
layer Jet: Legion / Tuned noise, Filter 40, Clock 88, Resonance 15, octave 1, Spread 60, mix -3, level -0.1, delay 0.02, starts at delay, amp 0.004 1.3 0 0.4
layer Whistle: Breath / Flute / Overblow 2, Pressure 1.1, Hiss 70, octave 1, mix -12, level -16.3, delay 0.14, starts at delay, amp 0.08 0.8 0 0.3
layer Spit: Legion / Droplets, Scatter 80, Density 55, Chord 20, octave 1, mix -15, level -17.4, delay 0.55, starts at delay, amp 0.05 0.9 0 0.3, to effects
tie Jet > Whistle excite 90, own 100
tie Pop > Jet duck 50, threshold -30, release 60
tie Chest > Pop fm 50
filter 1: State low to high, cutoff 900, reso 25, character 35
env 2: attack 0.02, decay 1, sustain 0, curve 20
route env 2 > f1.character 55
route env 2 > f1.cutoff to 4200
fx Chorus: Flanger, rate 0.3, depth 3, delay 2, feedback 55, mix 24
fx Compressor: threshold -20, ratio 3, attack 8, release 90, makeup 2
fx Transient: Full range, attack 0, sustain 4
fx Reverb: Room, size 26, decay 1.2, mix 14
gesture 1.6: once, key C3, pitch 0:5 0.08:0 1:-9
macro Jet: Jet.level by +3, Jet.decay to 2.5, Jet.Spread to 100
macro Whistle: Whistle.level by +8, Whistle.decay to 2, Whistle.Growl to 60
macro Thump: Chest.level by +1, Chest.decay to 0.9, Bass to 28, Length to 1.2
macro Flange: Chorus.mix to 80, Chorus.feedback to 90
macro Choke: Jet.decay to 0.08, Whistle.decay to 0.08, Spit.level by -30
macro Pipe: Jet.Resonance to 85, Jet.Filter to 20
macro Tunnel: Reverb.mix to 60, Reverb.decay to 5
macro Dark: Jet.High cut to 900, Whistle.level by -14
random 2: rate 5, smooth 50, seed 41
route random 2 > Pop.fine 20, both
route random 2 > Jet.level 2, both
set Bass 48, Sub tune 44, Drop 18, Length 0.5, Punch 85, Epic 58, Scale 2, Clip 35
set Drift 11, Voice spread 14
set Voices 7
fx Drive: Tape, amount 4
set OTT 48
)",
R"(Iron Gate
Bars slam shut on stone, bounce once, and the chain swings down after them. Try Chain and Heavy.
metal, gate, chain, prison
main -5.0
layer Bars: Legion / Scrap metal, Object 55, Hardness 62, Damping 30, octave -1, Spread 40, velocity 85, mix -1, level 3.5, amp 0 1.6 0 0.8
layer Post: Iron / Bar / Armour / Hammer / Rings on / Side 7, Hardness 75, Decay 2.5, Size -11, Couple 70, velocity 80, mix -3, level 2.9, amp 0 2 0 1
layer Sill: Legion / Bass drum, Attack 45, Brightness 30, Decay 48, octave -2, velocity 80, mix 0, level 5.5, amp 0.001 0.45 0 0.1, to direct
layer Bounce: Legion / Scrap metal, Object 55, Hardness 55, Damping 50, octave -1, semitone 1, mix -9, level -4.6, delay 0.21, starts at delay, amp 0 0.5 0 0.2
layer Chain: Legion / Shakers, Object 25, Shake 65, Decay 70, mix -7, level 6.0, delay 0.26, starts at delay, amp 0.02 1.1 0 0.5
layer Links: Legion / Hi-hat, Noise 20, Brightness 60, Decay 25, mix -11, level -2.3, delay 0.26, starts at delay, amp 0 1.2 0 0.4
tie Chain > Links strike 90, own 0, threshold -40, hold 55, before 15
tie Chain > Bars excite 65, colour 5, tone 8000
tie Post > Links ring 65
random 1: rate 14
route random 1 > Links.semitone 60, both
route random 1 > Links.pan 50, both
filter 1: State high-pass, cutoff 60
filter 2: Comb minus, cutoff 520, reso 35, character 50, mix 28
fx Transient: Full range, attack 3, sustain 3
fx Reverb: Cave, size 40, decay 2.8, mix 18
gesture 2.2: once, key C3
macro Chain: Chain.level by +7, Chain.drive to 14, Links.level by +10
macro Gaol: Reverb.mix to 60, Reverb.decay to 8
macro Heavy: Bars.octave to -2, Post.Size to -21, Sill.level by +4, Bass to 55, Length to 2.5
macro Damped: Bars.Damping to 90, Post.Damping to 85, Bars.decay to 0.25, Post.decay to 0.2
macro Teeth: f2.mix to 100, f2.reso to 88
macro Swing: Chain.decay to 3, Links.decay to 3, Chain.Decay to 100
macro Bright: Bars.Hardness to 100, f1.cutoff to 900
macro Rust: Post>Links.amount to 100, Bars.Grit to 85
random 2: rate 4.50, smooth 69, seed 290
route random 2 > Bars.fine 6, both
route random 2 > Post.fine -8, both
set Bass 54, Sub tune 44, Drop 12, Length 1.2, Punch 85, Epic 58, Scale 4, Clip 30
set Drift 10, Voice spread 12
set Voices 10
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Drive: Tape, amount 4
set OTT 48
)",
R"(Dust Hammer
A short, tight, deep hit for cuts and logos, with a puff of dust. Try pairs an octave apart.
tight, tool, clean, short
main -5.0
layer Click: Legion / Two-tone FM, Ratio 82, Depth 70, Feedback 60, octave 2, mix -6, level 6.0, amp 0 0.02 0 0.02
layer Drum: Legion / Bass drum, Attack 85, Brightness 55, Decay 36, velocity 85, octave -1, mix 0, level 3.2, amp 0 0.35 0 0.2
layer Felt: Flame / Algorithm 5 / Waves Sine Half Sine Sine, Level 1 100, Level 2 60, Ratio 2 1.41, Level 3 40, Level 4 50, Ratio 3 0.5, Ratio 4 2.76, Depth 45, octave -1, mix -6, level 3.2, amp 0 0.22 0 0.15
layer Puff: Legion / Cymbal, Colour 30, Tone 25, Spread 70, High cut 4500, mix -12, level 6.0, delay 0.02, starts at delay, amp 0.03 0.35 0 0.25
layer Underweight: Legion / Bass drum, Attack 45, Brightness 25, Decay 60, octave -2, level -9, amp 0.001 0.8 0 0.3, to direct
tie Drum > Felt fm 40, range 7
tie Drum > Puff duck 60, threshold -22, slope 4, release 60
filter 1: Ladder high-pass, cutoff 35, reso 20
fx Drive: Tape, amount 5
fx Transient: Full range, attack 4, sustain -3, Soft clip
fx Reverb: Plate, size 10, decay 0.7, mix 11
gesture 0.7: once, key C3, pitch 0:7 0.05:0 1:0
macro Dust: Puff.level by +7, Puff.decay to 1.8, Drum>Puff.amount to 0
macro Knock: Drum>Felt.amount to 100, Felt.level by +9
macro Long: Drum.Decay to 75, Drum.decay to 1.4, Length to 1.4
macro Thin: f1.cutoff to 320, Bass to 0
macro Click: Click.level by +6, Click.drive to 18, Click.decay to 0.06
macro Warm: Drive.amount to 26, Drive.tone to 2000, Drive.output to -7
macro Plate: Reverb.mix to 55, Reverb.decay to 3
macro Loose: Transient.sustain to 12, Drum.Attack to 20
random 2: rate 4.50, smooth 42, seed 990
route random 2 > Click.fine 8, both
route random 2 > Drum.fine -9, both
route random 2 > Puff.level 3, both
set Bass 60, Sub tune 44, Drop 20, Length 0.35, Punch 85, Epic 58, Scale 1.2, Clip 45
set Drift 9, Voice spread 12
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Delay: Stones: Cavern Collapse, mix 10
set OTT 48
)",
R"(Gate of the Deep
An iron portcullis drops into stone and the floor answers under it. Low keys for the largest one.
metal, gate, heavy, low
main -5.0
layer Bars: Iron / Bar / Steel / Hammer / Rings on, Hardness 75, Decay 2.2, Damping 30, Size -8, mix -3, level -1.1, amp 0 1.6 0 0.8
layer Frame: Iron / Plate / Armour / Hammer, Hardness 60, Decay 2.8, Damping 40, Size -12, mix 0, level 2.0, amp 0 2 0 1
layer Floor: Legion / Bass drum, Attack 45, Brightness 25, Decay 68, octave -2, mix 1, level 1.7, amp 0.001 0.9 0 0.2, to direct
layer Chips: Legion / Falling grains, Scatter 75, Grains 70, Direction 80, mix -11, level -8.5, delay 0.12, starts at delay, amp 0.02 0.8 0 0.2, to effects
filter 1: State low-pass, cutoff 8000, reso 6
fx Drive: Tape, amount 4
fx Reverb: Cave, size 40, decay 3, mix 20
random 1: rate 2.7, smooth 57, seed 401
route random 1 > Bars.fine 8, both
route random 1 > Frame.level 6, both
route velocity > f1.cutoff 14
gesture 2: once, key C3
macro Weight: Floor.level by 5, Frame.Size to -18
macro Clang: Bars.level by 6, Bars.Damping to 8, Bars.Decay to 6
macro Grit: Chips.level by 9, Chips.decay to 2
macro Slam: Frame.Hardness to 100, Bars.Hardness to 100
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Muffle: f1.cutoff to 420
macro Heat: Drive.amount to 25, Drive.output to -6
macro Stretch: Bars.decay to 4.8, Frame.decay to 6.0
set Epic 58, Tail 45, Scale 4.8, Clip 35
set Bass 62, Sub tune 39, Drop 11, Length 0.97, Punch 85
set Drift 10, Voice spread 9
set Voices 7
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Transient: Full range, attack 3, sustain 2
set OTT 48
)",
R"(Titan Fist
One blunt blow, mostly chest: a dull slap over a long falling sub.
punch, sub, blunt, cinematic
main -7.7
layer Slap: Legion / Hand drum, Skin 40, Hit 80, Damping 80, semitone -7, mix -4, level 0.8, amp 0 0.14 0 0.06
layer Body: Legion / Bass drum, Attack 55, Brightness 30, Decay 55, octave -1, mix 0, level 2.0, amp 0 0.6 0 0.15, to direct
layer Deep: Idol, Shape 1 0, Level 1 100, octave -2, semitone -2, mix 0, level 0.5, amp 0.004 1.3 0 0.25, to direct
layer Cloth: Idol, Level 1 0, Noise 100, Colour 0.3, mix -13, level -10.9, amp 0.002 0.22 0 0.08, to effects
env 2: attack 0, decay 0.14, sustain 0
route env 2 > Deep.Tune 1 to 14
fx Transient: Full range, attack 4
fx Reverb: Room, size 18, decay 0.9, mix 12
filter 1: State low-pass, cutoff 16000
fx Drive: Tape, amount 2
random 1: rate 4.2, smooth 36, seed 402
route random 1 > Slap.fine 8, both
route random 1 > Body.level 6, both
route velocity > f1.cutoff 16
gesture 2: once, key C3
macro Sink: Deep.decay to 2.6, Deep.semitone to -7
macro Smack: Slap.level by 9, Slap.Hit to 100
macro Rag: Cloth.level by 10, Cloth.decay to 0.7
macro Short: Deep.decay to 0.35, Body.decay to 0.25
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Muffle: f1.cutoff to 427
macro Heat: Drive.amount to 22, Drive.output to -6
macro Stretch: Slap.decay to 0.6, Body.decay to 1.8
set Epic 58, Tail 38, Scale 3.2, Clip 35
set Bass 53, Sub tune 34, Drop 22, Length 0.69, Punch 85
set Drift 8, Voice spread 10
set Voices 7
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set OTT 48
)",
R"(Mountain Crack
Rock splits with a dry report, then slabs of it settle. Play low and let it fall.
rock, stone, crack, debris
main -2.7
layer Split: Legion / Snare drum, Noise 90, Shell 30, Decay 10, mix -2, level -0.1, amp 0 0.09 0 0.03
layer Slab: Iron / Plate / Stone / Hammer / Rings on, Hardness 80, Decay 1.1, Damping 55, Size -14, mix 0, level 2.0, amp 0 0.9 0 0.4, to f1
layer Under: Legion / Bass drum, Attack 40, Brightness 20, Decay 60, octave -2, mix -1, level -0.4, delay 0.02, starts at delay, amp 0.001 0.8 0 0.2, to direct
layer Scree: Legion / Scrap metal, Object 10, Hardness 40, Damping 90, octave -1, mix -8, level -5.8, delay 0.2, starts at delay, amp 0.04 1.3 0 0.3, to effects
layer Pebbles: Legion / Droplets, Scatter 95, Density 70, Chord 60, mix -13, level -10.8, delay 0.45, starts at delay, amp 0.02 1 0 0.3, Low cut 800, to effects
filter 1: State low-pass, cutoff 6000, reso 8
fx Reverb: Hall, size 44, decay 2.6, high decay 0.4, mix 18
fx Drive: Tape, amount 2
random 1: rate 1.5, smooth 51, seed 403
route random 1 > Split.fine 8, both
route random 1 > Slab.level 6, both
route velocity > f1.cutoff 10
gesture 2: once, key C3
macro Slide: Scree.decay to 3, Scree.level by 7
macro Weight: Under.level by 5, Slab.Size to -20
macro Snap: Split.level by 7
macro Dust: Pebbles.level by 9, Pebbles.decay to 2.5
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Muffle: f1.cutoff to 302
macro Heat: Drive.amount to 22, Drive.output to -6
macro Stretch: Split.decay to 0.6, Slab.decay to 2.7
set Epic 58, Tail 36, Scale 4.6, Clip 35
set Bass 62, Sub tune 41, Drop 16, Length 0.55, Punch 85
set Drift 10, Voice spread 10
set Voices 6
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Transient: Full range, attack 3, sustain 2
set OTT 48
)",
R"(Drum of Judgement
A war drum the height of a door, struck once. Velocity tightens the skin.
drum, war, boom, hall
main -2.5
layer Skin: Iron / Drum / Skin / Mallet, Hardness 30, Contact 5, Decay 1.6, Damping 35, Size -16, mix 0, level 2.0, amp 0 1.6 0 0.8
layer Boom: Legion / Bass drum, Attack 30, Brightness 30, Decay 70, octave -1, mix -1, level -2.8, amp 0.001 1 0 0.2, to direct
layer Rim: Iron / Bar / Wood / Mallet, Hardness 85, Decay 0.12, Damping 70, semitone -5, mix -11, level -9.7, amp 0 0.12 0 0.05
layer Shell: Legion / Hand drum, Skin 20, Hit 50, Damping 40, octave -1, mix -8, level -7.4, amp 0 0.7 0 0.3
route velocity > Skin.Hardness 25
route velocity > Skin.Stretch 8
fx Compressor: threshold -22, ratio 3, attack 14, release 160, makeup 4
fx Reverb: Hall, size 55, decay 3, mix 22
filter 1: State low-pass, cutoff 16000
fx Drive: Tape, amount 2
random 1: rate 0.8, smooth 55, seed 404
route random 1 > Skin.fine 8, both
route random 1 > Boom.level 6, both
gesture 2: once, key C3
macro Larger: Skin.Size to -24, Boom.octave to -2
macro Snare: Rim.level by 10, Rim.decay to 0.4
macro Roar: Skin.Noise to 60, Shell.level by 7
macro Damped: Skin.Damping to 90, Boom.decay to 0.3
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Muffle: f1.cutoff to 221
macro Heat: Drive.amount to 26, Drive.output to -6
macro Stretch: Skin.decay to 4.8, Boom.decay to 3.0
set Epic 58, Tail 24, Scale 3.2, Clip 35
set Bass 50, Sub tune 34, Drop 24, Length 0.79, Punch 85
set Drift 7, Voice spread 16
set Voices 6
fx Transient: Full range, attack 3, sustain 2
fx Delay: Stones: Debris Field, mix 10
set OTT 48
)",
R"(Meteor Fall
A short shriek of air and then the ground takes it. The hit lands half a second in.
meteor, fall, explosion, sci-fi
main -2.9
layer Fall: Idol, Level 1 0, Noise 100, Colour 1.3, mix -8, level -8.4, amp 0.45 0.05 0 0.05, curve 60, to f2
layer Whine: Idol, Shape 1 0, Level 1 80, octave 1, mix -13, level -13.4, amp 0.45 0.05 0 0.05, curve 40
layer Blast: Legion / Spring web, Structure 30, Path 70, Fold 60, octave -2, mix -3, level -3.0, delay 0.5, starts at delay, amp 0 1.5 0 0.5, drive 8
layer Crater: Legion / Bass drum, Attack 50, Brightness 30, Decay 75, octave -2, mix 2, level 2.0, delay 0.5, starts at delay, amp 0.001 1.4 0 0.3, to direct
layer Fire: Noise / Colours, Colour 25, Grain 55, Movement 60, High cut 5000, mix -10, level -14.1, delay 0.52, starts at delay, amp 0.01 1.8 0 0.5, to effects
env 2: attack 0.5, decay 0.02, sustain 0
route env 2 > Whine.fine -90
route env 2 > f2.cutoff 40
filter 2: State low-pass, cutoff 700, reso 30
fx Drive: Transformer, amount 7
fx Reverb: Cave, size 50, decay 3.5, mix 18
gesture 2.8: once, key C3
filter 1: State low-pass, cutoff 16000
random 1: rate 0.6, smooth 59, seed 405
route random 1 > Fall.fine 8, both
route random 1 > Whine.level 6, both
route velocity > f1.cutoff 11
macro Crater: Crater.level by 5, Blast.drive to 18
macro Embers: Fire.level by 9, Fire.decay to 4
macro Scream: Whine.level by 9, Fall.level by 6
macro Stone: Blast.Structure to 80, Blast.Path to 20
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Muffle: f1.cutoff to 270
macro Heat: Drive.amount to 24, Drive.output to -6
macro Stretch: Fall.decay to 0.6, Whine.decay to 0.6
set Epic 58, Tail 36, Scale 2.6, Clip 35
set Bass 60, Sub tune 34, Drop 16, Length 0.72, Punch 85
set Drift 11, Voice spread 12
set Voices 8
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Transient: Full range, attack 3, sustain 2
set OTT 48
)",
R"(Cathedral Anvil
A smith's last stroke in an empty nave; the ring hangs on long after.
anvil, ring, metal, sacred
main -3.7
layer Face: Iron / Bar / Steel / Hammer / Rings on, Hardness 100, Contact 0.2, Decay 6, Damping 8, Stretch 6, mix 0, level 2.0, amp 0 3 0 2
layer Horn: Iron / Bell / Bronze / Hammer / Rings on, Hardness 90, Decay 3, Damping 20, semitone 7, mix -9, level -6.1, amp 0 2 0 1.5
layer Block: Legion / Bass drum, Attack 60, Brightness 40, Decay 35, octave -1, mix -3, level -1.1, amp 0.001 0.35 0 0.1, to direct
layer Spark: Legion / Sparks, Scatter 70, Density 55, Filter 90, octave 2, mix -15, level -10.7, delay 0.02, starts at delay, amp 0.001 0.35 0 0.1, Low cut 2000
fx Reverb: Hall, size 75, decay 6, high decay 0.6, mix 30
gesture 3.5: once, key C3
filter 1: State low-pass, cutoff 16000
fx Drive: Tape, amount 2
random 1: rate 2.3, smooth 56, seed 406
route random 1 > Face.fine 8, both
route random 1 > Horn.level 6, both
route velocity > f1.cutoff 16
macro Ring: Face.Decay to 14, Face.decay to 8
macro Dull: Face.Hardness to 30, Face.Damping to 60
macro Sparks: Spark.level by 10, Spark.decay to 1.2
macro Block: Block.level by 6, Block.octave to -2
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Muffle: f1.cutoff to 374
macro Heat: Drive.amount to 19, Drive.output to -6
macro Stretch: Face.decay to 9.0, Horn.decay to 6.0
set Epic 58, Tail 24, Scale 4.9, Clip 35
set Bass 59, Sub tune 36, Drop 11, Length 0.66, Punch 85
set Drift 12, Voice spread 14
set Voices 10
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Transient: Full range, attack 3, sustain 2
set OTT 48
)",
R"(Wall Breach
A ram goes through timber and masonry at once.
wood, stone, breach, siege
main -1.4
layer Beam: Iron / Plate / Wood / Hammer, Hardness 75, Decay 0.5, Damping 55, Size -13, mix 0, level 1.9, amp 0 0.5 0 0.2
layer Brick: Iron / Plate / Stone / Stick, Hardness 90, Decay 0.25, Damping 70, semitone -5, mix -3, level -0.3, delay 0.015, starts at delay, amp 0 0.25 0 0.1
layer Ram: Legion / Bass drum, Attack 55, Brightness 35, Decay 58, octave -2, mix 1, level 2.0, amp 0.001 0.7 0 0.15, to direct
layer Splinters: Iron / Bar / Wood / Mallet, Hardness 95, Decay 0.08, Noise 50, octave 1, mix -9, level -6.4, delay 0.08, starts at delay, amp 0 0.1 0 0.05
layer Rubble: Legion / Shakers, Object 85, Shake 80, Decay 80, octave -1, mix -8, level -5.3, delay 0.14, starts at delay, amp 0.03 1.4 0 0.3, to effects
filter 1: State low-pass, cutoff 6500, reso 10
fx Drive: Tape, amount 6
fx Compressor: threshold -22, ratio 4, attack 8, release 120, makeup 4
fx Reverb: Room, size 30, decay 1.4, mix 16
random 1: rate 3.4, smooth 36, seed 407
route random 1 > Beam.fine 8, both
route random 1 > Brick.level 6, both
route velocity > f1.cutoff 14
gesture 2: once, key C3
macro Timber: Beam.Decay to 1.4, Splinters.level by 8
macro Masonry: Brick.level by 7, Rubble.level by 6
macro Aftermath: Rubble.decay to 3.5
macro Ram: Ram.level by 5, Beam.Size to -20
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Muffle: f1.cutoff to 427
macro Heat: Drive.amount to 23, Drive.output to -6
macro Stretch: Beam.decay to 1.5, Brick.decay to 0.8
set Epic 58, Tail 36, Scale 3.5, Clip 35
set Bass 49, Sub tune 42, Drop 19, Length 0.66, Punch 85
set Drift 14, Voice spread 9
set Voices 6
fx Transient: Full range, attack 3, sustain 2
set OTT 48
)",
R"(Ice Shelf
A sheet of ice gives way: a glassy tear, a deep knock and the pieces ringing.
ice, glass, frost, break
main -4.2
layer Tear: Iron / Plate / Glass / Stick, Hardness 95, Decay 0.4, Damping 30, Stretch 25, mix -3, level -1.0, amp 0 0.3 0 0.15
layer Knock: Iron / Drum / Stone / Mallet, Hardness 30, Decay 0.6, Damping 50, Size -16, mix 0, level 2.0, amp 0 0.6 0 0.3
layer Low: Legion / Bass drum, Attack 25, Brightness 20, Decay 60, octave -2, mix -2, level -0.6, amp 0.001 0.7 0 0.2, to direct
layer Chime: Codex / Glass Rim / Spectral, Frame 40, Jitter 25, octave 2, mix -11, level -8.9, delay 0.1, amp 0.01 1.4 0 0.8, to effects
layer Fragments: Legion / Droplets, Scatter 80, Density 75, Chord 90, octave 2, mix -9, level -6.9, delay 0.06, starts at delay, amp 0.002 0.9 0 0.3, to effects
fx Reverb: Plate, size 40, decay 2.8, mix 22
filter 1: State low-pass, cutoff 16000
fx Drive: Tape, amount 2
random 1: rate 4.1, smooth 58, seed 408
route random 1 > Tear.fine 8, both
route random 1 > Knock.level 6, both
route velocity > f1.cutoff 14
gesture 2: once, key C3
macro Shiver: Chime.level by 9, Chime.decay to 3
macro Deeper: Knock.Size to -22, Low.level by 5
macro Shatter: Fragments.level by 8, Fragments.decay to 2
macro Tear: Tear.Decay to 1.5, Tear.decay to 1
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Muffle: f1.cutoff to 341
macro Heat: Drive.amount to 19, Drive.output to -6
macro Stretch: Tear.decay to 0.9, Knock.decay to 1.8
set Epic 58, Tail 37, Scale 4.3, Clip 35
set Bass 62, Sub tune 37, Drop 19, Length 0.79, Punch 85
set Drift 10, Voice spread 12
set Voices 7
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Transient: Full range, attack 3, sustain 2
fx Delay: Stones: Stair Boulder, mix 10
set OTT 48
)",
R"(Body Blow
A tight, meaty hit for close fighting. Three velocities, three weights.
punch, flesh, fight, game
main -1.4
layer Thwack: Idol, Level 1 0, Noise 100, Colour 0.8, mix -6, level -5.6, amp 0 0.06 0 0.03
layer Meat: Legion / Hand drum, Skin 60, Hit 70, Damping 85, octave -1, mix -1, level 2.0, amp 0 0.18 0 0.06
layer Gut: Legion / Bass drum, Attack 50, Brightness 35, Decay 38, octave -1, mix 0, level 0.6, amp 0.001 0.25 0 0.06, to direct
layer Bone: Iron / Bar / Bone / Stick, Hardness 85, Decay 0.05, Damping 80, mix -12, level -7.9, delay 0.012, starts at delay, amp 0 0.06 0 0.03
filter 1: State low-pass, cutoff 3200, reso 10
route velocity > f1.cutoff 30
route velocity > Gut.level 12
fx Drive: Tube, amount 8
fx Transient: Full range, attack 5, sustain -4
gesture 0.6: once, key C3
fx Reverb: Room, size 24, decay 1.0, mix 7
random 1: rate 2.9, smooth 56, seed 409
route random 1 > Thwack.fine 8, both
route random 1 > Meat.level 6, both
macro Crunch: Bone.level by 11
macro Heavy: Gut.octave to -2, Gut.decay to 0.5
macro Wet: Meat.Damping to 30, Thwack.decay to 0.18
macro Crisp: f1.cutoff to 12000
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Heat: Drive.amount to 19, Drive.output to -6
macro Stretch: Thwack.decay to 0.6, Meat.decay to 0.6
macro Detune: Thwack.fine to 35, Meat.fine to -30
set Epic 58, Tail 22, Scale 3.6, Clip 35
set Bass 48, Sub tune 41, Drop 14, Length 0.49, Punch 85
set Drift 8, Voice spread 16
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set OTT 48
)",
R"(Crypt Knock
Something heavy strikes the lid from below, twice.
knock, crypt, horror, wood
main -0.5
layer First: Iron / Plate / Wood / Hammer / Rings on, Hardness 40, Decay 0.9, Damping 55, Size -18, mix 0, level 0.8, amp 0 0.5 0 0.2
layer Second: Iron / Plate / Wood / Hammer / Rings on, Hardness 55, Decay 1.2, Damping 45, Size -18, mix 1, level 2.0, delay 0.42, starts at delay, amp 0 0.8 0 0.4
layer Thump: Legion / Bass drum, Attack 25, Brightness 20, Decay 45, octave -2, mix -2, level -1.0, delay 0.42, starts at delay, amp 0.001 0.6 0 0.2, to direct
layer Under: Legion / Bass drum, Attack 25, Brightness 20, Decay 35, octave -2, semitone 3, mix -5, level -5.0, amp 0.001 0.4 0 0.15, to direct
layer Dirt: Legion / Shakers, Object 70, Shake 40, Decay 55, mix -15, level -14.0, delay 0.45, starts at delay, amp 0.03 0.7 0 0.2, to effects
filter 1: State low-pass, cutoff 2400, reso 14
fx Reverb: Cave, size 25, decay 2, mix 24
fx Drive: Tape, amount 2
random 1: rate 1.1, smooth 49, seed 410
route random 1 > First.fine 8, both
route random 1 > Second.level 6, both
route velocity > f1.cutoff 10
gesture 2: once, key C3
macro Louder: f1.cutoff to 7000, First.Hardness to 90
macro Coffin: First.Size to -24, Second.Size to -24
macro Dirt: Dirt.level by 11
macro Hollow: First.Damping to 15, Second.Damping to 15
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Heat: Drive.amount to 23, Drive.output to -6
macro Stretch: First.decay to 1.5, Second.decay to 2.4
macro Detune: First.fine to 30, Second.fine to -40
set Epic 58, Tail 42, Scale 3.4, Clip 35
set Bass 55, Sub tune 39, Drop 12, Length 0.68, Punch 85
set Drift 9, Voice spread 14
set Voices 6
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Transient: Full range, attack 3, sustain 2
set OTT 48
)",
R"(Worldbreaker
A mountain struck open: iron, stone and a sub that keeps falling. Try Weight.
huge, boss, stone, sub
main -6.8
layer Boom: Legion / Bass drum, Attack 55, Brightness 30, Decay 65, Strike 95, octave -2, level -2, amp 0.001 1 0 0.2, to direct
layer Deep: Idol, Shape 1 0, Level 1 100, Level 2 0, octave -3, level -4, amp 0.006 2.2 0 0.4, to direct
layer Slab: Iron / Plate / Stone / Hammer, Hardness 75, Decay 3, Damping 35, Size -18, Noise 25, level -4, amp 0.001 1.6 0 0.6, to f1
layer Blow: Legion / Forged blow, Material 45, Size 95, Ring 55, octave -1, level -6, amp 0.001 1.4 0 0.5, to effects
layer Debris: Legion / Falling grains, Scatter 60, Grains 65, Direction 15, Spread 90, octave -2, level -9, amp 0.02 2 0 0.5, delay 0.12, starts at delay, to effects
layer Gravel: Legion / Shakers, Object 55, Shake 75, Decay 75, Spread 80, level -12, amp 0.03 1.4 0 0.4, delay 0.25, starts at delay, to effects
filter 1: State low-pass, cutoff 11000, reso 8, drive 5
fx Drive: Tape, amount 6
fx Transient: Full range, attack 3, sustain 2
fx Delay: Stones: Cavern Collapse, mix 11
fx Reverb: Cave, size 70, decay 5, mix 20
gesture 2.8: once, key C3
macro Weight: Boom.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 30
macro Deep: Deep.level by +8
macro Slab: Slab.level by +8
set Epic 65, Bass 55, OTT 52, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Punch 95, Length 1.8, Drop 16, Tail 50, Scale 4
)",
R"(God Hammer
An armoured fist the size of a gate, with a war horn under the blow.
hammer, horn, metal, epic
main -5.5
layer Boom: Legion / Bass drum, Attack 55, Brightness 30, Decay 65, Strike 95, octave -2, level -3, amp 0.001 0.9 0 0.2, to direct
layer Deep: Idol, Shape 1 0, Level 1 100, Level 2 0, octave -3, level -5, amp 0.006 1.8 0 0.4, to direct
layer Anvil: Iron / Plate / Armour / Hammer, Hardness 90, Decay 5, Damping 35, Size -10, Noise 25, level -5, amp 0.001 1.6 0 0.6, to f1
layer Horns: Legion / War horns, Section 10, Blow 80, Growl 65, octave -2, level -9, amp 0.005 1.8 0 0.8, to effects
layer Crack: Legion / Snare drum, Noise 80, Shell 25, Decay 25, Strike 95, level -9, amp 0.001 0.12 0 0.2, to effects
layer Ring: Legion / Scrap metal, Object 65, Hardness 75, Damping 55, level -13, amp 0.001 1.2 0 0.2, delay 0.02, starts at delay, to effects
filter 1: State low-pass, cutoff 11000, reso 8, drive 5
fx Drive: Tape, amount 6
fx Transient: Full range, attack 3, sustain 2
fx Reverb: Hall, size 65, decay 4.5, mix 20
gesture 2.8: once, key C3
macro Weight: Boom.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 78
macro Deep: Deep.level by +8
macro Anvil: Anvil.level by +8
set Epic 65, Bass 55, OTT 52, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Punch 95, Length 1.8, Drop 16, Tail 50, Scale 4
)",
R"(Crypt Slam
A tomb lid slammed in a long vault, choir breathing out behind it.
tomb, choir, dark, stone
main -5.1
layer Boom: Legion / Bass drum, Attack 55, Brightness 30, Decay 65, Strike 95, octave -2, level -3, amp 0.001 0.7 0 0.2, to direct
layer Lid: Iron / Drum / Stone / Hammer, Hardness 65, Decay 1.2, Damping 35, Size -14, Noise 25, level -4, amp 0.001 1.6 0 0.6, to f1
layer Rim: Iron / Bar / Steel / Hammer, Hardness 80, Decay 2.5, Damping 35, Size -8, Noise 25, level -10, amp 0.001 1.6 0 0.6, to f1
layer Souls: Choir / Bass / Hard / from O / to U, Count 4, Throat -8, Air 30, Tension 70, Vibrato 15, Glide 300, octave -1, level -11, amp 0.08 2.5 0 1.5, to f1
layer Deep: Idol, Shape 1 0, Level 1 100, Level 2 0, octave -3, level -7, amp 0.006 1.4 0 0.4, to direct
layer Dust: Legion / Falling grains, Scatter 60, Grains 65, Direction 15, Spread 90, octave -2, level -14, amp 0.1 1.6 0 0.5, delay 0.2, starts at delay, to effects
filter 1: State low-pass, cutoff 9000, reso 8, drive 5
fx Drive: Tape, amount 6
fx Transient: Full range, attack 3, sustain 2
fx Delay: Stones: Into The Pit, mix 11
fx Reverb: Cave, size 80, decay 6, mix 24
gesture 2.8: once, key C3
macro Weight: Boom.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 30
macro Lid: Lid.level by +8
macro Rim: Rim.level by +8
set Epic 65, Bass 55, OTT 52, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Punch 95, Length 1.8, Drop 16, Tail 50, Scale 4
)",
R"(Siege Ram
Iron-shod timber against a fortress door: a thud, a groan, a shower of splinters.
wood, siege, door, war
main -4.6
layer Boom: Legion / Bass drum, Attack 55, Brightness 30, Decay 65, Strike 95, octave -2, level -2, amp 0.001 0.8 0 0.2, to direct
layer Timber: Iron / Bar / Wood / Hammer, Hardness 70, Decay 0.6, Damping 35, Size -18, Noise 25, level -2, amp 0.001 0.7 0 0.2, to f1
layer Band: Iron / Bar / Armour / Hammer, Hardness 85, Decay 1.5, Damping 35, Size -12, Noise 25, level -8, amp 0.001 1.6 0 0.6, to f1
layer Groan: Strings / Bowed / Gut, Force 90, Speed 14, Rosin 90, octave -2, level -12, amp 0.05 1.2 0 0.5, delay 0.08, starts at delay, to f1
layer Splinters: Legion / Shakers, Object 55, Shake 75, Decay 75, Spread 80, level -11, amp 0.01 0.8 0 0.3, delay 0.05, starts at delay, to effects
layer Deep: Idol, Shape 1 0, Level 1 100, Level 2 0, octave -3, level -7, amp 0.006 1.2 0 0.4, to direct
filter 1: State low-pass, cutoff 11000, reso 8, drive 5
fx Drive: Tape, amount 6
fx Transient: Full range, attack 3, sustain 2
fx Reverb: Hall, size 45, decay 2.8, mix 18
gesture 2.8: once, key C3
macro Weight: Boom.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 78
macro Timber: Timber.level by +8
macro Band: Band.level by +8
set Epic 65, Bass 55, OTT 52, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Punch 95, Length 1.8, Drop 16, Tail 50, Scale 4
)",
R"(Skyfall
A short rush of air, then the whole sky lands.
cinematic, rush, drop, sub
main -10.3
layer Rush: Breath / Flute / Breath, Pressure 0.7, Hiss 100, Bell 60, octave 0, level -10, amp 0.6 0.1 0 0.05, to effects
layer Boom: Legion / Bass drum, Attack 55, Brightness 30, Decay 65, Strike 95, octave -2, level -2, amp 0.001 1 0 0.2, delay 0.65, starts at delay, to direct
layer Deep: Idol, Shape 1 0, Level 1 100, Level 2 0, octave -3, level -3, amp 0.006 2.5 0 0.4, delay 0.66, starts at delay, to direct
layer Blow: Legion / Forged blow, Material 70, Size 100, Ring 55, octave -1, level -5, amp 0.001 2 0 0.8, delay 0.65, starts at delay, to effects
layer Horns: Legion / War horns, Section 5, Blow 80, Growl 65, octave -2, level -9, amp 0.01 2 0 1, delay 0.65, starts at delay, to effects
layer Fallout: Legion / Falling grains, Scatter 60, Grains 65, Direction 15, Spread 90, octave -2, level -11, amp 0.05 2 0 0.6, delay 0.8, starts at delay, to effects
filter 1: State low-pass, cutoff 11000, reso 8, drive 5
fx Drive: Tape, amount 6
fx Transient: Full range, attack 3, sustain 2
fx Delay: Stones: Debris Field, mix 11
fx Reverb: Hall, size 80, decay 6, mix 22
gesture 2.8: once, key C3
macro Weight: Boom.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 30
macro Rush: Rush.level by +8
macro Deep: Deep.level by +8
set Epic 65, Bass 55, OTT 52, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Punch 95, Length 1.8, Drop 16, Tail 50, Scale 4
)",
R"(Bone Titan Step
One footfall of something enormous and dead: a ground thump and dry bones settling.
footstep, giant, bone, boss
main -5.4
layer Boom: Legion / Bass drum, Attack 55, Brightness 30, Decay 65, Strike 95, octave -2, level -2, amp 0.001 0.6 0 0.2, to direct
layer Deep: Idol, Shape 1 0, Level 1 100, Level 2 0, octave -3, level -5, amp 0.006 1.1 0 0.4, to direct
layer Ground: Legion / Hand drum, Skin 35, Hit 70, Damping 45, octave -2, level -4, amp 0.001 0.6 0 0.2, to effects
layer Rattle: Iron / Bar / Bone / Hammer, Hardness 70, Decay 0.15, Damping 35, Size -8, Noise 25, level -8, amp 0.001 0.25 0 0.1, delay 0.07, starts at delay, to f1
layer Ribs: Legion / Shakers, Object 55, Shake 75, Decay 75, Spread 80, level -12, amp 0.01 0.7 0 0.2, delay 0.09, starts at delay, to effects
layer Dirt: Noise / Colours, Colour 30, Grain 45, Movement 60, Resonance 25, level -14, amp 0.005 0.5 0 0.2, to effects
filter 1: State low-pass, cutoff 7000, reso 8, drive 5
fx Drive: Tape, amount 6
fx Transient: Full range, attack 3, sustain 2
fx Reverb: Room, size 40, decay 1.6, mix 16
gesture 2.8: once, key C3
macro Weight: Boom.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 78
macro Deep: Deep.level by +8
macro Ground: Ground.level by +8
set Epic 65, Bass 55, OTT 52, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Punch 95, Length 1.8, Drop 16, Tail 50, Scale 4
)",
R"(Thunder Anvil
Lightning taken by the smith: a white crack, then iron and thunder roll away.
lightning, anvil, thunder, metal
main -7.3
layer Strike: Legion / Snare drum, Noise 80, Shell 25, Decay 25, Strike 95, level -6, amp 0.001 0.15 0 0.2, to effects
layer Crackle: Noise / Colours, Colour 80, Grain 45, Movement 60, Resonance 25, level -9, amp 0.001 0.35 0 0.1, to effects
layer Anvil: Iron / Bar / Steel / Hammer, Hardness 95, Decay 6, Damping 35, Size -6, Noise 25, level -7, amp 0.001 2.5 0 1, to f1
layer Boom: Legion / Bass drum, Attack 55, Brightness 30, Decay 65, Strike 95, octave -2, level -3, amp 0.001 1 0 0.2, delay 0.03, starts at delay, to direct
layer Deep: Idol, Shape 1 0, Level 1 100, Level 2 0, octave -3, level -5, amp 0.006 2.6 0 0.4, delay 0.05, starts at delay, to direct
layer Roll: Legion / Falling grains, Scatter 60, Grains 65, Direction 15, Spread 90, octave -3, level -7, amp 0.2 2.6 0 0.8, delay 0.15, starts at delay, to effects
filter 1: State low-pass, cutoff 14000, reso 8, drive 5
fx Drive: Tape, amount 10
fx Transient: Full range, attack 3, sustain 2
fx Delay: Stones: Cavern Collapse, mix 11
fx Reverb: Cave, size 75, decay 5, mix 20
gesture 2.8: once, key C3
macro Weight: Boom.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 30
macro Strike: Strike.level by +8
macro Crackle: Crackle.level by +8
set Epic 65, Bass 55, OTT 52, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Punch 95, Length 1.8, Drop 16, Tail 50, Scale 4
)",
R"(Deep Verdict
A court bell and a war drum at once, rung for somebody large.
bell, drum, judgement, huge
main -5.3
layer Toll: Legion / Tower bell, Detune 55, Ring 75, Brightness 45, octave -2, level -6, amp 0.002 3 0 1.5, to effects
layer Blow: Legion / Forged blow, Material 93, Size 88, Ring 55, octave -1, level -4, amp 0.001 1.4 0 0.5, to effects
layer Boom: Legion / Bass drum, Attack 55, Brightness 30, Decay 65, Strike 95, octave -2, level -3, amp 0.001 1.1 0 0.2, to direct
layer Jury: Choir / Bass / Hard / from A / to O, Count 4, Throat -8, Air 30, Tension 70, Vibrato 15, Glide 300, octave -1, level -12, amp 0.03 2 0 1.2, to f1
layer Deep: Idol, Shape 1 0, Level 1 100, Level 2 0, octave -3, level -7, amp 0.006 2 0 0.4, to direct
filter 1: State low-pass, cutoff 9000, reso 8, drive 5
fx Drive: Tape, amount 6
fx Transient: Full range, attack 3, sustain 2
fx Reverb: Hall, size 75, decay 6, mix 24
gesture 2.8: once, key C3
macro Weight: Boom.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 30
macro Toll: Toll.level by +8
macro Blow: Blow.level by +8
set Epic 65, Bass 55, OTT 52, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Punch 95, Length 1.8, Drop 16, Tail 50, Scale 4
)",
R"(Deadfall Trap
The Deadfall machine lets go: a hung weight, a magnet growl and the floor.
trap, weight, magnet, machine
main -9.9
layer Weight: Idol / Deadfall, Shape 1 1.6, Shape 2 1, Level 2 60, Sub 45, Noise 60, Width 2 60, Tune 2 12, Colour 2.3, octave -2, level -3, amp 0.001 2.5 0 0.8, to f1
layer Boom: Legion / Bass drum, Attack 55, Brightness 30, Decay 65, Strike 95, octave -2, level -4, amp 0.001 0.8 0 0.2, delay 0.02, starts at delay, to direct
layer Latch: Iron / Bar / Armour / Hammer, Hardness 90, Decay 0.3, Damping 35, Size 0, Noise 25, level -10, amp 0.001 0.2 0 0.1, to f1
layer Links: Legion / Shakers, Object 55, Shake 75, Decay 75, Spread 80, level -12, amp 0.01 0.9 0 0.3, delay 0.1, starts at delay, to effects
layer Deep: Idol, Shape 1 0, Level 1 100, Level 2 0, octave -3, level -7, amp 0.006 1.4 0 0.4, to direct
filter 1: State low-pass, cutoff 11000, reso 8, drive 5
fx Drive: Tape, amount 6
fx Transient: Full range, attack 3, sustain 2
fx Delay: Stones: Stair Boulder, mix 11
fx Reverb: Cave, size 50, decay 3, mix 16
gesture 2.8: once, key C3
macro Weight: Boom.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 78
macro Weight: Weight.level by +8
macro Latch: Latch.level by +8
set Epic 65, Bass 55, OTT 52, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Punch 95, Length 1.8, Drop 16, Tail 50, Scale 4
)",
R"(Colossus Falls
A statue topples: a long stone groan, then three blows and a cloud.
collapse, stone, long, epic
main -5.4
layer Groan: Strings / Bowed / Gut, Force 95, Speed 14, Rosin 90, octave -3, level -10, amp 0.3 1 0 0.4, to f1
layer Boom: Legion / Bass drum, Attack 55, Brightness 30, Decay 65, Strike 95, octave -2, level -2, amp 0.001 1 0 0.2, delay 0.7, starts at delay, to direct
layer Torso: Iron / Drum / Stone / Hammer, Hardness 70, Decay 2, Damping 35, Size -20, Noise 25, level -4, amp 0.001 1.8 0 0.6, delay 0.7, starts at delay, to f1
layer Head: Iron / Plate / Stone / Hammer, Hardness 80, Decay 0.8, Damping 35, Size -12, Noise 25, level -7, amp 0.001 1 0 0.4, delay 1.15, starts at delay, to f1
layer Arm: Legion / Hand drum, Skin 35, Hit 70, Damping 45, octave -2, level -6, amp 0.001 0.7 0 0.2, delay 0.95, starts at delay, to effects
layer Cloud: Legion / Falling grains, Scatter 60, Grains 65, Direction 15, Spread 90, octave -2, level -9, amp 0.2 2.5 0 0.8, delay 0.85, starts at delay, to effects
layer Deep: Idol, Shape 1 0, Level 1 100, Level 2 0, octave -3, level -6, amp 0.006 2 0 0.4, delay 0.72, starts at delay, to direct
filter 1: State low-pass, cutoff 8000, reso 8, drive 5
fx Drive: Tape, amount 6
fx Transient: Full range, attack 3, sustain 2
fx Delay: Stones: Debris Field, mix 11
fx Reverb: Cave, size 70, decay 5, mix 20
gesture 3.6: once, key C3
macro Weight: Boom.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 30
macro Groan: Groan.level by +8
macro Torso: Torso.level by +8
set Epic 65, Bass 55, OTT 52, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Punch 95, Length 1.8, Drop 16, Tail 50, Scale 4
)",
    };
}
