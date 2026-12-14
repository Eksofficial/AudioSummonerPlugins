#pragma once

// Orbit parameter table and presets: first-order ambisonics (AmbiX: channels W Y Z X, SN3D) for the tracks of a game or film mix.

#include "SkParams.h"
#include <vector>

namespace orb
{
    enum ParamIndex
    {
        pMode, pOutput,
        pAzimuth, pElevation, pDistance, pSize,
        pYaw, pPitch, pRoll, pSpin,
        pSharp, pLfe, pGain, pCeiling,
        kNumParams
    };

    inline const char* const kModeNames[4]   = { "Encode", "Object", "Rotate", "Decode" };
    inline const char* const kOutputNames[3] = { "Speakers", "Binaural", "Stereo" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("mode",     "Mode",         kModeNames, 0),
        sk::choice ("output",   "Decode To",    kOutputNames, 1),
        sk::cont   ("azimuth",  "Azimuth",      -180.0f, 180.0f, 1.0f, 0.0f, 0, "deg"),
        sk::cont   ("elevation", "Elevation",   -90.0f, 90.0f, 1.0f, 0.0f, 0, "deg"),
        sk::cont   ("distance", "Distance",     0.5f, 100.0f, 0.1f, 1.0f, 1, "m", 6.0f),
        sk::cont   ("size",     "Size",         0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("yaw",      "Yaw",          -180.0f, 180.0f, 1.0f, 0.0f, 0, "deg"),
        sk::cont   ("pitch",    "Pitch",        -90.0f, 90.0f, 1.0f, 0.0f, 0, "deg"),
        sk::cont   ("roll",     "Roll",         -90.0f, 90.0f, 1.0f, 0.0f, 0, "deg"),
        sk::cont   ("spin",     "Spin",         -60.0f, 60.0f, 0.1f, 0.0f, 1, "rpm"),
        sk::cont   ("sharp",    "Sharpness",    0.0f, 100.0f, 1.0f, 37.0f, 0, "%"),
        sk::cont   ("decodeLfe", "Decode LFE",   0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // (was "lfe" / "LFE Send": the kit adds a parameter with that id too, and the second one could not be restored)
        sk::cont   ("gain",     "Output",       -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",  "Ceiling",      -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
    };

    inline std::vector<sk::Preset> makePresets()
    {
        using V = std::vector<std::pair<int, float>>;
        std::vector<sk::Preset> ps;
        auto add = [&] (const char* name, V v) { ps.push_back ({ name, v }); };
        add ("Orbit", {});
        add ("Mix To Ambisonics",    { { pMode, 0 } });
        add ("Ambisonics To Headphones", { { pMode, 3 }, { pOutput, 1 }, { pSharp, 45 } });
        add ("Ambisonics To Speakers",   { { pMode, 3 }, { pOutput, 0 }, { pSharp, 37 }, { pLfe, 30 } });
        add ("Ambisonics To Stereo",     { { pMode, 3 }, { pOutput, 2 }, { pSharp, 30 } });
        add ("Object In Front",    { { pMode, 1 }, { pAzimuth, 0 }, { pDistance, 2 }, { pElevation, 0 }, { pSize, 8 } });
        add ("Object On The Right", { { pMode, 1 }, { pAzimuth, 90 }, { pDistance, 3 }, { pElevation, 5 }, { pSize, 8 } });
        add ("Object Behind You",  { { pMode, 1 }, { pAzimuth, 180 }, { pDistance, 3 }, { pElevation, 0 }, { pSize, 12 } });
        add ("Object Overhead",    { { pMode, 1 }, { pElevation, 80 }, { pDistance, 4 }, { pAzimuth, 0 }, { pSize, 15 } });
        add ("Far Away",           { { pMode, 1 }, { pAzimuth, 40 }, { pDistance, 40 }, { pElevation, 8 }, { pSize, 25 } });
        add ("Big Close Sound",    { { pMode, 1 }, { pDistance, 1.5f }, { pSize, 60 }, { pElevation, -10 }, { pAzimuth, -20 } });
        add ("Slow Orbit",         { { pMode, 1 }, { pDistance, 3 }, { pSpin, 6 }, { pElevation, 15 }, { pSize, 10 } });
        add ("Fast Orbit",         { { pMode, 1 }, { pDistance, 2 }, { pSpin, 40 }, { pElevation, 10 }, { pSize, 5 } });
        add ("Turn Around",        { { pMode, 2 }, { pYaw, 180 }, { pPitch, 0 }, { pRoll, 0 } });
        add ("Look Up",            { { pMode, 2 }, { pPitch, 45 }, { pYaw, 20 } });
        add ("Slow Scene Turn",    { { pMode, 2 }, { pSpin, -4 }, { pYaw, 30 }, { pPitch, -10 } });
        add ("Dizzy",              { { pMode, 2 }, { pSpin, 30 }, { pRoll, 25 }, { pYaw, 20 }, { pPitch, -10 } });
        add ("Headphones, Sharp",  { { pMode, 3 }, { pOutput, 1 }, { pSharp, 60 }, { pLfe, 0 } });
        return ps;
    }
    inline const std::vector<sk::Preset>& presets() { static const std::vector<sk::Preset> p = makePresets(); return p; }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pMode:      return "What Orbit does. Encode: the speaker channels of the track (quad, 5.0, 5.1, 7.1) become first-order ambisonics in the first four channels (the rest go silent). Object: the first channel (Left) is one sound placed by Azimuth, Elevation, Distance and Size, written as ambisonics in the first four channels. Rotate: ambisonics in the first four channels are turned. Decode: ambisonics in the first four channels become speakers, headphones or a stereo pair. The track needs four or more channels (use a quad, 5.1 or 7.1 track).";
            case pOutput:    return "Decode only. Speakers: the track's own speakers (quad, 5.0, 5.1, 7.1), the same level from every direction; an LFE channel gets Decode LFE. Binaural: two channels for headphones, in the first two channels (the rest go silent), through the same head model as the rest of the lineup. Stereo: two virtual microphones 110 degrees apart.";
            case pAzimuth:   return "Object: where the sound is, 0 in front, +90 to the right, 180 behind. Automate it or drive it from Puppeteer.";
            case pElevation: return "Object: up (+) or down (-), in degrees.";
            case pDistance:  return "Object: how far, in metres: it gets quieter (inverse distance, loudest at 0.5 m) and dull when far (air).";
            case pSize:      return "Object: how spread out the sound is. 0 is a point; 100 % is everywhere around you. The loudness stays about the same.";
            case pYaw:       return "Turns the whole scene clockwise seen from above: a sound in front moves to the right.";
            case pPitch:     return "Tips the scene so that sounds in front go up.";
            case pRoll:      return "Rolls the scene so that sounds on the right go up.";
            case pSpin:      return "Turns the scene all the time, in turns per minute: a sound in front circles to the right (+) or the left (-). Added to Yaw.";
            case pSharp:     return "Decode: how tightly a sound is placed. Low spreads it over more speakers (smooth, soft); high puts it in few (sharp, but with a hole between speakers). The default is the usual compromise (max-rE).";
            case pLfe:       return "Decode to speakers: how much of the low end (below 120 Hz of the omni channel) goes to the LFE channel, if the track has one. (The host also lists an \"LFE Send\" that every plugin of the lineup has; Orbit does not use it: this is Orbit's LFE control.)";
            case pGain:      return "Output level.";
            case pCeiling:   return "Decode only: maximum output level (look-ahead limiter). Encode, Object and Rotate are not limited, and a track with fewer than four channels passes through untouched.";
            default:         return "";
        }
    }
}
