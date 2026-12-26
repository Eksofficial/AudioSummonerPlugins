#pragma once
// Cabal: factory presets, risers and falls. How they are written: CabalPresets.h. The gesture is as long as the way there; lane 1 is how far along it is, lane 2 is shut at the arrival.
namespace cnc::factory
{
    inline const char* const kRisers[] = {
R"(Kettle of Wrath
Four seconds from a simmer to a scream, and the lid comes off with a boom. Try Lid, and shorter lengths.
riser, steam, tension, hit, metal
main -3.5
layer Water: Idol, Level 1 0, Noise 100, Colour 0.3, Drift 6, velocity 80, mix -3, level -3.3, amp 0.4 1 100 0.05, to f1

layer Whistle: Breath / Flute / Slurred / Overblow 1, Pressure 1.2, Hiss 40, Bell 30, velocity 80, mix -1, level -5.6, octave 1, delay 0.8, amp 1.4 1 100 0.08, to f2
layer Second whistle: Idol, Shape 1 0.7, Level 1 80, Shape 2 1.1, Level 2 60, Tune 2 0.4, Noise 12, Colour 1.5, Drift 6, velocity 80, mix -5, level -8.0, octave 1, semitone 6, delay 1.6, amp 1.6 1 100 0.08, to f2
layer Lid: Iron / Plate / Steel / Hammer / Rings on, Hardness 85, Contact 0.5, Decay 2.2, Damping 25, Size -8, velocity 80, mix 3, level 1.2, delay 3.6, amp 0.001 1 100 1.6, to effects
layer Rattle: Iron / Plate / Steel / Stick / Rings on, Hardness 60, Decay 0.12, Damping 50, Size 2, velocity 80, mix -5, level -6.2, amp 0.001 1 100 0.1, to effects
layer Shaking: Idol, Shape 1 3, Level 1 100, amp 0 0.16 0 0.015, loop, mute, key follow 0
layer Burst: Idol, Shape 1 0.5, Level 1 70, Noise 90, Colour 0.6, Drift 6, delay 3.6, velocity 80, mix 2, level -3.9, octave -1, drive 7, amp 0.002 0.7 0 0.4, to effects
layer Boom: Legion / Bass drum, Attack 25, Brightness 20, Decay 75, velocity 85, mix 3, level 2.0, octave -2, semitone -5, delay 3.6, amp 0 2.0 0 1.5, to effects
tie Shaking > Rattle strike 65, own 0, threshold -36, hold 25, before 6
tie Whistle > Second whistle ring 50, bias 40
tie Water > Whistle excite 40
random 1: rate 9, smooth 40, seed 21
route random 1 > Whistle.fine 45, both, via lane 1
route random 1 > Shaking.level 12, both
route lane 1 > Shaking.decay to 0.05
route lane 1 > Rattle.level by 9
route lane 1 > f1.cutoff to 7000

route lane 2 > Water.level -60

route lane 2 > Whistle.level -60
route lane 2 > Second whistle.level -60
route lane 2 > Shaking.level -60
filter 1: OTA band-pass, cutoff 260, reso 22, drive 6
filter 2: State low-pass, cutoff 6000, reso 10, drive 8
set filter routing Parallel
fx Reverb: Plate, size 26, decay 2, mix 18
gesture 4: once, key C3, pitch 0:-9 0.35:-7 0.9:14:0.4 0.91:0 1:0, lane 1 0:0 0.9:1:0.45 1:1, lane 2 0:0 0.898:0 0.902:1 1:1, level 0:0.6 0.88:0.75 0.895:0.15 0.9:1 1:1
set Drift 19, Analog 20, Voice spread 20
random 2: rate 1.56, smooth 60, seed 879
route random 2 > f1.cutoff 2.9, both

fx Drive: Transformer, amount 5.4, bias 26
fx EQ: High shelf 10833 -4.8 0.7
macro Lid: Lid.level by 6, Lid.Decay to 8
macro Scream: Second whistle.level by 9, Whistle.level by 5, Second whistle.octave to 2, Water.level by -6
macro Rattle: Rattle.level by 9, Shaking.level by 6, Water.level by -8, Whistle.level by -5
macro Boil: Water.level by 8.8, Water.Colour to 1.4
macro Bigger pot: Lid.Size to -22, Burst.octave to -3, Whistle.octave to 0
macro Pressure: f2.drive to 20, f2.level to -5, f1.reso to 75
macro No lid: Lid.level by -40, Burst.level by -12
macro Kitchen: Reverb.mix to 55, Reverb.decay to 5
set Epic 76, Scale 6, Tail 22
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Bass 36, OTT 46, Clip 45
)",
R"(Up the Spire
Each stair a bell, each bell a step too high, until the big one tolls and the floor shakes. Try Stairs.
riser, bells, climb, tonal, gothic
main -3.8
layer Stair: Iron / Bell / Bronze / Mallet / Rings on, Hardness 60, Decay 1.2, Damping 25, velocity 80, mix 0, level -0.4, octave 1, amp 0.001 1 100 0.5
layer Foot: Idol, Shape 1 3, Level 1 100, amp 0 0.32 0 0.02, loop, mute, key follow 0
layer Wind: Idol, Level 1 0, Noise 100, Colour 0.9, Drift 7, velocity 80, mix -6, level -9.5, amp 0.5 1 100 0.1
layer Organ: Idol, Shape 1 1.8, Level 1 70, Shape 2 1.8, Level 2 70, Tune 2 7.05, Drift 7, velocity 80, mix -4, level -8.0, octave -1, amp 1.5 1 100 0.15
layer Voices: Choir / Alto / Soft / from U / to A, Count 5, Scatter 18, velocity 80, mix -4, level -2.6, delay 1, amp 1.8 1 100 0.2
layer Great bell: Iron / Bell / Bronze / Hammer / Rings on, Hardness 65, Contact 1.5, Decay 9, Damping 25, Size -5, velocity 80, mix 4, level 2.0, octave -1, delay 3.5, amp 0.001 1 100 3, to effects
layer Weight: Idol, Shape 1 0.4, Level 1 100, Drift 7, delay 3.5, velocity 80, mix 0, level -7.5, octave -2, drive 6, amp 0.003 0.9 0 0.6, to effects
layer Boom: Legion / Bass drum, Attack 25, Brightness 20, Decay 75, velocity 85, mix 3, level 1.2, octave -2, semitone -5, delay 3.5, amp 0 2.0 0 1.5, to effects
tie Foot > Stair strike 80, own 0, threshold -36, hold 40, before 6
tie Stair > Organ ring 40, bias 60, release 260
tie Organ > Voices vocode 35, bands 24
route lane 1 > Foot.decay to 0.08
route lane 1 > f1.cutoff to 7000
route lane 1 > Voices.Vowel to 100
route lane 2 > Foot.level -60
route lane 2 > Stair.level -60
route lane 2 > Wind.level -60
route lane 2 > Organ.level -60
route lane 2 > Voices.level -60
steps 1: rate 1/8, count 5, values 0 0.25 0.5833 0.4167 0.8333
route steps 1 > Stair.semitone to 12
filter 1: Ladder low-pass 12, cutoff 500, reso 15, drive 6
fx Reverb: Hall, size 60, decay 5, mix 24
gesture 4: once, key C3, pitch 0:-12 0.87:12 0.875:0 1:0, lane 1 0:0 0.87:1 1:1, lane 2 0:0 0.872:0 0.877:1 1:1, level 0:0.6 0.85:0.75 0.87:0.15 0.875:1 1:1
set Drift 21, Analog 28, Voice spread 20
random 2: rate 1.67, smooth 60, seed 57
route random 2 > f1.cutoff 2.5, both
fx Drive: Transformer, amount 4.6, bias 27
fx EQ: High shelf 11333 -4.8 0.7
macro Stairs: Stair.level by 7, Foot.decay to 0.15
macro Great bell: Great bell.level by 5, Great bell.Decay to 20
macro Congregation: Voices.level by 9, Voices.Count to 8, Organ.level by -8, Wind.level by -6
macro Organ: Organ.level by 10, Organ.drive to 8
macro Vertigo: Organ.Tune 2 to 6, Voices.Scatter to 50, Stair.Stretch to 35
macro Gale: Wind.level by 14, f1.reso to 60
macro Pit: Great bell.octave to -2, Weight.octave to -3, Stair.octave to 0
macro Tower: Reverb.mix to 60, Reverb.decay to 12
set Epic 76, Scale 6, Tail 22
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Delay: Stones: Spell Trail, mix 15
set Bass 36, OTT 46, Clip 45
)",
R"(It Surfaces
Bowed bronze climbs out of a rumbling deep for three seconds, and then it is standing in the room. Try Bow and Claws.
riser, horror, bronze, scream, water
main -4.4
layer Rods: Legion / Water rods, Water 45, Bow 38, Rods 60, velocity 80, mix 0, level -12.9, octave -1, amp 0.5 1 100 0.03, to f1, pan -30
layer Claws: Legion / Water rods, Water 75, Bow 45, Rods 90, velocity 80, mix -3, level -12.5, semitone 1, amp 1.2 1 100 0.03, to f1, pan 35
layer Below: Idol, Shape 1 1.8, Level 1 80, Tune 1 -0.08, Shape 2 2.1, Level 2 75, Tune 2 0.09, Noise 12, Drift 7, velocity 80, mix -3, level -14.8, octave -2, drive 8, amp 0.8 1 100 0.03, to f1
layer Impact: Iron / Plate / Bronze / Hammer / Rings on, Hardness 70, Contact 1, Decay 2.6, Damping 25, Size -12, velocity 90, mix 5, level 2.0, octave -1, delay 3.18, amp 0.001 1 100 2.6, to effects
layer Weight: Idol, Shape 1 0.3, Level 1 100, Drift 5, velocity 90, delay 3.18, mix 4, level -4.1, octave -2, drive 8, amp 0.002 1.1 0 0.8, to effects
layer Ringing: Legion / Water rods, Water 60, Bow 32, Rods 60, velocity 90, mix 2, level -7.0, delay 3.15, amp 0.1 3.5 0 3, to effects
layer Boom: Legion / Bass drum, Attack 25, Brightness 20, Decay 75, velocity 85, mix 3, level 1.8, octave -2, semitone -5, delay 3.18, amp 0 2.0 0 1.5, to effects
layer Rumble: Legion / Falling grains, Scatter 80, Grains 75, Direction 75, velocity 85, mix -6, level -10.4, octave -3, amp 3.1 1 100 0.05, to effects

