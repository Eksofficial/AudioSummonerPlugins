#pragma once
// Cabal: factory presets, basses. How they are written: CabalPresets.h. One note at a time, except where the name says otherwise; two octaves under middle C is home.
namespace cnc::factory
{
    inline const char* const kBasses[] = {
R"(Cellar Saw
Two fat saws over a solid root, and a ladder that sweats. Slides when you play legato; the wheel opens the door.
bass, saw, analog, mono, fat
main -4.7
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
set Drift 14, Analog 22, Voice spread 14, Room 0, Width 25, Epic 45, Tail 0, Clip 45, Bass 16, Punch 90, Length 0.25, Drop 16, Sub tune 55
fx EQ: Low cut 28 0 0.7, High shelf 11166 -4.2 0.7
macro Sweat: f1.reso to 78, f1.drive to 20
macro Open: f1.cutoff to 4200
macro Pluck: env 2.sustain to 0, env 2.decay to 0.12, Saws.sustain to 20, Saws.decay to 0.4, Pulse.sustain to 0
macro Pulse: Pulse.level by 10, Pulse.Width 1 to 10, Pulse.octave to 1, Saws.level by -5
macro Grind: Drive.amount to 24, Drive.output to -6, Saws.drive to 18
macro Sub: Root.octave to -1, Root.drive to 8, f1.cutoff to 500
macro Drunk: Saws.Tune 2 to 0.35, Pulse.fine to 30
macro Room: Reverb.mix to 45, Reverb.size to 26, Reverb.decay to 1.4
)",
R"(Rubber Monk
A voice where the bass should be: round, rude and very sure of itself. The wheel moves the mouth.
bass, vocal, formant, talking, funk
main -4.1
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
set Drift 12, Analog 19, Voice spread 14, Room 0, Width 25, Epic 40, Tail 0, Clip 40
fx EQ: Low cut 28 0 0.7, High shelf 10166 -4.6 0.7
macro Mouth: Mouth.level by 8, Cord.level by 3
macro Belly: Belly.level by 6
macro Wah: env 2.attack to 0.6, env 2.decay to 0.9, f1.reso to 85, Belly.level by -5
macro Spit: Mouth.Air to 90, Cord.Noise to 60, Cord.Colour to 1.6
macro Angry: Cord.drive to 20, Drive.amount to 20, Drive.output to -4
macro Nasal: f1.cutoff to 3000, Cord.level by 4
macro Closed: f1.cutoff to 60, f2.cutoff to 350
macro Giant: Mouth.Throat to -12, Mouth.octave to -1, Belly.octave to -1
)",
R"(Tar Pluck
A short gut string dipped in something black, over a root that drops like a stone. Repeated notes never land the same way twice. Try Tar.
bass, pluck, acoustic, short, dark
main -0.1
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
set Drift 16, Analog 20, Voice spread 20, Room 0, Width 25, Epic 45, Tail 0, Clip 40, Bass 22, Punch 90, Length 0.3, Drop 14, Sub tune 52
fx EQ: Low cut 28 0 0.7, High shelf 11166 -5.4 0.7
macro Tar: Grit.level by 9, Grit.decay to 1.6, f1.reso to 55, Tar.decay to 2
macro Fretless: Gut.Damping to 15, Gut.Decay to 5, f1.cutoff to 2800, Tar.decay to 3
macro Buzz: Gut.Buzz to 100, Gut.Stiffness to 50, f1.cutoff to 3200
macro Finger: Finger.level by 12, Finger.decay to 0.05, Gut.level by -7, Tar.level by -4
macro Dead: Gut.Damping to 100, Gut.Decay to 0.2, Tar.decay to 0.16, Grit.decay to 0.12
macro Box: Box.level by 12, Box.Decay to 0.7, Gut.level by -4
macro Bright: f1.cutoff to 6000, Gut.Place to 4
macro Alley: Reverb.mix to 45, Reverb.size to 26, Reverb.decay to 1.6
)",
R"(Anvil Sub
Pure weight with a struck edge on it, for the bottom of the trailer. Try Edge; the wheel adds dirt.
bass, sub, hybrid, metal, cinematic
main -4.3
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
set Drift 10, Analog 19, Voice spread 10, Room 0, Width 25, Epic 50, Tail 0, Clip 44, Bass 20, Punch 90, Length 0.7, Drop 18, Grit 45
fx EQ: Low cut 28 0 0.7, High shelf 9333 -3.4 0.7
macro Edge: Edge.level by 9, Edge.Hardness to 100, Sub.level by -5, Growl.level by -5
macro Growl: Growl.level by 8, f1.reso to 65, f1.cutoff to 3200, Growl.drive to 18
macro Weight: Sub.Sub to 90, Growl.level by -10, Edge.level by -10
macro Trailer: Sub.fine to -100, Drive.amount to 18, Drive.output to -4, Bass to 55, Length to 3
macro Wobble: lfo 1.rate to 3, Growl.drive to 20, f1.reso to 70
macro Cold: Edge.Damping to 5, Edge.Decay to 6, Edge.octave to 2, Edge.level by 8, Growl.level by -8
macro Torn: Growl.Tune 2 to 11.9, f1.cutoff to 3800
macro Hangar: Reverb.mix to 50, Reverb.size to 50, Reverb.decay to 4
)",
    };
}
