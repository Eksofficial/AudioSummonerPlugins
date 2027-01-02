#pragma once

// What each module is and what each dial does: the words for the sidebar and the hover tooltips.

#include "ConflagrationGraph.h"
#include <map>

namespace cfl
{
    struct ModuleDoc { const char* type; const char* blurb; };

    // in the order of the sidebar: sources, then modulators, then time, then shapers, then the ends
    inline const std::vector<ModuleDoc>& moduleDocs()
    {
        static const std::vector<ModuleDoc> d =
        {
            { "input",    "The track you put the plugin on." },
            { "siren",    "A plain tone: sine, triangle, saw, square or pulse. A gate makes it play notes. Try the rack with it." },
            { "static",   "Noise from white through pink to brown, with crackle." },
            { "stair",    "A tone that climbs (or sinks) forever." },
            { "tide",     "A slow wave that wanders, wanes and can follow the host's bar." },
            { "hound",    "Follows the loudness, bites at every hit and howls the pitch." },
            { "bones",    "Dice with a mood, and the Lorenz butterfly as three moving values." },
            { "relics",   "Six macros and two buttons, Light and Snuff, that you turn by hand." },
            { "ember", "Two envelopes: Cycle, AR or ASR, an end pulse for each, and a blend between them. From two milliseconds to a minute." },
            { "sigil", "A wave you draw. Loop it as an LFO, fire it once as an envelope, or let a gate scrub through it." },
            { "candle",   "A clock that burns down: it slows as the flame gutters." },
            { "morse",    "Type a word and it is sent as a gate, a pitch for each letter." },
            { "beads",    "A rosary rhythm: some beads are prayers, and Doubt skips some." },
            { "bell", "A clock, divided by 2, 3, 4, 8 and N, and multiplied by 2, 3 and 4 with swing." },
            { "runes", "Four channels of eight steps: a gate and a CV on each, glide per step, a scale to keep the notes right. Click and drag to write." },
            { "filter",   "Four filters (OTA, Ladder, Comb, Formant) and four modes, with drive, phase, ping and a low-pass gate." },
            { "drive",    "Heat: tanh saturation that keeps its level." },
            { "pitch",    "Moves the pitch without changing the length (Aether's engine)." },
            { "echo",     "Repeats with a tone control; Wow makes it a tape." },
            { "reverb",   "A dark room (an eight-line feedback network)." },
            { "altar", "A DJ-style three band EQ (turn a band down all the way and it is gone) and a compressor you can push into saturation." },
            { "scythe", "A stereo compressor with a key input, a key filter, a Warm mode and a ratio that goes past infinity, which reshapes a hit." },
            { "scorch", "Three distortions (soft clip, wavefolder, RAT-style) blended by Character, a low cut, +12 dB and a DJ filter after." },
            { "shroud", "Two VCAs with attenuverters. A fast slew takes the clicks out, and the gain pushes it into saturation or a hard limit." },
            { "vigil",    "Ducks its input while a key sound is loud, and opens again after a hold." },
            { "offering", "Four inputs in one, with a tithe sent to a second output." },
            { "sunder",   "Splits one sound in three: lows, mids and highs; or hits and body; or loud and quiet. They add back to the original." },
            { "nave",     "Any sound into a 7.1 room: the centre, the ambience behind you, the low end to the LFE. Put the track on 7.1." },
            { "atten",    "A tiny attenuator for a control or gate signal: turn it down on its way. Fits between modules." },
            { "invert",   "A tiny inverter: a control signal turned over; in Gate mode, on becomes off. Fits between modules." },
            { "gathering", "A four channel mixer: level and balance, two sends, two returns." },
            { "labyrinth", "Eight delay lines that tangle: with the Plexus down they are separate echoes, with it up they are one reverb." },
            { "noise", "Lays noise over your track: silent at rest, and the fire brings it up. Colour sweeps it from a rumble to thin air." },
            { "tone", "Lays a note over your track: silent at rest, and the fire brings it up. Take its Pitch up for a riser, down for a drop." },
            { "gutter", "A tape that stops: Pull slows it until it stands still, then it jumps back or spins up." },
            { "seize", "Grabs the last beat on the grid and repeats it: shorten it into a roll, play it backwards, at half or double speed." },
            { "mimic", "A stereo repeater in four zones, from a plucked-string ring to a ten second loop. Skew, halo, color, and a reverse." },
            { "canticle", "An echo with a pitch shifter in its feedback, two octaves either way, a saturating loop, a freeze and tempo sync." },
            { "crypt", "A reverb with no presets: from a coffin to the heavens, to infinite decay, with absorption, modulation, tilt and a reversed tail." },
            { "return",   "Delays by one sample: the way to make a loop of fuses." },
            { "out",      "The world: what you hear. A module with no road to an Out does nothing." },
        };
        return d;
    }

