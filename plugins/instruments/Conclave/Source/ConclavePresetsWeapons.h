#pragma once
// Conclave: factory presets, weapons. How they are written: ConclavePresets.h. Each has the thing that fires and the thing that is fired.
namespace cnc::factory
{
    inline const char* const kWeapons[] = {
R"(Hand Cannon
Hammer, powder, a flat black boom, and the slap off the far wall. Try Wall and Calibre.
gun, pistol, shot, heavy
main 0.0
layer Hammer: Iron / Bar / Steel / Stick, Hardness 95, Contact 0.2, Decay 0.08, Damping 40, mix -9, level -0.8, octave 2, amp 0 0.05 0 0.03
layer Powder: Idol, Level 1 0, Noise 100, Colour 0.9, velocity 90, mix 2, level 2.0, delay 0.035, amp 0 0.12 0 0.1
layer Boom: Legion / Bass drum, Attack 80, Brightness 55, Decay 45, velocity 90, mix 0, level -5.3, octave -2, amp 0 1 100 0.3, to f2
layer Crack: Flame / Algorithm 0 / Waves Sine Square Pulse Sine, Level 1 100, Level 2 100, Level 3 80, Ratio 2 3.7, Ratio 3 9.1, Depth 100, mix -1, level -1.5, octave 1, delay 0.035, amp 0 0.05 0 0.03
layer Slide: Iron / Plate / Steel / Stick / Rings on, Hardness 80, Contact 0.5, Decay 0.15, Damping 40, mix -9, level -6.0, octave 1, amp 0.001 1 100 0.1, to effects
layer Fire: Idol, Shape 1 3, Level 1 100, delay 0.035, amp 0 0.02 0 0.02, mute
layer Cycle: Idol, Shape 1 3, Level 1 100, delay 0.14, amp 0 0.02 0 0.02, mute
tie Fire > Boom strike 100, own 0, threshold -34, hold 100, before 6
tie Cycle > Slide strike 90, own 0, threshold -34, before 6
tie Crack > Powder ring 60, bias 40
tie Powder > Boom fm 30, range 4
filter 1: Ladder low-pass 12, cutoff 9000, reso 5, drive 12
filter 2: Ladder low-pass 24, cutoff 700, reso 15, drive 8
set filter routing Parallel
env 2: attack 0, decay 0.09, sustain 0
route env 2 > Boom.semitone 16
fx Drive: Soft clip, amount 9
fx Transient: attack 4
fx Delay: Dark, ms, 1 time 0.36, 1 level 90, 2 time 0.58, 2 level 55, 1 pan 50, 2 pan -60, feedback 20, high cut 3000, mix 16
fx Reverb: Cave, size 60, decay 1.6, high decay 0.35, mix 16
gesture 0.6: once, key C3
macro Wall: Delay.mix to 60, Delay.feedback to 45
macro Calibre: Boom.octave to -3, Powder.Colour to 0.1, f1.cutoff to 2200, Crack.octave to 0
macro Slide: Slide.level by 14, Slide.Decay to 0.8
macro Crack: Crack.level by 9, Powder.level by -6
macro Smoke: Powder.decay to 0.6, Powder.level by 2
macro Silencer: Crack.level by -24, f1.cutoff to 700, Boom.level by -12, Delay.mix to 0
macro Valley: Reverb.mix to 60, Reverb.decay to 6
macro Blown: Drive.amount to 36, Drive.output to -8
random 2: rate 4.00, smooth 59, seed 605
route random 2 > f1.cutoff 7, both
route random 2 > Hammer.fine 9, both
route random 2 > Powder.fine -9, both
route random 2 > Slide.level 4, both
set Drift 16, Analog 23, Voice spread 16
)",
R"(Quarrel
A crossbow: trigger, string, bolt, and the thud down the hall. Try String and Target.
crossbow, bow, arrow, wood
main 8.0 6.3
layer Catch: Iron / Bar / Bronze / Stick, Hardness 85, Contact 0.3, Decay 0.08, Damping 45, mix -7, level -12.5, octave 1, amp 0 0.05 0 0.04
layer String: Strings / Plucked / Gut / Down, Force 95, Decay 0.5, Buzz 60, Size -6, mix 3, level -3.5, octave -1, delay 0.03, amp 0 0.5 0 0.2
layer Stock: Iron / Plate / Wood / Mallet, Hardness 45, Decay 0.2, Damping 45, Size -8, mix -2, level -10.7, amp 0 1 100 0.2
layer Bolt: Breath / Flute, Pressure 0.9, Hiss 100, Bell 18, mix -7, level -23.0, octave 1, amp 0.01 1 100 0.05
layer Feather: Legion / Tuned noise, Filter 65, Clock 70, Resonance 40, mix -8, level -20.9, octave 1, amp 0.01 1 100 0.05
layer Target: Iron / Drum / Wood / Hammer / Rings on, Hardness 65, Decay 0.25, Size -5, Noise 30, mix 0, level 2.0, amp 0.001 1 100 0.2, to effects
layer Cue: Idol, Shape 1 3, Level 1 100, delay 0.36, amp 0 0.02 0 0.02, mute
tie String > Stock excite 90, own 15
tie Feather > Bolt excite 60, own 60
tie Cue > Target strike 100, own 0, threshold -34, before 6
tie Catch > String ring 20, bias 85
filter 1: State low-pass, cutoff 5200, reso 15, character 30, drive 4
route lane 1 > Bolt.pan to 70
route lane 1 > Feather.pan to 70
route lane 1 > Target.pan to 60
route lane 2 > Bolt.level -80
route lane 2 > Feather.level -80
fx Compressor: threshold -24, ratio 3, attack 4, release 90, makeup 4
fx Reverb: Hall, size 40, decay 1.3, mix 15
gesture 0.45: once, key C3, pitch 0:0 0.15:3 0.8:-3 1:-3, lane 1 0:0 0.7:1 1:1, lane 2 0:1 0.06:1 0.1:0 0.74:0.1 0.8:1 1:1
macro String: String.level by 8, String.Buzz to 100, String.Decay to 1.5, String.decay to 1.2, Bolt.level by -6
macro Bolt: Bolt.level by 10, Feather.level by 10
macro Target: Target.level by 5, Target.Decay to 1.2
macro Iron plate: Target.Damping to 0, Target.Stretch to 40, Target.Size to 12, Target.Decay to 3
macro Ballista: String.octave to -2, Stock.Size to -18, Target.Size to -16
macro Toy bow: String.octave to 1, Stock.Size to 8, Target.Size to 9
macro Great hall: Reverb.mix to 60, Reverb.decay to 6
macro Miss: Target.level by -40, Reverb.size to 80, Reverb.mix to 40
random 2: rate 4.75, smooth 45, seed 128
route random 2 > f1.cutoff 4, both
route random 2 > Catch.fine 8, both
route random 2 > String.fine -6, both
route random 2 > Target.level 4, both
fx Drive: Tape, amount 3, bias 25
set Drift 11, Analog 24, Voice spread 16
)",
R"(Greatsword Bite
Steel meets steel and keeps talking about it. Try Scrape and Parry; velocity is the strength of the blow.
sword, steel, clash, ring
main 8.0 0.1
layer Edge: Iron / Bar / Steel / Hammer, Hardness 95, Contact 0.2, Decay 1.6, Damping 15, Stretch 12, mix 0, level -5.9, octave 1, amp 0 2.2 0 0.8, velocity 80
layer Other: Iron / Bar / Steel / Stick, Hardness 85, Contact 0.3, Decay 1.1, Damping 20, Stretch -14, mix -3, level -8.3, octave 1, semitone 6, delay 0.012, amp 0 1.6 0 0.8, velocity 80
layer Scrape: Strings / Bowed / Steel, Speed 60, Force 85, Rosin 80, mix -9, level -14.7, octave 2, delay 0.02, amp 0.01 0.35 0 0.2
layer Weight: Legion / Hand drum, Skin 20, Hit 60, Damping 60, mix -2, level 2.0, octave -1, amp 0 0.2 0 0.1, velocity 80
layer Spark: Legion / Sparks, Scatter 95, Density 85, Filter 95, drive 20, octave 3, mix -8, level -9.3, amp 0 0.3 0 0.2
tie Edge > Other ring 45, bias 45
tie Scrape > Edge excite 60, own 100
tie Edge > Scrape vocode 55, bands 28
tie Scrape > Spark ring 60, bias 30
filter 1: State high-pass, cutoff 140, reso 5
env 2: attack 0, decay 0.4, sustain 0
route env 2 > Edge.fine 30
route env 2 > Other.fine -40
fx Drive: Tape, amount 6
fx Compressor: threshold -20, ratio 2, attack 6, release 120, makeup 3
fx Reverb: Hall, size 45, decay 1.9, mix 16
gesture 0.5: once, key C3
macro Scrape: Scrape.level by 10, Scrape.decay to 0.9
macro Parry: Edge.decay to 0.15, Other.decay to 0.15, Weight.level by 5
macro Ring: Edge.Decay to 8, Edge.Damping to 2, Other.Decay to 6, Edge.decay to 7, Other.decay to 6
macro Sparks: Spark.level by 14, Spark.decay to 1
macro Dagger: Edge.octave to 2, Other.octave to 2, Weight.octave to 1, Edge.level by -8, Other.level by -8
macro Maul: Edge.octave to -1, Other.octave to -1, Weight.level by 6
macro Cursed: Edge>Other.bias to 0, Edge>Other.amount to 100, Other.level by 7
macro Cathedral: Reverb.mix to 60, Reverb.decay to 8
random 2: rate 4.75, smooth 60, seed 238
route random 2 > f1.cutoff 5, both
route random 2 > Spark.level 3, both
set Drift 15, Analog 27, Voice spread 11
)",
R"(Ion Lance
Charge, beam, discharge: a clean weapon for dirty work. Try short lengths, and Charge.
laser, beam, sci-fi, energy
main -4.2
layer Beam: Flame / Algorithm 1 / Waves Saw Sine Square Sine, Level 1 100, Level 2 75, Ratio 2 1.5, Level 3 50, Ratio 3 7, Level 4 30, Ratio 4 0.5, Depth 60, mix 0, level -0.7, amp 0.002 1 100 0.15, voices 3, detune 25
layer Charge: Legion / Comb saw, Resonance 75, Comb pitch 40, Source 40, mix -5, level 2.0, octave -1, amp 0.03 1 100 0.1
layer Fizz: Idol, Level 1 0, Noise 100, Colour 1.8, mix -8, level -10.5, amp 0.01 1 100 0.2
layer Kick: Legion / Bass drum, Attack 75, Brightness 45, Decay 40, mix 0, level -0.0, octave -1, amp 0.001 1 100 0.3, to effects
layer Zap: Legion / Zaps, Circuit 55, Dive 85, Tail 40, mix 0, level -3.8, octave 1, amp 0.001 1 100 0.3
layer Cue: Idol, Shape 1 3, Level 1 100, delay 0.32, amp 0 0.02 0 0.02, mute
tie Cue > Kick strike 100, own 0, threshold -34, before 6
tie Cue > Zap strike 100, own 0, threshold -34, before 6
tie Charge > Beam fm 50, range 7
tie Beam > Fizz vocode 80, bands 28
tie Kick > Beam duck 40, threshold -20, slope 4, release 90
route lane 2 > Beam.level -80
route lane 2 > Fizz.level -60
route lane 1 > Charge.Comb pitch to 100
route lane 1 > f1.cutoff to 7500
filter 1: OTA high-pass, cutoff 160, reso 20, character 20, mix 60
fx Chorus: Flanger, rate 0.8, depth 2, delay 1.5, feedback 60, mix 30
fx Delay: Clean, ms, Ping-pong, 1 time 0.17, 1 level 70, feedback 40, mix 12
fx Reverb: Cave, size 40, decay 2, mix 16
gesture 0.95: once, key C3, pitch 0:-12 0.3:0:0.5 0.34:12 0.5:7 0.8:4 1:-9, level 0:0 0.3:0.5:0.4 0.34:1 0.75:0.8 1:0, lane 1 0:0 0.3:0.9 0.34:0.2 1:0, lane 2 0:1 0.31:1 0.34:0 1:0
macro Charge: Charge.level by 14, Beam.level by -8
macro Kick: Kick.level by 6, Kick.octave to -2
macro Spray: Zap.level by 6, Zap.Tail to 100, Beam.level by -8
macro Fizz: Fizz.level by 13
macro Hot: Charge>Beam.amount to 100, Charge>Beam.range to 16
macro Ship: Beam.octave to -2, Charge.octave to -3
macro Flange: Chorus.mix to 90, Chorus.feedback to 90
macro Orbit: Reverb.mix to 60, Reverb.decay to 8
random 2: rate 5.75, smooth 44, seed 670
route random 2 > f1.cutoff 5, both
route random 2 > Beam.fine 5, both
route random 2 > Charge.fine -7, both
route random 2 > Zap.level 5, both
set Drift 15, Analog 22, Voice spread 13
)",
R"(Siege Engine
Rope, beam, release: a tower's worth of wood throws a stone. Try Rope, and let it be long.
catapult, trebuchet, wood, siege
main 8.0 2.2
layer Rope: Strings / Bowed / Gut, Speed 4, Force 95, Rosin 95, Size -10, Body mix 60, mix -5, level -0.9, octave -1, amp 0.03 0.45 0 0.1
layer Latch: Iron / Bar / Steel / Hammer / Rings on, Hardness 80, Contact 0.5, Decay 0.3, Damping 35, mix -4, level -6.5, amp 0.001 1 100 0.2
layer Beam: Iron / Plate / Wood / Hammer / Rings on, Hardness 45, Decay 0.7, Size -18, Noise 30, mix 0, level 2.0, amp 0.001 1 100 0.6
layer Arm: Legion / Tuned noise, Filter 30, Clock 70, Resonance 35, mix -4, level -7.4, octave -1, amp 0.01 1 100 0.3
layer Frame: Legion / Scrap metal, Object 20, Hardness 30, Damping 55, mix -9, level -13.9, octave -1, amp 0.001 1 100 0.4
layer Go: Idol, Shape 1 3, Level 1 100, delay 0.46, amp 0 0.02 0 0.02, mute
layer Stop: Idol, Shape 1 3, Level 1 100, delay 0.72, amp 0 0.02 0 0.02, mute
tie Go > Latch strike 90, own 0, threshold -34, before 6
tie Stop > Beam strike 100, own 0, threshold -34, before 6
tie Beam > Frame strike 90, own 0, threshold -36, hold 200, before 8
tie Rope > Beam excite 55, own 100
tie Rope > Arm ring 30, bias 70
route lane 1 > Arm.pan to 60
route lane 2 > Arm.level -80
route lane 1 > Arm.Filter to 55
filter 1: Struck body, cutoff 190, reso 30, character 30, mix 35
fx Compressor: threshold -24, ratio 3, attack 10, release 150, makeup 4
fx Reverb: Hall, size 60, decay 1.7, mix 16
gesture 1.6: once, key C3, pitch 0:-3 0.28:4 0.3:-5 0.42:5 0.5:0 1:-4, lane 1 0:0 0.28:0 0.45:1 1:1, lane 2 0:1 0.28:1 0.31:0.3 0.41:0 0.46:0.4 0.7:1 1:1
macro Rope: Rope.level by 11
macro Swing: Arm.level by 11
macro Beam: Beam.level by 7, Beam.Decay to 4, Beam.Damping to 5
macro Iron: Frame.level by 13, Latch.level by 9
macro Tower: Beam.octave to -1, Rope.octave to -2, Latch.octave to -1
macro Model: Beam.Size to 2, Rope.octave to 0, Latch.octave to 1, Arm.octave to 0
macro Body: f1.mix to 100, f1.reso to 75
macro Valley: Reverb.mix to 60, Reverb.size to 80, Reverb.decay to 7
random 2: rate 5.25, smooth 42, seed 313
route random 2 > f1.cutoff 6, both
route random 2 > Rope.fine 9, both
route random 2 > Latch.fine -7, both
route random 2 > Frame.level 4, both
fx Drive: Tape, amount 4, bias 22
set Drift 10, Analog 26, Voice spread 13
)",
R"(Repeater
Nine shots a second for as long as you hold on, and brass on the floor. Try Rate and Brass.
gun, machine gun, automatic, loop
main -0.2
layer Shot: Legion / Snare drum, Noise 85, Shell 25, Decay 30, mix 0, level -7.1, octave -1, drive 10, amp 0.001 1 100 0.08, velocity 80
layer Body: Legion / Bass drum, Attack 85, Brightness 60, Decay 25, mix 0, level -7.3, octave -2, amp 0.001 1 100 0.1, velocity 80
layer Bolt: Iron / Plate / Steel / Stick / Rings on, Hardness 90, Contact 0.3, Decay 0.08, Damping 45, mix 0, level 2.0, octave 1, amp 0.001 1 100 0.06
layer Brass: Iron / Bar / Bronze / Stick / Rings on, Hardness 90, Contact 0.2, Decay 0.35, Damping 15, mix -7, level -9.6, octave 2, amp 0.001 1 100 0.5, pan 55, to effects
layer Clock: Idol, amp 0 0.108 0 0.01, loop, mute
layer Eject: Idol, delay 0.23, amp 0 0.151 0 0.01, loop, mute
tie Clock > Shot strike 90, own 0, threshold -34, hold 40, before 5
tie Clock > Body strike 90, own 0, threshold -34, hold 40, before 5
tie Shot > Bolt strike 85, own 0, threshold -34, hold 60, delay 45, before 8
tie Eject > Brass strike 85, own 0, threshold -34, hold 40, before 5
random 1: rate 9.3
route random 1 > Brass.Size 50, both
route random 1 > Shot.fine 60, both
route random 1 > Brass.pan 40, both
filter 1: OTA low-pass 12, cutoff 7000, reso 10, drive 14, character 40
fx Drive: Hard clip, amount 10
fx Delay: Dark, ms, 1 time 0.14, 1 level 80, 2 time 0.31, 2 level 60, 1 pan -60, 2 pan 60, feedback 15, high cut 2500, mix 14
fx Reverb: Hall, size 50, decay 1.1, mix 12
hold 1.6
macro Rate: Clock.decay to 0.06
macro Brass: Brass.level by 14, Brass.Decay to 1
macro Bolt: Bolt.level by 12, Body.level by -6, Bolt.Decay to 0.3
macro Heavy: Body.level by 5, Body.octave to -3, Shot.octave to -2, Clock.decay to 0.17
macro Small: Shot.octave to 1, Body.level by -12, Bolt.octave to 2
macro Distant: f1.cutoff to 500, Brass.level by -30, Reverb.mix to 45
macro Street: Delay.mix to 55, Delay.feedback to 50
macro Torn: Drive.amount to 34, Drive.output to -8
random 2: rate 5.00, smooth 66, seed 499
route random 2 > f1.cutoff 7, both
route random 2 > Body.fine -7, both
route random 2 > Brass.level 4, both
set Drift 12, Analog 30, Voice spread 17
)",
R"(Bone Launcher
Something under pressure spits a rib across the room. Try Wet, and chords for a volley.
organic, launcher, wet, monster
main 8.0 5.0
layer Gulp: Legion / Two-tone FM, Ratio 25, Depth 60, Feedback 60, mix -3, level -7.4, octave -2, amp 0.01 0.14 0 0.05
layer Spit: Breath / Lips, Pressure 6, Hiss 60, Buzz 70, Growl 50, mix -2, level 0.9, octave -1, delay 0.12, amp 0.002 0.12 0 0.08
layer Slime: Legion / Droplets, Scatter 85, Density 75, Chord 25, mix -6, level -8.9, delay 0.12, amp 0.01 0.5 0 0.3
layer Rib: Iron / Bar / Bone / Hammer / Rings on, Hardness 80, Contact 0.4, Decay 0.35, Damping 30, mix -6, level 2.0, octave 1, amp 0.001 1 100 0.3, to effects
layer Rattle: Iron / Bar / Bone / Stick / Rings on, Hardness 65, Decay 0.12, Damping 45, Size 5, mix -8, level 6.0, octave 1, amp 0.001 1 100 0.2, to effects
layer Hit: Idol, Shape 1 3, Level 1 100, delay 0.4, amp 0 0.02 0 0.02, mute
layer Roll: Idol, delay 0.52, amp 0 0.07 0 0.01, loop, mute
tie Hit > Rib strike 100, own 0, threshold -34, before 6
tie Roll > Rattle strike 80, own 0, threshold -34, hold 30, before 5
tie Gulp > Spit vocode 55, bands 16
tie Slime > Spit ring 40, bias 50
random 1: rate 14
route random 1 > Rattle.Size 45, both
route lane 1 > Roll.decay to 0.18
route lane 2 > Rattle.level -90
route lane 1 > Rib.pan to 50
route lane 1 > Rattle.pan to 70
filter 1: Growl, cutoff 600, reso 40, character 35, mix 55
fx Compressor: threshold -26, ratio 3, attack 1, release 90, makeup 4
fx Reverb: Room, size 24, decay 0.9, mix 14
gesture 1.1: once, key C3, pitch 0:-4 0.1:7 0.3:-6 1:-6, lane 1 0:0 0.35:0.3 1:1, lane 2 0:0 0.45:0 0.95:0.8 1:1
macro Wet: Slime.level by 8, Slime.decay to 1.2
macro Gulp: Gulp.level by 7, Gulp.decay to 0.22
macro Bone: Rib.level by 12, Rib.Decay to 2, Rib.Damping to 10, Spit.level by -8
macro Rattle: Rattle.level by 11, Rattle.Decay to 0.5, Spit.level by -5
macro Behemoth: Gulp.octave to -4, Spit.octave to -2, Rib.octave to -1, Rattle.octave to 0
macro Mouth: f1.mix to 100, f1.reso to 85
macro Pit: Reverb.mix to 60, Reverb.size to 70, Reverb.decay to 5
macro Dry fire: Rib.level by -30, Rattle.level by -30
random 2: rate 5.75, smooth 40, seed 577
route random 2 > f1.cutoff 5, both
route random 2 > Gulp.fine 9, both
route random 2 > Spit.fine -7, both
fx Drive: Tape, amount 4, bias 22
set Drift 13, Analog 26, Voice spread 11
)",
R"(Rail Slug
Capacitors sing, then a metre of metal is simply somewhere else. Try Charge and Crack.
railgun, electric, sci-fi, huge
main -3.8
layer Coils: Codex / Chirp / then FM / FM ratio 3, Frame 45, mix -4, level -3.3, octave -1, amp 0.02 0.75 60 0.05
layer Hum: Idol / Ring, Shape 1 2, Level 1 70, Shape 2 3, Level 2 50, Tune 2 7, mix -6, level -1.4, octave -2, amp 0.02 0.75 60 0.05
layer Crack: Flame / Algorithm 0 / Waves Square Sine Pulse Saw, Level 1 100, Level 2 100, Level 3 90, Ratio 2 6.3, Ratio 3 13.1, Depth 100, mix 0, level 2.0, octave 2, delay 0.66, amp 0 0.07 0 0.05, to effects
layer Slam: Legion / Bass drum, Attack 90, Brightness 60, Decay 70, mix 3, level -5.1, octave -2, amp 0.001 1 100 0.6, to effects
layer Rail: Iron / Plate / Steel / Hammer / Rings on, Hardness 90, Contact 0.2, Decay 1.4, Damping 15, mix -5, level -9.5, amp 0.001 1 100 0.8, to effects
layer Fire: Idol, Shape 1 3, Level 1 100, delay 0.66, amp 0 0.02 0 0.02, mute
tie Fire > Slam strike 100, own 0, threshold -34, hold 100, before 6
tie Fire > Rail strike 100, own 0, threshold -34, hold 100, before 6
tie Hum > Coils fm 45, range 5
tie Crack > Rail excite 60, own 100
tie Coils > Hum ring 50, bias 40
env 2: attack 0.65, decay 0.05, sustain 0
route env 2 > Coils.Frame to 120
route env 2 > f1.cutoff to 9000
filter 1: Ladder band-pass, cutoff 500, reso 30, character 30, drive 5
fx Drive: Soft clip, amount 10
fx Delay: Dark, ms, 1 time 0.45, 1 level 70, 2 time 0.8, 2 level 50, 1 pan 60, 2 pan -60, feedback 25, mix 14
fx Afterimage: fade 2.2, smear 35, focus -36, bend -25, mix 22
fx Reverb: Cave, size 75, decay 2.8, mix 18
gesture 1.8: once, key C3, pitch 0:-12 0.35:12:0.5 0.38:0 0.5:0 1:-3, level 0:0.3 0.35:0.8:0.4 0.37:1 1:1
macro Charge: Coils.level by 10, Hum.level by 6
macro Crack: Crack.level by 7, Crack.decay to 0.25
macro Rail: Rail.level by 11, Rail.Decay to 5
macro Mass: Slam.level by 3, Slam.octave to -3
macro Trail: Afterimage.mix to 90, Afterimage.fade to 9
macro Canyon: Reverb.mix to 60, Reverb.decay to 9
macro Overload: Drive.amount to 36, Drive.output to -8
macro Misfire: Slam.level by -40, Crack.level by -30, Rail.level by -20
random 2: rate 4.50, smooth 60, seed 741
route random 2 > f1.cutoff 6, both
route random 2 > Coils.fine 9, both
route random 2 > Hum.fine -7, both
route random 2 > Rail.level 5, both
route velocity > f1.cutoff 24
set Drift 10, Analog 23, Voice spread 14
)",
R"(Chain Flail
The chain gathers, the head lands, the chain follows. Try Chain, Head and the low octave.
flail, chain, mace, medieval
main 5.9
layer Links: Iron / Bar / Steel / Stick / Rings on, Hardness 75, Contact 0.3, Decay 0.2, Damping 25, mix -3, level -3.8, octave 1, amp 0.001 1 100 0.2
layer Clock: Idol, amp 0 0.09 0 0.01, loop, mute
layer Swing: Legion / Tuned noise, Filter 45, Clock 70, Resonance 40, mix -6, level -8.2, amp 0.01 1 100 0.2
layer Head: Iron / Drum / Armour / Hammer / Rings on, Hardness 70, Contact 0.6, Decay 0.45, Damping 30, Size -8, mix 2, level 2.0, octave -1, amp 0.001 1 100 0.5
layer Plate: Legion / Scrap metal, Object 45, Hardness 60, Damping 50, mix -6, level -4.1, amp 0.001 1 100 0.4
layer Hit: Idol, Shape 1 3, Level 1 100, delay 0.42, amp 0 0.02 0 0.02, mute
tie Clock > Links strike 75, own 0, threshold -34, hold 25, before 5
tie Hit > Head strike 100, own 0, threshold -34, before 6
tie Head > Plate strike 90, own 0, threshold -34, hold 300, before 8
tie Links > Swing ring 35, bias 60
tie Head > Links excite 45, own 100
random 1: rate 11
route random 1 > Links.Size 45, both
route random 1 > Links.pan 50, both
route lane 1 > Clock.decay to 0.03
route lane 2 > Swing.level -80
route lane 2 > Links.level -45
filter 1: Comb plus, cutoff 340, reso 30, character 20, mix 30
fx Transient: attack 3
fx Drive: Transformer, amount 9
fx Reverb: Room, size 30, decay 1, mix 14
gesture 1: once, key C3, pitch 0:-6 0.38:6 0.45:0 1:-4, lane 1 0:0 0.4:1 0.5:0.6 1:0.1, lane 2 0:0.7 0.4:0 0.44:0.2 0.5:1 0.51:0.5 1:1
macro Chain: Links.level by 9
macro Swing: Swing.level by 13
macro Head: Head.level by 4, Head.Size to -18, Head.Decay to 1.2
macro Armour: Plate.level by 12, Plate.Damping to 15
macro Fast: Clock.decay to 0.04, Links.Decay to 0.05
macro Comb: f1.mix to 90, f1.reso to 85
macro Hall: Reverb.mix to 60, Reverb.size to 65, Reverb.decay to 5
macro Giant: Links.octave to -1, Head.octave to -2, Swing.octave to -1, Plate.octave to -1
random 2: rate 5.50, smooth 61, seed 625
route random 2 > f1.cutoff 6, both
route random 2 > Links.fine 6, both
route random 2 > Swing.fine -8, both
route random 2 > Plate.level 3, both
set Drift 14, Analog 26, Voice spread 16
)",
R"(Hex Bolt
A curse leaves the hand, crosses the room and arrives. Try Word, and long lengths.
spell, curse, projectile, dark
main 8.0 3.0
layer Word: Choir / Bass / Breath / from I / to O, Count 2, Tension 70, Air 60, Throat -6, mix -10, level -6.0, drive 10, octave -1, amp 0.005 0.2 0 0.15
layer Bolt: Legion / Wave map, Bank 60, Row 35, Column 40, mix -2, level 2.0, octave -1, amp 0.01 1 100 0.1
layer Hiss: Legion / Tuned noise, Filter 55, Clock 75, Resonance 60, mix -5, level -18.8, octave 1, amp 0.01 1 100 0.1
layer Burst: Idol, Level 1 0, Noise 100, Colour 0.6, mix 0, level -16.7, delay 0.62, amp 0 0.35 0 0.3
layer Bell: Iron / Bell / Bronze / Hammer / Rings on, Hardness 60, Decay 1.6, Damping 25, Stretch -20, mix -2, level -18.4, octave -1, amp 0.001 1 100 0.9, to effects
layer Hit: Idol, Shape 1 3, Level 1 100, delay 0.62, amp 0 0.02 0 0.02, mute
tie Hit > Bell strike 100, own 0, threshold -34, before 6
tie Bolt > Hiss vocode 60, bands 26
tie Word > Bolt ring 60, bias 30, release 300
tie Bell > Burst vocode 65, bands 24, formant -4
lfo 1: Saw, rate 14
route lfo 1 > Bolt.level -20
route lane 1 > Bolt.Row to 95
route lane 1 > Bolt.pan to 80
route lane 1 > Hiss.pan to 80
route lane 1 > Burst.pan to 40
route lane 2 > Bolt.level -80
route lane 2 > Hiss.level -80
filter 1: Whisper, cutoff 1100, reso 35, character 40, mix 40
fx Chorus: Ensemble, voices 4, rate 0.4, depth 6, mix 25
fx Afterimage: fade 2.5, smear 55, focus -40, bend -40, mix 25
fx Reverb: Cave, size 50, decay 3, mix 20
gesture 1.3: once, key C3, pitch 0:0 0.12:-5 0.15:0 0.45:9:0.4 0.5:-7 1:-9, lane 1 0:0 0.15:0 0.48:1 1:1, lane 2 0:1 0.08:0.6 0.14:0 0.46:0 0.49:1 1:1
fx Compressor: threshold -28, ratio 3, attack 8, release 150, makeup 8
macro Word: Word.level by 10, Word.decay to 0.35
macro Bell: Bell.level by 8, Bell.Decay to 5
macro Bolt: Bolt.level by 9, lfo 1.rate to 32
macro Venom: Hiss.level by 11
macro Blast: Burst.level by 7, Burst.decay to 1
macro Demon: Word.octave to -2, Bolt.octave to -3, Bell.octave to -2
macro Echo: Afterimage.mix to 90, Afterimage.fade to 10
macro Ward: Burst.level by -30, Bell.Stretch to 40, Bell.octave to 1
random 2: rate 5.50, smooth 57, seed 587
route random 2 > f1.cutoff 7, both
route random 2 > Word.fine 6, both
route random 2 > Bolt.fine -5, both
route random 2 > Bell.level 5, both
set Drift 16, Analog 23, Voice spread 10
)",
R"(Scrap Mine
Three polite beeps, then the shed comes down. Try Metal, and move the length for a longer fuse.
mine, explosion, beep, trap
main -1.6
layer Beep: Legion / Chip, Chord 0, Inversion 0, Width 20, mix -1, level 2.0, octave 2,  amp 0.001 1 100 0.01