tie Below > Rods excite 95, own 40
tie Rods > Claws ring 60, bias 35
tie Rods > Below vocode 70, bands 24
random 1: rate 5.3, smooth 30, seed 331
route random 1 > Rods.Bow 14, both
route random 1 > Claws.fine 30, both
route lane 1 > Rods.Bow to 72
route lane 1 > Claws.level by 7
route lane 1 > f1.cutoff to 7000
route lane 2 > Rods.level -80
route lane 2 > Claws.level -80
route lane 2 > Below.level -80
filter 1: Ladder low-pass 12, cutoff 500, reso 24, drive 9
fx Drive: Tape, amount 6, bias 30
fx Reverb: Cave, size 36, decay 2.6, mix 20
fx EQ: High shelf 10800 -3.5 0.7
gesture 3.6: once, key C3, pitch 0:-9 0.87:7:-0.3 0.885:0 1:0, lane 1 0:0 0.87:1:0.35 1:1, lane 2 0:0 0.872:0 0.878:1 1:1
set Drift 26, Analog 32
macro Bow: Rods.Bow to 100, Rods.level by 5, Below.drive to 16
macro Claws: Claws.level by 9, Claws.Rods to 100
macro Water: Rods.Water to 100, Claws.Water to 100, Ringing.Water to 100, Claws.semitone to 6
macro Below: Below.level by 9, Below.octave to -1
macro Standing: Weight.level by 5, Weight.decay to 2.4, Impact.Size to -24
macro Bronze: Impact.level by 5, Impact.Decay to 8, Ringing.level by 5
macro Never lands: Impact.level by -40, Weight.level by -40, Ringing.level by 3
macro Cavern: Reverb.mix to 60, Reverb.decay to 9
route lane 2 > Rumble.level -80
set Epic 76, Scale 6, Tail 22
set Voices 8
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Bass 36, OTT 46, Clip 45
)",
R"(Rope Tightens
Fibres take the load one at a time, until they do not, and the beam comes down. Try Snap and Creak.
riser, rope, strain, wood, snap
main -2.9
layer Creak: Strings / Bowed / Gut / Two / Apart 70, Speed 3, Force 100, Rosin 100, Size -6, Body mix 80, Stiffness 40, velocity 80, mix 0, level -15.3, octave -1, drive 6, amp 0.3 1 100 0.02
layer Low creak: Strings / Bowed / Gut, Speed 1.6, Force 100, Rosin 90, Size -12, Body mix 100, velocity 80, mix -4, level -15.8, octave -2, amp 0.6 1 100 0.02, pan -30
layer Fibre: Iron / Bar / Wood / Stick / Rings on, Hardness 80, Contact 0.3, Decay 0.06, Damping 60, velocity 80, mix -4, level 1.7, octave 1, amp 0.001 1 100 0.1, pan 30, to effects
layer Ticks: Idol, Shape 1 3, Level 1 100, amp 0 0.42 0 0.015, loop, mute, key follow 0
layer Load: Idol, Shape 1 1.3, Level 1 70, Shape 2 1.6, Level 2 70, Tune 2 0.3, Noise 20, Colour 0, Drift 6, velocity 80, mix -4, level -21.3, octave -2, amp 2 1 100 0.02
layer Snap: Strings / Plucked / Gut / Two / Apart 100, Place 3, Force 100, Decay 0.8, Buzz 60, Damping 50, velocity 80, mix 4, level -4.9, octave -1, delay 3, amp 0.001 1 100 0.6, drive 8, to effects
layer Beam: Iron / Plate / Wood / Hammer / Rings on, Hardness 50, Decay 0.6, Damping 40, Size -14, delay 3, velocity 80, mix 3, level 2.0, octave -1, amp 0.001 1 100 0.8, to effects
layer Boom: Legion / Bass drum, Attack 25, Brightness 20, Decay 75, velocity 85, mix 3, level -5.8, octave -2, semitone -5, delay 3, amp 0 2.0 0 1.5, to effects
tie Ticks > Fibre strike 75, own 0, threshold -36, hold 30, before 6
tie Load > Creak ring 55, bias 35
tie Creak > Low creak excite 60, own 60
tie Snap > Beam excite 100, own 0
random 1: rate 7, smooth 20, seed 17
route random 1 > Creak.Speed 25, both
route random 1 > Low creak.Speed 25, both
route random 1 > Ticks.decay 7, both
route random 1 > Fibre.Size 25, both
route lane 1 > Ticks.decay to 0.06
route lane 1 > Creak.level by 8
route lane 1 > f1.cutoff to 6000
route lane 2 > Creak.level -80
route lane 2 > Low creak.level -80
route lane 2 > Load.level -80
route lane 2 > Ticks.level -80
filter 1: State low-pass, cutoff 700, reso 12, drive 7
fx Reverb: Room, size 24, decay 1.1, mix 16
gesture 3.4: once, key C3, pitch 0:-7 0.88:8:-0.3 0.885:0 1:-6, lane 1 0:0 0.88:1:0.3 1:1, lane 2 0:0 0.878:0 0.884:1 1:1
set Drift 16, Analog 32, Voice spread 18
random 2: rate 1.77, smooth 60, seed 559
route random 2 > f1.cutoff 3.5, both
fx Drive: Tape, amount 6.8, bias 30
fx EQ: High shelf 10166 -4.6 0.7
macro Snap: Snap.octave to -2, Snap.Decay to 4, Snap.Buzz to 100, Snap.Damping to 10, Beam.level by -8
macro Creak: Creak.level by 6, Low creak.level by 9
macro Fibres: Fibre.level by 13, Ticks.decay to 0.2
macro Cable: Creak.Stiffness to 100, Fibre.Size to 14, Fibre.Damping to 0, Fibre.Decay to 0.4, Creak.level by -10, Snap.Stiffness to 60
macro Hull: Low creak.level by 9, Beam.Size to -24, Load.level by 6
macro Slow: Creak.Speed to 1, Creak.Force to 60
macro It holds: Snap.level by -40, Beam.level by -40, Load.level by 12, Low creak.level by 6, Fibre.level by 5
macro Ship hold: Reverb.mix to 60, Reverb.decay to 4
set Epic 76, Scale 6, Tail 22
set Voices 7
fx Delay: Dark, ms, 1 time 0.29, 1 level 55, feedback 40, mix 16
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Bass 36, OTT 46, Clip 45
)",
R"(Turbine Wakes
Something enormous spins up through every wrong frequency and catches with a slam. Try Catch and Blades.
riser, turbine, engine, power, sci-fi
main -3.0
layer Rotor: Idol, Shape 1 2, Level 1 80, Shape 2 2.4, Level 2 70, Tune 2 0.18, Drift 10, velocity 90, mix 0, level -7.2, octave -2, drive 6, amp 0.8 1 100 0.3
layer Whine: Idol / FM 20, Shape 1 0.8, Level 1 70, Shape 2 1.2, Level 2 50, Tune 2 19, Drift 10, velocity 90, mix -7, level -10.6, octave 1, amp 1.6 1 100 0.25, pan 25
layer Blades: Idol, Level 1 0, Noise 100, Colour 0.9, Drift 10, velocity 90, mix -3, level -6.7, amp 0.8 1 100 0.3
layer Chop: Idol, Shape 1 1, Level 1 100, octave -4, mute, amp 0.1 1 100 0.4
layer Casing: Iron / Plate / Steel / Hammer / Rings on, Hardness 45, Decay 1.4, Damping 35, Size -16, velocity 90, mix -5, level -6.8, octave -1, amp 0.4 1 100 0.9
layer Catch: Idol, Shape 1 2.6, Level 1 90, Shape 2 2, Level 2 90, Tune 2 -11.9, Sub 70, Noise 25, Colour 0.4, Drift 10, delay 3.9, velocity 90, mix 4, level -3.9, octave -2, drive 9, amp 0.003 1.1 30 0.7, to f2
layer Clutch: Iron / Plate / Armour / Hammer / Rings on, Hardness 75, Decay 1.8, Damping 30, Size -12, velocity 90, mix 2, level 2.0, delay 3.88, amp 0.001 1 100 1.2, to effects
layer Boom: Legion / Bass drum, Attack 45, Brightness 20, Decay 75, velocity 90, mix 3, level -1.1, octave -2, semitone -5, delay 3.88, amp 0 2.0 0 1.5, to effects
tie Chop > Blades ring 100, bias 5
tie Rotor > Casing excite 90, own 0
tie Chop > Whine ring 45, bias 45
tie Clutch > Catch fm 25, range 3, tone 1500
route lane 1 > f1.cutoff to 7500
route lane 1 > f1.reso to 45
route lane 2 > Rotor.level by -12
route lane 2 > Whine.level by -20
route lane 2 > Blades.level by -9
lfo 1: Sine, rate 3.1
route lfo 1 > Rotor.fine 25, both, via lane 1
filter 1: Ladder low-pass 24, cutoff 170, reso 15, drive 9
filter 2: Ladder low-pass 12, cutoff 1500, reso 15, drive 8
set filter routing Parallel
env 2: attack 0.01, decay 0.6, sustain 0, delay 3.9
route env 2 > f2.cutoff 25
fx Compressor: threshold -20, ratio 2.5, attack 15, release 180, makeup 3
fx Reverb: Hall, size 46, decay 2.6, mix 16
gesture 4.6: once, key C3, pitch 0:-24 0.84:19:-0.25 0.85:0 1:0, lane 1 0:0 0.84:1:0.25 1:0.8, lane 2 0:0 0.84:0 0.86:1 1:1, level 0:0.4 0.8:0.75 0.835:0.1 0.843:1 1:1
set Drift 18, Analog 25, Voice spread 10
random 2: rate 1.88, smooth 60, seed 421
route random 2 > f1.cutoff 3.7, both
fx Drive: Tape, amount 4.8, bias 38
fx EQ: High shelf 10500 -3.4 0.7
macro Catch: Catch.level by 5, Catch.drive to 20
macro Blades: Blades.level by 10
macro Whine: Whine.level by 13
macro Casing: Casing.level by 12, Casing.Decay to 6, Blades.level by -8
macro Lower: Rotor.octave to -3, Catch.octave to -3, Whine.octave to 0
macro Uneven: lfo 1.rate to 9, Rotor.Tune 2 to 1.2, Chop.octave to -2, Whine.level by 5
macro Misfire: Catch.level by -24, Clutch.level by 6
macro Dam: Reverb.mix to 60, Reverb.decay to 7
set Epic 76, Scale 6, Tail 22
set Voices 10
set Bass 36, OTT 46, Clip 45
)",
R"(To the Edge
A choir walks up a scale that has no top, a drum and a drop answer, and there is only air. Try Sour and Edge.
riser, choir, epic, tension, drop
main -3.0
layer Tenors: Choir / Tenor / Soft / from U / to A, Count 6, Scatter 14, Tension 60, velocity 80, mix -1, level -9.8, octave -1, amp 0.8 1 100 0.08
layer Altos: Choir / Alto / Soft / from O / to E, Count 6, Scatter 16, Tension 65, velocity 80, mix 0, level -13.4, semitone 3, delay 0.8, amp 1 1 100 0.08, pan 25
layer Basses: Idol, Shape 1 2, Level 1 80, Shape 2 2, Level 2 80, Tune 2 0.14, Sub 40, Drift 6, velocity 80, mix -3, level -19.1, octave -2, amp 1.2 1 100 0.08
layer Tremble: Strings / Bowed / Steel / Two / Apart 30 / Turns, Speed 35, Force 55, Rosin 70, velocity 80, mix -4, level -13.4, octave 1, semitone 6, delay 1.5, amp 1.4 1 100 0.08, pan -30
layer Edge: Iron / Drum / Skin / Hammer / Rings on, Hardness 60, Decay 2.6, Damping 20, Size -16, velocity 80, mix 4, level 2.0, octave -1, delay 3.9, amp 0.001 1 100 2, to effects
layer Drop: Idol, Shape 1 0.2, Level 1 100, Drift 6, delay 3.9, velocity 80, mix 3, level -17.8, octave -1, drive 7, amp 0.002 1.6 0 0.8, to effects
layer Gasp: Choir / High / Breath / from A / to U, Count 3, Air 100, Glide 900, delay 4, velocity 80, mix -7, level -16.9, amp 0.05 0.9 0 0.7, to effects
layer Boom: Legion / Bass drum, Attack 25, Brightness 20, Decay 75, velocity 85, mix 3, level -4.7, octave -2, semitone -5, delay 3.9, amp 0 2.0 0 1.5, to effects
tie Basses > Tenors ring 30, bias 65
tie Tenors > Tremble vocode 45, bands 26
tie Edge > Gasp vocode 25, bands 16
tie Tremble > Altos fm 8, range 1
env 2: attack 0.001, decay 1.5, sustain 0, delay 3.9
route env 2 > Drop.octave to 1
lfo 1: Triangle, rate 11
route lfo 1 > Tremble.level 9, both
route lane 1 > Tenors.Vowel to 100
route lane 1 > Altos.Vowel to 100
route lane 1 > f1.cutoff to 9000
route lane 1 > lfo 1.rate to 17
filter 1: OTA low-pass 12, cutoff 600, reso 10, drive 6
fx Reverb: Hall, size 70, decay 4, mix 24
gesture 4.5: once, key C3, pitch 0:-8 0.2:-5 0.4:-1 0.6:2 0.8:6 0.865:9 0.87:0 1:0, level 0:0.4 0.83:0.8 0.86:0.1 0.866:1 1:1, lane 1 0:0 0.86:1 1:1
set Drift 20, Analog 28, Voice spread 13
random 2: rate 1.24, smooth 60, seed 754
route random 2 > f1.cutoff 2.4, both
fx Drive: Tape, amount 5.0, bias 29
fx EQ: High shelf 11166 -3.8 0.7
macro Sour: Altos.semitone to 1, Tremble.semitone to 1, Tenors.Scatter to 50
macro Edge: Edge.level by 6, Edge.octave to 1, Edge.Hardness to 100, Edge.Decay to 6, Drop.level by -10, Boom.level by -12
macro Strings: Tremble.level by 11
macro Cellos: Basses.level by 9, Basses.drive to 12
macro Children: Tenors.octave to 0, Altos.octave to 1, Tenors.level by -3
macro Deep drop: Drop.octave to -2, Drop.release to 3, Edge.Size to -24, Edge.Decay to 8, Gasp.level by -10
macro No ground: Drop.level by -40, Edge.level by -40, Gasp.level by 9, Gasp.decay to 3
macro Cathedral: Reverb.mix to 60, Reverb.decay to 11
set Epic 81, Scale 7, Tail 22
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Delay: Stones: Falling Stars, mix 15
set Bass 36, OTT 46, Clip 45
)",
R"(Clockwork Panic
Every wheel in the case runs away at once and the spring lets go. Try Gears.
riser, clock, mechanical, fast, comic
main -3.2
layer Tick: Iron / Bar / Steel / Stick / Rings on, Hardness 90, Contact 0.2, Decay 0.12, Damping 35, velocity 80, mix 0, level 1.5, octave 1, amp 0.001 1 100 0.08, pan -35
layer Tock: Iron / Bar / Bronze / Stick / Rings on, Hardness 65, Contact 0.5, Decay 0.2, Damping 40, Size -5, velocity 80, mix 0, level -2.5, amp 0.001 1 100 0.08, pan 35
layer First: Idol, Shape 1 3, Level 1 100, amp 0 0.4 0 0.01, loop, mute, key follow 0
layer Other: Idol, Shape 1 3, Level 1 100, delay 0.2, amp 0 0.43 0 0.01, loop, mute, key follow 0
layer Winding: Idol, Shape 1 2.8, Level 1 60, Width 1 10, Noise 15, Colour 1.4, Drift 9, velocity 80, mix -6, level -1.4, octave -1, amp 0.5 1 100 0.03
layer Alarm: Iron / Bell / Steel / Stick / Rings on, Hardness 90, Contact 0.2, Decay 0.8, Damping 15, Size 4, velocity 80, mix 1, level -7.3, octave 1, amp 0.001 1 100 0.8, to effects
layer Clapper: Idol, Shape 1 3, Level 1 100, delay 2.75, amp 0 0.05 0 0.01, loop, mute, key follow 0
layer Spring: Strings / Plucked / Wire / Two / Apart 60 / Ring, Place 8, Force 100, Decay 2.6, Buzz 80, Stiffness 70, velocity 80, mix 4, level 2.0, octave -2, amp 0.001 1 100 1.4, to effects
tie First > Tick strike 85, own 0, threshold -36, hold 12, before 6
tie Other > Tock strike 85, own 0, threshold -36, hold 12, before 6
tie Clapper > Spring strike 100, own 0, threshold -36, hold 500, before 6
tie Clapper > Alarm strike 80, own 0, threshold -36, hold 15, before 6
tie Tick > Winding ring 55, bias 45, release 40
tie Spring > Alarm ring 30, bias 70
route lane 1 > First.decay to 0.035
route lane 1 > Other.decay to 0.041
route lane 1 > Tick.Size to 10
route lane 1 > Tock.Size to 6
route lane 1 > f1.cutoff to 6000
route lane 2 > First.level -80
route lane 2 > Other.level -80
route lane 2 > Winding.level -80
route lane 3 > Clapper.level -80
env 2: attack 0.02, decay 1.2, sustain 0, delay 2.75
route env 2 > Spring.Size -30
filter 1: State low to high, cutoff 900, reso 15, character 10, drive 5
fx Reverb: Room, size 10, decay 0.6, mix 14
gesture 3.4: once, key C3, pitch 0:0 0.8:9:0.3 0.81:0 1:0, level 0:0.6 0.8:1 1:1, lane 1 0:0 0.8:1:-0.2 1:1, lane 2 0:0 0.8:0 0.81:1 1:1, lane 3 0:0 0.95:0 0.96:1 1:1
set Drift 21, Analog 23, Voice spread 21
random 2: rate 1.03, smooth 60, seed 458
route random 2 > f1.cutoff 3.3, both
fx Drive: Tube, amount 3.6
fx EQ: High shelf 11333 -5.0 0.7
macro Gears: Winding.level by 12, Winding.drive to 10
macro Spring: Spring.Size to -12, Spring.Decay to 8, Spring.octave to -1
macro Alarm: Alarm.level by 9, Alarm.octave to 2
macro Watch: Tick.octave to 3, Tock.octave to 2, Alarm.octave to 2, Spring.octave to 0
macro Tower clock: Tick.octave to -1, Tock.octave to -2, Alarm.octave to -1
macro Wooden: Tick.Damping to 95, Tock.Damping to 95, Winding.Colour to 0.4
macro Stopped: Alarm.level by -40, Spring.level by -14
macro Hallway: Reverb.mix to 60, Reverb.decay to 3
set Epic 58, Scale 3, Tail 22
set Voices 8
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Bass 36, OTT 46, Clip 45
)",
R"(Dawn Reversed
Light runs backwards into the horizon and shuts like a great stone door. Try Glass and Door.
riser, reverse, swell, bright, cinematic
main -2.5
layer Light: Codex / Glass Rim / Spectral, Frame 0, Spread 5, velocity 80, mix 0, level -13.8, amp 2.3 0.02 0 0.02, curve -75, voices 4, detune 14
layer Strings: Idol, Shape 1 2, Level 1 70, Shape 2 2, Level 2 70, Tune 2 0.13, Drift 6, velocity 80, mix -1, level -16.6, amp 2.3 0.02 0 0.02, curve -65, voices 2, detune 16
layer Glass: Iron / Bell / Glass / Stick / Rings on, Hardness 85, Contact 0.2, Decay 0.7, Damping 10, velocity 80, mix -4, level -17.2, octave 2, amp 0.001 1 100 0.1, pan 30
layer Beads: Idol, Shape 1 3, Level 1 100, amp 0 0.21 0 0.01, loop, mute, key follow 0
layer Breath: Idol, Level 1 0, Noise 100, Colour 1.2, Drift 6, velocity 80, mix -4, level -19.1, amp 2.3 0.02 0 0.02, curve -85
layer Door: Iron / Plate / Stone / Hammer / Rings on, Hardness 50, Contact 1.5, Decay 0.9, Damping 40, Size -14, velocity 80, mix 4, level 2.0, octave -1, delay 2.32, amp 0.001 1 100 1, to effects
layer Below: Idol, Shape 1 0.3, Level 1 100, Drift 6, delay 2.32, velocity 80, mix 3, level -16.6, octave -2, drive 6, amp 0.002 0.7 0 0.4, to effects
layer Boom: Legion / Bass drum, Attack 25, Brightness 20, Decay 75, velocity 85, mix 3, level -11.1, octave -2, semitone -5, delay 2.32, amp 0 2.0 0 1.5, to effects
tie Beads > Glass strike 60, own 0, threshold -36, hold 25, before 3
tie Light > Strings ring 35, bias 55
tie Strings > Breath vocode 70, bands 28, unvoiced 25
tie Glass > Light fm 25, range 3
random 1: rate 14, seed 6
route random 1 > Glass.semitone 25, both
route random 1 > Beads.level 10, both
route lane 1 > Light.Frame to 100
route lane 1 > Beads.decay to 0.05
route lane 1 > f1.cutoff to 9000
route lane 2 > Beads.level -80
filter 1: State low-pass, cutoff 800, reso 14, drive 5
fx Afterimage: fade 1.6, smear 70, focus -40, bend 10, mix 20
fx Reverb: Plate, size 32, decay 2, mix 18
gesture 2.7: once, key C3, pitch 0:12 0.85:0:-0.3 1:0, lane 1 0:0 0.85:1 1:1, lane 2 0:0 0.85:0 0.86:1 1:1, level 0:0.8 0.845:0.7 0.856:0.2 0.86:1 1:1
set Drift 18, Analog 24, Voice spread 16
random 2: rate 0.71, smooth 60, seed 24
route random 2 > f1.cutoff 3.1, both
fx Drive: Transformer, amount 5.6, bias 26
fx EQ: High shelf 10500 -4.2 0.7
macro Glass: Glass.level by 13
macro Door: Door.level by 6, Door.Decay to 4, Door.Damping to 10, Below.level by -8
macro Orchestra: Strings.level by 6, Strings.octave to -1
macro Air: Breath.level by 10
macro Stays open: Door.level by -40, Below.level by -14
macro Violet: Strings.Tune 2 to 3, Light.semitone to -5
macro Blinding: f1.cutoff to 3500, Light.level by 5
macro Afterglow: Afterimage.mix to 80, Afterimage.fade to 9
set Epic 71, Scale 5, Tail 22
set Voices 10
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Bass 36, OTT 46, Clip 45
)",
R"(The Long Drop
A body of sound goes over the edge; you hear it hit, hard and deep, three seconds later. Try Bottom.
fall, drop, impact, whistle, deep
main -3.3
layer Body: Idol, Shape 1 1.2, Level 1 80, Shape 2 1.2, Level 2 80, Tune 2 0.2, Noise 8, Drift 6, velocity 80, mix 0, level -20.7, octave 1, amp 0.03 1 100 0.03, to f1
layer Air: Idol, Level 1 0, Noise 100, Colour 0.9, Drift 6, velocity 80, mix -4, level -21.5, amp 0.3 1 100 0.03, to f1
layer Cry: Choir / Tenor / Hard / from A / to U, Count 1, Tension 90, Air 30, Vibrato 60, Rate 7, velocity 80, mix -5, level -19.0, amp 0.03 1 100 0.03, to f1, pan 20
layer Bottom: Idol, Shape 1 0.4, Level 1 100, Noise 25, Colour 0, Drift 6, delay 3.2, velocity 80, mix 4, level -18.8, octave -2, drive 10, amp 0.002 1.3 0 0.7, to effects
layer Ground: Iron / Plate / Stone / Hammer / Rings on, Hardness 70, Decay 0.7, Damping 45, Size -14, velocity 80, mix 3, level 2.0, octave -1, delay 3.2, amp 0.001 1 100 0.9, to effects
layer Dirt: Legion / Scrap metal, Object 15, Hardness 30, Damping 80, High cut 5000, velocity 80, mix -3, level -21.8, octave -1, amp 0.001 1 100 0.8, to effects
layer Settling: Idol, Shape 1 3, Level 1 100, delay 3.3, amp 0 0.13 0 0.02, loop, mute, key follow 0
layer Boom: Legion / Bass drum, Attack 40, Brightness 20, Decay 75, velocity 85, mix 2, level -11.3, octave -2, semitone -5, delay 3.2, amp 0 2.0 0 1.5, to effects
tie Settling > Dirt strike 60, own 0, threshold -36, hold 40, before 6
tie Body > Air vocode 45, unvoiced 40, bands 20
tie Air > Cry ring 45, bias 45
tie Ground > Bottom fm 25, range 3, tone 900
random 1: rate 17, seed 90
route random 1 > Settling.level 20, both
route random 1 > Dirt.Object 20, both
lfo 1: Sine, rate 7
route lfo 1 > Body.fine 40, both, via lane 1
route lane 1 > f1.cutoff to 500
route lane 1 > Body.pan to -30
route lane 1 > Body.level by -9
route lane 1 > Cry.level by -13
filter 1: State low-pass, cutoff 7000, reso 15, drive 6
fx Reverb: Cave, size 70, decay 3.6, mix 22
gesture 3.9: once, key C3, pitch 0:0 0.08:1 0.81:-36:0.35 0.82:0 1:0, level 0:1 0.8:0.6 0.81:0 0.815:1 1:1, lane 1 0:0 0.8:1 1:1
set Drift 17, Analog 22, Voice spread 10
random 2: rate 0.60, smooth 60, seed 460
route random 2 > f1.cutoff 2.9, both
fx Drive: Tape, amount 4.6, bias 30
fx EQ: High shelf 10333 -3.4 0.7
macro Bottom: Bottom.level by 5, Bottom.octave to -3
macro Cry: Cry.level by 12, Body.level by -8
macro Wind: Air.level by 11
macro Rubble: Dirt.level by 11, Settling.decay to 0.05, Bottom.level by -4
macro Bomb: Body.Shape 1 to 0, Body.Shape 2 to 0, Cry.level by -40, Bottom.drive to 20
macro Water below: Ground.Damping to 100, Ground.Hardness to 5, Bottom.Colour to 2, Bottom.Noise to 100
macro No bottom: Bottom.level by -40, Ground.level by -40, Dirt.level by -40
macro Canyon: Reverb.mix to 60, Reverb.decay to 9
set Epic 81, Scale 6, Tail 22
set Voices 11
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Bass 36, OTT 46, Clip 45
)",
R"(Down the Well
A lantern goes over the edge, scraping bronze all the way, and deep water answers with a boom. Try Scrape.
fall, horror, bronze, water, well
main -3.1
layer Scrape: Legion / Water rods, Water 60, Bow 46, Rods 80, velocity 85, mix 0, level -19.8, octave 1, amp 0.02 1 100 0.1, to f1, pan -25
layer Second scrape: Legion / Water rods, Water 85, Bow 34, Rods 40, velocity 85, mix -3, level -25.8, semitone 6, amp 0.3 1 100 0.1, to f1, pan 30
layer Rush: Idol, Level 1 0, Noise 100, Colour 0.7, Drift 6, velocity 85, mix -4, level -26.2, amp 0.6 1 100 0.1, to f1
layer Lantern: Iron / Bar / Bronze / Stick / Rings on, Hardness 80, Contact 0.4, Decay 0.35, Damping 40, velocity 90, mix -4, level -16.3, octave 1, amp 0.001 1 100 0.4, to effects, pan 15
layer Knocks: Idol, Shape 1 3, Level 1 100, amp 0 0.37 0 0.02, loop, mute, key follow 0
layer Water: Iron / Drum / Skin / Hand / Rings on, Hardness 55, Contact 2, Decay 0.8, Damping 30, Size -14, velocity 90, mix 5, level 2.0, octave -2, delay 2.9, amp 0.001 1 100 1.6, to effects
layer Answer: Legion / Water rods, Water 85, Bow 32, Rods 60, velocity 90, mix 3, level -17.6, octave -1, delay 2.88, amp 0.1 3.5 0 3, to effects
layer Boom: Legion / Bass drum, Attack 15, Brightness 20, Decay 85, velocity 85, mix 6, level -3.8, octave -2, semitone -5, delay 2.89, amp 0 2.5 0 1.5, to effects

