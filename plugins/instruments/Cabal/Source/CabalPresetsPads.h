#pragma once
// Cabal: factory presets, pads. How they are written: CabalPresets.h. For chords; harder playing opens the filter, the wheel does it by hand.
namespace cnc::factory
{
    inline const char* const kPads[] = {
R"(Amber Strings
The string machine in the corner of a studio that closed in winter. Wide chords; the wheel opens it.
pad, strings, warm, vintage, analog
main -8.0
layer Ensemble: Idol, Shape 1 2, Level 1 75, Tune 1 -0.04, Shape 2 2, Level 2 75, Tune 2 0.05, Noise 2, Colour 1.2, Drift 8, mix 0, level -1.5, drive 5, amp 0.55 1 100 1.2, voices 2, detune 7, to f1
layer Violas: Idol, Shape 1 2.6, Level 1 70, Width 1 35, Shape 2 2, Level 2 50, Tune 1 -0.04, Tune 2 0.04, Drift 8, mix -2, level 1.5, octave -1, amp 0.7 1 100 1.3, to f1, pan -20
layer Rosin: Strings / Bowed / Gut, Speed 24, Force 35, Rosin 70, Body mix 80, mix -2, level 2.0, amp 0.5 1 100 1, to f2, pan 25
layer Cellos: Idol, Shape 1 2, Level 1 70, Shape 2 0, Level 2 90, Tune 2 0.03, Drift 6, mix -6, level -8.2, octave -1, amp 1.1 1 100 1.8, to f1
tie Ensemble > Rosin vocode 85, bands 24
tie Ensemble > Violas ring 60, bias 35
lfo 1: Sine, rate 0.43
lfo 2: Sine, rate 5.4, rise 1.5
lfo 3: Sine, rate 0.071
route lfo 1 > Ensemble.Width 1 14, both
route lfo 1 > Violas.Width 1 22, both
route lfo 2 > Ensemble.fine 1.5, both
route lfo 3 > f1.cutoff 7, both
route lfo 3 > Rosin.level 9, both
random 1: rate 0.9, smooth 70, seed 151
random 2: rate 0.37, smooth 60, seed 152
route random 1 > Ensemble.fine 1, both
route random 1 > Violas.level 5, both
route random 2 > f1.cutoff 5, both
route random 2 > Ensemble.attack 6, both
route velocity > f1.cutoff 16
route wheel > f1.cutoff 36
route wheel > f2.cutoff 20
route wheel > Rosin.level 14
route wheel > Violas.level 12
env 2: attack 0.9, decay 2, sustain 60, release 1.2
route env 2 > f1.cutoff 11
filter 1: OTA low-pass 24, cutoff 780, reso 12, drive 8, key follow 60
filter 2: State low-pass, cutoff 3400, reso 5, drive 3
set filter routing Parallel
fx Chorus: Ensemble, voices 6, rate 0.55, depth 2.2, mix 32
fx Reverb: Plate, size 34, decay 2.6, mix 20
hold 6
set Drift 9, Analog 18, Voice spread 18, Width 45, Epic 30, Clip 0, Tail 45, Scale 5
fx Drive: Tape, amount 5.0, bias 33
fx EQ: Low cut 22 0 0.7, High shelf 10000 -4.6 0.7
macro Rosin: Rosin.level by 12, Rosin.Force to 80, Rosin.Speed to 60, f2.cutoff to 10000, Ensemble.level by -9
macro Brighter: f1.cutoff to 5200, f2.cutoff to 9000, Ensemble.Shape 1 to 2.6, Violas.Shape 1 to 2.2
macro Violas: Violas.level by 10, Violas.octave to 0, Violas.Shape 1 to 1, Ensemble.level by -6
macro Slow hands: Ensemble.attack to 5, Violas.attack to 4, Rosin.attack to 3, Cellos.attack to 6, env 2.attack to 6, Rosin.level by -9
macro Seasick: lfo 1.rate to 4, Chorus.depth to 14, Chorus.mix to 70
macro Octaves: Violas.octave to 1
macro Attic: f1.cutoff to 260, f1.drive to 20
macro Ballroom: Reverb.mix to 60, Reverb.decay to 8
)",
R"(Candle Choir
Voices round one candle, breathing where they like. Chords in the middle; the wheel opens the mouths.
pad, choir, warm, intimate, sacred
main -5.6
layer Women: Choir / Alto / Breath / from U / to A, Count 3, Scatter 10, Air 35, Timing 90, Vibrato 14, mix 0, level 2.0, amp 0.5 1 100 1.1, to f1, pan 20
layer Men: Choir / Tenor / Soft / from U / to O, Count 2, Scatter 9, Air 20, Vibrato 12, mix -3, level 0.4, octave -1, amp 0.7 1 100 1.2, to f1, pan -20
layer Wax: Idol, Shape 1 1.3, Level 1 80, Tune 1 -0.05, Shape 2 1, Level 2 60, Tune 2 0.05, Drift 10, mix -2, level 1.4, drive 4, amp 0.6 1 100 1.4, to f1
layer Flame: Idol, Level 1 0, Noise 100, Colour 1, Drift 10, mix -9, level -8.9, amp 0.8 1 100 1, to f2
layer Nave floor: Idol, Shape 1 0, Level 1 100, Shape 2 1, Level 2 25, Tune 2 0.06, Drift 6, mix -11, level -11.7, octave -2, amp 1.8 1 100 2.5, to effects
tie Wax > Women ring 25, bias 70
tie Women > Flame vocode 80, bands 26, unvoiced 20
tie Men > Wax duck 20, threshold -36
lfo 1: Sine, rate 0.083
lfo 2: Sine, rate 0.061, phase 130
random 1: rate 7.3, smooth 60, seed 161
random 2: rate 0.45, smooth 70, seed 162
route random 1 > Flame.level 11, both
route random 1 > Women.fine 4, both
route random 2 > Women.Vowel 45
route random 2 > Men.level 7, both
route random 2 > f1.cutoff 5, both
route lfo 1 > Women.level 5, both
route lfo 2 > Men.Vowel 40
route velocity > f1.cutoff 13
route velocity > Women.Tension 25
route wheel > Women.Vowel 70
route wheel > f1.cutoff 18
filter 1: State low-pass, cutoff 1900, reso 8, drive 5, key follow 40
filter 2: State low-pass, cutoff 4200, reso 5, drive 3
set filter routing Parallel
fx Chorus: Ensemble, voices 3, rate 0.19, depth 3, mix 16
fx Reverb: Hall, size 48, decay 3.6, mix 26
hold 6
set Drift 20, Analog 25, Voice spread 16, Width 45, Epic 40, Clip 0, Tail 55, Scale 7
fx Drive: Tube, amount 5.0
fx EQ: Low cut 22 0 0.7, High shelf 11000 -4.2 0.7
macro Women: Women.level by 6, Women.Vowel to 70
macro Men: Men.level by 9, Men.Throat to -4
macro Wax: Wax.level by 9, Wax.Shape 1 to 2
macro Draught: Flame.level by 17
macro Crowd: Women.Count to 6, Men.Count to 6, Women.Scatter to 30
macro Whispered: Women.Air to 100, Men.Air to 100, Wax.level by -14
macro Blown out: f1.cutoff to 300, Flame.level by -20
macro Transept: Reverb.mix to 65, Reverb.decay to 11
)",
R"(Faded Postcard
A holiday nobody remembers properly: soft keys, soft brass, sun damage. The wheel adds wobble.
pad, lo-fi, nostalgic, soft, tape
main -5.7
layer Tine: Flame / Algorithm 5, Level 1 85, Level 2 22, Ratio 2 1, Level 3 45, Ratio 3 1, Level 4 12, Ratio 4 7, Depth 35, Drift 4, mix -2, level 2.0, op2 0:1 1.2:0.25 4:0.1, amp 0.04 3 65 1.3, to f1, pan 15
layer Sun: Idol, Shape 1 1.7, Level 1 75, Tune 1 -0.03, Shape 2 1.5, Level 2 75, Tune 2 0.05, Noise 5, Colour 1.4, Drift 8, mix 0, level -1.6, drive 5, amp 0.35 1 100 1.3, to f1, pan -15
layer Sea: Idol, Level 1 0, Noise 100, Colour 0.9, Drift 8, mix -13, level -11.1, amp 1.5 1 100 1.3, to f2
layer Attic floor: Idol, Shape 1 0.3, Level 1 100, Drift 8, mix -7, level -10.0, octave -1, amp 0.5 4 55 1.6, to effects
layer Damage: Idol, Shape 1 1.6, Level 1 50, Noise 80, Colour 0, octave -4, mute, amp 0.3 1 100 1
tie Damage > Tine ring 50, bias 70
tie Sun > Sea vocode 50, bands 24, unvoiced 50
tie Tine > Sun fm 9, range 1
lfo 1: Sine, rate 0.62
lfo 2: Sine, rate 6.1
lfo 3: Sine, rate 0.097
random 1: rate 1.4, smooth 70, seed 171
random 2: rate 0.6, smooth 60, seed 172
route lfo 1 > Sun.fine 1, both
route lfo 1 > Tine.fine 1, both
route lfo 2 > Sun.fine 1, both
route lfo 2 > Tine.fine 1, both
route lfo 3 > Sea.level 12, both
route lfo 3 > f1.cutoff 6, both
route random 1 > Sun.fine 1, both
route random 1 > Tine.level 4, both
route random 2 > f1.cutoff 6, both
route random 2 > Sun.attack 8, both
route velocity > f1.cutoff 14
route velocity > Tine.Depth 15
route wheel > lfo 1.rate 22
route wheel > Delay.mix 25
route wheel > f1.cutoff 12
filter 1: Ladder low-pass 12, cutoff 1000, reso 16, drive 9, key follow 55
filter 2: OTA band-pass, cutoff 900, reso 10
set filter routing Parallel
fx Drive: Tape, amount 8, bias 34, tone 9000
fx Delay: Tape, ms, Ping-pong, 1 time 0.36, 1 level 55, feedback 32, waver 28, high cut 3200, mix 14
fx Reverb: Spring, size 18, decay 1.8, mix 18
hold 6
set Drift 6, Analog 18, Voice spread 12, Width 35, Epic 30, Clip 0, Tail 50, Scale 4
fx EQ: Low cut 22 0 0.7, High shelf 11000 -3.6 0.7
macro Sun: f1.cutoff to 3800, Sun.level by 3
macro Damage: Damage>Tine.bias to 0, Drive.amount to 20
macro Sea: Sea.level by 19
macro Tines: Tine.level by 10, Tine.Depth to 85, Tine.Level 4 to 55, Sun.level by -6
macro Wobble: Sun.fine by 25, Tine.fine by -25, Delay.waver to 100, lfo 1.rate to 2.5
macro Evening: f1.cutoff to 320, Tine.octave to -1, Attic floor.level by 5
macro Children: Tine.octave to 1, Sun.octave to 1
macro Long ago: Delay.mix to 55, Reverb.mix to 55
)",
R"(Winter Brass
Horns across a frozen valley, swelling as they are answered. Play big chords; the wheel is the crescendo.
pad, brass, epic, slow, analog
main -7.9
layer Horns: Idol, Shape 1 2, Level 1 80, Tune 1 -0.06, Shape 2 2, Level 2 80, Tune 2 0.06, Noise 1, Drift 5, mix 0, level 1.8, drive 6, amp 0.22 1 100 0.7, to f1, pan -15
layer Lips: Breath / Lips / Slurred, Pressure 3.4, Bell 180, Hiss 10, Vibrato 5, mix -4, level -0.7, octave -1, amp 0.3 1 100 0.7, to f1, pan 20
layer Tubas: Idol, Shape 1 1.8, Level 1 90, Sub 40, Drift 5, mix -6, level -3.2, octave -2, drive 6, amp 0.3 1 100 0.8, to f1
layer Snow: Codex / Brass Swell / Spectral, Frame 10, Spread 2, mix -2, level 0.2, octave 0, amp 1 1 100 1.4, voices 3, detune 10, to f2
layer Answer: Idol, Shape 1 2, Level 1 80, Tune 1 -0.05, Shape 2 2.2, Level 2 60, Tune 2 0.05, Drift 5, mix -3, level 2.0, delay 2.6, drive 5, amp 0.7 2.4 45 1.6, to f2, pan 45
tie Horns > Lips ring 65, bias 40
tie Lips > Snow vocode 80, bands 26
tie Tubas > Horns fm 6, range 1, tone 700
env 2: attack 0.8, decay 2.5, sustain 55, release 0.7, velocity 60
route env 2 > f1.cutoff 26
route env 2 > Snow.Frame 70
lfo 1: Sine, rate 4.9, rise 1.8
lfo 2: Sine, rate 0.089
random 1: rate 1.1, smooth 70, seed 181
random 2: rate 0.5, smooth 60, seed 182
route lfo 1 > Horns.fine 4, both
route lfo 2 > f1.cutoff 6, both
route lfo 2 > Snow.level 8, both
route random 1 > Horns.fine 5, both
route random 1 > Lips.Pressure 4, both
route random 2 > env 2.attack 8, both
route random 2 > f1.cutoff 5, both
route random 2 > Tubas.level 4, both
route velocity > f1.cutoff 28
route velocity > Horns.drive 20
route wheel > f1.cutoff 38
route wheel > Horns.level 8
route wheel > Snow.level 14
route wheel > Horns.drive 25
filter 1: Ladder low-pass 24, cutoff 420, reso 14, drive 10, key follow 55
filter 2: OTA low-pass 12, cutoff 3000, reso 8, drive 3
set filter routing Parallel
fx Chorus: Ensemble, voices 4, rate 0.27, depth 2.6, mix 20
fx Reverb: Hall, size 66, decay 3.8, mix 24
hold 6
set Drift 18, Analog 31, Voice spread 25, Width 45, Epic 40, Clip 0, Tail 55, Scale 7, Bass 18, Punch 40, Drop 7, Length 3, Sub tune 48
fx Drive: Transformer, amount 5.0, bias 23
fx EQ: Low cut 22 0 0.7, High shelf 10500 -5.6 0.7
macro Crescendo: f1.cutoff to 3600, Horns.drive to 16, Snow.level by 6, Bass to 45
macro Tubas: Tubas.level by 10, Tubas.drive to 16
macro Snow: Snow.level by 10, f2.cutoff to 9000, Snow.octave to 1
macro Real lips: Lips.level by 9, Lips.Pressure to 5.5
macro Stab: env 2.attack to 0.02, env 2.sustain to 0, env 2.decay to 0.4, Horns.attack to 0.01, Lips.attack to 0.02, Horns.sustain to 20, Horns.decay to 0.6, Tubas.attack to 0.01
macro Muted: f1.reso to 65, f1.cutoff to 620, Tubas.level by -10
macro Sour horns: Horns.Tune 2 to 0.6, Lips.Growl to 60
macro Valley: Reverb.mix to 60, Reverb.decay to 9, Epic to 100, Answer.level by 6
)",
    };
}
