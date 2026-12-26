#pragma once
// Cabal: factory presets, pads. How they are written: CabalPresets.h. For chords; harder playing opens the filter, the wheel does it by hand.
namespace cnc::factory
{
    inline const char* const kPads[] = {
R"(Amber Strings
The string machine in the corner of a studio that closed in winter. Wide chords; the wheel opens it.
pad, strings, warm, vintage, analog
main -11.0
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
set Drift 9, Analog 18, Voice spread 18, Width 45, Epic 36, Clip 0, Tail 45, Scale 5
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
set Voices 9
set OTT 38
)",
R"(Candle Choir
Voices round one candle, breathing where they like. Chords in the middle; the wheel opens the mouths.
pad, choir, warm, intimate, sacred
main -6.5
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
set Drift 20, Analog 25, Voice spread 16, Width 45, Epic 46, Clip 0, Tail 55, Scale 7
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
set Voices 9
set OTT 38
)",
R"(Faded Postcard
A holiday nobody remembers properly: soft keys, soft brass, sun damage. The wheel adds wobble.
pad, lo-fi, nostalgic, soft, tape
main -10.2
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
set Drift 6, Analog 18, Voice spread 12, Width 35, Epic 36, Clip 0, Tail 50, Scale 4
fx EQ: Low cut 22 0 0.7, High shelf 11000 -3.6 0.7
macro Sun: f1.cutoff to 3800, Sun.level by 3
macro Damage: Damage>Tine.bias to 0, Drive.amount to 20
macro Sea: Sea.level by 19
macro Tines: Tine.level by 10, Tine.Depth to 85, Tine.Level 4 to 55, Sun.level by -6
macro Wobble: Sun.fine by 25, Tine.fine by -25, Delay.waver to 100, lfo 1.rate to 2.5
macro Evening: f1.cutoff to 320, Tine.octave to -1, Attic floor.level by 5
macro Children: Tine.octave to 1, Sun.octave to 1
macro Long ago: Delay.mix to 55, Reverb.mix to 55
route velocity > Tine.level 22
route velocity > Sun.level 22
set Voices 6
set OTT 38
)",
R"(Winter Brass
Horns across a frozen valley, swelling as they are answered. Play big chords; the wheel is the crescendo.
pad, brass, epic, slow, analog
main -10.1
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
set Drift 18, Analog 31, Voice spread 25, Width 45, Epic 46, Clip 0, Tail 55, Scale 7, Bass 18, Punch 40, Drop 7, Length 3, Sub tune 48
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
set Voices 7
set OTT 38
)",
R"(Glass Cathedral
A clear, wide pad with a slow shimmer. Open chords.
pad, glass, airy, ethereal
main -12.7
layer Glass: Codex / Glass Flute / Spectral, Frame 20, Spread 3, mix 0, level 2.0, amp 0.7 1 100 2, voices 5, detune 14, to f1
layer Halo: Codex / Glass Rim / Spectral, Frame 50, octave 1, mix -12, level -9.3, amp 1.8 1 100 2.5, to effects
layer Warm: Idol, Shape 1 1, Level 1 80, Shape 2 1, Level 2 60, Tune 2 0.07, Drift 8, mix -5, level -4.3, amp 0.9 1 100 2, to f1
layer Air: Choir / High / Breath / from U / to A, Count 3, Air 80, mix -13, level -4.1, amp 1.2 1 100 2, to effects
filter 1: State low-pass, cutoff 3200, reso 10, key follow 40
lfo 1: Sine, rate 0.11
route lfo 1 > Glass.Frame 40
route lfo 1 > f1.cutoff 8, both
route wheel > f1.cutoff 25
fx Chorus: Ensemble, voices 4, rate 0.25, depth 3, mix 24
fx Reverb: Hall, size 55, decay 4, mix 28
hold 6
fx Drive: Tape, amount 2
random 1: rate 2.2, smooth 48, seed 480
route random 1 > Glass.fine 2, both
route random 1 > Halo.level 4, both
route velocity > f1.cutoff 18
macro Shimmer: Halo.level by 10
macro Warmth: Warm.level by 7, f1.cutoff to 1200
macro Choral: Air.level by 9
macro Swell: Glass.attack to 3, Warm.attack to 3.5
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Heat: Drive.amount to 25, Drive.output to -6
macro Bloom: Glass.attack to 8, Halo.attack to 9
macro Detune: Glass.fine to 30, Halo.fine to -40
set Drift 7, Voice spread 11
route velocity > Glass.level 22
route velocity > Air.level 22
set Voices 10
set Epic 32, OTT 38
)",
R"(Ashen Strings
A tired string section in a burned house. Minor chords.
pad, strings, dark, melancholy
main -5.5
layer High: Strings / Bowed / Steel / Two / Apart 14, Speed 18, Force 40, Rosin 60, Body mix 70, mix 0, level 2.0, amp 0.6 1 100 1.4, to f1, pan 20
layer Low: Strings / Bowed / Gut / Two / Apart 40, Speed 15, Force 45, Rosin 65, Body mix 80, octave -1, mix -2, level -0.2, amp 0.8 1 100 1.5, to f1, pan -20
layer Pad: Idol, Shape 1 2, Level 1 70, Shape 2 2, Level 2 60, Tune 2 0.1, Drift 9, mix -8, level -10.5, amp 1 1 100 1.8, to f1
layer Dust: Noise / Vinyl, Grain 30, Colour 45, mix -20, level -21.3, amp 0.5 1 100 1.5
filter 1: OTA low-pass 24, cutoff 1700, reso 10, drive 6, key follow 50
lfo 1: Sine, rate 5.1, rise 1.4
route lfo 1 > High.fine 7, both
random 2: rate 0.5, smooth 70, seed 218
route random 2 > High.Force 15, both
route random 2 > f1.cutoff 6, both
route velocity > f1.cutoff 15
route wheel > f1.cutoff 30
fx Reverb: Hall, size 42, decay 2.8, mix 22
hold 6
fx Drive: Tape, amount 2
random 1: rate 3.5, smooth 60, seed 481
route random 1 > High.fine 2, both
route random 1 > Low.level 4, both
macro Brighter: f1.cutoff to 6000
macro Tremble: lfo 1.rate to 9, High.Force to 75
macro Low players: Low.level by 7
macro Ballroom: Reverb.mix to 55, Reverb.decay to 7
macro Heat: Drive.amount to 24, Drive.output to -6
macro Bloom: High.attack to 8, Low.attack to 9
macro Detune: High.fine to 45, Low.fine to -30
macro Spread: High.pan to -55, Low.pan to 55
set Drift 13, Voice spread 12
set Voices 6
set Epic 32, OTT 38
)",
R"(Moonlit Pipes
Soft flutes in thirds over a breathing bed.
pad, flute, soft, fantasy
main -9.7
layer Flute: Breath / Flute, Pressure 0.45, Vibrato 14, Hiss 30, mix 0, level 2.0, amp 0.4 1 100 1, to f1
layer Alto: Breath / Flute, Pressure 0.4, Vibrato 10, Hiss 35, octave -1, mix -3, level -0.8, amp 0.6 1 100 1.2, to f1
layer Bed: Idol, Shape 1 1, Level 1 80, Tune 1 -0.06, Shape 2 1, Level 2 80, Tune 2 0.06, octave -1, mix -7, level -10.3, amp 1 1 100 2
layer Stars: Legion / Sparks, Scatter 70, Density 15, Filter 90, octave 2, mix -18, level 6.0, amp 1 1 100 2, to effects
filter 1: State low-pass, cutoff 3500, reso 8, key follow 40
random 2: rate 0.6, smooth 70, seed 219
route random 2 > Flute.fine 5, both
route random 2 > Alto.level 12, both
route wheel > Flute.Pressure 30
route wheel > f1.cutoff 20
fx Delay: Clean, ms, 1 time 0.42, 1 level 40, feedback 30, mix 10
fx Reverb: Plate, size 44, decay 3.4, mix 28
hold 6
fx Drive: Tape, amount 2
random 1: rate 2.8, smooth 49, seed 482
route random 1 > Flute.fine 2, both
route random 1 > Alto.level 4, both
route velocity > f1.cutoff 16
macro Breathy: Flute.Hiss to 75, Alto.Hiss to 75
macro Night sky: Stars.level by 11
macro Low bed: Bed.level by 7
macro Far valley: Delay.mix to 30, Reverb.mix to 55
macro Muffle: f1.cutoff to 282
macro Heat: Drive.amount to 26, Drive.output to -6
macro Bloom: Flute.attack to 8, Alto.attack to 9
macro Detune: Flute.fine to 35, Alto.fine to -30
set Drift 9, Voice spread 14
set Epic 32, OTT 38
)",
R"(Iron Hymn
Heavy synth brass that swells like an army at prayer.
pad, brass, epic, cinematic
main -12.8
layer Brass: Idol, Shape 1 2, Level 1 85, Tune 1 -0.09, Shape 2 2, Level 2 85, Tune 2 0.09, mix 0, level 2.0, amp 0.25 1 100 1, voices 3, detune 9, to f1
layer Octave: Idol, Shape 1 2, Level 1 80, Shape 2 3, Level 2 50, Width 2 35, octave -1, mix -3, level 1.6, amp 0.3 1 100 1.1, to f1
layer Horns: Legion / War horns, Section 50, Blow 40, Growl 20, mix -8, level 5.0, amp 0.4 1 100 1, to f1
layer Sub: Idol, Shape 1 0, Level 1 100, octave -2, mix -10, level -8.2, amp 0.3 1 100 1
filter 1: Ladder low-pass 24, cutoff 800, reso 15, drive 8, key follow 50
env 2: attack 0.5, decay 1.5, sustain 55, release 1
route env 2 > f1.cutoff 28
route velocity > f1.cutoff 15
route wheel > f1.cutoff 25
fx Drive: Tape, amount 5
fx Chorus: Ensemble, voices 3, rate 0.3, depth 2.5, mix 20
fx Reverb: Hall, size 40, decay 2.8, mix 20
hold 6
random 1: rate 2.8, smooth 66, seed 483
route random 1 > Brass.fine 2, both
route random 1 > Octave.level 4, both
macro Fanfare: env 2.attack to 0.05, Brass.attack to 0.02
macro Blaze: f1.cutoff to 4500
macro Real horns: Horns.level by 9
macro Cathedral: Reverb.mix to 55, Reverb.decay to 8
macro Heat: Drive.amount to 23, Drive.output to -6
macro Bloom: Brass.attack to 8, Octave.attack to 9
macro Detune: Brass.fine to 35, Octave.fine to -30
macro Spread: Brass.pan to -55, Octave.pan to 55
set Drift 6, Voice spread 8
route velocity > Horns.level 22
route velocity > Brass.level 22
route velocity > f1.cutoff 35
set Voices 10
set Epic 32, OTT 38
)",
R"(Fog Voices
Voices with no words, very soft, coming and going.
pad, voices, soft, dark
main -7.8
layer Near: Choir / Alto / Breath / from U / to O, Count 4, Scatter 16, Air 55, mix 0, level -1.7, amp 1.2 1 100 2, to f1, pan -25
layer Far: Choir / Tenor / Breath / from O / to U, Count 5, Scatter 24, Air 65, mix -3, level 2.0, amp 2 1 100 2.5, to f1, pan 25
layer Glow: Idol, Shape 1 0, Level 1 90, Shape 2 1, Level 2 30, Tune 2 0.05, octave -1, mix -8, level -10.3, amp 1.5 1 100 2.5
layer Mist: Noise / Space, Colour 55, Movement 50, mix -16, level -18.1, amp 2 1 100 2
filter 1: State low-pass, cutoff 2400, reso 8
lfo 1: Sine, rate 0.073
lfo 2: Sine, rate 0.097, phase 180
route lfo 1 > Near.level 30, both
route lfo 1 > Near.Vowel 35, both
route lfo 2 > Far.level 30, both
route wheel > Near.Vowel 60
route wheel > f1.cutoff 25
fx Chorus: Ensemble, voices 4, rate 0.14, depth 4, mix 22
fx Reverb: Hall, size 60, decay 5, mix 32
hold 6
fx Drive: Tape, amount 2
random 1: rate 3.0, smooth 58, seed 484
route random 1 > Near.fine 2, both
route random 1 > Far.level 4, both
route velocity > f1.cutoff 15
macro Clearer: Near.Air to 20, Far.Air to 30, f1.cutoff to 6000
macro Many: Near.Count to 8, Far.Count to 8
macro Glow: Glow.level by 8
macro Lost: f1.cutoff to 600, Reverb.mix to 60
macro Heat: Drive.amount to 18, Drive.output to -6
macro Bloom: Near.attack to 8, Far.attack to 9
macro Detune: Near.fine to 45, Far.fine to -30
macro Spread: Near.pan to -55, Far.pan to 55
set Drift 13, Voice spread 11
set Voices 8
set Epic 32, OTT 38
)",
R"(Tape Sanctum
A wobbly old polysynth; nostalgic and slightly seasick.
pad, vintage, tape, lofi
main -9.9
layer Saws: Idol, Shape 1 2, Level 1 75, Shape 2 3, Level 2 60, Width 2 40, Tune 2 0.12, Drift 16, mix 0, level 2.0, amp 0.35 1 100 1.2, to f1
layer Low: Idol, Shape 1 3, Level 1 70, Width 1 45, octave -1, Drift 14, mix -5, level -1.9, amp 0.5 1 100 1.3, to f1
layer Tape: Noise / Tape, Colour 40, Grain 10, Wobble 40, mix -18, level -17.4, amp 0.2 1 100 1
layer Bell: Codex / Glass Flute / Spectral, Frame 60, octave 1, mix -15, level -10.3, amp 0.02 2 20 1.5, to effects
filter 1: OTA low-pass 24, cutoff 1400, reso 18, drive 9, key follow 50
lfo 1: Sine, rate 0.55
lfo 2: Sine, rate 6.8
route lfo 1 > Saws.fine 9, both
route lfo 1 > Low.fine 7, both
route lfo 2 > Saws.fine 2.5, both
route lfo 1 > f1.cutoff 5, both
route wheel > f1.cutoff 30
fx Drive: Tape, amount 8
fx Chorus: Ensemble, voices 2, rate 0.5, depth 4, mix 35
fx Reverb: Plate, size 30, decay 2.2, mix 18
hold 6
random 1: rate 1.0, smooth 40, seed 485
route random 1 > Saws.fine 2, both
route random 1 > Low.level 4, both
route velocity > f1.cutoff 17
macro Warped: lfo 1.rate to 2.4, Saws.Tune 2 to 0.4
macro Open: f1.cutoff to 6000
macro Keys: Bell.level by 11
macro Worn out: f1.cutoff to 500, Tape.level by 10
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Heat: Drive.amount to 23, Drive.output to -6
macro Bloom: Saws.attack to 8, Low.attack to 9
macro Detune: Saws.fine to 35, Low.fine to -40
set Drift 13, Voice spread 15
set Epic 32, OTT 38
)",
R"(Frost Chorale
Cold, bright and still; high chords ring like ice.
pad, cold, bright, winter
main -10.2
layer Ice: Codex / Glass Rim / Spectral, Frame 10, Spread 2, mix -1, level 0.5, amp 0.6 1 100 2.2, voices 4, detune 8, to f1
layer Choir: Choir / High / Soft / from I / to E, Count 4, Scatter 9, Air 40, mix -4, level 2.0, amp 0.9 1 100 2, to f1
layer Bells: Iron / Bell / Glass / Mallet / Rings on, Hardness 35, Decay 4, octave 1, mix -12, level -8.3, amp 0.001 2.5 0 2, to effects
layer Under: Idol, Shape 1 0, Level 1 100, Shape 2 1, Level 2 30, Tune 2 0.04, octave -1, mix -8, level -5.3, amp 1.2 1 100 2
filter 1: State high-pass, cutoff 160, reso 8
lfo 1: Sine, rate 0.14
route lfo 1 > Ice.Frame 30
route lfo 1 > Choir.Vowel 30, both
route velocity > Bells.level 20
fx Delay: Dark, ms, 1 time 0.5, 1 level 40, feedback 35, mix 12
fx Reverb: Hall, size 50, decay 4.5, mix 30
hold 6
fx Drive: Tape, amount 2
random 1: rate 1.2, smooth 61, seed 486
route random 1 > Ice.fine 2, both
route random 1 > Choir.level 4, both
macro Thaw: Under.level by 8, Choir.octave to -1
macro Snowfall: Bells.level by 11
macro Voices: Choir.level by 7
macro Glacier: Reverb.mix to 60, Reverb.decay to 10
macro Muffle: f1.cutoff to 348
macro Heat: Drive.amount to 20, Drive.output to -6
macro Bloom: Ice.attack to 8, Choir.attack to 9
macro Detune: Ice.fine to 30, Choir.fine to -40
set Drift 10, Voice spread 15
set Epic 32, OTT 38
)",
    };
}
