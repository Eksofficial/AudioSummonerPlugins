#pragma once

// PanFlyby.h: the fly-by factory presets (plain C++). A fly-by is a Line motion along a chord past the listener:
// the sound gets louder and brighter as it comes, loudest at the closest point, and Doppler drops its pitch as it
// passes. Distance (metres at the ends of the path) and the closest approach follow from Distance, the path
// angles and the Max distance. Every preset has Doppler, air absorption and the distance delay on.

#include "PanDsp.h"

namespace pan71
{
    struct Flyby
    {
        const char* name;
        float angle;              // base angle: 0 passes in front, 90 on the right, -90 on the left
        float pathA, pathB;       // offsets from the base angle: where it starts and where it ends
        float speed;              // deg/s along the path (one pass takes |B - A| / speed seconds)
        float dist;               // 0..1, the distance at both ends of the path
        float maxM;               // metres at dist = 1
        float spread;             // 0 = a point source, more = a big object
        int   loop;               // 1 = there and back; with sync, one cycle per `beats`
        int   sync;
        float beats;
    };

    inline const Flyby kFlybys[] =
    {
        { "Car Pass, Left to Right",           0.f,  -75.f,  75.f,  55.f, 0.80f,  60.f, 0.00f, 0, 0, 4.f },
        { "Car Pass, Right to Left",           0.f,   75.f, -75.f,  55.f, 0.80f,  60.f, 0.00f, 0, 0, 4.f },
        { "Passes Your Right, Front to Back", 90.f,  -75.f,  75.f,  55.f, 0.80f,  60.f, 0.00f, 0, 0, 4.f },
        { "Passes Your Left, Back to Front", -90.f,  -75.f,  75.f,  55.f, 0.80f,  60.f, 0.00f, 0, 0, 4.f },
        { "Motorbike Pass",                    0.f,  -75.f,  75.f, 120.f, 0.75f,  50.f, 0.00f, 0, 0, 4.f },
        { "Jet Pass",                          0.f,  -70.f,  70.f,  60.f, 1.00f, 200.f, 0.10f, 0, 0, 4.f },
        { "Helicopter Pass",                   0.f,  -70.f,  70.f,  30.f, 0.70f,  80.f, 0.20f, 0, 0, 4.f },
        { "Train Pass",                        0.f,  -78.f,  78.f,  25.f, 0.85f, 120.f, 0.15f, 0, 0, 4.f },
        { "Bullet Whiz",                       0.f,  -60.f,  60.f, 300.f, 0.70f,  60.f, 0.00f, 0, 0, 4.f },
        { "Creature Rushes Past",              0.f,  -45.f,  45.f, 100.f, 0.40f,  20.f, 0.05f, 0, 0, 4.f },
        { "Runs Through You, Rear to Front",   0.f, -180.f,   0.f,  70.f, 0.60f,  40.f, 0.00f, 0, 0, 4.f },
        { "Pass and Return",                   0.f,  -75.f,  75.f,  55.f, 0.80f,  60.f, 0.00f, 1, 0, 4.f },
        { "Pass Every 4 Beats",                0.f,  -75.f,  75.f,  55.f, 0.80f,  60.f, 0.00f, 1, 1, 4.f },
        // cinematic accents (added 1.10.0): short, close, narrow; the arrow passes are off-screen, the camera accents leave the screen
        { "Arrow Pass, Left to Right",         0.f,  -70.f,  70.f, 200.f, 0.70f,  30.f, 0.00f, 0, 0, 4.f },
        { "Arrow Pass, Right to Left",         0.f,   70.f, -70.f, 200.f, 0.70f,  30.f, 0.00f, 0, 0, 4.f },
        { "Whoosh Across Screen, L to R",      0.f,  -60.f,  60.f, 130.f, 0.60f,  20.f, 0.10f, 0, 0, 4.f },
        { "Whoosh Across Screen, R to L",      0.f,   60.f, -60.f, 130.f, 0.60f,  20.f, 0.10f, 0, 0, 4.f },
        { "Camera Accent, Front to Rear Right",0.f,   20.f, 160.f, 130.f, 0.60f,  20.f, 0.10f, 0, 0, 4.f },
        { "Camera Accent, Front to Rear Left", 0.f,  -20.f,-160.f, 130.f, 0.60f,  20.f, 0.10f, 0, 0, 4.f },
        { "Off-Screen Pass Behind You",      180.f,  -60.f,  60.f,  90.f, 0.55f,  40.f, 0.05f, 0, 0, 4.f },
    };
    constexpr int kNumFlybys = (int) (sizeof (kFlybys) / sizeof (kFlybys[0]));

    // p starts from the plugin defaults (dist already set by the caller)
    inline void applyFlyby (const Flyby& f, Params& p)
    {
        p.mode = ModeLine;
        p.angle = f.angle; p.pathA = f.pathA; p.pathB = f.pathB; p.speed = f.speed;
        p.dist = f.dist; p.distMaxM = f.maxM; p.spread = f.spread;
        p.loop = f.loop; p.sync = f.sync; p.syncBeats = f.beats;
        p.restartOnPlay = 1;
        p.rolloff = 6.0f; p.refDistM = 1.0f; p.air = 1.0f;
        p.delayOn = 1; p.doppler = 1;
    }
}
