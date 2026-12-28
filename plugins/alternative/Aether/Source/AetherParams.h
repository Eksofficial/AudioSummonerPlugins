#pragma once

// Aether parameter table and presets.

#include "SkParams.h"
#include <vector>

namespace aet
{
    enum ParamIndex
    {
        pPitch, pFine,                   // the shift
        pFormant, pLock,                 // the voice
        pTonal, pTrans, pLink,           // artifact control
        pQuality,
        pMix, pOutput,
        pWeight, pPunch,                 // low end when pitching down
        pMode, pBody, pFTrack, pLowDetail,   // 1.2.0: engine mode, valley fill, pitch-aware formants, long low FFT
        pNote1, pNote2, pNote3, pMove1, pMove2, pMove3,   // 1.22.0: Chord mode: the notes that sound, and how far each one moves
        pSound,                          // 1.24.0: the new sound of Voice, Chord and Keep Formants, or 1.23's (sessions and presets from before keep theirs; last in the table)
        kNumParams
    };

    enum Command { cmdNone = 0 };

    inline const char* const kQualityNames[3] = { "Live", "Balanced", "Ultra" };
    inline const char* const kModeNames[4] = { "Spectral", "Voice", "PSOLA", "Chord" };
    inline const char* const kSoundNames[2] = { "1.23", "New" };
    // Chord mode's notes: 0 = Off, then E1 (MIDI 28) .. E5 (76)
    inline const char* const kNoteNames[50] =
    {
        "Off",
        "E1", "F1", "F#1", "G1", "G#1", "A1", "A#1", "B1", "C2", "C#2", "D2", "D#2",
        "E2", "F2", "F#2", "G2", "G#2", "A2", "A#2", "B2", "C3", "C#3", "D3", "D#3",
        "E3", "F3", "F#3", "G3", "G#3", "A3", "A#3", "B3", "C4", "C#4", "D4", "D#4",
        "E4", "F4", "F#4", "G4", "G#4", "A4", "A#4", "B4", "C5", "C#5", "D5", "D#5", "E5",
    };
    inline int noteMidi (float v) { const int i = (int) (v + 0.5f); return i <= 0 ? 0 : 27 + i; }

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont ("pitch",    "Pitch",            -24.0f, 24.0f, 0.01f, 0.0f, 2, "st"),
        sk::cont ("fine",     "Fine",            -100.0f, 100.0f, 0.1f, 0.0f, 1, "ct"),
        sk::cont ("formant",  "Formant",          -12.0f, 12.0f, 0.01f, 0.0f, 2, "st"),
        sk::toggle ("keepFormants", "Keep Formants", false),
        sk::cont ("tonal",    "Tonality Limit",   1000.0f, 20000.0f, 10.0f, 8000.0f, 0, "Hz", 6000.0f),
        sk::cont ("trans",    "Transient Focus",  0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::toggle ("link",   "Stereo Link", true),
        sk::choice ("quality", "Quality",         kQualityNames, 1),
        sk::cont ("mix",      "Mix",              0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("output",   "Output",          -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont ("weight",   "Weight",           0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("punch",    "Punch",            0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("mode",   "Mode",             kModeNames, 0),
        sk::cont ("body",     "Body",             0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::toggle ("ftrack", "Formant Tracking", false),
        sk::toggle ("lowdetail", "Low Detail",    false),
        sk::choice ("note1",  "Chord Note 1",     kNoteNames, 18),     // A2, E3, C#4: an A major shape
        sk::choice ("note2",  "Chord Note 2",     kNoteNames, 25),
        sk::choice ("note3",  "Chord Note 3",     kNoteNames, 34),
        sk::cont ("move1",    "Move Note 1",      -12.0f, 12.0f, 1.0f, 0.0f, 0, "st"),
        sk::cont ("move2",    "Move Note 2",      -12.0f, 12.0f, 1.0f, 0.0f, 0, "st"),
        sk::cont ("move3",    "Move Note 3",      -12.0f, 12.0f, 1.0f, 0.0f, 0, "st"),
        sk::choice ("sound",  "Engine Sound", kSoundNames, 1),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Neutral",             {} },
            { "Octave Up",           { { pPitch, 12 } } },
            { "Octave Down",         { { pPitch, -12 }, { pWeight, 35 }, { pPunch, 25 } } },
            { "Fifth Up",            { { pPitch, 7 } } },
            { "Fourth Down",         { { pPitch, -5 } } },
            { "Minor Third Up",      { { pPitch, 3 } } },
            { "Voice Up (Natural)",  { { pPitch, 3 }, { pLock, 1 }, { pQuality, 0 } } },
            { "Voice Down (Natural)", { { pPitch, -4 }, { pLock, 1 }, { pQuality, 0 } } },
            { "Gender Up",           { { pPitch, 3 }, { pFormant, 3 }, { pLock, 1 }, { pQuality, 0 } } },
            { "Gender Down",         { { pPitch, -3 }, { pFormant, -3 }, { pLock, 1 }, { pQuality, 0 } } },
            { "Ogre",                { { pPitch, -9 }, { pFormant, -5 }, { pLock, 1 }, { pWeight, 30 } } },
            { "Imp",                 { { pPitch, 9 }, { pFormant, 5 }, { pLock, 1 } } },
            { "Chipmunk",            { { pPitch, 12 } } },
            { "Giant",               { { pPitch, -12 }, { pWeight, 40 }, { pPunch, 25 } } },
            { "Fifth Harmony",       { { pPitch, 7 }, { pMix, 45 } } },
            { "Wide Detune",         { { pPitch, 0 }, { pFine, 14 }, { pMix, 50 } } },
            { "Whisper Safe",        { { pTonal, 4500 }, { pTrans, 85 } } },
            { "Chords (Ultra)",      { { pQuality, 2 } } },
            { "Voice Up (Throat Kept)",   { { pPitch, 4 }, { pLock, 1 }, { pMode, 1 }, { pFTrack, 1 }, { pBody, 40 } } },
            { "Voice Down (Grains)", { { pPitch, -5 }, { pLock, 1 }, { pMode, 2 } } },
            { "Singer Up (Grains)",  { { pPitch, 3 }, { pLock, 1 }, { pMode, 2 } } },
            { "Bass Octave Down",    { { pPitch, -12 }, { pLowDetail, 1 }, { pWeight, 35 }, { pPunch, 25 } } },
            { "Airy Fifth Up",       { { pPitch, 7 }, { pBody, 60 } } },
            // 1.20.0: the far ends of Pitch, Fine on its own, Formant on its own, Voice mode harmonies, a darker Tonality Limit, Stereo Link off
            { "Two Octaves Up",      { { pPitch, 24 } } },
            { "Two Octaves Down",    { { pPitch, -24 }, { pQuality, 2 }, { pLowDetail, 1 }, { pWeight, 45 }, { pPunch, 20 } } },
            { "Tritone Down",        { { pPitch, -6 }, { pWeight, 20 } } },
            { "Major Third Down",    { { pPitch, -4 }, { pMix, 50 } } },
            { "Quarter Tone Flat",   { { pFine, -50 } } },
            { "Half Step Slip",      { { pPitch, -1 }, { pFine, 30 } } },
            { "Subtle Thickener",    { { pFine, 6 }, { pMix, 35 } } },
            { "Smaller Voice",       { { pFormant, 6 }, { pLock, 1 }, { pQuality, 0 } } },
            { "Bigger Voice",        { { pFormant, -6 }, { pLock, 1 }, { pQuality, 0 } } },
            { "Fifth Down Harmony (Voice)", { { pPitch, -7 }, { pMix, 40 }, { pLock, 1 }, { pMode, 1 } } },
            { "Octave Shimmer",      { { pPitch, 12 }, { pMix, 35 }, { pQuality, 2 }, { pTonal, 10000 }, { pBody, 40 } } },
            { "Muted Fifth Down",    { { pPitch, -7 }, { pMix, 60 }, { pTonal, 3000 }, { pWeight, 25 } } },
            { "Loose Stereo Fourth Up", { { pPitch, 5 }, { pLink, 0 }, { pMix, 60 } } },
            // 1.22.0: Chord mode (set the three notes to the chord that sounds)
            { "Distorted A Major to Minor", { { pMode, 3 }, { pMove3, -1 } } },
            { "Distorted A Fifth to Fourth", { { pMode, 3 }, { pNote3, 0 }, { pMove2, -2 } } },
        };
        // 1.7.0: Transient Focus, Weight and Punch now start at 0 (the plugin changes nothing it was not asked to), but the presets
        // that shift keep about what the old defaults gave them (a Transient Focus of 50 now stands for the old 70, Weight 25 and Punch 16 for the old 50 and 40, which are twice as strong now), unless they set their own
        static const std::vector<sk::Preset> q = [&]
        {
            auto out = p;
            for (size_t i = 1; i < out.size(); ++i)
            {
                auto& v = out[i].values;
                const auto has = [&] (int k) { for (auto& x : v) if (x.first == k) return true; return false; };
                if (! has (pTrans)) v.push_back ({ pTrans, 50 });
                if (! has (pWeight)) v.push_back ({ pWeight, 25 });
                if (! has (pPunch)) v.push_back ({ pPunch, 16 });
            }
            return out;
        }();
        return q;
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pPitch:   return "How far to move the pitch, in semitones (12 = an octave). The sound keeps its length: nothing is stretched. Changes glide, so you can automate it without clicks.";
            case pFine:    return "A fine pitch offset in cents (100 = a semitone), added to Pitch. Use it to detune, or with Mix at about half for a chorus.";
            case pFormant: return "Moves the body of the sound (the formants) up or down by itself, in semitones. With Keep Formants on, 0 leaves the voice's character exactly where it was; moving it makes a voice smaller or larger.";
            case pLock:    return "On: the character of the sound (a voice's vowels and size, an instrument's body) stays where it was while the pitch moves: a voice sings higher without turning into a chipmunk. Off: the character moves with the pitch, like a tape (best for music, chords and effects). Voice mode always keeps it. In Chord mode it keeps the chord's own tone: you hear it with Pitch and big moves, hardly when one note moves a semitone.";
            case pTonal:   return "Above this frequency the sound is left alone and only the part below it is shifted. Cymbals, hiss and air stay clean, and the shifted part is the part you hear as pitch.";
            case pTrans:   return "How readily a hit (a drum, a consonant, a pick) is kept sharp. Higher keeps hits crisp: the hit is found before it reaches the output and its own attack above about 250 Hz is let through unshifted for a few milliseconds (up to 25 ms, and the whole band above 70 %); lower lets them blend into the shifted sound. 0 turns it off.";
            case pLink:    return "On: both channels move together, so the stereo image and the phase between them survive the shift. Off: each channel is shifted on its own.";
            case pQuality: return "Live: 21 ms of delay, for playing through it. Balanced: 43 ms. Ultra: 85 ms and the cleanest, and the only one that keeps chords of low, close notes apart (or turn on Low Detail). The delay is reported to your host, which lines the tracks up. PSOLA mode ignores it (33 ms).";
            case pMix:     return "Dry against shifted (the dry sound is delayed to line up, so a half mix is a true harmony, not a comb filter).";
            case pOutput:  return "Output level.";
            case pWeight:  return "Pitching down makes a sound thinner. This adds the low end back (a shelf below about 150 Hz, up to +18 dB, fully in from a tritone down), more the further you go down. Does nothing when pitching up. 0 is off.";
            case pPunch:   return "Pitching down also softens hits. This lifts the lows (below about 250 Hz) of every hit by up to 15 dB so kicks, thumps and impacts keep their punch. Does nothing when pitching up. 0 is off.";
            case pMode:    return "Spectral: anything (music, chords, effects). Voice: for one voice. The pitch moves and the singer's throat, breath and consonants stay; use Formant to make the voice smaller or larger. For chords and mixes use Spectral. PSOLA: cuts the sound into grains at each period and lays them closer or further apart; tight and dry on speech, 33 ms of delay at any Quality; not for chords or music. Chord: moves single notes inside a chord, also when it is already distorted; 181 ms of delay, for guitar and synth chords without drums. PSOLA and Chord change the delay, so the sound drops out for a moment when you switch: don't automate Mode while it plays.";
            case pBody:    return "Pitching up spreads the harmonics apart and leaves silent gaps between them. Body fills the gaps with the sound's own breath and noise, moved with the pitch, so a voice keeps its air. 0 is off.";
            case pFTrack:  return "With Keep Formants or Formant: the voice's character is measured with a detail that follows its pitch, so a high voice keeps an even tone instead of a comb-like one, and the formants can move further (+-30 dB, smoothed). Always on with Keep Formants and in Voice mode (unless Engine Sound is 1.23).";
            case pLowDetail: return "A second analysis twice as long for everything below 1 kHz: bass notes and low, close chords stay apart and clean. Doubles the delay (Live 43 ms, Balanced 85 ms, Ultra 171 ms) and the work. Not used by Voice, PSOLA and Chord.";
            case pNote1: case pNote2: case pNote3:
                return "Chord mode: a note that sounds in the chord, at its lowest octave (octaves above it move along). Set the unused ones to Off. Automate these when the chord changes. It must be the note that is really played: within about a quarter tone. C4 is middle C.";
            case pMove1: case pMove2: case pMove3:
                return "Chord mode: how far this note moves, in semitones, with its overtones and the extra tones that distortion made from it. The other notes stay. Pitch moves all of them together.";
            case pSound:   return "New: Voice keeps the throat, Keep Formants and Formant work in Chord, and Keep Formants holds the level of high voices. 1.23: the sound of Aether 1.23 and before. Sessions and presets saved before 1.24 open with 1.23, so they sound as they did.";
            default:       return "";
        }
    }
}