layer Blast: Idol, Level 1 0, Noise 100, Colour 0.1, velocity 100, mix 3, level -2.3, delay 0.7, amp 0.002 1.1 0 0.5, drive 12
layer Sub: Legion / Folded sine, Fold 25, Curve 20, velocity 100, mix 0, level -2.9, octave -3, delay 0.7, amp 0.001 0.8 0 0.3, to effects
layer Metal: Iron / Plate / Steel / Hammer / Rings on, Hardness 85, Decay 0.4, Noise 60, Damping 25, mix -2, level -6.0, amp 0.001 1 100 0.5
layer Rain: Legion / Droplets, Scatter 100, Density 55, Chord 100, delay 0.75, amp 0.1 1.6 0 0.4, mute
layer Hot: Legion / Sparks, Scatter 95, Density 80, Filter 95, drive 20, octave 3, mix -8, level -5.0, delay 0.7, amp 0.02 1.4 0 0.5
route lane 3 > Beep.level -90
tie Rain > Metal strike 90, own 0, threshold -40, hold 30, before 14
tie Sub > Blast ring 60, bias 40
tie Blast > Metal excite 55, own 100
random 1: rate 19
route random 1 > Metal.Size 45, both
route random 1 > Metal.pan 60, both
env 2: attack 0, delay 0.7, decay 0.5, sustain 0
route env 2 > Sub.semitone 14
route env 2 > f1.cutoff to 9000
filter 1: Ladder low-pass 12, cutoff 900, reso 10, drive 8
fx Drive: Tube, amount 6
fx Compressor: threshold -16, ratio 2, attack 15, release 150, makeup 3
fx Reverb: Hall, size 65, decay 2, mix 16
gesture 2.4: once, key C3, lane 3 0:0 0.025:0 0.027:1 0.083:1 0.085:0 0.108:0 0.11:1 0.167:1 0.169:0 0.192:0 0.194:1 1:1
macro Metal: Metal.level by 9, Rain.Density to 80
macro Beep: Beep.level by 14, Beep.octave to 3, Blast.level by -5
macro Sub: Sub.level by 8, Sub.Fold to 100, Blast.level by -4
macro Fire: Hot.level by 14, Hot.decay to 3, Blast.level by -7
macro Muffled: f1.cutoff to 60, f1.reso to 40, Hot.level by -30
macro Yard: Reverb.mix to 60, Reverb.decay to 7
macro Grit: Drive.amount to 36, Drive.output to -8
macro Tins: Metal.octave to 2, Metal.Damping to 5
random 2: rate 4.25, smooth 43, seed 485
route random 2 > f1.cutoff 5, both
route random 2 > Beep.fine 9, both
route random 2 > Blast.fine -7, both
route random 2 > Hot.level 5, both
set Drift 13, Analog 29, Voice spread 15
)",
R"(Venom Dart
A breath, a tick, and a small wet sting. Quiet on purpose; try Poison and Pipe.
blowgun, dart, stealth, small
main 8.0 1.6
layer Puff: Breath / Flute / Breath, Pressure 1.6, Hiss 90, Chiff 90, Bell 26, mix 0, level -7.7, amp 0.001 0.09 0 0.06
layer Tube: Legion / Struck body, Material 40, Brightness 35, Damping 80, mix -5, level -6.2, octave -1, amp 0 0.15 0 0.1
layer Flight: Legion / Tuned noise, Filter 75, Clock 80, Resonance 55, mix -5, level -18.7, octave 2, delay 0.06, amp 0.02 0.14 0 0.04
layer Sting: Iron / Drum / Skin / Stick / Rings on, Hardness 80, Contact 0.6, Decay 0.12, Size 3, mix 0, level 2.0, amp 0.001 1 100 0.15, to effects
layer Poison: Legion / Droplets, Scatter 60, Density 70, Chord 20, mix -6, level -13.3, octave 1, delay 0.24, amp 0.005 0.4 0 0.3, to effects
layer Hit: Idol, Shape 1 3, Level 1 100, delay 0.22, amp 0 0.02 0 0.02, mute
tie Hit > Sting strike 95, own 0, threshold -34, before 6
tie Puff > Tube excite 90, own 30
tie Flight > Puff ring 35, bias 60
tie Sting > Poison ring 55, bias 30, release 350
filter 1: Pipe, cutoff 480, reso 40, character 25, mix 45
route lane 1 > Flight.pan to 85
route lane 1 > Sting.pan to 60
route lane 1 > Poison.pan to 60
fx Transient: attack 4
fx Compressor: threshold -22, ratio 2, attack 2, release 70, makeup 8
fx Reverb: Room, size 14, decay 0.5, mix 12
gesture 0.45: once, key C3, pitch 0:0 0.13:4 0.45:-3 1:-5, lane 1 0:0 0.45:1 1:1
macro Poison: Poison.level by 11, Poison.decay to 1.2
macro Pipe: f1.mix to 100, f1.reso to 85, Tube.level by 12, Tube.Damping to 20
macro Flight: Flight.level by 13, Puff.level by -6
macro Sting: Sting.level by 7, Sting.Decay to 1, Sting.Damping to 5
macro Spear: Puff.octave to -1, Tube.octave to -2, Sting.Size to -12, Flight.octave to 0
macro Needle: Puff.octave to 1, Sting.Size to 16, Flight.octave to 3
macro Jungle: Reverb.mix to 60, Reverb.size to 60, Reverb.decay to 4
macro Silent: Puff.level by -12, Tube.level by -20, Flight.level by -20
random 2: rate 6.00, smooth 41, seed 951
route random 2 > f1.cutoff 7, both
route random 2 > Puff.fine 7, both
route random 2 > Tube.fine -6, both
route random 2 > Poison.level 5, both
fx Drive: Tape, amount 5, bias 29
set Drift 14, Analog 22, Voice spread 15
)",
    };
}
