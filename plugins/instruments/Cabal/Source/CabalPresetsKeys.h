#pragma once
// Cabal: factory presets, keys and plucks. How they are written: CabalPresets.h. For playing: velocity changes the tone as well as the level.
namespace cnc::factory
{
    inline const char* const kKeys[] = {
R"(Felt and Dust
An upright with a blanket on it, in a room where someone forgot the tape was running. Play softly.
piano, felt, intimate, lo-fi, warm
main -1.7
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
set Drift 22, Analog 25, Voice spread 22, Width 35, Epic 34, Clip 0, Tail 45, Scale 3
fx EQ: Low cut 22 0 0.7, High shelf 11500 -5.2 0.7
macro Blanket off: f1.cutoff to 7000, String.Place to 5, String.Width to 2, String.Damping to 25, Hammer.Hardness to 60
macro Hammers: Hammer.level by 14, Hammer.Hardness to 45, String.level by -7
macro Dust: Tape.level by 24
macro Wobble: lfo 1.rate to 3, String.fine by 40, Wood tone.fine by -40
macro Organ: Wood tone.sustain to 80, Wood tone.level by 7
macro Out of tune: String.Buzz to 40, Wood tone.fine to 35
macro Staccato: String.Damping to 100, String.Decay to 0.3, Wood tone.decay to 0.2
macro Empty house: Reverb.mix to 55, Reverb.size to 45, Reverb.decay to 4, Epic to 80
set Voices 9
set OTT 34
)",
R"(Toy Reliquary
A music box that belonged to a saint. Slightly wrong, entirely sincere. High chords and arpeggios.
music box, bell, eerie, pluck, toy
main -3.1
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
set Drift 13, Analog 27, Voice spread 25, Width 40, Epic 41, Clip 0, Tail 50, Scale 5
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
set Voices 9
set OTT 34
)",
R"(Barrow Harp
Wire strings on a bone frame, found in a hill. Let the notes ring into each other. Try Frame.
harp, pluck, ancient, folk, wire
main -6.0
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
set Drift 16, Analog 29, Voice spread 20, Width 40, Epic 46, Clip 0, Tail 55, Scale 6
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
set Voices 8
set OTT 34
)",
R"(Lantern Keys
An electric piano lit from inside by something that is not electricity. Dig in for the bark.
electric piano, keys, warm, analog, soul
main -1.5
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
set Drift 18, Analog 24, Voice spread 24, Width 35, Epic 32, Clip 0, Tail 45, Scale 3
fx EQ: Low cut 22 0 0.7, High shelf 10500 -5.4 0.7
macro Bark: Tine.Depth to 95, Drive.amount to 16, Drive.output to -2
macro Reed: Reed.level by 8, Reed.Shape 1 to 2.6
macro Lantern: Lantern.level by 18
macro Bells: Tine.Ratio 2 to 3, Tine.Level 2 to 80, Tine.octave to 1
macro Velvet: f1.cutoff to 420, Tick.level by -20
macro Phase: Chorus.mix to 70, Chorus.depth to 9
macro Short: Tine.decay to 0.35, Reed.decay to 0.3, Reed.sustain to 0
macro Club: Reverb.mix to 50, Reverb.size to 34, Reverb.decay to 3, Epic to 80
set Voices 11
set OTT 34
)",
R"(Music Box
A tiny comb and pin box, slightly out of true. Play high.
keys, music box, delicate, toy
main 0.8
layer Tine: Iron / Bar / Steel / Stick / Rings on, Hardness 75, Contact 0.2, Decay 1.6, Damping 20, octave 2, mix 0, level 2.0, amp 0 1.6 0 1
layer Wood: Legion / Hand drum, Skin 20, Hit 30, Damping 85, octave 1, mix -16, level -3.1, amp 0 0.05 0 0.03
layer Shine: Idol, Shape 1 0, Level 1 70, octave 2, mix -14, level -10.9, amp 0.002 0.8 0 0.5
random 2: rate 9, smooth 0, seed 220
route random 2 > Tine.fine 9, both
route velocity > Tine.Hardness 20
fx Reverb: Room, size 14, decay 1.2, mix 16
hold 1.5
filter 1: State low-pass, cutoff 16000
fx Drive: Tape, amount 2
random 1: rate 3.3, smooth 70, seed 494
route random 1 > Tine.fine 2, both
route random 1 > Wood.level 4, both
macro Haunted: Tine.fine to -35, Shine.fine to 30
macro Muted: Tine.Damping to 70
macro Longer: Tine.Decay to 5, Tine.decay to 4
macro Nursery: Reverb.mix to 50, Reverb.decay to 4
macro Muffle: f1.cutoff to 296
macro Heat: Drive.amount to 18, Drive.output to -6
macro Stretch: Tine.decay to 4.8, Wood.decay to 0.6
macro Detune: Tine.fine to 30, Wood.fine to -40
set Drift 10, Voice spread 14
set Epic 22, OTT 34
)",
R"(Witch Harpsichord
Bright quills on doubled strings.
keys, harpsichord, baroque, gothic
main -4.4
layer Eight: Strings / Plucked / Wire / Two / Apart 6, Place 7, Force 75, Width 0.4, Pickup 8, Decay 3.5, Damping 20, mix 0, level 2.0, amp 0 3 0 0.12
layer Four: Strings / Plucked / Wire, Place 10, Force 70, Width 0.4, Decay 2, octave 1, mix -8, level -4.0, amp 0 2 0 0.1
layer Jack: Iron / Bar / Wood / Stick, Hardness 80, Decay 0.03, mix -16, level 6.0, amp 0 0.04 0 0.02
filter 1: State high-pass, cutoff 120, reso 5
route velocity > Eight.Force 10
fx Reverb: Room, size 22, decay 1.4, mix 14
hold 1.5
fx Drive: Tape, amount 2
random 1: rate 3.5, smooth 42, seed 495
route random 1 > Eight.fine 2, both
route random 1 > Four.level 4, both
macro Octaves: Four.level by 8
macro Lute stop: Eight.Damping to 80, Four.Damping to 80
macro Sour: Eight.fine to 12, Four.fine to -15
macro Great hall: Reverb.mix to 45, Reverb.decay to 4
macro Muffle: f1.cutoff to 268
macro Heat: Drive.amount to 21, Drive.output to -6
macro Stretch: Eight.decay to 9.0, Four.decay to 6.0
macro Detune: Eight.fine to 45, Four.fine to -40
set Drift 11, Voice spread 13
set Epic 22, OTT 34
)",
R"(Cinder Rhodes
A warm tine piano with a soft bark when you lean in.
keys, electric piano, warm, mellow
main -1.1
layer Tine: Flame / Algorithm 5, Level 1 90, Level 2 45, Ratio 2 1, Level 3 30, Ratio 3 14, Level 4 0, Depth 30, mix 0, level 2.0, amp 0.002 3 0 0.35, to f1
layer Bar: Idol, Shape 1 0, Level 1 100, mix -4, level -10.4, amp 0.003 4 0 0.35, to f1
layer Tick: Iron / Bar / Steel / Mallet / Rings on, Hardness 50, Decay 0.2, octave 2, mix -18, level -11.1, amp 0 0.15 0 0.08
filter 1: State low-pass, cutoff 4500, reso 5, key follow 40
env 2: attack 0, decay 0.6, sustain 0
route env 2 > Tine.Depth 20
route velocity > Tine.Depth 35
lfo 1: Sine, rate 4.6
route lfo 1 > Tine.pan 40, both
route lfo 1 > Bar.pan 30, both
fx Drive: Tube, amount 4
fx Chorus: Ensemble, voices 2, rate 0.7, depth 2.5, mix 22
fx Reverb: Plate, size 20, decay 1.4, mix 14
hold 2
random 1: rate 3.8, smooth 58, seed 496
route random 1 > Tine.fine 2, both
route random 1 > Bar.level 4, both
macro Bark: Tine.Depth to 75, Drive.amount to 14
macro Mellow: f1.cutoff to 900
macro Bell tine: Tick.level by 12
macro Lounge: Reverb.mix to 40
macro Stretch: Tine.decay to 9.0, Bar.decay to 12.0
macro Detune: Tine.fine to 35, Bar.fine to -30
macro Spread: Tine.pan to -55, Bar.pan to 55
macro Front: Tine.level by 7
set Drift 11, Voice spread 11
set Voices 11
set Epic 22, OTT 34
)",
R"(Gnome Marimba
Round wooden bars with a hollow knock.
keys, marimba, wood, mallet
main 8.0 3.5
layer Bar: Iron / Bar / Wood / Mallet / Rings on, Hardness 40, Contact 1.5, Decay 1.2, Damping 30, mix 0, level 2.0, amp 0 1.2 0 0.6
layer Tube: Idol, Shape 1 0, Level 1 100, mix -8, level -19.7, amp 0.004 0.5 0 0.2
layer Knock: Legion / Hand drum, Skin 40, Hit 40, Damping 80, mix -14, level -12.2, amp 0 0.08 0 0.04
route velocity > Bar.Hardness 40
fx Reverb: Room, size 18, decay 1, mix 14
hold 1
filter 1: State low-pass, cutoff 16000
fx Drive: Tape, amount 2
random 1: rate 1.6, smooth 40, seed 497
route random 1 > Bar.fine 2, both
route random 1 > Tube.level 4, both
macro Hard mallets: Bar.Hardness to 90
macro Longer bars: Bar.Decay to 4, Bar.decay to 3
macro Big resonators: Tube.level by 8, Tube.decay to 1.4
macro Cave: Reverb.mix to 45, Reverb.decay to 4
macro Muffle: f1.cutoff to 391
macro Heat: Drive.amount to 21, Drive.output to -6
macro Stretch: Bar.decay to 3.6, Tube.decay to 1.5
macro Detune: Bar.fine to 35, Tube.fine to -30
set Drift 7, Voice spread 9
set Voices 10
set Epic 22, OTT 34
)",
R"(Temple Bells
A pitched set of small bronze bells.
keys, bells, ritual, mallet
main -2.1
layer Bell: Iron / Bell / Bronze / Mallet / Rings on, Hardness 55, Decay 5, Damping 15, octave 1, mix 0, level 2.0, amp 0 4 0 2
layer Fundamental: Idol, Shape 1 0, Level 1 100, mix -10, level -13.8, amp 0.003 2.5 0 1
layer Strike: Iron / Bar / Wood / Stick, Hardness 70, Decay 0.04, mix -15, level 6.0, amp 0 0.05 0 0.03
route velocity > Bell.Hardness 35
fx Reverb: Hall, size 40, decay 3, mix 22
hold 2
filter 1: State low-pass, cutoff 16000
fx Drive: Tape, amount 2
random 1: rate 2.6, smooth 69, seed 498
route random 1 > Bell.fine 2, both
route random 1 > Fundamental.level 4, both
macro Soft beaters: Bell.Hardness to 15
macro Damped: Bell.Damping to 75, Bell.decay to 0.5
macro Deep set: Bell.octave to 0, Fundamental.octave to -1
macro Temple: Reverb.mix to 55, Reverb.decay to 8
macro Muffle: f1.cutoff to 346
macro Heat: Drive.amount to 21, Drive.output to -6
macro Stretch: Bell.decay to 12.0, Fundamental.decay to 7.5
macro Detune: Bell.fine to 35, Fundamental.fine to -40
set Drift 6, Voice spread 15
set Epic 22, OTT 34
)",
R"(Pocket Chip
An old handheld's square voice.
keys, chip, retro, game
main -7.4
layer Lead: Idol, Shape 1 3, Level 1 80, Width 1 25, Drift 0, mix 0, level 2.0, amp 0.001 0.3 70 0.06
layer Echo: Idol, Shape 1 3, Level 1 70, Width 1 12, octave 1, Drift 0, mix -12, level -5.1, delay 0.07, amp 0.001 0.2 40 0.05
layer Blip: Legion / Chip, Chord 0, Inversion 0, Width 40, mix -10, level 6.0, amp 0.001 0.08 0 0.03
env 2: attack 0, decay 0.03, sustain 0
route env 2 > Lead.fine 100
lfo 1: Sine, rate 6.5, rise 0.3
route lfo 1 > Lead.fine 8, both
route wheel > Lead.Width 1 60
fx Delay: Clean, ms, 1 time 0.15, 1 level 35, feedback 25, mix 12
hold 1
filter 1: State low-pass, cutoff 16000
fx Drive: Tape, amount 2
fx Reverb: Room, size 11, decay 0.7, mix 12
random 1: rate 2.7, smooth 67, seed 499
route random 1 > Lead.fine 2, both
route random 1 > Echo.level 4, both
route velocity > f1.cutoff 17
macro Thin: Lead.Width 1 to 8
macro Coin: Blip.level by 9, Blip.octave to 1
macro Low: Lead.octave to -1, Echo.octave to 0
macro Arcade: Delay.mix to 35, Delay.feedback to 55
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Muffle: f1.cutoff to 358
macro Heat: Drive.amount to 26, Drive.output to -6
macro Stretch: Lead.decay to 0.9, Echo.decay to 0.6
set Drift 7, Voice spread 12
route velocity > Blip.level 22
route velocity > Lead.level 22
set Epic 22, OTT 34
)",
R"(Grave Organ
A full, dark church organ for long chords.
keys, organ, church, dark
main -13.8
layer Great: Legion / Harmonics, Bumps 60, Harmonic 35, Width 60, mix 0, level 2.0, amp 0.02 1 100 0.3, to f1
layer Swell: Legion / Harmonics, Bumps 30, Harmonic 60, Width 40, octave 1, mix -8, level 2.1, amp 0.04 1 100 0.3, to f1
layer Pedal: Idol, Shape 1 0, Level 1 100, Shape 2 1, Level 2 35, octave -1, mix -5, level -4.6, amp 0.05 1 100 0.4, to effects
layer Wind: Noise / Colours, Colour 55, Movement 10, mix -24, level -22.5, amp 0.1 1 100 0.3
filter 1: State low-pass, cutoff 3000, reso 5, key follow 40
lfo 1: Sine, rate 5.6
route lfo 1 > Swell.level 14, both
route wheel > f1.cutoff 35
fx Chorus: Ensemble, voices 3, rate 0.4, depth 1.5, mix 16
fx Reverb: Hall, size 55, decay 4, mix 24
hold 5
fx Drive: Tape, amount 2
random 1: rate 4.1, smooth 63, seed 500
route random 1 > Great.fine 2, both
route random 1 > Swell.level 4, both
route velocity > f1.cutoff 17
macro Full organ: Swell.level by 8, f1.cutoff to 9000
macro Flutes only: Swell.level by -40, f1.cutoff to 900
macro Pedals: Pedal.level by 7
macro Cathedral: Reverb.mix to 55, Reverb.decay to 10
macro Heat: Drive.amount to 22, Drive.output to -6
macro Stretch: Great.decay to 3.0, Swell.decay to 3.0
macro Detune: Great.fine to 45, Swell.fine to -40
macro Spread: Great.pan to -55, Swell.pan to 55
set Drift 9, Voice spread 9
set Voices 8
set Epic 22, OTT 34
)",
    };
}