    inline std::string blurbOf (const std::string& type)
    {
        for (const auto& d : moduleDocs()) if (type == d.type) return d.blurb;
        return {};
    }

    inline std::string paramHelp (const std::string& type, int i)
    {
        static const std::map<std::string, std::vector<const char*>> m =
        {
            { "input",    { "How loud the track is going into the rack." } },
            { "out",      { "The level of everything that reaches this Out." } },
            { "siren",    { "The wave. Sine, triangle, saw, square, pulse.", "The note. A control on Pitch CV bends it, 1.0 is two octaves.", "How long a note takes to die after the gate lets go (only with a gate patched).", "How loud.", "The width of the pulse wave.", "How fast the note comes in when a gate is patched (the built-in VCA).", "How loud the note stays while the gate is held." } },
            { "static",   { "White (bright), pink, brown (dark).", "Pops that come and go.", "How loud." } },
            { "stair",    { "Climb or sink, and how fast. The middle stands still.", "The middle pitch of the tone.", "How few octaves sound at once.", "How loud." } },
            { "tide",     { "How fast it turns, 0.02 to 20 times a second. With Moon on, how many bars a turn takes.", "Sine, triangle, saw, square, smooth random, stepped random.", "How far it swings, up and down.", "How much the speed drifts by itself.", "How fast the swing dies away; it starts again with the song.", "On: it follows the host's bars." } },
            { "hound",    { "How quickly it notices a louder sound.", "How slowly it lets go.", "How hot the level output runs.", "How easily it bites. Higher finds softer hits.", "How big the level and howl outputs are." } },
            { "bones",    { "How often a die is thrown when no clock is patched.", "How slowly one throw glides into the next.", "How likely the next throw stays close to the last one.", "How fast the butterfly flies.", "Another seed, another run.", "How big the outputs are: 0 is nothing, 100 is all of them." } },
            { "relics",   { "A macro: -1 to 1 around the middle.", "A macro: -1 to 1 around the middle.", "A macro: -1 to 1 around the middle.", "A macro: -1 to 1 around the middle.", "A macro: -1 to 1 around the middle.", "A macro: -1 to 1 around the middle.", "A button: a gate while it is on.", "A button: a gate while it is on." } },
            { "candle",   { "How fast it ticks.", "How much it slows as the flame burns down. A Light fuse or the song starting relights it.", "How late every other tick comes.", "Ticks to a beat: 1, 2, 4 or 8.", "On: follows the host's tempo." } },
            { "morse",    { "Which scale the letters play in.", "How many octaves the letters spread over.", "On: starts again at the end of the text.", "How fast it is sent when nothing is patched into Clock: a note value of the host's tempo." } },
            { "beads",    { "How many beads on the ring, 2 to 16.", "How many of them are prayers.", "Turns the ring.", "The chance that a prayer is skipped (it rings Miss).", "Another seed for the doubt.", "How fast the ring turns when nothing is patched into Clock: a note value of the host's tempo." } },
            { "filter",   { "Where it filters.", "How sharply it rings at the cutoff.", "OTA (12 dB), Ladder (24 dB), Comb, Formant.", "Low-pass, high-pass, band-pass, notch. In Formant: the voice (bass, tenor, alto, soprano).", "Pushes the sound into the filter harder.", "Mixes in a phase shift that sweeps with the cutoff.", "How much a gate on Ping opens the filter and the level, like a vactrol.", "How hard a gate on Ping clicks the filter, so a high Reso rings." } },
            { "drive",    { "How hard the sound is pushed. A control on Amount CV adds to it." } },
            { "pitch",    { "Up or down two octaves. A control on Pitch CV adds up to a octave.", "Moves the voice's formants.", "Shifted against the original." } },
            { "echo",     { "The time between repeats, 10 ms to 1.5 s. A control on Time CV doubles or halves it.", "How many repeats.", "How dark the repeats get.", "Turns it into a tape: the time drifts and the loop saturates.", "How much echo is heard." } },
            { "reverb",   { "The size of the room.", "How long it rings, 0.3 to 12 s.", "How dark the tail is.", "How much reverb is heard." } },
            { "vigil",    { "How loud the key must be to close it.", "How long it stays closed after the key goes quiet.", "How much of the input leaks through while it is closed.", "How slowly it opens again." } },
            { "offering", { "Level of input A.", "Level of input B.", "Level of input C.", "Level of input D.", "How much of the mix goes to the Tithe output instead of Out." } },
            { "runes", { "How many steps run, 1 to 8.", "Forward, backward, back and forth, or random.", "Keeps the notes on a scale, or Free.", "How many octaves the step heights spread over.", "How slowly a glide step slides.", "How long each gate stays on.", "How fast the steps go when nothing is patched into Clock: a note value of the host's tempo." } },
            { "sigil", { "How long one pass of the drawing takes, 0.05 to 75 seconds. A control on Rate CV speeds it up or slows it.", "Loop, Once (on a gate), or Gate (it moves only while the gate is held).", "How big the drawing is. Below the middle it is smaller.", "Moves the whole drawing up or down.", "Rounds off the corners." } },
            { "ember", { "Cycle runs by itself, AR plays once on a gate, ASR holds while the gate is held.", "How long envelope A takes to rise.", "How long envelope A takes to fall.", "The mode of envelope B.", "How long envelope B takes to rise.", "How long envelope B takes to fall.", "The Blend output: all A, all B, or between.", "The shape of the rise and fall: quick and bent, straight, or slow to start.", "How big the envelope outputs are." } },
            { "bell", { "Sets the /N output, 2 to 16.", "Delays every second multiplied tick.", "How fast the pulse is when nothing is patched into Clock: a note value of the host's tempo." } },
            { "shroud", { "How much CV 1 opens VCA 1. Below the middle it turns the signal over.", "How much CV 2 opens VCA 2.", "The level of both.", "Turns the gain up into saturation.", "Soft rounds it, Hard clips it flat.", "How fast the VCA moves: low is smooth, high is snappy." } },
            { "gathering", { "Level of channel 1.", "Level of channel 2.", "Level of channel 3.", "Level of channel 4.", "Balance of channel 1.", "Balance of channel 2.", "Balance of channel 3.", "Balance of channel 4.", "How much of the mix, after the faders, goes to Send A.", "How much, before the faders, goes to Send B." } },
            { "altar", { "The low band. All the way down kills it.", "The mid band.", "The high band.", "The compressor: lower threshold, higher ratio. High settings saturate.", "How fast it grabs and lets go.", "The output level." } },
            { "scythe", { "How fast it grabs, 0.1 to 100 ms.", "How fast it lets go, 10 ms to 2 s.", "Lower this and more of the sound is squeezed.", "How hard. All the way up goes past infinity: a louder hit gets quieter.", "Makeup gain.", "A filter on the key, so low notes do not pump it.", "The key filter's frequency.", "Adds a little tube warmth." } },
            { "scorch", { "How hard it is pushed.", "Soft clip, then a wavefolder, then a RAT-style distortion.", "Adds 12 dB more drive.", "Cuts the low end before the distortion so it stays tight.", "A DJ filter after: left closes the top, right closes the bottom.", "How much distortion against the clean sound.", "The output level." } },
            { "labyrinth", { "How many paths and how tangled: down is separate echoes, up is a reverb.", "The time between the paths: tight room to long echoes.", "How long it lasts. All the way up is forever.", "Smears the echoes.", "Darkens or brightens what comes back.", "How much left and right mix.", "How much is heard." } },
            { "noise", { "How loud the noise is over your track.", "Under the middle it is muffled and opens; over it, the bottom falls away.", "From one noise in the middle to two, left and right." } },
            { "tone", { "How loud the note is over your track.", "Its pitch, 40 Hz to 5 kHz.", "Sine, triangle, saw or square.", "Tunes the two sides apart." } },
            { "gutter", { "How far the tape is slowed. At 100 % it stands still.", "How long a full stop takes.", "How it slows: low dives at once, high holds on and then falls.", "Cut: back to the present at once. Spin: the tape runs up to speed first." } },
            { "seize", { "On: the last beat is held and repeats. It starts on the grid.", "How much is held, as a note length.", "Halves the repeat, up to three times.", "Half, normal or double speed.", "Backwards.", "Rounds the edges of the repeat.", "How much of the repeat replaces the sound." } },
            { "mimic", { "Which range of repeat times: A is a ring, B a flange, C an echo, D a loop.", "The repeat time inside the zone. A clock patched in locks it to the beat.", "Makes left and right repeat at different times.", "How many repeats. Past the top they never end.", "Smears the repeats between left and right.", "Darkens or thins the repeats as they go.", "Fwd or Back: backwards repeats.", "How much is heard." } },
            { "canticle", { "The echo time, 7 ms to 1.7 s. A clock patched in locks it to the beat.", "How many repeats.", "Moves every repeat up or down, two octaves either way. A control on Pitch CV adds up to an octave.", "How much is heard.", "On: the echo holds and plays on, shifting each time round.", "Pushes the feedback into saturation.", "How dark the repeats are." } },
            { "crypt", { "From a coffin to the heavens.", "How long it lasts. All the way up is forever.", "Time before the reverb starts, 7 to 500 ms.", "Plays the tail backwards: it swells into the sound.", "How quickly the highs die.", "How much the lines wobble: chorus, doppler, shimmer.", "Down: warm and dark. Up: thin and bright.", "How much is heard." } },
            { "sunder",   { "Freq splits by pitch, Hits by attack (hits and body), Loud by level (loud and quiet).", "Where the lows end (Freq mode).", "Where the highs begin (Freq mode).", "Hits: how easily a hit is found. Loud: where loud begins." } },
            { "nave",     { "How much of what both sides share goes to the centre.", "How much ambience is sent behind you.", "How far back and how dark it sits.", "A room made for the surrounds.", "Keeps hits and steps in the front.", "How much low end goes to the LFE.", "A slow drift of the ambience around the room.", "The level of every channel.", "Widens a mono sound before it is spread: copies of it, a few milliseconds apart, go left and right." } },
            { "atten",    { "How much of the signal gets through, 0 to all." } },
            { "invert",   { "CV turns the signal over (up becomes down); Gate swaps on and off." } },
        };
        auto it = m.find (type);
        if (it == m.end() || i < 0 || i >= (int) it->second.size()) return {};
        return it->second[(size_t) i];
    }


