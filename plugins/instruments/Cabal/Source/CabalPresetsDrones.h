#pragma once
// Cabal: factory presets, drones. How they are written: CabalPresets.h. In tune, held for as long as you like; the wheel opens each of them.
namespace cnc::factory
{
    inline const char* const kDrones[] = {
R"(Iron Meridian
A bowed rail that goes round the world and comes back warmer. Low keys; the wheel leans on the bow.
drone, metal, bowed, dark, cinematic
main -2.7
layer Rail: Strings / Bowed / Steel / Two / Apart 14, Speed 14, Force 55, Rosin 60, Place 8, Size -7, Body mix 60, mix 0, level -2.5, octave -1, amp 1.6 1 100 2.6, to f1, pan -20
layer Core: Idol, Shape 1 2, Level 1 75, Tune 1 -0.07, Shape 2 2, Level 2 75, Tune 2 0.07, Sub 35, Noise 3, Drift 10, mix -2, level -5.8, octave -2, drive 7, amp 1.4 1 100 2.6, to f1
layer Plate: Iron / Bar / Steel / Hand / Rings on, Hardness 20, Decay 9, Damping 25, mix -2, level 2.0, octave -1, amp 1.5 1 100 3, to f2, pan 30
layer Breeze: Idol, Level 1 0, Noise 100, Colour 1, Drift 10, mix -10, level -12.1, amp 2 1 100 2, to f2
tie Rail > Plate excite 90, own 0, focus 60, after 14
tie Core > Rail ring 60, bias 45
tie Core > Breeze vocode 70, bands 30, unvoiced 15
random 1: rate 0.8, smooth 70, seed 41
random 2: rate 0.23, smooth 60, seed 42
route random 1 > Rail.Speed 16, both
route random 1 > Rail.Force 14, both
route random 1 > Core.fine 7, both
route random 2 > f1.cutoff 9, both
route random 2 > Plate.level 8, both
lfo 1: Sine, rate 0.053
lfo 2: Sine, rate 0.081, phase 120
route lfo 1 > Rail.level 7, both
route lfo 1 > f1.cutoff 8, both
route lfo 2 > Core.level 7, both
route lfo 2 > Rail.Place 18, both
route lfo 2 > Breeze.level 9, both
route wheel > f1.cutoff 28
route wheel > Rail.Force 25
route velocity > f1.cutoff 9
filter 1: Ladder low-pass 24, cutoff 620, reso 20, drive 9, key follow 40
filter 2: State low-pass, cutoff 3800, reso 5, drive 4
set filter routing Parallel
fx Reverb: Hall, size 70, decay 5, mix 24
hold 8
set Drift 20, Analog 35, Voice spread 20
fx Drive: Tube, amount 5.8
fx EQ: Low cut 22 0 0.7, High shelf 11166 -4.8 0.7
macro Bow: Rail.level by 7, Rail.Force to 85
macro Core: Core.level by 6, f1.cutoff to 1100
macro Plate: Plate.level by 11, Rail.level by -7, Core.level by -5
macro Octave up: Rail.octave to 0, Plate.octave to 0
macro Glare: f1.cutoff to 5000, Rail.Place to 2
macro Rust: Core.drive to 22, f1.drive to 20, f1.level to -4
macro Shadow: f1.cutoff to 190, Breeze.level by -14, Deep.level by 6, Bass to 65
macro Orbit: Reverb.mix to 65, Reverb.decay to 14
layer Deep: Idol, Shape 1 0, Level 1 100, Shape 2 0, Level 2 45, Tune 2 0.05, Drift 8, octave -2, mix -4, level -6.9, amp 2.5 1 100 3, to direct
lfo 3: Sine, rate 0.031, phase 210
route lfo 3 > Deep.level 9, both
route random 2 > Deep.level 7, both
set Bass 35, Sub tune 36, Drop 8, Length 3.5, Epic 46, Scale 7, Clip 0
set Voices 7
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set OTT 40
)",
R"(Monk Under Stone
One man, one note, and the room that has learned it. The wheel lets the overtones out.
drone, voice, throat, ritual, deep
main -4.5
layer Monk: Choir / Bass / Soft / Chant / from O / to E, Count 2, Throat -5, Tension 80, Air 15, Scatter 6, Vibrato 6, velocity 85, mix 0, level -3.4, octave -1, amp 0.7 1 100 1.4, to f1
layer Chest: Idol, Shape 1 2.3, Level 1 70, Tune 1 -0.05, Shape 2 2, Level 2 60, Tune 2 0.05, Width 1 30, Noise 5, Colour 0.8, Drift 10, velocity 85, mix -3, level -9.7, octave -2, drive 6, amp 0.9 1 100 1.6, to f1
layer Overtone: Idol, Shape 1 0.1, Level 1 90, Drift 10, mix -8, level -19.6, octave 2, amp 2.2 1 100 1.2, to effects, pan 20
layer Stone: Iron / Drum / Stone / Hand / Rings on, Hardness 20, Decay 3, Damping 30, Size -5, mix -4, level -1.1, octave -1, amp 1.2 1 100 2.5, to f2, pan -25
layer Bowl: Codex / Low Monk / Spectral, Frame 40, Spread 2, mix -7, level -14.3, octave -1, amp 2.6 1 100 2.6, voices 3, detune 9, to f2
tie Monk > Stone excite 80, own 0, after 12
tie Chest > Monk ring 80, bias 30
tie Monk > Bowl vocode 60, bands 24
tie Monk > Overtone ring 80, bias 30
steps 1: rate 2 bars, count 9, smooth 40, values 0 0.4167 0.5833 0.3333 0.8333 0.5833 1 0.3333 0.5833
route steps 1 > Overtone.semitone to 12
random 1: rate 0.6, smooth 70, seed 81
random 2: rate 0.21, smooth 50, seed 82
route random 1 > Monk.fine 10, both
route random 1 > Monk.Vowel 40
route random 2 > f1.cutoff 9, both
route random 2 > Bowl.Frame 35, both
route random 2 > Overtone.level 11, both
lfo 1: Sine, rate 0.067
lfo 2: Sine, rate 0.043, phase 80
route lfo 1 > Monk.level 6, both
route lfo 2 > Chest.level 7, both
route lfo 1 > Bowl.level 9, both
route wheel > Overtone.level 18
route wheel > Wheel.level 14
route wheel > Monk.Vowel 55
route wheel > f1.cutoff 15
filter 1: Vowel Ah to Oh, cutoff 500, reso 30, mix 55, drive 6
filter 2: Ladder low-pass 12, cutoff 900, reso 18, drive 7
set filter routing Parallel
fx Compressor: threshold -14, ratio 3, attack 30, release 180, makeup 2
fx Reverb: Cave, size 50, decay 5, mix 26
hold 8
set Drift 22, Analog 33, Voice spread 12
fx EQ: Low cut 22 0 0.7, High shelf 11500 -3.6 0.7
macro Overtones: Overtone.level by 16
macro Brothers: Monk.Count to 8, Monk.Scatter to 28, Monk.level by 4
macro Chest: Chest.level by 6, Chest.drive to 12
macro Bowl: Bowl.level by 12
macro Growl: Monk.Tension to 100, Monk.drive to 18, Monk.Throat to -12
macro Nuns: Monk.octave to 0, Monk.Throat to 3, Bowl.octave to 0
macro Buried: f1.cutoff to 90, f2.cutoff to 260, Overtone.level by -20, Deep.level by 6, Bass to 55
macro Sanctum: Reverb.mix to 65, Reverb.decay to 13
layer Deep: Idol, Shape 1 0, Level 1 100, Shape 2 0, Level 2 45, Tune 2 0.04, Drift 8, octave -2, mix -5, level -15.4, amp 3 1 100 3, to direct
layer Wheel: Legion / Hurdy-gurdy, Brightness 35, Body 65, Buzz 25, velocity 90, mix 8, level -1.3, octave 0, amp 1.8 1 100 1.6, to effects, pan 25
layer Rust: Legion / Forged iron, Kind 10, Tone 55, Tension 65, velocity 90, mix 2, level 2.0, octave 0, amp 0.8 1 100 2.0, to effects, pan -35
tie Monk > Wheel vocode 45, bands 24
route lfo 2 > Deep.level 8, both
route random 2 > Deep.level 6, both
set Bass 35, Sub tune 34, Drop 5, Length 4, Epic 51, Scale 9, Clip 0
set Voices 6
fx Drive: Tape, amount 4
set OTT 40
)",
R"(Black Harmonium
Leaky reeds and tired bellows, played by nobody in particular. The wheel pumps harder.
drone, organ, reed, folk, dark, chord
main -2.2
layer Reeds: Breath / Reed / Slurred, Pressure 3, Bell 60, Hiss 25, Stiffness 45, mix -1, level -4.7, octave -1, amp 0.5 1 100 0.8, to f1, pan -25
layer Free reed: Idol, Shape 1 2.4, Level 1 70, Tune 1 -0.08, Shape 2 2.6, Level 2 70, Tune 2 0.08, Width 1 22, Width 2 34, Noise 4, Colour 1.2, Drift 6, mix 0, level -6.3, drive 5, amp 0.4 1 100 0.8, to f1, pan 20
layer Pedal: Idol, Shape 1 1.6, Level 1 80, Sub 30, Drift 8, mix -4, level -10.6, octave -2, amp 0.6 1 100 1, to f2
layer Bellows: Idol, Level 1 0, Noise 100, Colour 0.8, Drift 6, mix -12, level -21.1, amp 0.7 1 100 0.9, to f2
layer Case: Iron / Plate / Wood / Hand / Rings on, Hardness 15, Decay 0.6, Damping 45, Size -10, mix -3, level 2.0, octave -1, amp 0.6 1 100 0.9, to f2
tie Free reed > Reeds ring 75, bias 30
tie Reeds > Case excite 80, own 0, after 14
tie Reeds > Bellows vocode 60, bands 22, unvoiced 35
tie Pedal > Free reed fm 6, range 1
random 1: rate 1.1, smooth 80, seed 91
random 2: rate 0.4, smooth 60, seed 92
lfo 1: Sine, rate 0.23
lfo 2: Sine, rate 0.31, phase 90
lfo 3: Sine, rate 0.047
route lfo 1 > Bellows.level 14, both
route lfo 1 > Free reed.level 5, both
route lfo 1 > f1.cutoff 6, both
route lfo 2 > Reeds.level 6, both
route lfo 3 > Pedal.level 7, both
route lfo 3 > Free reed.Width 1 22, both
route random 1 > Reeds.Pressure 5, both
route random 1 > Free reed.fine 6, both
route random 2 > f1.cutoff 7, both
route random 2 > Reeds.level 6, both
route wheel > lfo 1.rate 25
route wheel > f1.cutoff 24
route wheel > Free reed.level 5
route velocity > f1.cutoff 10
filter 1: OTA low-pass 12, cutoff 1300, reso 16, drive 8, key follow 50
filter 2: State low-pass, cutoff 1500, reso 6, drive 4
set filter routing Parallel
fx Chorus: Ensemble, voices 3, rate 0.31, depth 2.4, mix 18
fx Reverb: Room, size 40, decay 1.9, mix 20
hold 8
set Drift 14, Analog 33, Voice spread 21
fx Drive: Tape, amount 5.8, bias 30
fx EQ: Low cut 22 0 0.7, High shelf 9666 -5.0 0.7
macro Reeds: Reeds.level by 8, Reeds.Pressure to 4.5
macro Pedal: Pedal.level by 9, Deep.level by 5
macro Bellows: Bellows.level by 17, Case.level by 10
macro Fifths: Free reed.Tune 2 to 7.08
macro Seance: Chorus.mix to 80, Chorus.depth to 14, Chorus.rate to 0.9
macro Closed box: f1.cutoff to 260, f2.cutoff to 400
macro Bright stop: f1.cutoff to 6000, Free reed.octave to 1, Free reed.level by -3
macro Chapel: Reverb.mix to 60, Reverb.size to 70, Reverb.decay to 7
layer Deep: Idol, Shape 1 0, Level 1 100, Shape 2 0, Level 2 45, Tune 2 0.06, Drift 8, octave -2, mix -6, level -17.6, amp 1 1 100 1, to direct
route lfo 3 > Deep.level 8, both
route random 2 > Deep.level 6, both
set Bass 35, Drop 4, Length 2, Epic 40, Scale 4, Clip 0
set Voices 7
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set OTT 40
)",
R"(Nine Fathoms
A ring of bronze bowed under heavy water, sagging and recovering. Play low clusters; the wheel presses the bow.
drone, horror, bronze, water, bowed
main -8.2
layer Ring: Legion / Water rods, Water 30, Bow 0, Rods 50, velocity 85, mix 0, level -5.3, octave -1, amp 1.6 1 100 6, to f1, pan -20
layer Fifth ring: Legion / Water rods, Water 30, Bow 30, Rods 60, velocity 85, mix -4, level -2.4, semitone 7, octave -1, amp 2.6 1 100 6, to f1, pan 30
layer Hull: Idol, Shape 1 1.9, Level 1 80, Tune 1 -0.05, Shape 2 1.6, Level 2 80, Tune 2 0.05, Width 1 30, Noise 4, Drift 5, velocity 85, mix -1, level 2.0, octave -2, drive 8, amp 1.4 1 100 3, to f2
layer Bow: Idol, Shape 1 1.6, Level 1 80, Noise 8, Colour 0.5, octave -1, amp 1.2 2.6 60 1.4, loop, mute
layer Pressure: Breath / Lips / Slurred, Pressure 2, Growl 30, Bell 160, Hiss 20, velocity 85, mix -7, level -3.7, octave -2, amp 2 1 100 2, to f2
tie Bow > Ring excite 70
tie Hull > Fifth ring ring 65, bias 40
tie Ring > Pressure vocode 80, bands 20
random 1: rate 0.37, smooth 70, seed 361
random 2: rate 0.21, smooth 80, seed 362
lfo 1: Sine, rate 0.043
lfo 2: Sine, rate 0.069, phase 140
route random 1 > Bow.level 5, both
route random 2 > Ring.Water 18, both
route random 1 > Bow.decay 9, both
route random 2 > f2.cutoff 8, both
route lfo 1 > Fifth ring.level 9, both
route lfo 2 > f1.cutoff 10, both
route lfo 2 > Pressure.level 8, both
route velocity > f1.cutoff 16
route wheel > Ring.Bow 40
route wheel > Hull.drive 40
filter 1: State low-pass, cutoff 1700, reso 14, drive 7, key follow 40
filter 2: Ladder low-pass 24, cutoff 480, reso 30, drive 10, key follow 45
set filter routing Parallel
fx Drive: Tape, amount 5, bias 30
fx Reverb: Cave, size 48, decay 4, mix 20
fx EQ: Low cut 22 0 0.7, High shelf 9600 -4 0.7
hold 8
set Drift 14, Analog 26
macro Bow: Ring.Bow to 95, Ring.level by 4
macro Sagging: Ring.Water to 100, Fifth ring.Water to 100
macro Fifth: Fifth ring.level by 11
macro Hull: Hull.level by 8, f2.cutoff to 1300
macro Pressure: Pressure.level by 9, Pressure.Growl to 90, Pressure.Pressure to 4, Ring>Pressure.amount to 25, Hull.level by -10, Ring.level by -8, Fifth ring.level by -8, Deep.level by -5
macro Tritone: Fifth ring.semitone to 6, Fifth ring.level by 7, Fifth ring.Bow to 65
macro Buried: f1.cutoff to 260, f2.cutoff to 170, Deep.level by 6, Bass to 65
macro Trench: Reverb.mix to 65, Reverb.decay to 7.5
layer Deep: Idol, Shape 1 0, Level 1 100, Shape 2 0, Level 2 45, Tune 2 0.07, Drift 8, octave -2, mix -4, level 0.8, amp 2.5 1 100 3, to direct
lfo 3: Sine, rate 0.029, phase 260
route lfo 3 > Deep.level 10, both
route random 1 > Deep.fine 4, both
set Bass 35, Sub tune 34, Drop 6, Length 4, Epic 51, Scale 7.5, Clip 0
set Voices 6
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set OTT 40
)",
R"(Hollow Sun
A huge warm disc, and nothing at all inside it. The wheel turns up the light.
drone, warm, bright, space, chord
main -6.0
layer Disc: Idol, Shape 1 2, Level 1 75, Tune 1 -0.1, Shape 2 2, Level 2 75, Tune 2 0.1, Drift 6, velocity 100, mix 0, level 2.0, amp 2 1 100 3, voices 3, detune 15, to f1
layer Corona: Codex / Power Climb / Spectral, Frame 30, Spread 4, velocity 100, mix -4, level -0.5, amp 2.6 1 100 3, voices 3, detune 11, to f2, pan 25
layer Low rim: Idol, Shape 1 1.3, Level 1 90, Shape 2 1.3, Level 2 50, Tune 1 -0.04, Tune 2 0.04, Drift 7, velocity 100, mix -6, level -4.0, octave -2, drive 6, amp 1.6 1 100 2.6, to f1
layer Wind: Idol, Level 1 0, Noise 100, Colour 1.3, Drift 6, velocity 100, mix -8, level -3.0, amp 3 1 100 2.6, to f2, pan -30
tie Disc > Wind vocode 85, bands 32, unvoiced 5
tie Wind > Corona ring 55, bias 40
tie Low rim > Disc ring 20, bias 75
random 1: rate 0.41, smooth 80, seed 111
random 2: rate 0.19, smooth 60, seed 112
route random 1 > Disc.fine 5, both
route random 1 > Wind.level 9, both
route random 2 > f1.cutoff 9, both
route random 2 > Corona.Frame 35, both
lfo 1: Sine, rate 0.034
lfo 2: Sine, rate 0.057, phase 90
lfo 3: Sine, rate 0.087, phase 180
route lfo 1 > f1.cutoff 13, both
route lfo 2 > f2.cutoff 12, both
route lfo 3 > Corona.level 9, both
route lfo 2 > Disc.Shape 1 12, both
route lfo 3 > Wind.pan 60, both
route lfo 1 > Low rim.level 5, both
route wheel > f1.cutoff 60
route wheel > Corona.level 18
route wheel > Wind.level 14
route wheel > Disc.Shape 1 25
route velocity > f1.cutoff 24
filter 1: Ladder low-pass 12, cutoff 700, reso 14, drive 9, key follow 45
filter 2: State notch, cutoff 1200, reso 30, drive 4
set filter routing Parallel
fx Chorus: Ensemble, voices 5, rate 0.13, depth 4, mix 24
fx Reverb: Hall, size 78, decay 6, mix 26
hold 8
set Drift 20, Analog 41, Voice spread 18
fx EQ: Low cut 22 0 0.7, High shelf 11166 -4.6 0.7
macro Light: f1.cutoff to 11000, Disc.Shape 1 to 2.4, Corona.level by 6, Deep.level by -8, Low rim.level by -6
macro Corona: Corona.level by 6.5, Corona.octave to 1, f2.reso to 65, f2.mix to 40, Disc.level by -7, Low rim.level by -6
macro Rim: Low rim.level by 8
macro Solar wind: Wind.level by 15
macro Eclipse: f1.cutoff to 160, Corona.level by -14, Wind.level by -10
macro Flare: Disc.drive to 18, f1.drive to 22, f1.reso to 55, f1.level to -5
macro Fifths: Corona.semitone to 7, Corona.level by 5
macro Vacuum: Reverb.mix to 80, Reverb.decay to 10, Disc.level by -2, Low rim.level by -12, Deep.level by -10
layer Deep: Idol, Shape 1 0, Level 1 100, Shape 2 0, Level 2 45, Tune 2 0.05, Drift 8, octave -2, velocity 100, mix -7, level -6.0, amp 2.5 1 100 3, to direct
route lfo 1 > Deep.level 8, both
route random 2 > Deep.level 6, both
set Bass 35, Sub tune 40, Drop 7, Length 3.5, Epic 46, Scale 8, Clip 0
set Voices 4
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Drive: Tape, amount 4
set OTT 40
)",
R"(Ley Line
A current in the ground that only dogs and glass can hear properly. The wheel brings it nearer.
drone, ethereal, glass, magic, moving
main -4.6
layer Glass: Iron / Bell / Glass / Hand / Rings on, Hardness 15, Decay 12, Damping 12, mix -2, level 2.0, amp 1.4 1 100 3, to f2, pan -25
layer Ground: Idol, Shape 1 1.5, Level 1 80, Tune 1 -0.06, Shape 2 1.8, Level 2 70, Tune 2 0.06, Sub 20, Noise 4, Drift 6, mix 0, level -8.1, octave -1, drive 6, amp 1.6 1 100 2.4, to f1
layer Flute: Breath / Flute / Slurred, Pressure 0.9, Hiss 45, Bell 60, Vibrato 8, mix -3, level -11.5, amp 2 1 100 1.8, to f2, pan 30
layer Current: Idol, Shape 1 2, Level 1 60, Noise 60, Colour 1, Drift 6, mix -6, level -5.5, octave -1, amp 2 1 100 2, to f1
layer Pulse: Idol, Shape 1 1, Level 1 100, octave -4, mute, amp 0.5 1 100 2
tie Flute > Glass excite 100, own 0, focus 50
tie Pulse > Current ring 90, bias 20
tie Ground > Flute vocode 35, bands 28
tie Current > Glass ring 30, bias 60
random 1: rate 0.53, smooth 70, seed 121
random 2: rate 0.26, smooth 70, seed 122
route random 1 > Pulse.semitone 40, both
route random 1 > Flute.fine 9, both
route random 2 > Flute.level 12, both
route random 2 > f1.cutoff 9, both
route random 2 > Glass.level 7, both
lfo 1: Sine, rate 0.073
lfo 2: Sine, rate 0.049, phase 130
lfo 3: Triangle, rate 0.11
route lfo 1 > f1.cutoff 12, both
route lfo 2 > Current.level 9, both
route lfo 3 > Current.pan 60, both
route lfo 2 > f2.cutoff 14, both
route lfo 1 > Ground.level 6, both
route wheel > f1.cutoff 22
route wheel > Flute.level 9
route wheel > Pulse.semitone 20
filter 1: Ladder low-pass 24, cutoff 560, reso 28, drive 9, key follow 45
filter 2: Phaser 8, cutoff 900, reso 35, mix 60, drive 3
set filter routing Parallel
fx Afterimage: fade 4, smear 55, focus -46, mix 16
fx Reverb: Hall, size 64, decay 4.6, mix 24
hold 8
set Drift 20, Analog 27, Voice spread 25
fx EQ: Low cut 22 0 0.7, High shelf 11000 -5.6 0.7
macro Glass: Glass.level by 4, Glass.drive to 11, Glass.octave to 1, Flute.level by -4, f1.level to -8, Deep.level by -8
macro Current: Current.level by 10, Pulse.octave to -3
macro Flute: Flute.level by 9
macro Ground: Ground.level by 7, Ground.octave to -2, Deep.level by 6, Bass to 60
macro Phase: f2.mix to 100, f2.reso to 80
macro Broken: Glass.Stretch to 30, Flute.Growl to 60, Flute.Vibrato to 60
macro Asleep: Current.level by -30, f1.cutoff to 200, Flute.level by -10
macro Far hill: Reverb.mix to 65, Afterimage.mix to 60, Reverb.decay to 12
layer Deep: Idol, Shape 1 0, Level 1 100, Shape 2 0, Level 2 45, Tune 2 0.06, Drift 8, octave -2, mix -4, level -13.0, amp 2.5 1 100 3, to direct
lfo 4: Sine, rate 0.027, phase 40
route lfo 4 > Deep.level 10, both
route random 2 > Deep.level 6, both
set Bass 35, Sub tune 40, Drop 10, Length 3, Epic 46, Scale 7, Clip 0
set Voices 7
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Drive: Tape, amount 4
set OTT 40
)",
R"(Engine of Night
Something large turns over once a second, far under the key you are holding. The wheel gives it fuel.
drone, engine, pulse, industrial, low
main -5.5
layer Stroke: Idol, velocity 100, Shape 1 2.7, Level 1 85, Tune 1 -0.06, Shape 2 2, Level 2 70, Tune 2 0.06, Width 1 35, Sub 50, Noise 6, Colour 0.6, Drift 10, mix 0, level -1.7, octave -2, drive 9, amp 0.8 1 100 1.4, to f1
layer Iron lung: Breath / Lips / Slurred, velocity 100, Pressure 2.6, Growl 45, Bell 220, Hiss 25, mix -4, level 0.0, octave -2, amp 1 1 100 1.3, to f1, pan -20
layer Shell: Iron / Plate / Armour / Hand / Rings on, Hardness 25, Decay 3, Damping 35, Size -9, velocity 90, mix -3, level 2.0, drive 12, octave -1, amp 1 1 100 2, to f2, pan 30
layer Leak: Idol, Level 1 0, Noise 100, Colour 1.1, Drift 10, velocity 90, mix -7, level -3.7, amp 1.2 1 100 1.2, to f2
layer Turn: Idol, Shape 1 3, Level 1 100, key follow 0, amp 0.32 0.61 0 0.3, loop, mute
tie Stroke > Shell excite 90, own 0, after 16
tie Stroke > Iron lung vocode 85, bands 16
tie Turn > Leak ring 100, bias 0
tie Shell > Leak vocode 40, bands 20, unvoiced 45
env 2: attack 0.32, decay 0.61, sustain 0, loop on
route env 2 > f1.cutoff 15
route env 2 > Leak.level 14
route env 2 > Stroke.level 5
random 1: rate 0.7, smooth 40, seed 131
random 2: rate 0.29, smooth 60, seed 132
route random 1 > env 2.decay 5, both
route random 1 > Iron lung.Growl 40, both
route random 1 > Stroke.fine 2, both
route random 2 > f1.cutoff 8, both
route random 2 > Shell.level 12, both
lfo 1: Sine, rate 0.051
lfo 2: Sine, rate 0.077, phase 150
route lfo 1 > Iron lung.level 9, both
route lfo 2 > f2.cutoff 14, both
route lfo 1 > f1.cutoff 9, both
route lfo 2 > Leak.pan 60, both
route wheel > f1.cutoff 50
route wheel > Leak.level 20
route wheel > Stroke.drive 40
filter 1: Ladder low-pass 24, cutoff 260, reso 34, drive 11, key follow 30
filter 2: OTA band-pass, cutoff 1200, reso 25, drive 6
set filter routing Parallel
fx Compressor: threshold -12, ratio 2, attack 25, release 200, makeup 3
fx Reverb: Cave, size 44, decay 2.6, mix 16
hold 8
set Drift 6, Analog 35, Voice spread 17
fx Drive: Transformer, amount 5.8, bias 35
fx EQ: Low cut 22 0 0.7, High shelf 11500 -4.4 0.7
macro Fuel: f1.cutoff to 2600, Stroke.drive to 18, Leak.level by 5, Deep.level by -6
macro Idle: env 2.attack to 0.8, env 2.decay to 2.4, Turn.decay to 1.5, Turn.attack to 0.8, Leak.level by 9, Stroke.level by -6, f1.cutoff to 150
macro Racing: env 2.attack to 0.05, env 2.decay to 0.1, Turn.decay to 0.13, Turn.attack to 0.05, f1.cutoff to 1100, Leak.level by 8, Deep.level by -5
macro Lung: Iron lung.level by 9, Stroke.level by -9, Iron lung.Growl to 90
macro Shell: Shell.level by 4, Shell.drive to 24, Shell.Decay to 9, Shell.Damping to 15, f1.level to -9, Deep.level by -6
macro Leak: Leak.level by 9.5, f1.level to -7, Deep.level by -6
macro Below: f1.cutoff to 90, Leak.level by -30, Iron lung.level by -10, Deep.level by 7, Bass to 70
macro Tunnel: Reverb.mix to 60, Reverb.decay to 9
route velocity > f1.cutoff 45
layer Deep: Idol, Shape 1 0, Level 1 100, Shape 2 0, Level 2 45, Tune 2 0.08, Drift 8, velocity 80, octave -2, mix -4, level -9.5, amp 1 1 100 1.5, to direct
route env 2 > Deep.level 8
route lfo 2 > Deep.level 6, both
set Bass 35, Sub tune 34, Drop 14, Length 2.5, Punch 70, Epic 40, Scale 4, Clip 0
set Voices 7
set OTT 40
)",
R"(Pale Horizon
The line between ice and sky, drawn with a very long bow. The wheel lets the sun touch it.
drone, cold, thin, high, cinematic
main -3.3
layer Line: Strings / Bowed / Steel / Two / Apart 9, Speed 25, Force 28, Rosin 45, Place 14, Body mix 45, mix 0, level 2.0, octave 1, amp 1.8 1 100 2.4, to f1, pan -25
layer Ice: Codex / Glass Flute / Spectral, Frame 40, Spread 4, Jitter 10, mix -3, level -4.9, octave 1, amp 2.4 1 100 2.8, voices 3, detune 9, to f2, pan 25
layer Sky: Idol, Shape 1 1, Level 1 75, Tune 1 -0.05, Shape 2 1.4, Level 2 70, Tune 2 0.05, Noise 6, Colour 1.2, Drift 9, mix -1, level -9.1, drive 5, amp 2 1 100 2.6, to f1
layer Breath: Choir / High / Breath / from U / to I, Count 2, Air 75, Scatter 10, mix -7, level 0.7, amp 3 1 100 2.4, to f2
layer Below: Idol, Shape 1 0.8, Level 1 90, Sub 20, Drift 9, mix -5, level -11.2, octave -1, amp 2.2 1 100 2.4, to f1
tie Line > Breath vocode 90, bands 28
tie Sky > Ice ring 85, bias 15
tie Breath > Line excite 40
tie Below > Sky fm 5, range 1
random 1: rate 0.47, smooth 80, seed 141
random 2: rate 0.21, smooth 60, seed 142
route random 1 > Line.Speed 14, both
route random 1 > Line.fine 6, both
route random 2 > Ice.Frame 40, both
route random 2 > Breath.Vowel 60
route random 2 > f1.cutoff 7, both
lfo 1: Sine, rate 0.056
lfo 2: Sine, rate 0.039, phase 100
lfo 3: Sine, rate 5.3, rise 3
route lfo 1 > Line.level 8, both
route lfo 2 > Ice.level 10, both
route lfo 1 > f2.cutoff 14, both
route lfo 2 > Below.level 7, both
route lfo 3 > Line.fine 4, both
route wheel > f1.cutoff 22
route wheel > Ice.level 9
route wheel > Breath.level 7
filter 1: State low-pass, cutoff 2600, reso 10, drive 6, key follow 30
filter 2: State low to high, cutoff 1400, reso 14, character 35, drive 3
set filter routing Parallel
fx Reverb: Hall, size 80, decay 7, high decay 0.8, mix 30
hold 8
set Drift 20, Analog 30, Voice spread 24
fx EQ: Low cut 22 0 0.7, High shelf 11000 -5.4 0.7
macro Ice: Ice.level by 11
macro Bow: Line.level by 7, Line.Force to 60
macro Voices: Breath.level by 5, Breath.attack to 1, Breath.Count to 4, Line>Breath.amount to 40, Ice.level by -10, Sky.level by -9, Below.level by -8, Deep.level by -5
macro Ground: Below.level by 9, Below.octave to -2, Deep.level by 6, Bass to 55
macro Thin: Below.level by -30, Sky.level by -12, Deep.level by -40, f1.cutoff to 6000, Bass to 0
macro Harmonics: Line.Place to 1, Ice.octave to 2
macro Overcast: f1.cutoff to 500, Ice.level by -8
macro Further: Reverb.mix to 70, Reverb.decay to 18
layer Deep: Idol, Shape 1 0, Level 1 100, Shape 2 0, Level 2 45, Tune 2 0.05, Drift 8, octave -2, mix -7, level -8.7, amp 2.5 1 100 3, to direct
lfo 4: Sine, rate 0.024, phase 310
route lfo 4 > Deep.level 10, both
route random 2 > Deep.level 6, both
set Bass 35, Sub tune 45, Drop 5, Length 3, Epic 46, Scale 10, Clip 0
set Voices 9
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Drive: Tape, amount 4
set OTT 40
)",
R"(Black Obelisk
One low note with a slowly turning edge. Hold a single key or a fifth.
drone, dark, low, monolith
main -6.5
layer Root: Idol, Shape 1 2, Level 1 80, Tune 1 -0.05, Shape 2 2, Level 2 80, Tune 2 0.05, octave -1, mix 0, level 1.9, amp 2 1 100 3, to f1
layer Floor: Idol, Shape 1 0, Level 1 100, octave -2, mix -3, level 2.0, amp 2 1 100 3, to effects
layer Edge: Codex / Torn Saw / Cross-fade, Frame 20, octave 0, mix -10, level -4.2, amp 4 1 100 3, to f1
layer Voice: Choir / Bass / Soft / from O / to U, Count 3, Throat -6, octave -1, mix -8, level -2.3, amp 5 1 100 3, to f1
layer Air: Noise / Space, Colour 30, Movement 50, mix -13, level -12.1, amp 3 1 100 3
layer Underweight: Idol, Shape 1 0.2, Level 1 100, Drift 3, octave -2, level -12, amp 2 1 100 3, to direct
filter 1: Ladder low-pass 24, cutoff 450, reso 30, drive 9
lfo 1: Sine, rate 0.047
lfo 2: Sine, rate 0.071
route lfo 1 > f1.cutoff 15, both
route lfo 1 > Edge.Frame 40
route lfo 2 > Voice.level 30, both
route lfo 2 > Voice.Vowel 40
fx Drive: Tube, amount 5
fx Reverb: Hall, size 60, decay 5, mix 22
hold 10
random 1: rate 0.7, smooth 33, seed 474
route random 1 > Root.fine 8, both
route random 1 > Floor.level 6, both
route velocity > f1.cutoff 16
macro Awaken: f1.cutoff to 2600, f1.reso to 50
macro Choir: Voice.level by 9
macro Teeth: Edge.level by 9, Edge.drive to 14
macro Void: Floor.level by 5, Reverb.mix to 50
macro Heat: Drive.amount to 20, Drive.output to -6
macro Bloom: Root.attack to 8, Floor.attack to 9
macro Detune: Root.fine to 35, Floor.fine to -40
macro Spread: Root.pan to -55, Floor.pan to 55
set Drift 11, Voice spread 11
route velocity > Floor.level 22
route velocity > Root.level 22
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Epic 40, Bass 35, OTT 40, Clip 45
)",
R"(Sunless Sea
A wide, heaving pad of low water and far horns.
drone, ocean, vast, horns
main -4.5
layer Swell: Noise / Colours, Colour 12, Movement 80, Speed 0.2, High cut 2000, mix -5, level -4.9, amp 4 1 100 4
layer Horns: Legion / War horns, Section 60, Blow 45, Growl 25, octave -1, mix -4, level 0.6, amp 3 1 100 3, to f1
layer Deep: Idol, Shape 1 0, Level 1 100, Shape 2 0, Level 2 50, Tune 2 7.02, octave -2, mix -2, level 2.0, amp 3 1 100 4
layer Far: Choir / Alto / Soft / from U / to O, Count 4, Scatter 20, mix -11, level -4.3, amp 6 1 100 4, to effects
layer Underweight: Idol, Shape 1 0.2, Level 1 100, Drift 3, octave -2, level -12, amp 2 1 100 3, to direct
filter 1: State low-pass, cutoff 1100, reso 12
lfo 1: Sine, rate 0.053
lfo 2: Sine, rate 0.037, phase 90
route lfo 1 > Horns.level 35, both
route lfo 1 > f1.cutoff 12, both
route lfo 2 > Far.level 30, both
route lfo 2 > Swell.level 25, both
fx Chorus: Ensemble, voices 4, rate 0.12, depth 5, mix 20
fx Reverb: Hall, size 75, decay 6, mix 28
hold 10
fx Drive: Tape, amount 2
random 1: rate 4.9, smooth 34, seed 475
route random 1 > Swell.fine 8, both
route random 1 > Horns.level 6, both
route velocity > f1.cutoff 10
macro Surface: f1.cutoff to 4500
macro Fleet: Horns.level by 8
macro Storm: Swell.level by 9, lfo 1.rate to 0.2
macro Abyss: Deep.level by 5, Far.level by -12
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Heat: Drive.amount to 26, Drive.output to -6
macro Bloom: Swell.attack to 8, Horns.attack to 9
macro Detune: Swell.fine to 45, Horns.fine to -40
set Drift 11, Voice spread 9
set Voices 9
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Epic 40, Bass 35, OTT 40, Clip 45
)",
R"(Hive Heart
A warm insect hum with a pulse in it.
drone, hive, organic, pulse
main -0.8
layer Wings: Flame / Algorithm 5, Level 1 85, Level 2 70, Ratio 2 1.01, Level 3 50, Ratio 3 2.01, Depth 45, Feedback 30, octave -1, mix -1, level -2.4, amp 2 1 100 2.5, to f1
layer Mass: Legion / Saw crowd, Scatter 30, Density 80, Overlap 70, octave -1, mix -4, level -7.1, amp 2.5 1 100 2.5, to f1
layer Pulse: Legion / Bass drum, Attack 10, Brightness 10, Decay 30, octave -2, mix -6, level 2.0, amp 0.001 0.3 0 0.1, to direct
layer Clock: Idol, amp 0 1.2 0 0.02, loop, mute
layer Sub: Idol, Shape 1 0, Level 1 100, octave -2, mix -6, level -13.4, amp 2 1 100 2.5, to effects
tie Clock > Pulse strike 100, own 0
filter 1: State low-pass, cutoff 1300, reso 30
lfo 1: Sine, rate 0.83
random 2: rate 6, smooth 60, seed 215
route lfo 1 > f1.cutoff 10, both
route random 2 > Wings.fine 14, both
route random 2 > Mass.level 15, both
fx Drive: Tape, amount 4
fx Reverb: Plate, size 30, decay 2, mix 14
hold 10
random 1: rate 2.7, smooth 67, seed 476
route random 1 > Wings.fine 8, both
route random 1 > Mass.level 6, both
route velocity > f1.cutoff 14
macro Angry: Wings.Depth to 90, f1.cutoff to 3200
macro Racing heart: Clock.decay to 0.5
macro No heart: Pulse.level by -60
macro Swarm: Mass.level by 7, Mass.fine to 30
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Heat: Drive.amount to 23, Drive.output to -6
macro Bloom: Wings.attack to 8, Mass.attack to 9
macro Detune: Wings.fine to 45, Mass.fine to -40
set Drift 13, Voice spread 14
set Voices 10
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Epic 40, Bass 35, OTT 40, Clip 45
)",
R"(Bronze Sky
Huge gongs bowed until they sing. Slow to arrive.
drone, gong, ritual, metallic
main -4.2
layer Gong: Codex / Gong Bloom / Cross-fade, Frame 30, Spread 5, octave -1, mix 0, level 2.0, amp 4 1 100 4, voices 4, detune 12, to f1
layer Bowed: Strings / Bowed / Wire / Two / Apart 45, Speed 12, Force 70, Sympathy 60, octave -1, mix -6, level 1.8, amp 3 1 100 3, to f1
layer Bell: Iron / Bell / Bronze / Mallet / Rings on, Hardness 20, Decay 12, octave -2, mix -7, level 1.1, amp 0.001 1 100 4, to effects
layer Base: Idol, Shape 1 0, Level 1 100, octave -2, mix -6, level 0.2, amp 4 1 100 4
layer Clock: Idol, amp 0 7 0 0.02, loop, mute
layer Underweight: Idol, Shape 1 0.2, Level 1 100, Drift 3, octave -2, level -12, amp 2 1 100 3, to direct
tie Clock > Bell strike 85, own 0
filter 1: State low-pass, cutoff 1700, reso 15
lfo 1: Sine, rate 0.041
route lfo 1 > Gong.Frame 60
route lfo 1 > f1.cutoff 14, both
random 2: rate 0.7, smooth 70, seed 216
route random 2 > Bowed.Force 20, both
route random 2 > Gong.level 14, both
fx Reverb: Cave, size 70, decay 7, mix 26
hold 12
fx Drive: Tape, amount 2
random 1: rate 3.2, smooth 33, seed 477
route random 1 > Gong.fine 8, both
route random 1 > Bowed.level 6, both
route velocity > f1.cutoff 14
macro Shimmer: f1.cutoff to 6000, Gong.octave to 0
macro Bells: Bell.level by 9, Clock.decay to 3
macro Bowed iron: Bowed.level by 8
macro Endless hall: Reverb.mix to 55
macro Heat: Drive.amount to 20, Drive.output to -6
macro Bloom: Gong.attack to 8, Bowed.attack to 9
macro Detune: Gong.fine to 45, Bowed.fine to -40
macro Spread: Gong.pan to -55, Bowed.pan to 55
set Drift 8, Voice spread 8
set Voices 7
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Epic 40, Bass 35, OTT 40, Clip 45
)",
R"(Reactor Core
A machine drone that beats against itself; raise the wheel to push it critical.
drone, sci-fi, reactor, tension
main -4.0
layer A: Idol, Shape 1 2, Level 1 80, octave -1, mix -3, level 0.7, amp 1.5 1 100 2, to f1
layer B: Idol, Shape 1 3, Level 1 70, Width 1 30, octave -1, fine 14, mix -4, level 0.2, amp 1.5 1 100 2, to f1
layer Coolant: Noise / Tape, Colour 60, Grain 10, Hum 60, mix -11, level -10.4, amp 2 1 100 2
layer Core: Flame / Algorithm 5, Level 1 80, Level 2 60, Ratio 2 3.02, Depth 30, octave -2, mix -4, level 2.0, amp 2 1 100 2
layer Warning: Idol, Shape 1 0, Level 1 70, octave 1, mix -17, level -11.7, amp 0.3 0.6 0 0.2, loop, to effects
layer Underweight: Idol, Shape 1 0.2, Level 1 100, Drift 3, octave -2, level -12, amp 2 1 100 3, to direct
filter 1: Ladder low-pass 24, cutoff 650, reso 40, drive 10
lfo 1: Sine, rate 0.23
route lfo 1 > f1.cutoff 10, both
route wheel > f1.cutoff 35
route wheel > Core.Depth 55
route wheel > Warning.level 20
route wheel > B.fine 30
fx Drive: Transformer, amount 5
fx Reverb: Plate, size 40, decay 2.6, mix 16
hold 10
random 1: rate 4.8, smooth 39, seed 478
route random 1 > A.fine 8, both
route random 1 > B.level 6, both
route velocity > f1.cutoff 11
macro Critical: f1.cutoff to 3000, Core.Depth to 90
macro Klaxon: Warning.level by 12
macro Coolant leak: Coolant.level by 10
macro Deeper: A.octave to -2, B.octave to -2
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Heat: Drive.amount to 26, Drive.output to -6
macro Bloom: A.attack to 8, B.attack to 9
macro Detune: A.fine to 30, B.fine to -40
set Drift 12, Voice spread 13
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Epic 40, Bass 35, OTT 40, Clip 45
)",
R"(Old Hurdy
A hurdy-gurdy left turning in a corner; its buzz comes and goes.
drone, folk, hurdy-gurdy, medieval
main -2.6
layer Melody: Legion / Hurdy-gurdy, Brightness 55, Body 60, Buzz 30, mix 0, level 2.0, amp 0.3 1 100 0.8
layer Drone low: Legion / Hurdy-gurdy, Brightness 40, Body 70, Buzz 15, octave -1, mix -4, level 0.5, amp 0.6 1 100 1
layer Drone fifth: Legion / Hurdy-gurdy, Brightness 45, Body 55, Buzz 20, octave -1, semitone 7, mix -6, level -0.5, amp 0.8 1 100 1
layer Pipe: Legion / Shawm, Brightness 35, Nasal 60, Breath 20, octave -1, mix -10, level -5.2, amp 1 1 100 1, to f1
layer Underweight: Idol, Shape 1 0.2, Level 1 100, Drift 3, octave -2, level -12, amp 2 1 100 3, to direct
filter 1: State low-pass, cutoff 3000, reso 8
lfo 1: Sine, rate 1.4
route lfo 1 > Melody.Buzz 30
route lfo 1 > Melody.level 10, both
random 2: rate 2, smooth 70, seed 217
route random 2 > Melody.fine 6, both
route random 2 > Drone low.fine 5, both
route wheel > Melody.Buzz 60
fx Reverb: Hall, size 34, decay 2, mix 18
hold 8
fx Drive: Tape, amount 2
random 1: rate 4.6, smooth 56, seed 479
route random 1 > Melody.fine 8, both
route random 1 > Drone low.level 6, both
route velocity > f1.cutoff 18
macro Buzzing: Melody.Buzz to 90, Drone low.Buzz to 60
macro Pipes: Pipe.level by 9
macro Bright hall: Melody.Brightness to 90, f1.cutoff to 9000
macro Chapel: Reverb.mix to 50, Reverb.decay to 5
macro Heat: Drive.amount to 26, Drive.output to -6
macro Bloom: Melody.attack to 8, Drone low.attack to 9
macro Detune: Melody.fine to 45, Drone low.fine to -30
macro Spread: Melody.pan to -55, Drone low.pan to 55
set Drift 14, Voice spread 10
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Epic 40, Bass 35, OTT 40, Clip 45
)",
R"(War Camp Night
Low horns across the valley and iron cooling in the dark.
drone, war, horns, night
main 1.5
layer Horns: Legion / War horns, Section 10, Blow 80, Growl 65, octave -2, level -9, amp 4 1 100 4, to effects
layer Strings: Strings / Bowed / Gut, Force 55, Speed 14, Rosin 90, octave -2, level -10, amp 3 1 100 3, to f1
layer Deep: Idol, Shape 1 0, Level 1 100, Level 2 0, octave -3, level -8, amp 0.006 9 0 0.4, to direct
layer Wind: Noise / Colours, Colour 35, Grain 45, Movement 60, Resonance 25, level -14, amp 3 1 100 3, to effects
layer Chains: Legion / Forged iron, Kind 15, Tone 55, Tension 70, octave -1, level -14, amp 3 1 100 3, to effects
lfo 1: Sine, rate 0.07
route lfo 1 > f1.cutoff 12, both
filter 1: State low-pass, cutoff 6000, reso 8, drive 5
fx Drive: Tape, amount 6
fx Compressor: threshold -24, ratio 4, attack 14, release 160, makeup 5
fx Reverb: Hall, size 80, decay 7, mix 28
macro Weight: Deep.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 30
macro Horns: Horns.level by +8
macro Strings: Strings.level by +8
set Epic 40, Bass 30, OTT 42, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Tail 0
hold 4
)",
R"(Throne of Bones
A choir that never breathes, under a cracked organ of pipes.
drone, choir, dark, throne
main 1.6
layer Court: Choir / Bass / Hard / from O / to O, Count 4, Throat -8, Air 30, Tension 70, Vibrato 15, Glide 300, octave -1, level -7, amp 3 1 100 3, to f1
layer Floor: Choir / Bass / Hard / from U / to U, Count 4, Throat -12, Air 30, Tension 70, Vibrato 15, Glide 300, octave -2, level -7, amp 4 1 100 4, to f1
layer Organ: Idol, Shape 1 3, Level 1 90, Tune 1 -0.1, Shape 2 2, Level 2 85, Tune 2 0.11, Drift 7, octave -1, level -14, amp 3 1 100 3, drive 9, to f1
layer Pedal: Breath / Lips / Breath, Pressure 3, Growl 85, Hiss 35, Bell 180, octave -3, level -12, amp 4 1 100 4, to f1
layer Dry: Legion / Shakers, Object 55, Shake 75, Decay 75, Spread 80, level -18, amp 5 1 100 3, to effects
random 1: rate 0.15, smooth 90
route random 1 > f1.cutoff 10, both
filter 1: State low-pass, cutoff 5000, reso 8, drive 5
fx Drive: Tape, amount 8
fx Compressor: threshold -24, ratio 4, attack 14, release 160, makeup 5
fx Reverb: Cave, size 80, decay 8, mix 30
macro Weight: Court.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 30
macro Floor: Floor.level by +8
macro Organ: Organ.level by +8
set Epic 40, Bass 30, OTT 42, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Tail 0
hold 4
)",
R"(Leviathan Engine
A ship the size of a town, heard from inside its belly.
drone, engine, huge, machine
main 0.0
layer Shaft: Idol, Shape 1 2, Level 1 90, Tune 1 -0.1, Shape 2 2, Level 2 85, Tune 2 0.11, Drift 7, octave -2, level -7, amp 2 1 100 2, drive 9, to f1
layer Turbine: Idol / Springald tables, Shape 1 1.6, Width 1 40, octave -1, level -13, amp 3 1 100 3, to f1
layer Hull: Noise / Colours, Colour 20, Grain 45, Movement 60, Resonance 25, level -11, amp 2 1 100 2, to effects
layer Pistons: Legion / Forged iron, Kind 55, Tone 55, Tension 70, octave -2, level -12, amp 2 1 100 2, to effects
layer Stack: Breath / Lips / Breath, Pressure 3, Growl 85, Hiss 35, Bell 180, octave -2, level -13, amp 3 1 100 3, to f1
lfo 1: Sine, rate 1.7
route lfo 1 > Shaft.level -7, both
filter 1: State low-pass, cutoff 2500, reso 8, drive 5
fx Drive: Tape, amount 12
fx Compressor: threshold -24, ratio 4, attack 14, release 160, makeup 5
fx Reverb: Hall, size 50, decay 3.5, mix 18
macro Weight: Shaft.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 78
macro Turbine: Turbine.level by +8
macro Hull: Hull.level by +8
set Epic 40, Bass 30, OTT 42, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Tail 0
hold 4
)",
R"(Dragon Hoard
Slow breath over gold: something is asleep on the pile.
drone, dragon, breath, treasure
main 4.6
layer Breath: Breath / Lips / Breath, Pressure 3, Growl 85, Hiss 35, Bell 180, octave -3, level -6, amp 2 1 100 2, to f1
layer Snore: Breath / Flute / Breath, Pressure 0.7, Hiss 100, Bell 60, octave -2, level -10, amp 2 1 100 2, to effects
layer Coins: Legion / Droplets, Scatter 80, Density 80, Chord 60, octave 1, level -15, amp 3 1 100 3, to effects
layer Cavern: Choir / Bass / Hard / from U / to O, Count 4, Throat -8, Air 30, Tension 70, Vibrato 15, Glide 300, octave -2, level -12, amp 4 1 100 4, to f1
layer Deep: Idol, Shape 1 0, Level 1 100, Level 2 0, octave -3, level -11, amp 0.006 9 0 0.4, to direct
lfo 1: Sine, rate 0.16
route lfo 1 > Breath.level -18, both
route lfo 1 > Snore.level -18, both
filter 1: State low-pass, cutoff 7000, reso 8, drive 5
fx Drive: Tape, amount 7
fx Compressor: threshold -24, ratio 4, attack 14, release 160, makeup 5
fx Delay: Stones: Glass Rain, mix 16
fx Reverb: Cave, size 75, decay 6, mix 24
macro Weight: Deep.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 30
macro Breath: Breath.level by +8
macro Snore: Snore.level by +8
set Epic 40, Bass 30, OTT 42, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Tail 0
hold 4
)",
    };
}
