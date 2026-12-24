#pragma once
// Conclave: factory presets, impacts. How they are written: ConclavePresets.h
namespace cnc::factory
{
    inline const char* const kImpacts[] = {
R"(Vault Door
A steel slab dropped home in a stone hall, latch first. Try low keys, and Weight with Hall.
metal, heavy, door, hall
main 8.0 11.1
layer Latch: Legion / Scrap metal, Object 30, Hardness 80, Damping 75, mix -8, level -10.7, amp 0 0.15 0 0.1, octave 1, to f1
layer Slab: Iron / Plate / Armour / Hammer, Hardness 62, Decay 1.6, Damping 45, Size -9, Noise 25, Couple 40, mix -2, level 2.0, amp 0 2.5 0 2, to f1
layer Sub: Legion / Bass drum, Attack 30, Brightness 25, Decay 62, mix -3, level -13.1, octave -2, amp 0 0.7 0 0.4, to effects
layer Hinge: Strings / Bowed / Wire, Force 80, Speed 6, Rosin 80, mix -15, level -8.7, octave -1, delay 0.12, amp 0.05 0.9 0 0.5, to f1
tie Latch > Slab strike 85, threshold -45, own 60
tie Slab > Hinge excite 60, own 20
tie Sub > Slab duck 45, threshold -30, release 120
filter 1: State low-pass, cutoff 7000, reso 5
fx Drive: Transformer, amount 9, tone 9000
fx Reverb: Hall, size 55, decay 3.4, high decay 0.35, mix 24
gesture 1.8: once, key C3, pitch 0:0.6 0.05:0 1:-1
macro Weight: Sub.level by +6, Slab.Size to -16
macro Muffle: f1.cutoff to 180, Drive.tone to 700
macro Hall: Reverb.mix to 60, Reverb.decay to 8
macro Rust: Hinge.level by +10, Hinge.decay to 2
macro Rattle: Latch.decay to 0.9, Latch.Damping to 30, Latch.level by +8
macro Ring: Slab.Decay to 4, Slab.Damping to 15
macro Grind: Drive.amount to 32, Drive.output to -12
macro Drop: Slab.fine to -100, Sub.semitone to -7
random 2: rate 4.50, smooth 70, seed 94
route random 2 > f1.cutoff 6, both
route random 2 > Latch.fine 8, both
route random 2 > Slab.fine -9, both
route random 2 > Hinge.level 5, both
set Drift 10, Analog 23, Voice spread 13
)",
R"(Bone Break
A dry snap with splinters after it. Try short scales up the keys and Splinters.
bone, crack, dry, gore
main 8.0 8.5
layer Snap: Iron / Bar / Bone / Stick, Hardness 95, Contact 0.3, Decay 0.12, Damping 70, Noise 55, mix 0, level 2.0, amp 0 0.2 0 0.1
layer Joint: Legion / Hand drum, Skin 80, Hit 75, Damping 80, mix -5, level -5.5, semitone 7, amp 0 0.18 0 0.1
layer Splinters: Legion / Droplets, Scatter 90, Density 85, Chord 80, mix -7, level -6.3, octave 2, delay 0.02, amp 0 0.28 0 0.12, Low cut 700
layer Flesh: Idol, Level 1 25, Shape 1 0, Noise 90, Colour 0.6, mix -12, level -19.6, octave -1, amp 0.002 0.16 0 0.1
tie Snap > Joint strike 80, own 40
tie Splinters > Snap excite 70, tone 9000
tie Snap > Flesh ring 55
filter 1: Struck body, cutoff 900, reso 45, character 70, mix 55
fx Transient: Highs, attack 6, sustain -4
fx Reverb: Room, size 6, decay 0.4, mix 12
gesture 0.6: once, key C3, pitch 0:4 0.08:0 1:-3
fx Compressor: threshold -24, ratio 4, attack 2, release 80, makeup 6
macro Splinters: Splinters.level by +5, Splinters.decay to 0.8
macro Wet: Flesh.level by +12, Flesh.Colour to 0
macro Marrow: f1.cutoff to 280
macro Pulp: Snap.Hardness to 5, Snap.Contact to 10, Snap.level by -8, Splinters.High cut to 1500
macro Limb: Snap.Size to -14, Joint.octave to -1
macro Room: Reverb.mix to 55, Reverb.decay to 1.6
macro Twist: Snap>Flesh.amount to 100, Joint.Skin to 10
macro Ring: Snap.Decay to 1, Snap.decay to 1, Snap.Damping to 10
set Drift 14, Analog 24, Voice spread 15
)",
R"(Fallen Bell
A great bell hits the floor and cracks as it rings. Try low keys and turn Crack.
bell, metal, tower, cracked
main 8.0 2.2
layer Lip: Legion / Scrap metal, Object 70, Hardness 90, Damping 60, mix -4, level 2.0, amp 0 0.2 0 0.1
layer Bell: Iron / Bell / Bronze / Hammer / Rings on, Hardness 70, Decay 7, Damping 22, Size -12, Modes 40, mix -3, level -6.8, amp 0 6 0 4
layer Tower: Legion / Tower bell, Detune 62, Ring 75, Brightness 45, mix -9, level 6.0, octave -1, amp 0.004 5 0 3
layer Floor: Legion / Bass drum, Attack 55, Brightness 40, Decay 40, mix -6, level -8.2, octave -2, amp 0 0.4 0 0.3, to effects
tie Lip > Bell strike 90, own 0
tie Bell > Tower ring 45, bias 30
tie Floor > Tower duck 60, threshold -32, release 500
filter 1: State notch, cutoff 1500, reso 40, character 20
filter 2: Ladder low-pass 12, cutoff 9000
fx Chorus: Comb, delay 6, feedback 40, mix 15
fx Reverb: Cave, size 70, decay 5, mix 28
lfo 1: Sine, rate 3.1, rise 0.5
route lfo 1 > f1.cutoff 9, both
gesture 3: once, key C3
macro Crack: Bell>Tower.amount to 100, Bell.Stretch to 25
macro Clang: Lip.level by 9, Lip.decay to 1.5, Lip.Damping to 10, Lip.Blend to 100
macro Tower: Floor>Tower.amount to 0, Tower.level by 9, Tower.octave to -2
macro Cavern: Reverb.mix to 65, Reverb.decay to 14
macro Damp: Bell.Damping to 75, Bell.Decay to 0.6
macro Sway: f1.character to 100, Chorus.depth to 20, Chorus.rate to 5, Chorus.mix to 60
macro Giant: Bell.Size to -22, Tower.octave to -2
macro Comb: Chorus.mix to 90, Chorus.feedback to 92
random 2: rate 5.50, smooth 70, seed 259
route random 2 > f1.cutoff 4, both
route random 2 > Lip.fine 9, both
route random 2 > Bell.fine -7, both
route random 2 > Floor.level 3, both
fx Drive: Tape, amount 3, bias 28
set Drift 13, Analog 28, Voice spread 14
)",
R"(Boulder Drop
A boulder lands and gravel runs off it. Try Gravel, and long notes low down.
stone, rock, debris, earth
main 8.0 7.7
layer Knock: Iron / Drum / Stone / Hammer, Hardness 45, Contact 4, Decay 0.5, Noise 60, Size -14, Damping 60, velocity 85, mix 0, level 2.0, amp 0 0.6 0 0.4
layer Ground: Idol, Shape 1 0, Level 1 100, Noise 20, Colour 0, Tune 1 14, velocity 80, mix -5, level -21.8, octave -2, amp 0 0.8 0 0.4, to effects
layer Gravel: Iron / Plate / Stone / Stick / Rings on, Hardness 80, Decay 0.12, Damping 45, Noise 50, mix -4, level -1.6, octave -1, delay 0.08, amp 0.06 1.5 0 0.5, to f2
layer Pebbles: Legion / Shakers, Object 55, Shake 75, Decay 80, mix -9, level -3.7, delay 0.18, amp 0.05 1.3 0 0.5, to f2
layer Fall: Legion / Droplets, Scatter 95, Density 62, Chord 60, delay 0.1, amp 0.02 1.7 0 0.4, mute
tie Fall > Gravel strike 90, own 0, threshold -40, hold 30, before 14
tie Ground > Pebbles duck 50, threshold -20, slope 4, release 120
env 2: attack 0, decay 0.09, sustain 0, curve 60
route env 2 > Ground.Tune 1 to 30
filter 1: OTA low-pass 24, cutoff 2600, drive 6
filter 2: Struck body, cutoff 700, reso 30, character 55, mix 60
fx Compressor: threshold -24, ratio 5, attack 3, release 180, makeup 5
fx Reverb: Cave, size 35, decay 2, high decay 0.3, mix 16
set filter routing Parallel
gesture 2: once, key C3
tie Pebbles > Knock excite 55, colour 4, attack 20
random 1: rate 23
route random 1 > Gravel.Size 35, both
route random 1 > Gravel.pan 50, both
macro Gravel: Gravel.level by +6, Pebbles.level by +7
macro Size: Knock.Size to -24, Ground.octave to -3, Pebbles.octave to -2, Gravel.octave to -3
macro Crater: Ground.level by 3, Ground.decay to 1.5
macro Canyon: Reverb.mix to 55, Reverb.decay to 7
macro Hollow: f2.reso to 85, f2.cutoff to 260, f2.mix to 100
macro Crisp: Knock.Hardness to 100, Knock.Contact to 0.2, f1.cutoff to 14000, Knock.Damping to 5, Knock.level by 5
macro Roll: Gravel.decay to 4, Pebbles.decay to 4, Fall.decay to 5, Fall.Density to 85
macro Crush: Knock.drive to 24, Ground.drive to 18, f1.drive to 24, f1.level to -5
random 2: rate 4.25, smooth 53, seed 283
route random 2 > f1.cutoff 5, both
route random 2 > Knock.fine 9, both
route random 2 > Ground.fine -9, both
route random 2 > Pebbles.level 3, both
fx Drive: Tape, amount 4, bias 23
set Drift 11, Analog 30, Voice spread 17
)",
R"(Pane and Shards
A pane bursts, then the pieces find the floor. Try high keys and Shards.
glass, shatter, bright, debris
main 8.0 0.3
layer Crack: Iron / Plate / Glass / Stick, Hardness 100, Contact 0.2, Noise 60, Decay 0.35, Damping 25, Size 4, mix -2, level 2.0, amp 0 0.5 0 0.3
layer Burst: Legion / Hi-hat, Noise 90, Brightness 80, Decay 55, mix -7, level -0.6, amp 0 0.3 0 0.2
layer Shards: Legion / Struck body, Material 85, Brightness 80, Damping 45, mix -5, level 0.1, octave 2, delay 0.06, amp 0.02 1.3 0 0.6, Spread 80
layer Tinkle: Legion / Sparks, Scatter 95, Density 62, Filter 80, level -20, delay 0.08, amp 0.05 1.4 0 0.6, mute
tie Tinkle > Shards strike 85, threshold -40, own 0, hold 45, before 18
tie Crack > Burst ring 60, bias 40
tie Tinkle > Crack excite 60, colour 6
random 1: rate 21, spread 100
route random 1 > Shards.semitone 70, both
route random 1 > Shards.pan 60, both
filter 1: State high-pass, cutoff 420, reso 10
fx Transient: Highs, attack 7
fx Grain: size 45, density 40, scatter 260, octaves 40, mix 22
fx Reverb: Room, size 14, decay 1.1, mix 18
gesture 1.5: once, key C3
macro Shards: Tinkle.Density to 90, Shards.level by +5
macro Thick: Crack.Size to -12, f1.cutoff to 90
macro Swarm: Grain.mix to 75, Grain.scatter to 1200
macro Hall: Reverb.mix to 60, Reverb.decay to 5
macro Ring: Shards.Damping to 10, Crack.Decay to 1.4, Crack.decay to 1.8
macro Crunch: Burst.High cut to 4000, Burst.octave to -2, Burst.level by 12, Burst.decay to 1.8, Burst.Grit to 90
macro Lift: Shards.octave to 4, Crack.Size to 16
macro Dull: Crack.Hardness to 10, Crack.Contact to 6, Shards.High cut to 2200, Burst.High cut to 2000
random 2: rate 5.50, smooth 67, seed 773
route random 2 > f1.cutoff 6, both
route random 2 > Crack.fine 7, both
route random 2 > Burst.fine -6, both
route random 2 > Shards.level 4, both
fx Drive: Tape, amount 3, bias 34
set Drift 14, Analog 31, Voice spread 14
)",
R"(Low Verdict
A slow, huge hit with brass and voices behind it. Hold the lowest octave and add Judges.
trailer, brass, choir, huge
main 6.8
layer Boom: Legion / Bass drum, Attack 20, Brightness 45, Decay 88, mix 0, level -6.4, octave -2, amp 0 2.4 0 1, to effects
layer Horns: Breath / Lips, Pressure 4, Buzz 65, Growl 35, mix -9, level -6.0, octave -1, amp 0.03 1.8 0 0.9, voices 2, detune 12
layer Judges: Choir / Bass / Hard / from O / to A, Count 6, Scatter 22, Tension 75, mix -12, level -15.4, octave -1, amp 0.05 2 0 1
layer Hit: Iron / Drum / Skin / Hammer, Hardness 55, Noise 40, Decay 0.8, Size -7, mix -3, level 2.0, amp 0 1 0 0.4
tie Hit > Horns excite 45, own 100
tie Horns > Judges vocode 65, bands 20
tie Boom > Horns duck 55, threshold -34, release 350, attack 5
tie Hit > Boom fm 25, range 3, tone 900
filter 1: Ladder low-pass 24, cutoff 1500, reso 18, drive 8, key follow 40
env 2: attack 0.01, decay 1.3, sustain 0
route env 2 > f1.cutoff to 6500
fx Drive: Tube, amount 10
fx Reverb: Hall, size 75, decay 5.5, mix 30
gesture 2.6: once, key C3, pitch 0:1 0.04:0 0.5:0 1:-2
macro Judges: Judges.level by +12
macro Horns: Horns.level by +4, Horns.Growl to 90
macro Weight: Boom.level by +4, Boom.Decay to 100, Boom.decay to 5
macro Doom: Drive.amount to 30, Drive.output to -12
macro Dread: f1.cutoff to 250, f1.reso to 60
macro Hall: Reverb.decay to 14, Reverb.mix to 60
macro Skin: Hit.Decay to 3, Hit.level by +5, Hit.Noise to 90
macro Fall: Horns.fine to -100, Judges.fine to -100, Boom.semitone to -5
random 2: rate 5.25, smooth 45, seed 149
route random 2 > f1.cutoff 4, both
route random 2 > Boom.fine 8, both
route random 2 > Horns.fine -9, both
route random 2 > Hit.level 3, both
set Drift 9, Analog 22, Voice spread 9
)",
R"(Frost Anvil
A hammer on frozen steel; each blow spits a spray of ice. Try fast repeats and Ice.
metal, ice, ringing, smith
main 8.0 0.9
layer Face: Iron / Bar / Steel / Hammer / Side 13, Hardness 88, Contact 0.4, Decay 2.2, Damping 18, Place 12, mix -4, level -9.0, octave 1, amp 0 2 0 1.2
layer Horn: Flame / Algorithm 2 / Phase reset, Ratio 1 1, Ratio 2 3.53, Ratio 3 7.1, Level 2 70, Level 3 45, Depth 60, mix -6, level -17.9, octave 1, amp 0 1.1 0 0.5, op2 0:1 0.5:0.2 1:0
layer Block: Legion / Hand drum, Skin 20, Hit 55, Damping 65, mix -3, level 2.0, octave -1, amp 0 0.3 0 0.2
layer Ice: Legion / Tuned noise, Filter 85, Clock 92, Resonance 60, mix -10, level -15.6, octave 2, delay 0.03, amp 0.01 0.8 0 0.4
tie Face > Horn fm 35, range 6
tie Block > Face strike 80, own 100
tie Face > Ice ring 80, dry 20
filter 1: Phaser 8, cutoff 2800, reso 45, character 60, mix 45
fx EQ: Bell 3200 3 1.4, Low shelf 120 2 0.7
fx Delay: Clean, ms, 1 time 0.14, 1 level 60, 2 time 0.31, 2 level 35, 1 pan -60, 2 pan 60, feedback 28, mix 18
fx Reverb: Plate, size 20, decay 2.2, mix 20
env 2: attack 0, decay 1.2, sustain 0
route env 2 > f1.cutoff to 7000
gesture 1.4: once, key C3
macro Ice: Ice.level by +10, Ice.decay to 2.5
macro Heat: Face>Horn.amount to 100, Face>Horn.range to 16, Horn.Depth to 100, Horn.Level 3 to 100
macro Anvil: Face.Size to -17, Block.level by +5
macro Sweep: f1.reso to 90, f1.mix to 100
macro Echo: Delay.mix to 60, Delay.feedback to 72
macro Muted: Face.Decay to 0.12, Horn.decay to 0.12, Face.Damping to 85
macro Bend: Face.Stretch to 38, Horn.Ratio 2 to 5.1
macro Plate: Reverb.mix to 65, Reverb.decay to 7
random 2: rate 5.50, smooth 42, seed 578
route random 2 > f1.cutoff 5, both
route random 2 > Face.fine 7, both
route random 2 > Horn.fine -8, both
route random 2 > Ice.level 3, both
fx Drive: Tape, amount 4, bias 28
set Drift 11, Analog 31, Voice spread 18
)",
R"(Timber Crash
A beam gives way: creak, break and planks landing. Try Creak and lower keys.
wood, break, structure, debris
main 8.0 10.6
layer Beam: Iron / Bar / Wood / Hammer, Hardness 60, Contact 1.6, Decay 0.45, Noise 45, Size -13, Couple 60, mix 0, level -2.8, amp 0 0.7 0 0.4
layer Creak: Strings / Bowed / Gut, Speed 3, Force 95, Rosin 95, Place 8, Size -8, mix -5, level 2.0, octave -2, amp 0.004 0.5 0 0.3
layer Planks: Legion / Struck body, Material 20, Brightness 40, Damping 70, mix -6, level -15.7, octave -1, amp 0.01 1.3 0 0.4, Strike 70
layer Dust: Idol, Level 1 0, Noise 100, Colour 1.5, mix -13, level -27.2, delay 0.05, amp 0.08 1.3 0 0.5
layer Clock: Legion / Droplets, Scatter 95, Density 40, Chord 50, level -12, delay 0.12, amp 0.01 1.2 0 0.4, mute
tie Clock > Planks strike 90, threshold -40, own 0, hold 70, before 12
tie Creak > Beam excite 85, colour 3, own 100
tie Clock > Dust duck 40, threshold -40
random 1: rate 9
route random 1 > Planks.semitone 60, both
route random 1 > Planks.pan 50, both
filter 1: Pipe, cutoff 420, reso 35, character 40, mix 40
filter 2: State low-pass, cutoff 6000
fx Transient: Lows, attack 5, sustain 3
fx Reverb: Room, size 18, decay 0.9, mix 15
gesture 1.6: once, key C3, pitch 0:3 0.1:0 1:-4
macro Creak: Creak.level by 3, Creak.decay to 1.2
macro Planks: Planks.level by +8, Clock.Density to 85
macro Barn: Reverb.mix to 55, Reverb.size to 50, Reverb.decay to 3
macro Hollow: f1.mix to 100, f1.reso to 80
macro Dry rot: Beam.Hardness to 20, f2.cutoff to 1200
macro Trunk: Beam.Size to -23, Planks.octave to -2
macro Dust: Dust.level by +9
macro Snap: Beam.Contact to 0.1, Beam.Hardness to 100, Beam.Noise to 100, Beam.Size to 3, Beam.level by +4
random 2: rate 4.00, smooth 42, seed 309
route random 2 > f1.cutoff 6, both
route random 2 > Beam.fine 6, both
route random 2 > Creak.fine -5, both
route random 2 > Dust.level 5, both
set Drift 12, Analog 29, Voice spread 8
)",
R"(Hull Strike
Something heavy meets a ship from outside; the plates sing under it. Try Depth, and Sing with a held key.
metal, ship, underwater, groan
main 4.9
layer Thud: Legion / Bass drum, Attack 12, Brightness 15, Decay 70, mix 0, level 2.0, octave -2, amp 0 1.3 0 0.6, to effects
layer Plates: Iron / Plate / Steel / Mallet / Rings on, Hardness 30, Contact 5, Decay 6, Damping 40, Size -18, Couple 85, Modes 48, mix -3, level -1.3, amp 0 5 0 3
layer Groan: Legion / Spring web, Structure 40, Path 65, Fold 30, mix -14, level -0.1, octave -1, delay 0.1, amp 0.5 3 0 1.5
layer Rivets: Legion / Scrap metal, Object 10, Hardness 40, Damping 55, mix -10, level -5.4, semitone 5, delay 0.09, amp 0 0.5 0 0.3
tie Thud > Plates excite 80, own 70, release 200
tie Groan > Plates excite 50, focus 60, own 100
tie Plates > Groan vocode 60, bands 24, formant 3
tie Rivets > Groan ring 40
lfo 1: Sine, rate 0.35
route lfo 1 > Groan.Path 25, both
route lfo 1 > Plates.fine 30, both
filter 1: Ladder low-pass 12, cutoff 1700, reso 22
fx Chorus: Ensemble, rate 0.2, depth 6, mix 25
fx Reverb: Cave, size 60, decay 6, low decay 1.6, high decay 0.25, mix 32
gesture 3.5: once, key C3, pitch 0:0 0.4:-1.5 0.7:0.5 1:-3
macro Depth: f1.cutoff to 220, Thud.level by +4
macro Sing: Groan.level by +5, Groan>Plates.amount to 100
macro Web: Plates>Groan.amount to 0, Groan.level by 7, Groan.Fold to 95, Groan.octave to 1
macro Flood: Reverb.mix to 75, Reverb.high decay to 0.1
macro Dry dock: Reverb.mix to 0, f1.cutoff to 8000
macro Buckle: Plates.Stretch to 40, Plates.Hardness to 80
macro Drift: Chorus.depth to 20, Chorus.mix to 70
macro Short: Plates.decay to 0.25, Groan.decay to 0.3, Thud.decay to 0.3
random 2: rate 5.50, smooth 61, seed 516
route random 2 > f1.cutoff 5, both
route random 2 > Thud.fine 7, both
route random 2 > Rivets.level 5, both
fx Drive: Tape, amount 3, bias 26
set Drift 9, Analog 25, Voice spread 9
)",
R"(Wet Blow
A fist into something soft. Try Gristle, and low velocities for body falls.
punch, flesh, fight, close
main 8.0 3.0
layer Slap: Legion / Hand drum, Skin 45, Hit 90, Damping 70, mix -4, level 2.0, amp 0 0.12 0 0.08
layer Body: Idol, Shape 1 0.3, Level 1 100, Tune 1 7, velocity 85, Noise 12, Colour 0.2, mix -1, level -5.7, octave -2, amp 0 0.22 0 0.15
layer Wet: Legion / Grain vowel, Ratio 60, Formant 35, Width 80, mix -8, level 4.9, octave -2, amp 0.004 0.2 0 0.12
layer Cloth: Legion / Shakers, Object 80, Shake 60, Decay 60, velocity 80, mix -8, level 6.0, amp 0.01 0.1 0 0.08
tie Cloth > Wet vocode 85, bands 14, release 60
tie Slap > Body fm 45, range 5, tone 3000
tie Slap > Wet duck 40, threshold -20, slope 4, release 20
env 2: attack 0, decay 0.07, sustain 0, curve 70
route env 2 > Body.Tune 1 to 28
route env 2 > Wet.Formant to 90
filter 1: Vowel Ah to Oh, cutoff 600, reso 35, character 25, mix 55
fx Drive: Soft clip, amount 14
fx Compressor: threshold -16, ratio 5, attack 8, release 60
fx Reverb: Room, size 4, decay 0.25, mix 9
gesture 0.45: once, key C3
macro Gristle: Cloth.level by +5, Cloth.decay to 0.4, Cloth.Decay to 80
macro Heavy: Body.octave to -3, Body.decay to 0.5
macro Mouth: f1.mix to 100, f1.reso to 85, Wet.level by +10
macro Slap: Slap.level by 7, Slap.decay to 0.6, Slap.Damping to 5, Slap.Skin to 100
macro Ribs: Slap>Body.amount to 100, Slap>Body.range to 14
macro Alley: Reverb.mix to 50, Reverb.size to 16, Reverb.decay to 1.4
macro Far: f1.cutoff to 150, Slap.High cut to 900, Drive.tone to 900
macro Smash: Drive.amount to 38, Drive.output to -14
random 2: rate 4.75, smooth 51, seed 161
route random 2 > f1.cutoff 6, both
route random 2 > Slap.fine 6, both
route random 2 > Body.fine -8, both
route random 2 > Cloth.level 5, both
set Drift 10, Analog 23, Voice spread 15
)",
R"(Broken Harp
A frame of strings thrown down the stairs. Try Damper for a choke and Bent for a worse fall.
strings, piano, frame, tonal
main 8.0 7.5
layer Frame: Iron / Plate / Wood / Hammer, Hardness 70, Decay 0.6, Noise 35, Size -10, mix 0, level 2.0, amp 0 0.8 0 0.4
layer Wires: Strings / Plucked / Wire / Two / Ring / Apart 35, Force 90, Decay 7, Stiffness 45, Buzz 55, Sympathy 80, mix -4, level -14.1, octave -1, amp 0 5 0 3, voices 3, detune 45
layer Low: Strings / Plucked / Steel / Ring, Force 100, Scrape 50, Decay 9, Stiffness 30, Place 6, mix -5, level -15.8, octave -2, semitone 1, amp 0 5 0 3
layer Pick: Legion / Plucked string, Stiffness 85, Brightness 75, Damping 50, mix -5, level -19.7, semitone 6, amp 0 2 0 1
tie Frame > Wires excite 90, own 50
tie Frame > Low strike 85, own 0, threshold -45
tie Wires > Pick ring 40
tie Low > Wires excite 35, focus 40
filter 1: Comb plus, cutoff 310, reso 40, character 45, mix 30
fx Delay: Dark, ms, 1 time 0.09, 1 level 70, 2 time 0.17, 2 level 60, 1 pan -80, 2 pan 80, feedback 20, mix 16
fx Reverb: Plate, size 30, decay 3.5, mix 25
gesture 2.8: once, key C3, pitch 0:0 0.15:-0.7 0.4:0.4 1:-2
macro Damper: Wires.decay to 0.12, Low.decay to 0.2, Pick.decay to 0.1, Wires.release to 0.05
macro Bent: Wires.Stiffness to 100, Low.Stiffness to 90, Wires.detune to 100
macro Buzz: Wires.Buzz to 100, Low.Buzz to 90
macro Frame: Frame.level by +5, Frame.Size to -20, Frame.Decay to 2, Frame.decay to 2
macro Comb: f1.mix to 100, f1.reso to 85
macro Ghosts: Reverb.mix to 70, Reverb.decay to 12
macro Pick: Pick.level by +7, Wires>Pick.amount to 100
macro Flutter: Delay.mix to 60, Delay.feedback to 80
random 2: rate 4.00, smooth 40, seed 227
route random 2 > f1.cutoff 5, both
route random 2 > Frame.fine 7, both
route random 2 > Wires.fine -6, both
route random 2 > Pick.level 3, both
fx Drive: Tape, amount 3, bias 24
set Drift 9, Analog 30, Voice spread 18
)",
R"(Static Fist
An electric blow that fries the air behind it. Try Arc, and high keys for small discharges.
electric, spark, sci-fi, hard
main -1.6
layer Zap: Legion / Zaps, Circuit 70, Dive 85, Tail 40, mix -3, level 2.0, amp 0 0.35 0 0.2
layer Core: Idol / Sync / FM 45, Shape 1 3, Shape 2 2, Level 1 60, Level 2 80, Tune 1 7, Tune 2 0, Sub 60, mix -6, level -4.0, octave -2, amp 0 0.5 0 0.3
layer Arc: Legion / Byte music, Term 1 65, Term 2 40, Formula 72, mix -8, level 6.0, octave 1, delay 0.03, amp 0.01 0.9 0 0.3, to f2
layer Fizz: Legion / Sparks, Scatter 70, Density 85, Filter 90, drive 22, octave 3, mix -14, level -1.4, amp 0 1 0 0.4, to f2
tie Zap > Core fm 60, range 11, own 100
tie Fizz > Arc ring 70, rectify 50
tie Core > Fizz duck 40, threshold -16, slope 4, release 90
env 2: attack 0, decay 0.18, sustain 0, curve 50
route env 2 > Core.Tune 1 to 34
filter 1: Crushed ladder, cutoff 5200, reso 20, character 45
filter 2: Telephone, cutoff 2600, reso 30, character 40
set filter routing Parallel
steps 1: rate 1/32, values 1 0.2 0.8 0 1 0.6 0 0.9
route steps 1 > Arc.level -30
fx Drive: Diode, amount 12, mix 70
fx Delay: Crushed, ms, Ping-pong, 1 time 0.12, 1 level 70, feedback 45, mix 20
fx Reverb: Spring, size 12, decay 1.5, mix 15
gesture 1.1: once, key C3
macro Arc: Arc.level by +4, Arc.decay to 2.5
macro Dive: Zap.Dive to 10, Core.Tune 2 to -24
macro Volts: Zap>Core.amount to 100, Zap>Core.range to 16, Core.Tune 2 to 24, Core.decay to 1
macro Bits: f1.character to 95
macro Spring: Reverb.mix to 65, Reverb.decay to 5
macro Repeat: Delay.mix to 60, Delay.feedback to 85
macro Ground: Core.level by +9, Core.Sub to 100, f1.cutoff to 700
macro Burn: Drive.amount to 36, Drive.output to -9
random 2: rate 4.50, smooth 70, seed 497
route random 2 > f1.cutoff 7, both
route random 2 > Zap.fine 9, both
route random 2 > Core.fine -7, both
route random 2 > Fizz.level 5, both
set Drift 10, Analog 30, Voice spread 15
)",
R"(Thunder Step
A single clap of near thunder, then the sky rolls away. Try Rain and a low key.
thunder, storm, sky, huge
main 8.0 6.7
layer Clap: Legion / Snare drum, Noise 90, Shell 20, Decay 45, mix 2, level -16.9, octave -1, amp 0 0.35 0 0.2, Grit 40
layer Tear: Idol, Level 1 0, Noise 100, Colour 0.2, mix -4, level 2.0, amp 0 0.9 0 0.4
layer Roll: Legion / Wandering wave, Points 85, Height walk 90, Time walk 80, mix -4, level 0.2, octave -4, delay 0.1, amp 0.25 3.6 0 1.5
layer Earth: Legion / Bass drum, Attack 5, Brightness 20, Decay 95, mix -3, level -2.6, octave -3, semitone 5, key follow 40, amp 0 2.5 0 1, to effects
tie Roll > Tear ring 85, dry 10
tie Clap > Roll duck 70, threshold -34, release 700
tie Tear > Earth fm 40, range 4, tone 800
random 1: rate 7, smooth 60
route random 1 > Roll.level -22
route random 1 > Roll.pan 45, both
filter 1: OTA low-pass 12, cutoff 6500, drive 5
env 2: attack 0.02, decay 2.5, sustain 0, curve 40
route env 2 > f1.cutoff -45, offset -100
fx Delay: Dark, ms, 1 time 0.7, 1 level 60, 2 time 1.1, 2 level 45, 3 time 1.7, 3 level 35, 1 pan -70, 2 pan 60, feedback 15, mix 25
fx Reverb: Cave, size 80, decay 4.5, high decay 0.3, low decay 1.5, mix 32
gesture 4: once, key C3
macro Near: Clap.level by +6, Clap.Grit to 100
macro Roll: Roll.level by +6
macro Far: Delay.high cut to 500, Clap.level by -19, Tear.level by -12
macro Rain: Tear.decay to 5, Tear.Colour to 2.5, Tear.level by +5
macro Valley: Delay.mix to 65, Delay.feedback to 60
macro Sky: Reverb.mix to 70, Reverb.decay to 18
macro Quake: Earth.level by +11, Tear>Earth.amount to 100
macro Brief: Roll.decay to 0.4, Tear.decay to 0.15, Earth.decay to 0.4
random 2: rate 5.00, smooth 64, seed 819
route random 2 > f1.cutoff 5, both
route random 2 > Clap.fine 5, both
route random 2 > Tear.fine -7, both
route random 2 > Earth.level 3, both
fx Drive: Tape, amount 3, bias 29
set Drift 11, Analog 27, Voice spread 17
)",
R"(Choir Slam
A wall of voices cut by a drum and left in the vault. Try fifths, and Vowel by hand.
voices, dark, ritual, tonal
main 8.0 1.7
layer Drum: Iron / Drum / Skin / Mallet, Hardness 60, Contact 2, Decay 1, Size -9, Noise 25, mix 0, level 2.0, amp 0 1 0 0.5
layer Men: Choir / Bass / Hard / from A / to U, Count 8, Scatter 26, Timing 15, Tension 85, mix -7, level -3.0, octave -1, amp 0.002 1.1 0 0.5
layer Women: Choir / Alto / Hard / from E / to A, Count 5, Scatter 18, Air 45, Timing 10, mix -10, level -6.6, amp 0.002 0.8 0 0.4
layer Breath: Legion / Snare drum, Noise 95, Shell 55, Decay 60, mix -10, level -16.2, amp 0 0.4 0 0.2
tie Breath > Men vocode 45, bands 28
tie Drum > Men duck 40, threshold -30, release 90
tie Drum > Women strike 70, own 100
tie Men > Women ring 25, bias 60
env 2: attack 0, decay 0.7, sustain 0
route env 2 > Men.Vowel to 100
route env 2 > Women.Vowel to 80
filter 1: Vowel Ee to Oo, cutoff 1100, reso 25, mix 35
fx Afterimage: fade 4, smear 55, focus -44, mix 35
fx Reverb: Hall, size 65, decay 4.5, mix 30
gesture 1.6: once, key C3, pitch 0:2 0.06:0 0.6:0 1:-1
macro Vowel: f1.cutoff to 3500, f1.mix to 100
macro Crowd: Women.level by +9, Women.Scatter to 50, Men.Scatter to 50
macro Drum: Drum.level by +5, Drum.Size to -18
macro Whisper: Breath>Men.amount to 100, Women.Air to 100, Breath.level by +8
macro Image: Afterimage.mix to 90, Afterimage.fade to 12
macro Vault: Reverb.mix to 65, Reverb.decay to 13
macro Throat: Men.Throat to -11, Women.Throat to -10
macro Cut: Men.decay to 0.15, Women.decay to 0.12
random 2: rate 6.00, smooth 46, seed 272
route random 2 > f1.cutoff 4, both
route random 2 > Drum.fine 6, both
route random 2 > Men.fine -8, both
route random 2 > Breath.level 3, both
fx Drive: Tape, amount 4, bias 23
set Drift 13, Analog 29, Voice spread 9
)",
R"(Coffin Lid
Wood on wood, a box of air below, and nails that complain. Try Nails and slow repeats.
wood, box, close, horror
main 8.0 4.2
layer Lid: Iron / Plate / Wood / Hand, Hardness 40, Contact 2.5, Decay 0.25, Damping 55, Size -8, Noise 15, mix 0, level 2.0, amp 0 0.4 0 0.25
layer Air: Breath / Flute, Pressure 0.5, Hiss 60, Chiff 80, mix -10, level -13.9, octave -2, amp 0.003 0.35 0 0.25
layer Nails: Strings / Bowed / Steel, Speed 9, Force 88, Rosin 90, Place 5, Buzz 20, mix -17, level -23.5, octave 1, delay 0.16, amp 0.05 0.35 0 0.2
layer Knock: Legion / Struck body, Material 12, Brightness 30, Damping 75, mix -4, level -2.2, octave -1, amp 0 0.4 0 0.2
tie Lid > Air excite 80, own 30
tie Air > Lid vocode 50, bands 12, formant -4
tie Lid > Knock strike 90, own 0, delay 38, threshold -50, after 8, response 40
tie Nails > Knock excite 60, tone 5000
filter 1: Pipe, cutoff 160, reso 55, character 10, mix 50
fx EQ: Low shelf 90 4 0.7, Bell 380 3 1.5, High shelf 7000 -4 0.7
fx Reverb: Room, size 9, decay 0.55, mix 14
lfo 1: Triangle, rate 6, rise 0.2
route lfo 1 > Nails.Speed 14, both
gesture 0.9: once, key C3, pitch 0:0 0.2:0 0.7:2 1:-1
macro Nails: Nails.level by +8, Nails.decay to 1.2
macro Coffin: f1.reso to 90, f1.mix to 95
macro Earth: EQ.3 gain to -18, EQ.1 gain to 12, Lid.Hardness to 10
macro Crypt: Reverb.mix to 60, Reverb.size to 45, Reverb.decay to 4
macro Second: Knock.level by +5
macro Breath: Air.level by +5, Air.decay to 0.9
macro Child: Lid.Size to 8, Knock.octave to 1, f1.cutoff to 500
macro Rattle: Knock.Damping to 10, Knock.decay to 1.5
random 2: rate 4.75, smooth 53, seed 963
route random 2 > f1.cutoff 4, both
route random 2 > Lid.fine 8, both
route random 2 > Air.fine -6, both
route random 2 > Knock.level 4, both
fx Drive: Tape, amount 4, bias 24
set Drift 15, Analog 23, Voice spread 13
)",
R"(Pressure Burst
A valve lets go: a thump and a white jet of air. Try Jet, and velocity for the force.
air, steam, valve, industrial
main 8.0 12.0
layer Pop: Iron / Drum / Steel / Stick, Hardness 80, Contact 0.6, Decay 0.3, Noise 70, Size -5, mix 2, level 2.0, amp 0 0.3 0 0.2
layer Jet: Legion / Tuned noise, Filter 40, Clock 88, Resonance 15, mix -6, level -10.8, octave 1, amp 0.004 1.2 0 0.4, Spread 60
layer Whistle: Breath / Flute / Overblow 2, Pressure 1.1, Hiss 70, mix -6, level -19.3, octave 1, delay 0.05, amp 0.05 0.8 0 0.3
layer Chest: Legion / Folded sine, Curve 30, Fold 10, Lean 40, mix -4, level -10.0, octave -3, semitone 7, amp 0 0.35 0 0.2
tie Jet > Whistle excite 90, own 100
tie Pop > Jet duck 50, threshold -30, release 60
tie Chest > Pop fm 50
tie Jet > Chest fm 45, range 6, tone 2500
filter 1: State low to high, cutoff 900, reso 25, character 35
env 2: attack 0.02, decay 1, sustain 0, curve 20
route env 2 > f1.character 55
route env 2 > f1.cutoff to 4200
fx Chorus: Flanger, rate 0.3, depth 3, delay 2, feedback 55, mix 28
fx Compressor: threshold -22, ratio 4, attack 4, release 90
fx Reverb: Room, size 26, decay 1.2, mix 16
gesture 1.3: once, key C3, pitch 0:5 0.1:0 1:-9, level 0:1 0.7:0.85 1:0
fx Transient: Full range, attack -2, sustain 5
macro Jet: Jet.level by 2, Jet.decay to 2.5, Jet.Spread to 100
macro Whistle: Whistle.level by +3, Whistle.decay to 2, Whistle.Growl to 60
macro Thump: Chest.level by 1, Chest.decay to 0.9
macro Flange: Chorus.mix to 80, Chorus.feedback to 90
macro Choke: Jet.decay to 0.08, Whistle.decay to 0.08
macro Pipe: Jet.Resonance to 85, Jet.Filter to 20
macro Tunnel: Reverb.mix to 60, Reverb.decay to 5
macro Dark: Jet.High cut to 900, Whistle.level by -14
set Drift 11, Analog 22, Voice spread 17
)",
R"(Iron Gate
Bars swing shut and the chain follows. Try Chain, and rolls between two keys.
metal, gate, chain, prison
main 8.0 5.6
layer Bars: Legion / Scrap metal, Object 55, Hardness 62, Damping 30, mix -3, level -10.8, octave -1, amp 0 1.6 0 0.8, Spread 40
layer Post: Iron / Bar / Armour / Hammer / Rings on / Side 7, Hardness 75, Decay 2.5, Size -11, Couple 70, mix -5, level -13.1, amp 0 2 0 1
layer Chain: Legion / Shakers, Object 25, Shake 65, Decay 70, mix -5, level 2.0, delay 0.11, amp 0.02 1.1 0 0.5
layer Links: Legion / Hi-hat, Noise 20, Brightness 60, Decay 25, mix -9, level -18.7, delay 0.1, amp 0 1.2 0 0.4
layer Thud: Legion / Folded sine, Fold 25, Curve 60, mix -5, level -17.7, octave -3, amp 0 0.3 0 0.2, to effects
tie Chain > Links strike 90, own 0, threshold -40, hold 55, before 15
tie Bars > Post strike 90, own 0
tie Chain > Bars excite 65, colour 5, tone 8000
tie Post > Links ring 65
random 1: rate 14
route random 1 > Links.semitone 60, both
route random 1 > Links.pan 50, both
filter 1: State high-pass, cutoff 90
filter 2: Comb minus, cutoff 520, reso 35, character 50, mix 35
fx Transient: Full range, attack 4, sustain 4
fx Reverb: Cave, size 40, decay 2.8, mix 22
gesture 1.8: once, key C3
macro Chain: Chain.level by +5, Links.level by +10
macro Gaol: Reverb.mix to 60, Reverb.decay to 8
macro Heavy: Bars.octave to -2, Post.Size to -21, Thud.level by +7
macro Damped: Bars.Damping to 90, Post.Damping to 85, Bars.decay to 0.25, Post.decay to 0.2
macro Teeth: f2.mix to 100, f2.reso to 88
macro Swing: Chain.decay to 3, Links.decay to 3, Chain.Decay to 100
macro Bright: Bars.Hardness to 100, f1.cutoff to 1200
macro Rust: Post>Links.amount to 100, Bars.Grit to 85
random 2: rate 4.50, smooth 69, seed 290
route random 2 > f1.cutoff 4, both
route random 2 > Bars.fine 6, both
route random 2 > Post.fine -8, both
route random 2 > Thud.level 3, both
fx Drive: Tape, amount 4, bias 24
set Drift 13, Analog 27, Voice spread 16
)",
R"(Dust Hammer
A short, tight hit for cuts and logos, with a puff of dust. Try pairs an octave apart.
tight, tool, clean, short
main -1.7
layer Click: Legion / Two-tone FM, Ratio 82, Depth 70, Feedback 60, mix -4, level 2.0, octave 2, amp 0 0.02 0 0.02
layer Drum: Legion / Bass drum, Attack 85, Brightness 55, Decay 30, velocity 85, mix 0, level -5.2, octave -1, amp 0 0.35 0 0.2
layer Felt: Flame / Algorithm 5 / Waves Sine Half Sine Sine, Level 1 100, Level 2 60, Ratio 2 1.41, Level 3 40, Level 4 50, Ratio 3 0.5, Ratio 4 2.76, Depth 45, mix -9, level -8.5, octave -1, amp 0 0.22 0 0.15
layer Puff: Legion / Cymbal, Colour 30, Tone 25, Spread 70, mix -13, level 6.0, delay 0.02, amp 0.03 0.35 0 0.25, High cut 4500
tie Click > Drum strike 70, own 100
tie Drum > Felt fm 55, range 7
tie Drum > Puff duck 60, threshold -22, slope 4, release 60
filter 1: Ladder high-pass, cutoff 45, reso 25
fx Drive: Tape, amount 10
fx Transient: Full range, attack 5, sustain -3, Soft clip
fx Reverb: Plate, size 10, decay 0.7, mix 13
gesture 0.7: once, key C3, pitch 0:7 0.05:0 1:0
macro Dust: Puff.level by +5, Puff.decay to 1.8, Drum>Puff.amount to 0
macro Knock: Drum>Felt.amount to 100, Felt.level by +9
macro Long: Drum.Decay to 75, Drum.decay to 1.4
macro Thin: f1.cutoff to 320
macro Click: Click.level by +4, Click.decay to 0.06
macro Warm: Drive.amount to 30, Drive.tone to 2000, Drive.output to -8
macro Plate: Reverb.mix to 55, Reverb.decay to 3
macro Loose: Transient.sustain to 12, Drum.Attack to 20
random 2: rate 4.50, smooth 42, seed 990
route random 2 > f1.cutoff 5, both
route random 2 > Click.fine 8, both
route random 2 > Drum.fine -9, both
route random 2 > Puff.level 3, both
set Drift 9, Analog 22, Voice spread 15
)",
    };
}