    // what a jack is for (the hover help): "module.jack" -> a sentence
    inline std::string portHelp (const std::string& type, const std::string& port)
    {
        static const std::map<std::string, const char*> m =
        {
            { "filter.in", "The sound to filter." }, { "gutter.in", "The sound on the tape." }, { "noise.in", "The sound the noise is laid over." }, { "tone.in", "The sound the note is laid over." }, { "seize.in", "The sound to seize." }, { "filter.cv", "Moves the cutoff: positive opens it, negative closes it." }, { "filter.ping", "A gate here rings the filter, and opens the low-pass gate." },
            { "drive.in", "The sound to heat." }, { "drive.cv", "Adds to the Amount dial." }, { "echo.in", "The sound to repeat." }, { "echo.cv", "Doubles or halves the echo time (a tape bend)." },
            { "reverb.in", "The sound to put in a room." }, { "pitch.in", "The sound to move in pitch." }, { "pitch.cv", "Bends the pitch: 1.0 is a whole octave." },
            { "siren.pitch", "Bends the note: 1.0 is two octaves. A gate or a sequencer can play it." }, { "siren.gate", "A gate plays a note: the built-in VCA opens on it and closes when it lets go." },
            { "stair.rate", "Speeds the climb or turns it round." }, { "vigil.in", "The sound that gets ducked." }, { "vigil.key", "The sound that does the ducking." },
            { "hound.in", "The sound to follow." }, { "bones.clock", "Throws the dice at every tick." }, { "candle.light", "A gate relights the candle." },
            { "morse.clock", "One tick a unit. With nothing patched it follows the host's tempo (the Rate dial)." }, { "beads.clock", "One tick a bead. With nothing patched it follows the host's tempo." },
            { "bell.clock", "The pulse to divide and multiply. With nothing patched it follows the host's tempo." }, { "bell.reset", "A gate starts the count again." },
            { "runes.clock", "One tick a step. With nothing patched it follows the host's tempo." }, { "runes.reset", "A gate sends the sequence back to the start." },
            { "ember.trigA", "A gate starts envelope A." }, { "ember.trigB", "A gate starts envelope B." }, { "ember.time", "Speeds both envelopes up or slows them down." },
            { "shroud.in1", "The sound for VCA 1." }, { "shroud.cv1", "Opens VCA 1: a gate, an envelope, an LFO. Without it the VCA stays open." }, { "shroud.in2", "The sound for VCA 2 (it takes In 1 if nothing is patched)." }, { "shroud.cv2", "Opens VCA 2." },
            { "sigil.trig", "A gate fires or scrubs the drawing (see Mode)." }, { "sigil.rate", "Speeds the drawing up or slows it down." },
            { "scythe.in", "The sound to compress." }, { "scythe.key", "A sound that decides how much is squeezed (a kick, to pump a pad)." },
            { "scorch.in", "The sound to burn." }, { "scorch.drive", "Adds to the Drive dial." }, { "canticle.in", "The sound to echo." }, { "canticle.clock", "Locks the echo to a beat." }, { "canticle.pitch", "Moves every repeat: 1.0 is an octave." },
            { "mimic.in", "The sound to repeat." }, { "mimic.clock", "Locks the repeats to a beat." }, { "crypt.in", "The sound to put in the crypt." }, { "labyrinth.in", "The sound to tangle." },
            { "altar.in", "The sound to shape." }, { "sunder.in", "The sound to split." }, { "nave.in", "The sound to spread into 7.1. Use the track on a 7.1 bus; on a stereo or 5.1 track the extra channels are folded in." }, { "gathering.retA", "Comes back to the mix, as if from Send A." }, { "gathering.retB", "Comes back to the mix, as if from Send B." },
            { "out.in", "What you hear." }, { "atten.in", "A control or gate signal to turn down." }, { "invert.in", "A control or gate signal to turn over." },
        };
        auto it = m.find (type + "." + port);
        return it == m.end() ? std::string() : std::string (it->second);
    }

    inline const char* sigWords (Sig t)
    {
        switch (t)
        {
            case Sig::Audio:   return "audio: a stereo sound";
            case Sig::Control: return "control: a signal from -1 to 1 that moves a dial (negative and positive)";
            case Sig::Gate:    return "gate: on or off";
            default:           return "clock: a tick";
        }
    }
}
