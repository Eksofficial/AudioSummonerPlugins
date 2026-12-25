#pragma once
// Cabal: factory presets, keys and plucks. How they are written: CabalPresets.h. For playing: velocity changes the tone as well as the level.
namespace cnc::factory
{
    inline const char* const kKeys[] = {
R"(Felt and Dust
An upright with a blanket on it, in a room where someone forgot the tape was running. Play softly.
piano, felt, intimate, lo-fi, warm
main 0.1
layer String: Strings / Plucked / Steel / Two / Apart 4, Place 12, Force 35, Width 9, Decay 5, Damping 45, Stiffness 8, Body mix 65, Sympathy 35, mix 0, level 2.0, amp 0.004 1 100 0.35, to f1
layer Wood tone: Idol, Shape 1 0.9, Level 1 85, Tune 1 -0.03, Shape 2 0.6, Level 2 55, Tune 2 0.03, Drift 5, mix -2, level -5.8, drive 3, amp 0.006 2.2 0 0.4, to f1
layer Hammer: Iron / Plate / Wood / Mallet / Rings on, Hardness 12, Contact 6, Decay 0.12, Damping 60, Size -8, mix -7, level -1.1, amp 0.001 1 100 0.1, to effects
layer Tape: Idol, Level 1 0, Noise 100, Colour 1.3, Drift 6, mix -24, level -27.3, amp 0.02 1 100 0.5, to effects
layer Soundboard: Idol, Shape 1 0.2, Level 1 100, Drift 4, mix -6, level -11.8, octave -1, amp 0.004 1.8 0 0.4, to effects
tie String > Hammer excite 85, own 35, after 10
tie Hammer > Wood tone fm 40, range 4, tone 2500
tie String > Wood tone ring 90, bias 5
env 2: attack 0.002, decay 1.1, sustain 0, release 0.4, velocity 40
route env 2 > f1.cutoff 16
lfo 1: Sine, rate 0.58
lfo 2: Sine, rate 5.7
route lfo 1 > String.fine 3, both
route lfo 1 > Wood tone.fine 3, both
route lfo 2 > String.fine 1, both
random 1: rate 6.1, seed 231
random 2: rate 2.9, seed 232
route random 1 > f1.cutoff 4, both
route random 1 > String.Place 5, both
route random 2 > String.fine 3, both
route random 2 > Hammer.level 5, both
route random 2 > env 2.decay 6, both
route velocity > f1.cutoff 24
route velocity > String.Width to 3
route velocity > Hammer.level 8
route wheel > lfo 1.rate 25
route wheel > f1.cutoff 16
route wheel > Tape.level 20
filter 1: State low-pass, cutoff 900, reso 6, drive 5, key follow 50
fx Drive: Tape, amount 6, bias 30
fx Reverb: Room, size 16, decay 0.9, mix 16
hold 1.5
set Drift 22, Analog 25, Voice spread 22, Width 35, Epic 28, Clip 0, Tail 45, Scale 3
fx EQ: Low cut 22 0 0.7, High shelf 11500 -5.2 0.7
macro Blanket off: f1.cutoff to 7000, String.Place to 5, String.Width to 2, String.Damping to 25, Hammer.Hardness to 60
macro Hammers: Hammer.level by 14, Hammer.Hardness to 45, String.level by -7
macro Dust: Tape.level by 24
macro Wobble: lfo 1.rate to 3, String.fine by 40, Wood tone.fine by -40
macro Organ: Wood tone.sustain to 80, Wood tone.level by 7
macro Out of tune: String.Buzz to 40, Wood tone.fine to 35
macro Staccato: String.Damping to 100, String.Decay to 0.3, Wood tone.decay to 0.2
macro Empty house: Reverb.mix to 55, Reverb.size to 45, Reverb.decay to 4, Epic to 80
)",
R"(Toy Reliquary
A music box that belonged to a saint. Slightly wrong, entirely sincere. High chords and arpeggios.
music box, bell, eerie, pluck, toy
main -1.5
layer Comb: Iron / Bar / Steel / Stick / Rings on, Hardness 70, Contact 0.6, Decay 2.2, Damping 25, Place 12, mix 0, level 0.2, octave 1, amp 0.001 1 100 1.2, to f1, pan -12
layer Bone: Iron / Bar / Bone / Mallet / Rings on, Hardness 35, Decay 0.4, Damping 40, mix -3, level 2.0, amp 0.001 1 100 0.5, to f1, pan 15
layer Saint: Choir / High / Soft / from U / to O, Count 2, Scatter 8, Air 45, Vibrato 12, mix -7, level -0.5, amp 0.15 1.6 20 0.9, to f2
layer Triangle: Idol, Shape 1 1, Level 1 80, Tune 1 -0.08, Shape 2 0.8, Level 2 50, Tune 2 -0.02, Drift 6, mix -1, level -4.1, amp 0.003 1.3 0 0.7, to f1
layer Casket: Iron / Plate / Wood / Hand / Rings on, Hardness 25, Decay 0.5, Damping 45, Size -12, mix -9, level 4.9, octave -1, amp 0.001 1 100 0.5, to effects
tie Comb > Bone excite 80, own 70
tie Comb > Saint vocode 75, bands 24, release 500
tie Triangle > Comb fm 8, range 1
random 1: rate 7.1, seed 241
random 2: rate 3.3, seed 242
lfo 1: Sine, rate 0.51
route random 1 > Comb.fine 5, both
route random 1 > Comb.Place 12, both
route random 1 > Triangle.decay 6, both
route random 2 > Bone.level 4, both
route random 2 > f1.cutoff 4, both
route random 2 > Bone.fine 6, both
route lfo 1 > Comb.fine 3, both
route lfo 1 > Triangle.fine 4, both
route velocity > Comb.Hardness 25
route velocity > f1.cutoff 14
route wheel > Saint.level 14
route wheel > lfo 1.rate 25
filter 1: State low to high, cutoff 2600, reso 8, character 8, drive 5, key follow 30
filter 2: State low-pass, cutoff 2600, reso 5, drive 3
set filter routing Parallel
fx Delay: Tape, ms, Ping-pong, 1 time 0.29, 1 level 50, feedback 28, waver 60, high cut 3500, mix 12
fx Reverb: Plate, size 22, decay 2, mix 20
hold 1.2
set Drift 13, Analog 27, Voice spread 25, Width 40, Epic 35, Clip 0, Tail 50, Scale 5
fx Drive: Transformer, amount 5.4, bias 31
fx EQ: High shelf 9333 -5.6 0.7
macro Saint: Saint.level by 10, Saint.sustain to 80
macro Bone: Bone.level by 11, Bone.Decay to 1.6, Comb.level by -8
macro Rusty: Comb.Stretch to 14, Comb.Hardness to 100, Comb.fine to -20
macro Winding down: lfo 1.rate to 2.4, Comb.fine by -30, Triangle.fine by 25
macro Nursery: Triangle.level by 9, Comb.level by -4
macro Muffled: f1.cutoff to 500, Comb.Hardness to 20
macro Tiny: Comb.octave to 2, Triangle.octave to 1, Bone.octave to 1
macro Crypt: Reverb.mix to 60, Reverb.decay to 7, Epic to 90, Casket.level by 6, Casket.Decay to 1.5
)",
R"(Barrow Harp
Wire strings on a bone frame, found in a hill. Let the notes ring into each other. Try Frame.
harp, pluck, ancient, folk, wire
main -3.3
layer Wire: Strings / Plucked / Wire / Two / Apart 6 / Ring, Place 14, Force 60, Width 2.5, Decay 6, Damping 20, Stiffness 12, Body mix 55, Sympathy 60, mix 0, level 2.0, amp 0.001 1 100 1.2, to f1, pan -10
layer Frame: Iron / Plate / Bone / Hand / Rings on, Hardness 30, Decay 0.4, Damping 45, Size -6, mix -8, level 2.5, amp 0.001 1 100 0.5, to f2
layer Shadow: Idol, Shape 1 1.5, Level 1 80, Tune 1 -0.04, Shape 2 1.2, Level 2 60, Tune 2 0.04, Drift 5, mix -4, level -4.2, drive 4, amp 0.05 2.6 0 0.9, to f2, pan 15
layer Barrow: Breath / Flute / Slurred, Pressure 0.8, Hiss 60, Bell 80, mix -8, level -6.0, octave -1, amp 0.6 3.5 0 1.2, to f2
layer Mound: Idol, Shape 1 0.3, Level 1 100, Drift 4, mix -5, level -11.9, octave -1, amp 0.002 2.4 0 0.8, to effects
tie Wire > Frame excite 85, own 15, after 14
tie Wire > Barrow excite 60, own 40
tie Shadow > Barrow vocode 85, bands 20
tie Wire > Shadow ring 70, bias 30
random 1: rate 5.9, seed 251
random 2: rate 3.9, seed 252
route random 1 > Wire.Place 12, both
route random 1 > Wire.Force 8, both
route random 1 > f1.cutoff 3, both
route random 2 > Wire.fine 4, both
route random 2 > Shadow.attack 5, both
route random 2 > Frame.level 4, both
lfo 1: Sine, rate 0.37
route lfo 1 > Shadow.fine 5, both
route velocity > Wire.Force 25
route velocity > f1.cutoff 16
route velocity > Wire.Place -14
route wheel > Barrow.level 15
route wheel > Shadow.level 7
route wheel > Shadow.decay 20
filter 1: State low-pass, cutoff 4200, reso 6, drive 5, key follow 30
filter 2: Ladder low-pass 12, cutoff 1100, reso 15, drive 7, key follow 40
set filter routing Parallel
fx Reverb: Cave, size 36, decay 2.8, mix 20
hold 1.2
set Drift 16, Analog 29, Voice spread 20, Width 40, Epic 40, Clip 0, Tail 55, Scale 6
fx Drive: Tape, amount 6.8, bias 36
fx EQ: Low cut 22 0 0.7, High shelf 10000 -4.8 0.7
macro Frame: Frame.level by 11, Frame.Decay to 1.2, Wire.level by -7
macro Shadow: Shadow.level by 11, Shadow.decay to 5
macro Barrow: Barrow.level by 11
macro Nails: Wire.Width to 0.3, Wire.Place to 4, f1.cutoff to 9000
macro Buzzing: Wire.Buzz to 80, Wire.Stiffness to 40
macro Gutted: Wire.Damping to 90, Wire.Decay to 0.6, f1.cutoff to 1200
macro Giants: Wire.octave to -1, Shadow.octave to -1, Frame.Size to -20, Mound.level by 5
macro Long hill: Reverb.mix to 60, Reverb.decay to 9, Epic to 100
)",
R"(Lantern Keys
An electric piano lit from inside by something that is not electricity. Dig in for the bark.
electric piano, keys, warm, analog, soul
main 0.8
layer Tine: Flame / Algorithm 5, Level 1 90, Level 2 55, Ratio 2 1, Level 3 40, Ratio 3 1, Level 4 35, Ratio 4 14, Depth 45, Drift 5, mix 0, level -1.7, op2 0:1 0.6:0.4 3:0.15, op4 0:1 0.09:0.1 0.3:0, amp 0.001 4.5 0 0.3, to f1, pan -10
layer Reed: Idol, Shape 1 1.6, Level 1 80, Tune 1 -0.03, Shape 2 1.2, Level 2 60, Tune 2 0.03, Drift 5, mix -4, level -11.4, drive 6, amp 0.003 2.8 10 0.3, to f1, pan 10
layer Tick: Iron / Bar / Steel / Mallet / Rings on, Hardness 45, Contact 1.5, Decay 0.12, Damping 50, mix -5, level 2.0, octave 1, amp 0.001 1 100 0.08, to effects
layer Lantern: Idol, Shape 1 0.7, Level 1 60, Noise 50, Colour 1.2, Drift 9, mix -14, level -14.3, octave 1, amp 0.4 1 60 0.7, to f2
layer Warmth: Idol, Shape 1 0.2, Level 1 100, Drift 4, mix -7, level -17.3, octave -1, amp 0.002 3 0 0.35, to effects
tie Tick > Tine fm 12, range 2, tone 3000
tie Reed > Tine ring 22, bias 75
tie Tine > Lantern vocode 70, bands 28, release 300
env 2: attack 0.001, decay 0.5, sustain 10, release 0.3, velocity 70
route env 2 > f1.cutoff 15
lfo 1: Sine, rate 4.6
lfo 2: Sine, rate 0.67
random 1: rate 5.3, seed 261
random 2: rate 3.1, seed 262
route lfo 1 > Tine.pan 25, both, via wheel
route lfo 1 > Reed.level 9, both, via wheel
route lfo 2 > Tine.fine 3, both
route lfo 2 > Reed.fine 4, both
route random 1 > f1.cutoff 4, both
route random 1 > Tine.Depth 6, both
route random 1 > Tick.level 5, both
route random 2 > Reed.fine 3, both
route random 2 > env 2.decay 6, both
route velocity > Tine.Depth 32
route velocity > f1.cutoff 16
route velocity > Reed.drive 30
route wheel > Lantern.level 13
route wheel > Tine.Depth 30
route wheel > f1.cutoff 32
filter 1: Ladder low-pass 12, cutoff 1400, reso 10, drive 10, key follow 50
filter 2: State low-pass, cutoff 5000, reso 5, drive 3
set filter routing Parallel
fx Drive: Tube, amount 6
fx Chorus: Ensemble, voices 3, rate 0.62, depth 2.2, mix 18
fx Reverb: Plate, size 18, decay 1.3, mix 12
hold 1.5
set Drift 18, Analog 24, Voice spread 24, Width 35, Epic 26, Clip 0, Tail 45, Scale 3
fx EQ: Low cut 22 0 0.7, High shelf 10500 -5.4 0.7
macro Bark: Tine.Depth to 95, Drive.amount to 16, Drive.output to -2
macro Reed: Reed.level by 8, Reed.Shape 1 to 2.6
macro Lantern: Lantern.level by 18
macro Bells: Tine.Ratio 2 to 3, Tine.Level 2 to 80, Tine.octave to 1
macro Velvet: f1.cutoff to 420, Tick.level by -20
macro Phase: Chorus.mix to 70, Chorus.depth to 9
macro Short: Tine.decay to 0.35, Reed.decay to 0.3, Reed.sustain to 0
macro Club: Reverb.mix to 50, Reverb.size to 34, Reverb.decay to 3, Epic to 80
)",
    };
}
