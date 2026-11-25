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
            { "candle",   "A clock that burns down: it slows as the flame gutters." },
            { "morse",    "Type a word and it is sent as a gate, a pitch for each letter." },
            { "beads",    "A rosary rhythm: some beads are prayers, and Doubt skips some." },
            { "filter",   "Four filters (OTA, Ladder, Comb, Formant) and four modes, with drive, phase, ping and a low-pass gate." },
            { "drive",    "Heat: tanh saturation that keeps its level." },
            { "pitch",    "Moves the pitch without changing the length (Aether's engine)." },
            { "echo",     "Repeats with a tone control; Wow makes it a tape." },
            { "reverb",   "A dark room (an eight-line feedback network)." },
            { "vigil",    "Ducks its input while a key sound is loud, and opens again after a hold." },
            { "offering", "Four inputs in one, with a tithe sent to a second output." },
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
            { "siren",    { "The wave. Sine, triangle, saw, square, pulse.", "The note. A control on Pitch CV bends it, 1.0 is two octaves.", "How long a note rings after a gate (only with a gate patched).", "How loud.", "The width of the pulse wave." } },
            { "static",   { "White (bright), pink, brown (dark).", "Pops that come and go.", "How loud." } },
            { "stair",    { "Climb or sink, and how fast. The middle stands still.", "The middle pitch of the tone.", "How few octaves sound at once.", "How loud." } },
            { "tide",     { "How fast it turns, 0.02 to 20 times a second. With Moon on, how many bars a turn takes.", "Sine, triangle, saw, square, smooth random, stepped random.", "How far it swings, up and down.", "How much the speed drifts by itself.", "How fast the swing dies away; it starts again with the song.", "On: it follows the host's bars." } },
            { "hound",    { "How quickly it notices a louder sound.", "How slowly it lets go.", "How hot the level output runs.", "How easily it bites. Higher finds softer hits." } },
            { "bones",    { "How often a die is thrown when no clock is patched.", "How slowly one throw glides into the next.", "How likely the next throw stays close to the last one.", "How fast the butterfly flies.", "Another seed, another run." } },
            { "relics",   { "A macro: -1 to 1 around the middle.", "A macro: -1 to 1 around the middle.", "A macro: -1 to 1 around the middle.", "A macro: -1 to 1 around the middle.", "A macro: -1 to 1 around the middle.", "A macro: -1 to 1 around the middle.", "A button: a gate while it is on.", "A button: a gate while it is on." } },
            { "candle",   { "How fast it ticks.", "How much it slows as the flame burns down. A Light fuse or the song starting relights it.", "How late every other tick comes.", "Ticks to a beat: 1, 2, 4 or 8.", "On: follows the host's tempo." } },
            { "morse",    { "Which scale the letters play in.", "How many octaves the letters spread over.", "On: starts again at the end of the text." } },
            { "beads",    { "How many beads on the ring, 2 to 16.", "How many of them are prayers.", "Turns the ring.", "The chance that a prayer is skipped (it rings Miss).", "Another seed for the doubt." } },
            { "filter",   { "Where it filters.", "How sharply it rings at the cutoff.", "OTA (12 dB), Ladder (24 dB), Comb, Formant.", "Low-pass, high-pass, band-pass, notch. In Formant: the voice (bass, tenor, alto, soprano).", "Pushes the sound into the filter harder.", "Mixes in a phase shift that sweeps with the cutoff.", "How much a gate on Ping opens the filter and the level, like a vactrol.", "How hard a gate on Ping clicks the filter, so a high Reso rings." } },
            { "drive",    { "How hard the sound is pushed. A control on Amount CV adds to it." } },
            { "pitch",    { "Up or down two octaves. A control on Pitch CV adds up to a octave.", "Moves the voice's formants.", "Shifted against the original." } },
            { "echo",     { "The time between repeats, 10 ms to 1.5 s. A control on Time CV doubles or halves it.", "How many repeats.", "How dark the repeats get.", "Turns it into a tape: the time drifts and the loop saturates.", "How much echo is heard." } },
            { "reverb",   { "The size of the room.", "How long it rings, 0.3 to 12 s.", "How dark the tail is.", "How much reverb is heard." } },
            { "vigil",    { "How loud the key must be to close it.", "How long it stays closed after the key goes quiet.", "How much of the input leaks through while it is closed.", "How slowly it opens again." } },
            { "offering", { "Level of input A.", "Level of input B.", "Level of input C.", "Level of input D.", "How much of the mix goes to the Tithe output instead of Out." } },
        };
        auto it = m.find (type);
        if (it == m.end() || i < 0 || i >= (int) it->second.size()) return {};
        return it->second[(size_t) i];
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
