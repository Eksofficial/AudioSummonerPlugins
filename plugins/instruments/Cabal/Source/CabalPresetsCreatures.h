#pragma once
// Cabal: factory presets, creatures. How they are written: CabalPresets.h. Lane 1 is the mouth (closed to open), lane 2 the strain in the throat.
namespace cnc::factory
{
    inline const char* const kCreatures[] = {
R"(Grave Hound
A dog that has been dead for a while: a chesty snarl, then the bark and the snap of its jaws.
dog, growl, snarl, undead
main 0.4
layer Cords: Legion / Buzz voice, Formant 2 45, Formant 1 30, Window 60, mix 0, level 6.0, octave -2, amp 0.01 1 100 0.15
layer Rattle: Legion / Loopback, Ratio 25, Depth 65, Delay 40, mix -4, level -3.7, octave -3, amp 0.01 1 100 0.15
layer Mouth: Choir / Bass / Hard / from U / to A, Count 1, Tension 90, Air 30, Throat -5, Vibrato 0, mix 0, level 0.8, octave -2, amp 0.005 1 100 0.12
layer Spit: Idol, Level 1 0, Noise 100, Colour 1.4, mix -10, level -14.8, amp 0.01 1 100 0.1
layer Chest: Idol, Shape 1 0.6, Level 1 90, Noise 20, Colour 0.3, octave -2, mix -6, level -17.3, amp 0.02 1 100 0.15, to effects
layer Bark: Legion / Bass drum, Attack 45, Brightness 30, Decay 45, octave -2, semitone 5, mix -3, level -8.9, delay 1.0, starts at delay, amp 0.001 0.3 0 0.08, to direct
layer Jaws: Iron / Bar / Bone / Stick, Hardness 90, Contact 0.3, Decay 0.2, Damping 50, Noise 30, mix -11, level 6.0, delay 1.3, starts at delay, amp 0 0.15 0 0.05
tie Cords > Mouth vocode 85, bands 24, formant -3
tie Rattle > Cords fm 55, range 6
tie Rattle > Spit ring 95, bias 0
lfo 1: Saw, rate 27, smooth 25
route lfo 1 > Cords.level -45, via lane 2
route lane 1 > Mouth.Vowel to 100
route lane 1 > Mouth.Throat to 1
route lane 1 > f1.cutoff to 1500
route lane 2 > Rattle>Cords.amount to 95
filter 1: Growl, cutoff 450, reso 35, character 45, mix 60
fx Drive: Tube, amount 7, mix 60
fx Reverb: Room, size 14, decay 0.6, mix 10
gesture 1.5: once, key C3, pitch 0:-5 0.4:-3 0.62:-2 0.68:8:-0.4 0.85:0 1:-6, level 0:0 0.1:0.5 0.55:0.65 0.64:0.4 0.7:1 0.84:0.6 0.92:0.1 1:0, lane 1 0:0 0.6:0.15 0.7:1 1:0.1, lane 2 0:0.6 0.6:1 0.72:0.1 1:0.5
macro Teeth: Spit.level by +12, Jaws.level by +8, Jaws.drive to 10
macro Rabid: lfo 1.rate to 45, Drive.amount to 32, Drive.output to -6
macro Mother: Mouth.octave to -3, Cords.octave to -3, f1.cutoff to 200, Chest.octave to -3, Bark.octave to -3, Bass to 22
macro Pup: Mouth.Throat to 10, Cords.octave to 0, Mouth.octave to 0
macro Rattle: Rattle.level by 9
macro Crypt: Reverb.mix to 60, Reverb.size to 60, Reverb.decay to 5
macro Muzzle: f1.reso to 90, f1.mix to 100
macro Ghost: Rattle>Cords.amount to 0, Drive.mix to 0, Mouth.Air to 100
random 2: rate 2.55, smooth 43, seed 823
route random 2 > f1.cutoff 6, both
route random 2 > Cords.fine 6, both
route random 2 > Rattle.fine -8, both
route random 2 > Spit.level 5, both
set Epic 38, Scale 1.5, Clip 40
set Drift 18, Analog 25, Voice spread 16
set Voices 5
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Bass 30, OTT 45
)",
R"(Cellar Thing
Something wet talks to itself under the floor, sloshing, and knocks. Try long lengths and Bubbles.
wet, gurgle, slime, murmur
main -1.0
layer Gurgle: Legion / Droplets, Scatter 70, Density 55, Chord 30, mix -4, level 2.2, octave -1, amp 0.02 1 100 0.2
layer Tongue: Legion / Grain vowel, Ratio 40, Formant 25, Width 55, mix 0, level 4.2, octave -2, amp 0.02 1 100 0.2
layer Chest: Idol, Shape 1 0.6, Level 1 90, Noise 15, Colour 0.3, mix -4, level 2.8, octave -2, amp 0.02 1 100 0.2
layer Lips: Legion / Zaps, Circuit 30, Dive 60, Tail 25, mix -6, level -9.5, octave -1, amp 0.001 1 100 0.1
layer Slosh: Legion / Falling grains, Scatter 50, Grains 45, Direction 30, octave -2, mix -8, level -2.0, delay 0.3, starts at delay, amp 0.4 1 100 0.3
layer Knock: Legion / Hand drum, Skin 30, Hit 40, Damping 55, octave -2, mix -4, level 6.0, delay 1.45, starts at delay, amp 0.001 0.5 0 0.1
layer Underweight: Idol, Shape 1 0, Level 1 100, octave -2, level -13, amp 0.03 1 80 0.4, to direct
tie Gurgle > Tongue ring 85, bias 20, release 60
tie Gurgle > Lips strike 85, own 0, threshold -38, hold 70, before 10
tie Tongue > Chest vocode 70, bands 16, formant -4
tie Lips > Tongue fm 45, range 6
lfo 1: Drawn, rate 0.8, draw 0:0.4 0.1:0.9 0.22:0.15 0.35:0.7 0.47:0.3 0.6:1 0.73:0 0.88:0.75 1:0.4
lfo 2: Drawn, rate 0.4, draw 0:0.6 0.13:0 0.25:0.8 0.4:0.45 0.52:1 0.66:0.2 0.8:0.55 0.9:0.05 1:0.6
route lfo 1 > Tongue.Formant 60, both
route lfo 2 > Tongue.fine 80, both
route lfo 1 > f1.cutoff 18, both
route lane 1 > Tongue.Width to 95
filter 1: Vowel Ah to Oh, cutoff 420, reso 45, character 35, mix 65
fx Chorus: Comb, voices 2, rate 0.5, depth 5, delay 8, feedback 45, mix 25
fx Reverb: Room, size 24, decay 1.1, high decay 0.3, mix 18
gesture 2.4: once, key C3, pitch 0:-3 0.2:4 0.35:-2 0.5:6 0.65:1 0.8:3 1:-9, level 0:0 0.08:0.9 0.25:0.5 0.33:1 0.5:0.6 0.6:1 0.8:0.45 1:0, lane 1 0:0 0.3:1 0.5:0.2 0.7:0.9 1:0
macro Bubbles: Gurgle.level by 9, Gurgle.Density to 90
macro Lips: Lips.level by 11
macro Bigger: Tongue.octave to -3, Chest.octave to -3, f1.character to 0
macro Pipe: Chorus.mix to 80, Chorus.feedback to 88
macro Restless: lfo 1.rate to 3.2, lfo 2.rate to 2.2
macro Drain: Reverb.mix to 65, Reverb.decay to 5
macro Mouthy: f1.mix to 100, f1.reso to 85, Tongue.level by 5
macro Dry: Gurgle.level by -30, Lips.level by -30, Gurgle>Tongue.amount to 0
random 2: rate 3.30, smooth 65, seed 11
route random 2 > f1.cutoff 5, both
route random 2 > Gurgle.fine 8, both
route random 2 > Lips.level 4, both
fx Drive: Tape, amount 4, bias 30
set Epic 38, Scale 2.5, Clip 30
set Drift 20, Analog 30, Voice spread 17
set Voices 11
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Delay: Stones: Into The Pit, mix 10
set Bass 30, OTT 45
)",
R"(Hill Giant
Stones shift, the hill draws breath, then one word from deep inside and gravel falls after it.
giant, stone, voice, huge
main -2.3
layer Shift: Legion / Scrap metal, Object 10, Hardness 40, Damping 85, Strike 85, Spread 70, octave -2, mix -6, level -2.2, amp 0.001 0.45 0 0.1, to effects
layer Inhale: Breath / Lips / Breath, Pressure 2.5, Hiss 90, Growl 60, octave -1, mix -11, level -7.5, delay 0.08, starts at delay, amp 0.38 0.08 0 0.03, to effects
layer Voice: Choir / Bass / Soft / from O / to E, Count 3, Scatter 12, Throat -11, Tension 70, Air 20, Glide 500, Timing 25, octave -2, velocity 75, mix 0, level 6.0, delay 0.52, starts at delay, amp 0.09 1.7 0 0.3, to f1
layer Growl: Legion / Two-tone FM, Ratio 22, Depth 55, Feedback 35, octave -2, mix -7, level -5.0, delay 0.52, starts at delay, amp 0.03 1.5 0 0.3, to f1
layer Chest: Idol, Shape 1 0, Level 1 100, Shape 2 1, Level 2 18, Tune 2 0.12, octave -3, semitone 5, mix -5, level -7.3, delay 0.54, starts at delay, amp 0.12 1.7 0 0.3, to direct
layer Plosive: Legion / Hand drum, Skin 35, Hit 55, Damping 55, Strike 90, octave -2, Spread 65, velocity 80, mix -2, level 5.0, delay 0.5, starts at delay, amp 0.001 0.3 0 0.08, to effects
layer Step: Legion / Bass drum, Attack 30, Brightness 20, Decay 62, octave -2, velocity 80, mix -2, level 3.0, delay 0.5, starts at delay, amp 0.001 0.6 0 0.2, to direct
layer Gravel: Legion / Shakers, Object 55, Shake 60, Decay 75, Strike 75, Spread 90, octave -1, mix -10, level 0.8, delay 1.45, starts at delay, amp 0.05 1.1 0 0.3, to effects
env 2: attack 0.45, decay 1.0, sustain 0, delay 0.52
route env 2 > Voice.Vowel to 100
route env 2 > Voice.Open to 95
route env 2 > f1.cutoff to 2200
env 3: attack 0.25, decay 1.1, sustain 0, delay 0.52
route env 3 > Voice.semitone by 3
route env 3 > Chest.semitone by 3
filter 1: Ladder low-pass 24, cutoff 600, reso 15, character 60
fx Compressor: threshold -24, ratio 3, attack 20, release 200, makeup 3
fx EQ: Low cut 28 0 0.7, Bell 450 -2 1
fx Reverb: Cave, size 75, decay 3.6, high decay 0.25, mix 18
gesture 2.8: once, key C3
macro Stones: Shift.level by +8, Shift.drive to 8, Gravel.level by +12
macro Wind: Inhale.level by +14, Inhale.drive to 10
macro Word: Voice.Tension to 100, Voice.Glide to 60, Voice.Air to 80, Growl.level by -20
macro Angry: f1.drive to 24, Growl.level by +7, Growl.drive to 12, f1.level to -5
macro Valley: Reverb.mix to 55, Reverb.decay to 13
macro Troll: Voice.Throat to 0, Voice.octave to -1, Growl.octave to -1
macro Buried: f1.cutoff to 130
macro Twins: Voice.Scatter to 50, Voice.Count to 6, Voice.Timing to 150
random 2: rate 3.00, smooth 49, seed 57
route random 2 > Voice.fine -5, both
route random 2 > Growl.fine 8, both
set Epic 56, Scale 6, Clip 30
set Drift 10, Voice spread 14
set Voices 9
fx Drive: Tape, amount 4
set Bass 30, OTT 45
)",
R"(Moth Queen
Dry wings, and a small cruel voice inside them. Hold the key; let go and she settles.
insect, wings, chitter, alien
main -1.0
layer Wing: Legion / Pulse voice, Formant 70, Pulse 35, Clusters 70, mix -2, level -5.0, octave -1, amp 0.03 1 100 0.25
layer Dust: Idol, Level 1 0, Noise 100, Colour 2.2, mix -4, level -15.7, amp 0.03 1 100 0.2
layer Voice: Legion / Talker, Model 40, Size 80, Sound 30, mix 0, level -9.1, octave 1, amp 0.03 1 100 0.2
layer Legs: Iron / Bar / Bone / Stick / Rings on, Hardness 95, Contact 0.2, Decay 0.2, Size 12, mix 0, level 6.0, octave 1, amp 0.001 1 100 0.1
layer Clock: Idol, amp 0 0.055 0 0.01, loop, mute
layer Thorax: Idol, Shape 1 2, Level 1 80, Noise 20, Colour 0.2, octave -2, mix -10, level -18.4, amp 0.05 1 100 0.3, to effects
layer Underweight: Idol, Shape 1 0, Level 1 100, octave -2, level -13, amp 0.03 1 80 0.4, to direct
tie Wing > Dust ring 95, bias 5
tie Wing > Voice vocode 60, bands 28, formant 5
tie Clock > Legs strike 80, own 0, threshold -34, hold 30, before 6
lfo 1: Triangle, rate 7.5
lfo 2: Sine, rate 0.7
lfo 3: Drawn, rate 1.1, draw 0:0.4 0.1:0.9 0.22:0.15 0.35:0.7 0.47:0.3 0.6:1 0.73:0 0.88:0.75 1:0.4
route lfo 1 > Dust.level 30, both
route lfo 1 > Thorax.level -30
route lfo 3 > Voice.Sound 70, both
route lfo 3 > Voice.fine 90, both
route lfo 2 > Wing.fine 60, both
route lfo 2 > Wing.pan 60, both
route lfo 3 > Clock.decay 25, both
filter 1: State high-pass, cutoff 380, reso 15
filter 2: Phaser 8, cutoff 3000, reso 50, character 40, mix 50
route lfo 2 > f2.cutoff 20, both
fx Delay: Crushed, ms, Ping-pong, 1 time 0.09, 1 level 70, feedback 30, mix 14
fx Reverb: Room, size 10, decay 0.5, mix 12
hold 2.2
gesture 2: hold, key C3, pitch 0:-5 0.2:0 0.5:3 0.7:-1 1:0, level 0:0 0.1:1 1:0.9
macro Voice: Voice.level by 9
macro Legs: Legs.level by +12, Legs.drive to 18, Clock.decay to 0.025, Legs.Decay to 1.5, Legs.Size to -6
macro Swarm: Wing.voices to 6, Wing.detune to 60, Dust.level by 5
macro Low: Wing.octave to -3, Voice.octave to -1
macro Nervous: lfo 3.rate to 4, lfo 1.rate to 19, lfo 2.rate to 5
macro Phase: f2.mix to 100, f2.reso to 92
macro Cocoon: Voice.High cut to 900, Dust.Colour to 0, Legs.level by -20, Wing.High cut to 1400
macro Shimmer: Delay.mix to 60, Delay.feedback to 82
random 2: rate 3.30, smooth 51, seed 728
route random 2 > f1.cutoff 6, both
route random 2 > Dust.fine -7, both
route random 2 > Legs.level 3, both
fx Drive: Tape, amount 4, bias 26
set Epic 38, Scale 1.5, Clip 25
set Drift 18, Analog 24, Voice spread 8
set Voices 9
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Bass 30, OTT 45
)",
R"(Marsh Chorus
Three frogs that never quite agree. Hold the key; each key is another pond.
frog, night, swamp, rhythm
main -3.2
layer Bull: Legion / Pulse voice, Formant 20, Pulse 60, Clusters 15, mix 0, level 1.8, octave -3, amp 0.001 1 100 0.1
layer Tree: Legion / Sung vowel, Brightness 70, Vowel 30, Chorus 0, mix 0, level 6.0, octave 1, amp 0.001 1 100 0.1, pan 45
layer Reed: Breath / Reed, Pressure 3.2, Bell 20, mix -5, level -3.6, pan -50, amp 0.01 1 100 0.1
layer Throat: Choir / Bass / Hard / from U / to O, Count 1, Vibrato 0, Throat -8, mix -2, level 2.5, octave -2, amp 0.001 1 100 0.1
layer Underweight: Idol, Shape 1 0, Level 1 100, octave -2, level -13, amp 0.03 1 80 0.4, to direct
tie Bull > Throat vocode 85, bands 20
tie Tree > Reed ring 80, bias 10
tie Throat > Tree duck 45, threshold -22, slope 4, release 60
steps 1: rate 1/16, count 12, values 0 0.5 0 1 1 1 0.1 0.6 1 1 1 1, smooth 12
steps 2: rate 1/16, count 7, values 1 0 1 0 1 0 1, smooth 10
lfo 1: Square, rate 23, smooth 20
route steps 1 > Bull.level -75
route steps 1 > Throat.level -75
route steps 2 > Tree.level -70
route steps 2 > Reed.level -70
route steps 1 > Throat.Vowel to 90
route steps 2 > Tree.Vowel to 75
route lfo 1 > Reed.level -45
filter 1: Pipe, cutoff 330, reso 30, character 60, mix 35
fx Delay: Dark, ms, 1 time 0.42, 1 level 60, 2 time 0.71, 2 level 45, 1 pan -70, 2 pan 80, feedback 15, mix 16
fx Reverb: Hall, size 60, decay 1.8, mix 18
hold 3
macro Bull: Bull.level by 5, Bull.Formant to 45, Tree.level by -14, Reed.level by -14
macro Tree: Tree.level by +9, Tree.drive to 10, Tree.Brightness to 100, Tree.octave to 2
macro Night: Bull.semitone to -5, Throat.semitone to -5, Tree.semitone to 7, Tree.level by 5, Tree.High cut to 1500
macro Toad: Bull.octave to -4, Throat.octave to -3, Tree.octave to 0
macro Far: Reverb.mix to 65, Reverb.high decay to 0.15, Bull.High cut to 900
macro Culvert: f1.mix to 100, f1.reso to 80
macro Purr: lfo 1.rate to 48, Reed.level by 9
macro Sour: Reed.semitone to 6, Tree.semitone to 1, Throat.semitone to -1
random 2: rate 2.40, smooth 43, seed 436
route random 2 > f1.cutoff 7, both
route random 2 > Bull.fine 7, both
route random 2 > Tree.fine -6, both
fx Drive: Tape, amount 3, bias 23
set Epic 38, Scale 3, Clip 30
set Drift 14, Analog 26, Voice spread 15
set Voices 11
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Bass 30, OTT 45
)",
R"(Bone Crow
One hoarse caw and the clap of wings leaving, or three caws if you ask for them.
bird, crow, caw, hoarse
main -2.8
layer Syrinx: Legion / Brass, Lip 60, Breath 75, Bell 55, mix -2, level 2.2, octave 1, amp 0.005 1 100 0.06
layer Rasp: Legion / Two-tone FM, Ratio 38, Depth 80, Feedback 75, mix -3, level -6.0, amp 0.005 1 100 0.06
layer Beak: Choir / High / Hard / from E / to A, Count 1, Tension 100, Air 40, Vibrato 0, mix 0, level 6.0, octave 1, amp 0.005 1 100 0.06
layer Clack: Legion / Hand drum, Skin 80, Hit 80, Damping 75, octave 1, mix -7, level -1.2, delay 0.02, starts at delay, amp 0 0.12 0 0.06
layer Wings: Idol, Level 1 0, Noise 100, Colour 0.25, mix -10, level 1.7, delay 0.42, starts at delay, amp 0.08 0.45 0 0.1, to effects
layer Underweight: Idol, Shape 1 0, Level 1 100, octave -2, level -13, amp 0.03 1 80 0.4, to direct
tie Rasp > Beak vocode 85, bands 24, formant 2
tie Rasp > Syrinx fm 55, range 5
tie Beak > Syrinx vocode 40, bands 18
lfo 1: Square, rate 38, smooth 35
lfo 2: Square, rate 9, smooth 45
route lfo 2 > Wings.level -45
route lfo 1 > Rasp.level -35, via lane 2
route lane 1 > Beak.Vowel to 100
route lane 1 > f1.cutoff to 2600
filter 1: Ladder band-pass, cutoff 1300, reso 25, drive 9, character 30
fx Delay: Clean, ms, 1 time 0.95, 1 level 100, 2 time 1.95, 2 level 90, feedback 0, mix 0
fx Reverb: Hall, size 55, decay 1.3, high decay 0.35, mix 14
gesture 1: once, key C3, pitch 0:-7 0.08:1 0.22:0 0.39:-2 0.55:-11 1:-11, level 0:0 0.055:1 0.33:0.8 0.47:0.35 0.55:0.5 1:0.5, lane 1 0:0 0.14:1 0.39:0.7 0.55:0 1:0, lane 2 0:0.3 0.28:0.7 0.55:1 1:1
macro Three: Delay.mix to 45
macro Raven: Beak.octave to 0, Syrinx.octave to 0, Rasp.octave to -1
macro Hoarse: lfo 1.rate to 24, Rasp.level by 7, Beak.Air to 100
macro Beak: Clack.level by +10, Clack.drive to 24, Clack.Damping to 10, Clack.decay to 0.6, Clack.octave to 0, Beak.Tension to 0
macro Gull: Rasp>Beak.amount to 10, Syrinx.level by 7, Rasp.Depth to 10
macro Moor: Reverb.mix to 60, Reverb.decay to 6
macro Cage: f1.reso to 85
macro Grated: f1.drive to 24, f1.level to -12, Syrinx.Grit to 90, Rasp.Grit to 90
random 2: rate 2.55, smooth 51, seed 771
route random 2 > f1.cutoff 7, both
route random 2 > Syrinx.fine 8, both
route random 2 > Rasp.fine -6, both
route random 2 > Clack.level 3, both
fx Drive: Tape, amount 3, bias 22
set Epic 38, Scale 2, Clip 40
set Drift 18, Analog 27, Voice spread 9
set Voices 10
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Bass 30, OTT 45
)",
R"(Small Devil
It laughs in five quick steps and is pleased with itself. Try Speed, and fifths for a pair.
imp, laugh, goblin, comic
main -3.6
layer Glee: Choir / Tenor / Hard / from E / to A, Count 1, Tension 95, Air 25, Throat 6, Vibrato 0, mix 0, level 6.0, amp 0.004 1 100 0.08
layer Nose: Legion / Talker, Model 20, Size 65, Sound 55, mix -2, level 1.2, amp 0.004 1 100 0.08
layer Reed: Breath / Reed / Slurred, Pressure 4.5, Bell 35, Growl 55, key follow 20, mix -7, level -12.1, amp 0.004 1 100 0.08
layer Hah: Idol, Level 1 0, Noise 100, Colour 1.2, mix -9, level -6.2, amp 0.004 1 100 0.06
layer Belly: Legion / Two-tone FM, Ratio 25, Depth 35, Feedback 20, octave -1, mix -10, level -11.4, amp 0.004 1 100 0.08, to effects
layer Underweight: Idol, Shape 1 0, Level 1 100, octave -2, level -13, amp 0.03 1 80 0.4, to direct
tie Reed > Glee vocode 65, bands 26, formant 2, unvoiced 0
tie Glee > Nose vocode 65, bands 26
tie Glee > Hah vocode 90, bands 18
lfo 1: Drawn, draw 0:0 0.08:1 0.45:0.7 0.6:0.05 1:0, rate 6.2, start Retrig
route lfo 1 > Glee.level 60, both
route lfo 1 > Belly.level 60, both
route lfo 1 > Nose.level 60, both
route lfo 1 > Reed.level 60, both
route lfo 1 > Glee.Vowel 45, both
route lfo 1 > Glee.fine 100, both
route lane 1 > Glee.Throat to 1
filter 1: Vowel Ee to Oo, cutoff 1800, reso 25, character 65, mix 40
route lane 1 > f1.cutoff to 700
fx Chorus: Ensemble, voices 2, rate 3, depth 1, mix 18
fx Reverb: Room, size 12, decay 0.7, mix 14
gesture 1.1: once, key C4, pitch 0:2 0.15:7 0.35:4 0.55:5 0.75:1 1:-6, level 0:0 0.03:1 0.8:0.75 1:0, lane 1 0:0 1:1
macro Speed: lfo 1.rate to 13
macro Demon: Glee.octave to -1, Nose.octave to -2, Reed.octave to -1, Glee.Throat to -10, Glee.level by -12, Reed.level by -8
macro Nose: Nose.level by 12, Glee.level by -20, Reed.level by -20
macro Breath: Hah.level by 11, Glee.Air to 100
macro Kazoo: Reed.level by 12, Reed.Growl to 100, Reed>Glee.amount to 0, Glee.level by -10
macro Pair: Glee.voices to 2, Glee.detune to 90, Nose.semitone to 4, Reed.semitone to -5
macro Cellar: Reverb.mix to 60, Reverb.size to 40, Reverb.decay to 4
macro Straight: lfo 1.depth to 15
random 2: rate 3.60, smooth 64, seed 703
route random 2 > f1.cutoff 7, both
route random 2 > Nose.fine -9, both
route random 2 > Hah.level 5, both
fx Drive: Tape, amount 3, bias 26
set Epic 38, Scale 1.5, Clip 35
set Drift 16, Analog 24, Voice spread 17
set Voices 11
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Delay: Stones: Cavern Collapse, mix 10
set Bass 30, OTT 45
)",
R"(Deep Caller
A long call from very far down, with the weight of the thing under it. Hold low keys; try Answer.
whale, sea, underwater, long
main -3.4
layer Call: Strings / Bowed / Gut, Speed 18, Force 45, Rosin 30, Size -11, Body mix 80, mix 0, level 6.0, octave -1, amp 0.3 1 100 1.2
layer Song: Legion / Filtered saw, Resonance 45, Cutoff 25, Wave 20, mix -5, level -6.2, amp 0.35 1 100 1
layer Belly: Idol, Shape 1 0, Level 1 100, Sub 50, mix -5, level -10.7, octave -2, amp 0.4 1 100 1
layer Click: Legion / Two shapes, Detune 80, Square 90, Saw 20, mix -11, level -14.0, octave -4, amp 0.2 1 100 0.5
layer Mass: Idol, Shape 1 0, Level 1 100, Level 2 0, octave -3, mix -6, level -10.1, amp 0.9 1 100 1.5, to direct
tie Song > Call vocode 60, bands 28, formant -5
tie Belly > Song fm 40, range 5
tie Click > Call excite 65, colour 5, own 100
lfo 1: Sine, rate 4.3, rise 1
lfo 2: Sine, rate 0.31
route lfo 1 > Call.fine 45, both, via lane 2
route lfo 2 > Click.level 35, both
route lane 1 > Song.Cutoff to 60
route lane 1 > f1.cutoff to 2100
filter 1: OTA low-pass 24, cutoff 380, reso 35, character 20
fx Delay: Dark, ms, 1 time 1.4, 1 level 70, 2 time 2.3, 2 level 45, 1 pan 60, 2 pan -60, feedback 30, high cut 1500, mix 26
fx Reverb: Cave, size 80, decay 7, low decay 1.4, high decay 0.25, mix 36
gesture 4: once, key C3, pitch 0:-4 0.25:3 0.5:1 0.7:10:0.4 0.85:7 1:-5, level 0:0 0.25:0.85 0.45:0.6 0.7:1 1:0, lane 1 0:0 0.3:0.6 0.5:0.2 0.7:1 1:0, lane 2 0:0 0.6:1 1:0.3
macro Answer: Delay.mix to 65, Delay.feedback to 65
macro Clicks: Click.level by 14, Click>Call.amount to 100
macro Belly: Belly.level by +6, Belly.octave to -3, Mass.level by +7
macro Young: Call.octave to 1, Song.octave to 1, Belly.octave to -1
macro Trench: f1.cutoff to 120
macro Surface: Reverb.mix to 0, Delay.mix to 0, f1.cutoff to 1500
macro Trill: lfo 1.rate to 12, Song.Resonance to 95
macro Rust: Call.Rosin to 100, Call.Force to 100, Song.Grit to 90, Call.drive to 18, Song.drive to 12
random 2: rate 3.60, smooth 47, seed 21
route random 2 > f1.cutoff 6, both
route random 2 > Song.fine -9, both
fx Drive: Tape, amount 3, bias 31
set Epic 51, Scale 6, Clip 20
set Drift 18, Analog 24, Voice spread 8
set Voices 9
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Bass 30, OTT 45
)",
R"(Hive Talk
A clipped, clicking language with grammar in it. Hold the key; each key is another speaker.
alien, language, insect, clicks
main 0.4
layer Word: Legion / Talker, Model 75, Size 45, Sound 20, mix 0, level -5.9, amp 0.002 1 100 0.08
layer Buzz: Codex / Few Bits / Spectral, Frame 40, Spread 3, mix -5, level -18.9, octave -1, amp 0.002 1 100 0.08
layer Tick: Iron / Bar / Bone / Stick / Rings on, Hardness 100, Contact 0.1, Decay 0.06, Stretch 30, mix -4, level 6.0, octave 2, amp 0.001 1 100 0.06
layer Beat: Idol, amp 0 0.11 0 0.01, loop, mute
layer Wet: Legion / Hand drum, Skin 75, Hit 70, Damping 65, mix -3, level -8.7, octave 1, amp 0.001 1 100 0.06
layer Thorax: Legion / Bass drum, Attack 20, Brightness 25, Decay 30, octave -1, mix -9, level -19.0, amp 0.001 1 100 0.06, to direct
tie Buzz > Word vocode 85, bands 24, formant 3
tie Beat > Thorax strike 75, own 0, threshold -34, hold 40, before 6
tie Beat > Tick strike 85, own 0, threshold -34, hold 40, before 6
tie Tick > Wet strike 85, own 0, threshold -38, hold 60, delay 40, before 8
tie Wet > Buzz ring 60, bias 45
lfo 1: Drawn, rate 1.15, draw 0:0.6 0.13:0 0.25:0.8 0.4:0.45 0.52:1 0.66:0.2 0.8:0.55 0.9:0.05 1:0.6
random 2: rate 5.3, seed 41
steps 1: rate 1/16, count 11, values 0 0.3 1 0 0.7 0.1 1 1 0.2 0 1, smooth 12
route steps 1 > Word.level -70
route lfo 1 > Word.Sound 95, both
route random 1 > Tick.Size 40, both
route random 2 > Word.semitone 45, both
route random 2 > Beat.decay 45, both
route random 1 > Wet.pan 70, both
filter 1: Comb minus, cutoff 780, reso 50, character 35, mix 45
route random 2 > f1.cutoff 20, both
fx Transient: Highs, attack 5
fx Reverb: Cave, size 30, decay 1, mix 14
hold 3
macro Clicks: Tick.level by 7, Wet.level by 7, Word.level by -12
macro Speech: Word.level by 7, Tick.level by -12
macro Elder: Word.octave to -1, Buzz.octave to -2, Wet.octave to -1, Beat.decay to 0.22
macro Haste: Beat.decay to 0.04, lfo 1.rate to 4, Word.octave to 1
macro Chitin: f1.reso to 90, f1.mix to 90
macro Wide: Tick.Stereo to 100, Buzz.voices to 5, Buzz.detune to 50, Word.voices to 3
macro Cave: Reverb.mix to 60, Reverb.decay to 6
macro Clear: Buzz>Word.amount to 5, Wet>Buzz.amount to 0
route random 1 > f1.cutoff 4, both
route random 1 > Word.fine 8, both
route random 1 > Buzz.fine -6, both
route random 1 > Wet.level 4, both
fx Drive: Tape, amount 4, bias 34
set Epic 38, Scale 1.5, Clip 35
set Drift 13, Analog 30, Voice spread 11
set Voices 8
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Bass 30, OTT 45
)",
R"(Ember Drake
It draws breath, then roars with a fire behind the teeth and the ground shaking. Play it low and long.
dragon, roar, fire, huge
main -5.9
layer Inhale: Breath / Flute / Breath, Pressure 1.3, Hiss 100, Bell 90, octave -1, mix -10, level -1.0, amp 0.26 0.07 0 0.03, to effects
layer Roar: Breath / Lips / Overblow 1, Pressure 5.5, Buzz 80, Growl 85, Bell 260, octave -1, voices 2, detune 30, velocity 75, mix -1, level 2.0, delay 0.3, starts at delay, amp 0.06 1 100 0.5
layer Gullet: Legion / Saw crowd, Scatter 80, Density 65, Overlap 40, octave -2, mix -3, level 5.3, delay 0.3, starts at delay, amp 0.04 1 100 0.5
layer Jaw: Choir / Bass / Hard / from O / to A, Count 3, Scatter 40, Tension 100, Throat -7, octave -1, mix 0, level 6.0, delay 0.3, starts at delay, amp 0.03 1 100 0.5
layer Fire: Idol, Level 1 0, Noise 100, Colour 0.9, mix -6, level -1.1, delay 0.42, starts at delay, amp 0.25 1 100 0.7
layer Floor: Legion / Folded sine, Fold 25, Curve 30, octave -3, mix -4, level -2.7, delay 0.3, starts at delay, amp 0.05 1 100 0.5, to effects
layer Thud: Legion / Bass drum, Attack 40, Brightness 25, Decay 65, octave -2, velocity 80, mix -1, level 5.3, delay 0.3, starts at delay, amp 0.001 0.8 0 0.2, to direct
layer Embers: Legion / Sparks, Scatter 80, Density 55, Filter 75, octave 2, mix -14, level 6.0, delay 1.9, starts at delay, amp 0.1 1 100 0.6, to effects
tie Gullet > Jaw vocode 85, bands 22, formant -3, unvoiced 20
tie Roar > Gullet fm 55, range 5
tie Gullet > Fire ring 70, bias 15
tie Roar > Floor ring 30, bias 50
random 1: rate 24, smooth 45
route random 1 > Roar.fine 70, both
route random 1 > Fire.level -20
route lane 1 > Jaw.Vowel to 100
route lane 1 > f1.cutoff to 5200
route lane 2 > Roar.Growl to 100
filter 1: OTA low-pass 12, cutoff 600, reso 30, drive 6, character 45
fx Drive: Tape, amount 6
fx Compressor: threshold -22, ratio 3, attack 25, release 200, makeup 3
fx Reverb: Cave, size 70, decay 3.6, mix 19
gesture 3: once, key C3, pitch 0:-9 0.09:-7 0.11:-5 0.24:2 0.45:4 0.72:-2 1:-12, level 0:0.4 0.09:0.6 0.11:1 0.4:1 0.76:0.75 1:0, lane 1 0:0 0.1:0 0.28:1 0.72:0.6 1:0, lane 2 0:0.2 0.6:0.8 1:1
macro Fire: Fire.level by +11, Fire.drive to 10, Embers.level by +12
macro Wrath: Drive.amount to 34, Drive.output to -7, Roar.level by +5, Roar.drive to 6
macro Ancient: Jaw.octave to -2, Roar.octave to -2, Gullet.octave to -3, Bass to 45, Sub tune to 30
macro Wyrmling: Jaw.octave to 0, Roar.octave to 0, Gullet.octave to -1, Jaw.Throat to 7, Thud.level by -30, Floor.level by -30
macro Gullet: Gullet>Jaw.formant to 12, Gullet>Jaw.bands to 8, Jaw.level by +7, f1.reso to 65
macro Mountain: Reverb.mix to 60, Reverb.decay to 12
macro Smoulder: f1.cutoff to 110, f1.drive to 0, Fire.Colour to 0
macro Ground: Floor.level by +9, Floor.drive to 8, Thud.level by +6
random 2: rate 3.45, smooth 59, seed 755
route random 2 > Gullet.fine -8, both
route random 2 > Floor.level 5, both
set Epic 68, Scale 6, Clip 35
set Drift 12, Voice spread 8
set Voices 9
set Bass 30, OTT 45
)",
R"(Hungry Door
A door that has learned to speak from people who begged at it, and then it slams. Try Hinge.
door, creak, mimic, horror
main -1.8
layer Hinge: Strings / Bowed / Wire, Speed 7, Force 90, Rosin 95, Place 7, Body mix 40, mix 0, level -3.8, octave -1, amp 0.02 1 100 0.15
layer Throat: Choir / Tenor / Soft / from I / to O, Count 1, Tension 80, Throat -4, Air 15, mix -2, level -3.7, octave -1, amp 0.03 1 100 0.2
layer Panel: Iron / Plate / Wood / Hand / Rings on, Hardness 35, Decay 0.4, Size -12, mix -6, level -7.1, amp 0.01 1 100 0.3
layer Gasp: Breath / Flute / Breath, Pressure 0.6, Hiss 100, mix -11, level -18.2, octave -1, amp 0.1 1 100 0.3
layer Slam: Iron / Plate / Wood / Hammer, Hardness 55, Decay 0.8, Size -15, Noise 30, velocity 80, mix -1, level 6.0, delay 2.25, starts at delay, amp 0.001 0.9 0 0.3, to effects
layer Jamb: Legion / Bass drum, Attack 45, Brightness 30, Decay 55, octave -2, velocity 80, mix -1, level -2.7, delay 2.25, starts at delay, amp 0.001 0.6 0 0.1, to direct
tie Hinge > Throat vocode 90, bands 30, formant -1, unvoiced 0
tie Hinge > Panel excite 90, own 25
tie Throat > Gasp vocode 60, bands 20
lfo 1: Drawn, rate 2.1, draw 0:0.6 0.13:0 0.25:0.8 0.4:0.45 0.52:1 0.66:0.2 0.8:0.55 0.9:0.05 1:0.6
route lfo 1 > Hinge.Speed 14, both
route lane 1 > Throat.Vowel to 100
route lane 1 > Hinge.fine to 100
route lane 2 > Hinge.Speed to 24
filter 1: Pipe, cutoff 240, reso 35, character 30, mix 35
fx EQ: Bell 1100 4 1.2, High shelf 7000 -4 0.7
fx Reverb: Room, size 28, decay 1.2, mix 17
gesture 3.2: once, key C3, pitch 0:-2 0.1:3 0.24:-1 0.38:7 0.48:5 0.59:9 0.68:2 0.7:0 1:0, level 0:0 0.055:0.9 0.21:0.5 0.35:1 0.56:0.8 0.68:0 0.69:1 1:1, lane 1 0:0 0.2:0.7 0.31:0.1 0.52:1 0.69:0.3 1:0, lane 2 0:0.1 0.34:0.6 0.55:1 0.69:0 1:0
macro Hinge: Hinge.level by 7, Throat.level by -8
macro Words: Throat.level by 7, Throat.Open to 100, Hinge>Throat.bands to 32, Hinge.level by -8
macro Boards: Panel.level by 15, Panel.Decay to 1.5, Hinge.level by -4
macro Gasp: Gasp.level by 13
macro Gate: Hinge.octave to -2, Throat.octave to -2, Panel.Size to -22, Slam.Size to -24, Bass to 40
macro Cupboard: Hinge.octave to 0, Throat.octave to 0, Panel.Size to 2, Throat.Throat to 5
macro Hall: Reverb.mix to 60, Reverb.decay to 5
macro Stutter: lfo 1.rate to 9, Hinge.Force to 40, Hinge.drive to 6
random 2: rate 2.85, smooth 54, seed 652
route random 2 > f1.cutoff 4, both
route random 2 > Throat.fine -7, both
route random 2 > Gasp.level 5, both
fx Drive: Tape, amount 3, bias 32
set Epic 40, Scale 3.5, Clip 40
set Drift 13, Analog 33, Voice spread 16
set Voices 8
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Bass 30, OTT 45
)",
R"(Sleeper Below
Slow breathing from something very large, felt in the floor. Hold the key; try Dream.
breathing, sleep, monster, loop
main -7.2
layer Nose: Idol, Level 1 0, Noise 100, Colour 0.9, mix 0, level 6.0, amp 0.05 1 100 0.6
layer Snore: Legion / Buzz voice, Formant 2 25, Formant 1 20, Window 80, mix -3, level 3.5, octave -4, amp 0.05 1 100 0.4
layer Lung: Breath / Lips / Breath, Pressure 1.8, Hiss 100, Growl 40, mix -5, level 3.9, octave -2, amp 0.05 1 100 0.6
layer Dream: Choir / Bass / Breath / from U / to O, Count 2, Air 70, Throat -9, mix -13, level -2.2, octave -1, amp 0.4 1 100 0.8
layer Deep: Idol, Shape 1 0, Level 1 100, Level 2 0, octave -3, semitone 2, mix -6, level -15.8, amp 0.3 1 100 0.8, to direct
tie Snore > Nose vocode 45, bands 20, unvoiced 45
tie Snore > Lung excite 70, own 60
tie Nose > Dream vocode 60, bands 24
filter 1: Vowel Ah to Oh, cutoff 300, reso 35, character 15, mix 60
route lane 1 > f1.cutoff to 850
route lane 1 > Deep.level 60
route lane 1 > Nose.Colour to 1.8
route lane 2 > Snore.level 45
route lane 2 > Snore.Formant 1 to 45
fx Reverb: Cave, size 40, decay 2.4, high decay 0.3, mix 22
hold 4.6
gesture 4.4: loop, key C3, pitch 0:0 0.2:2 0.42:3 0.5:-2 0.7:-4 1:-5, level 0:0.05 0.18:0.75 0.4:0.9 0.47:0.08 0.55:0.8 0.75:0.55 0.95:0.05 1:0.05, lane 1 0:0.2 0.4:1 0.5:0.5 1:0, lane 2 0:0.3 0.2:1 0.42:0.8 0.48:0 1:0.1
macro Snore: Snore.level by 12, Nose.level by -9
macro Dream: Dream.level by 18, Nose.level by -5
macro Size: Snore.semitone to -9, Lung.octave to -3, f1.character to 0, Deep.semitone to -3, Deep.level by +6
macro Rasp: Lung.Growl to 100, Lung.level by 16, Lung.Hiss to 20, Nose.level by -6
macro Close: Reverb.mix to 0, f1.mix to 20
macro Cavern: Reverb.mix to 65, Reverb.decay to 9
macro Mouth: f1.reso to 90, f1.mix to 100
macro Fever: Nose.Colour to 3, Nose.level by 6, Snore.semitone to 9
random 2: rate 2.40, smooth 58, seed 560
route random 2 > f1.cutoff 6, both
route random 2 > Nose.fine 8, both
route random 2 > Snore.fine -6, both
route random 2 > Dream.level 4, both
fx Drive: Tape, amount 3, bias 30
set Epic 42, Scale 4, Clip 25
set Drift 20, Analog 34, Voice spread 9
set Voices 10
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Delay: Stones: Into The Pit, mix 10
set Bass 30, OTT 45
)",
R"(Banshee Rise
A scream that climbs over a low drone until it splits with a blow. Use it sparingly.
scream, horror, high, sharp
main -2.3
layer Scream: Choir / High / Hard / Wail / from A / to E, Count 2, Scatter 25, Tension 100, Air 35, Vibrato 40, Rate 7.5, mix 0, level -14.4, amp 0.05 1 100 0.25
layer Split: Breath / Reed / Slurred / Overblow 1, Pressure 5, Growl 30, mix -5, level -23.2, octave 1, amp 0.1 1 100 0.2
layer Edge: Legion / Landscape, Land 60, Radius 55, Offset 40, mix -8, level -21.9, octave 1, amp 0.15 1 100 0.25
layer Air: Idol, Level 1 0, Noise 100, Colour 1.7, mix -8, level -25.0, amp 0.04 1 100 0.25
layer Under: Idol, Shape 1 0.6, Level 1 90, Noise 15, Colour 0.2, octave -3, semitone 2, mix -9, level -28.7, amp 1.1 1 100 0.5, to effects
layer Rend: Legion / Bass drum, Attack 55, Brightness 30, Decay 72, octave -2, velocity 80, mix -4, level -21.8, delay 1.1, starts at delay, amp 0.001 0.9 0 0.3, to direct
layer Howl: Legion / Shawm, Brightness 65, Nasal 70, Breath 35, mix 0, level -16.5, octave 1, amp 0.2 1 100 0.3, pan -30
layer Metal: Legion / Forged iron, Kind 10, Tone 65, Tension 85, mix 8, level 2.0, octave -1, amp 0.05 1 100 0.5, pan 30
tie Split > Scream vocode 65, bands 30, formant 1, unvoiced 10
tie Scream > Edge fm 60, range 7
tie Scream > Air vocode 80, bands 28
tie Scream > Howl vocode 70, bands 28
lfo 1: Sine, rate 9, rise 0.4
random 1: rate 31, smooth 20
route lfo 1 > Scream.fine 55, both
route random 1 > Split.fine 90, both, via lane 2
route random 1 > Scream.level -30, via lane 2
route lane 1 > Scream.Vowel to 100
route lane 2 > Split.Growl to 100
route lane 1 > f1.cutoff to 5200
filter 1: OTA band-pass, cutoff 1500, reso 20, drive 6, mix 60
fx Drive: Tube, amount 5, mix 60
fx Compressor: threshold -22, ratio 4, attack 6, release 120, makeup 4
fx Afterimage: fade 2, smear 50, focus -40, mix 25
fx Reverb: Hall, size 50, decay 3.4, mix 26
gesture 1.8: once, key C4, pitch 0:-9 0.25:0 0.6:5 0.8:9:0.3 0.88:7 1:-3, level 0:0 0.15:0.7 0.6:1 0.88:0.9 1:0, lane 1 0:0 0.6:0.8 1:1, lane 2 0:0 0.5:0.2 0.75:1 1:0.8
macro Split: Split.level by 10, Split.Growl to 100
macro Choir: Scream.Count to 8, Scream.Scatter to 50, Scream.Timing to 120, Scream.level by +5, Scream.drive to 12, Scream.Air to 90
macro Edge: Edge.level by 12
macro Widow: Scream.octave to -1, Split.octave to -1, Edge.octave to -1, Under.level by +6, Bass to 40
macro Breath: Air.level by 12, Scream.level by -7
macro Echoes: Afterimage.mix to 90, Afterimage.fade to 10
macro Moor: Reverb.mix to 60, Reverb.decay to 10
macro Shred: Drive.amount to 36, Drive.output to -6
random 2: rate 2.40, smooth 40, seed 209
route random 2 > f1.cutoff 6, both
route random 2 > Air.level 3, both
set Epic 58, Scale 6, Clip 30
set Drift 16, Analog 25, Voice spread 9
set Voices 7
set Bass 30, OTT 45
)",
R"(Tin Rat
A clockwork rat: squeak, scrabble and spring. Try short lengths in the upper octave.
robot, rat, small, clockwork
main -2.8
layer Squeak: Legion / Chip, Chord 20, Inversion 50, Width 65, mix -2, level 1.1, octave 2, amp 0.004 1 100 0.05
layer Snout: Legion / Sung vowel, Brightness 80, Vowel 15, Chorus 0, mix 0, level 6.0, octave 2, amp 0.004 1 100 0.05
layer Claws: Iron / Bar / Steel / Stick / Rings on, Hardness 95, Contact 0.2, Decay 0.05, Size 6, mix -6, level 5.8, octave 1, amp 0.001 1 100 0.08
layer Clock: Idol, amp 0 0.045 0 0.01, loop, mute
layer Spring: Legion / Spring web, Structure 70, Path 30, Fold 45, mix -12, level -5.5, amp 0.02 1 100 0.2
layer Underweight: Idol, Shape 1 0, Level 1 100, octave -2, level -13, amp 0.03 1 80 0.4, to direct
tie Squeak > Snout vocode 80, bands 24, formant 2
tie Clock > Claws strike 80, own 0, threshold -34, hold 25, before 6
tie Claws > Spring ring 70, bias 25, release 120
random 1: rate 13
lfo 1: Drawn, rate 0.9, draw 0:0.4 0.1:0.9 0.22:0.15 0.35:0.7 0.47:0.3 0.6:1 0.73:0 0.88:0.75 1:0.4
route lfo 1 > Squeak.fine 90, both
route lfo 1 > Snout.Vowel 70, both
route random 1 > Claws.pan 80, both
route random 1 > Claws.Size 30, both
route random 1 > Clock.decay 30, both
route lane 2 > Squeak.level -80
route lane 2 > Snout.level -80
filter 1: Frequency shifter, cutoff 20, mix 45
route lane 1 > f1.cutoff to 480
fx Delay: Tape, ms, 1 time 0.07, 1 level 60, feedback 25, mix 10
fx Reverb: Spring, size 8, decay 0.7, mix 12
gesture 1.2: once, key C3, pitch 0:0 0.08:9 0.2:3 0.35:0 0.45:12 0.55:5 0.7:0 1:0, level 0:0 0.03:1 0.95:0.8 1:0, lane 1 0:0 0.2:1 0.5:0.3 1:0.8, lane 2 0:0 0.2:0 0.24:1 0.4:1 0.43:0 0.58:0 0.62:1 1:1
macro Claws: Claws.level by 12, Claws.Decay to 0.2
macro Spring: Spring.level by 15
macro Metal: f1.mix to 100, f1.cutoff to 5000
macro Big rat: Squeak.octave to 0, Snout.octave to 0, Claws.octave to -1
macro Panic: Clock.decay to 0.02, lfo 1.rate to 3.5
macro Bath: Reverb.mix to 60, Reverb.decay to 4
macro Flesh: Squeak>Snout.amount to 0, f1.mix to 0
macro Chatter: Delay.mix to 60, Delay.feedback to 75
random 2: rate 3.00, smooth 69, seed 910
route random 2 > f1.cutoff 4, both
route random 2 > Snout.fine -8, both
route random 2 > Spring.level 3, both
set Epic 38, Scale 1, Clip 35
set Drift 17, Analog 25, Voice spread 9
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Drive: Tape, amount 4
set Bass 30, OTT 45
)",
R"(Pit Mother
Something enormous and wet calls from the bottom of a hole.
creature, huge, growl, horror
main -0.9
layer Voice: Breath / Lips, Pressure 4.5, Growl 85, Bell 280, Hiss 30, octave -2, mix 0, level 2.0, amp 0.25 1 80 0.6, to f1
layer Chest: Choir / Bass / Hard / from O / to A, Count 2, Throat -10, Air 30, Scatter 20, octave -1, mix -4, level -0.9, amp 0.3 1 80 0.6, to f1
layer Wet: Legion / Droplets, Scatter 70, Density 45, Chord 20, octave -2, mix -12, level -4.2, amp 0.2 1 80 0.5, to effects
layer Underweight: Idol, Shape 1 0, Level 1 100, octave -2, level -13, amp 0.03 1 80 0.4, to direct
filter 1: Vowel Ah to Oh, cutoff 420, reso 45, drive 8
lfo 1: Sine, rate 9
route lfo 1 > Voice.level 30, both
route lfo 1 > f1.cutoff 4, both
route lane 1 > f1.cutoff 35
route lane 1 > Chest.Vowel 60
fx Drive: Tube, amount 8
fx Reverb: Cave, size 35, decay 2.2, mix 16
gesture 2.4: once, key C3, pitch 0:-5 0.25:1 0.6:-1 1:-9, level 0:0.1 0.15:1 0.75:0.8 1:0, lane 1 0:0 0.3:1 0.55:0.4 1:0
random 1: rate 3.3, smooth 38, seed 419
route random 1 > Voice.fine 8, both
route random 1 > Chest.level 6, both
route velocity > f1.cutoff 12
macro Bigger: Voice.octave to -3, Chest.Throat to -12
macro Drool: Wet.level by 11, Wet.Density to 80
macro Rage: Voice.drive to 16, lfo 1.rate to 24
macro Howl: Chest.level by 8, Chest.octave to 0
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Muffle: f1.cutoff to 364
macro Heat: Drive.amount to 23, Drive.output to -6
macro Stretch: Voice.decay to 3.0, Chest.decay to 3.0
set Drift 6, Voice spread 16
set Voices 7
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Epic 38, Bass 30, OTT 45, Clip 45
)",
R"(Gallows Crow
A rough black bird with something to say, three short calls.
bird, crow, caw, dark
main -1.7
layer Caw: Breath / Reed, Pressure 6, Growl 70, Stiffness 80, Opening 1.6, octave 1, mix 0, level 2.0, amp 0.02 1 100 0.08, to f1
layer Rasp: Idol, Shape 1 2, Level 1 80, Noise 45, Colour 1.3, octave 1, mix -8, level -5.8, amp 0.02 1 100 0.08, to f1
layer Underweight: Idol, Shape 1 0, Level 1 100, octave -2, level -13, amp 0.03 1 80 0.4, to direct
filter 1: OTA band-pass, cutoff 1500, reso 45, drive 10
lfo 1: Sine, rate 38
route lfo 1 > Caw.fine 40, both
route lfo 1 > Rasp.level 35, both
fx Drive: Diode, amount 6, mix 60
fx Reverb: Room, size 36, decay 1.4, mix 16
gesture 1.6: once, key C3, pitch 0:2 0.08:5 0.18:0 0.36:2 0.44:5 0.56:-1 0.72:1 0.8:3 1:-4, level 0:0 0.04:1 0.18:0 0.34:0 0.4:1 0.56:0 0.7:0 0.76:0.9 0.96:0
random 1: rate 0.5, smooth 53, seed 420
route random 1 > Caw.fine 8, both
route random 1 > Rasp.level 6, both
route velocity > f1.cutoff 14
macro Young: Caw.octave to 2, Rasp.octave to 2
macro Hoarse: Rasp.level by 10
macro Ragged: lfo 1.rate to 50, Caw.Growl to 100
macro Far: f1.cutoff to 800, Reverb.mix to 50
macro Heat: Drive.amount to 24, Drive.output to -6
macro Stretch: Caw.decay to 3.0, Rasp.decay to 3.0
macro Detune: Caw.fine to 30, Rasp.fine to -30
macro Spread: Caw.pan to -55, Rasp.pan to 55
set Drift 6, Voice spread 16
set Voices 10
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Epic 38, Bass 30, OTT 45, Clip 45
)",
R"(Bog Toad
A fat toad under the boards. Play low and in pairs.
frog, toad, croak, swamp
main -1.6
layer Croak: Idol, Shape 1 3, Level 1 80, Width 1 20, octave -1, mix 0, level 1.0, amp 0.02 1 100 0.08, to f1
layer Sac: Legion / Talker, Model 30, Size 80, Sound 40, octave -1, mix -5, level 2.0, amp 0.02 1 100 0.08, to f1
layer Bubble: Legion / Droplets, Scatter 60, Density 30, Chord 0, octave -1, mix -13, level 6.0, amp 0.01 1 100 0.15
layer Underweight: Idol, Shape 1 0, Level 1 100, octave -2, level -13, amp 0.03 1 80 0.4, to direct
filter 1: Vowel Ah to Oh, cutoff 500, reso 55
steps 1: rate 1/32, count 3, values 1 0.1 0.7
route steps 1 > Croak.level 45
route steps 1 > Sac.level 45
route lane 1 > f1.cutoff 30
fx Reverb: Room, size 20, decay 1, mix 14
gesture 1.3: once, key C2, pitch 0:-2 0.3:2 0.45:-1 0.6:-2 0.85:4 1:-3, level 0:0 0.06:1 0.38:0.8 0.45:0 0.58:0 0.64:1 0.92:0.7 1:0, lane 1 0:0 0.2:1 0.4:0 0.7:0.8 1:0.1
fx Drive: Tape, amount 2
random 1: rate 3.4, smooth 69, seed 421
route random 1 > Croak.fine 8, both
route random 1 > Sac.level 6, both
route velocity > f1.cutoff 14
macro Bullfrog: Croak.octave to -2, Sac.Size to 100
macro Swamp: Bubble.level by 12
macro Throaty: f1.reso to 75
macro Chirpy: Croak.octave to 1, Sac.octave to 1
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Muffle: f1.cutoff to 472
macro Heat: Drive.amount to 25, Drive.output to -6
macro Stretch: Croak.decay to 3.0, Sac.decay to 3.0
set Drift 14, Voice spread 15
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Delay: Stones: Cavern Collapse, mix 10
set Epic 38, Bass 30, OTT 45, Clip 45
)",
R"(Wyrm Hiss
A long warning hiss with a rattle behind it.
snake, hiss, serpent, warning
main -3.1
layer Hiss: Noise / Colours, Colour 85, Grain 8, Low cut 1800, mix 0, level 2.0, amp 0.25 1 80 0.5, to f1
layer Throat: Choir / Bass / Breath / from E / to I, Count 1, Air 100, Throat -8, mix -8, level 4.9, amp 0.3 1 80 0.4, to f1
layer Rattle: Legion / Shakers, Object 25, Shake 90, Decay 40, mix -9, level 3.6, amp 0.05 1 100 0.3, to effects
layer Underweight: Idol, Shape 1 0, Level 1 100, octave -2, level -13, amp 0.03 1 80 0.4, to direct
filter 1: State low to high, cutoff 2600, reso 20
lfo 1: Sine, rate 17
route lfo 1 > Rattle.level 30, both
route lane 1 > f1.cutoff 20
route lane 2 > Rattle.level 30
fx Reverb: Room, size 18, decay 0.9, mix 12
gesture 2.4: once, key C3, level 0:0 0.2:0.8 0.55:1 0.7:0.5 0.8:0.9 1:0, lane 1 0:0.2 0.5:1 1:0, lane 2 0:0 0.45:0.2 0.7:1 1:0.3
fx Drive: Tape, amount 2
random 1: rate 2.2, smooth 30, seed 422
route random 1 > Hiss.fine 8, both
route random 1 > Throat.level 6, both
route velocity > f1.cutoff 15
macro Rattler: Rattle.level by 10, lfo 1.rate to 30
macro Large: Hiss.Low cut to 500, Throat.level by 6
macro Spit: Hiss.drive to 16
macro Purr: Throat.level by 10, Throat.octave to -1
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Muffle: f1.cutoff to 477
macro Heat: Drive.amount to 19, Drive.output to -6
macro Stretch: Hiss.decay to 3.0, Throat.decay to 3.0
set Drift 10, Voice spread 8
set Voices 11
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Epic 38, Bass 30, OTT 45, Clip 45
)",
R"(Barrow Wight
A dry voice that was once a man, asking for something.
undead, voice, whisper, horror
main -1.3
layer Gasp: Choir / Tenor / Breath / from A / to U, Count 2, Air 90, Scatter 30, mix 0, level 2.0, amp 0.2 1 80 0.5, to f1
layer Creak: Strings / Bowed / Gut, Speed 4, Force 90, Rosin 100, octave -1, mix -9, level -11.1, amp 0.2 1 80 0.3, to f1
layer Under: Breath / Lips, Pressure 2.5, Growl 60, Bell 200, octave -2, mix -10, level -10.4, amp 0.3 1 80 0.5, to effects
layer Underweight: Idol, Shape 1 0, Level 1 100, octave -2, level -13, amp 0.03 1 80 0.4, to direct
filter 1: Whisper, cutoff 900, reso 40
route lane 1 > Gasp.Vowel 100
route lane 1 > f1.cutoff 25
random 2: rate 13, smooth 20, seed 77
route random 2 > Creak.level 30, both
fx Reverb: Cave, size 30, decay 2.4, mix 24
gesture 2.6: once, key C3, pitch 0:0 0.3:2 0.5:-1 0.7:1 1:-6, level 0:0 0.12:1 0.3:0.4 0.45:0.9 0.62:0.2 0.75:0.8 1:0, lane 1 0:0 0.25:0.8 0.5:0.2 0.75:1 1:0
fx Drive: Tape, amount 2
random 1: rate 1.9, smooth 64, seed 423
route random 1 > Gasp.fine 8, both
route random 1 > Creak.level 6, both
route velocity > f1.cutoff 18
macro Voiced: Gasp.Air to 45, Under.level by 6
macro Bones: Creak.level by 11
macro Crowd: Gasp.Count to 6, Gasp.Scatter to 50
macro Grave: Under.octave to -3, Gasp.Throat to -8
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Muffle: f1.cutoff to 440
macro Heat: Drive.amount to 21, Drive.output to -6
macro Stretch: Gasp.decay to 3.0, Creak.decay to 3.0
set Drift 13, Voice spread 12
set Voices 7
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Epic 38, Bass 30, OTT 45, Clip 45
)",
R"(Cave Chitter
A nest of small hard things wakes up.
insects, chitter, swarm, creature
main -4.2
layer Click: Geiger / Classic, Rate 40, Bursts 70, Tube 3200, Ring 45, Hardness 80, Scatter 80, mix 0, level 2.0, amp 0.05 1 100 0.3, to f1
layer Legs: Legion / Falling grains, Scatter 85, Grains 30, Direction 20, octave 2, mix -6, level 1.9, amp 0.1 1 100 0.3, to f1
layer Squeal: Flame / Algorithm 5, Level 1 80, Level 2 70, Ratio 2 7, Depth 60, octave 2, mix -13, level -11.1, amp 0.02 1 100 0.2, to effects
layer Underweight: Idol, Shape 1 0, Level 1 100, octave -2, level -13, amp 0.03 1 80 0.4, to direct
filter 1: State high-pass, cutoff 600, reso 15
random 2: rate 9, smooth 0, seed 41
route random 2 > Squeal.level 40, both
route random 2 > Squeal.fine 90, both
route random 2 > Click.Rate 20, both
route lane 1 > Click.Rate 40
fx Reverb: Cave, size 24, decay 1.6, mix 20
gesture 2.2: once, key C3, level 0:0 0.2:0.6 0.6:1 1:0, lane 1 0:0 0.6:1 1:0.1
fx Drive: Tape, amount 2
random 1: rate 3.0, smooth 38, seed 424
route random 1 > Click.fine 8, both
route random 1 > Legs.level 6, both
route velocity > f1.cutoff 10
macro Swarm: Click.Rate to 300, Legs.Grains to 80
macro Queen: Squeal.level by 9, Squeal.octave to 0
macro Larger: Click.Tube to 900, Legs.octave to 0
macro Deep nest: Reverb.mix to 55, Reverb.decay to 5
macro Muffle: f1.cutoff to 431
macro Heat: Drive.amount to 19, Drive.output to -6
macro Stretch: Click.decay to 3.0, Legs.decay to 3.0
macro Detune: Click.fine to 30, Legs.fine to -30
set Drift 6, Voice spread 10
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Epic 38, Bass 30, OTT 45, Clip 45
)",
R"(Wolf of Ash
A long howl that rises, holds and breaks.
wolf, howl, night, animal
main -3.2
layer Howl: Choir / Tenor / Soft / from O / to U, Count 1, Air 20, Vibrato 25, mix 0, level 2.0, amp 0.1 1 100 0.5, to f1
layer Far: Choir / Alto / Soft / from U / to O, Count 2, Scatter 25, Air 30, mix -14, level -13.2, delay 0.35, amp 0.2 1 90 0.7, to effects
layer Rough: Breath / Lips, Pressure 2.5, Growl 45, Bell 140, mix -13, level -13.7, amp 0.1 1 100 0.3, to f1
layer Underweight: Idol, Shape 1 0, Level 1 100, octave -2, level -13, amp 0.03 1 80 0.4, to direct
filter 1: State low-pass, cutoff 2600, reso 12
route lane 1 > Howl.Vowel 80
lfo 1: Sine, rate 5.2, rise 1.2
route lfo 1 > Howl.fine 18, both
fx Delay: Dark, ms, 1 time 0.55, 1 level 45, feedback 30, mix 14
fx Reverb: Hall, size 55, decay 3.4, mix 24
gesture 3.6: once, key A3, pitch 0:-12 0.18:0 0.55:1 0.7:-1 1:-9, level 0:0.1 0.15:0.9 0.6:1 0.85:0.6 1:0, lane 1 0:0.2 0.3:1 0.8:0.6 1:0
fx Drive: Tape, amount 2
random 1: rate 2.3, smooth 40, seed 425
route random 1 > Howl.fine 8, both
route random 1 > Far.level 6, both
route velocity > f1.cutoff 15
macro Pack: Far.level by 11, Far.Count to 5
macro Snarl: Rough.level by 9, Rough.Growl to 90
macro Great wolf: Howl.octave to -1, Howl.Throat to -5
macro Moor: Delay.mix to 40, Reverb.mix to 50
macro Muffle: f1.cutoff to 249
macro Heat: Drive.amount to 26, Drive.output to -6
macro Stretch: Howl.decay to 3.0, Far.decay to 3.0
macro Detune: Howl.fine to 45, Far.fine to -30
set Drift 9, Voice spread 13
set Voices 9
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Epic 38, Bass 30, OTT 45, Clip 45
)",
R"(Imp Giggle
A quick, spiteful little laugh.
imp, laugh, small, fantasy
main -2.3
layer Titter: Choir / High / Hard / from E / to I, Count 1, Air 30, Throat 7, mix 0, level 2.0, amp 0.01 1 100 0.05, to f1
layer Squeak: Legion / Grain vowel, Ratio 70, Formant 80, Width 30, octave 1, mix -10, level -14.4, amp 0.01 1 100 0.05, to f1
layer Underweight: Idol, Shape 1 0, Level 1 100, octave -2, level -13, amp 0.03 1 80 0.4, to direct
filter 1: State high-pass, cutoff 350, reso 10
fx Reverb: Room, size 14, decay 0.9, mix 16
gesture 1.4: once, key C5, pitch 0:4 0.1:2 0.16:5 0.26:3 0.32:4 0.42:1 0.48:2 0.58:-1 0.66:6 1:-5, level 0:0 0.02:1 0.09:0 0.16:0 0.18:1 0.25:0 0.32:0 0.34:0.9 0.41:0 0.48:0 0.5:0.9 0.57:0 0.66:0 0.68:1 1:0
fx Drive: Tape, amount 2
random 1: rate 1.2, smooth 52, seed 426
route random 1 > Titter.fine 8, both
route random 1 > Squeak.level 6, both
route velocity > f1.cutoff 11
macro Bigger: Titter.octave to -1, Titter.Throat to -2
macro Shrill: Squeak.level by 10
macro Coven: Titter.Count to 5, Titter.Scatter to 45
macro Hollow: Reverb.mix to 55, Reverb.decay to 3
macro Muffle: f1.cutoff to 323
macro Heat: Drive.amount to 19, Drive.output to -6
macro Stretch: Titter.decay to 3.0, Squeak.decay to 3.0
macro Detune: Titter.fine to 35, Squeak.fine to -40
set Drift 14, Voice spread 16
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Delay: Stones: Into The Pit, mix 10
set Epic 38, Bass 30, OTT 45, Clip 45
)",
R"(Abyss Tyrant
The king under the sea clears three throats at once.
boss, roar, deep, demon
main -2.1
layer Throat: Breath / Lips / Breath, Pressure 4.5, Growl 85, Hiss 35, Bell 180, octave -2, level -3, amp 0.04 1 100 0.5, to f1
layer Chest: Choir / Bass / Hard / from O / to A, Count 3, Throat -12, Air 30, Tension 70, Vibrato 15, Glide 300, octave -2, level -6, amp 0.06 1 100 0.5, to f1
layer Rasp: Strings / Bowed / Gut, Force 100, Speed 14, Rosin 90, octave -2, level -11, amp 0.03 1 100 0.4, to f1
layer Spit: Noise / Colours, Colour 40, Grain 45, Movement 60, Resonance 25, level -14, amp 0.02 1 60 0.3, to effects
layer Deep: Idol, Shape 1 0, Level 1 100, Level 2 0, octave -3, level -7, amp 0.006 2.5 0 0.4, to direct
route lane 1 > f1.cutoff 30
random 1: rate 17, smooth 30
route random 1 > Throat.fine 45, both
filter 1: State low-pass, cutoff 7000, reso 8, drive 5
fx Drive: Tape, amount 12
fx Compressor: threshold -24, ratio 4, attack 14, release 160, makeup 5
fx Reverb: Cave, size 60, decay 3.5, mix 18
gesture 3: once, key C3, pitch 0:-4 0.15:2 0.55:0 1:-9, level 0:0 0.08:1 0.4:0.75 0.6:0.95 1:0, lane 1 0:0 0.15:1 0.6:0.6 1:0
macro Weight: Deep.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 78
macro Throat: Throat.level by +8
macro Chest: Chest.level by +8
set Epic 40, Bass 32, OTT 50, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Tail 50, Scale 4
)",
R"(War Beast
A siege animal bellows into its own armour.
beast, roar, armour, war
main -1.0
layer Horns: Legion / War horns, Section 15, Blow 80, Growl 65, octave -2, level -4, amp 0.03 1 100 0.5, to effects
layer Gullet: Breath / Lips / Breath, Pressure 6, Growl 85, Hiss 35, Bell 180, octave -2, level -7, amp 0.04 1 100 0.4, to f1
layer Harness: Legion / Forged iron, Kind 20, Tone 55, Tension 70, octave -1, level -13, amp 0.05 1 100 0.4, to effects
layer Lungs: Choir / Bass / Hard / from A / to U, Count 2, Throat -10, Air 30, Tension 70, Vibrato 15, Glide 300, octave -2, level -9, amp 0.05 1 100 0.4, to f1
layer Boom: Legion / Bass drum, Attack 55, Brightness 30, Decay 65, Strike 95, octave -2, level -6, amp 0.001 0.6 0 0.2, to direct
route lane 1 > f1.cutoff 25
random 1: rate 23, smooth 20
route random 1 > Gullet.fine 50, both
filter 1: State low-pass, cutoff 8000, reso 8, drive 5
fx Drive: Tape, amount 10
fx Compressor: threshold -24, ratio 4, attack 14, release 160, makeup 5
fx Reverb: Hall, size 50, decay 2.8, mix 16
gesture 3: once, key C3, pitch 0:-4 0.15:2 0.55:0 1:-9, level 0:0 0.08:1 0.4:0.75 0.6:0.95 1:0, lane 1 0:0 0.15:1 0.6:0.6 1:0
macro Weight: Boom.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 78
macro Horns: Horns.level by +8
macro Gullet: Gullet.level by +8
set Epic 40, Bass 32, OTT 50, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Tail 50, Scale 4
)",
R"(Gravel Ogre
Big, stupid and chewing stones while he shouts.
ogre, gravel, grunt, voice
main -1.5
layer Voice: Choir / Bass / Hard / from A / to O, Count 1, Throat -12, Air 30, Tension 70, Vibrato 15, Glide 300, octave -1, level -4, amp 0.02 0.8 80 0.3, to f1
layer Phlegm: Breath / Lips / Breath, Pressure 3.5, Growl 85, Hiss 35, Bell 180, octave -2, level -8, amp 0.02 0.8 80 0.3, to f1
layer Teeth: Legion / Shakers, Object 55, Shake 75, Decay 75, Spread 80, level -12, amp 0.05 1 50 0.3, to effects
layer Gargle: Legion / Falling grains, Scatter 60, Grains 65, Direction 15, Spread 90, octave -1, level -11, amp 0.05 1 70 0.3, to effects
layer Deep: Idol, Shape 1 0, Level 1 100, Level 2 0, octave -3, level -10, amp 0.006 1.5 0 0.4, to direct
route lane 1 > f1.cutoff 25
lfo 1: Sine, rate 14
route lfo 1 > Voice.Vowel 25, both
filter 1: State low-pass, cutoff 6000, reso 8, drive 5
fx Drive: Tape, amount 14
fx Compressor: threshold -24, ratio 4, attack 14, release 160, makeup 5
fx Reverb: Cave, size 35, decay 2, mix 15
gesture 3: once, key C3, pitch 0:-4 0.15:2 0.55:0 1:-9, level 0:0 0.08:1 0.4:0.75 0.6:0.95 1:0, lane 1 0:0 0.15:1 0.6:0.6 1:0
macro Weight: Deep.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 78
macro Voice: Voice.level by +8
macro Phlegm: Phlegm.level by +8
set Epic 40, Bass 32, OTT 50, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Tail 50, Scale 4
)",
R"(Matriarch Cry
A long, high-and-low wail from the biggest thing in the nest.
cry, long, mother, eerie
main -0.7
layer Wail: Choir / Bass / Hard / from I / to A, Count 2, Throat -3, Air 30, Tension 70, Vibrato 15, Glide 300, octave 0, level -5, amp 0.2 1 100 1, to f1
layer Womb: Choir / Bass / Hard / from U / to O, Count 3, Throat -12, Air 30, Tension 70, Vibrato 15, Glide 300, octave -2, level -6, amp 0.3 1 100 1, to f1
layer Reed: Idol / Springald FM, Shape 1 2.2, Width 1 20, Sub 30, octave -1, level -12, amp 0.2 1 100 0.8, to f1
layer Breath: Breath / Flute / Breath, Pressure 0.7, Hiss 100, Bell 60, octave 0, level -13, amp 0.3 1 80 0.8, to effects
layer Deep: Idol, Shape 1 0, Level 1 100, Level 2 0, octave -3, level -10, amp 0.006 3 0 0.4, to direct
lfo 1: Sine, rate 5.5, rise 0.4
route lfo 1 > Wail.fine 40, both
filter 1: State low-pass, cutoff 9000, reso 8, drive 5
fx Drive: Tape, amount 6
fx Compressor: threshold -24, ratio 4, attack 14, release 160, makeup 5
fx Delay: Stones: Into The Pit, mix 11
fx Reverb: Cave, size 75, decay 6, mix 28
gesture 4: once, key C3, pitch 0:-7 0.3:0 0.65:1 1:-12, level 0:0 0.15:1 0.7:0.85 1:0, lane 1 0:0 0.3:1 1:0.2
macro Weight: Deep.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 30
macro Wail: Wail.level by +8
macro Womb: Womb.level by +8
set Epic 40, Bass 32, OTT 50, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Tail 50, Scale 4
)",
R"(Iron Hound
A dog made of furnace parts, and it has seen you.
mechanical, hound, snarl, metal
main -1.8
layer Snarl: Breath / Lips / Breath, Pressure 7, Growl 85, Hiss 35, Bell 180, octave -1, level -4, amp 0.01 0.8 80 0.3, to f1
layer Jaw: Legion / Forged iron, Kind 65, Tone 55, Tension 70, octave -1, level -9, amp 0.01 1 80 0.3, to effects
layer Plates: Legion / Scrap metal, Object 40, Hardness 75, Damping 55, level -13, amp 0.01 1 40 0.3, to effects
layer Steam: Noise / Colours, Colour 70, Grain 45, Movement 60, Resonance 25, level -12, amp 0.01 0.7 40 0.3, to effects
layer Boom: Legion / Bass drum, Attack 55, Brightness 30, Decay 65, Strike 95, octave -2, level -7, amp 0.001 0.5 0 0.2, to direct
lfo 1: Sine, rate 29
route lfo 1 > Snarl.level -10, both
filter 1: State low-pass, cutoff 9000, reso 8, drive 5
fx Drive: Tape, amount 16
fx Compressor: threshold -24, ratio 4, attack 14, release 160, makeup 5
fx Reverb: Room, size 25, decay 1.2, mix 13
gesture 3: once, key C3, pitch 0:-4 0.15:2 0.55:0 1:-9, level 0:0 0.08:1 0.4:0.75 0.6:0.95 1:0, lane 1 0:0 0.15:1 0.6:0.6 1:0
macro Weight: Boom.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 78
macro Snarl: Snarl.level by +8
macro Jaw: Jaw.level by +8
set Epic 40, Bass 32, OTT 50, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Tail 50, Scale 4
)",
R"(Swarm Mother
A hundred small voices riding on one enormous one.
swarm, hive, horde, demon
main -0.8
layer Brood: Dust / Panic, Density 40, Size 180, Stereo 80, Position 30, level -6, amp 0.1 1 100 0.8, to effects
layer Queen: Breath / Lips / Breath, Pressure 4.5, Growl 85, Hiss 35, Bell 180, octave -2, level -6, amp 0.1 1 100 0.6, to f1
layer Hum: Choir / Bass / Hard / from U / to I, Count 6, Throat 6, Air 30, Tension 70, Vibrato 15, Glide 300, octave -1, level -10, amp 0.3 1 100 0.8, to f1
layer Wings: Noise / Colours, Colour 65, Grain 45, Movement 60, Resonance 25, level -12, amp 0.2 1 100 0.5, to effects
layer Deep: Idol, Shape 1 0, Level 1 100, Level 2 0, octave -3, level -10, amp 0.006 3 0 0.4, to direct
filter 1: State low-pass, cutoff 11000, reso 8, drive 5
fx Drive: Tape, amount 6
fx Compressor: threshold -24, ratio 4, attack 14, release 160, makeup 5
fx Reverb: Cave, size 45, decay 2.8, mix 18
gesture 4: once, key C3, pitch 0:-7 0.3:0 0.65:1 1:-12, level 0:0 0.15:1 0.7:0.85 1:0, lane 1 0:0 0.3:1 1:0.2
macro Weight: Deep.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 78
macro Brood: Brood.level by +8
macro Queen: Queen.level by +8
set Epic 40, Bass 32, OTT 50, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Tail 50, Scale 4
)",
R"(Goblin Rabble
A whole camp of small angry people finding your boot.
goblin, crowd, chatter, horde
main -1.7
layer Rabble: Dust / Fury, Density 40, Size 180, Stereo 80, Position 30, level -3, amp 0.01 1 100 0.4, to effects
layer Sneaks: Dust / Mischief, Density 40, Size 180, Stereo 80, Position 30, level -7, amp 0.01 1 100 0.4, delay 0.3, starts at delay, to effects
layer Stamps: Legion / Hand drum, Skin 35, Hit 70, Damping 45, octave -1, level -9, amp 0.001 0.4 0 0.2, delay 0.1, starts at delay, to effects
layer Trinkets: Legion / Shakers, Object 55, Shake 75, Decay 75, Spread 80, level -13, amp 0.1 1.5 40 0.4, to effects
layer Deep: Idol, Shape 1 0, Level 1 100, Level 2 0, octave -3, level -14, amp 0.006 1 0 0.4, to direct
filter 1: State low-pass, cutoff 14000, reso 8, drive 5
fx Drive: Tape, amount 4
fx Compressor: threshold -24, ratio 4, attack 14, release 160, makeup 5
fx Reverb: Cave, size 30, decay 1.8, mix 16
gesture 3: once, key C3
macro Weight: Deep.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 78
macro Rabble: Rabble.level by +8
macro Sneaks: Sneaks.level by +8
set Epic 40, Bass 32, OTT 50, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Tail 50, Scale 4
)",
R"(Frost Wyrm
A cold reptile draws breath through a throat full of ice.
dragon, ice, breath, hiss
main -2.0
layer Frost: Breath / Flute / Breath, Pressure 0.7, Hiss 100, Bell 60, octave -1, level -3, amp 0.5 1 100 0.6, to effects
layer Gorge: Breath / Lips / Breath, Pressure 4.5, Growl 85, Hiss 35, Bell 180, octave -3, level -6, amp 0.2 1 100 0.6, to f1
layer Ice: Legion / Droplets, Scatter 80, Density 80, Chord 60, octave 2, level -11, amp 0.3 1 80 0.6, delay 0.3, starts at delay, to effects
layer Skull: Choir / Bass / Hard / from I / to O, Count 2, Throat -12, Air 30, Tension 70, Vibrato 15, Glide 300, octave -2, level -10, amp 0.3 1 100 0.6, to f1
layer Hiss: Noise / Colours, Colour 85, Grain 45, Movement 60, Resonance 25, level -10, amp 0.4 1 100 0.5, to effects
layer Deep: Idol, Shape 1 0, Level 1 100, Level 2 0, octave -3, level -9, amp 0.006 2.5 0 0.4, to direct
filter 1: State low-pass, cutoff 12000, reso 8, drive 5
fx Drive: Tape, amount 8
fx Compressor: threshold -24, ratio 4, attack 14, release 160, makeup 5
fx Delay: Stones: Glass Rain, mix 11
fx Reverb: Cave, size 65, decay 4, mix 22
gesture 4: once, key C3, pitch 0:-7 0.3:0 0.65:1 1:-12, level 0:0 0.15:1 0.7:0.85 1:0, lane 1 0:0 0.3:1 1:0.2
macro Weight: Deep.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 78
macro Frost: Frost.level by +8
macro Gorge: Gorge.level by +8
set Epic 40, Bass 32, OTT 50, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Tail 50, Scale 4
)",
    };
}
