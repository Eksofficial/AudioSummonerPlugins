#pragma once
// Cabal: factory presets, basses. How they are written: CabalPresets.h. One note at a time, except where the name says otherwise; two octaves under middle C is home.
namespace cnc::factory
{
    inline const char* const kBasses[] = {
R"(Cellar Saw
Two fat saws over a solid root, and a ladder that sweats. Slides when you play legato; the wheel opens the door.
bass, saw, analog, mono, fat
main -2.6
layer Root: Idol, Shape 1 0, Level 1 100, Drift 2, mix 0, level -3.6, drive 4, amp 0.003 1 100 0.14, to effects
layer Saws: Idol, Shape 1 2, Level 1 85, Tune 1 -0.08, Shape 2 2, Level 2 80, Tune 2 0.08, Noise 1, Drift 6, mix 2, level 2.0, drive 8, amp 0.003 1.4 75 0.14, to f1
layer Pulse: Idol, Shape 1 3, Level 1 80, Width 1 32, Drift 7, mix -2, level -0.4, drive 5, amp 0.003 0.9 50 0.12, to f1
tie Pulse > Saws fm 14, range 3, tone 1200
tie Saws > Pulse ring 80, bias 25
env 2: attack 0.002, decay 0.32, sustain 18, release 0.15, velocity 50
route env 2 > f1.cutoff 32
random 1: rate 3.1, seed 191, smooth 30
route random 1 > env 2.decay 5, both
route random 1 > f1.cutoff 2.5, both
route random 1 > Pulse.Width 1 14, both
route velocity > f1.cutoff 14
route wheel > f1.cutoff 28
route wheel > f1.reso 20
filter 1: Ladder low-pass 24, cutoff 1100, reso 32, drive 13, key follow 45
filter 2: State high-pass, cutoff 340, reso 0, key follow 100
fx Drive: Tube, amount 5, low keep 130
fx Reverb: Room, size 8, decay 0.3, mix 4
set play Legato, glide 0.06
hold 1.2
set Drift 14, Analog 22, Voice spread 14, Room 0, Width 25, Epic 51, Tail 0, Clip 45, Bass 20, Punch 90, Length 0.25, Drop 16, Sub tune 55
fx EQ: Low cut 28 0 0.7, High shelf 11166 -4.2 0.7
macro Sweat: f1.reso to 78, f1.drive to 20
macro Open: f1.cutoff to 4200
macro Pluck: env 2.sustain to 0, env 2.decay to 0.12, Saws.sustain to 20, Saws.decay to 0.4, Pulse.sustain to 0
macro Pulse: Pulse.level by 10, Pulse.Width 1 to 10, Pulse.octave to 1, Saws.level by -5
macro Grind: Drive.amount to 24, Drive.output to -6, Saws.drive to 18
macro Sub: Root.octave to -1, Root.drive to 8, f1.cutoff to 500
macro Drunk: Saws.Tune 2 to 0.35, Pulse.fine to 30
macro Room: Reverb.mix to 45, Reverb.size to 26, Reverb.decay to 1.4
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set OTT 46
)",
R"(Rubber Monk
A voice where the bass should be: round, rude and very sure of itself. The wheel moves the mouth.
bass, vocal, formant, talking, funk
main -6.3
layer Cord: Idol, velocity 100, Shape 1 2.8, Level 1 85, Width 1 24, Shape 2 2, Level 2 50, Tune 2 0.07, Tune 1 -0.07, Drift 4, mix 4, level -8.1, drive 8, amp 0.006 1 85 0.12, to f1
layer Mouth: Choir / Bass / Hard / from O / to A, velocity 100, Count 1, Throat -4, Tension 85, Air 5, Vibrato 0, Glide 60, mix 5, level 2.0, amp 0.008 1 85 0.1, to f2
layer Belly: Idol, velocity 100, Shape 1 0.15, Level 1 100, Drift 2, mix 0, level -11.7, drive 4, amp 0.005 1 100 0.12, to effects
tie Cord > Mouth vocode 80, bands 20
tie Belly > Cord ring 30, bias 65
env 2: attack 0.05, decay 0.24, sustain 25, release 0.12, velocity 40
route env 2 > f1.cutoff 26
route env 2 > Mouth.Vowel 75
random 1: rate 2.7, seed 201, smooth 20
random 2: rate 0.8, seed 202, smooth 60
route random 1 > env 2.attack 4, both
route random 1 > Mouth.Vowel 12, both
route random 1 > f1.cutoff 3, both
route random 2 > Cord.level 1.5, both
route velocity > f1.cutoff 20
route velocity > Mouth.Tension 30
route wheel > Mouth.Vowel 60
route wheel > f1.cutoff 22
filter 1: Vowel Ah to Oh, cutoff 420, reso 45, drive 10, mix 100, key follow 25
filter 2: State low-pass, cutoff 3000, reso 5, drive 5
set filter routing Parallel
fx Drive: Tube, amount 6, low keep 140
fx Compressor: threshold -13, ratio 2.5, attack 12, release 90, makeup 3
set play Legato, glide 0.09
hold 1.2
set Drift 12, Analog 19, Voice spread 14, Room 0, Width 25, Epic 46, Tail 0, Clip 40
fx EQ: Low cut 28 0 0.7, High shelf 10166 -4.6 0.7
macro Mouth: Mouth.level by 8, Cord.level by 3
macro Belly: Belly.level by 6
macro Wah: env 2.attack to 0.6, env 2.decay to 0.9, f1.reso to 85, Belly.level by -5
macro Spit: Mouth.Air to 90, Cord.Noise to 60, Cord.Colour to 1.6
macro Angry: Cord.drive to 20, Drive.amount to 20, Drive.output to -4
macro Nasal: f1.cutoff to 3000, Cord.level by 4
macro Closed: f1.cutoff to 60, f2.cutoff to 350
macro Giant: Mouth.Throat to -12, Mouth.octave to -1, Belly.octave to -1
fx Reverb: Hall, size 35, decay 2.4, mix 14
set Bass 20, OTT 46
)",
R"(Tar Pluck
A short gut string dipped in something black, over a root that drops like a stone. Repeated notes never land the same way twice. Try Tar.
bass, pluck, acoustic, short, dark
main 0.3
layer Gut: Strings / Plucked / Gut, Place 16, Force 65, Width 5, Decay 1.6, Damping 45, Body mix 75, Size -5, mix 2, level 2.0, amp 0.001 1 100 0.16, to f1
layer Tar: Idol, Shape 1 0.2, Level 1 100, Drift 3, mix 0, level -7.0, drive 8, amp 0.002 1.1 0 0.14, to effects
layer Grit: Idol, Shape 1 2, Level 1 80, Tune 1 -0.05, Shape 2 3, Level 2 50, Tune 2 0.05, Noise 3, Drift 6, mix -2, level -4.2, drive 9, amp 0.002 0.45 6 0.12, to f1
layer Finger: Idol, Level 1 0, Noise 100, Colour 0.7, Drift 8, mix -9, level -8.8, amp 0.001 0.03 0 0.02, to effects
layer Box: Iron / Plate / Wood / Hand / Rings on, Hardness 25, Decay 0.2, Damping 50, Size -7, mix -6, level -3.9, octave -1, amp 0.001 1 100 0.15, to effects
tie Gut > Box excite 90, own 20, after 12
tie Grit > Gut ring 70, bias 30
tie Gut > Grit fm 10, range 2, tone 900
env 2: attack 0.001, decay 0.2, sustain 0, release 0.1, velocity 60
route env 2 > f1.cutoff 30
random 1: rate 5.3, seed 211
random 2: rate 3.7, seed 212
route random 1 > Gut.Place 9, both
route random 1 > Gut.Force 10, both
route random 1 > env 2.decay 6, both
route random 2 > f1.cutoff 3, both
route random 2 > Gut.fine 3, both
route random 2 > Grit.decay 5, both
route velocity > f1.cutoff 16
route velocity > Gut.Force 25
route velocity > Finger.level 10
route wheel > f1.cutoff 22
route wheel > Gut.Buzz 60
filter 1: OTA low-pass 24, cutoff 1300, reso 20, drive 11, key follow 50
filter 2: State high-pass, cutoff 330, reso 0, key follow 100
fx Drive: Transformer, amount 6, bias 35, low keep 130
fx Reverb: Room, size 7, decay 0.35, mix 6
hold 0.7
set Drift 16, Analog 20, Voice spread 20, Room 0, Width 25, Epic 51, Tail 0, Clip 40, Bass 22, Punch 90, Length 0.3, Drop 14, Sub tune 52
fx EQ: Low cut 28 0 0.7, High shelf 11166 -5.4 0.7
macro Tar: Grit.level by 9, Grit.decay to 1.6, f1.reso to 55, Tar.decay to 2
macro Fretless: Gut.Damping to 15, Gut.Decay to 5, f1.cutoff to 2800, Tar.decay to 3
macro Buzz: Gut.Buzz to 100, Gut.Stiffness to 50, f1.cutoff to 3200
macro Finger: Finger.level by 12, Finger.decay to 0.05, Gut.level by -7, Tar.level by -4
macro Dead: Gut.Damping to 100, Gut.Decay to 0.2, Tar.decay to 0.16, Grit.decay to 0.12
macro Box: Box.level by 12, Box.Decay to 0.7, Gut.level by -4
macro Bright: f1.cutoff to 6000, Gut.Place to 4
macro Alley: Reverb.mix to 45, Reverb.size to 26, Reverb.decay to 1.6
set Voices 9
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set OTT 46
)",
R"(Anvil Sub
Pure weight with a struck edge on it, for the bottom of the trailer. Try Edge; the wheel adds dirt.
bass, sub, hybrid, metal, cinematic
main -1.5
layer Sub: Idol, velocity 80, Shape 1 0, Level 1 100, Sub 40, Drift 2, mix 0, level -5.1, drive 6, amp 0.004 3.5 60 0.35, to effects
layer Edge: Iron / Bar / Armour / Hammer / Rings on, Hardness 85, Contact 0.4, Decay 0.9, Damping 40, mix 3, level 2.0, octave 1, amp 0.001 1 100 0.5, to f1
layer Growl: Idol / FM 25, Shape 1 2.2, Level 1 75, Tune 1 -0.07, Shape 2 2.5, Level 2 75, Tune 2 0.07, Noise 4, Colour 0.6, Drift 3, mix 1, level -0.7, drive 10, amp 0.01 1.8 45 0.3, to f1
tie Sub > Growl ring 60, bias 30
tie Edge > Growl ring 60, bias 40, release 400
tie Growl > Edge excite 30, own 80
env 2: attack 0.002, decay 0.6, sustain 25, release 0.3, velocity 50
route env 2 > f1.cutoff 30
lfo 1: Sine, rate 5.1, rise 0.8
route lfo 1 > Growl.level 3, both
random 1: rate 2.1, seed 221
random 2: rate 0.6, seed 222, smooth 60
route random 1 > Edge.Place 12, both
route random 1 > env 2.decay 6, both
route random 2 > f1.cutoff 3, both
route random 2 > Growl.fine 1.5, both
route velocity > Edge.Hardness 25
route velocity > f1.cutoff 14
route wheel > Growl.drive 50
route wheel > f1.cutoff 24
filter 1: Ladder low-pass 24, cutoff 1200, reso 26, drive 12, key follow 45
filter 2: State high-pass, cutoff 360, reso 0, key follow 100
fx Drive: Tape, amount 6, bias 24, low keep 140
fx Reverb: Plate, size 14, decay 0.9, mix 7
set play Mono, glide 0.03
hold 1.4
set Drift 10, Analog 19, Voice spread 10, Room 0, Width 25, Epic 56, Tail 0, Clip 44, Bass 20, Punch 90, Length 0.7, Drop 18, Grit 45
fx EQ: Low cut 28 0 0.7, High shelf 9333 -3.4 0.7
macro Edge: Edge.level by 9, Edge.Hardness to 100, Sub.level by -5, Growl.level by -5
macro Growl: Growl.level by 8, f1.reso to 65, f1.cutoff to 3200, Growl.drive to 18
macro Weight: Sub.Sub to 90, Growl.level by -10, Edge.level by -10
macro Trailer: Sub.fine to -100, Drive.amount to 18, Drive.output to -4, Bass to 55, Length to 3
macro Wobble: lfo 1.rate to 3, Growl.drive to 20, f1.reso to 70
macro Cold: Edge.Damping to 5, Edge.Decay to 6, Edge.octave to 2, Edge.level by 8, Growl.level by -8
macro Torn: Growl.Tune 2 to 11.9, f1.cutoff to 3800
macro Hangar: Reverb.mix to 50, Reverb.size to 50, Reverb.decay to 4
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set OTT 46
)",
R"(Abyss Sub
A clean deep sub with a little skin so it speaks on small speakers.
bass, sub, clean, deep
main -12.7
layer Sub: Idol, Shape 1 0, Level 1 100, Drift 1, mix 0, level 2.0, amp 0.004 1 100 0.15, to effects
layer Skin: Idol, Shape 1 1, Level 1 80, octave 1, mix -14, level -7.9, drive 6, amp 0.004 0.8 40 0.12, to f1
layer Knock: Legion / Bass drum, Attack 30, Brightness 30, Decay 18, mix -12, level 4.5, amp 0 0.08 0 0.04, to direct
filter 1: Ladder low-pass 24, cutoff 700, reso 10, key follow 60
route velocity > f1.cutoff 25
route wheel > f1.cutoff 35
fx Drive: Tube, amount 3, low keep 100
set play Legato, glide 0.05
fx Reverb: Room, size 19, decay 0.8, mix 6
random 1: rate 1.3, smooth 50, seed 487
route random 1 > Sub.fine 2, both
route random 1 > Skin.level 4, both
macro Growl: Skin.level by 9, Skin.drive to 18
macro Pluck: Sub.decay to 0.35, Sub.sustain to 0
macro Octave: Skin.octave to 2
macro Dark: f1.cutoff to 200
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Heat: Drive.amount to 26, Drive.output to -6
macro Ring out: Sub.release to 1.2
macro Detune: Sub.fine to 30, Skin.fine to -40
set Drift 11, Voice spread 15
route velocity > Knock.level 22
route velocity > Sub.level 22
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Epic 45, Bass 20, OTT 46
)",
R"(Forge Reese
Two detuned saws grinding; hold it under a fight.
bass, reese, wide, aggressive
main -7.7
layer Left: Idol, Shape 1 2, Level 1 85, Tune 1 -0.18, mix 0, level 1.7, amp 0.004 1 100 0.15, to f1
layer Right: Idol, Shape 1 2, Level 1 85, Tune 1 0.18, mix 0, level 2.0, amp 0.004 1 100 0.15, to f1
layer Under: Idol, Shape 1 0, Level 1 100, mix -2, level -3.2, amp 0.004 1 100 0.15, to effects
layer Spit: Legion / Comb saw, Resonance 50, Comb pitch 50, Source 80, octave 1, mix -15, level -12.6, amp 0.01 1 100 0.15, to f1
filter 1: Ladder low-pass 24, cutoff 620, reso 30, drive 14, key follow 50
lfo 1: Sine, rate 0.21
route lfo 1 > f1.cutoff 12, both
route velocity > f1.cutoff 18
route wheel > f1.cutoff 35
fx Drive: Transformer, amount 7, low keep 120
set play Legato, glide 0.07
fx Reverb: Room, size 11, decay 1.0, mix 11
random 1: rate 4.4, smooth 63, seed 488
route random 1 > Left.fine 2, both
route random 1 > Right.level 4, both
macro Rip: f1.cutoff to 3500, f1.reso to 50
macro Wider: Left.Tune 1 to -0.4, Right.Tune 1 to 0.4
macro Distort: Drive.amount to 24, Drive.output to -7
macro Spit: Spit.level by 11
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Ring out: Left.release to 1.2
macro Detune: Left.fine to 45, Right.fine to -40
macro Spread: Left.pan to -55, Right.pan to 55
set Drift 10, Voice spread 16
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Epic 45, Bass 20, OTT 46
)",
R"(Serpent Acid
A squelching resonant line. Play legato for slides, hit hard for the squeal.
bass, acid, resonant, mono
main -5.9
layer Saw: Idol, Shape 1 2, Level 1 90, mix 0, level 2.0, amp 0.002 0.6 60 0.08, to f1
layer Square: Idol, Shape 1 3, Level 1 70, octave -1, mix -8, level -1.3, amp 0.002 0.6 60 0.08, to f1
env 2: attack 0.001, decay 0.22, sustain 0, release 0.08, velocity 70
route env 2 > f1.cutoff 45
route velocity > f1.cutoff 12
route velocity > f1.reso 15
route wheel > f1.cutoff 30
filter 1: Ladder low-pass 24, cutoff 320, reso 72, drive 12, key follow 40
fx Drive: Diode, amount 6, mix 60
fx Delay: Clean, ms, 1 time 0.375, 1 level 35, feedback 25, mix 9
set play Legato, glide 0.09
hold 1
fx Reverb: Room, size 13, decay 1.1, mix 10
random 1: rate 4.4, smooth 69, seed 489
route random 1 > Saw.fine 2, both
route random 1 > Square.level 4, both
macro Squeal: f1.reso to 92
macro Open: f1.cutoff to 2200
macro Long notes: env 2.decay to 1.2
macro Filth: Drive.amount to 22, Drive.mix to 100
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Ring out: Saw.release to 1.2
macro Detune: Saw.fine to 35, Square.fine to -30
macro Spread: Saw.pan to -55, Square.pan to 55
set Drift 6, Voice spread 16
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Epic 45, Bass 20, OTT 46
)",
R"(Troll Growl
A vowel-shaped bass that talks with the wheel.
bass, growl, vowel, monster
main -8.6
layer Saw: Idol, Shape 1 2, Level 1 85, Tune 1 -0.07, Shape 2 2, Level 2 80, Tune 2 0.07, mix 0, level 2.0, amp 0.006 1 100 0.15, to f1
layer FM: Flame / Algorithm 5, Level 1 80, Level 2 75, Ratio 2 0.5, Depth 55, mix -5, level -3.6, amp 0.006 1 100 0.15, to f1
layer Sub: Idol, Shape 1 0, Level 1 100, mix -3, level -3.4, amp 0.006 1 100 0.15, to effects
filter 1: Vowel Ah to Oh, cutoff 380, reso 55, drive 12, mix 90, key follow 25
lfo 1: Sine, rate 3.2
route lfo 1 > f1.cutoff 14, both
route lfo 1 > FM.Depth 25
route wheel > f1.cutoff 40
route velocity > FM.Depth 30
fx Drive: Tube, amount 9, low keep 130
set play Legato, glide 0.08
fx Reverb: Room, size 23, decay 1.0, mix 10
random 1: rate 3.6, smooth 34, seed 490
route random 1 > Saw.fine 2, both
route random 1 > FM.level 4, both
macro Chatter: lfo 1.rate to 9
macro Ahh: f1.cutoff to 1200
macro Meaner: FM.Depth to 90, Drive.amount to 20
macro Quiet beast: f1.cutoff to 200, FM.level by -12
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Ring out: Saw.release to 1.2
macro Detune: Saw.fine to 45, FM.fine to -40
macro Spread: Saw.pan to -55, FM.pan to 55
set Drift 13, Voice spread 11
route velocity > Saw.level 22
route velocity > Sub.level 22
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Epic 45, Bass 20, OTT 46
)",
R"(Catacomb Upright
A plucked, woody double bass in a stone cellar.
bass, pluck, acoustic, upright
main -1.2
layer String: Strings / Plucked / Gut, Place 14, Force 60, Width 4, Pickup 20, Body mix 75, Decay 3, Damping 45, mix 0, level 2.0, amp 0 1 100 0.2
layer Finger: Legion / Hand drum, Skin 30, Hit 30, Damping 85, mix -13, level -4.6, amp 0 0.06 0 0.03
layer Round: Idol, Shape 1 0, Level 1 100, mix -7, level -14.3, amp 0.004 0.9 30 0.15
filter 1: State low-pass, cutoff 3000, reso 5
route velocity > String.Force 30
route velocity > f1.cutoff 18
fx Reverb: Room, size 14, decay 0.9, mix 8
hold 1.4
fx Drive: Tape, amount 2
random 1: rate 2.7, smooth 55, seed 491
route random 1 > String.fine 2, both
route random 1 > Finger.level 4, both
macro Slap: Finger.level by 9, String.Force to 100
macro Mute: String.Damping to 85, String.decay to 0.3
macro Steel: f1.cutoff to 9000, String.Place to 6
macro Cellar: Reverb.mix to 40, Reverb.decay to 2.4
macro Heat: Drive.amount to 25, Drive.output to -6
macro Ring out: String.release to 1.2
macro Detune: String.fine to 45, Finger.fine to -40
macro Spread: String.pan to -55, Finger.pan to 55
set Drift 8, Voice spread 16
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Epic 45, Bass 20, OTT 46
)",
R"(War Stomp
A short punching synth bass for battle rhythms.
bass, punch, short, synth
main -3.6
layer Body: Idol, Shape 1 2, Level 1 85, Shape 2 3, Level 2 60, Tune 2 -12, mix 0, level -3.9, amp 0.001 0.3 25 0.08, to f1
layer Thump: Legion / Bass drum, Attack 45, Brightness 35, Decay 28, mix -3, level 2.0, amp 0 0.14 0 0.05, to direct
layer Sub: Idol, Shape 1 0, Level 1 100, mix -3, level -9.5, amp 0.001 0.45 30 0.1, to effects
env 2: attack 0, decay 0.14, sustain 10
route env 2 > f1.cutoff 35
route velocity > f1.cutoff 15
filter 1: Ladder low-pass 24, cutoff 420, reso 20, drive 14, key follow 50
fx Drive: Tape, amount 7, low keep 100
fx Compressor: threshold -20, ratio 4, attack 8, release 90, makeup 3
set play Mono
hold 0.6
fx Reverb: Room, size 11, decay 1.3, mix 8
random 1: rate 0.5, smooth 70, seed 492
route random 1 > Body.fine 2, both
route random 1 > Thump.level 4, both
macro Longer: Body.decay to 1.2, Sub.decay to 1.4
macro Snarl: f1.cutoff to 1800, f1.drive to 20
macro Kick: Thump.level by 8
macro Soft: f1.cutoff to 160, Thump.level by -10
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Heat: Drive.amount to 18, Drive.output to -6
macro Ring out: Body.release to 1.2
macro Detune: Body.fine to 30, Thump.fine to -30
set Drift 8, Voice spread 12
set Epic 45, Bass 20, OTT 46
)",
R"(Organ of Bones
A low pipe tone with a reedy buzz; slow lines.
bass, organ, reed, gothic
main -6.5
layer Pipes: Legion / Harmonics, Bumps 30, Harmonic 20, Width 50, mix 0, level 2.0, amp 0.03 1 100 0.25, to f1
layer Reed: Legion / Shawm, Brightness 45, Nasal 70, Breath 10, mix -8, level 1.4, amp 0.03 1 100 0.2, to f1
layer Pedal: Idol, Shape 1 0, Level 1 100, octave -1, mix -6, level -9.8, amp 0.04 1 100 0.3, to effects
layer Chiff: Noise / Tape, Colour 60, Low cut 800, mix -16, level -5.7, amp 0.005 0.15 0 0.05
filter 1: State low-pass, cutoff 1400, reso 8, key follow 60
route wheel > f1.cutoff 40
route velocity > Chiff.level 20
fx Chorus: Ensemble, voices 2, rate 0.6, depth 2, mix 18
fx Reverb: Hall, size 30, decay 1.8, mix 12
fx Drive: Tape, amount 2
random 1: rate 4.5, smooth 49, seed 493
route random 1 > Pipes.fine 2, both
route random 1 > Reed.level 4, both
macro Full stops: Reed.level by 9, f1.cutoff to 4000
macro Flue: Reed.level by -14
macro Deeper: Pipes.octave to -1
macro Nave: Reverb.mix to 50, Reverb.decay to 6
macro Heat: Drive.amount to 22, Drive.output to -6
macro Ring out: Pipes.release to 1.2
macro Detune: Pipes.fine to 35, Reed.fine to -40
macro Spread: Pipes.pan to -55, Reed.pan to 55
set Drift 13, Voice spread 8
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Epic 45, Bass 20, OTT 46
)",
R"(Siege Bass
Two saws, a horn and a floor-shaking root. Play low.
bass, huge, horn, mono
main -3.1
layer Root: Idol, Shape 1 0, Level 1 100, level -5, amp 0.003 1 100 0.15, drive 5, to effects
layer Saws: Idol, Shape 1 2, Level 1 90, Tune 1 -0.1, Shape 2 2, Level 2 85, Tune 2 0.11, Drift 7, octave 0, level -6, amp 0.004 1.2 70 0.15, drive 9, to f1
layer Horns: Legion / War horns, Section 20, Blow 80, Growl 65, level -12, amp 0.02 1 80 0.2, to effects
layer Grit: Idol, Shape 1 3, Level 1 80, Width 1 25, octave 1, level -16, amp 0.003 0.6 30 0.1, drive 12, to f1
env 2: attack 0.002, decay 0.35, sustain 25, release 0.15
route env 2 > f1.cutoff 30
route wheel > f1.cutoff 35
set play Legato, glide 0.05
filter 1: State low-pass, cutoff 1800, reso 8, drive 5
fx Drive: Tape, amount 8
fx Compressor: threshold -24, ratio 4, attack 14, release 160, makeup 5
fx Reverb: Room, size 12, decay 0.5, mix 6
macro Weight: Root.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 78
macro Saws: Saws.level by +8
macro Horns: Horns.level by +8
set Epic 45, Bass 14, OTT 50, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Tail 0
hold 1.2
)",
R"(Ogre Throat Bass
A singing monster under a fat square. The wheel opens its mouth.
bass, vocal, growl, monster
main -2.2
layer Root: Idol, Shape 1 0, Level 1 100, level -6, amp 0.003 1 100 0.12, to effects
layer Cords: Idol, Shape 1 3, Level 1 90, Tune 1 -0.1, Shape 2 2, Level 2 85, Tune 2 0.11, Drift 7, octave 0, level -7, amp 0.004 1 90 0.12, drive 9, to f1
layer Maw: Choir / Bass / Hard / from O / to A, Count 1, Throat -10, Air 30, Tension 70, Vibrato 15, Glide 300, octave 0, level -7, amp 0.01 1 100 0.12, to f1
layer Gargle: Breath / Lips / Breath, Pressure 4.5, Growl 85, Hiss 35, Bell 180, octave -1, level -13, amp 0.02 1 100 0.15, to f1
route wheel > Maw.Vowel 70
route wheel > f1.cutoff 30
set play Legato, glide 0.08
filter 1: State low-pass, cutoff 2200, reso 8, drive 5
fx Drive: Tape, amount 12
fx Compressor: threshold -24, ratio 4, attack 14, release 160, makeup 5
fx Reverb: Room, size 14, decay 0.6, mix 8
macro Weight: Root.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 78
macro Cords: Cords.level by +8
macro Maw: Maw.level by +8
set Epic 45, Bass 14, OTT 50, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Tail 0
hold 1.2
)",
R"(Ballista String Bass
Springald strings slapped over a deep sine. Every note is a shot.
bass, pluck, string, punchy
main -2.6
layer Cord: Idol / Springald strings, Shape 1 2, Sub 50, Noise 70, Width 1 22, Width 2 75, Colour 2.4, octave 0, level -3, amp 0.001 2 60 0.25, to f1
layer Root: Idol, Shape 1 0.2, Level 1 100, level -8, amp 0.002 1.4 70 0.15, to effects
layer Gut: Strings / Plucked / Gut / Two, Decay 3, Damping 30, Buzz 30, octave 0, level -10, amp 0.001 2 0 0.2, to f1
layer Thud: Legion / Hand drum, Skin 35, Hit 70, Damping 45, octave -1, level -13, amp 0.001 0.15 0 0.2, to effects
filter 1: State low-pass, cutoff 7000, reso 8, drive 5
fx Drive: Tape, amount 7
fx Compressor: threshold -24, ratio 4, attack 14, release 160, makeup 5
fx Reverb: Room, size 12, decay 0.5, mix 7
macro Weight: Root.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 78
macro Cord: Cord.level by +8
macro Gut: Gut.level by +8
set Epic 45, Bass 14, OTT 50, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Tail 0
hold 1.2
)",
    };
}
