#pragma once
// Cabal: factory presets, interface. How they are written: CabalPresets.h
namespace cnc::factory
{
    inline const char* const kInterface[] = {
R"(Small Latch
A tiny metal latch: two clicks a hair apart. Try it for tick boxes; high keys are smaller.
click, metal, small, dry
main 7.3
layer First: Iron / Bar / Steel / Stick, Hardness 90, Contact 0.2, Decay 0.25, Damping 25, mix -4, level 0.1, octave 2, velocity 100, amp 0 0.12 0 0.03
layer Second: Iron / Plate / Bronze / Stick, Hardness 75, Contact 0.3, Decay 0.4, Damping 30, Size 2, velocity 100, mix 0, level 0.8, octave 1, amp 0 1 100 0.05
layer Seat: Legion / Hand drum, Skin 40, Hit 30, Damping 85, velocity 100, mix -5, level 2.0, octave 1, amp 0 1 100 0.04
layer Cue: Idol, Shape 1 3, Level 1 100, delay 0.055, amp 0 0.02 0 0.02, mute
tie Second > Seat ring 45, bias 60
filter 1: Ladder high-pass, cutoff 260, reso 10
fx Transient: Full range, attack -6
fx Reverb: Room, size 4, decay 0.18, mix 10
gesture 0.2: once, key C3
tie Cue > Second strike 100, own 0, threshold -34, before 6
tie Cue > Seat strike 90, own 0, threshold -34, before 6
fx Compressor: threshold -30, ratio 3, attack 0.1, release 50, makeup 10
macro Spring: Second.Decay to 1.6, Second.Damping to 5, First.Decay to 1
macro Bigger: First.octave to 1, Second.octave to 0, Seat.octave to 0
macro Plastic: First.Damping to 100, Second.Damping to 100, First.Contact to 4, Second.Contact to 6, Second.Hardness to 5
macro Seat: Seat.level by 9, Case.level by 8, f1.cutoff to 60
macro Apart: Cue.delay to 0.12
macro Room: Reverb.mix to 55, Reverb.decay to 0.8
macro Bent: First.Stretch to 45, Second.Stretch to 45
macro Tick: Second.level by -24, Seat.level by -24
set Analog 9, Voice spread 3
layer Case: Iron / Plate / Wood / Hand, Hardness 35, Decay 0.12, Damping 55, Size -3, velocity 100, mix -8, level -12, amp 0 0.15 0 0.05
route velocity > f1.cutoff 30
route velocity > Second.Hardness 30
fx Drive: Soft clip, amount 14
set Epic 10, Bass 8, OTT 32
)",
R"(Warm Yes
Two soft notes, a fourth up: accepted. Try other keys to fit your music, and Glow.
confirm, positive, soft, tonal
main -0.8
layer Bell: Flame / Algorithm 5 / Phase reset, Level 1 100, Level 2 35, Ratio 2 4, Level 3 60, Ratio 3 2, Level 4 25, Ratio 4 6, Depth 30, mix 0, level -2.1, op1 0:1 0.35:0.3 1:0, amp 0.002 1 100 0.4
layer Wood: Legion / Struck body, Material 25, Brightness 45, Damping 60, mix -5, level 2.0, amp 0 0.4 0 0.3
layer Breath: Legion / Sung vowel, Brightness 35, Vowel 60, Chorus 20, mix -13, level -6.8, amp 0.03 0.4 0 0.4
tie Wood > Bell fm 20, range 3
tie Bell > Breath vocode 55, bands 20
steps 1: rate 1/16, count 2, values 0 1, per voice on
route steps 1 > Bell.semitone to 5
route steps 1 > Wood.semitone to 5
route steps 1 > Breath.semitone to 5
layer Beat: Idol, Shape 1 3, Level 1 100, key follow 0, amp 0 0.125 0 0.02, loop, mute
tie Beat > Wood strike 85, threshold -30, hold 90, own 0, before 6
filter 1: Ladder low-pass 12, cutoff 4200, reso 5
fx Delay: Clean, ms, Ping-pong, 1 time 0.2, 1 level 60, feedback 25, mix 12
fx Reverb: Plate, size 10, decay 1.1, mix 18
gesture 0.35: once, key C4
tie Wood > Bell strike 90, own 0, threshold -40, before 6
macro Glow: Breath.level by 14, Breath.decay to 1
macro Wood: Wood.level by 8, Bell.level by -12
macro Metal: Bell.Ratio 2 to 7.3, Bell.Depth to 75
macro Longer: Bell.release to 2.5, Reverb.decay to 3, Wood.Damping to 10
macro Echo: Delay.mix to 50, Delay.feedback to 65
macro Hall: Reverb.mix to 60, Reverb.decay to 4
macro Muted: f1.cutoff to 600
macro Bigger: Bell.octave to -1, Wood.octave to -1, Breath.octave to -1, Warm.level by 6
set Analog 8, Voice spread 4
layer Warm: Idol, Shape 1 0.4, Level 1 90, Shape 2 0, Level 2 50, Tune 2 0.05, octave -1, mix -8, level -11.4, amp 0.008 0.35 0 0.3
route steps 1 > Warm.semitone to 5
set Voices 8
set Epic 10, Bass 8, OTT 32
)",
R"(Refusal
A short, dull no: two grey tones that rub. Try Harsh for alarms, low keys for doors.
error, negative, low, buzz
main 6.5
layer Rub: Idol / Ring, Shape 1 3, Shape 2 3, Level 1 70, Level 2 70, Tune 1 0, Tune 2 1.1, velocity 100, Width 1 35, mix 0, level 2.0, octave -1, amp 0.002 0.12 0 0.06
layer Buzz: Legion / Pulse voice, Formant 35, Pulse 55, Clusters 30, velocity 100, mix -6, level -2.7, octave -1, amp 0.002 0.12 0 0.06
layer Knock: Legion / Bass drum, Attack 60, Brightness 30, Decay 25, velocity 100, mix -4, level -7.0, octave -1, amp 0 0.12 0 0.08
layer Again: Idol, Shape 1 3, Level 1 80, Width 1 25, Sub 40, velocity 100, mix -1, level -4.8, octave -1, semitone -1, delay 0.15, amp 0.002 0.18 0 0.08
tie Buzz > Rub ring 95, bias 10
tie Rub > Again fm 45, range 3
tie Knock > Buzz duck 40, threshold -20, slope 3, release 30
filter 1: Ladder low-pass 24, cutoff 1500, reso 20, drive 6, character 30
fx Drive: Soft clip, amount 6
fx Reverb: Room, size 6, decay 0.3, mix 8
gesture 0.4: once, key C3, pitch 0:0 0.35:0 0.4:-1 1:-2
macro Harsh: f1.cutoff to 7000, Drive.amount to 28, Drive.output to -6
macro Once: Again.level by -30
macro Drop: Again.semitone to -7
macro Hum: Rub.decay to 0.45, Again.decay to 0.5, Rub.sustain to 16
macro Robot: Buzz.level by 10, Buzz.Formant to 90, Rub.level by -12
macro Soft: f1.cutoff to 380, Knock.level by -12
macro Hall: Reverb.mix to 55, Reverb.size to 30, Reverb.decay to 2.2
macro Sour: Rub.Tune 2 to 6.3, Rub.Level 2 to 100
set Analog 10, Voice spread 5
route velocity > f1.cutoff 22
route velocity > Drive.amount 12
set Epic 10, Bass 8, OTT 32
)",
R"(Rune Select
Stone, a breath of choir and a spark: a carved sign lights up. Try scales for a wheel of runes.
magic, select, stone, fantasy
main 8.0 3.8
layer Stone: Iron / Bar / Stone / Mallet, Hardness 55, Decay 0.25, Damping 40, Noise 25, mix 0, level 2.0, amp 0 0.3 0 0.2
layer Light: Choir / Alto / Soft / from O / to A, Count 4, Glide 200, Scatter 14, Air 45, mix -6, level -14.1, amp 0.02 0.5 0 0.5
layer Spark: Legion / Six-tone FM, Sound 60, Brightness 70, Envelope 40, mix -8, level -16.7, octave 1, amp 0.001 0.6 0 0.5
tie Stone > Light excite 55, own 100
tie Spark > Light ring 30, bias 60
tie Stone > Spark strike 70, own 0, threshold -40, after 6
filter 1: State low to high, cutoff 300, character 60, reso 5
env 2: attack 0.02, decay 0.45, sustain 0
route env 2 > Light.Vowel to 100
fx Chorus: Ensemble, voices 4, rate 0.6, depth 3, mix 25
fx Afterimage: fade 1.6, smear 40, focus -40, mix 25
fx Reverb: Hall, size 28, decay 2.4, mix 26
gesture 0.6: once, key C3, pitch 0:-0.5 0.15:0 1:0
fx Compressor: threshold -30, ratio 3, attack 6, release 120, makeup 8
macro Light: Light.level by 6, Light.decay to 1
macro Spark: Spark.level by 9
macro Stone: Stone.level by 5, Stone.Size to -12
macro Whisper: Light.Air to 100, Light.Tension to 0
macro Linger: Afterimage.mix to 90, Afterimage.fade to 8
macro Temple: Reverb.mix to 65, Reverb.decay to 9
macro Blur: Chorus.mix to 90, Chorus.depth to 16
macro Dark: f1.character to 0, Light.octave to -1, Spark.octave to -1
set Analog 8, Voice spread 6
layer Slab: Iron / Drum / Stone / Mallet, Hardness 30, Decay 0.35, Damping 55, Size -4, velocity 100, octave -1, mix -7, level -3.5, amp 0 0.4 0 0.2
set Epic 10, Bass 8, OTT 32
)",
R"(Tally
Beads run up a wire while a number counts. Hold the key as long as it counts; let go to stop.
count, score, repeat, wood
main 0.4
layer Bead: Iron / Bar / Bone / Stick, Hardness 35, Contact 4, Decay 0.5, Damping 18, Size 5, mix 0, velocity 90, level 2.0, octave 1, amp 0.001 1 100 0.08, velocity 70
layer Beat: Idol, Shape 1 3, Level 1 100, key follow 0, amp 0 0.075 0 0.02, loop, mute
layer Coin: Legion / Bent phase, Ratio 60, Bend 55, Lean 40, mix -2, level -12.7, octave 2, velocity 90, amp 0.001 1 100 0.05
tie Beat > Bead strike 85, own 0, threshold -34, hold 40, before 6, velocity 80
tie Bead > Coin strike 90, own 0, threshold -36, hold 40, before 4
random 1: rate 20
route random 1 > Bead.fine 60, both
route lane 1 > Bead.semitone to 12
route lane 1 > Coin.semitone to 12
filter 1: State high-pass, cutoff 300
fx Compressor: threshold -26, ratio 3, attack 0.3, release 60, makeup 8
fx Reverb: Room, size 6, decay 0.25, mix 10
hold 1.4
gesture 1.4: hold, key C3, lane 1 0:0 1:1
fx Drive: Soft clip, amount 12
macro Coins: Coin.level by 11, Coin.Bend to 90
macro Speed: Beat.decay to 0.035
macro Marble: Bead.Size to -6, Bead.Damping to 15, Bead.Decay to 0.4
macro Flat: Bead.octave to 0, Coin.octave to 1
macro Loose: Bead.fine to 80, Bead.Place to 95, Bead.Stretch to 35
macro Hall: Reverb.mix to 45, Reverb.decay to 2, Bead.level by -3, Coin.level by -3
macro Thin: f1.cutoff to 2200
macro Pitch up: Bead.semitone to 7, Coin.octave to 3
set Analog 6, Voice spread 3
layer Frame: Iron / Bar / Wood / Mallet, Hardness 30, Decay 0.15, Damping 50, velocity 80, mix -10, level -1.9, octave -1, amp 0.001 1 100 0.08
tie Beat > Frame strike 70, own 0, threshold -34, hold 40, before 6
route lane 1 > Frame.semitone to 12
set Epic 10, Bass 8, OTT 32
)",
R"(Drawer Slide
A panel glides open and settles on felt. Try short lengths for tabs, and Rail.
slide, open, soft, mechanical
main 8.0 5.8
layer Rail: Strings / Bowed / Nylon, Speed 25, Force 40, Rosin 40, mix -5, level -11.2, amp 0.02 0.3 40 0.05
layer Felt: Legion / Tuned noise, Filter 30, Clock 60, Resonance 15, mix 0, level 2.0, amp 0.02 0.3 60 0.04
layer Stop: Legion / Hand drum, Skin 25, Hit 40, Damping 75, mix 2, level -9.3, octave -1, amp 0 1 100 0.1, to effects
layer Tray: Iron / Plate / Wood / Hand, Hardness 25, Decay 0.12, Damping 60, Size -4, mix -3, level -12.7, amp 0 1 100 0.1, to effects
tie Rail > Felt ring 35, bias 65
layer Cue: Idol, Shape 1 3, Level 1 100, delay 0.27, amp 0 0.02 0 0.02, mute
tie Felt > Rail excite 40, own 100
filter 1: OTA band-pass, cutoff 700, reso 25, character 20
route lane 1 > f1.cutoff to 2400
route lane 1 > Felt.pan to 25
fx EQ: Low shelf 200 3 0.7, High shelf 6000 -3 0.7
fx Reverb: Room, size 5, decay 0.25, mix 9
gesture 0.4: once, key C3, pitch 0:-3 0.65:4 1:0, level 0:0 0.2:0.8 0.62:0.5 0.67:1 1:1, lane 1 0:0 0.6:1 1:0.2
tie Cue > Stop strike 95, own 0, threshold -34, before 6
tie Cue > Tray strike 90, own 0, threshold -34, before 6
macro Rail: Rail.level by 12
macro Stone: Felt.octave to -2, f1.reso to 70, Tray.Size to -16
macro Metal: Tray.Damping to 0, Tray.Decay to 4, Tray.Hardness to 100, Tray.level by 12
macro Silent: Stop.level by -24, Tray.level by -24
macro Air: f1.cutoff to 3500, Felt.level by 6
macro Heavy: Stop.level by 7, Stop.octave to -2
macro Room: Reverb.mix to 55, Reverb.size to 20, Reverb.decay to 1.4
macro Glass: Rail.octave to 2, Rail.level by 0.5, Felt.octave to 2, Felt.level by -7
set Analog 10, Voice spread 3
set Epic 10, Bass 8, OTT 32
)",
R"(Ink Dot
The smallest sound here: a drop of ink meeting paper. For hovering and lists; try other keys as you go down a list.
hover, tiny, soft, tick
main 6.0
layer Drop: Idol, Shape 1 0.4, Level 1 90, velocity 100, Drift 9, mix 0, level 6.0, octave 1, amp 0.002 0.08 0 0.03
layer Paper: Idol, Level 1 0, Noise 100, Colour 1.3, velocity 100, Drift 9, mix -9, level 5.3, amp 0 0.022 0 0.02
layer Body: Iron / Drum / Skin / Hand, Hardness 25, Decay 0.12, Damping 60, velocity 100, mix -5, level 6.0, octave 1, amp 0 0.12 0 0.03
tie Drop > Body excite 80, own 40
tie Drop > Paper ring 60, bias 35
env 2: attack 0.002, decay 0.045, sustain 0
route env 2 > Drop.fine 100
filter 1: State low-pass, cutoff 2200, reso 10, drive 4
fx Delay: Tape, ms, Ping-pong, 1 time 0.09, 1 level 70, feedback 45, waver 30, mix 1
fx Reverb: Room, size 3, decay 0.15, mix 8
gesture 0.12: once, key C4, pitch 0:-7 0.4:5 1:5
set Drift 44, Voice spread 18
random 2: rate 2.20, smooth 60, seed 70
route random 2 > f1.cutoff 2.5, both
route random 2 > Drop.level 1.2, both
route random 2 > Paper.fine 3, both
fx Drive: Soft clip, amount 14
fx EQ: High shelf 11500 -4.6 0.7
fx Compressor: threshold -28, ratio 3, attack 0.1, release 60, makeup 9
route velocity > f1.cutoff 25
macro Wetter: Drop.decay to 0.16, Drop.fine to -100, Drop.octave to 2, Drop.level by -5
macro Paper: Paper.level by 14
macro Pebble: Body.level by 18, Body.Damping to 0, Body.Decay to 0.6, Body.Size to -12, Drop.level by -6
macro Lower: Drop.octave to 0, Body.octave to 0
macro Glass: Body.Hardness to 100, Body.Size to 24, Body.level by 9, Body.Damping to 0
macro Dull: f1.cutoff to 500
macro Trail: Delay.mix to 45
macro Room: Reverb.mix to 60, Reverb.decay to 0.9, Reverb.size to 14
random 1: rate 5.10, smooth 53, seed 29
route random 1 > f1.cutoff 4, both
route random 1 > Body.level 5, both
set Analog 12, Voice spread 8
route velocity > Drop.level 22
route velocity > Body.level 22
fx Transient: Full range, attack -6
set Epic 10, Bass 8, OTT 32
)",
R"(Glass Switch
A glass toggle: down with a tick, up with a ring. Turn the wheel up for on, down for off.
toggle, glass, switch, bright
main 6.6
layer Tick: Iron / Bar / Glass / Stick, velocity 100, Hardness 100, Contact 0.1, Decay 0.08, Damping 60, mix -4, level 2.0, octave 1, amp 0 0.08 0 0.02
layer Ring: Iron / Bell / Glass / Mallet / Rings on, velocity 100, Hardness 70, Contact 0.6, Decay 0.8, Damping 15, mix 0, level -0.5, octave 1, amp 0.001 1 100 0.5
layer Air: Codex / Glass Rim / Spectral, Frame 40, velocity 100, mix -8, level -12.7, octave 1, delay 0.09, amp 0.01 0.3 0 0.3
layer Cue: Idol, Shape 1 3, Level 1 100, delay 0.085, amp 0 0.02 0 0.02, mute
tie Cue > Ring strike 100, own 0, threshold -34, before 6
tie Ring > Air fm 35, range 4, tone 5000
tie Tick > Ring excite 35, own 100
route wheel > Ring.semitone to 7
route wheel > Ring.Decay to 2.5
route wheel > Tick.Size to 9
filter 1: State high-pass, cutoff 350, reso 12

