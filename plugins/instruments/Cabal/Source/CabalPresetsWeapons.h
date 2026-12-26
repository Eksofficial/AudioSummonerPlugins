#pragma once
// Cabal: factory presets, weapons. How they are written: CabalPresets.h. Each has the thing that fires and the thing that is fired.
// Each is a timeline: the mechanism, the shot, the weight under it, what flies and where it lands. The line with Epic and Bass is the big stage.
namespace cnc::factory
{
    inline const char* const kWeapons[] = {
R"(Hand Cannon
The hammer falls, the powder cracks, a deep boom, then the breech and the far wall. Try Calibre.
gun, pistol, shot, heavy
main -3.5
layer Hammer: Iron / Bar / Steel / Stick, Hardness 95, Contact 0.2, Decay 0.08, Damping 40, octave 2, mix -9, level 6.0, amp 0.001 0.04 0 0.02
layer Crack: Legion / Snare drum, Noise 100, Shell 10, Decay 8, Strike 100, octave 1, Spread 65, velocity 90, mix -1, level 6.0, delay 0.022, starts at delay, amp 0.001 0.05 0 0.02
layer Powder: Idol, Level 1 0, Noise 100, Colour 0.9, velocity 90, mix -2, level -1.6, delay 0.024, starts at delay, amp 0.002 0.18 0 0.1, to f1
layer Barrel: Legion / Hand drum, Skin 25, Hit 45, Damping 45, Strike 95, octave -1, Spread 65, velocity 80, mix -2, level 2.6, delay 0.024, starts at delay, amp 0.001 0.3 0 0.1
layer Boom: Legion / Bass drum, Attack 80, Brightness 55, Decay 55, Strike 100, octave -2, velocity 85, mix 0, level -8.1, delay 0.022, starts at delay, amp 0.001 0.5 0 0.1, to direct
layer Breech: Iron / Plate / Steel / Stick, Hardness 80, Contact 0.5, Decay 0.15, Damping 40, octave 1, pan 30, mix -10, level -0.5, delay 0.23, starts at delay, amp 0.001 0.14 0 0.05
layer Roll: Legion / Falling grains, Scatter 70, Grains 60, Direction 5, octave -1, Spread 100, mix -11, level -13.7, delay 0.1, starts at delay, amp 0.05 1.3 0 0.4, to effects
env 3: attack 0.001, decay 0.14, sustain 0, delay 0.024
route env 3 > f1.cutoff to 9000
filter 1: Ladder low-pass 12, cutoff 900, reso 5, drive 6
fx Drive: Soft clip, amount 4
fx Delay: Dark, ms, 1 time 0.36, 1 level 70, 2 time 0.58, 2 level 40, 1 pan 50, 2 pan -60, feedback 14, high cut 2500, mix 11
fx Reverb: Cave, size 60, decay 1.6, high decay 0.35, mix 14
gesture 1.8: once, key C3
macro Wall: Delay.mix to 50, Delay.feedback to 45
macro Calibre: Boom.octave to -3, Bass to 55, Sub tune to 33, Length to 1.8, Powder.Colour to 0.1, Barrel.octave to -2
macro Slide: Breech.drive to 20, Breech.level by +6, Breech.Decay to 2, Breech.decay to 0.8, Breech.Damping to 10
macro Crack: Crack.drive to 18, Hammer.drive to 16, Crack.decay to 0.12, Powder.Colour to 2.4
macro Smoke: Powder.decay to 0.7, Powder.level by +5
macro Silencer: Crack.level by -24, f1.cutoff to 700, Boom.level by -10, Delay.mix to 0, Bass to 6, Clip to 0
macro Valley: Reverb.mix to 55, Reverb.decay to 6
macro Blown: Drive.amount to 32, Drive.output to -8
random 2: rate 4.00, smooth 59, seed 605
route random 2 > Hammer.fine 9, both
route random 2 > Powder.fine -9, both
route random 2 > Boom.fine 6, both
set Bass 40, Sub tune 44, Drop 24, Length 0.8, Punch 85, Epic 51, Scale 3.5, Clip 50
set Drift 12, Voice spread 14
set Voices 5
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Transient: Full range, attack 3, sustain 2
set OTT 46
)",
R"(Quarrel
A crossbow: the trigger, the string and stock, the bolt in the air, then it lands with a thud.
crossbow, bow, arrow, wood
main 0.8
layer Catch: Iron / Bar / Bronze / Stick, Hardness 85, Contact 0.3, Decay 0.08, Damping 45, octave 1, mix -9, level -9.0, amp 0 0.05 0 0.04
layer String: Strings / Plucked / Gut / Down, Force 95, Decay 0.5, Buzz 60, Size -6, octave -1, velocity 80, mix -1, level -1.5, delay 0.025, starts at delay, amp 0 0.5 0 0.2
layer Stock: Iron / Plate / Wood / Mallet, Hardness 45, Decay 0.2, Damping 45, Size -8, velocity 80, mix -4, level -1.3, delay 0.025, starts at delay, amp 0 0.3 0 0.1
layer Bolt: Breath / Flute, Pressure 0.9, Hiss 100, Bell 18, octave 1, mix -9, level -14.4, delay 0.05, starts at delay, amp 0.01 0.3 0 0.05
layer Feather: Legion / Tuned noise, Filter 65, Clock 70, Resonance 40, octave 1, mix -12, level -16.2, delay 0.05, starts at delay, amp 0.02 0.3 0 0.04
layer Target: Iron / Drum / Wood / Hammer / Rings on, Hardness 65, Decay 0.35, Size -8, Noise 30, velocity 80, mix 0, level 6.0, delay 0.36, starts at delay, amp 0.001 0.7 0 0.2, to effects
layer Thud: Legion / Bass drum, Attack 60, Brightness 40, Decay 42, octave -2, velocity 80, mix -1, level -4.7, delay 0.36, starts at delay, amp 0.001 0.4 0 0.1, to direct
tie String > Stock excite 90, own 15
tie Feather > Bolt excite 60, own 60
tie Catch > String ring 20, bias 85
filter 1: State low-pass, cutoff 5200, reso 15, character 30, drive 4
route lane 1 > Bolt.pan to 70
route lane 1 > Feather.pan to 70
route lane 1 > Target.pan to 60
route lane 1 > Thud.pan to 30
fx Compressor: threshold -24, ratio 3, attack 6, release 90, makeup 4
fx Reverb: Hall, size 40, decay 1.3, mix 13
gesture 0.9: once, key C3, pitch 0:0 0.07:3 0.4:-3 1:-3, lane 1 0:0 0.35:1 1:1
macro String: String.level by +8, String.drive to 8, String.Buzz to 100, String.Decay to 1.5, String.decay to 1.2, Bolt.level by -6
macro Bolt: Bolt.level by +10, Feather.level by +10
macro Target: Target.drive to 12, Target.Decay to 2, Target.decay to 1.4, Thud.level by +4, Target.Damping to 5
macro Iron plate: Target.Damping to 0, Target.Stretch to 40, Target.Size to 12, Target.Decay to 3
macro Ballista: String.octave to -2, Stock.Size to -18, Target.Size to -16, Bass to 45
macro Toy bow: String.octave to 1, Stock.Size to 8, Target.Size to 9, Thud.level by -30
macro Great hall: Reverb.mix to 60, Reverb.decay to 6
macro Miss: Target.level by -40, Thud.level by -30, Reverb.size to 80, Reverb.mix to 40
random 2: rate 4.75, smooth 45, seed 128
route random 2 > Catch.fine 8, both
route random 2 > String.fine -6, both
route random 2 > Target.level 4, both
fx Drive: Tape, amount 3, bias 25
set Bass 40, Sub tune 44, Drop 18, Length 0.4, Punch 85, Epic 45, Scale 1.5, Clip 45
set Drift 9, Voice spread 14
set Voices 9
fx Transient: Full range, attack 3, sustain 2
fx Delay: Stones: Ricochet, mix 15
set OTT 46
)",
R"(Greatsword Bite
Steel meets steel with a body blow under it, the blades slide and the edges keep ringing.
sword, steel, clash, ring
main -1.1
layer Edge: Iron / Bar / Steel / Hammer, Hardness 95, Contact 0.2, Decay 1.6, Damping 15, Stretch 12, octave 1, velocity 80, mix -1, level -2.0, amp 0 2.2 0 0.8
layer Other: Iron / Bar / Steel / Stick, Hardness 85, Contact 0.3, Decay 1.1, Damping 20, Stretch -14, octave 1, semitone 6, velocity 80, mix -4, level -5.4, delay 0.012, starts at delay, amp 0 1.6 0 0.8
layer Guard: Legion / Hand drum, Skin 20, Hit 60, Damping 60, octave -1, velocity 80, mix -1, level 6.0, amp 0 0.2 0 0.1
layer Body: Legion / Bass drum, Attack 60, Brightness 40, Decay 35, octave -2, semitone 5, velocity 80, mix -1, level -0.3, amp 0.001 0.22 0 0.08, to direct
layer Scrape: Strings / Bowed / Steel, Speed 60, Force 85, Rosin 80, octave 2, mix -9, level -8.4, delay 0.05, starts at delay, amp 0.04 0.45 0 0.2
layer Spark: Legion / Sparks, Scatter 95, Density 85, Filter 95, drive 14, octave 3, mix -9, level 1.1, delay 0.006, starts at delay, amp 0 0.35 0 0.2
tie Edge > Other ring 45, bias 45
tie Scrape > Edge excite 60, own 100
tie Edge > Scrape vocode 45, bands 28
tie Scrape > Spark ring 40, bias 30
filter 1: State high-pass, cutoff 120, reso 5
env 2: attack 0, decay 0.4, sustain 0
route env 2 > Edge.fine 30
route env 2 > Other.fine -40
fx Drive: Tape, amount 4
fx Compressor: threshold -20, ratio 2, attack 10, release 120, makeup 3
fx Reverb: Hall, size 45, decay 1.9, mix 14
gesture 1.2: once, key C3
macro Scrape: Scrape.level by +10, Scrape.drive to 10, Scrape.decay to 0.9
macro Parry: Edge.decay to 0.15, Other.decay to 0.15, Guard.level by +5
macro Ring: Edge.Decay to 8, Edge.Damping to 2, Other.Decay to 6, Edge.decay to 7, Other.decay to 6
macro Sparks: Spark.level by +14, Spark.drive to 22, Spark.decay to 1
macro Dagger: Edge.octave to 2, Other.octave to 2, Guard.octave to 1, Body.level by -20, Bass to 0
macro Maul: Edge.octave to -1, Other.octave to -1, Body.octave to -3, Guard.level by +6, Bass to 65, Sub tune to 38, Length to 1
macro Cursed: Edge>Other.bias to 0, Edge>Other.amount to 100, Other.level by +7, Other.Stretch to -45, Other.semitone to 1, Other.drive to 12
macro Cathedral: Reverb.mix to 60, Reverb.decay to 8
random 2: rate 4.75, smooth 60, seed 238
route random 2 > Edge.fine 14, both
route random 2 > Other.fine -18, both
route random 2 > Spark.level 3, both
set Bass 40, Sub tune 44, Drop 14, Length 0.35, Punch 85, Epic 45, Scale 3, Clip 35
set Drift 12, Voice spread 10
set Voices 7
fx Transient: Full range, attack 3, sustain 2
set OTT 46
)",
R"(Ion Lance
The charge climbs, then the beam discharges with a deep kick and remnants crackling. Try Charge.
laser, beam, sci-fi, energy
main -6.6
layer Beam: Flame / Algorithm 1 / Waves Saw Sine Square Sine, Level 1 100, Level 2 75, Ratio 2 1.5, Level 3 50, Ratio 3 7, Level 4 30, Ratio 4 0.5, Depth 60, voices 3, detune 25, mix -2, level 6.0, delay 0.32, starts at delay, amp 0.002 0.8 0 0.15
layer Charge: Legion / Comb saw, Resonance 75, Comb pitch 40, Source 40, octave -1, mix -5, level 5.1, amp 0.28 0.6 0 0.1
layer Fizz: Idol, Level 1 0, Noise 100, Colour 1.8, mix -9, level -3.1, delay 0.32, starts at delay, amp 0.005 0.6 0 0.2
layer Kick: Legion / Bass drum, Attack 75, Brightness 45, Decay 60, octave -2, velocity 80, mix 0, level -2.7, delay 0.32, starts at delay, amp 0.001 0.6 0 0.1, to direct
layer Zap: Legion / Zaps, Circuit 55, Dive 85, Tail 40, octave 1, mix -3, level -1.5, delay 0.32, starts at delay, amp 0.001 0.45 0 0.2
layer Sub: Idol, Shape 1 0, Level 1 100, Level 2 0, octave -3, semitone 4, mix -3, level -3.6, delay 0.325, starts at delay, amp 0.006 0.9 0 0.3, to direct
layer Residue: Legion / Sparks, Scatter 80, Density 60, Filter 80, octave 2, mix -15, level 6.0, delay 0.5, starts at delay, amp 0.05 0.8 0 0.3, to effects
env 2: attack 0.001, decay 0.14, sustain 0, delay 0.325
route env 2 > Sub.Tune 1 to 22
tie Charge > Beam fm 50, range 7
tie Beam > Fizz vocode 80, bands 28
tie Kick > Beam duck 40, threshold -20, slope 4, release 90
route lane 1 > Charge.Comb pitch to 100
route lane 1 > f1.cutoff to 7500
filter 1: OTA high-pass, cutoff 120, reso 20, character 20, mix 60
fx Chorus: Flanger, rate 0.8, depth 2, delay 1.5, feedback 60, mix 25
fx Delay: Clean, ms, Ping-pong, 1 time 0.17, 1 level 70, feedback 40, mix 10
fx Reverb: Cave, size 40, decay 2, mix 14
gesture 1.6: once, key C3, pitch 0:-12 0.18:0:0.5 0.2:12 0.32:7 0.6:4 1:-9, lane 1 0:0 0.18:0.9 0.2:0.2 1:0
macro Charge: Charge.level by +14, Charge.drive to 8, Beam.level by -8
macro Kick: Kick.level by +6, Sub.level by +5, Kick.octave to -3
macro Spray: Zap.level by +6, Zap.Tail to 100, Zap.decay to 1.2, Beam.level by -8, Residue.level by +10
macro Fizz: Fizz.level by +7, Fizz.drive to 12, Fizz.decay to 1.6
macro Hot: Charge>Beam.amount to 100, Charge>Beam.range to 16, Beam.Depth to 100, Beam.Feedback to 100, Beam.Level 4 to 100, Beam.Level 3 to 100
macro Ship: Beam.octave to -2, Charge.octave to -3, Sub.semitone to -3
macro Flange: Chorus.mix to 90, Chorus.feedback to 90
macro Orbit: Reverb.mix to 60, Reverb.decay to 8
random 2: rate 5.75, smooth 44, seed 670
route random 2 > Beam.fine 5, both
route random 2 > Charge.fine -7, both
route random 2 > Zap.level 5, both
set Epic 48, Scale 5, Clip 40
set Drift 12, Voice spread 12
set Bass 40, Sub tune 40, Drop 16, Length 0.6, Punch 85
set Voices 7
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Transient: Full range, attack 3, sustain 2
fx Drive: Tape, amount 4
set OTT 46
)",
R"(Siege Engine
Rope creaks, the latch lets go, the arm sweeps up and the beam slams into its stop. Try Beam.
catapult, trebuchet, wood, siege
main 1.3
layer Rope: Strings / Bowed / Gut, Speed 4, Force 95, Rosin 95, Size -10, Body mix 60, octave -1, mix -7, level -1.5, amp 0.03 0.45 0 0.05
layer Latch: Iron / Bar / Steel / Hammer / Rings on, Hardness 80, Contact 0.5, Decay 0.3, Damping 35, velocity 80, mix -6, level -3.7, delay 0.45, starts at delay, amp 0.001 0.3 0 0.1
layer Arm: Legion / Tuned noise, Filter 30, Clock 70, Resonance 35, octave -1, mix -9, level -7.7, delay 0.47, starts at delay, amp 0.2 0.07 0 0.03
layer Beam: Iron / Plate / Wood / Hammer, Hardness 45, Decay 0.9, Size -18, Noise 30, velocity 80, mix -1, level 6.0, delay 0.72, starts at delay, amp 0.001 1.2 0 0.6, to f1
layer Stop: Legion / Bass drum, Attack 60, Brightness 35, Decay 68, octave -2, velocity 80, mix 0, level -5.0, delay 0.72, starts at delay, amp 0.001 0.7 0 0.2, to direct
layer Sub: Idol, Shape 1 0, Level 1 100, Level 2 0, octave -3, semitone 2, mix -3, level -11.0, delay 0.725, starts at delay, amp 0.006 1.6 0 0.3, to direct
layer Frame: Legion / Scrap metal, Object 20, Hardness 30, Damping 55, octave -1, mix -9, level -10.3, delay 0.75, starts at delay, amp 0.001 0.7 0 0.3
layer Debris: Legion / Shakers, Object 55, Shake 60, Decay 70, Spread 80, mix -13, level -7.9, delay 0.86, starts at delay, amp 0.05 1.1 0 0.4, to effects
env 2: attack 0.001, decay 0.11, sustain 0, delay 0.725
route env 2 > Sub.Tune 1 to 16
tie Rope > Arm ring 30, bias 70
route lane 1 > Arm.pan to 60
route lane 1 > Arm.Filter to 55
filter 1: Struck body, cutoff 190, reso 30, character 30, mix 30
fx Compressor: threshold -24, ratio 3, attack 15, release 150, makeup 3
fx Reverb: Hall, size 60, decay 1.9, mix 15
gesture 2.4: once, key C3, pitch 0:-3 0.19:4 0.2:-5 0.28:5 0.33:0 1:-4, lane 1 0:0 0.19:0 0.3:1 1:1
macro Rope: Rope.level by +11, Rope.drive to 8
macro Swing: Arm.level by +11, Arm.drive to 12
macro Beam: Beam.level by +7, Beam.drive to 12, Beam.Decay to 6, Beam.Damping to 5, Beam.decay to 3, Beam.Noise to 80
macro Iron: Frame.level by +13, Latch.level by +9, Frame.drive to 8
macro Tower: Beam.octave to -1, Rope.octave to -2, Latch.octave to -1, Sub.semitone to -3, Stop.octave to -3
macro Model: Beam.Size to 2, Rope.octave to 0, Latch.octave to 1, Arm.octave to 0, Sub.level by -20
macro Body: f1.mix to 100, f1.reso to 75
macro Valley: Reverb.mix to 60, Reverb.size to 80, Reverb.decay to 7
random 2: rate 5.25, smooth 42, seed 313
route random 2 > Rope.fine 9, both
route random 2 > Latch.fine -7, both
route random 2 > Frame.level 4, both
fx Drive: Tape, amount 3, bias 22
set Epic 54, Scale 5, Clip 35
set Drift 8, Voice spread 12
set Bass 40, Sub tune 40, Drop 16, Length 0.6, Punch 85
set Voices 10
fx Transient: Full range, attack 3, sustain 2
fx Delay: Stones: Shrapnel, mix 15
set OTT 46
)",
R"(Repeater
Nine heavy shots a second for as long as you hold on, and brass on the floor. Try Rate and Brass.
gun, machine gun, automatic, loop
main -5.2
layer Shot: Legion / Snare drum, Noise 85, Shell 25, Decay 30, octave -1, drive 8, velocity 80, mix -1, level 6.0, amp 0.001 1 100 0.08
layer Body: Legion / Bass drum, Attack 85, Brightness 55, Decay 30, octave -2, velocity 80, mix 0, level 1.7, amp 0.001 1 100 0.15
layer Bolt: Iron / Plate / Steel / Stick / Rings on, Hardness 90, Contact 0.3, Decay 0.08, Damping 45, octave 1, mix -7, level 5.7, amp 0.001 1 100 0.06
layer Brass: Iron / Bar / Bronze / Stick / Rings on, Hardness 90, Contact 0.2, Decay 0.35, Damping 15, octave 2, pan 55, mix -11, level -3.4, amp 0.001 1 100 0.5, to effects
layer Clock: Idol, amp 0 0.108 0 0.01, loop, mute
layer Eject: Idol, delay 0.23, amp 0 0.151 0 0.01, loop, mute
layer Underweight: Legion / Bass drum, Attack 45, Brightness 25, Decay 60, octave -2, level -9, amp 0.001 0.8 0 0.3, to direct
tie Clock > Shot strike 90, own 0, threshold -34, hold 40, before 5
tie Clock > Body strike 90, own 0, threshold -34, hold 40, before 5
tie Shot > Bolt strike 85, own 0, threshold -34, hold 60, delay 45, before 8
tie Eject > Brass strike 85, own 0, threshold -34, hold 40, before 5
random 1: rate 9.3
route random 1 > Brass.Size 50, both
route random 1 > Shot.fine 60, both
route random 1 > Brass.pan 40, both
filter 1: OTA low-pass 12, cutoff 7000, reso 10, drive 8, character 40
fx Drive: Hard clip, amount 4, mix 70
fx Delay: Dark, ms, 1 time 0.14, 1 level 80, 2 time 0.31, 2 level 60, 1 pan -60, 2 pan 60, feedback 15, high cut 2500, mix 11
fx Reverb: Hall, size 50, decay 1.1, mix 10
hold 1.6
macro Rate: Clock.decay to 0.06
macro Brass: Brass.level by +14, Brass.drive to 8, Brass.Decay to 1
macro Bolt: Bolt.level by +12, Bolt.drive to 8, Body.level by -6, Bolt.Decay to 0.3
macro Heavy: Body.drive to 8, Body.octave to -3, Shot.octave to -2, Clock.decay to 0.17, Bass to 60
macro Small: Shot.octave to 1, Body.level by -12, Bolt.octave to 2, Bass to 0
macro Distant: f1.cutoff to 500, Brass.level by -30, Reverb.mix to 45
macro Street: Delay.mix to 55, Delay.feedback to 50
macro Torn: Drive.amount to 32, Drive.output to -8, Drive.mix to 100
random 2: rate 5.00, smooth 66, seed 499
route random 2 > Body.fine -7, both
route random 2 > Brass.level 4, both
set Bass 43, Sub tune 44, Drop 14, Length 0.9, Punch 85, Epic 45, Scale 2, Clip 45
set Drift 10, Voice spread 14
set Voices 7
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Transient: Full range, attack 3, sustain 2
set OTT 46
)",
R"(Bone Launcher
A wet gulp winds up, a thump spits a rib across the room, it hits, and splinters rattle down.
organic, launcher, wet, monster
main 0.3
layer Gulp: Legion / Two-tone FM, Ratio 25, Depth 60, Feedback 60, octave -2, mix -4, level -5.9, amp 0.02 0.14 0 0.03
layer Thump: Legion / Bass drum, Attack 50, Brightness 30, Decay 50, octave -2, semitone 3, velocity 80, mix -1, level -7.7, delay 0.12, starts at delay, amp 0.001 0.35 0 0.1, to direct
layer Spit: Breath / Lips, Pressure 6, Hiss 60, Buzz 70, Growl 50, octave -1, mix -2, level 2.4, delay 0.12, starts at delay, amp 0.002 0.14 0 0.08
layer Slime: Legion / Droplets, Scatter 85, Density 75, Chord 25, mix -7, level -6.8, delay 0.14, starts at delay, amp 0.01 0.5 0 0.3
layer Rib: Iron / Bar / Bone / Hammer / Rings on, Hardness 80, Contact 0.4, Decay 0.35, Damping 30, octave 1, velocity 80, mix -4, level 6.0, delay 0.4, starts at delay, amp 0.001 0.45 0 0.2, to effects
layer Hit: Legion / Hand drum, Skin 60, Hit 70, Damping 60, octave -2, velocity 80, mix -1, level -1.3, delay 0.4, starts at delay, amp 0.001 0.35 0 0.1, to effects
layer Rattle: Iron / Bar / Bone / Stick / Rings on, Hardness 65, Decay 0.12, Damping 45, Size 5, octave 1, mix -10, level 4.8, delay 0.52, starts at delay, amp 0.001 0.6 0 0.2, to effects
layer Roll: Idol, delay 0.54, amp 0 0.07 0 0.01, loop, mute
tie Roll > Rattle strike 80, own 0, threshold -34, hold 30, before 5
tie Slime > Spit ring 40, bias 50
random 1: rate 14
route random 1 > Rattle.Size 45, both
route lane 1 > Roll.decay to 0.18
route lane 2 > Rattle.level -90
route lane 1 > Rib.pan to 50
route lane 1 > Rattle.pan to 70
filter 1: Growl, cutoff 600, reso 40, character 35, mix 40
fx Compressor: threshold -26, ratio 3, attack 4, release 90, makeup 4
fx Reverb: Room, size 24, decay 0.9, mix 13
gesture 1.4: once, key C3, pitch 0:-4 0.08:7 0.25:-6 1:-6, lane 1 0:0 0.4:0.3 1:1, lane 2 0:0 0.55:0 0.95:0.8 1:1
macro Wet: Slime.level by +8, Slime.drive to 10, Slime.decay to 1.2
macro Gulp: Gulp.level by +7, Gulp.drive to 8, Gulp.decay to 0.22
macro Bone: Rib.level by +12, Rib.drive to 10, Rib.Decay to 2, Rib.Damping to 10, Spit.level by -8
macro Rattle: Rattle.level by +11, Rattle.drive to 8, Rattle.Decay to 0.5, Spit.level by -5
macro Behemoth: Gulp.octave to -4, Spit.octave to -2, Rib.octave to -1, Rattle.octave to 0, Thump.octave to -3, Bass to 28
macro Mouth: f1.mix to 100, f1.reso to 85
macro Pit: Reverb.mix to 60, Reverb.size to 70, Reverb.decay to 5
macro Dry fire: Rib.level by -30, Rattle.level by -30, Hit.level by -30
random 2: rate 5.75, smooth 40, seed 577
route random 2 > Gulp.fine 9, both
route random 2 > Spit.fine -7, both
fx Drive: Tape, amount 3, bias 22
set Epic 45, Scale 2, Clip 45
set Drift 11, Voice spread 10
set Bass 40, Sub tune 40, Drop 16, Length 0.6, Punch 85
set Voices 7
fx Transient: Full range, attack 3, sustain 2
set OTT 46
)",
R"(Rail Slug
Capacitors sing, then one enormous crack and boom, a ringing rail and the air closing behind it.
railgun, electric, sci-fi, huge
main -3.8
layer Coils: Codex / Chirp / then FM / FM ratio 3, Frame 45, octave -1, mix -5, level 6.0, amp 0.6 0.06 0 0.02, to f1
layer Hum: Idol / Ring, Shape 1 2, Level 1 70, Shape 2 3, Level 2 50, Tune 2 7, octave -2, mix -8, level 4.8, amp 0.55 0.1 0 0.02, to f1
layer Crack: Flame / Algorithm 0 / Waves Square Sine Pulse Saw, Level 1 100, Level 2 100, Level 3 90, Ratio 2 6.3, Ratio 3 13.1, Depth 100, octave 2, velocity 85, mix -2, level -0.2, delay 0.66, starts at delay, amp 0 0.08 0 0.05, to effects
layer Slam: Legion / Bass drum, Attack 90, Brightness 60, Decay 72, octave -2, velocity 85, mix 0, level -8.3, delay 0.66, starts at delay, amp 0.001 1.2 0 0.4, to direct
layer Sub: Idol, Shape 1 0, Level 1 100, Level 2 0, octave -3, semitone 3, mix -3, level -8.6, delay 0.665, starts at delay, amp 0.006 1.8 0 0.4, to direct
layer Rail: Iron / Plate / Steel / Hammer / Rings on, Hardness 90, Contact 0.2, Decay 1.4, Damping 15, velocity 80, mix -6, level -8.9, delay 0.66, starts at delay, amp 0.001 1.5 0 0.8, to effects
layer Wake: Legion / Tuned noise, Filter 30, Clock 75, Resonance 20, Spread 100, octave -1, mix -10, level -2.6, delay 0.74, starts at delay, amp 0.03 1.2 0 0.5, to effects
env 2: attack 0.65, decay 0.05, sustain 0
route env 2 > Coils.Frame to 120
route env 2 > f1.cutoff to 9000
env 3: attack 0.001, decay 0.12, sustain 0, delay 0.665
route env 3 > Sub.Tune 1 to 21
tie Hum > Coils fm 45, range 5
tie Crack > Rail excite 60, own 100
tie Coils > Hum ring 50, bias 40
filter 1: Ladder band-pass, cutoff 500, reso 30, character 30, drive 5
fx Drive: Soft clip, amount 5
fx Delay: Dark, ms, 1 time 0.45, 1 level 70, 2 time 0.8, 2 level 50, 1 pan 60, 2 pan -60, feedback 25, mix 11
fx Afterimage: fade 2.2, smear 35, focus -36, bend -25, mix 18
fx Reverb: Cave, size 75, decay 2.8, mix 16
gesture 2.8: once, key C3, pitch 0:-12 0.22:12:0.5 0.24:0 0.4:0 1:-3, level 0:0.3 0.22:0.8:0.4 0.236:1 1:1
macro Charge: Coils.level by +10, Coils.drive to 8, Hum.level by +6
macro Crack: Crack.level by +7, Crack.drive to 10, Crack.decay to 0.25
macro Rail: Rail.level by +5, Rail.drive to 6, Rail.Decay to 5
macro Mass: Slam.drive to 18, Slam.octave to -3, Slam.decay to 3, Slam.Brightness to 100, Sub.level by +6, Sub.semitone to -5, Sub.decay to 4, Slam.Decay to 100
macro Trail: Afterimage.mix to 90, Afterimage.fade to 9
macro Canyon: Reverb.mix to 60, Reverb.decay to 9
macro Overload: Drive.amount to 36, Drive.output to -8
macro Misfire: Slam.level by -40, Crack.level by -30, Rail.level by -20, Sub.level by -30
random 2: rate 4.50, smooth 60, seed 741
route random 2 > Coils.fine 9, both
route random 2 > Hum.fine -7, both
route random 2 > Rail.level 5, both
route velocity > f1.cutoff 24
set Epic 74, Scale 6, Clip 40
set Drift 9, Voice spread 12
set Bass 40, Sub tune 40, Drop 16, Length 0.6, Punch 85
set Voices 10
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Transient: Full range, attack 3, sustain 2
set OTT 46
)",
R"(Chain Flail
The chain whips up, the head lands with everything behind it, and the chain clatters after.
flail, chain, mace, medieval
main -1.9
layer Links: Iron / Bar / Steel / Stick / Rings on, Hardness 75, Contact 0.3, Decay 0.2, Damping 25, octave 1, mix -5, level -0.2, amp 0.001 1 100 0.2
layer Clock: Idol, amp 0 0.09 0 0.01, loop, mute
layer Swing: Legion / Tuned noise, Filter 45, Clock 70, Resonance 40, mix -8, level 0.8, amp 0.34 0.1 0 0.05
layer Head: Iron / Drum / Armour / Hammer / Rings on, Hardness 70, Contact 0.6, Decay 0.45, Damping 30, Size -8, octave -1, velocity 80, mix -1, level 6.0, delay 0.42, starts at delay, amp 0.001 0.8 0 0.5
layer Skull: Legion / Bass drum, Attack 55, Brightness 30, Decay 55, octave -2, velocity 80, mix 0, level 2.9, delay 0.42, starts at delay, amp 0.001 0.45 0 0.1, to direct
layer Sub: Idol, Shape 1 0, Level 1 100, Level 2 0, octave -3, semitone 5, mix -5, level -6.5, delay 0.425, starts at delay, amp 0.006 0.7 0 0.2, to direct
layer Plate: Legion / Scrap metal, Object 45, Hardness 60, Damping 50, velocity 80, mix -6, level -0.4, delay 0.43, starts at delay, amp 0.001 0.7 0 0.4
layer Slack: Legion / Shakers, Object 25, Shake 60, Decay 65, mix -10, level 2.8, delay 0.55, starts at delay, amp 0.02 0.8 0 0.3
tie Clock > Links strike 75, own 0, threshold -34, hold 25, before 5
tie Links > Swing ring 35, bias 60
tie Head > Links excite 45, own 100
env 2: attack 0.001, decay 0.1, sustain 0, delay 0.425
route env 2 > Sub.Tune 1 to 15
random 1: rate 11
route random 1 > Links.Size 45, both
route random 1 > Links.pan 50, both
route lane 1 > Clock.decay to 0.03
route lane 2 > Swing.level -80
route lane 2 > Links.level -45
filter 1: Comb plus, cutoff 340, reso 30, character 20, mix 20
fx Transient: attack 3
fx Drive: Transformer, amount 4
fx Reverb: Room, size 30, decay 1, mix 13
gesture 1.6: once, key C3, pitch 0:-6 0.25:6 0.29:0 0.6:-4 1:-4, lane 1 0:0 0.26:1 0.31:0.6 0.65:0.1 1:0.1, lane 2 0:0.7 0.25:0 0.28:0.2 0.33:1 0.34:0.5 0.65:1 1:1
macro Chain: Links.level by +9, Links.drive to 10, Slack.level by +8
macro Swing: Swing.level by +13, Swing.drive to 12
macro Head: Head.level by +4, Head.Size to -18, Head.Decay to 1.2
macro Armour: Plate.level by +12, Plate.drive to 10, Plate.Damping to 15
macro Fast: Clock.decay to 0.04, Links.Decay to 0.05
macro Comb: f1.mix to 90, f1.reso to 85
macro Hall: Reverb.mix to 60, Reverb.size to 65, Reverb.decay to 5
macro Giant: Links.octave to -1, Head.octave to -2, Swing.octave to -1, Plate.octave to -1, Skull.octave to -3, Sub.level by +5
random 2: rate 5.50, smooth 61, seed 625
route random 2 > Links.fine 6, both
route random 2 > Swing.fine -8, both
route random 2 > Plate.level 3, both
set Epic 45, Scale 3, Clip 40
set Drift 10, Voice spread 14
set Bass 40, Sub tune 40, Drop 16, Length 0.6, Punch 85
set Voices 9
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set OTT 46
)",
R"(Hex Bolt
A curse is spoken, flies hissing across the room and bursts: bell, boom and a voice left behind.
spell, curse, projectile, dark
main 2.8
layer Word: Choir / Bass / Breath / from I / to O, Count 2, Tension 70, Air 60, Throat -6, drive 8, octave -1, mix -7, level -11.3, amp 0.01 0.28 0 0.1
layer Bolt: Legion / Wave map, Bank 60, Row 35, Column 40, octave -1, mix -4, level -12.0, delay 0.1, starts at delay, amp 0.1 0.45 0 0.05
layer Hiss: Legion / Tuned noise, Filter 55, Clock 75, Resonance 60, octave 1, mix -9, level -18.5, delay 0.1, starts at delay, amp 0.2 0.35 0 0.05
layer Burst: Idol, Level 1 0, Noise 100, Colour 0.6, velocity 85, mix -3, level -14.8, delay 0.62, starts at delay, amp 0.002 0.45 0 0.3
layer Bell: Iron / Bell / Bronze / Hammer / Rings on, Hardness 60, Decay 1.6, Damping 25, Stretch -20, octave -1, mix -5, level -18.1, delay 0.62, starts at delay, amp 0.001 2 0 0.9, to effects
layer Boom: Legion / Bass drum, Attack 50, Brightness 40, Decay 65, octave -2, velocity 85, mix 0, level -11.1, delay 0.62, starts at delay, amp 0.001 0.8 0 0.2, to direct
layer Sub: Idol, Shape 1 0, Level 1 100, Level 2 0, octave -3, semitone 3, mix -3, level -19.5, delay 0.625, starts at delay, amp 0.006 1.5 0 0.3, to direct
layer Curse: Choir / Bass / Hard / from O / to U, Count 5, Scatter 25, Tension 80, Air 30, Throat -9, octave -2, mix -9, level -19.6, delay 0.66, starts at delay, amp 0.15 1.4 0 0.8, to effects
env 2: attack 0.001, decay 0.14, sustain 0, delay 0.625
route env 2 > Sub.Tune 1 to 19
tie Bolt > Hiss vocode 60, bands 26
tie Bell > Burst vocode 40, bands 24, formant -4
lfo 1: Saw, rate 14
route lfo 1 > Bolt.level -20
route lane 1 > Bolt.Row to 95
route lane 1 > Bolt.pan to 80
route lane 1 > Hiss.pan to 80
route lane 1 > Burst.pan to 40
filter 1: Whisper, cutoff 1100, reso 35, character 40, mix 30
fx Chorus: Ensemble, voices 4, rate 0.4, depth 6, mix 22
fx Afterimage: fade 2.5, smear 55, focus -40, bend -40, mix 20
fx Reverb: Cave, size 50, decay 3, mix 18
gesture 2.4: once, key C3, pitch 0:0 0.05:-5 0.06:0 0.25:9:0.4 0.27:-7 1:-9, lane 1 0:0 0.04:0 0.26:1 1:1
fx Compressor: threshold -28, ratio 3, attack 10, release 150, makeup 6
macro Word: Word.level by +5, Word.drive to 12, Word.decay to 0.5
macro Bell: Bell.level by +8, Bell.drive to 8, Bell.Decay to 5
macro Bolt: Bolt.level by +9, Bolt.drive to 14, Bolt.Bank to 100, Bolt.decay to 0.8, lfo 1.rate to 32
macro Venom: Hiss.level by +11, Hiss.drive to 10
macro Blast: Burst.level by +7, Burst.decay to 1, Boom.level by +3
macro Demon: Word.octave to -2, Bolt.octave to -3, Bell.octave to -2, Sub.semitone to -2, Curse.level by +5
macro Echo: Afterimage.mix to 90, Afterimage.fade to 10
macro Ward: Burst.level by -30, Bell.Stretch to 40, Bell.octave to 1, Sub.level by -20
random 2: rate 5.50, smooth 57, seed 587
route random 2 > Word.fine 6, both
route random 2 > Bolt.fine -5, both
route random 2 > Bell.level 5, both
set Epic 61, Scale 6, Clip 35
set Drift 12, Voice spread 10
set Bass 40, Sub tune 60, Drop 28, Length 0.3, Punch 85
set Voices 9
fx Transient: Full range, attack 3, sustain 2
fx Drive: Tape, amount 4
set OTT 46
)",
R"(Scrap Mine
Three polite beeps, then the shed comes down: blast, thud, flying iron and a rain of junk.
mine, explosion, beep, trap
main -10.6
layer Beep: Legion / Chip, Chord 0, Inversion 0, Width 20, octave 2, mix -8, level 6.0, amp 0.001 1 100 0.01
layer Blast: Idol, Level 1 0, Noise 100, Colour 0.1, velocity 90, drive 6, mix -1, level 4.7, delay 0.7, starts at delay, amp 0.002 1.1 0 0.5, to f1
layer Thud: Legion / Bass drum, Attack 70, Brightness 40, Decay 72, octave -2, velocity 90, mix 0, level 6.0, delay 0.7, starts at delay, amp 0.001 0.9 0 0.2, to direct
layer Sub: Legion / Folded sine, Fold 10, Curve 20, velocity 90, octave -3, mix -3, level 5.0, delay 0.7, starts at delay, amp 0.001 1.4 0 0.3, to direct
layer Metal: Iron / Plate / Steel / Hammer / Rings on, Hardness 85, Decay 0.4, Noise 60, Damping 25, mix -5, level 5.0, delay 0.7, starts at delay, amp 0.001 1.6 0 0.5
layer Rain: Legion / Droplets, Scatter 100, Density 55, Chord 100, delay 0.95, amp 0.1 1.4 0 0.4, mute
layer Hot: Legion / Sparks, Scatter 95, Density 80, Filter 95, drive 14, octave 3, mix -10, level 6.0, delay 0.72, starts at delay, amp 0.02 1.4 0 0.5
layer Junk: Legion / Shakers, Object 45, Shake 70, Decay 75, Spread 90, mix -10, level 5.3, delay 0.92, starts at delay, amp 0.12 1.4 0 0.4, to effects
route lane 3 > Beep.level -90
tie Rain > Metal strike 90, own 0, threshold -40, hold 30, before 14
tie Sub > Blast ring 40, bias 50
tie Blast > Metal excite 55, own 100
random 1: rate 19
route random 1 > Metal.Size 45, both
route random 1 > Metal.pan 60, both
env 2: attack 0, delay 0.7, decay 0.3, sustain 0
route env 2 > Sub.semitone 14
env 3: attack 0, delay 0.7, decay 0.7, sustain 0
route env 3 > f1.cutoff to 9000
filter 1: Ladder low-pass 12, cutoff 900, reso 10, drive 6
fx Drive: Tube, amount 3
fx Compressor: threshold -16, ratio 2, attack 20, release 150, makeup 3
fx Reverb: Hall, size 65, decay 2.2, mix 15
gesture 3.2: once, key C3, lane 3 0:0 0.018:0 0.02:1 0.062:1 0.064:0 0.08:0 0.082:1 0.125:1 0.127:0 0.143:0 0.145:1 1:1
macro Metal: Metal.level by +9, Metal.drive to 18, Metal.Decay to 3, Metal.Hardness to 100, Rain.Density to 80
macro Beep: Beep.level by +14, Beep.drive to 8, Beep.octave to 3, Blast.level by -5
macro Sub: Sub.level by +8, Sub.Fold to 100, Blast.level by -4
macro Fire: Hot.level by +14, Hot.drive to 24, Hot.decay to 3, Blast.level by -7
macro Muffled: f1.cutoff to 60, f1.reso to 40, Hot.level by -30
macro Yard: Reverb.mix to 60, Reverb.decay to 7
macro Grit: Drive.amount to 34, Drive.output to -8
macro Tins: Metal.octave to 2, Metal.Damping to 2, Metal.Decay to 2.5, Metal.drive to 14, Junk.octave to 2
random 2: rate 4.25, smooth 43, seed 485
route random 2 > Beep.fine 9, both
route random 2 > Blast.fine -7, both
route random 2 > Hot.level 5, both
set Epic 61, Scale 6, Clip 45
set Drift 10, Voice spread 14
set Bass 40, Sub tune 40, Drop 16, Length 0.6, Punch 85
fx Transient: Full range, attack 3, sustain 2
fx Delay: Stones: Ricochet, mix 15
set OTT 46
)",
R"(Venom Dart
A breath, a tick, and a small wet sting. Quiet on purpose; try Poison and Pipe.
blowgun, dart, stealth, small
main -2.8
layer Puff: Breath / Flute / Breath, Pressure 1.6, Hiss 90, Chiff 90, Bell 26, velocity 95, mix -1, level -2.1, amp 0.001 0.09 0 0.06
layer Tube: Legion / Struck body, Material 40, Brightness 35, Damping 80, octave -1, velocity 95, mix -4, level 0.1, amp 0 0.15 0 0.1
layer Flight: Legion / Tuned noise, Filter 75, Clock 80, Resonance 55, octave 2, mix -8, level -14.7, delay 0.06, starts at delay, amp 0.04 0.14 0 0.04
layer Sting: Iron / Drum / Skin / Stick / Rings on, Hardness 80, Contact 0.6, Decay 0.12, Size 3, velocity 95, mix 0, level 6.0, delay 0.22, starts at delay, amp 0.001 0.25 0 0.1, to effects
layer Prick: Legion / Hand drum, Skin 60, Hit 70, Damping 75, velocity 95, mix -5, level -6.6, delay 0.22, starts at delay, amp 0.001 0.15 0 0.08, to effects
layer Poison: Legion / Droplets, Scatter 60, Density 70, Chord 20, octave 1, mix -7, level -10.3, delay 0.25, starts at delay, amp 0.005 0.4 0 0.3, to effects
layer Underweight: Legion / Bass drum, Attack 45, Brightness 25, Decay 60, octave -2, level -9, amp 0.001 0.8 0 0.3, to direct
tie Puff > Tube excite 90, own 30
tie Flight > Puff ring 20, bias 60
tie Sting > Poison ring 40, bias 30, release 350
filter 1: Pipe, cutoff 480, reso 40, character 25, mix 40
route lane 1 > Flight.pan to 85
route lane 1 > Sting.pan to 60
route lane 1 > Poison.pan to 60
fx Transient: Full range, attack -6
fx Compressor: threshold -22, ratio 2, attack 4, release 70, makeup 6
fx Reverb: Room, size 14, decay 0.5, mix 11
gesture 0.7: once, key C3, pitch 0:0 0.09:4 0.3:-3 1:-5, lane 1 0:0 0.4:1 1:1
macro Poison: Poison.level by +11, Poison.drive to 8, Poison.decay to 1.2
macro Pipe: f1.mix to 100, f1.reso to 85, Tube.level by +12, Tube.Damping to 20
macro Flight: Flight.level by +13, Flight.drive to 8, Puff.level by -6
macro Sting: Sting.level by +7, Sting.Decay to 1, Sting.Damping to 5
macro Spear: Puff.octave to -1, Tube.octave to -2, Sting.Size to -12, Flight.octave to 0, Prick.octave to -2
macro Needle: Puff.octave to 1, Sting.Size to 16, Flight.octave to 3
macro Jungle: Reverb.mix to 60, Reverb.size to 60, Reverb.decay to 4
macro Silent: Puff.level by -12, Tube.level by -20, Flight.level by -20
random 2: rate 6.00, smooth 41, seed 951
route random 2 > Puff.fine 20, both
route random 2 > Tube.fine -18, both
route random 2 > Poison.level 5, both
fx Drive: Soft clip, amount 14
set Drift 10, Voice spread 14
set Voices 11
route velocity > Sting.level 22
route velocity > Tube.level 22
route velocity > f1.cutoff 35
set Epic 45, Bass 40, Punch 90, OTT 46, Clip 45
)",
R"(Executioner
A great axe, the swing and then the block. The blow lands a third of a second in.
axe, swing, chop, gore
main -1.4
layer Swing: Legion / Forged swing, Weapon 92, Speed 45, Length 80.00, mix -5, level -4.0, amp 0.25 0.1 0 0.1
layer Chop: Iron / Plate / Steel / Hammer, Hardness 80, Decay 0.4, Damping 60, Size -6, mix -2, level -1.0, delay 0.33, starts at delay, amp 0 0.3 0 0.15
layer Block: Iron / Plate / Wood / Hammer, Hardness 70, Decay 0.3, Damping 65, Size -14, mix 0, level 1.0, delay 0.33, starts at delay, amp 0 0.35 0 0.15
layer Weight: Legion / Bass drum, Attack 50, Brightness 30, Decay 52, octave -2, mix 1, level 2.0, delay 0.33, starts at delay, amp 0.001 0.55 0 0.12, to direct
layer Wet: Idol, Level 1 20, Noise 90, Colour 0.5, octave -1, mix -12, level -11.0, delay 0.34, starts at delay, amp 0.002 0.2 0 0.1
fx Drive: Tape, amount 5
fx Reverb: Room, size 16, decay 0.8, mix 10
gesture 1.2: once, key C3
filter 1: State low-pass, cutoff 16000
random 1: rate 1.3, smooth 61, seed 433
route random 1 > Swing.fine 8, both
route random 1 > Chop.level 6, both
route velocity > f1.cutoff 11
macro Heavier: Block.Size to -22, Weight.level by 5
macro Gore: Wet.level by 11, Wet.decay to 0.45
macro Ring: Chop.Decay to 2.5, Chop.decay to 1.5, Chop.Damping to 15
macro Sweep: Swing.level by 9
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Muffle: f1.cutoff to 240
macro Heat: Drive.amount to 25, Drive.output to -6
macro Stretch: Swing.decay to 0.6, Chop.decay to 0.9
set Epic 45, Tail 18, Scale 2.3, Clip 40
set Bass 49, Sub tune 37, Drop 22, Length 0.55, Punch 85
set Drift 6, Voice spread 8
set Voices 11
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Transient: Full range, attack 3, sustain 2
set OTT 46
)",
R"(Dwarven Mortar
A squat iron throat coughs, and something heavy leaves it.
cannon, mortar, fire, thump
main -1.5
layer Cough: Legion / Spring web, Structure 20, Path 80, Fold 40, octave -2, mix -3, level -2.7, amp 0 0.5 0 0.2, drive 10
layer Thud: Legion / Bass drum, Attack 45, Brightness 30, Decay 62, octave -2, mix 2, level 2.0, amp 0.001 0.8 0 0.2, to direct
layer Barrel: Iron / Bar / Steel / Hammer / Rings on, Hardness 55, Decay 0.9, Damping 40, Size -18, octave -1, mix -8, level -9.3, amp 0 0.8 0 0.3
layer Smoke: Noise / Colours, Colour 30, Grain 35, High cut 4000, mix -9, level -14.1, delay 0.03, starts at delay, amp 0.01 0.9 0 0.3, to f1
layer Away: Idol, Level 1 0, Noise 100, Colour 1, mix -16, level -16.6, delay 0.1, starts at delay, amp 0.2 0.5 0 0.2, to f1
filter 1: State low-pass, cutoff 2200, reso 14
env 2: attack 0, decay 0.6, sustain 0
route env 2 > f1.cutoff 35
fx Drive: Transformer, amount 8
fx Reverb: Hall, size 45, decay 2.2, mix 14
gesture 2: once, key C3
random 1: rate 2.1, smooth 63, seed 434
route random 1 > Cough.fine 8, both
route random 1 > Thud.level 6, both
route velocity > f1.cutoff 13
macro Bigger: Thud.decay to 1.8, Barrel.Size to -24
macro Shell: Away.level by 11
macro Iron: Barrel.level by 8, Barrel.Decay to 2.5
macro Smoke: Smoke.decay to 2.4
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Muffle: f1.cutoff to 419
macro Heat: Drive.amount to 26, Drive.output to -6
macro Stretch: Cough.decay to 1.5, Thud.decay to 2.4
set Epic 45, Tail 29, Scale 2.6, Clip 40
set Bass 55, Sub tune 38, Drop 17, Length 0.55, Punch 85
set Drift 6, Voice spread 13
set Voices 10
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Transient: Full range, attack 3, sustain 2
fx Delay: Stones: Shrapnel, mix 15
set OTT 46
)",
R"(Plasma Lash
A live whip of current cracks across.
sci-fi, energy, whip, zap
main -1.8
layer Lash: Legion / Zaps, Circuit 70, Dive 75, Tail 40, mix 0, level 2.0, amp 0 0.3 0 0.1
layer Coil: Flame / Algorithm 5, Level 1 85, Level 2 80, Ratio 2 3.5, Depth 70, Feedback 45, octave -1, mix -6, level -3.9, amp 0.001 0.35 0 0.15
layer Crack: Legion / Snare drum, Noise 100, Shell 10, Decay 8, mix -5, level -1.5, amp 0 0.06 0 0.03
layer Kick: Legion / Bass drum, Attack 60, Brightness 40, Decay 35, octave -1, mix -3, level -1.4, amp 0.001 0.3 0 0.08, to direct
layer Hum: Legion / Two shapes, Detune 55, Square 30, Saw 80, octave -1, mix -12, level -11.5, amp 0.01 0.5 0 0.2
env 2: attack 0, decay 0.25, sustain 0
route env 2 > Coil.Depth 40
route env 2 > Coil.fine 80
fx Drive: Diode, amount 6
fx Reverb: Plate, size 20, decay 1.1, mix 14
gesture 0.9: once, key C3
filter 1: State low-pass, cutoff 16000
random 1: rate 4.9, smooth 42, seed 435
route random 1 > Lash.fine 8, both
route random 1 > Coil.level 6, both
route velocity > f1.cutoff 18
macro Charge: Hum.level by 10, Hum.decay to 1.4
macro Ratio: Coil.Ratio 2 to 7.3
macro Fat: Kick.level by 6, Lash.octave to -1
macro Long: Lash.decay to 1, Coil.decay to 1.1
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Muffle: f1.cutoff to 469
macro Heat: Drive.amount to 22, Drive.output to -6
macro Stretch: Lash.decay to 0.9, Coil.decay to 1.0
set Epic 45, Tail 19, Scale 1.6, Clip 40
set Bass 53, Sub tune 41, Drop 13, Length 0.55, Punch 85
set Drift 12, Voice spread 11
set Voices 8
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Transient: Full range, attack 3, sustain 2
set OTT 46
)",
R"(Steel on Steel
Two swords meet hard and scrape apart.
sword, clash, parry, metal
main 0.2
layer Hit: Iron / Bar / Steel / Stick / Rings on, Hardness 100, Contact 0.15, Decay 1.6, Damping 15, Stretch 18, mix 0, level 2.0, amp 0 1 0 0.6
layer Answer: Iron / Bar / Steel / Stick / Rings on, Hardness 95, Decay 1.1, Damping 20, semitone 3, Stretch -12, mix -3, level -0.0, delay 0.012, starts at delay, amp 0 0.8 0 0.5
layer Guard: Iron / Plate / Armour / Hand, Hardness 80, Decay 0.2, Damping 60, mix -7, level -3.0, amp 0 0.2 0 0.1
layer Scrape: Strings / Bowed / Wire, Speed 60, Force 90, Rosin 100, Stiffness 80, octave 2, mix -12, level -8.0, delay 0.08, starts at delay, amp 0.04 0.35 0 0.1
layer Arm: Legion / Bass drum, Attack 45, Brightness 40, Decay 22, mix -10, level -6.4, amp 0.001 0.14 0 0.05, to direct
fx Transient: Highs, attack 3
fx Reverb: Room, size 18, decay 1, mix 12
gesture 1.4: once, key C3, pitch 0:0 0.1:0 0.5:-2 1:-2
filter 1: State low-pass, cutoff 16000
fx Drive: Tape, amount 2
random 1: rate 2.2, smooth 55, seed 436
route random 1 > Hit.fine 8, both
route random 1 > Answer.level 6, both
route velocity > f1.cutoff 13
macro Sing: Hit.Decay to 6, Hit.decay to 4
macro Scrape: Scrape.level by 11, Scrape.decay to 1
macro Greatswords: Hit.octave to -1, Answer.octave to -1, Arm.level by 8
macro Dull: Hit.Damping to 70, Answer.Damping to 70
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Muffle: f1.cutoff to 311
macro Heat: Drive.amount to 23, Drive.output to -6
macro Stretch: Hit.decay to 3.0, Answer.decay to 2.4
set Epic 45, Tail 18, Scale 2.7, Clip 40
set Bass 42, Sub tune 57, Drop 12, Length 0.27, Punch 85
set Drift 6, Voice spread 16
set Voices 8
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set OTT 46
)",
R"(Storm Crossbow
A windlass string thumps and the bolt tears away.
crossbow, bolt, release, wood
main -1.4
layer String: Strings / Plucked / Gut / Two / Apart 100, Force 95, Damping 55, octave -2, mix 0, level 2.0, amp 0 0.3 0 0.1
layer Stock: Iron / Plate / Wood / Hammer, Hardness 75, Decay 0.18, Damping 70, semitone -5, mix -2, level 0.1, amp 0 0.18 0 0.08
layer Catch: Legion / Scrap metal, Object 30, Hardness 90, Damping 90, octave 1, mix -11, level -8.9, amp 0 0.05 0 0.02
layer Thump: Legion / Bass drum, Attack 50, Brightness 35, Decay 30, octave -1, mix -3, level -1.7, amp 0.001 0.22 0 0.06, to direct
layer Flight: Idol, Level 1 0, Noise 100, Colour 1.3, mix -12, level -11.8, delay 0.05, starts at delay, amp 0.03 0.4 0 0.15, to f1
filter 1: State high-pass, cutoff 900, reso 20
gesture 0.8: once, key C3
fx Drive: Tape, amount 2
fx Reverb: Room, size 24, decay 0.8, mix 12
random 1: rate 0.5, smooth 30, seed 437
route random 1 > String.fine 8, both
route random 1 > Stock.level 6, both
route velocity > f1.cutoff 14
macro Windlass: Catch.level by 10, Catch.decay to 0.25
macro Heavy: String.octave to -3, Thump.level by 6
macro Flight: Flight.level by 10, Flight.decay to 0.9
macro Snap: Stock.Hardness to 100
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Muffle: f1.cutoff to 448
macro Heat: Drive.amount to 25, Drive.output to -6
macro Stretch: String.decay to 0.9, Stock.decay to 0.6
set Epic 45, Tail 25, Scale 1.6, Clip 40
set Bass 52, Sub tune 43, Drop 22, Length 0.55, Punch 85
set Drift 7, Voice spread 13
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Transient: Full range, attack 3, sustain 2
fx Delay: Stones: Arrow Volley, mix 15
set OTT 46
)",
R"(Flintlock
The snap of the flint, a hiss in the pan, then the shot.
gun, flint, shot, old
main -3.1
layer Flint: Iron / Bar / Steel / Stick, Hardness 100, Decay 0.04, octave 1, mix -12, level -10.4, amp 0 0.04 0 0.02
layer Pan: Noise / Tape, Colour 70, Grain 70, Low cut 1500, mix -12, level -12.4, delay 0.015, starts at delay, amp 0.01 0.09 0 0.02
layer Shot: Legion / Snare drum, Noise 95, Shell 25, Decay 35, mix 0, level 1.4, delay 0.11, starts at delay, amp 0 0.3 0 0.1, drive 12
layer Boom: Legion / Bass drum, Attack 55, Brightness 40, Decay 55, octave -2, mix 0, level 2.0, delay 0.11, starts at delay, amp 0.001 0.55 0 0.12, to direct
layer Cloud: Noise / Colours, Colour 35, Grain 30, High cut 5000, mix -10, level -10.2, delay 0.12, starts at delay, amp 0.005 0.6 0 0.2
fx Drive: Transformer, amount 7
fx Compressor: threshold -20, ratio 4, attack 3, release 90, makeup 4
fx Reverb: Hall, size 34, decay 1.6, mix 12
gesture 1.4: once, key C3
filter 1: State low-pass, cutoff 16000
random 1: rate 1.4, smooth 66, seed 438
route random 1 > Flint.fine 8, both
route random 1 > Pan.level 6, both
route velocity > f1.cutoff 18
macro Misfire: Shot.level by -30, Boom.level by -30, Pan.decay to 0.6
macro Blunderbuss: Boom.decay to 1.2, Shot.octave to -1
macro Valley: Reverb.mix to 40, Reverb.decay to 5
macro Smoke: Cloud.level by 8, Cloud.decay to 1.8
macro Muffle: f1.cutoff to 262
macro Heat: Drive.amount to 22, Drive.output to -6
macro Stretch: Flint.decay to 0.6, Pan.decay to 0.6
macro Detune: Flint.fine to 45, Pan.fine to -40
set Epic 45, Tail 15, Scale 1.7, Clip 40
set Bass 58, Sub tune 41, Drop 14, Length 0.55, Punch 85
set Drift 8, Voice spread 11
set Voices 7
fx Transient: Full range, attack 3, sustain 2
set OTT 46
)",
R"(Morning Star
The chain rattles, the spiked head arrives, the armour folds.
flail, chain, crush, armour
main -1.7
layer Chain: Legion / Shakers, Object 40, Shake 70, Decay 45, mix -10, level -8.0, amp 0.1 0.2 0 0.1
layer Head: Iron / Bell / Bronze / Hammer, Hardness 85, Decay 0.35, Damping 70, Size -10, mix -3, level -1.0, delay 0.24, starts at delay, amp 0 0.3 0 0.15
layer Plate: Iron / Plate / Armour / Hammer / Rings on, Hardness 75, Decay 0.8, Damping 40, mix 0, level 2.0, delay 0.245, starts at delay, amp 0 0.7 0 0.3
layer Crunch: Legion / Scrap metal, Object 60, Hardness 70, Damping 80, octave -1, mix -8, level -6.0, delay 0.25, starts at delay, amp 0 0.25 0 0.1
layer Hurt: Legion / Bass drum, Attack 50, Brightness 30, Decay 48, octave -2, mix 0, level 2.0, delay 0.24, starts at delay, amp 0.001 0.4 0 0.1, to direct
fx Drive: Tape, amount 6
fx Reverb: Room, size 20, decay 1, mix 10
gesture 1.2: once, key C3
filter 1: State low-pass, cutoff 16000
random 1: rate 2.3, smooth 49, seed 439
route random 1 > Chain.fine 8, both
route random 1 > Head.level 6, both
route velocity > f1.cutoff 16
macro Chain: Chain.level by 10, Chain.decay to 0.6
macro Clang: Plate.Decay to 3, Plate.decay to 2
macro Crush: Crunch.level by 9, Crunch.decay to 0.6
macro Giant: Head.Size to -20, Hurt.level by 5
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Muffle: f1.cutoff to 359
macro Heat: Drive.amount to 26, Drive.output to -6
macro Stretch: Chain.decay to 0.6, Head.decay to 0.9
set Epic 45, Tail 30, Scale 2.5, Clip 40
set Bass 52, Sub tune 41, Drop 19, Length 0.55, Punch 85
set Drift 10, Voice spread 16
set Voices 11
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Transient: Full range, attack 3, sustain 2
set OTT 46
)",
R"(Ion Scatter
A short-range energy gun: a fat burst that sprays apart.
sci-fi, gun, scatter, burst
main 0.7
layer Burst: Legion / Spring web, Structure 75, Path 40, Fold 80, octave -1, mix 0, level 2.0, amp 0 0.25 0 0.1
layer Spray: Legion / Sparks, Scatter 90, Density 80, Filter 60, mix -6, level -3.6, amp 0 0.45 0 0.15
layer Zap: Idol / FM 70, Shape 1 0, Level 1 80, Shape 2 2, Level 2 60, Tune 2 12, mix -7, level -6.6, amp 0 0.18 0 0.08
layer Kick: Legion / Bass drum, Attack 55, Brightness 45, Decay 42, octave -2, mix 0, level 1.8, amp 0.001 0.35 0 0.1, to direct
env 2: attack 0, decay 0.15, sustain 0
route env 2 > Zap.fine 90
route env 2 > Zap.Tune 1 to 24
fx Drive: Hard clip, amount 5, mix 50
fx Reverb: Room, size 14, decay 0.7, mix 12
gesture 0.7: once, key C3
filter 1: State low-pass, cutoff 16000
random 1: rate 1.0, smooth 35, seed 440
route random 1 > Burst.fine 8, both
route random 1 > Spray.level 6, both
route velocity > f1.cutoff 14
macro Pump: Kick.level by 6, Burst.octave to -2
macro Spray: Spray.level by 8, Spray.decay to 1.2
macro Zap: Zap.level by 9
macro Charge: Burst.attack to 0.2, Burst.decay to 0.6
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Muffle: f1.cutoff to 371
macro Heat: Drive.amount to 21, Drive.output to -6
macro Stretch: Burst.decay to 0.8, Spray.decay to 1.4
set Epic 45, Tail 25, Scale 2.3, Clip 40
set Bass 50, Sub tune 43, Drop 18, Length 0.55, Punch 85
set Drift 9, Voice spread 14
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Transient: Full range, attack 3, sustain 2
fx Delay: Stones: Ricochet, mix 15
set OTT 46
)",
R"(Ballista Volley
Springald strings let go together: thrum, crack and a flight of bolts.
ballista, string, volley, bolt
main -4.9
layer Cords: Idol / Springald strings, Shape 1 2, Level 2 50, Sub 40, Noise 80, Width 1 30, Width 2 85, Colour 2.2, octave -2, level -3, amp 0.001 1.6 0 0.6, to f1
layer Boom: Legion / Bass drum, Attack 55, Brightness 30, Decay 65, Strike 95, octave -2, level -5, amp 0.001 0.45 0 0.2, to direct
layer Trigger: Iron / Bar / Wood / Hammer, Hardness 85, Decay 0.2, Damping 35, Size -4, Noise 25, level -8, amp 0.001 0.15 0 0.1, to f1
layer Flight: Legion / Forged swing, Weapon 30, level -9, amp 0.05 0.5 0 0.2, delay 0.05, starts at delay, to effects
layer Frame: Legion / Shakers, Object 55, Shake 75, Decay 75, Spread 80, level -14, amp 0.005 0.5 0 0.2, delay 0.02, starts at delay, to effects
filter 1: State low-pass, cutoff 11000, reso 8, drive 5
fx Drive: Tape, amount 6
fx Transient: Full range, attack 3, sustain 2
fx Delay: Stones: Arrow Volley, mix 16
fx Reverb: Hall, size 30, decay 1.6, mix 14
gesture 1.6: once, key C3
macro Weight: Boom.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 78
macro Cords: Cords.level by +8
macro Trigger: Trigger.level by +8
set Epic 50, Bass 45, OTT 50, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Punch 95, Length 1.8, Drop 16, Tail 50, Scale 4
)",
R"(Doom Cannon
A bronze mouth the width of a cart. It answers from every hill.
cannon, explosion, sub, war
main -8.4
layer Boom: Legion / Bass drum, Attack 55, Brightness 30, Decay 65, Strike 95, octave -2, level -1, amp 0.001 1.2 0 0.2, to direct
layer Deep: Idol, Shape 1 0, Level 1 100, Level 2 0, octave -3, level -3, amp 0.006 2 0 0.4, to direct
layer Blast: Noise / Colours, Colour 30, Grain 45, Movement 60, Resonance 25, level -5, amp 0.001 0.7 0 0.3, to effects
layer Barrel: Iron / Drum / Bronze / Hammer, Hardness 80, Decay 2.5, Damping 35, Size -18, Noise 25, level -7, amp 0.001 1.6 0 0.6, to f1
layer Muzzle: Legion / Snare drum, Noise 80, Shell 25, Decay 25, Strike 95, level -7, amp 0.001 0.1 0 0.2, to effects
layer Echo: Legion / Falling grains, Scatter 60, Grains 65, Direction 15, Spread 90, octave -2, level -11, amp 0.2 2 0 0.6, delay 0.2, starts at delay, to effects
filter 1: State low-pass, cutoff 9000, reso 8, drive 5
fx Drive: Tape, amount 18
fx Transient: Full range, attack 3, sustain 2
fx Delay: Stones: Cavern Collapse, mix 16
fx Reverb: Cave, size 80, decay 4.5, mix 20
gesture 2.8: once, key C3
macro Weight: Boom.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 30
macro Deep: Deep.level by +8
macro Blast: Blast.level by +8
set Epic 50, Bass 45, OTT 50, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Punch 95, Length 1.8, Drop 16, Tail 50, Scale 4
)",
R"(Runeblade
A greatsword with a voice in it: one cut and it sings.
sword, magic, slash, ring
main -4.2
layer Cut: Legion / Forged swing, Weapon 15, level -6, amp 0.02 0.4 0 0.2, to effects
layer Edge: Iron / Bar / Steel / Hammer, Hardness 90, Decay 6, Damping 35, Size 8, Noise 25, level -9, amp 0.001 2 0 1, delay 0.12, starts at delay, to f1
layer Rune: Choir / Bass / Hard / from A / to I, Count 3, Throat 0, Air 30, Tension 70, Vibrato 15, Glide 300, octave 0, level -11, amp 0.05 1.6 0 1, delay 0.12, starts at delay, to f1
layer Boom: Legion / Bass drum, Attack 55, Brightness 30, Decay 65, Strike 95, octave -2, level -7, amp 0.001 0.4 0 0.2, delay 0.12, starts at delay, to direct
layer Hum: Idol / Springald sync, Shape 1 2, Width 1 70, octave -1, level -12, amp 0.02 1.8 0 0.8, delay 0.12, starts at delay, to f1
filter 1: State low-pass, cutoff 15000, reso 8, drive 5
fx Drive: Tape, amount 4
fx Transient: Full range, attack 3, sustain 2
fx Delay: Stones: Spell Trail, mix 16
fx Reverb: Plate, size 30, decay 2.4, mix 18
gesture 1.6: once, key C3
macro Weight: Boom.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 78
macro Cut: Cut.level by +8
macro Edge: Edge.level by +8
set Epic 50, Bass 45, OTT 50, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Punch 95, Length 1.8, Drop 16, Tail 50, Scale 4
)",
R"(Flame Maul
A burning hammer: the swing, the hit and what catches light after.
hammer, fire, hit, heavy
main -6.0
layer Windup: Legion / Forged swing, Weapon 80, level -9, amp 0.3 0.1 0 0.05, to effects
layer Boom: Legion / Bass drum, Attack 55, Brightness 30, Decay 65, Strike 95, octave -2, level -2, amp 0.001 0.7 0 0.2, delay 0.32, starts at delay, to direct
layer Blow: Legion / Forged blow, Material 40, Size 80, Ring 55, octave -1, level -4, amp 0.001 1 0 0.4, delay 0.32, starts at delay, to effects
layer Burst: Noise / Colours, Colour 30, Grain 45, Movement 60, Resonance 25, level -6, amp 0.001 0.9 0 0.3, delay 0.32, starts at delay, to effects
layer Cinders: Legion / Falling grains, Scatter 60, Grains 65, Direction 15, Spread 90, level -12, amp 0.1 1.6 0 0.4, delay 0.45, starts at delay, to effects
layer Deep: Idol, Shape 1 0, Level 1 100, Level 2 0, octave -3, level -6, amp 0.006 1.4 0 0.4, delay 0.33, starts at delay, to direct
filter 1: State low-pass, cutoff 10000, reso 8, drive 5
fx Drive: Tape, amount 14
fx Transient: Full range, attack 3, sustain 2
fx Reverb: Hall, size 40, decay 2.2, mix 15
gesture 1.6: once, key C3
macro Weight: Boom.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 78
macro Windup: Windup.level by +8
macro Blow: Blow.level by +8
set Epic 50, Bass 45, OTT 50, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Punch 95, Length 1.8, Drop 16, Tail 50, Scale 4
)",
R"(Arc Repeater
A charged machine gun of the old empire. Hold or hit fast.
energy, rifle, electric, shot
main -5.4
layer Zap: Idol / Springald sync, Shape 1 3, Width 1 80, Noise 50, Colour 2.6, octave -1, level -4, amp 0.001 0.35 0 0.15, to f1
layer Boom: Legion / Bass drum, Attack 55, Brightness 30, Decay 65, Strike 95, octave -2, level -5, amp 0.001 0.25 0 0.2, to direct
layer Spark: Noise / Colours, Colour 80, Grain 45, Movement 60, Resonance 25, level -9, amp 0.001 0.18 0 0.1, to effects
layer Coil: Legion / Forged iron, Kind 45, Tone 55, Tension 70, level -13, amp 0.001 0.3 0 0.1, to effects
layer Deep: Idol, Shape 1 0, Level 1 100, Level 2 0, octave -3, level -9, amp 0.006 0.4 0 0.4, to direct
filter 1: State low-pass, cutoff 14000, reso 8, drive 5
fx Drive: Tape, amount 14
fx Transient: Full range, attack 3, sustain 2
fx Delay: Stones: Shrapnel, mix 16
fx Reverb: Room, size 20, decay 0.9, mix 10
gesture 0.7: once, key C3
macro Weight: Boom.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 78
macro Zap: Zap.level by +8
macro Spark: Spark.level by +8
set Epic 50, Bass 45, OTT 50, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Punch 95, Length 1.8, Drop 16, Tail 50, Scale 4
)",
R"(Hunting Horn Axe
The horn of the hunt, the throw, and the axe going home.
axe, horn, throw, hit
main -3.3
layer Horns: Legion / War horns, Section 30, Blow 80, Growl 65, level -10, amp 0.03 0.5 0 0.2, to effects
layer Spin: Legion / Forged swing, Weapon 60, level -6, amp 0.15 0.4 0 0.15, delay 0.35, starts at delay, to effects
layer Bite: Iron / Drum / Wood / Hammer, Hardness 75, Decay 0.5, Damping 35, Size -14, Noise 25, level -3, amp 0.001 0.6 0 0.2, delay 0.9, starts at delay, to f1
layer Boom: Legion / Bass drum, Attack 55, Brightness 30, Decay 65, Strike 95, octave -2, level -4, amp 0.001 0.5 0 0.2, delay 0.9, starts at delay, to direct
layer Head: Iron / Bar / Steel / Hammer, Hardness 85, Decay 2, Damping 35, Size -6, Noise 25, level -11, amp 0.001 0.9 0 0.4, delay 0.9, starts at delay, to f1
layer Deep: Idol, Shape 1 0, Level 1 100, Level 2 0, octave -3, level -8, amp 0.006 0.8 0 0.4, delay 0.9, starts at delay, to direct
filter 1: State low-pass, cutoff 11000, reso 8, drive 5
fx Drive: Tape, amount 6
fx Transient: Full range, attack 3, sustain 2
fx Reverb: Hall, size 45, decay 2.4, mix 18
gesture 2.2: once, key C3
macro Weight: Boom.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 78
macro Horns: Horns.level by +8
macro Spin: Spin.level by +8
set Epic 50, Bass 45, OTT 50, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Punch 95, Length 1.8, Drop 16, Tail 50, Scale 4
)",
    };
}