tie Knocks > Lantern strike 80, own 0, threshold -36, hold 60, before 6
tie Scrape > Rush vocode 85, bands 24, unvoiced 20
tie Second scrape > Scrape ring 55, bias 35
random 1: rate 6.1, smooth 20, seed 341
route random 1 > Knocks.decay 12, both
route random 1 > Lantern.Size 25, both
route random 1 > Scrape.Bow 14, both
route lane 1 > f1.cutoff to 500
route lane 1 > Lantern.level by -9
route lane 2 > Scrape.level -80
route lane 2 > Second scrape.level -80
route lane 2 > Rush.level -80
route lane 2 > Knocks.level -80
filter 1: OTA low-pass 12, cutoff 5200, reso 26, drive 8
fx Drive: Tape, amount 5, bias 32
fx Reverb: Cave, size 44, decay 3.4, mix 24
fx EQ: High shelf 10200 -4 0.7
gesture 3.4: once, key C3, pitch 0:9 0.845:-17:0.3 0.86:0 1:0, lane 1 0:0 0.845:1:-0.2 1:1, lane 2 0:0 0.843:0 0.852:1 1:1
set Drift 26, Analog 24
macro Scrape: Scrape.level by 3, Scrape.Bow to 100
macro Lantern: Lantern.level by 11, Lantern.Decay to 1.6
macro Shaft: Rush.level by 12, f1.reso to 75
macro Deep water: Water.Size to -24, Water.Decay to 2.5, Answer.octave to -2
macro Answer: Answer.level by 9, Water.level by -12, Boom.level by -12, Answer.decay to 6
macro Sickening: Second scrape.level by 9, Second scrape.semitone to 1, Scrape.Water to 100
macro No bottom: Water.level by -40, Answer.level by -40, Lantern.level by 7
macro Echo: Reverb.mix to 62, Reverb.decay to 9
set Epic 76, Scale 7, Tail 22
set Voices 8
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Delay: Stones: Spell Trail, mix 15
set Bass 36, OTT 46, Clip 45
)",
R"(Angel Down
A bright choir loses its height, feather by feather, and lands badly. Try Feathers.
fall, choir, sad, holy, descent
main -3.1
layer Halo: Choir / High / Soft / from A / to U, Count 5, Scatter 20, Air 35, Glide 1000, velocity 80, mix 0, level -14.5, octave 1, amp 0.06 1 100 0.1, to f1
layer Wings: Idol, Level 1 0, Noise 100, Colour 1.3, Drift 4, velocity 80, mix -5, level -19.7, amp 0.05 0.24 0 0.1, loop, to effects, pan 30
layer Feathers: Iron / Bell / Glass / Mallet / Rings on, Hardness 40, Decay 1.2, Damping 15, velocity 80, mix -5, level -16.3, octave 2, amp 0.001 1 100 0.6, to effects
layer Shed: Idol, Shape 1 3, Level 1 100, amp 0 0.17 0 0.02, loop, mute, key follow 0
layer Land: Iron / Drum / Bone / Hand / Rings on, Hardness 55, Contact 2, Decay 0.8, Damping 40, Size -12, velocity 80, mix 3, level 2.0, octave -1, delay 3.1, amp 0.001 1 100 0.9, to effects
layer Weight: Idol, Shape 1 0.3, Level 1 100, Drift 4, delay 3.1, velocity 80, mix 3, level -16.3, octave -2, drive 7, amp 0.003 0.8 0 0.5, to effects
layer Organ: Idol, Shape 1 1.2, Level 1 70, Shape 2 1.9, Level 2 50, Tune 2 -11.93, Drift 4, delay 3.15, velocity 80, mix -5, level -23.2, octave -1, semitone -4, amp 0.05 1 100 1.6, to f2
layer Boom: Legion / Bass drum, Attack 30, Brightness 20, Decay 75, velocity 85, mix 3, level -9.8, octave -2, semitone -5, delay 3.1, amp 0 2.0 0 1.5, to effects
tie Shed > Feathers strike 55, own 0, threshold -36, hold 40, before 3
tie Wings > Halo ring 40, bias 60, release 80
tie Halo > Organ vocode 25, bands 24
tie Land > Organ duck 60, threshold -30, release 600
steps 1: rate 1/16, count 7, values 1 0.5833 0.8333 0.25 0.6667 0 0.4167
route steps 1 > Feathers.semitone to 12
route lane 1 > Wings.decay to 0.09
route lane 1 > Shed.decay to 0.4
route lane 1 > f1.cutoff to 900
route lane 1 > Halo.Vibrato to 100
route lane 2 > Halo.level -80
route lane 2 > Wings.level -80
route lane 2 > Shed.level -80
filter 1: OTA low-pass 12, cutoff 9000, reso 8, drive 4
filter 2: Ladder low-pass 12, cutoff 700, reso 12, drive 6
set filter routing Parallel
fx Reverb: Hall, size 66, decay 4.5, mix 24
gesture 4: once, key C3, pitch 0:7 0.1:5 0.77:-24:0.3 0.775:0 1:0, lane 1 0:0 0.77:1 1:1, lane 2 0:0 0.77:0 0.78:1 1:1
set Drift 14, Analog 28, Voice spread 20
random 2: rate 1.99, smooth 60, seed 135
route random 2 > f1.cutoff 3.1, both
fx Drive: Transformer, amount 3.4, bias 20
fx EQ: High shelf 9666 -4.8 0.7
macro Feathers: Feathers.level by 13
macro Wings: Wings.level by 13
macro Host: Halo.level by 6, Halo.Count to 8, Halo.octave to 0
macro Hard landing: Land.octave to 0, Land.Decay to 5, Land.Damping to 5, Weight.level by -14, Feathers.level by 8
macro Mourning: Organ.level by 13
macro Burning: Halo.drive to 14, Wings.Colour to 0.4, Wings.level by 9
macro Caught: Land.level by -40, Weight.level by -40, Organ.level by 8, Organ.attack to 0.6
macro Heaven: Reverb.mix to 62, Reverb.decay to 13
set Epic 76, Scale 6, Tail 22
set Voices 10
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Bass 36, OTT 46, Clip 45
)",
R"(Sinking Hull
Rivets go, air goes, and a mile of black water booms shut over the lamp. Try Rivets and Hollow.
fall, ship, underwater, metal, groan
main -3.3
layer Plates: Strings / Bowed / Steel / Two / Apart 90, Speed 5, Force 100, Rosin 95, Size -12, Stiffness 60, Body mix 40, velocity 80, mix 0, level -10.1, octave -1, drive 5, amp 0.4 1 100 0.5, to f1
layer Hull: Iron / Plate / Steel / Hand / Rings on, Hardness 40, Decay 4, Damping 25, Size -20, velocity 80, mix -3, level 2.0, octave -1, amp 0.01 1 100 1.6, to f1
layer Air: Idol, Level 1 0, Noise 100, Colour 0.7, Drift 10, velocity 80, mix -3, level -16.2, amp 0.6 1 100 0.6, to f1, pan 30
layer Bubbles: Legion / Droplets, Scatter 90, Density 70, Chord 0, High cut 3000, velocity 80, mix -5, level -18.3, delay 0.7, amp 0.8 1 100 1.3, to effects, pan -30
layer Rivet: Iron / Bar / Steel / Hammer / Rings on, Hardness 95, Contact 0.2, Decay 0.3, Damping 30, velocity 80, mix -3, level -11.0, amp 0.001 1 100 0.4, to effects
layer Popping: Idol, Shape 1 3, Level 1 100, delay 0.4, amp 0 0.38 0 0.02, loop, mute, key follow 0
layer Closes: Idol, Shape 1 0.5, Level 1 100, Noise 60, Colour 0, Drift 10, delay 3.7, velocity 80, mix 5, level -12.2, octave -2, drive 11, amp 0.01 1.3 0 0.8, to effects
layer Keel: Iron / Plate / Armour / Hammer / Rings on, Hardness 45, Contact 3, Decay 2.5, Damping 35, Size -20, delay 3.7, velocity 80, mix 4, level -6.6, octave -1, amp 0.001 1 100 2, to effects
tie Closes > Keel excite 100, own 0, colour 5
tie Popping > Rivet strike 80, own 0, threshold -36, hold 40, before 6
tie Plates > Hull excite 80, own 10
tie Air > Plates ring 45, bias 45
tie Rivet > Air duck 55, threshold -30, release 200
random 1: rate 5, smooth 30, seed 111
route random 1 > Plates.Speed 25, both
route random 1 > Popping.decay 14, both
route random 1 > Rivet.Size 20, both
route random 1 > Rivet.pan 70, both
route lane 1 > f1.cutoff to 190
route lane 1 > Bubbles.level by 6
route lane 2 > Popping.level -80
route lane 2 > Plates.level by -20
filter 1: Pipe, cutoff 1700, reso 35, mix 60, drive 6
fx Afterimage: fade 3, smear 60, focus -42, bend -30, mix 16
fx Reverb: Cave, size 80, decay 5, high decay 0.25, mix 24
gesture 4.4: once, key C3, pitch 0:4 0.83:-15 0.84:0 1:-3, lane 1 0:0 0.83:1 1:1, lane 2 0:0 0.82:0 0.84:1 1:1, level 0:0.7 0.81:0.75 0.835:0.15 0.841:1 1:1
set Drift 13, Analog 16, Voice spread 18
random 2: rate 1.67, smooth 60, seed 218
route random 2 > f1.cutoff 2.9, both
fx Drive: Tube, amount 5.2
fx EQ: High shelf 9333 -4.6 0.7
macro Rivets: Rivet.level by 10, Popping.decay to 0.17
macro Hollow: Hull.level by 11, f1.reso to 75, f1.mix to 100
macro Groan: Plates.level by 7, Plates.Speed to 14
macro Bubbles: Bubbles.level by 12
macro Closes: Closes.level by 4, Closes.octave to -3
macro Tin boat: Hull.Size to -4, Plates.octave to 0, Keel.Size to -4, Plates.level by -5
macro Floats: Closes.level by -40, Keel.level by -14
macro Abyss: Reverb.mix to 60, Reverb.decay to 12
set Epic 81, Scale 9, Tail 22
set Voices 7
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Bass 36, OTT 46, Clip 45
)",
R"(Summoning Rise
Voices stack up and the floor gives way at the top.
riser, choir, ritual, impact
main -5.3
layer Voices: Choir / Alto / Soft / from U / to A, Count 6, Scatter 25, Air 30, mix -2, level 2.0, amp 3.4 0.05 0 0.1, curve 40, to f1
layer Low: Choir / Bass / Hard / from O / to A, Count 3, octave -1, mix -5, level -0.4, amp 3.4 0.05 0 0.1, curve 30, to f1
layer Wind: Noise / Space, Colour 50, Movement 80, mix -6, level -10.6, amp 3.5 0.05 0 0.1, curve 55, to f1
layer Land: Legion / Bass drum, Attack 45, Brightness 30, Decay 72, octave -2, mix 1, level -1.4, delay 3.55, starts at delay, amp 0.001 1.4 0 0.3, to direct
layer Gong: Iron / Plate / Bronze / Hammer / Rings on, Hardness 55, Decay 5, Size -14, mix -5, level -0.6, delay 3.55, starts at delay, amp 0 2.5 0 1.5
filter 1: State low-pass, cutoff 500, reso 30
env 2: attack 3.5, decay 0.1, sustain 0
route env 2 > f1.cutoff 55
route env 2 > Voices.Vowel 80
fx Reverb: Hall, size 45, decay 2.8, mix 20
gesture 5: once, key C3, pitch 0:-5 0.71:7 0.72:0 1:0
fx Drive: Tape, amount 2
random 1: rate 1.3, smooth 60, seed 463
route random 1 > Voices.fine 8, both
route random 1 > Low.level 6, both
route velocity > f1.cutoff 18
macro Higher: Voices.octave to 1
macro Storm: Wind.level by 9
macro Bigger landing: Land.level by 5, Gong.Size to -22
macro No landing: Land.level by -60, Gong.level by -60
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Muffle: f1.cutoff to 262
macro Heat: Drive.amount to 21, Drive.output to -6
macro Stretch: Voices.decay to 0.6, Low.decay to 0.6
set Drift 8, Voice spread 15
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Epic 58, Bass 36, OTT 46, Clip 45
)",
R"(Grinding Ascent
Iron is wound tighter and tighter until it lets go.
riser, metal, tension, horror
main -4.0
layer Wind up: Legion / Forged iron, Kind 30, Tone 60, Tension 30, octave -1, mix 0, level 0.1, amp 3 0.05 0 0.05, curve 30, to f1
layer Scrape: Strings / Bowed / Wire, Speed 20, Force 95, Rosin 100, Stiffness 80, mix -6, level -4.5, amp 3 0.05 0 0.05, curve 45
layer Teeth: Geiger / Classic, Rate 6, Tube 1400, Ring 70, Hardness 90, mix -7, level -18.1, amp 3 0.05 0 0.05, curve 30
layer Break: Iron / Plate / Armour / Hammer, Hardness 90, Decay 2, Size -12, mix -1, level 2.0, delay 3.08, starts at delay, amp 0 1.2 0 0.6
layer Drop: Idol, Shape 1 0, Level 1 100, octave -2, mix 0, level -6.1, delay 3.08, starts at delay, amp 0.005 1.2 0 0.2, to direct
filter 1: State low-pass, cutoff 900, reso 30
env 2: attack 3, decay 0.1, sustain 0
route env 2 > f1.cutoff 45
route env 2 > Teeth.Rate 70
route env 2 > Scrape.fine 100
route env 2 > Wind up.Tension 60
env 3: attack 0, decay 0.8, sustain 0, delay 3.08
route env 3 > Drop.fine 100
fx Drive: Transformer, amount 7
fx Reverb: Hall, size 30, decay 1.8, mix 14
gesture 4.2: once, key C3, pitch 0:-9 0.73:5 0.74:0 1:0
random 1: rate 1.7, smooth 65, seed 464
route random 1 > Wind up.fine 8, both
route random 1 > Scrape.level 6, both
route velocity > f1.cutoff 13
macro Shriller: Scrape.level by 9, Scrape.octave to 1
macro Faster teeth: Teeth.level by 8
macro Crash: Break.level by 6
macro Muffled: f1.cutoff to 300
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Heat: Drive.amount to 21, Drive.output to -6
macro Stretch: Wind up.decay to 0.6, Scrape.decay to 0.6
macro Detune: Wind up.fine to 35, Scrape.fine to -30
set Drift 11, Voice spread 16
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Delay: Stones: Falling Stars, mix 15
set Epic 58, Bass 36, OTT 46, Clip 45
)",
R"(Star Charge
A weapon or a gate charging: clean, electric, rising.
riser, sci-fi, charge, energy
main -5.6
layer Core: Flame / Algorithm 5, Level 1 85, Level 2 70, Ratio 2 2, Level 3 50, Ratio 3 4, Depth 20, mix -1, level -0.7, amp 2.4 0.05 0 0.08, curve 30
layer Pulse: Idol, Shape 1 3, Level 1 70, Width 1 25, octave -1, mix -6, level -5.0, amp 2.4 0.05 0 0.08, curve 20, to f1
layer Fizz: Legion / Sparks, Scatter 80, Density 20, Filter 70, mix -9, level 6.0, amp 2.4 0.05 0 0.08, curve 55
layer Fire: Legion / Zaps, Circuit 55, Dive 65, Tail 60, octave -1, mix 0, level 2.0, delay 2.5, starts at delay, amp 0 0.8 0 0.3
layer Kick: Legion / Bass drum, Attack 55, Brightness 40, Decay 60, octave -2, mix -1, level 1.2, delay 2.5, starts at delay, amp 0.001 0.8 0 0.15, to direct
filter 1: Ladder low-pass 24, cutoff 600, reso 40, drive 6
env 2: attack 2.4, decay 0.05, sustain 0
route env 2 > f1.cutoff 55
route env 2 > Core.Depth 70
route env 2 > Fizz.Density 70
route env 2 > lfo 1.rate 60
lfo 1: Sine, rate 3
route lfo 1 > Pulse.level 45, both
fx Delay: Clean, ms, 1 time 0.19, 1 level 50, feedback 30, mix 12
fx Reverb: Plate, size 26, decay 1.6, mix 14
gesture 3.4: once, key C3, pitch 0:-12 0.72:12 0.74:0 1:0
fx Drive: Tape, amount 2
random 1: rate 1.3, smooth 44, seed 465
route random 1 > Core.fine 8, both
route random 1 > Pulse.level 6, both
route velocity > f1.cutoff 10
macro Unstable: Core.drive to 16, Core.Feedback to 60
macro Hold back: Fire.level by -60, Kick.level by -60
macro Big gun: Kick.level by 6, Fire.octave to -2
macro Bright: f1.cutoff to 2500
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Heat: Drive.amount to 18, Drive.output to -6
macro Stretch: Core.decay to 0.6, Pulse.decay to 0.6
macro Detune: Core.fine to 30, Pulse.fine to -30
set Drift 14, Voice spread 10
route velocity > Fizz.level 22
route velocity > Fire.level 22
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Epic 58, Bass 36, OTT 46, Clip 45
)",
R"(Falling Stars
A long glittering fall that ends in a soft bloom.
fall, downer, magic, soft
main -6.4
layer Trail: Codex / Glass Flute / Spectral, Frame 40, Spread 4, mix 0, level 2.0, amp 0.05 2.6 0 0.5, voices 4, detune 20
layer Sparks: Legion / Sparks, Scatter 90, Density 60, Filter 90, octave 1, mix -8, level 6.0, amp 0.05 2.4 0 0.5, to effects
layer Bloom: Choir / Alto / Soft / from A / to U, Count 5, Air 40, mix -6, level -0.5, delay 2.1, amp 0.3 1.6 0 1, to effects
layer Bed: Idol, Shape 1 0, Level 1 100, octave -2, mix -9, level -11.0, delay 2.1, starts at delay, amp 0.05 1.4 0 0.5
layer Underweight: Idol, Shape 1 0, Level 1 100, octave -2, level -13, amp 0.03 1 80 0.4, to direct
env 2: attack 0, decay 2.6, sustain 0
route env 2 > Trail.Frame 90
route env 2 > Sparks.Density 30
fx Chorus: Ensemble, voices 4, rate 0.4, depth 4, mix 20
fx Delay: Dark, ms, 1 time 0.33, 1 level 50, feedback 40, mix 16
fx Reverb: Hall, size 55, decay 3.6, mix 26
gesture 4: once, key C4, pitch 0:12 0.5:-5 0.55:0 1:0
filter 1: State low-pass, cutoff 16000
fx Drive: Tape, amount 2
random 1: rate 4.5, smooth 37, seed 466
route random 1 > Trail.fine 8, both
route random 1 > Sparks.level 6, both
route velocity > f1.cutoff 14
macro Darker: Trail.octave to -1
macro Meteor shower: Sparks.level by 10
macro Heaven: Bloom.level by 8
macro Endless: Delay.feedback to 70, Reverb.decay to 9
macro Muffle: f1.cutoff to 316
macro Heat: Drive.amount to 20, Drive.output to -6
macro Stretch: Trail.decay to 7.8, Sparks.decay to 7.2
macro Detune: Trail.fine to 30, Sparks.fine to -30
set Drift 14, Voice spread 15
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Epic 58, Bass 36, OTT 46, Clip 45
)",
R"(War Drums Gather
Drums quicken from a walk to a charge, then one great stroke.
riser, drums, war, build
main -2.2
layer Clock: Idol, amp 0 0.55 0 0.02, loop, mute
layer Drum: Iron / Drum / Skin / Hammer, Hardness 40, Decay 0.5, Size -12, mix -2, level -2.7, amp 0 1 100 0.3
layer Low: Legion / Bass drum, Attack 35, Brightness 30, Decay 40, octave -1, mix -4, level -13.9, amp 0 1 100 0.3, to direct
layer Horns: Legion / War horns, Section 30, Blow 60, Growl 50, octave -1, mix -8, level -11.6, amp 3.4 0.05 0 0.2, curve 45
layer Last: Iron / Drum / Skin / Mallet, Hardness 35, Decay 2.5, Size -22, mix 2, level 2.0, delay 3.6, starts at delay, amp 0 2 0 1
tie Clock > Drum strike 100, own 0
tie Clock > Low strike 100, own 0
env 2: attack 3.5, decay 0.05, sustain 0
route env 2 > Clock.decay to 0.09
route env 2 > Drum.level 20
env 3: attack 0.01, decay 0.1, sustain 100, delay 3.4
route env 3 > Clock.level -100
fx Compressor: threshold -22, ratio 3, attack 10, release 120, makeup 4
fx Reverb: Hall, size 40, decay 2.2, mix 18
gesture 5: once, key C3
filter 1: State low-pass, cutoff 16000
fx Drive: Tape, amount 2
random 1: rate 1.6, smooth 55, seed 467
route random 1 > Drum.fine 8, both
route random 1 > Low.level 6, both
route velocity > f1.cutoff 11
macro Horns: Horns.level by 9
macro Bigger: Drum.Size to -20, Last.level by 4
macro Snappy: Drum.Hardness to 90
macro Open field: Reverb.mix to 45, Reverb.decay to 4
macro Muffle: f1.cutoff to 232
macro Heat: Drive.amount to 24, Drive.output to -6
macro Stretch: Drum.decay to 3.0, Low.decay to 3.0
macro Detune: Drum.fine to 30, Low.fine to -40
set Drift 10, Voice spread 14
set Voices 7
set Epic 58, Bass 36, OTT 46, Clip 45
)",
R"(The Sky Tears
A wail that climbs far past where it should, then silence.
riser, scream, horror, tension
main -4.5
layer Wail: Choir / High / Hard / Wail / from A / to I, Count 5, Scatter 40, Air 30, mix 0, level 2.0, amp 3 0.05 0 0.06, curve 35, to f1
layer String: Strings / Bowed / Steel / Two / Apart 85, Speed 45, Force 70, octave 1, mix -6, level -9.1, amp 3 0.05 0 0.06, curve 45
layer Hiss: Noise / Colours, Colour 80, Movement 40, mix -10, level -19.4, amp 3 0.05 0 0.06, curve 60, to f1
layer Under: Idol, Shape 1 2, Level 1 70, octave -2, mix -8, level -10.1, drive 8, amp 3 0.05 0 0.06, to f1
layer Underweight: Idol, Shape 1 0, Level 1 100, octave -2, level -13, amp 0.03 1 80 0.4, to direct
filter 1: State low-pass, cutoff 1200, reso 25
env 2: attack 3, decay 0.05, sustain 0
route env 2 > f1.cutoff 45
route env 2 > Wail.fine 100
lfo 1: Sine, rate 6, rise 2.5
route lfo 1 > String.fine 40, both
fx Reverb: Cave, size 35, decay 2.4, mix 16
gesture 3.4: once, key C3, pitch 0:-7 0.6:4 0.9:12 1:12, level 0:0.3 0.88:1 0.9:0 1:0
fx Drive: Tape, amount 2
random 1: rate 5.0, smooth 54, seed 468
route random 1 > Wail.fine 8, both
route random 1 > String.level 6, both
route velocity > f1.cutoff 10
macro Crowd: Wail.Count to 8, Wail.level by 4
macro Violins: String.level by 9
macro Abyss: Under.level by 9, Under.octave to -3
macro Longer tail: Reverb.mix to 50, Reverb.decay to 8
macro Muffle: f1.cutoff to 267
macro Heat: Drive.amount to 20, Drive.output to -6
macro Stretch: Wail.decay to 0.6, String.decay to 0.6
macro Detune: Wail.fine to 45, String.fine to -40
set Drift 8, Voice spread 16
set Voices 6
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Delay: Stones: Spell Trail, mix 15
set Epic 58, Bass 36, OTT 46, Clip 45
)",
R"(Army Approaching
Horns, drums and voices gather, hang, and charge.
riser, war, horns, epic
main -3.4
layer Horns: Legion / War horns, Section 20, Blow 80, Growl 65, octave -1, level -6, amp 2 1 100 0.5, to effects
layer Fanfare: Legion / War horns, Section 60, Blow 80, Growl 65, level -10, amp 3 1 100 0.5, to effects
layer Throng: Choir / Bass / Hard / from O / to A, Count 4, Throat -8, Air 30, Tension 70, Vibrato 15, Glide 300, octave -1, level -8, amp 2.5 1 100 0.5, to f1
layer March: Legion / Falling grains, Scatter 60, Grains 65, Direction 15, Spread 90, octave -2, level -10, amp 2 1 100 0.5, to effects
layer Boom: Legion / Bass drum, Attack 55, Brightness 30, Decay 65, Strike 95, octave -2, level -2, amp 0.001 1 0 0.2, delay 3.5, starts at delay, to direct
layer Deep: Idol, Shape 1 0, Level 1 100, Level 2 0, octave -3, level -6, amp 0.006 2 0 0.4, delay 3.5, starts at delay, to direct
route lane 1 > f1.cutoff 30
filter 1: State low-pass, cutoff 10000, reso 8, drive 5
fx Drive: Tape, amount 8
fx Compressor: threshold -24, ratio 4, attack 14, release 160, makeup 5
fx Reverb: Hall, size 65, decay 4, mix 20
gesture 4: once, key C3, pitch 0:-12 0.86:9 0.875:0 1:0, level 0:0.3 0.84:0.85 0.865:0.15 0.875:1 1:1, lane 1 0:0 0.86:1:0.4 1:0.5
macro Weight: Boom.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 78
macro Horns: Horns.level by +8
macro Fanfare: Fanfare.level by +8
set Epic 60, Bass 40, OTT 50, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Tail 50, Scale 4
)",
R"(Abyss Rising
Something very large comes up from very far down.
riser, deep, creature, dread
main -2.9
layer Upwelling: Breath / Lips / Breath, Pressure 4.5, Growl 85, Hiss 35, Bell 180, octave -3, level -5, amp 3 1 100 0.6, to f1
layer Drowned: Choir / Bass / Hard / from U / to O, Count 4, Throat -12, Air 30, Tension 70, Vibrato 15, Glide 300, octave -2, level -8, amp 3.5 1 100 0.6, to f1
layer Water: Noise / Colours, Colour 30, Grain 45, Movement 60, Resonance 25, level -10, amp 3 1 100 0.5, to effects
layer Strain: Strings / Bowed / Gut, Force 95, Speed 14, Rosin 90, octave -2, level -11, amp 3 1 100 0.5, to f1
layer Breach: Iron / Plate / Bronze / Hammer, Hardness 80, Decay 4, Damping 35, Size -18, Noise 25, level -6, amp 0.001 2.5 0 1, delay 6.2, starts at delay, to f1
layer Deep: Idol, Shape 1 0, Level 1 100, Level 2 0, octave -3, level -4, amp 0.006 3 0 0.4, delay 6.2, starts at delay, to direct
route lane 1 > f1.cutoff 40
filter 1: State low-pass, cutoff 7000, reso 8, drive 5
fx Drive: Tape, amount 10
fx Compressor: threshold -24, ratio 4, attack 14, release 160, makeup 5
fx Delay: Stones: Cavern Collapse, mix 16
fx Reverb: Cave, size 75, decay 5, mix 24
gesture 7: once, key C3, pitch 0:-14 0.88:10 0.895:0 1:0, level 0:0.2 0.86:0.85 0.88:0.15 0.895:1 1:1, lane 1 0:0 0.88:1:0.4 1:0.5
macro Weight: Deep.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 30
macro Upwelling: Upwelling.level by +8
macro Drowned: Drowned.level by +8
set Epic 60, Bass 40, OTT 50, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Tail 50, Scale 4
)",
R"(Forge Overload
The great furnace runs past its limit and bursts.
riser, machine, fire, burst
main -6.4
layer Turbine: Idol / Springald supersaw, Shape 1 2, Width 1 50, Level 2 40, octave -1, level -7, amp 2 1 100 0.4, to f1
layer Bellows: Legion / Forged iron, Kind 50, Tone 55, Tension 70, octave -1, level -9, amp 2 1 100 0.4, to effects
layer Pressure: Noise / Colours, Colour 60, Grain 45, Movement 60, Resonance 25, level -9, amp 3 1 100 0.3, to effects
layer Blow: Legion / Forged blow, Material 70, Size 95, Ring 55, octave -1, level -4, amp 0.001 2 0 0.8, delay 3.52, starts at delay, to effects
layer Boom: Legion / Bass drum, Attack 55, Brightness 30, Decay 65, Strike 95, octave -2, level -3, amp 0.001 1 0 0.2, delay 3.52, starts at delay, to direct
layer Deep: Idol, Shape 1 0, Level 1 100, Level 2 0, octave -3, level -5, amp 0.006 2 0 0.4, delay 3.52, starts at delay, to direct
route lane 1 > f1.cutoff 35
lfo 1: Sine, rate 7
route lfo 1 > Turbine.level -8, both
route lane 1 > lfo 1.rate 40
filter 1: State low-pass, cutoff 11000, reso 8, drive 5
fx Drive: Tape, amount 14
fx Compressor: threshold -24, ratio 4, attack 14, release 160, makeup 5
fx Reverb: Hall, size 55, decay 3, mix 18
gesture 4: once, key C3, pitch 0:-12 0.86:9 0.875:0 1:0, level 0:0.3 0.84:0.85 0.865:0.15 0.875:1 1:1, lane 1 0:0 0.86:1:0.4 1:0.5
macro Weight: Boom.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 78
macro Turbine: Turbine.level by +8
macro Bellows: Bellows.level by +8
set Epic 60, Bass 40, OTT 50, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Tail 50, Scale 4
)",
R"(Choir of Ascension
Voices climb on top of voices until the light comes.
riser, choir, holy, shine
main -2.5
layer Low: Choir / Bass / Hard / from O / to A, Count 4, Throat -8, Air 30, Tension 70, Vibrato 15, Glide 300, octave -1, level -7, amp 2 1 100 1, to f1
layer High: Choir / Bass / Hard / from U / to I, Count 6, Throat 2, Air 30, Tension 70, Vibrato 15, Glide 300, octave 0, level -8, amp 3 1 100 1, to f1
layer Strings: Strings / Bowed / Gut, Force 60, Speed 14, Rosin 90, octave -1, level -9, amp 2.5 1 100 1, to f1
layer Sparkle: Legion / Droplets, Scatter 80, Density 80, Chord 60, octave 2, level -13, amp 3 1 100 1, to effects
layer Arrival: Legion / Tower bell, Detune 55, Ring 75, Brightness 45, octave -1, level -6, amp 0.002 4 0 2, delay 3.52, starts at delay, to effects
layer Deep: Idol, Shape 1 0, Level 1 100, Level 2 0, octave -3, level -6, amp 0.006 2.5 0 0.4, delay 3.52, starts at delay, to direct
route lane 1 > f1.cutoff 25
filter 1: State low-pass, cutoff 15000, reso 8, drive 5
fx Drive: Tape, amount 2
fx Compressor: threshold -24, ratio 4, attack 14, release 160, makeup 5
fx Delay: Stones: Spell Trail, mix 16
fx Reverb: Hall, size 80, decay 6, mix 28
gesture 4: once, key C3, pitch 0:-12 0.86:9 0.875:0 1:0, level 0:0.3 0.84:0.85 0.865:0.15 0.875:1 1:1, lane 1 0:0 0.86:1:0.4 1:0.5
macro Weight: Deep.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 30
macro Low: Low.level by +8
macro High: High.level by +8
set Epic 60, Bass 40, OTT 50, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Tail 50, Scale 4
)",
R"(Catastrophe Drop
The floor goes: a great fall ending in the dark.
downlifter, drop, fall, sub
main -8.0
layer Fall: Idol / Springald FM, Shape 1 1, Width 1 35, octave -1, level -7, amp 0.01 1 100 0.6, to f1
layer Wind: Noise / Colours, Colour 40, Grain 45, Movement 60, Resonance 25, level -9, amp 0.01 1 100 0.6, to effects
layer Groan: Breath / Lips / Breath, Pressure 4.5, Growl 85, Hiss 35, Bell 180, octave -2, level -10, amp 0.05 1 100 0.6, to f1
layer Boom: Legion / Bass drum, Attack 55, Brightness 30, Decay 65, Strike 95, octave -2, level -3, amp 0.001 1 0 0.2, to direct
layer Deep: Idol, Shape 1 0, Level 1 100, Level 2 0, octave -3, level -4, amp 0.006 4 0 0.4, to direct
layer Rubble: Legion / Falling grains, Scatter 60, Grains 65, Direction 15, Spread 90, octave -2, level -11, amp 0.3 3 0 0.8, delay 0.2, starts at delay, to effects
route lane 1 > f1.cutoff 30
filter 1: State low-pass, cutoff 10000, reso 8, drive 5
fx Drive: Tape, amount 10
fx Compressor: threshold -24, ratio 4, attack 14, release 160, makeup 5
fx Delay: Stones: Into The Pit, mix 16
fx Reverb: Cave, size 70, decay 4.5, mix 22
gesture 4: once, key C3, pitch 0:12 0.1:7 1:-24, level 0:1 0.6:0.7 1:0, lane 1 0:1 1:0
macro Weight: Boom.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 30
macro Fall: Fall.level by +8
macro Wind: Wind.level by +8
set Epic 60, Bass 40, OTT 50, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Tail 50, Scale 4
)",
R"(Heartbeat to War
Drums quicken under a swelling iron drone.
riser, drums, tension, pulse
main -2.5
layer Heart: Legion / Hand drum, Skin 30, Hit 65, Damping 55, octave -2, level -3, amp 0.001 0.2 0 0.08, loop, to effects
layer Drone: Legion / Forged iron, Kind 10, Tone 55, Tension 70, octave -1, level -10, amp 2.5 1 100 0.4, to effects
layer Tension: Strings / Bowed / Gut, Force 85, Speed 14, Rosin 90, octave -1, level -9, amp 3 1 100 0.4, to f1
layer Horns: Legion / War horns, Section 10, Blow 80, Growl 65, octave -2, level -9, amp 3 1 100 0.4, to effects
layer Boom: Legion / Bass drum, Attack 55, Brightness 30, Decay 65, Strike 95, octave -2, level -2, amp 0.001 1 0 0.2, delay 3.52, starts at delay, to direct
layer Deep: Idol, Shape 1 0, Level 1 100, Level 2 0, octave -3, level -6, amp 0.006 2 0 0.4, delay 3.52, starts at delay, to direct
route lane 1 > f1.cutoff 30
route lane 1 > Heart.decay -12
filter 1: State low-pass, cutoff 9000, reso 8, drive 5
fx Drive: Tape, amount 8
fx Compressor: threshold -24, ratio 4, attack 14, release 160, makeup 5
fx Reverb: Hall, size 50, decay 3, mix 16
gesture 4: once, key C3, pitch 0:-12 0.86:9 0.875:0 1:0, level 0:0.3 0.84:0.85 0.865:0.15 0.875:1 1:1, lane 1 0:0 0.86:1:0.4 1:0.5
macro Weight: Boom.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 78
macro Heart: Heart.level by +8
macro Drone: Drone.level by +8
set Epic 60, Bass 40, OTT 50, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Tail 50, Scale 4
)",
    };
}