fx Reverb: Plate, size 6, decay 0.6, mix 14
gesture 0.3: once, key C4
set Drift 40, Voice spread 13
random 2: rate 2.09, smooth 60, seed 978
route random 2 > f1.cutoff 2.0, both
route random 2 > Tick.level 1.2, both
route random 2 > Ring.fine 4, both
fx Drive: Transformer, amount 3.6, bias 33
fx Compressor: threshold -30, ratio 3, attack 0.1, release 80, makeup 10
route velocity > Ring.Hardness 30
macro Up: Ring.semitone to 7
macro Down: Ring.semitone to -5, Tick.Size to -6
macro Long: Ring.Decay to 4, Ring.release to 2.5, Air.decay to 1.2
macro Crystal: Air.level by 14
macro Stone: Ring.Damping to 90, Ring.Decay to 0.15, Tick.level by 4
macro Slow: Cue.delay to 0.17
macro Cracked: Ring.Stretch to 45, Ring.Couple to 100, Tick.Stretch to -30
macro Frost: Reverb.mix to 60, Reverb.decay to 3
random 1: rate 7.20, smooth 59, seed 42
route random 1 > f1.cutoff 5, both
route random 1 > Tick.fine 7, both
route random 1 > Air.level 4, both
set Analog 16, Voice spread 7
route velocity > Ring.level 14
route velocity > f1.cutoff 30
set Epic 10, Bass 8, OTT 32
)",
R"(Quest Marked
Three plucked notes and a stamp of wax: something new is in the book. Try Fanfare.
notification, quest, positive, medieval, tonal
main -3.9
layer Lute: Strings / Plucked / Gut / Two / Apart 12, Place 14, Force 60, Decay 1.6, Damping 25, mix 0, level 2.0, amp 0.001 1 100 0.7, pan -15
layer Horn: Breath / Lips / Tongued, Pressure 3, Bell 140, Hiss 10, mix -5, level -3.4, octave -1, amp 0.03 1 100 0.35, pan 20
layer Stamp: Idol, delay 0.5, Shape 1 0.5, Level 1 90, Noise 30, Colour 0.3, Drift 6, mix -2, level -0.6, octave -2, drive 5, amp 0.001 0.09 0 0.06, to effects
layer Wax: Iron / Plate / Wood / Mallet, Hardness 35, Decay 0.2, Damping 70, Size -8, mix -4, level -0.6, amp 0.001 1 100 0.2, to effects
layer Pluck: Idol, Shape 1 3, Level 1 100, amp 0 0.12 0 0.02, loop, mute, key follow 0
tie Pluck > Lute strike 85, own 0, threshold -36, before 6
tie Stamp > Wax excite 90, own 0
tie Lute > Horn vocode 45, bands 24
steps 1: rate 1/16, count 8, values 0 0.4167 1 1 1 1 1 1, per voice on
route steps 1 > Lute.semitone to 12
route steps 1 > Horn.semitone to 12
route lane 1 > Pluck.level by -60
filter 1: OTA low-pass 12, cutoff 4800, reso 8, drive 4
fx Reverb: Room, size 16, decay 0.9, mix 18
gesture 0.62: once, key C3, lane 1 0:0 0.5:0 0.52:1 1:1
set Drift 36, Voice spread 18
random 2: rate 1.88, smooth 60, seed 782
route random 2 > f1.cutoff 2.5, both
route random 2 > Lute.level 1.2, both
route random 2 > Horn.fine 5, both
fx Drive: Tube, amount 4.0
fx EQ: High shelf 10500 -4.6 0.7
macro Fanfare: Horn.level by 9, Horn.Pressure to 5, Lute.level by -4
macro Harp: Lute.octave to 1, Lute.Decay to 5
macro Stamp: Stamp.level by 11, Wax.level by 15, Stamp.decay to 0.25
macro Urgent: Pluck.decay to 0.06
macro Grim: Lute.octave to -1, Horn.octave to -2, f1.cutoff to 900
macro Wire: Lute.Place to 3, Lute.Buzz to 70, Lute.Stiffness to 60
macro Mute: Lute.Damping to 95, Lute.Decay to 0.15
macro Hall: Reverb.mix to 60, Reverb.size to 50, Reverb.decay to 3
random 1: rate 6.60, smooth 48, seed 461
route random 1 > f1.cutoff 5, both
route random 1 > Lute.fine 5, both
route random 1 > Wax.level 3, both
set Analog 18, Voice spread 7
set Voices 7
set Epic 10, Bass 8, OTT 32
)",
R"(Thin Blood
A low warning for when little is left: two dull throbs under a sour hum. Try Urgent.
warning, alert, health, low, tension
main -6.0
layer Throb: Idol, velocity 90, Shape 1 0.8, Level 1 100, Sub 40, Drift 6, mix 0, level 2.0, octave -1, drive 6, amp 0.004 0.186 0 0.1, loop
layer Sour: Idol, velocity 90, Shape 1 2, Level 1 80, Shape 2 3, Level 2 60, Tune 2 0.9, Width 2 30, Drift 6, mix -3, level 0.5, octave -1, amp 0.03 1 100 0.25
layer Breath: Choir / Bass / Breath / from A / to U, Count 1, Air 90, mix -8, level 2.0, octave -1, amp 0.04 1 100 0.2
tie Throb > Sour ring 85, bias 10, release 160
tie Sour > Breath vocode 70, bands 16
route lane 1 > Throb.level by -50
route lane 1 > Sour.semitone to -1
filter 1: Ladder low-pass 24, cutoff 900, reso 25, drive 8
fx Drive: Tube, amount 7
fx Reverb: Room, size 14, decay 0.6, mix 10
gesture 0.62: once, key C3, level 0:1 0.6:1 1:0.4, lane 1 0:0 0.5:0 0.52:1 1:1
set Drift 36, Voice spread 28
random 2: rate 1.99, smooth 60, seed 39
route random 2 > f1.cutoff 3.5, both
route random 2 > Throb.level 1.2, both
route random 2 > Sour.fine 7, both
fx EQ: High shelf 10500 -6.0 0.7
macro Urgent: Throb.decay to 0.1, Sour.octave to 0
macro Sour: Sour.level by 8, Sour.Tune 2 to 6
macro Pulse: Throb.level by 4, Sour.level by -14
macro Panting: Breath.level by 22, Throb.level by -10, Sour.level by -8
macro Buzz: Drive.amount to 32, Drive.output to -8, f1.cutoff to 2400
macro Under: f1.cutoff to 170
macro Alarm: Sour.octave to 2, Sour.level by 3, f1.cutoff to 5000
macro Far: Reverb.mix to 65, Reverb.decay to 3
random 1: rate 4.80, smooth 42, seed 247
route random 1 > f1.cutoff 4, both
route random 1 > Breath.level 4, both
set Analog 15, Voice spread 7
set Epic 10, Bass 8, OTT 32
)",
R"(Card Flick
A stiff card snapped off a deck and laid on a table. Try Deck for a riffle.
card, paper, game, snap, dry
main 6.6
layer Bend: Idol, Shape 1 2, Level 1 20, Noise 100, Colour 1.2, Drift 6, velocity 100, mix -5, level -7.6, octave 1, amp 0.05 0.01 0 0.01, curve -50
layer Snap: Strings / Plucked / Nylon, velocity 100, Place 8, Force 90, Decay 0.1, Damping 95, Stiffness 80, Body mix 30, mix 0, level 2.0, octave 1, amp 0.001 1 100 0.05
layer Slap: Legion / Hand drum, velocity 100, Skin 60, Hit 80, Damping 85, mix -1, level -3.6, amp 0.001 1 100 0.06
layer Table: Iron / Plate / Wood / Hand, Hardness 40, Decay 0.12, Damping 60, Size -7, velocity 100, mix -5, level 0.8, octave -1, amp 0.001 1 100 0.1
layer Off: Idol, Shape 1 3, Level 1 100, delay 0.05, amp 0 0.03 0 0.02, mute, key follow 0
layer Down: Idol, Shape 1 3, Level 1 100, delay 0.17, amp 0 0.02 0 0.02, mute, key follow 0
tie Off > Snap strike 95, own 0, threshold -36, hold 25, before 6
tie Down > Slap strike 95, own 0, threshold -34, before 6
tie Slap > Table excite 90, own 0
tie Bend > Snap ring 40, bias 60
filter 1: OTA high-pass, cutoff 220, reso 5, drive 5
fx EQ: Bell 2600 3 0.9, High shelf 11500 -3.4 0.7
fx Reverb: Room, size 6, decay 0.25, mix 9
gesture 0.24: once, key C3, pitch 0:-4 0.25:5 0.4:0 1:0
set Drift 44, Voice spread 10
random 2: rate 1.67, smooth 60, seed 563
route random 2 > f1.cutoff 3.6, both
route random 2 > Bend.level 1.2, both
route random 2 > Snap.fine 6, both
fx Drive: Tube, amount 4.2
fx Compressor: threshold -28, ratio 3, attack 0.1, release 60, makeup 8
macro Deck: Slap.octave to 1, Down.delay to 0.09, Off.delay to 0.02, Snap.level by 5
macro Heavy: Slap.octave to -1, Table.octave to -2, Table.level by 9
macro Wait: Down.delay to 0.3
macro Plastic: Snap.Stiffness to 5, Snap.octave to 2, Slap.Skin to 100, Slap.octave to 1, Table.level by -10
macro Table: Table.level by 20, Table.Decay to 0.8, Table.Damping to 25, Slap.level by -6
macro Velvet: Slap.level by -18, Bend.level by 5
macro Air: Bend.level by 11
macro Cellar: Reverb.mix to 60, Reverb.decay to 1.6
random 1: rate 5.10, smooth 70, seed 604
route random 1 > f1.cutoff 5, both
route random 1 > Bend.fine 5, both
route random 1 > Table.level 5, both
set Analog 18, Voice spread 12
route velocity > Slap.Hit 30
set Epic 10, Bass 8, OTT 32
)",
R"(Empty Purse
Two fingers in a leather pouch, one lonely coin, and no. Try Silver.
negative, coin, inventory, foley
main 5.4
layer Leather: Strings / Bowed / Gut, Speed 9, Force 85, Rosin 90, Size -4, Body mix 70, mix -4, level 2.0, amp 0.02 0.12 0 0.05
layer Rummage: Idol, Level 1 0, Noise 100, Colour 0.7, Drift 6, mix -7, level -14.3, amp 0.03 0.16 0 0.06
layer Coin: Legion / Scrap metal, Object 45, Hardness 80, Damping 30, mix -1, level -2.9, octave 1, amp 0.001 1 100 0.4, to effects
layer Rim: Iron / Plate / Bronze / Stick / Rings on, Hardness 85, Contact 0.2, Decay 0.7, Damping 20, Size 10, mix -2, level -11.2, octave 2, amp 0.001 1 100 0.5, to effects
layer No: Idol, Shape 1 1.3, Level 1 100, Shape 2 0, Level 2 40, Tune 2 0.15, Drift 6, mix 0, level -9.3, octave -1, drive 4, delay 0.28, amp 0.004 0.116 0 0.05, loop
layer Drop: Idol, Shape 1 3, Level 1 100, delay 0.13, amp 0 0.05 0 0.02, mute, key follow 0
tie Drop > Coin strike 90, own 0, threshold -34, hold 25, before 6
tie Coin > Rim strike 70, own 0, threshold -34, hold 28, before 4
tie Leather > Rummage ring 80, bias 15
steps 1: rate 1/16, count 4, values 0 0 0 1, per voice on
route steps 1 > No.semitone to -4
route lane 1 > No.level by -50
filter 1: State low-pass, cutoff 3200, reso 8, drive 4
fx Reverb: Room, size 8, decay 0.4, mix 12
gesture 0.5: once, key C3, lane 1 0:0 0.84:0 0.86:1 1:1
set Drift 38, Voice spread 25
random 2: rate 1.56, smooth 60, seed 252
route random 2 > f1.cutoff 2.3, both
route random 2 > Leather.level 1.2, both
route random 2 > Rummage.fine 4, both
fx Drive: Transformer, amount 4.8, bias 24
fx EQ: High shelf 10833 -5.6 0.7
macro Clumsy: Leather.decay to 0.4, Rummage.decay to 0.4, Rummage.level by 8
macro Leather: Leather.level by 10, Leather.decay to 0.3, Rummage.level by -8, Coin.level by -4
macro Cloth: Rummage.level by 14, Leather.level by -16
macro No: No.level by 7, Coin.level by -8, Rim.level by -8
macro Silver: Rim.Decay to 2, Coin.Damping to 5
macro Bigger: Coin.octave to 0, Rim.Size to -4, No.octave to -2
macro Dry: f1.cutoff to 500, Coin.level by -10
macro Vault: Reverb.mix to 60, Reverb.decay to 2.4
random 1: rate 7.20, smooth 50, seed 904
route random 1 > f1.cutoff 4, both
route random 1 > Leather.fine 8, both
route random 1 > Rim.level 4, both
set Analog 15, Voice spread 6
set Epic 10, Bass 8, OTT 32
)",
R"(Coin Purse
A few coins change hands.
coin, money, pickup, game
main 2.4
layer One: Iron / Bar / Bronze / Stick / Rings on, Hardness 90, Decay 0.35, octave 2, mix -3, level 0.1, amp 0 0.25 0 0.1
layer Two: Iron / Bar / Bronze / Stick / Rings on, Hardness 95, Decay 0.45, octave 2, semitone 5, mix 0, level 2.0, delay 0.07, starts at delay, amp 0 0.35 0 0.15
layer Three: Iron / Bar / Bronze / Stick / Rings on, Hardness 80, Decay 0.3, octave 2, semitone 2, mix -5, level -1.7, delay 0.12, starts at delay, amp 0 0.2 0 0.1
layer Bag: Legion / Shakers, Object 30, Shake 60, Decay 30, mix -12, level 5.6, amp 0.005 0.15 0 0.05
fx Reverb: Room, size 6, decay 0.4, mix 8
gesture 0.7: once, key C3
filter 1: State low-pass, cutoff 16000
fx Drive: Tape, amount 2
random 1: rate 4.6, smooth 31, seed 455
route random 1 > One.fine 8, both
route random 1 > Two.level 6, both
route velocity > f1.cutoff 16
macro Hoard: Bag.level by 11, Bag.decay to 0.5
macro Gold: One.Decay to 1.2, Two.Decay to 1.4
macro Copper: One.Damping to 70, Two.Damping to 70
macro Bigger: One.octave to 1, Two.octave to 1, Three.octave to 1
macro Hall: Reverb.mix to 35, Reverb.decay to 3
macro Muffle: f1.cutoff to 338
macro Heat: Drive.amount to 20, Drive.output to -6
macro Stretch: One.decay to 0.8, Two.decay to 1.0
set Drift 13, Voice spread 10
set Epic 10, Bass 8, OTT 32
)",
R"(Level Up
Three rising tones and a shimmer.
level up, reward, fanfare, game
main 1.4
layer Low: Iron / Bell / Glass / Mallet / Rings on, Hardness 55, Decay 1.4, octave 1, mix -3, level 0.7, amp 0.001 0.8 0 0.4
layer Mid: Iron / Bell / Glass / Mallet / Rings on, Hardness 60, Decay 1.6, octave 1, semitone 4, mix -3, level 0.8, delay 0.11, starts at delay, amp 0.001 0.9 0 0.5
layer High: Iron / Bell / Glass / Mallet / Rings on, Hardness 65, Decay 2.2, octave 1, semitone 7, mix -1, level 2.0, delay 0.22, starts at delay, amp 0.001 1.3 0 0.7
layer Horns: Idol, Shape 1 2, Level 1 70, Shape 2 2, Level 2 60, Tune 2 0.1, mix -10, level -10.2, delay 0.22, starts at delay, amp 0.02 0.8 0 0.3, to f1
layer Shine: Legion / Sparks, Scatter 80, Density 75, Filter 90, octave 2, mix -14, level 6.0, delay 0.24, starts at delay, amp 0.05 1 0 0.4
filter 1: State low-pass, cutoff 3500, reso 10
fx Reverb: Plate, size 30, decay 1.8, mix 20
gesture 1.8: once, key C3
fx Drive: Tape, amount 2
random 1: rate 3.8, smooth 59, seed 456
route random 1 > Low.fine 8, both
route random 1 > Mid.level 6, both
route velocity > f1.cutoff 16
macro Triumph: Horns.level by 9
macro Sparkle: Shine.level by 10
macro Humble: Horns.level by -20, Shine.level by -20
macro Long: High.Decay to 5, High.decay to 3
macro Hall: Reverb.mix to 35, Reverb.decay to 3
macro Muffle: f1.cutoff to 419
macro Heat: Drive.amount to 18, Drive.output to -6
macro Stretch: Low.decay to 2.4, Mid.decay to 2.7
set Drift 11, Voice spread 15
set Epic 10, Bass 8, OTT 32
)",
R"(Quest Failed
Two falling notes and a dull door.
fail, defeat, menu, game
main 4.2
layer First: Iron / Bell / Bronze / Mallet / Rings on, Hardness 30, Decay 1.5, mix -2, level -0.5, amp 0.001 0.7 0 0.3
layer Second: Iron / Bell / Bronze / Mallet / Rings on, Hardness 25, Decay 2.5, semitone -6, mix 0, level 2.0, delay 0.32, starts at delay, amp 0.001 1.5 0 0.6
layer Moan: Choir / Bass / Soft / from O / to U, Count 3, octave -1, semitone -6, mix -9, level -6.9, delay 0.34, starts at delay, amp 0.08 1.2 0 0.4
layer Door: Legion / Bass drum, Attack 25, Brightness 20, Decay 45, octave -2, mix -4, level -2.3, delay 0.32, starts at delay, amp 0.001 0.5 0 0.1
filter 1: State low-pass, cutoff 2400, reso 10
fx Reverb: Hall, size 30, decay 1.8, mix 18
gesture 2: once, key C3
fx Drive: Tape, amount 2
random 1: rate 3.9, smooth 51, seed 457
route random 1 > First.fine 8, both
route random 1 > Second.level 6, both
route velocity > f1.cutoff 18
macro Grim: Moan.level by 9
macro Lower: First.octave to -1, Second.octave to -1
macro Dry: Reverb.mix to 4
macro Toll: Second.Decay to 7, Second.decay to 4
macro Muffle: f1.cutoff to 357
macro Heat: Drive.amount to 25, Drive.output to -6
macro Stretch: First.decay to 2.1, Second.decay to 4.5
macro Detune: First.fine to 45, Second.fine to -40
set Drift 6, Voice spread 10
set Epic 10, Bass 8, OTT 32
)",
R"(Parchment Unroll
A scroll opens with a dry whisper.
paper, scroll, open, ui
main -6.2
layer Rustle: Noise / Tape, Colour 65, Grain 75, Low cut 900, mix 0, level 2.0, amp 0.08 0.35 0 0.1, to f1
layer Fibres: Legion / Falling grains, Scatter 50, Grains 80, Direction 60, octave 2, mix -8, level 4.5, amp 0.05 0.4 0 0.1
layer Rod: Iron / Bar / Wood / Mallet, Hardness 60, Decay 0.08, mix -9, level 6.0, delay 0.38, starts at delay, amp 0 0.08 0 0.04
filter 1: State low to high, cutoff 2000, reso 15
env 2: attack 0.25, decay 0.2, sustain 0
route env 2 > f1.cutoff 25
random 2: rate 30, smooth 0, seed 207
route random 2 > Rustle.level 30, both
gesture 0.8: once, key C3
fx Drive: Tape, amount 2
fx Reverb: Room, size 10, decay 1.0, mix 9
random 1: rate 0.7, smooth 48, seed 458
route random 1 > Rustle.fine 8, both
route random 1 > Fibres.level 6, both
route velocity > f1.cutoff 18
macro Older: Rustle.drive to 14, f1.cutoff to 900
macro Long scroll: Rustle.decay to 0.9, Fibres.decay to 0.9
macro Knock: Rod.level by 9
macro Crisp: Fibres.level by 8
macro Hall: Reverb.mix to 35, Reverb.decay to 3
macro Heat: Drive.amount to 25, Drive.output to -6
macro Stretch: Rustle.decay to 1.0, Fibres.decay to 1.2
macro Detune: Rustle.fine to 35, Fibres.fine to -30
set Drift 13, Voice spread 12
set Epic 10, Bass 8, OTT 32
)",
R"(Hover Glimmer
A very small shine for something under the cursor.
hover, soft, glint, ui
main -0.7
layer Glint: Codex / Glass Rim / Spectral, Frame 30, octave 2, mix 0, level 2.0, amp 0.01 0.16 0 0.08
layer Air: Idol, Level 1 0, Noise 100, Colour 1.8, mix -14, level -11.5, amp 0.02 0.1 0 0.05
gesture 0.4: once, key C4
filter 1: State low-pass, cutoff 16000
fx Drive: Tape, amount 2
fx Reverb: Room, size 12, decay 0.9, mix 11
random 1: rate 0.5, smooth 58, seed 459
route random 1 > Glint.fine 8, both
route random 1 > Air.level 6, both
route velocity > f1.cutoff 16
macro Warmer: Glint.octave to 1
macro Trail: Glint.decay to 0.6
macro Breathy: Air.level by 12
macro Bright: Glint.Frame to 110
macro Hall: Reverb.mix to 35, Reverb.decay to 3
macro Muffle: f1.cutoff to 391
macro Heat: Drive.amount to 22, Drive.output to -6
macro Stretch: Glint.decay to 0.6, Air.decay to 0.6
set Drift 9, Voice spread 16
route velocity > Glint.level 22
route velocity > Air.level 22
set Epic 10, Bass 8, OTT 32
)",
R"(Potion Cork
The stopper comes out and something fizzes.
potion, bottle, pop, game
main 3.6
layer Pop: Idol, Shape 1 0, Level 1 100, mix 0, level 2.0, amp 0 0.07 0 0.03
layer Glass: Iron / Bell / Glass / Stick / Rings on, Hardness 70, Decay 0.3, octave 1, mix -9, level -4.2, amp 0 0.2 0 0.1
layer Fizz: Legion / Droplets, Scatter 90, Density 90, Chord 0, octave 2, mix -10, level 0.1, delay 0.09, starts at delay, amp 0.01 0.6 0 0.2
env 2: attack 0, decay 0.05, sustain 0
route env 2 > Pop.fine -100
route env 2 > Pop.Tune 1 to -18
fx Reverb: Room, size 6, decay 0.4, mix 10
gesture 0.9: once, key C4
filter 1: State low-pass, cutoff 16000
fx Drive: Tape, amount 2
random 1: rate 1.8, smooth 60, seed 460
route random 1 > Pop.fine 8, both
route random 1 > Glass.level 6, both
route velocity > f1.cutoff 10
macro Big bottle: Pop.octave to -1, Glass.octave to 0
macro Bubbling: Fizz.level by 9, Fizz.decay to 1.5
macro Clink: Glass.level by 11
macro Dry: Reverb.mix to 0
macro Muffle: f1.cutoff to 423
macro Heat: Drive.amount to 23, Drive.output to -6
macro Stretch: Pop.decay to 0.6, Glass.decay to 0.6
macro Detune: Pop.fine to 30, Glass.fine to -40
set Drift 14, Voice spread 15
set Epic 10, Bass 8, OTT 32
)",
R"(Denied
A blunt double buzz; you can't do that yet.
error, deny, buzz, ui
main 8.0 4.2
layer Buzz: Idol, Shape 1 3, Level 1 80, Shape 2 3, Level 2 70, Tune 2 -0.9, octave -1, mix 0, level -18.6, amp 0.002 1 100 0.02, to f1
layer Knock: Iron / Plate / Wood / Hammer, Hardness 40, Decay 0.1, semitone -7, mix -6, level 2.0, amp 0 0.1 0 0.05
filter 1: Ladder low-pass 24, cutoff 1100, reso 20, drive 10
gesture 0.32: once, key C3, level 0:1 0.38:1 0.4:0 0.55:0 0.57:1 0.95:1 1:0
fx Drive: Tape, amount 2
fx Reverb: Room, size 18, decay 1.2, mix 10
random 1: rate 3.2, smooth 67, seed 461
route random 1 > Buzz.fine 8, both
route random 1 > Knock.level 6, both
route velocity > f1.cutoff 16
macro Harsher: Buzz.drive to 18, f1.cutoff to 3000
macro Softer: f1.cutoff to 450
macro Higher: Buzz.octave to 0
macro Wooden: Knock.level by 10, Buzz.level by -12
macro Hall: Reverb.mix to 35, Reverb.decay to 3
macro Heat: Drive.amount to 20, Drive.output to -6
macro Stretch: Buzz.decay to 3.0, Knock.decay to 0.6
macro Detune: Buzz.fine to 30, Knock.fine to -40
set Drift 10, Voice spread 15
set Epic 10, Bass 8, OTT 32
)",
R"(Map Pin
A clean tick and tone for marking a place.
select, confirm, tick, ui
main 0.2
layer Tick: Iron / Bar / Wood / Mallet / Rings on, Hardness 80, Decay 0.1, octave 2, mix -6, level 6.0, amp 0 0.08 0 0.04
layer Tone: Idol, Shape 1 0.5, Level 1 90, octave 1, semitone 7, mix 0, level 1.5, delay 0.04, starts at delay, amp 0.003 0.18 0 0.08
layer Body: Legion / Hand drum, Skin 50, Hit 40, Damping 80, mix -10, level -1.1, amp 0 0.08 0 0.04
fx Reverb: Room, size 8, decay 0.5, mix 10
gesture 0.45: once, key C3
filter 1: State low-pass, cutoff 16000
fx Drive: Soft clip, amount 14
random 1: rate 3.1, smooth 34, seed 462
route random 1 > Tick.fine 8, both
route random 1 > Tone.level 6, both
route velocity > f1.cutoff 16
macro Deeper: Tone.octave to 0, Tick.octave to 1
macro Ringing: Tone.decay to 0.6
macro Woody: Tick.level by 8, Tone.level by -8
macro Room: Reverb.mix to 40
macro Muffle: f1.cutoff to 313
macro Heat: Drive.amount to 18, Drive.output to -6
macro Stretch: Tick.decay to 0.6, Tone.decay to 0.6
macro Detune: Tick.fine to 30, Tone.fine to -30
set Drift 10, Voice spread 12
route velocity > Tick.level 22
route velocity > Tone.level 22
set Epic 10, Bass 8, OTT 32
)",
R"(Legendary Drop
Loot worth having: a gold strike, a choir breath and coins.
ui, loot, reward, gold
main 2.8
layer Gold: Iron / Bell / Bronze / Hammer, Hardness 80, Decay 5, Damping 35, Size 4, Noise 25, level -7, amp 0.001 1.8 0 1, to f1
layer Ahh: Choir / Bass / Hard / from A / to A, Count 5, Throat 3, Air 30, Tension 70, Vibrato 15, Glide 300, octave 0, level -9, amp 0.03 1.4 0 0.8, to f1
layer Coins: Legion / Droplets, Scatter 80, Density 80, Chord 60, octave 2, level -11, amp 0.001 0.7 0 0.3, delay 0.08, starts at delay, to effects
layer Boom: Legion / Bass drum, Attack 55, Brightness 30, Decay 65, Strike 95, octave -2, level -8, amp 0.001 0.35 0 0.2, to direct
filter 1: State low-pass, cutoff 16000, reso 8, drive 5
fx Drive: Tape, amount 2
fx Compressor: threshold -24, ratio 4, attack 14, release 160, makeup 5
fx Delay: Stones: Tumbling Arpeggio, mix 16
fx Reverb: Plate, size 25, decay 2, mix 18
gesture 1.6: once, key C3
macro Weight: Boom.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 78
macro Gold: Gold.level by +8
macro Ahh: Ahh.level by +8
set Epic 14, Bass 12, OTT 34, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Tail 50, Scale 4
)",
R"(War Table Confirm
A stone piece set down hard on a map, with a short low horn.
ui, confirm, strategy, stone
main 8.0 2.5
layer Piece: Iron / Bar / Stone / Hammer, Hardness 85, Decay 0.2, Damping 35, Size -6, Noise 25, level -4, amp 0.001 0.25 0 0.1, to f1
layer Table: Legion / Hand drum, Skin 35, Hit 70, Damping 45, octave -1, level -7, amp 0.001 0.3 0 0.2, to effects
layer Horns: Legion / War horns, Section 20, Blow 80, Growl 65, octave -1, level -13, amp 0.02 0.4 0 0.15, delay 0.05, starts at delay, to effects
filter 1: State low-pass, cutoff 12000, reso 8, drive 5
fx Drive: Tape, amount 4
fx Compressor: threshold -24, ratio 4, attack 14, release 160, makeup 5
fx Reverb: Room, size 15, decay 0.7, mix 12
gesture 0.8: once, key C3
macro Weight: Piece.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 78
macro Table: Table.level by +8
macro Horns: Horns.level by +8
set Epic 14, Bass 12, OTT 34, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Tail 50, Scale 4
)",
    };
}
