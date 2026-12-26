#pragma once
// Cabal: factory presets, machines. How they are written: CabalPresets.h. They run for as long as the key is held.
namespace cnc::factory
{
    inline const char* const kMachines[] = {
R"(Sorrow Engine
A great idle engine under the floor, never quite even. Hold low keys; try Load and Knock.
engine, idle, diesel, low
main -5.0
layer Pistons: Idol, Shape 1 3, Level 1 90, Width 1 25, Noise 12, Colour 0.4, velocity 90, mix 0, level 1.1, octave -4, semitone 5, amp 0.3 1 100 0.7
layer Block: Iron / Plate / Steel / Hammer, Hardness 30, Decay 0.6, Size -14, velocity 90, mix -4, level -3.4, amp 0.2 1 100 0.6
layer Exhaust: Breath / Lips, Pressure 3.6, Bell 180, Hiss 30, Growl 40, velocity 80, mix -3, level -0.8, octave -2, amp 0.4 1 100 0.8
layer Valves: Legion / Scrap metal, Object 70, Hardness 60, Damping 75, mix 0, level 2.0, amp 0.3 1 100 0.4
tie Pistons > Block excite 100, own 0, colour 3
tie Pistons > Exhaust vocode 90, bands 12
tie Pistons > Valves strike 70, own 0, threshold -30, hold 45, before 4
lfo 1: Drawn, rate 0.7, draw 0:0.4 0.1:0.9 0.22:0.15 0.35:0.7 0.47:0.3 0.6:1 0.73:0 0.88:0.75 1:0.4
route lfo 1 > Pistons.fine 40, both
route lfo 1 > Exhaust.level 12, both
filter 1: Ladder low-pass 12, cutoff 900, reso 15, drive 8
fx Drive: Transformer, amount 9
fx Compressor: threshold -16, ratio 2, attack 25, release 150, makeup 4
fx Reverb: Room, size 30, decay 0.9, mix 14
hold 4
macro Load: Pistons.semitone to 0, Exhaust.Growl to 100, f1.drive to 20, f1.level to -4, Bass to 60
macro Revs: Pistons.octave to -3, Exhaust.octave to -1
macro Knock: Valves.level by 14, Pistons.level by -6, Fire.level by 9, Fire.Attack to 95, Fire.Brightness to 90
macro Block: Block.level by 11, Block.Decay to 4, Block.Damping to 5, Block.Hardness to 60
macro Exhaust: Exhaust.level by 9, Exhaust.Bell to 60, Exhaust.octave to -1, Pistons.level by -6
macro Rough: lfo 1.rate to 5, Pistons.Noise to 60, Pistons.Colour to 1.5
macro Below: f1.cutoff to 140, Bass to 80
macro Hall: Reverb.mix to 60, Reverb.size to 80, Reverb.decay to 4
random 2: rate 0.69, smooth 46, seed 254
route random 2 > f1.cutoff 6, both
route random 2 > Block.fine -9, both
route random 2 > Valves.level 3, both
lfo 6: Sine, rate 0.056, phase 315
route lfo 6 > f1.cutoff 7, both
set Drift 17, Analog 30, Voice spread 8
layer Fire: Legion / Bass drum, Attack 45, Brightness 40, Decay 30, velocity 100, mix -2, level 1.3, octave -2, amp 0.001 1 100 0.3
layer Beat: Idol, amp 0 0.19 0 0.02, loop, mute
layer Underweight: Idol, Shape 1 0, Level 1 100, octave -2, level -13, amp 0.03 1 80 0.4, to direct
tie Beat > Fire strike 70, own 0, threshold -34, hold 60, before 6
random 1: rate 0.6, smooth 40, seed 17
route random 1 > Beat.decay 2.5, both
route random 1 > Fire.level 6, both
route lfo 1 > Fire.level 6, both
set Bass 35, Sub tune 40, Drop 14, Grit 45, Length 1.8, Epic 32, Scale 3
set Voices 7
set OTT 42
)",
R"(Bellows Pump
An iron lung for a cathedral: in, valve, out, valve. Hold the key; try Pace and Leak.
pump, steam, breath, rhythm
main -2.0
layer Draw: Breath / Flute / Breath, Pressure 0.6, Hiss 100, Bell 60, mix -3, level -4.6, octave -1, amp 0.1 1 100 0.4
layer Steam: Idol, Level 1 0, Noise 100, Colour 1.6, mix -2, level -3.0, amp 0.05 1 100 0.4
layer Leather: Strings / Bowed / Gut, Speed 8, Force 80, Rosin 80, Size -9, mix -9, level -7.0, octave -2, amp 0.1 1 100 0.3
layer Clock: Idol, amp 0 0.8 0 0.02, loop, mute
layer Valve: Iron / Plate / Bronze / Hammer, Hardness 60, Decay 0.4, Size -6, mix 0, level 1.6, octave -1, amp 0.001 1 100 0.3
layer Thud: Legion / Bass drum, Attack 40, Brightness 25, Decay 55, mix 0, level 2.0, octave -3, amp 0.001 1 100 0.7
tie Clock > Valve strike 85, own 0, threshold -34, hold 100, before 6
tie Clock > Thud strike 80, own 0, threshold -34, hold 100, delay 40, before 6
tie Steam > Draw vocode 45, bands 20
tie Valve > Steam ring 30, bias 65
tie Leather > Draw ring 40, bias 55
env 2: attack 0.8, decay 0.8, sustain 0, loop on
route env 2 > f1.cutoff to 3200
route env 2 > Leather.fine to 100
route env 2 > Steam.level 14
filter 1: OTA band-pass, cutoff 520, reso 20, character 25
fx EQ: Low shelf 90 3 0.7, Bell 3200 2 1
fx Reverb: Hall, size 45, decay 1.8, mix 18
hold 4
macro Pace: Clock.decay to 0.38, env 2.attack to 0.38, env 2.decay to 0.38
macro Leak: Steam.level by 9, Steam.Colour to 2.6
macro Valve: Valve.level by 14, Valve.Decay to 2.5, Valve.Damping to 0, Valve.Size to 4
macro Leather: Leather.level by 20, Leather.Force to 100, Lung.level by -8
macro Heavy: Thud.level by 8, Valve.level by 5, Steam.level by -4, Valve.Size to -20, Bass to 80
macro Whistle: Draw.level by 9, Draw.Hiss to 20, f1.reso to 75
macro Nave: Reverb.mix to 60, Reverb.decay to 7
macro Soft: Valve.level by -24, Thud.level by -24, Steam.level by -10
random 2: rate 0.66, smooth 48, seed 957
route random 2 > f1.cutoff 6, both
route random 2 > Draw.fine 9, both
route random 2 > Steam.fine -7, both
route random 2 > Thud.level 5, both
lfo 6: Sine, rate 0.071, phase 210
route lfo 6 > f1.cutoff 6, both
set Drift 14, Analog 30, Voice spread 11
layer Lung: Idol, Shape 1 2, Level 1 80, Sub 30, Noise 8, Colour 0.5, Drift 8, octave -3, drive 5, mix -6, level -4.1, amp 0.4 1 100 1
layer Underweight: Idol, Shape 1 0, Level 1 100, octave -2, level -13, amp 0.03 1 80 0.4, to direct
route env 2 > Lung.level 16
route random 2 > Clock.decay 1.5, both
set Bass 30, Punch 75, Length 1.2, Drop 12, Epic 36, Scale 4
set Voices 8
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Drive: Tape, amount 4
fx Delay: Stones: Pinball Crypt, mix 10
set OTT 42
)",
R"(Clock of Teeth
Small gears made of something that was alive. Hold the key; each key is another size of clock.
clock, gears, tick, bone
main 7.1
layer Tick: Iron / Bar / Bone / Stick / Rings on, Hardness 70, Contact 1.2, Decay 0.25, Damping 30, velocity 100, mix 0, level 2.0, octave 1, amp 0.001 1 100 0.1, pan -25
layer Tock: Iron / Bar / Wood / Mallet / Rings on, Hardness 60, Decay 0.3, Damping 30, Size -5, velocity 100, mix 0, level -0.5, amp 0.001 1 100 0.1, pan 25
layer One: Idol, amp 0 0.5 0 0.02, loop, mute
layer Two: Idol, delay 0.25, amp 0 0.5 0 0.02, loop, mute
layer Gears: Legion / Shakers, Object 100, Shake 50, Decay 50, mix -4, level -4.9, amp 0.05 1 100 0.1
layer Spring: Strings / Plucked / Wire / Ring, Force 30, Decay 2, Stiffness 60, Buzz 50, mix -8, level -15.1, octave -1, amp 0.01 1 100 0.4
layer Fast: Idol, amp 0 0.0625 0 0.01, loop, mute
tie One > Tick strike 90, own 0, threshold -34, before 6
tie Two > Tock strike 90, own 0, threshold -34, before 6
tie Fast > Gears strike 60, own 0, threshold -34, hold 30, before 8
tie One > Spring strike 50, own 0, threshold -34, before 6
tie Tick > Spring excite 40, own 100
filter 1: Struck body, cutoff 420, reso 35, character 40, mix 35
fx Compressor: threshold -26, ratio 3, attack 2, release 80, makeup 6
fx Reverb: Room, size 9, decay 0.4, mix 12
hold 4
macro Hurry: One.decay to 0.25, Two.decay to 0.25
macro Gears: Gears.level by 11, Fast.decay to 0.04
macro Spring: Spring.level by 12
macro Case: f1.mix to 100, f1.reso to 75
macro Tower: Tick.octave to -1, Tock.octave to -2, Tick.Decay to 1.5, Tock.Decay to 1.5, Bass to 35, Epic to 45
macro Watch: Tick.octave to 3, Tock.octave to 2, Gears.octave to 1
macro Vault: Reverb.mix to 60, Reverb.size to 50, Reverb.decay to 4
macro Limp: Two.delay to 0.33, Tock.fine to -100
random 2: rate 0.72, smooth 41, seed 645
route random 2 > f1.cutoff 7, both
route random 2 > Tick.fine 9, both
route random 2 > Tock.fine -7, both
route random 2 > Spring.level 5, both
lfo 6: Sine, rate 0.066, phase 315
route lfo 6 > f1.cutoff 7, both
set Drift 12, Analog 35, Voice spread 13
layer Pendulum: Legion / Hand drum, Skin 20, Hit 35, Damping 45, velocity 100, mix -3, level -5.3, octave -2, amp 0.001 1 100 0.5
tie One > Pendulum strike 75, own 0, threshold -34, before 6
random 1: rate 0.4, smooth 60, seed 23
route random 1 > Gears.level 12, both
route random 1 > Tick.Size 4, both
route random 1 > Spring.Buzz 25, both
route velocity > Tick.Hardness 30
set Epic 32, Scale 2
set Voices 8
fx Drive: Tape, amount 4
set Bass 28, OTT 42
)",
R"(Lift Shaft
A cage goes up through an old house. The key is the motor; let go and it stops.
motor, elevator, hum, cage
main -2.1
layer Motor: Legion / Saw crowd, Scatter 10, Density 70, Overlap 70, mix -2, level 0.0, octave -2, amp 0.25 1 100 0.5
layer Hum: Flame / Algorithm 4 / Waves Sine Triangle Sine Sine, Level 1 100, Level 2 70, Ratio 2 3, Level 3 50, Ratio 3 2, Level 4 40, Ratio 4 6.02, Depth 45, mix 0, level 2.0, octave -2, amp 0.3 1 100 0.5
layer Cable: Strings / Bowed / Steel, Speed 14, Force 65, Rosin 70, mix -6, level -4.0, octave 1, amp 0.5 1 100 0.5
layer Clock: Idol, amp 0 1.1 0 0.02, loop, mute
layer Floor: Iron / Plate / Steel / Hammer / Rings on, Hardness 45, Decay 1.2, Size -12, mix 0, level 1.9, octave -1, amp 0.001 1 100 0.6
layer Rattle: Legion / Scrap metal, Object 25, Hardness 45, Damping 60, mix -4, level -2.0, amp 0.2 1 100 0.3
tie Motor > Hum fm 40, range 3
tie Clock > Floor strike 80, own 0, threshold -34, hold 100, before 6
tie Floor > Rattle strike 85, own 0, threshold -36, hold 60, before 8
tie Motor > Cable excite 60, own 60
gesture 1.6: hold, key C3, pitch 0:-14 0.3:-3:0.4 0.5:0 1:0, level 0:0.4 0.4:1 1:1
filter 1: Pipe, cutoff 210, reso 30, character 40, mix 40
fx Chorus: Ensemble, voices 3, rate 0.3, depth 4, mix 25
fx Reverb: Cave, size 35, decay 1.8, high decay 0.35, mix 18
hold 4
macro Cable: Cable.level by 12
macro Cage: Rattle.level by 18, Rattle.octave to 1, Rattle.Damping to 10, Motor.level by -7
macro Floors: Clock.decay to 0.45, Floor.level by 4
macro Express: Motor.semitone to 7, Hum.semitone to 7
macro Goods: Motor.octave to -3, Hum.octave to -3, Floor.Size to -18, Bass to 75
macro Shaft: f1.mix to 100, f1.reso to 75
macro Far below: Motor.High cut to 400, Hum.Depth to 5, Rattle.level by -20, Reverb.mix to 55, Cable.level by -20, Epic to 75
macro Failing: Motor.Scatter to 90, Motor>Hum.amount to 100, Motor>Hum.range to 12
random 2: rate 0.69, smooth 64, seed 183
route random 2 > f1.cutoff 7, both
route random 2 > Motor.fine 8, both
route random 2 > Hum.fine -6, both
route random 2 > Rattle.level 5, both
lfo 6: Sine, rate 0.066, phase 1
route lfo 6 > f1.cutoff 5, both
set Drift 16, Analog 32, Voice spread 17
layer Weight: Legion / Bass drum, Attack 30, Brightness 25, Decay 45, mix -2, level 0.0, octave -3, amp 0.001 1 100 0.6
layer Underweight: Idol, Shape 1 0, Level 1 100, octave -2, level -13, amp 0.03 1 80 0.4, to direct
tie Clock > Weight strike 80, own 0, threshold -34, hold 100, delay 35, before 6
route random 2 > Clock.decay 1.5, both
set Bass 40, Drop 20, Length 1.4, Punch 70, Epic 36, Scale 3
set Voices 6
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Drive: Tape, amount 4
set OTT 42
)",
R"(Coil Reactor
A caged lightning that hums between strikes. Hold the key; try Arc and Unstable.
electric, energy, tesla, sci-fi
main -1.9
layer Coil: Codex / Tangled Ring / then Fold, Frame 30, Fold 25, mix 0, level 2.0, octave -2, amp 0.15 1 100 0.5
layer Mains: Idol / Ring, Shape 1 3, Level 1 80, Shape 2 2, Level 2 40, Tune 2 12, mix -4, level -1.9, octave -2, amp 0.1 1 100 0.5
layer Arc: Legion / Zaps, Circuit 75, Dive 45, Tail 40, mix -4, level -2.2, amp 0.001 1 100 0.3
layer Spit: Legion / Sparks, Scatter 95, Density 80, Filter 90, drive 22, octave 3, mix -3, level -0.8, amp 0.05 1 100 0.3
layer Clock: Idol, amp 0 0.37 0 0.02, loop, mute
tie Clock > Arc strike 90, own 0, threshold -34, hold 60, before 6
tie Spit > Coil fm 70, range 12
tie Arc > Mains ring 75, bias 25, release 90
tie Mains > Spit ring 80, bias 20
lfo 1: Drawn, rate 0.9, draw 0:0.4 0.1:0.9 0.22:0.15 0.35:0.7 0.47:0.3 0.6:1 0.73:0 0.88:0.75 1:0.4
lfo 2: Square, rate 25, smooth 10
route lfo 1 > Clock.decay 40, both
route lfo 1 > Coil.Frame 40, both
route lfo 1 > Arc.pan 80, both
route lfo 2 > Coil.level -14
filter 1: Comb plus, cutoff 110, reso 45, character 40, mix 45
fx Drive: Hard clip, amount 8, mix 70
fx Delay: Crushed, ms, 1 time 0.12, 1 level 60, 2 time 0.2, 2 level 45, 1 pan -70, 2 pan 70, feedback 25, mix 12
fx Reverb: Cave, size 30, decay 1.3, mix 14
hold 4
macro Arc: Arc.level by 11, Thunder.level by 5, Bass to 70
macro Unstable: lfo 1.rate to 5, Clock.decay to 0.15, Coil.Fold to 90
macro Coil: Coil.level by 6, Coil.octave to -1
macro Crackle: Spit.level by 14, Coil.level by -8, Mains>Spit.amount to 0
macro Mains: Mains.level by 9, Coil.level by -12
macro Tube: f1.mix to 100, f1.reso to 90
macro Chamber: Reverb.mix to 60, Reverb.decay to 6
macro Contained: Coil.High cut to 300, Spit.level by -24, Arc.High cut to 600, f1.mix to 0, Epic to 0
random 2: rate 0.69, smooth 51, seed 168
route random 2 > f1.cutoff 5, both
route random 2 > Coil.fine 6, both
route random 2 > Mains.fine -5, both
route random 2 > Spit.level 3, both
lfo 6: Sine, rate 0.061, phase 334
route lfo 6 > f1.cutoff 5, both
set Drift 17, Analog 36, Voice spread 8
layer Core: Idol, Shape 1 0, Level 1 100, Shape 2 2, Level 2 35, Tune 2 0.07, Noise 4, Drift 8, drive 9, octave -3, mix -2, level -0.4, amp 0.2 1 100 0.6
layer Thunder: Legion / Bass drum, Attack 70, Brightness 40, Decay 45, velocity 100, mix -1, level 0.9, octave -2, amp 0.001 1 100 0.5
layer Underweight: Idol, Shape 1 0, Level 1 100, octave -2, level -13, amp 0.03 1 80 0.4, to direct
tie Clock > Thunder strike 90, own 0, threshold -34, hold 60, before 6
route lfo 1 > Core.level 10, both
set Bass 40, Drop 24, Length 1.2, Epic 41, Scale 3
set Voices 8
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set OTT 42
)",
R"(Night Press
A printing press three rooms away, or in this one. Try Room and the four-stroke Beat.
press, factory, rhythm, industrial
main 1.1
layer Stamp: Iron / Plate / Steel / Hammer, Hardness 50, Decay 0.5, Damping 40, Size -10, velocity 100, mix 0, level 0.2, amp 0.001 1 100 0.2
layer Bed: Legion / Bass drum, Attack 55, Brightness 40, Decay 30, velocity 100, mix -1, level 2.0, octave -2, amp 0.001 1 100 0.2
layer Paper: Legion / Snare drum, Noise 95, Shell 20, Decay 25, mix -5, level -3.6, octave 1, amp 0.001 1 100 0.1
layer Wheel: Legion / Tuned noise, Filter 40, Clock 55, Resonance 45, mix -8, level -6.7, amp 0.2 1 100 0.3
layer Stroke: Idol, amp 0 0.48 0 0.02, loop, mute
layer Sheet: Idol, delay 0.16, amp 0 0.24 0 0.02, loop, mute
tie Stroke > Stamp strike 90, own 0, threshold -34, hold 90, before 6
tie Stroke > Bed strike 90, own 0, threshold -34, hold 90, before 6
tie Sheet > Paper strike 75, own 0, threshold -34, hold 60, before 6
tie Stamp > Wheel duck 45, threshold -20, slope 4, release 90
tie Wheel > Stamp ring 25, bias 75
lfo 1: Sine, rate 2.083
route lfo 1 > Wheel.fine 100, both
route lfo 1 > Wheel.Filter 25, both
filter 1: Ladder band-pass, cutoff 700, reso 10, character 20, mix 40
fx Transient: attack 4
fx Drive: Diode, amount 7, mix 60
fx Reverb: Room, size 40, decay 1.1, mix 18
hold 4
macro Beat: Stroke.decay to 0.24, Sheet.decay to 0.12
macro Paper: Paper.level by 9
macro Wheel: Wheel.level by 11
macro Weight: Bed.level by 5, Floor.level by 5, Stamp.Size to -20, Bass to 70
macro Room: Reverb.mix to 65, Reverb.decay to 3.5
macro Next door: Stamp.Hardness to 5, Stamp.level by -8, Paper.High cut to 600, Wheel.High cut to 400
macro Tin: Stamp.Size to 8, Stamp.Damping to 5, Bed.level by -12
macro Crunch: Drive.amount to 32, Drive.output to -8, Drive.mix to 100
random 2: rate 0.51, smooth 64, seed 158
route random 2 > f1.cutoff 7, both
route random 2 > Stamp.fine 6, both
route random 2 > Bed.fine -5, both
route random 2 > Wheel.level 4, both
lfo 6: Sine, rate 0.066, phase 158
route lfo 6 > f1.cutoff 5, both
set Drift 14, Analog 28, Voice spread 11
layer Floor: Legion / Bass drum, Attack 25, Brightness 15, Decay 40, velocity 100, mix -1, level 0.0, octave -3, amp 0.001 1 100 0.4
layer Underweight: Idol, Shape 1 0, Level 1 100, octave -2, level -13, amp 0.03 1 80 0.4, to direct
tie Stroke > Floor strike 90, own 0, threshold -34, hold 90, before 6
route velocity > Stamp.Hardness 40
route velocity > f1.cutoff 20
route random 2 > Stroke.decay 1.2, both
set Bass 30, Punch 80, Length 0.7, Drop 14, Epic 32, Scale 2.5
set Voices 5
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set OTT 42
)",
R"(Data Crypt
Old drives count something you should not have asked. Hold the key; try Seek and Core.
computer, disk, data, retro
main 0.3
layer Seek: Legion / Chip, Chord 45, Inversion 40, Width 30, mix -4, level -3.5, octave 1, amp 0.001 1 100 0.05
layer Head: Iron / Bar / Steel / Stick / Rings on, Hardness 75, Contact 0.6, Decay 0.12, Damping 45, mix -2, level 2.0, octave 1, amp 0.001 1 100 0.05
layer Motor: Codex / Walsh Rows / Spectral, Frame 60, Spread 4, mix 0, level 1.5, octave -1, amp 0.4 1 100 0.5
layer Fan: Idol, Level 1 0, Noise 100, Colour 0.8, mix -5, level -6.7, amp 0.5 1 100 0.5
layer Clock: Idol, amp 0 0.0625 0 0.01, loop, mute
tie Clock > Head strike 85, own 0, threshold -34, hold 30, before 5
tie Head > Seek ring 90, dry 0, release 60
tie Motor > Fan ring 75, bias 15
steps 1: rate 1/16, count 13, values 0 0.6 0.2 1 0.1 0.8 0.4 0 0 0.9 0.3 0.7 0.5
steps 2: rate 1/16, count 9, values 1 1 0 1 0 0 1 1 0, smooth 5
route steps 1 > Seek.semitone 24
route steps 1 > Head.Size 20
route steps 2 > Head.level -60
route steps 1 > Seek.pan 60, both
filter 1: State notch, cutoff 1500, reso 40, character 30, mix 70
route steps 1 > f1.cutoff 25
fx EQ: High shelf 5000 3 0.7, Low cut 60 0 0.7
fx Chorus: Comb, voices 1, rate 0.1, depth 1, delay 5, feedback 40, mix 20
fx Reverb: Plate, size 10, decay 0.7, mix 10
hold 4
macro Seek: Seek.level by 11
macro Head: Head.level by 16, Head.Decay to 1.2, Head.Damping to 10, Seek.level by -6
macro Core: Motor.level by 6, Motor.octave to -3, Spindle.level by 6, Bass to 65
macro Overheat: Fan.level by 11, Fan.Colour to 1.8
macro Fast: Clock.decay to 0.03, Motor.semitone to 7
macro Rack: Chorus.mix to 80, Chorus.feedback to 85
macro Vault: Reverb.mix to 60, Reverb.decay to 6
macro Asleep: Head.level by -24, Seek.level by -24, Motor.High cut to 600
random 2: rate 0.60, smooth 60, seed 190
route random 2 > f1.cutoff 4, both
route random 2 > Seek.fine 8, both
route random 2 > Head.fine -6, both
route random 2 > Fan.level 5, both
lfo 6: Sine, rate 0.081, phase 276
route lfo 6 > f1.cutoff 7, both
set Drift 16, Analog 33, Voice spread 18
layer Spindle: Idol, Shape 1 0, Level 1 100, Shape 2 1, Level 2 30, Tune 2 12, Noise 3, Drift 6, octave -3, semitone 7, mix -6, level -1.7, amp 0.6 1 100 0.8
layer Underweight: Idol, Shape 1 0, Level 1 100, octave -2, level -13, amp 0.03 1 80 0.4, to direct
random 1: rate 2.3, smooth 20, seed 41
route random 1 > Head.level 10, both
route random 1 > Clock.decay 1, both
set Bass 28, Length 1, Drop 12, Epic 32, Scale 3
set Voices 9
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Drive: Tape, amount 4
fx Delay: Stones: Dropped Coin, mix 10
set OTT 42
)",
R"(Drill Head
A heavy drill bites, slips and bites. The key is its speed; try Bite and Slip.
drill, tool, grind, metal
main 0.3
layer Motor: Legion / Comb saw, Resonance 40, Comb pitch 45, Source 30, velocity 100, mix -4, level -4.1, octave -1, amp 0.2 1 100 0.3
layer Gear: Legion / Pulse voice, Formant 65, Pulse 40, Clusters 55, velocity 100, mix -7, level -7.4, amp 0.2 1 100 0.3
layer Work: Iron / Plate / Steel / Stick / Rings on, Hardness 90, Decay 0.5, Noise 60, Damping 30, velocity 100, mix 2, level 2.0, amp 0.02 1 100 0.3
layer Chips: Legion / Shakers, Object 85, Shake 80, Decay 60, velocity 100, mix 0, level 0.0, amp 0.2 1 100 0.2
tie Motor > Work excite 100, own 0, colour 4
tie Gear > Motor fm 40, range 4
tie Work > Chips vocode 55, bands 24
lfo 1: Drawn, rate 0.55, draw 0:0.4 0.1:0.9 0.22:0.15 0.35:0.7 0.47:0.3 0.6:1 0.73:0 0.88:0.75 1:0.4
route lfo 1 > Motor.semitone 5, both
route lfo 1 > Gear.semitone 5, both
route lfo 1 > Work.level -22
gesture 0.9: hold, key C3, pitch 0:-16 0.5:2:0.4 0.7:0 1:-1
filter 1: State high-pass, cutoff 130, reso 10
filter 2: Phaser 4, cutoff 1100, reso 35, character 30, mix 40
route lfo 1 > f2.cutoff 15, both
fx Drive: Diode, amount 12, mix 70
fx Compressor: threshold -18, ratio 2, attack 8, release 90, makeup 4
fx Reverb: Room, size 18, decay 0.7, mix 12
hold 4
macro Bite: Work.level by 12, Work.Damping to 0, Work.Decay to 4, Work.Hardness to 100, Motor.level by -8, Torque.level by -6
macro Slip: lfo 1.rate to 2.6, Work.Stretch to 40
macro Chips: Chips.level by 22, Work>Chips.amount to 0, Chips.octave to 2, Chips.Shake to 100, Motor.level by -14, Rock.level by -10, Work.level by -6
macro Bore: Motor.octave to -2, Gear.octave to -2, Work.Size to -14, Torque.level by 5, Bass to 75
macro Dentist: Motor.octave to 1, Gear.octave to 2, Work.Size to 12
macro Free run: Work.level by -40, Chips.level by -40, Rock.level by -40, Motor.semitone to 3
macro Tunnel: Reverb.mix to 60, Reverb.size to 60, Reverb.decay to 4
macro Seized: Drive.amount to 36, Drive.output to -8, f2.reso to 90
random 2: rate 0.57, smooth 44, seed 291
route random 2 > f1.cutoff 6, both
route random 2 > Motor.fine 8, both
route random 2 > Gear.fine -6, both
route random 2 > Chips.level 4, both
lfo 6: Sine, rate 0.061, phase 69
route lfo 6 > f1.cutoff 7, both
set Drift 14, Analog 27, Voice spread 15
layer Torque: Idol, Shape 1 2.6, Level 1 80, Width 1 35, Shape 2 2, Level 2 60, Tune 2 0.2, Noise 10, Colour 0.5, Drift 8, drive 12, octave -3, velocity 100, mix -3, level -3.3, amp 0.15 1 100 0.3
layer Rock: Legion / Scrap metal, Object 35, Hardness 50, Damping 35, velocity 100, mix -4, level -4.0, octave -2, amp 0.02 1 100 0.5
layer Judder: Idol, amp 0 0.11 0 0.01, loop, mute
layer Underweight: Idol, Shape 1 0, Level 1 100, octave -2, level -13, amp 0.03 1 80 0.4, to direct
tie Judder > Rock strike 65, own 0, threshold -34, hold 60, before 5
route lfo 1 > Torque.semitone 5, both
route lfo 1 > Judder.decay 3, both
random 1: rate 0.7, smooth 40, seed 57
route random 1 > Judder.decay 2, both
set Bass 30, Punch 70, Length 1, Drop 20, Epic 32, Scale 2.5
route velocity > Work.Hardness 30
route velocity > Torque.drive 30
set Voices 8
set OTT 42
)",
R"(Tide Mill
Water, a wheel, and wood that has worked for three hundred years. Hold; try Water and Creak.
water, wood, wheel, calm
main 1.0
layer Water: Legion / Shakers, Object 30, Shake 90, Decay 100, velocity 100, mix -2, level -2.6, amp 0.4 1 100 1
layer Drops: Legion / Droplets, Scatter 90, Density 85, Chord 80, velocity 100, mix -5, level -5.8, octave 1, amp 0.3 1 100 1
layer Stream: Idol, Level 1 0, Noise 100, Colour 0.9, velocity 100, mix -2, level -4.2, amp 0.5 1 100 1
layer Axle: Strings / Bowed / Gut, Speed 5, Force 85, Rosin 90, Size -10, Body mix 70, velocity 100, mix -5, level -5.6, octave -2, amp 0.2 1 100 0.5
layer Blade: Iron / Drum / Wood / Hand / Rings on, Hardness 30, Decay 0.8, Size -9, velocity 100, mix 4, level 2.0, octave -1, amp 0.001 1 100 0.4
layer Clock: Idol, amp 0 0.92 0 0.02, loop, mute
tie Clock > Blade strike 85, own 0, threshold -34, hold 90, before 6
tie Drops > Stream ring 70, bias 25, release 40
tie Clock > Axle ring 70, bias 30, release 300
tie Water > Drops excite 40
lfo 1: Sine, rate 0.27
lfo 2: Triangle, rate 1.087, phase 25
route lfo 1 > Stream.level 14, both
route lfo 2 > f1.cutoff 15, both
route lfo 2 > Axle.fine 70, both
filter 1: State low to high, cutoff 900, character 40, reso 10
fx EQ: Low cut 40 0 0.7, Bell 3500 -2 0.8
fx Reverb: Room, size 45, decay 1.2, mix 16
hold 4.5
fx Compressor: threshold -20, ratio 2, attack 5, release 120
macro Water: Water.level by 16, Drops.level by 14, Water.octave to 1, Deep.level by -6
macro Creak: Axle.level by 11
macro Flood: Stream.level by 8, Stream.Colour to 0.3, Clock.decay to 0.5
macro Wheel: Blade.level by 12, Blade.Decay to 2, Stream.level by -5, Bass to 60
macro Small: Blade.Size to 6, Axle.octave to 0, Drops.octave to 2
macro Indoors: Water.High cut to 700, Drops.High cut to 900, Stream.Colour to 0.1
macro Cavern: Reverb.mix to 60, Reverb.size to 80, Reverb.decay to 6
macro Dry: Water.level by -24, Drops.level by -24, Stream.level by -18
random 2: rate 0.48, smooth 69, seed 860
route random 2 > f1.cutoff 4, both
route random 2 > Water.fine 7, both
route random 2 > Drops.fine -8, both
route random 2 > Blade.level 4, both
lfo 6: Sine, rate 0.085, phase 216
route lfo 6 > f1.cutoff 5, both
set Drift 14, Analog 27, Voice spread 13
layer Deep: Legion / Falling grains, Scatter 40, Grains 35, Direction 50, velocity 100, mix -3, level -3.5, octave -3, amp 0.6 1 100 1.5
layer Underweight: Idol, Shape 1 0, Level 1 100, octave -2, level -13, amp 0.03 1 80 0.4, to direct
route lfo 1 > Deep.level 10, both
route random 2 > Clock.decay 1.5, both
set Bass 28, Length 1.6, Drop 10, Epic 32, Scale 4
route velocity > f1.cutoff 25
set Voices 10
fx Drive: Tape, amount 4
set OTT 42
)",
R"(Warp Spindle
A ship drive that turns space on a spindle. Hold a fifth; try Spin and Depth.
spaceship, drive, sci-fi, drone
main -3.7
layer Spindle: Flame / Algorithm 2 / Waves Sine Sine Triangle Organ, Level 1 100, Level 2 60, Ratio 2 1.01, Level 3 45, Ratio 3 3.5, Level 4 40, Ratio 4 0.5, Depth 55, velocity 100, mix 0, level 2.0, octave -2, amp 0.6 1 100 1.2
layer Field: Legion / Harmonics, Bumps 60, Harmonic 40, Width 70, velocity 100, mix -4, level -2.1, octave -1, amp 0.8 1 100 1.4
layer Ion: Idol, Level 1 0, Noise 100, Colour 1.2, mix -6, level -4.5, amp 0.8 1 100 1.2
layer Core: Legion / Wandering wave, Points 40, Height walk 30, Time walk 20, velocity 100, mix -3, level -1.1, octave -3, amp 0.5 1 100 1
tie Core > Spindle fm 45, range 6
tie Spindle > Ion vocode 80, bands 30
tie Core > Field ring 60, bias 30
lfo 1: Triangle, rate 3.4
lfo 2: Sine, rate 0.13
route lfo 1 > f1.cutoff 22, both
route lfo 1 > Spindle.Depth 18, both
route lfo 2 > Field.Harmonic 45, both
route lfo 1 > Ion.pan 70, both
filter 1: Phaser 8, cutoff 700, reso 60, character 35, mix 65
fx Chorus: Flanger, rate 0.12, depth 4, delay 3, feedback 45, mix 30
fx Reverb: Cave, size 60, decay 3.4, mix 22
gesture 2.2: hold, key C3, pitch 0:-9 0.7:0.6:0.4 1:0
hold 5
fx EQ: Low cut 30 0 0.7
macro Spin: lfo 1.rate to 13
macro Depth: Core.level by 7, Spindle.octave to -3
macro Ions: Ion.level by 12
macro Field: Field.level by 9, Field.octave to 0
macro Jump: Spindle.octave to 0, Core.octave to -1, Bass to 85, Epic to 85
macro Phase: f1.mix to 100, f1.reso to 92
macro Hangar: Reverb.mix to 60, Reverb.decay to 11
macro Stall: Core>Spindle.amount to 100, Core>Spindle.range to 16, lfo 1.rate to 1.1
random 2: rate 0.60, smooth 55, seed 784
route random 2 > f1.cutoff 5, both
route random 2 > Spindle.fine 5, both
route random 2 > Field.fine -7, both
route random 2 > Core.level 4, both
lfo 6: Sine, rate 0.076, phase 341
route lfo 6 > f1.cutoff 4, both
set Drift 13, Analog 33, Voice spread 16
layer Hull: Idol, Shape 1 0, Level 1 100, Shape 2 2, Level 2 30, Tune 2 0.06, Sub 30, Drift 8, drive 8, octave -2, velocity 100, mix -3, level -4.2, amp 1 1 100 1.6
layer Underweight: Idol, Shape 1 0, Level 1 100, octave -2, level -13, amp 0.03 1 80 0.4, to direct
random 1: rate 0.23, smooth 60, seed 67
route random 1 > Hull.level 8, both
route lfo 2 > Hull.level 8, both
route velocity > f1.cutoff 30
route velocity > Ion.level 14
set Bass 45, Drop 30, Grit 35, Length 3, Epic 51, Scale 5
set Voices 9
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Drive: Tape, amount 4
set OTT 42
)",
R"(Chain Hoist
A chain runs over an iron wheel, link by link. Hold for as long as the weight is moving.
chain, winch, metal, ratchet
main -3.6
layer Link: Iron / Bar / Steel / Stick / Rings on, Hardness 65, Contact 0.8, Decay 0.5, Damping 25, velocity 100, mix 0, level 2.0, amp 0.001 1 100 0.15
layer Pawl: Iron / Plate / Bronze / Stick / Rings on, Hardness 75, Contact 0.6, Decay 0.15, Damping 40, Size 3, velocity 100, mix -2, level 0.7, amp 0.001 1 100 0.1, pan 30
layer Drag: Legion / Scrap metal, Object 60, Hardness 40, Damping 40, mix -3, level -0.6, amp 0.05 1 100 0.2, pan -30
layer Beam: Strings / Bowed / Steel, Speed 6, Force 75, Rosin 80, Size -12, mix -4, level -2.7, octave -3, amp 0.3 1 100 0.5
layer Clock: Idol, amp 0 0.13 0 0.01, loop, mute
layer Half: Idol, delay 0.06, amp 0 0.26 0 0.01, loop, mute
tie Clock > Link strike 80, own 0, threshold -34, hold 60, before 5
tie Half > Pawl strike 85, own 0, threshold -34, hold 60, before 5
tie Clock > Drag strike 60, own 0, threshold -34, hold 60, before 5
tie Link > Beam excite 65, own 100
lfo 1: Drawn, rate 0.8, draw 0:0.4 0.1:0.9 0.22:0.15 0.35:0.7 0.47:0.3 0.6:1 0.73:0 0.88:0.75 1:0.4
route lfo 1 > Link.Size 30, both
route lfo 1 > Clock.decay 12, both
route lfo 1 > Link.level 10, both
filter 1: Ladder high-pass, cutoff 120, reso 10
fx Compressor: threshold -22, ratio 2, attack 3, release 90, makeup 6
fx Reverb: Hall, size 45, decay 1.7, mix 16
hold 3.5
macro Drop: Clock.decay to 0.05, Half.decay to 0.1
macro Beam: Beam.level by 13
macro Anchor: Link.octave to -2, Pawl.octave to -1, Drag.octave to -1, Load.level by 6, Bass to 70
macro Ratchet: Pawl.level by 9, Link.level by -8
macro Rust: Link.Damping to 90, Link.Noise to 90, Drag.level by 6
macro Ring: Link.Decay to 3, Link.Damping to 5
macro Dock: Reverb.mix to 60, Reverb.decay to 6
macro Small: Link.octave to 2, Pawl.octave to 2, f1.cutoff to 500
random 2: rate 0.63, smooth 68, seed 380
route random 2 > f1.cutoff 5, both
route random 2 > Link.fine 9, both
route random 2 > Pawl.fine -7, both
route random 2 > Beam.level 5, both
lfo 6: Sine, rate 0.071, phase 325
route lfo 6 > f1.cutoff 7, both
set Drift 19, Analog 26, Voice spread 12
layer Load: Legion / Bass drum, Attack 30, Brightness 25, Decay 35, velocity 100, mix -3, level 1.7, octave -2, amp 0.001 1 100 0.4
layer Heave: Idol, delay 0.03, amp 0 0.52 0 0.01, loop, mute
tie Heave > Load strike 75, own 0, threshold -34, hold 80, before 6
route random 2 > Heave.decay 2, both
set Bass 28, Punch 80, Length 0.9, Epic 34, Scale 3
set Voices 6
fx Drive: Tape, amount 4
set OTT 42
)",
R"(Sick Generator
A generator with a cough: it surges, sags and catches again. Try Cough, and leave it running.
generator, broken, electric, horror
main -1.7
layer Rotor: Legion / Filtered saw, Resonance 40, Cutoff 45, Wave 60, velocity 100, mix 0, level 2.0, octave -2, amp 0.2 1 100 0.6
layer Cough: Legion / Loopback, Ratio 40, Depth 55, Delay 60, velocity 100, mix -5, level -2.7, octave -3, amp 0.2 1 100 0.5
layer Casing: Iron / Plate / Steel / Hand / Rings on, Hardness 25, Decay 0.4, Size -6, Noise 20, velocity 100, mix -3, level -1.5, amp 0.1 1 100 0.5
layer Smoke: Idol, Level 1 0, Noise 100, Colour 0.6, mix -8, level -7.0, amp 0.3 1 100 0.6
tie Cough > Rotor ring 85, bias 25
tie Rotor > Casing excite 90, own 0
tie Cough > Smoke ring 90, bias 5
lfo 1: Drawn, rate 0.45, draw 0:0.9 0.12:0.95 0.2:0.2 0.27:0.85 0.45:0.9 0.55:0.35 0.6:0.05 0.68:0.7 0.75:1 1:0.9
route lfo 1 > Rotor.semitone 8, both
route lfo 1 > Cough.semitone 8, both
route lfo 1 > f1.cutoff 22, both
filter 1: Crushed ladder, cutoff 1300, reso 25, drive 6, character 25, mix 75
fx Drive: Tube, amount 7, mix 70
fx Delay: Dark, ms, 1 time 0.08, 1 level 55, feedback 30, mix 10
fx Reverb: Room, size 28, decay 0.9, mix 14
hold 5
macro Cough: Cough>Rotor.bias to 0, Cough>Rotor.amount to 100, Cough.level by 7
macro Surge: lfo 1.rate to 2.4
macro Casing: Casing.level by 13, Casing.Decay to 2.5, Casing.Hardness to 60
macro Smoke: Smoke.level by 12
macro Bits: f1.character to 100, f1.mix to 100
macro Healthy: lfo 1.depth to 0, Cough>Rotor.amount to 0, Cough.level by -20
macro Big: Rotor.octave to -3, Cough.octave to -4, Casing.Size to -16, Bass to 75
macro Cellar: Reverb.mix to 60, Reverb.size to 60, Reverb.decay to 3.5
random 2: rate 0.66, smooth 68, seed 101
route random 2 > f1.cutoff 5, both
route random 2 > Rotor.fine 5, both
route random 2 > Cough.fine -5, both
route random 2 > Smoke.level 3, both
lfo 6: Sine, rate 0.066, phase 30
route lfo 6 > f1.cutoff 8, both
set Drift 12, Analog 36, Voice spread 10
layer Spit: Legion / Sparks, Scatter 80, Density 30, Filter 60, velocity 100, mix -7, level -4.5, amp 0.05 1 100 0.2, pan 40
layer Underweight: Idol, Shape 1 0, Level 1 100, octave -2, level -13, amp 0.03 1 80 0.4, to direct
random 1: rate 2.7, smooth 10, seed 77
route lfo 1 > Spit.level -20, both
route random 1 > Spit.level 16, both
route velocity > f1.cutoff 25
set Bass 35, Drop 22, Grit 55, Length 1.6, Epic 32, Scale 2.5
set Voices 8
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set OTT 42
)",
R"(Servo Arm
A robot arm turns, corrects itself and locks. Play short and long keys, up and down.
robot, servo, motor, precise
main 2.7
layer Servo: Legion / Bent phase, Ratio 30, Bend 60, Lean 45, velocity 100, mix 0, level -6.6, octave 1, amp 0.01 1 100 0.06
layer Whine: Codex / Tangled Ring / then Sync, Frame 80, Sync 3, velocity 100, mix -8, level -15.0, octave 1, amp 0.02 1 100 0.06
layer Gear: Legion / Buzz voice, Formant 2 70, Formant 1 60, Window 30, velocity 100, mix -5, level -3.6, octave -2, amp 0.01 1 100 0.06
layer Joint: Legion / Tuned noise, Filter 60, Clock 65, Resonance 55, velocity 100, mix -8, level -10.2, octave 1, amp 0.01 1 100 0.06
layer Lock: Iron / Plate / Steel / Stick / Rings on, Hardness 80, Contact 0.5, Decay 0.5, Damping 25, velocity 100, mix 4, level 2.0, amp 0.001 1 100 0.15, to effects
layer Cue: Idol, Shape 1 3, Level 1 100, delay 0.92, amp 0 0.02 0 0.02, mute
tie Cue > Lock strike 90, own 0, threshold -34, before 6
tie Gear > Servo ring 60, bias 35
tie Servo > Joint vocode 60, bands 24
tie Gear > Whine fm 35, range 4
filter 1: Telephone, cutoff 1500, reso 20, character 25, mix 45
fx EQ: Low cut 35 0 0.7, Bell 2800 3 1
fx Reverb: Room, size 9, decay 0.35, mix 9
gesture 1.05: once, key C3, pitch 0:-9 0.12:3:0.3 0.42:5 0.5:-4 0.58:-6 0.66:7 0.8:7 0.86:-2 1:-12, level 0:0 0.03:1 0.43:0.9 0.48:0.05 0.53:0.05 0.58:1 0.84:0.8 0.88:0 0.9:1 1:1
fx Compressor: threshold -20, ratio 2, attack 5, release 60, makeup 6
macro Gear: Gear.level by 11
macro Whine: Whine.level by 13
macro Lock: Lock.level by 12, Lock.Decay to 2.5, Lock.Damping to 5
macro Giant: Servo.octave to -1, Gear.octave to -3, Whine.octave to -1, Lock.Size to -16, Bass to 70, Epic to 55
macro Toy: Servo.octave to 2, Whine.octave to 2, Lock.Size to 14
macro Dirt: Gear>Servo.amount to 100, Gear>Servo.bias to 0, Joint.level by 14, Servo.Bend to 100
macro Cockpit: f1.mix to 100, f1.character to 100
macro Bay: Reverb.mix to 60, Reverb.size to 60, Reverb.decay to 3
random 2: rate 0.51, smooth 47, seed 239
route random 2 > f1.cutoff 5, both
route random 2 > Servo.fine 6, both
route random 2 > Whine.fine -5, both
route random 2 > Lock.level 5, both
lfo 6: Sine, rate 0.085, phase 8
route lfo 6 > f1.cutoff 5, both
set Drift 16, Analog 30, Voice spread 10
layer Thunk: Legion / Bass drum, Attack 40, Brightness 35, Decay 22, velocity 100, mix -3, level 1.6, octave -2, delay 0.92, amp 0.001 0.4 0 0.2, to effects
layer Torque: Idol, Shape 1 2, Level 1 70, Sub 40, drive 6, octave -2, velocity 100, mix -7, level -6.2, amp 0.01 1 100 0.1
set Bass 28, Length 0.4, Drop 12, Epic 32, Scale 1.5
route velocity > Lock.Hardness 30
route velocity > f1.cutoff 20
set Voices 9
fx Drive: Tape, amount 4
set OTT 42
)",
R"(Dying Terminal
A screen, a fan and a voice that loses power. The key starts it; short notes only glitch.
power down, failure, computer, glitch
main 1.1
layer Tone: Codex / Broken Ramp / then Sync, Frame 40, Sync 4, velocity 100, mix 0, level 1.3, octave -1, amp 0.005 1 100 0.2
layer Voice: Legion / Talker, Model 60, Size 50, Sound 40, velocity 100, mix -3, level 0.6, amp 0.02 1 100 0.2
layer Fan: Idol, Level 1 0, Noise 100, Colour 0.9, velocity 100, mix -8, level -6.8, amp 0.01 1 100 0.3
layer Click: Legion / Toy keys, Mangle 70, Crush 60, Clock 40, velocity 100, mix -8, level -6.0, octave 1, amp 0.002 1 100 0.1
layer Relay: Iron / Bar / Steel / Stick, Hardness 80, Contact 0.5, Decay 0.1, Damping 50, velocity 100, mix -3, level 2.0, octave 1, amp 0 0.3 0 0.1, to effects
tie Tone > Voice vocode 85, bands 26
tie Click > Tone ring 70, bias 25
tie Tone > Fan ring 70, bias 25
steps 1: rate 1/32, count 16, values 0 0 1 0 0 0 0 1 1 0 1 0 0 1 0 1, smooth 2
route steps 1 > Click.semitone 12
route steps 1 > Tone.level -24, via lane 2
route lane 2 > Voice.Sound to 100
route lane 1 > f1.cutoff to 350
filter 1: Crushed ladder, cutoff 6000, reso 20, character 45
fx Delay: Crushed, ms, 1 time 0.25, 1 level 70, feedback 55, mix 0
fx Reverb: Plate, size 12, decay 1, mix 14
gesture 2.4: once, key C3, pitch 0:0 0.35:0 0.4:-2 0.45:0 0.6:-5 0.65:-3 1:-30:0.4, level 0:1 0.3:1 0.6:0.85 1:0, lane 1 0:0 0.5:0.1 1:1, lane 2 0:0.1 0.35:0.3 0.6:1 1:1
fx Grain: size 90, density 30, scatter 400, mix 0
macro Voice: Voice.level by 18, Voice.Size to 90, Tone.level by -8
macro Glitch: Click.level by 14
macro Shatter: Grain.mix to 90, Grain.scatter to 1500, Delay.mix to 25
macro Fan: Fan.level by 13
macro Bits: f1.character to 100, f1.drive to 14
macro Mainframe: Tone.octave to -3, Voice.octave to -1, Click.octave to 0, Power.octave to -2, Bass to 75
macro Corridor: Reverb.mix to 60, Reverb.decay to 5
macro Sync: Tone.Sync to 14, Tone.Fold to 60
random 2: rate 0.54, smooth 62, seed 317
route random 2 > f1.cutoff 7, both
route random 2 > Tone.fine 5, both
route random 2 > Voice.fine -5, both
route random 2 > Relay.level 4, both
lfo 6: Sine, rate 0.061, phase 90
route lfo 6 > f1.cutoff 5, both
set Drift 12, Analog 31, Voice spread 10
layer Power: Idol, Shape 1 0, Level 1 100, Shape 2 2, Level 2 25, drive 5, octave -1, velocity 100, mix -9, level -11.8, amp 0.005 1 100 0.3
layer Underweight: Idol, Shape 1 0, Level 1 100, octave -2, level -13, amp 0.03 1 80 0.4, to direct
route steps 1 > Power.level -14, via lane 2
set Bass 28, Drop 24, Length 1.4, Epic 36, Scale 3.5
route velocity > f1.cutoff 25
set Voices 10
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Drive: Tape, amount 4
set OTT 42
)",
R"(Winding Gear
A huge ratchet takes up slack, tooth by tooth, while the drum groans.
machine, ratchet, gear, loop
main 4.3
layer Clock: Idol, amp 0 0.1 0 0.02, loop, mute
layer Tooth: Iron / Plate / Steel / Stick, Hardness 75, Decay 0.12, Damping 70, semitone -7, mix 0, level 2.0, amp 0 0.15 0 0.1
layer Drum: Iron / Drum / Wood / Hand / Rings on, Hardness 40, Decay 0.5, Size -18, mix -6, level -1.7, amp 0.01 1 100 0.4
layer Groan: Strings / Bowed / Wire, Speed 5, Force 90, Rosin 100, octave -2, mix -8, level -16.7, amp 0.3 1 100 0.4, to f1
layer Motor: Noise / Tape, Colour 20, Hum 80, Low cut 40, mix -13, level -34.3, amp 0.3 1 100 0.4
layer Underweight: Idol, Shape 1 0, Level 1 100, octave -2, level -13, amp 0.03 1 80 0.4, to direct
tie Clock > Tooth strike 100, own 0
filter 1: State low-pass, cutoff 2200, reso 15
random 2: rate 2.3, smooth 60, seed 12
route random 2 > Tooth.fine 30, both
route random 2 > Groan.Force 15, both
fx Reverb: Room, size 30, decay 1.6, mix 18
hold 6
fx Drive: Tape, amount 2
random 1: rate 1.2, smooth 61, seed 427
route random 1 > Tooth.fine 8, both
route random 1 > Drum.level 6, both
route velocity > f1.cutoff 15
macro Faster: Clock.decay to 0.05
macro Strain: Groan.level by 9, Groan.Size to -8
macro Loose: Tooth.Damping to 20, Tooth.Decay to 0.6
macro Engine: Motor.level by 10
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Muffle: f1.cutoff to 243
macro Heat: Drive.amount to 20, Drive.output to -6
macro Bloom: Tooth.attack to 8, Drum.attack to 9
set Drift 6, Voice spread 16
set Voices 7
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Epic 32, Bass 28, OTT 42
)",
R"(Steam Ram
A piston charges, fires, and lets off.
machine, piston, steam, rhythm
main 0.2
layer Clock: Idol, amp 0 0.62 0 0.02, loop, mute
layer Piston: Iron / Drum / Steel / Stick, Hardness 45, Decay 0.4, Damping 50, Size -14, mix 0, level 2.0, amp 0 0.5 0 0.3
layer Steam: Noise / Colours, Colour 70, Grain 12, Low cut 900, mix -7, level -24.6, amp 0.01 1 100 0.3, to f1
layer Boiler: Legion / Tuned noise, Filter 30, Clock 20, Resonance 45, octave -1, mix -10, level -5.6, amp 0.4 1 100 0.5
layer Valve: Iron / Bar / Steel / Stick, Hardness 90, Decay 0.08, octave 1, mix -10, level 6.0, delay 0.3, amp 0 0.1 0 0.05
layer Underweight: Idol, Shape 1 0, Level 1 100, octave -2, level -13, amp 0.03 1 80 0.4, to direct
tie Clock > Piston strike 100, own 0
tie Clock > Valve strike 70, own 0
steps 1: rate 1/8, count 4, values 0 0.1 1 0.5
route steps 1 > Steam.level 55
filter 1: State low-pass, cutoff 9000
fx Drive: Tape, amount 5
fx Reverb: Hall, size 24, decay 1.4, mix 14
hold 6
random 1: rate 1.6, smooth 33, seed 428
route random 1 > Piston.fine 8, both
route random 1 > Steam.level 6, both
route velocity > f1.cutoff 18
macro Full head: Clock.decay to 0.3, Steam.level by 4
macro Vent: Steam.level by 9
macro Heavy: Piston.Size to -24
macro Furnace: Boiler.level by 10, Boiler.Resonance to 80
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Muffle: f1.cutoff to 451
macro Heat: Drive.amount to 19, Drive.output to -6
macro Bloom: Piston.attack to 8, Steam.attack to 9
set Drift 10, Voice spread 16
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Epic 32, Bass 28, OTT 42
)",
R"(Cogitator
A thinking engine of brass and relays works through a sum.
machine, computer, relays, clockwork
main -1.2
layer Relay: Legion / Byte music, Term 1 35, Term 2 60, Formula 20, mix -8, level -4.6, amp 0.01 1 100 0.15, to f1
layer Keys: Geiger / Classic, Rate 16, Bursts 60, Tube 1800, Ring 60, Hardness 70, mix 0, level 2.0, amp 0.01 1 100 0.2
layer Hum: Noise / Tape, Colour 15, Hum 90, Wobble 15, mix -12, level -15.3, amp 0.4 1 100 0.5
layer Bells: Legion / Toy keys, Mangle 30, Crush 20, Clock 60, octave 1, mix -11, level 1.1, amp 0.005 0.2 0 0.1, to effects
layer Underweight: Idol, Shape 1 0, Level 1 100, octave -2, level -13, amp 0.03 1 80 0.4, to direct
filter 1: State low-pass, cutoff 3500, reso 10
steps 1: rate 1/16, count 12, values 0.2 0.8 0.4 1 0 0.6 0.3 0.9 0.1 0.7 0.5 0
route steps 1 > Relay.fine 100
route steps 1 > f1.cutoff 20
random 2: rate 3, smooth 0, seed 17
route random 2 > Keys.Rate 25, both
route random 2 > Bells.level 30, both
fx Reverb: Room, size 14, decay 0.8, mix 14
hold 6
fx Drive: Tape, amount 2
random 1: rate 3.1, smooth 37, seed 429
route random 1 > Relay.fine 8, both
route random 1 > Keys.level 6, both
route velocity > f1.cutoff 10
macro Overclock: Keys.Rate to 80, Relay.octave to 1
macro Chimes: Bells.level by 12, Bells.decay to 0.8
macro Mains: Hum.level by 9
macro Broken: Relay.drive to 18, Hum.level by 6
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Muffle: f1.cutoff to 395
macro Heat: Drive.amount to 18, Drive.output to -6
macro Bloom: Relay.attack to 8, Keys.attack to 9
set Drift 12, Voice spread 10
set Voices 10
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Delay: Stones: Dropped Coin, mix 10
set Epic 32, Bass 28, OTT 42
)",
R"(Waterwheel
Buckets fill and fall, the axle complains, water runs under.
machine, water, wood, mill
main 0.8
layer Clock: Idol, amp 0 1.1 0 0.02, loop, mute
layer Paddle: Iron / Drum / Wood / Hand / Rings on, Hardness 30, Decay 0.6, Damping 50, Size -12, mix -2, level 2.0, amp 0 0.8 0 0.4
layer Race: Noise / Colours, Colour 40, Grain 45, Movement 70, Speed 1.1, High cut 7000, mix -4, level -21.3, amp 0.6 1 100 0.8
layer Splash: Legion / Droplets, Scatter 80, Density 55, Chord 30, mix -8, level -15.6, amp 0.05 1 100 0.5, to effects
layer Axle: Strings / Bowed / Gut, Speed 6, Force 80, Rosin 100, octave -1, mix -11, level -19.8, amp 0.3 1 100 0.4
layer Underweight: Idol, Shape 1 0, Level 1 100, octave -2, level -13, amp 0.03 1 80 0.4, to direct
tie Clock > Paddle strike 100, own 0
lfo 1: Sine, rate 0.9
route lfo 1 > Splash.level 35, both
route lfo 1 > Axle.level 30, both
route lfo 1 > Race.level 8, both
filter 1: State low-pass, cutoff 8000
fx Reverb: Room, size 30, decay 1.4, mix 14
hold 7
fx Drive: Tape, amount 2
random 1: rate 1.7, smooth 38, seed 430
route random 1 > Paddle.fine 8, both
route random 1 > Race.level 6, both
route velocity > f1.cutoff 10
macro Flood: Race.level by 8, Race.High cut to 14000
macro Dry axle: Axle.level by 10
macro Faster: Clock.decay to 0.6, lfo 1.rate to 1.7
macro Big wheel: Paddle.Size to -22
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Muffle: f1.cutoff to 299
macro Heat: Drive.amount to 21, Drive.output to -6
macro Bloom: Paddle.attack to 8, Race.attack to 9
set Drift 10, Voice spread 11
set Voices 9
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Epic 32, Bass 28, OTT 42
)",
R"(Iron Lung
A bellows engine breathes for something that cannot.
machine, breathing, horror, medical
main -4.6
layer Air: Noise / Colours, Colour 45, Grain 6, mix 0, level 2.0, amp 0.3 1 100 0.5, to f1
layer Pipe: Breath / Flute / Breath, Pressure 0.6, octave -2, mix -8, level 0.3, amp 0.3 1 100 0.5, to f1
layer Motor: Idol, Shape 1 2, Level 1 60, Noise 10, octave -3, mix -8, level 6.0, drive 6, amp 0.5 1 100 0.5
layer Click: Iron / Bar / Steel / Stick, Hardness 80, Decay 0.06, mix -13, level 6.0, amp 0 0.08 0 0.04
layer Clock: Idol, amp 0 1.7 0 0.02, loop, mute
layer Underweight: Idol, Shape 1 0, Level 1 100, octave -2, level -13, amp 0.03 1 80 0.4, to direct
tie Clock > Click strike 100, own 0
lfo 1: Sine, rate 0.29
route lfo 1 > f1.cutoff 25, both
route lfo 1 > Air.level 35, both
route lfo 1 > Pipe.level 35, both
filter 1: State low-pass, cutoff 1300, reso 20
random 2: rate 11, smooth 30, seed 19
route random 2 > Motor.fine 8, both
fx Reverb: Room, size 18, decay 1.1, mix 16
hold 7
fx Drive: Tape, amount 2
random 1: rate 4.9, smooth 31, seed 431
route random 1 > Air.fine 8, both
route random 1 > Pipe.level 6, both
route velocity > f1.cutoff 10
macro Panic: lfo 1.rate to 0.8, Clock.decay to 0.6
macro Rattling: Pipe.level by 7, Air.Grain to 55
macro Motor room: Motor.level by 9
macro Alarm: Click.level by 10, Click.octave to 1
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Muffle: f1.cutoff to 220
macro Heat: Drive.amount to 24, Drive.output to -6
macro Bloom: Air.attack to 8, Pipe.attack to 9
set Drift 9, Voice spread 16
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Epic 32, Bass 28, OTT 42
)",
R"(Ward Dynamo
A spinning coil charges the protections; it settles into a purr.
machine, generator, electric, hum
main -0.6
layer Coil: Legion / Forged iron, Kind 30, Tone 40, Tension 55, octave -1, mix 0, level 2.0, amp 1.4 1 100 0.8, to f1
layer Field: Flame / Algorithm 5, Level 1 80, Level 2 60, Ratio 2 2, Level 3 40, Ratio 3 3, Depth 40, octave -1, mix -7, level -8.8, amp 1.8 1 100 0.8, to f1
layer Brush: Noise / Vinyl, Grain 90, Colour 70, Low cut 1200, mix -13, level -11.7, amp 1 1 100 0.5
layer Base: Idol, Shape 1 0, Level 1 100, octave -2, mix -6, level -7.7, amp 1 1 100 0.8
layer Underweight: Idol, Shape 1 0, Level 1 100, octave -2, level -13, amp 0.03 1 80 0.4, to direct
filter 1: State low-pass, cutoff 1800, reso 25
env 2: attack 2.5, decay 1, sustain 100, release 1.5
route env 2 > f1.cutoff 25
route env 2 > Coil.fine 60
lfo 1: Sine, rate 7, rise 2
route lfo 1 > Field.level 18, both
route lane 1 > Coil.Tension 30
fx Chorus: Flanger, rate 0.15, mix 20
fx Reverb: Room, size 26, decay 1.3, mix 14
hold 7
fx Drive: Tape, amount 2
random 1: rate 3.1, smooth 61, seed 432
route random 1 > Coil.fine 8, both
route random 1 > Field.level 6, both
route velocity > f1.cutoff 11
macro Overload: Field.Depth to 90, Coil.drive to 14
macro Sparking: Brush.level by 11
macro Idle: f1.cutoff to 500, lfo 1.rate to 2.5
macro Great coil: Coil.octave to -2, Base.level by 5
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Heat: Drive.amount to 24, Drive.output to -6
macro Bloom: Coil.attack to 8, Field.attack to 9
macro Detune: Coil.fine to 35, Field.fine to -30
set Drift 9, Voice spread 16
set Voices 9
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Epic 32, Bass 28, OTT 42
)",
R"(Siege Walker
A walking war engine: stomp, hiss, chain, again.
machine, walk, mech, heavy
main 3.2
layer Foot: Legion / Bass drum, Attack 50, Brightness 30, Decay 55, octave -2, level -3, amp 0.001 0.9 0 0.2, loop, to direct
layer Clank: Legion / Forged blow, Material 75, Size 85, Ring 55, octave -1, level -9, amp 0.001 0.45 0 0.2, delay 0.45, starts at delay, to effects
layer Hiss: Noise / Colours, Colour 65, Grain 45, Movement 60, Resonance 25, level -12, amp 0.3 0.6 0 0.2, delay 0.3, starts at delay, to effects, loop
layer Motor: Legion / Forged iron, Kind 35, Tone 55, Tension 70, octave -2, level -11, amp 0.5 1 100 0.5, to effects
layer Chain: Legion / Shakers, Object 55, Shake 75, Decay 75, Spread 80, level -14, amp 0.2 1.1 0 0.2, delay 0.2, starts at delay, to effects, loop
filter 1: State low-pass, cutoff 9000, reso 8, drive 5
fx Drive: Tape, amount 10
fx Compressor: threshold -24, ratio 4, attack 14, release 160, makeup 5
fx Reverb: Hall, size 35, decay 1.8, mix 16
macro Weight: Foot.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 78
macro Clank: Clank.level by +8
macro Hiss: Hiss.level by +8
set Epic 32, Bass 28, OTT 44, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Tail 0
hold 4
)",
R"(Grand Orrery
Brass wheels as big as houses, ticking over a warm hum.
machine, clockwork, brass, gears
main 3.8
layer Tick: Iron / Bar / Bronze / Stick, Hardness 80, Decay 0.2, Damping 50, Size 6, level -10, amp 0.001 0.25 0 0.1, loop, to f1
layer Tock: Iron / Bar / Wood / Stick, Hardness 70, Decay 0.15, Damping 55, Size -8, level -9, amp 0.001 0.5 0 0.1, loop, to f1
layer Hum: Idol, Shape 1 1, Level 1 90, Tune 1 -0.1, Shape 2 2, Level 2 85, Tune 2 0.11, Drift 7, octave -2, level -14, amp 2 1 100 2, drive 9, to f1
layer Chime: Legion / Tower bell, Detune 55, Ring 75, Brightness 45, level -15, amp 0.002 3 0 1, to effects
layer Wheels: Legion / Forged iron, Kind 70, Tone 55, Tension 70, octave -1, level -13, amp 1 1 100 1, to effects
filter 1: State low-pass, cutoff 10000, reso 8, drive 5
fx Drive: Tape, amount 4
fx Compressor: threshold -24, ratio 4, attack 14, release 160, makeup 5
fx Delay: Stones: Dropped Coin, mix 16
fx Reverb: Hall, size 40, decay 2.2, mix 18
macro Weight: Tick.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 78
macro Tock: Tock.level by +8
macro Hum: Hum.level by +8
set Epic 32, Bass 28, OTT 44, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Tail 0
hold 4
)",
R"(Forge of Legions
Hammers, bellows and roaring fire working in shifts.
machine, forge, smith, fire
main -0.3
layer Hammer: Iron / Plate / Armour / Hammer, Hardness 90, Decay 1.2, Damping 35, Size -6, level -7, amp 0.001 0.6 0 0.2, loop, to f1
layer Sledge: Legion / Forged blow, Material 80, Size 80, Ring 40, octave -1, level -5, amp 0.001 1.3 0 0.3, loop, to effects
layer Fire: Noise / Colours, Colour 30, Grain 45, Movement 60, Resonance 25, level -9, amp 1 1 100 1, to effects
layer Bellows: Breath / Flute / Breath, Pressure 0.6, Hiss 100, Bell 200, octave -2, level -9, amp 0.9 1.1 0 0.2, loop, to effects
layer Deep: Idol, Shape 1 0, Level 1 100, Level 2 0, octave -2, level -12, amp 0.006 9 0 0.4, to direct
filter 1: State low-pass, cutoff 12000, reso 8, drive 5
fx Drive: Tape, amount 9
fx Compressor: threshold -24, ratio 4, attack 14, release 160, makeup 5
fx Reverb: Cave, size 40, decay 2.4, mix 18
macro Weight: Deep.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 78
macro Hammer: Hammer.level by +8
macro Sledge: Sledge.level by +8
set Epic 32, Bass 28, OTT 44, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Tail 0
hold 4
)",
R"(Tesla Sanctum
Coils taller than a man, spitting and humming in a stone room.
machine, electric, coil, hum
main -1.2
layer Coil: Idol / Springald sync, Shape 1 1.4, Width 1 55, Level 2 70, octave -2, level -9, amp 0.5 1 100 0.5, to f1
layer Mains: Idol, Shape 1 3, Level 1 90, Tune 1 -0.1, Shape 2 2, Level 2 85, Tune 2 0.11, Drift 7, octave -2, level -12, amp 0.5 1 100 0.5, drive 9, to f1
layer Arcs: Noise / Colours, Colour 85, Grain 45, Movement 60, Resonance 25, level -10, amp 0.01 0.3 0 0.1, to effects, loop
layer Housing: Legion / Forged iron, Kind 48, Tone 55, Tension 70, level -14, amp 1 1 100 1, to effects
layer Deep: Idol, Shape 1 0, Level 1 100, Level 2 0, octave -2, level -10, amp 0.006 9 0 0.4, to direct
random 1: rate 9
route random 1 > Arcs.decay 30, both
route random 1 > Coil.level -5, both
filter 1: State low-pass, cutoff 9000, reso 8, drive 5
fx Drive: Tape, amount 14
fx Compressor: threshold -24, ratio 4, attack 14, release 160, makeup 5
fx Delay: Stones: Pinball Crypt, mix 16
fx Reverb: Room, size 30, decay 1.4, mix 14
macro Weight: Deep.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 78
macro Coil: Coil.level by +8
macro Mains: Mains.level by +8
set Epic 32, Bass 28, OTT 44, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Tail 0
hold 4
)",
    };
}
