#pragma once

// Atlas parameter table and scenes (plain C++, no JUCE).
// A scene of up to four rooms (boxes you place on a plan), six portals (doors and windows in their walls, each with an Open amount),
// eight sources (one per input channel of the track) and a listener who stands or walks a path of up to six timed waypoints.
// World plan: x grows east (right), y grows south (down); the listener faces north (up) at heading 0. Metres. z is height.
//
// Parameter index: rooms 0..35 (9 each), portals 36..65 (5 each), sources 66..105 (5 each), then the listener, the path and the space.

#include "SkParams.h"
#include "SkRoom.h"
#include <deque>
#include <string>
#include <vector>

namespace atl
{
    constexpr int kRooms = 4, kPortals = 6, kSources = 8, kWay = 6, kObstacles = 4;
    constexpr int kOutside = kRooms;     // the node "outside" in the room graph

    enum RoomField   { rfOn = 0, rfX, rfY, rfW, rfD, rfH, rfWall, rfFloor, rfCeil, kRF };
    enum PortalField { qfOn = 0, qfX, qfY, qfWidth, qfOpen, qfHeight, kQF };
    enum ObstacleField { ofOn = 0, ofX, ofY, ofW, ofD, ofMat, kOF };   // an object in a room or in the open: a box that stops, passes and bends sound
    enum SourceField { sfOn = 0, sfX, sfY, sfZ, sfLevel, kSF };

    constexpr int pRoomBase = 0;
    constexpr int pPortalBase = pRoomBase + kRooms * kRF;         // 36
    constexpr int pSourceBase = pPortalBase + kPortals * kQF;     // 66
    constexpr int pObstacleBase = pSourceBase + kSources * kSF;
    constexpr int pListenerBase = pObstacleBase + kObstacles * kOF;

    inline constexpr int pRoom (int r, int f)   { return pRoomBase + r * kRF + f; }
    inline constexpr int pPortal (int q, int f) { return pPortalBase + q * kQF + f; }
    inline constexpr int pSource (int s, int f) { return pSourceBase + s * kSF + f; }
    inline constexpr int pObstacle (int o, int f) { return pObstacleBase + o * kOF + f; }

    enum Global
    {
        pLisX = pListenerBase, pLisY, pLisZ, pFace, pFaceMode,
        pPathOn, pPathLoop, pPathCount, pPathSync, pPathSpeed,
        pWayBase,                                                  // 3 each: x, y, time (s)
        pRolloff = pWayBase + kWay * 3, pRefDist, pMaxDist, pDoppler, pAir, pEarly, pReverb, pWallLoss,
        pEchoOn, pEchoAng, pEchoDist = pEchoAng + 3, pEchoRefl = pEchoDist + 3,
        pOutput, pCeiling,
        pAutoTime, pTimeScale, pSmooth, pEarlyOrder, pScatter, pOutdoor, pOutdoorLevel,
        pTwistBase,                                                // 1.5.0: impossible doors, 3 each (where it leads, exit x, exit y)
        pDensityBase = pTwistBase + kPortals * 3,                  // 1.7.0: how dense each object is (appended, so old sessions keep their numbers)
        pKeepLevel = pDensityBase + kObstacles,                    // 1.7.0: never louder than the input
        pMix,                                                      // 1.18.0: the dry track against the scene
        pAimBase,                                                  // 1.18.0: aimed sources, 3 each (how focused, which way, always at you)
        pCoupling = pAimBase + kSources * 3,                       // 1.21.0 (all opt-in, appended: saved sessions keep their numbers): rooms feed each other through their open doors
        pTailPos,                                                  // the tail of the room you stand in leans towards its open doors and its more reflective end
        pRoutes,                                                   // how many ways a room's tail reaches you through the doors (1 = the best, as before)
        pCharacter,                                                // 1.26.0: how the materials sound, measured (0) to the game table (100)
        pThickBase,                                                // 1.26.0: one per room, how thick its walls are (100 % = the usual for the material)
        pDoorMatBase = pThickBase + kRooms,                        // 1.26.0: one per door, what it is made of (Plain: as before)
        pObjHeightBase = pDoorMatBase + kPortals,                    // 1.27.0: one per object, how tall it is (10 m: floor to ceiling, as before)
        kNumParams = pObjHeightBase + kObstacles
    };
    inline constexpr int pDensity (int o) { return pDensityBase + o; }
    inline constexpr int pThick (int r) { return pThickBase + r; }
    inline constexpr int pDoorMat (int q) { return pDoorMatBase + q; }
    inline constexpr int pObjHeight (int o) { return pObjHeightBase + o; }
    inline constexpr float kFullHeight = 10.0f;
    inline const char* const kDoorMatNames[sk::room::kNumMaterials + 1] = { "Plain", "Stone", "Wood", "Plaster", "Curtain", "Glass", "Flagstone", "Vaulted stone", "Open air", "Carpet", "Metal", "Earth", "Water" };
    enum TwistField { twTo = 0, twX, twY, kTW };
    inline constexpr int pTwist (int q, int f) { return pTwistBase + q * kTW + f; }
    inline constexpr int pWay (int w, int f) { return pWayBase + w * 3 + f; }

    enum AimField { afFocus = 0, afAim, afTrack, kAF };
    inline constexpr int pAim (int s, int f) { return pAimBase + s * kAF + f; }
    inline constexpr float kMixFull = 99.95f;   // at or above this the scene is alone, as before 1.18.0

    enum FaceMode { faceFixed = 0, faceWalk, faceSource };
    inline const char* const kOutdoorNames[] = { "None", "Courtyard", "Canyon", "Forest", "Open air" };
    enum LoopMode { loopOnce = 0, loopLoop, loopPingPong };

    inline const char* const kMatNames[sk::room::kNumMaterials] = { "Stone", "Wood", "Plaster", "Tapestry", "Glass", "Flagstone", "Vaulted stone", "Open air", "Carpet", "Metal", "Earth", "Water" };
    inline const char* const kLeadsNames[] = { "As built", "Room 1", "Room 2", "Room 3", "Room 4" };
    inline const char* const kFaceNames[] = { "Fixed", "Walking direction", "Source 1" };
    inline const char* const kLoopNames[] = { "Once", "Loop", "Ping-pong" };
    inline const char* const kSourceNames[kSources] = { "L", "R", "C", "LFE", "Ls", "Rs", "Lsr", "Rsr" };

    // how rough each material is (the share of an early echo that is scattered instead of mirrored): a first guess
    inline constexpr float kScatter[sk::room::kNumMaterials] = { 0.10f, 0.30f, 0.20f, 0.70f, 0.05f, 0.15f, 0.08f, 0.0f, 0.70f, 0.05f, 0.60f, 0.05f };

    // wall transmission loss at the mid frequencies (dB, one layer), for the material of a room's walls: a first guess from typical constructions
    // (1.6.0: about two thirds of what it was: through a wall or a closed door the sound was too dull and too quiet; Wall Loss still scales it)
    inline constexpr float kTransmissionLossDb[sk::room::kNumMaterials] = { 30.f, 14.f, 20.f, 4.f, 16.f, 30.f, 34.f, 0.f, 4.f, 24.f, 28.f, 28.f };

    // 1.26.0: how the loss goes with pitch. A solid wall lets the lows through and takes about 6 dB more for each octave above this (the mass law);
    // cloth and carpet stop little and only the top. The figure in kTransmissionLossDb holds at 500 Hz.
    inline constexpr float kWallCutHz[sk::room::kNumMaterials] = { 450.f, 900.f, 800.f, 5000.f, 2500.f, 450.f, 350.f, 20000.f, 3500.f, 1200.f, 250.f, 600.f };
    // a closed door of each material (dB at 500 Hz) and where it starts to take the highs
    inline constexpr float kDoorLossDb[sk::room::kNumMaterials] = { 32.f, 18.f, 14.f, 4.f, 13.f, 32.f, 36.f, 0.f, 6.f, 28.f, 24.f, 20.f };
    inline constexpr float kDoorCutHz[sk::room::kNumMaterials] = { 700.f, 1500.f, 1800.f, 6000.f, 4000.f, 700.f, 600.f, 20000.f, 4500.f, 2200.f, 500.f, 900.f };

    // the filter for a loss of tl dB through something whose highs go above fc: returns the gain (tl at 500 Hz) and adds its 1 / fc^2 to ifc
    inline double lossFilter (double tl, double fc, double& ifc)
    {
        const double amt = std::clamp (tl / 10.0, 0.0, 1.0), k = amt * std::max (0.0, 1.0 / (fc * fc) - 1.0 / (20000.0 * 20000.0));   // next to no loss, next to no dulling
        ifc += k;
        return std::min (1.0, std::pow (10.0, -tl / 20.0) * std::sqrt (1.0 + 500.0 * 500.0 * k));
    }

    namespace detail
    {
        struct Table
        {
            std::deque<std::string> strings;
            std::vector<sk::ParamInfo> v;
            const char* keep (const std::string& s) { strings.push_back (s); return strings.back().c_str(); }
            void cont (const std::string& id, const std::string& nm, float lo, float hi, float step, float def, int dec, const char* unit, float ctr = 0.0f)
            { v.push_back (sk::cont (keep (id), keep (nm), lo, hi, step, def, dec, unit, ctr)); }
            void toggle (const std::string& id, const std::string& nm, bool def) { v.push_back (sk::toggle (keep (id), keep (nm), def)); }
            template <int N> void choice (const std::string& id, const std::string& nm, const char* const (&names)[N], int def) { v.push_back (sk::choice (keep (id), keep (nm), names, def)); }

            Table()
            {
                for (int r = 0; r < kRooms; ++r)
                {
                    const std::string n = std::to_string (r + 1), id = "room" + n, nm = "Room " + n;
                    toggle (id + "On", nm, r == 0);
                    cont (id + "X", nm + " X", -200.f, 400.f, 0.1f, 10.f + 16.f * (float) r, 1, "m");
                    cont (id + "Y", nm + " Y", -200.f, 400.f, 0.1f, 10.f + 10.f * (float) (r % 2), 1, "m");
                    cont (id + "W", nm + " Width", 2.f, 60.f, 0.1f, 12.f, 1, "m", 12.f);
                    cont (id + "D", nm + " Depth", 2.f, 60.f, 0.1f, 9.f, 1, "m", 12.f);
                    cont (id + "H", nm + " Height", 2.f, 30.f, 0.1f, 4.f, 1, "m", 6.f);
                    v.push_back (sk::choice (keep (id + "Wall"), keep (nm + " Walls"), kMatNames, sk::room::MatPlaster));
                    v.push_back (sk::choice (keep (id + "Floor"), keep (nm + " Floor"), kMatNames, sk::room::MatFlagstone));
                    v.push_back (sk::choice (keep (id + "Ceil"), keep (nm + " Ceiling"), kMatNames, sk::room::MatWood));
                }
                for (int q = 0; q < kPortals; ++q)
                {
                    const std::string n = std::to_string (q + 1), id = "portal" + n, nm = "Door " + n;
                    toggle (id + "On", nm, false);
                    cont (id + "X", nm + " X", -200.f, 400.f, 0.1f, 22.f, 1, "m");
                    cont (id + "Y", nm + " Y", -200.f, 400.f, 0.1f, 14.f, 1, "m");
                    cont (id + "Width", nm + " Width", 0.3f, 12.f, 0.05f, 1.0f, 2, "m", 1.5f);
                    cont (id + "Open", nm + " Open", 0.f, 100.f, 1.f, 100.f, 0, "%");
                    cont (id + "Height", nm + " Height", 0.3f, 6.f, 0.05f, 2.1f, 2, "m", 2.1f);
                }
                static const float defX[kSources] = { 15.5f, 16.5f, 16.f, 16.f, 13.5f, 18.5f, 14.f, 18.f }, defY[kSources] = { 13.f, 13.f, 12.f, 12.f, 16.f, 16.f, 17.5f, 17.5f };
                for (int s = 0; s < kSources; ++s)
                {
                    const std::string n = std::to_string (s + 1), id = "src" + n, nm = std::string ("Source ") + n + " (" + kSourceNames[s] + ")";
                    toggle (id + "On", nm, s != 3);
                    cont (id + "X", nm + " X", -200.f, 400.f, 0.1f, defX[s], 1, "m");
                    cont (id + "Y", nm + " Y", -200.f, 400.f, 0.1f, defY[s], 1, "m");
                    cont (id + "Z", nm + " Height", 0.f, 30.f, 0.1f, 1.5f, 1, "m", 2.f);
                    cont (id + "Level", nm + " Level", -36.f, 12.f, 0.1f, 0.f, 1, "dB");
                }
                for (int o = 0; o < kObstacles; ++o)
                {
                    const std::string n = std::to_string (o + 1), id = "obj" + n, nm = "Object " + n;
                    toggle (id + "On", nm, false);
                    cont (id + "X", nm + " X", -200.f, 400.f, 0.1f, 14.f, 1, "m");
                    cont (id + "Y", nm + " Y", -200.f, 400.f, 0.1f, 14.f, 1, "m");
                    cont (id + "W", nm + " Width", 0.2f, 40.f, 0.1f, 1.5f, 1, "m", 2.f);
                    cont (id + "D", nm + " Depth", 0.2f, 40.f, 0.1f, 1.5f, 1, "m", 2.f);
                    v.push_back (sk::choice (keep (id + "Mat"), keep (nm + " Material"), kMatNames, sk::room::MatStone));
                }
                cont ("lisX", "Listener X", -200.f, 400.f, 0.1f, 16.f, 1, "m");
                cont ("lisY", "Listener Y", -200.f, 400.f, 0.1f, 15.f, 1, "m");
                cont ("lisZ", "Listener Height", 0.f, 30.f, 0.1f, 1.7f, 1, "m", 2.f);
                cont ("face", "Facing", -180.f, 180.f, 1.f, 0.f, 0, "deg");
                choice ("faceMode", "Face", kFaceNames, faceFixed);
                toggle ("pathOn", "Walk the Path", false);
                choice ("pathLoop", "Path End", kLoopNames, loopLoop);
                cont ("pathCount", "Waypoints", 2.f, (float) kWay, 1.f, 3.f, 0, "");
                toggle ("pathSync", "Follow the Host", false);
                cont ("pathSpeed", "Path Speed", 0.25f, 4.f, 0.01f, 1.f, 2, "x", 1.f);
                static const float wx[kWay] = { 16.f, 16.f, 28.f, 30.f, 30.f, 30.f }, wy[kWay] = { 15.f, 10.f, 14.5f, 14.5f, 20.f, 25.f }, wt[kWay] = { 0.f, 4.f, 9.f, 12.f, 18.f, 24.f };
                for (int w = 0; w < kWay; ++w)
                {
                    const std::string n = std::to_string (w + 1), nm = "Waypoint " + n;
                    cont ("way" + n + "X", nm + " X", -200.f, 400.f, 0.1f, wx[w], 1, "m");
                    cont ("way" + n + "Y", nm + " Y", -200.f, 400.f, 0.1f, wy[w], 1, "m");
                    cont ("way" + n + "T", nm + " Time", 0.f, 600.f, 0.1f, wt[w], 1, "s", 20.f);
                }
                cont ("rolloff", "Rolloff", 0.f, 2.f, 0.01f, 1.f, 2, "x", 1.f);
                cont ("refDist", "Reference Distance", 0.5f, 30.f, 0.1f, 3.f, 1, "m", 3.f);   // 1.4.0: default 3 m (was 1 m, range to 10): inside a room a sound no longer falls 18 dB by 8 m
                cont ("maxDist", "Maximum Distance", 10.f, 500.f, 1.f, 150.f, 0, "m", 100.f);
                toggle ("doppler", "Doppler", true);
                toggle ("air", "Air Absorption", true);
                cont ("early", "Early Reflections", -36.f, 6.f, 0.1f, 0.f, 1, "dB");
                cont ("reverb", "Reverb", -36.f, 12.f, 0.1f, 0.f, 1, "dB");
                cont ("wallLoss", "Wall Loss", 0.f, 2.f, 0.01f, 1.f, 2, "x", 1.f);
                toggle ("echoOn", "Outdoor Echoes", false);
                static const float ea[3] = { 90.f, 200.f, 310.f }, ed[3] = { 60.f, 120.f, 0.f };
                for (int e = 0; e < 3; ++e) cont ("echoAng" + std::to_string (e + 1), "Echo " + std::to_string (e + 1) + " Direction", 0.f, 360.f, 1.f, ea[e], 0, "deg");
                for (int e = 0; e < 3; ++e) cont ("echoDist" + std::to_string (e + 1), "Echo " + std::to_string (e + 1) + " Distance", 0.f, 400.f, 1.f, ed[e], 0, "m", 80.f);
                cont ("echoRefl", "Echo Level", -24.f, 0.f, 0.1f, -6.f, 1, "dB");
                cont ("output", "Output", -24.f, 12.f, 0.1f, 0.f, 1, "dB");
                cont ("ceiling", "Ceiling", -12.f, 0.f, 0.1f, -1.f, 1, "dB");
                toggle ("autoTime", "Auto Timing", true);
                cont ("timeScale", "Timing Scale", 0.25f, 4.f, 0.01f, 1.f, 2, "x", 1.f);
                cont ("smooth", "Smoothing", 10.f, 250.f, 1.f, 30.f, 0, "ms", 60.f);
                cont ("earlyOrder", "Early Order", 1.f, 3.f, 1.f, 3.f, 0, "");
                cont ("scatter", "Scattering", 0.f, 2.f, 0.01f, 1.f, 2, "x", 1.f);
                choice ("outdoor", "Outdoor Air", kOutdoorNames, 0);
                cont ("outdoorLevel", "Outdoor Level", -36.f, 12.f, 0.1f, 0.f, 1, "dB");
                for (int q = 0; q < kPortals; ++q)
                {
                    const std::string n = std::to_string (q + 1), id = "portal" + n, nm = "Door " + n;
                    choice (id + "Leads", nm + " Leads To", kLeadsNames, 0);
                    cont (id + "ExitX", nm + " Exit East", -30.f, 30.f, 0.1f, 0.f, 1, "m");
                    cont (id + "ExitY", nm + " Exit South", -30.f, 30.f, 0.1f, 0.f, 1, "m");
                }
                for (int o = 0; o < kObstacles; ++o)
                    cont ("obj" + std::to_string (o + 1) + "Density", "Object " + std::to_string (o + 1) + " Density", 0.1f, 4.f, 0.01f, 1.f, 2, "x", 1.f);
                toggle ("keepLevel", "Keep Level", true);
                cont ("mix", "Mix", 0.f, 100.f, 1.f, 100.f, 0, "%");
                for (int s = 0; s < kSources; ++s)
                {
                    const std::string n = std::to_string (s + 1), id = "src" + n, nm = std::string ("Source ") + n + " (" + kSourceNames[s] + ")";
                    cont (id + "Focus", nm + " Focus", 0.f, 100.f, 1.f, 0.f, 0, "%");
                    cont (id + "Aim", nm + " Aim", -180.f, 180.f, 1.f, 180.f, 0, "deg");
                    toggle (id + "Track", nm + " Aims at You", true);
                }
                cont ("coupling", "Coupling", 0.f, 100.f, 1.f, 100.f, 0, "%");   // 1.25.0: on in new instances (sessions saved before the parameter stay at 0: AtlasTraits::upgradeState)
                cont ("tailPos", "Tail Position", 0.f, 100.f, 1.f, 0.f, 0, "%");
                cont ("routes", "Routes", 1.f, 3.f, 1.f, 1.f, 0, "");
                cont ("character", "Material Character", 0.f, 100.f, 1.f, 100.f, 0, "%");
                for (int r = 0; r < kRooms; ++r)
                    cont ("room" + std::to_string (r + 1) + "Thick", "Room " + std::to_string (r + 1) + " Wall Thickness", 25.f, 400.f, 1.f, 100.f, 0, "%", 100.f);
                for (int q = 0; q < kPortals; ++q)
                    choice ("portal" + std::to_string (q + 1) + "Mat", "Door " + std::to_string (q + 1) + " Material", kDoorMatNames, 2);   // Wood
                for (int o = 0; o < kObstacles; ++o)
                    cont ("object" + std::to_string (o + 1) + "Height", "Object " + std::to_string (o + 1) + " Height", 0.3f, kFullHeight, 0.1f, kFullHeight, 1, "m", 2.f);
            }
        };
    }

    inline const sk::ParamInfo* params() { static const detail::Table t; return t.v.data(); }
    inline int numParams() { static const detail::Table t; return (int) t.v.size(); }

    // ---- scenes (presets): only what they change --------------------------------------------------------------------------------------
    using Vals = std::vector<std::pair<int, float>>;
    inline void room (Vals& v, int r, float x, float y, float w, float d, float h, int wall, int floor, int ceil)
    { v.push_back ({ pRoom (r, rfOn), 1.f }); v.push_back ({ pRoom (r, rfX), x }); v.push_back ({ pRoom (r, rfY), y }); v.push_back ({ pRoom (r, rfW), w }); v.push_back ({ pRoom (r, rfD), d });
      v.push_back ({ pRoom (r, rfH), h }); v.push_back ({ pRoom (r, rfWall), (float) wall }); v.push_back ({ pRoom (r, rfFloor), (float) floor }); v.push_back ({ pRoom (r, rfCeil), (float) ceil }); }
    inline void roomsOff (Vals& v, int from) { for (int r = from; r < kRooms; ++r) v.push_back ({ pRoom (r, rfOn), 0.f }); }
    inline void door (Vals& v, int q, float x, float y, float w, float open, float h = 2.1f) { v.push_back ({ pPortal (q, qfHeight), h }); v.push_back ({ pPortal (q, qfOn), 1.f }); v.push_back ({ pPortal (q, qfX), x }); v.push_back ({ pPortal (q, qfY), y });
      v.push_back ({ pPortal (q, qfWidth), w }); v.push_back ({ pPortal (q, qfOpen), open }); }
    inline void source (Vals& v, int s, float x, float y, float z, float level = 0.f) { v.push_back ({ pSource (s, sfOn), 1.f }); v.push_back ({ pSource (s, sfX), x }); v.push_back ({ pSource (s, sfY), y });
      v.push_back ({ pSource (s, sfZ), z }); v.push_back ({ pSource (s, sfLevel), level }); }
    inline void listener (Vals& v, float x, float y) { v.push_back ({ pLisX, x }); v.push_back ({ pLisY, y }); }
    inline void way (Vals& v, int w, float x, float y, float t) { v.push_back ({ pWay (w, 0), x }); v.push_back ({ pWay (w, 1), y }); v.push_back ({ pWay (w, 2), t }); }
    inline void object (Vals& v, int o, float x, float y, float w, float d, int mat) { v.push_back ({ pObstacle (o, ofOn), 1.f }); v.push_back ({ pObstacle (o, ofX), x }); v.push_back ({ pObstacle (o, ofY), y });
      v.push_back ({ pObstacle (o, ofW), w }); v.push_back ({ pObstacle (o, ofD), d }); v.push_back ({ pObstacle (o, ofMat), (float) mat }); }
    inline void srcOnly (Vals& v, int n) { for (int s = n; s < kSources; ++s) v.push_back ({ pSource (s, sfOn), 0.f }); }   // the first n inputs play, the rest are left out
    inline void noRooms (Vals& v) { roomsOff (v, 0); }
    inline void walk (Vals& v, int count, int loop = loopLoop) { v.push_back ({ pPathOn, 1.f }); v.push_back ({ pPathCount, (float) count }); v.push_back ({ pPathLoop, (float) loop }); v.push_back ({ pFaceMode, (float) faceWalk }); }

    inline std::vector<sk::Preset> makePresets()
    {
        using namespace sk::room;
        std::vector<sk::Preset> ps;
        auto add = [&] (const char* name, auto build) { Vals v; build (v); ps.push_back ({ name, v }); };
        add ("Atlas (one hall)", [] (Vals&) {});
        add ("Cottage and Yard", [] (Vals& v)
        {   // a small stone-and-wood room with a door to the yard; the source in the room, you outside, walking in
            room (v, 0, 10, 10, 6, 5, 2.6f, MatPlaster, MatWood, MatWood); roomsOff (v, 1);
            door (v, 0, 16.f, 12.5f, 0.95f, 100.f); source (v, 0, 12.5f, 12.f, 1.2f); source (v, 1, 13.5f, 12.f, 1.2f);
            for (int s = 2; s < kSources; ++s) v.push_back ({ pSource (s, sfOn), 0.f });
            listener (v, 24.f, 12.5f); way (v, 0, 24.f, 12.5f, 0.f); way (v, 1, 17.5f, 12.5f, 6.f); way (v, 2, 13.f, 13.5f, 11.f); walk (v, 3, loopPingPong);
            v.push_back ({ pEchoOn, 0.f });
            v.push_back ({ pRolloff, 1 }); v.push_back ({ pRefDist, 2.5f }); v.push_back ({ pMaxDist, 80 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1 }); v.push_back ({ pEarlyOrder, 3 }); v.push_back ({ pLisZ, 1.7f }); v.push_back ({ pWallLoss, 1 });
        });
        add ("Two Rooms and a Door", [] (Vals& v)
        {   // a hall and a stone side room; the door between them is Open: automate it (or Puppeteer) to hear it close
            room (v, 0, 10, 10, 12, 9, 4, MatPlaster, MatFlagstone, MatWood);
            room (v, 1, 22, 12, 7, 5, 3.2f, MatStone, MatFlagstone, MatVaultedStone); roomsOff (v, 2);
            door (v, 0, 22.f, 14.5f, 1.1f, 100.f);
            source (v, 0, 25.5f, 14.5f, 1.4f); for (int s = 1; s < kSources; ++s) v.push_back ({ pSource (s, sfOn), 0.f });
            listener (v, 14.f, 14.5f); way (v, 0, 12.f, 14.5f, 0.f); way (v, 1, 20.f, 14.5f, 6.f); way (v, 2, 25.f, 15.5f, 11.f); walk (v, 3, loopPingPong);
            v.push_back ({ pRolloff, 1 }); v.push_back ({ pRefDist, 2.5f }); v.push_back ({ pMaxDist, 80 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1 }); v.push_back ({ pEarlyOrder, 3 }); v.push_back ({ pLisZ, 1.7f }); v.push_back ({ pWallLoss, 1 });
        });
        add ("Corridor Walk", [] (Vals& v)
        {   // a long narrow room; a source at the far end; you walk toward it
            room (v, 0, 10, 12, 40, 3, 3, MatPlaster, MatFlagstone, MatPlaster); roomsOff (v, 1);
            source (v, 0, 47.f, 13.4f, 1.5f); source (v, 1, 47.f, 13.6f, 1.5f); for (int s = 2; s < kSources; ++s) v.push_back ({ pSource (s, sfOn), 0.f });
            listener (v, 12.f, 13.5f); way (v, 0, 12.f, 13.5f, 0.f); way (v, 1, 46.f, 13.5f, 20.f); walk (v, 2, loopPingPong);
            v.push_back ({ pRolloff, 1 }); v.push_back ({ pRefDist, 2.5f }); v.push_back ({ pMaxDist, 80 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1 }); v.push_back ({ pEarlyOrder, 3 }); v.push_back ({ pLisZ, 1.7f });
        });
        add ("Cathedral Nave", [] (Vals& v)
        {
            room (v, 0, 10, 8, 40, 16, 20, MatVaultedStone, MatFlagstone, MatVaultedStone); roomsOff (v, 1);
            source (v, 0, 44.f, 15.f, 1.8f); source (v, 1, 44.f, 17.f, 1.8f); for (int s = 2; s < kSources; ++s) v.push_back ({ pSource (s, sfOn), 0.f });
            listener (v, 20.f, 16.f); v.push_back ({ pReverb, 0.f });
            v.push_back ({ pRolloff, 0.9f }); v.push_back ({ pRefDist, 4 }); v.push_back ({ pMaxDist, 200 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1.4f }); v.push_back ({ pEarlyOrder, 2 }); v.push_back ({ pLisZ, 1.7f });
        });
        add ("Courtyard Echoes", [] (Vals& v)
        {   // no rooms: a yard with three distant walls
            for (int r = 0; r < kRooms; ++r) v.push_back ({ pRoom (r, rfOn), 0.f });
            source (v, 0, 0.f, -4.f, 1.5f); source (v, 1, 1.f, -4.f, 1.5f); for (int s = 2; s < kSources; ++s) v.push_back ({ pSource (s, sfOn), 0.f });
            listener (v, 0.f, 0.f); v.push_back ({ pEchoOn, 1.f }); v.push_back ({ pEchoDist, 55.f }); v.push_back ({ pEchoDist + 1, 110.f }); v.push_back ({ pEchoDist + 2, 0.f });
            v.push_back ({ pRolloff, 1 }); v.push_back ({ pRefDist, 5 }); v.push_back ({ pMaxDist, 400 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1 }); v.push_back ({ pEarlyOrder, 1 }); v.push_back ({ pLisZ, 1.7f });
        });
        add ("Cave Mouth", [] (Vals& v)
        {   // a stone cave with the mouth open to the outside; you walk in from the daylight
            room (v, 0, 10, 10, 22, 10, 7, MatStone, MatEarth, MatStone); roomsOff (v, 1);
            door (v, 0, 10.f, 15.f, 6.f, 100.f);
            source (v, 0, 28.f, 14.f, 1.2f); source (v, 1, 28.f, 16.f, 1.2f); for (int s = 2; s < kSources; ++s) v.push_back ({ pSource (s, sfOn), 0.f });
            listener (v, 0.f, 15.f); way (v, 0, 0.f, 15.f, 0.f); way (v, 1, 8.f, 15.f, 5.f); way (v, 2, 20.f, 15.f, 14.f); walk (v, 3, loopPingPong);
            v.push_back ({ pEchoOn, 1.f }); v.push_back ({ pEchoDist, 40.f }); v.push_back ({ pEchoDist + 1, 0.f }); v.push_back ({ pEchoDist + 2, 0.f }); v.push_back ({ pEchoAng, 270.f });
            v.push_back ({ pRolloff, 0.9f }); v.push_back ({ pRefDist, 4 }); v.push_back ({ pMaxDist, 200 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1.4f }); v.push_back ({ pEarlyOrder, 2 }); v.push_back ({ pLisZ, 1.7f }); v.push_back ({ pWallLoss, 1.2f });
        });
        add ("Behind the Wall", [] (Vals& v)
        {   // two rooms with a wall and no door: the sound goes through it
            room (v, 0, 10, 10, 8, 6, 3, MatPlaster, MatCarpet, MatPlaster); room (v, 1, 18, 10, 8, 6, 3, MatStone, MatFlagstone, MatStone); roomsOff (v, 2);
            source (v, 0, 22.f, 13.f, 1.5f); source (v, 1, 22.f, 13.5f, 1.5f); for (int s = 2; s < kSources; ++s) v.push_back ({ pSource (s, sfOn), 0.f });
            listener (v, 14.f, 13.f);
            v.push_back ({ pRolloff, 1 }); v.push_back ({ pRefDist, 2.5f }); v.push_back ({ pMaxDist, 80 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1 }); v.push_back ({ pEarlyOrder, 3 }); v.push_back ({ pLisZ, 1.7f }); v.push_back ({ pWallLoss, 1 });
        });
        add ("Dry Studio (no rooms)", [] (Vals& v)
        {
            for (int r = 0; r < kRooms; ++r) v.push_back ({ pRoom (r, rfOn), 0.f });
            v.push_back ({ pDoppler, 1.f });
            v.push_back ({ pRolloff, 1 }); v.push_back ({ pRefDist, 5 }); v.push_back ({ pMaxDist, 400 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1 }); v.push_back ({ pEarlyOrder, 1 }); v.push_back ({ pLisZ, 1.7f });
        });
        add ("Impossible Door", [] (Vals& v)
        {   // a hall, and a stone cell 50 m away that the hall's east door opens into: walk through the hall and the sound of the cell comes out of the door
            room (v, 0, 10, 10, 12, 9, 4, MatPlaster, MatFlagstone, MatWood);
            room (v, 1, 60, 40, 7, 6, 3.2f, MatStone, MatFlagstone, MatVaultedStone); roomsOff (v, 2);
            door (v, 0, 22.f, 14.5f, 1.1f, 100.f);
            v.push_back ({ pTwist (0, twTo), 2.f }); v.push_back ({ pTwist (0, twX), -2.f }); v.push_back ({ pTwist (0, twY), 0.f });
            source (v, 0, 16.f, 14.5f, 1.4f); for (int s = 1; s < kSources; ++s) v.push_back ({ pSource (s, sfOn), 0.f });
            listener (v, 63.5f, 43.f); way (v, 0, 63.5f, 43.f, 0.f); way (v, 1, 61.f, 43.f, 6.f); way (v, 2, 66.f, 44.f, 11.f); walk (v, 3, loopPingPong);
            v.push_back ({ pRolloff, 1 }); v.push_back ({ pRefDist, 2.5f }); v.push_back ({ pMaxDist, 80 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1 }); v.push_back ({ pEarlyOrder, 3 }); v.push_back ({ pLisZ, 1.7f }); v.push_back ({ pWallLoss, 1 });
        });

        // ---- 1.6.0: 25 more scenes ------------------------------------------------------------------------------------------------------------
        add ("Bathroom", [] (Vals& v)
        {   // a tiled box: every wall is hard and close
            room (v, 0, 10, 10, 3, 2.5f, 2.4f, MatFlagstone, MatFlagstone, MatPlaster); roomsOff (v, 1);
            source (v, 0, 11.f, 11.f, 1.0f); source (v, 1, 11.4f, 11.f, 1.0f); srcOnly (v, 2); listener (v, 12.2f, 11.6f);
            v.push_back ({ pRolloff, 1.2f }); v.push_back ({ pRefDist, 1.5f }); v.push_back ({ pMaxDist, 30 }); v.push_back ({ pAir, 0 }); v.push_back ({ pScatter, 0.8f }); v.push_back ({ pEarlyOrder, 3 }); v.push_back ({ pLisZ, 1.7f });
        });
        add ("Bedroom, Carpet", [] (Vals& v)
        {   // soft and dead: a carpet and a TV in the corner
            room (v, 0, 10, 10, 4, 3.5f, 2.6f, MatPlaster, MatCarpet, MatPlaster); roomsOff (v, 1);
            source (v, 0, 10.8f, 10.8f, 1.0f); source (v, 1, 11.4f, 10.8f, 1.0f); srcOnly (v, 2); listener (v, 12.6f, 12.4f);
            v.push_back ({ pRolloff, 1.2f }); v.push_back ({ pRefDist, 1.5f }); v.push_back ({ pMaxDist, 30 }); v.push_back ({ pAir, 0 }); v.push_back ({ pScatter, 0.8f }); v.push_back ({ pEarlyOrder, 3 }); v.push_back ({ pLisZ, 1.2f });
        });
        add ("Open-Plan Loft", [] (Vals& v)
        {
            room (v, 0, 10, 10, 14, 9, 3.6f, MatWood, MatWood, MatPlaster); roomsOff (v, 1);
            source (v, 0, 12.5f, 12.f, 1.3f); source (v, 1, 13.5f, 12.f, 1.3f); srcOnly (v, 2); listener (v, 21.f, 16.f);
            way (v, 0, 21.f, 16.f, 0.f); way (v, 1, 16.f, 14.f, 6.f); way (v, 2, 13.f, 15.f, 11.f); walk (v, 3, loopPingPong);
            v.push_back ({ pRolloff, 1 }); v.push_back ({ pRefDist, 2.5f }); v.push_back ({ pMaxDist, 80 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1 }); v.push_back ({ pEarlyOrder, 3 }); v.push_back ({ pLisZ, 1.5f });
        });
        add ("Warehouse", [] (Vals& v)
        {   // a big metal shed: long, bright and flat
            room (v, 0, 10, 10, 40, 22, 10, MatMetal, MatFlagstone, MatMetal); roomsOff (v, 1);
            source (v, 0, 14.f, 20.f, 1.5f); source (v, 1, 14.f, 22.f, 1.5f); srcOnly (v, 2); listener (v, 44.f, 21.f);
            v.push_back ({ pRolloff, 0.9f }); v.push_back ({ pRefDist, 4 }); v.push_back ({ pMaxDist, 200 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1.4f }); v.push_back ({ pEarlyOrder, 2 }); v.push_back ({ pLisZ, 1.7f });
        });
        add ("Sports Hall", [] (Vals& v)
        {
            room (v, 0, 10, 10, 30, 18, 9, MatWood, MatWood, MatPlaster); roomsOff (v, 1);
            source (v, 0, 14.f, 18.f, 1.5f); source (v, 1, 14.f, 20.f, 1.5f); srcOnly (v, 2); listener (v, 36.f, 19.f);
            v.push_back ({ pRolloff, 0.9f }); v.push_back ({ pRefDist, 4 }); v.push_back ({ pMaxDist, 200 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1.2f }); v.push_back ({ pEarlyOrder, 2 }); v.push_back ({ pLisZ, 1.7f });
        });
        add ("Throne Room", [] (Vals& v)
        {   // a long stone hall; you walk the aisle toward the throne
            room (v, 0, 10, 10, 22, 12, 12, MatStone, MatFlagstone, MatVaultedStone); roomsOff (v, 1);
            source (v, 0, 29.f, 15.5f, 1.5f); source (v, 1, 29.f, 16.5f, 1.5f); srcOnly (v, 2); listener (v, 12.f, 16.f);
            way (v, 0, 12.f, 16.f, 0.f); way (v, 1, 26.f, 16.f, 14.f); walk (v, 2, loopPingPong);
            v.push_back ({ pRolloff, 0.9f }); v.push_back ({ pRefDist, 4 }); v.push_back ({ pMaxDist, 200 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1.4f }); v.push_back ({ pEarlyOrder, 2 }); v.push_back ({ pLisZ, 1.7f });
        });
        add ("Dungeon Cell Block", [] (Vals& v)
        {   // a corridor with a cell on its south side; the first door stands open, the second is shut
            room (v, 0, 10, 10, 26, 3, 2.8f, MatStone, MatFlagstone, MatVaultedStone);
            room (v, 1, 12, 13, 4, 4, 2.8f, MatStone, MatEarth, MatStone); room (v, 2, 20, 13, 4, 4, 2.8f, MatStone, MatEarth, MatStone); roomsOff (v, 3);
            door (v, 0, 14.f, 13.f, 0.9f, 100.f); door (v, 1, 22.f, 13.f, 0.9f, 0.f);
            source (v, 0, 14.f, 15.5f, 0.8f); source (v, 1, 22.f, 15.5f, 0.8f); srcOnly (v, 2); listener (v, 26.f, 11.5f);
            way (v, 0, 26.f, 11.5f, 0.f); way (v, 1, 14.f, 11.5f, 8.f); way (v, 2, 24.f, 11.5f, 16.f); walk (v, 3, loopPingPong);
            v.push_back ({ pRolloff, 1 }); v.push_back ({ pRefDist, 2.5f }); v.push_back ({ pMaxDist, 80 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1.2f }); v.push_back ({ pEarlyOrder, 3 }); v.push_back ({ pLisZ, 1.7f }); v.push_back ({ pWallLoss, 1.2f });
        });
        add ("Tavern and Kitchen", [] (Vals& v)
        {   // the noise from the kitchen reaches the bar through a door that stands open
            room (v, 0, 10, 10, 14, 10, 3, MatWood, MatWood, MatWood); room (v, 1, 24, 12, 6, 6, 3, MatPlaster, MatFlagstone, MatWood); roomsOff (v, 2);
            door (v, 0, 24.f, 15.f, 1.0f, 100.f);
            source (v, 0, 28.f, 14.f, 1.2f); source (v, 1, 28.f, 16.f, 1.2f); srcOnly (v, 2); listener (v, 14.f, 15.f);
            way (v, 0, 14.f, 15.f, 0.f); way (v, 1, 22.f, 15.f, 6.f); way (v, 2, 26.f, 15.f, 10.f); walk (v, 3, loopPingPong);
            v.push_back ({ pRolloff, 1 }); v.push_back ({ pRefDist, 2.5f }); v.push_back ({ pMaxDist, 80 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1 }); v.push_back ({ pEarlyOrder, 3 }); v.push_back ({ pLisZ, 1.5f }); v.push_back ({ pWallLoss, 1 });
        });
        add ("Hallway, Flat Door Shut", [] (Vals& v)
        {   // a TV in a flat, a closed door, you in the hall
            room (v, 0, 10, 10, 14, 2.2f, 2.5f, MatPlaster, MatCarpet, MatPlaster); room (v, 1, 10, 12.2f, 6, 5, 2.5f, MatPlaster, MatWood, MatPlaster); roomsOff (v, 2);
            door (v, 0, 13.f, 12.2f, 0.9f, 0.f);
            source (v, 0, 12.f, 15.f, 1.0f); source (v, 1, 14.f, 15.f, 1.0f); srcOnly (v, 2); listener (v, 18.f, 11.1f);
            v.push_back ({ pRolloff, 1 }); v.push_back ({ pRefDist, 2.5f }); v.push_back ({ pMaxDist, 80 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1 }); v.push_back ({ pEarlyOrder, 3 }); v.push_back ({ pLisZ, 1.7f }); v.push_back ({ pWallLoss, 1 });
        });
        add ("Closed Door, Next Room", [] (Vals& v)
        {   // automate the door's Open to hear it swing
            room (v, 0, 10, 10, 8, 6, 3, MatPlaster, MatWood, MatPlaster); room (v, 1, 18, 10, 8, 6, 3, MatPlaster, MatWood, MatPlaster); roomsOff (v, 2);
            door (v, 0, 18.f, 13.f, 1.0f, 0.f);
            source (v, 0, 23.f, 13.f, 1.4f); source (v, 1, 23.f, 14.f, 1.4f); srcOnly (v, 2); listener (v, 13.f, 13.f);
            v.push_back ({ pRolloff, 1 }); v.push_back ({ pRefDist, 2.5f }); v.push_back ({ pMaxDist, 80 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1 }); v.push_back ({ pEarlyOrder, 3 }); v.push_back ({ pLisZ, 1.7f }); v.push_back ({ pWallLoss, 1 });
        });
        add ("Open Door, Next Room", [] (Vals& v)
        {
            room (v, 0, 10, 10, 8, 6, 3, MatPlaster, MatWood, MatPlaster); room (v, 1, 18, 10, 8, 6, 3, MatPlaster, MatWood, MatPlaster); roomsOff (v, 2);
            door (v, 0, 18.f, 13.f, 1.0f, 100.f);
            source (v, 0, 23.f, 13.f, 1.4f); source (v, 1, 23.f, 14.f, 1.4f); srcOnly (v, 2); listener (v, 13.f, 15.f);
            way (v, 0, 13.f, 15.f, 0.f); way (v, 1, 16.f, 13.f, 4.f); way (v, 2, 21.f, 13.f, 8.f); walk (v, 3, loopPingPong);
            v.push_back ({ pRolloff, 1 }); v.push_back ({ pRefDist, 2.5f }); v.push_back ({ pMaxDist, 80 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1 }); v.push_back ({ pEarlyOrder, 3 }); v.push_back ({ pLisZ, 1.7f }); v.push_back ({ pWallLoss, 1 });
        });
        add ("Window to the Yard", [] (Vals& v)
        {   // a low, small opening: a window, not a door
            room (v, 0, 10, 10, 6, 5, 2.6f, MatPlaster, MatWood, MatWood); roomsOff (v, 1);
            door (v, 0, 16.f, 12.5f, 1.2f, 100.f, 1.0f);
            source (v, 0, 24.f, 12.f, 1.5f); source (v, 1, 24.f, 13.f, 1.5f); srcOnly (v, 2); listener (v, 12.f, 12.5f);
            v.push_back ({ pOutdoor, 1.f }); v.push_back ({ pOutdoorLevel, -6.f });
            v.push_back ({ pRolloff, 1 }); v.push_back ({ pRefDist, 2.5f }); v.push_back ({ pMaxDist, 80 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1 }); v.push_back ({ pEarlyOrder, 3 }); v.push_back ({ pLisZ, 1.7f }); v.push_back ({ pWallLoss, 1 });
        });
        add ("Street Corner", [] (Vals& v)
        {   // two blocks of houses; the sound is round the corner and you walk toward it
            noRooms (v);
            object (v, 0, -14.f, -20.f, 12.f, 18.f, MatStone); object (v, 1, 2.f, -20.f, 12.f, 12.f, MatStone);
            source (v, 0, 0.f, -12.f, 1.5f); source (v, 1, 0.5f, -12.f, 1.5f); srcOnly (v, 2); listener (v, -8.f, 4.f);
            way (v, 0, -8.f, 4.f, 0.f); way (v, 1, 0.f, 4.f, 6.f); way (v, 2, 0.f, -4.f, 12.f); walk (v, 3, loopPingPong);
            v.push_back ({ pOutdoor, 1.f }); v.push_back ({ pOutdoorLevel, -9.f });
            v.push_back ({ pRolloff, 1 }); v.push_back ({ pRefDist, 5 }); v.push_back ({ pMaxDist, 400 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1 }); v.push_back ({ pEarlyOrder, 1 }); v.push_back ({ pLisZ, 1.7f });
        });
        add ("Forest Clearing", [] (Vals& v)
        {   // outdoors: trunks around you, the air of a forest and a tree line that answers
            noRooms (v);
            object (v, 0, 5.f, -3.f, 0.8f, 0.8f, MatWood); object (v, 1, -6.f, -8.f, 0.8f, 0.8f, MatWood); object (v, 2, 3.f, -14.f, 0.9f, 0.9f, MatWood); object (v, 3, -3.f, 4.f, 0.8f, 0.8f, MatWood);
            source (v, 0, 0.f, -10.f, 1.5f); source (v, 1, 1.f, -10.f, 1.5f); srcOnly (v, 2); listener (v, 0.f, 0.f);
            v.push_back ({ pOutdoor, 3.f }); v.push_back ({ pOutdoorLevel, -3.f }); v.push_back ({ pEchoOn, 1.f }); v.push_back ({ pEchoDist, 45.f }); v.push_back ({ pEchoDist + 1, 80.f }); v.push_back ({ pEchoDist + 2, 0.f });
            v.push_back ({ pRolloff, 1 }); v.push_back ({ pRefDist, 5 }); v.push_back ({ pMaxDist, 400 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1 }); v.push_back ({ pEarlyOrder, 1 }); v.push_back ({ pLisZ, 1.7f });
        });
        add ("Canyon Shout", [] (Vals& v)
        {   // three cliffs answer a call
            noRooms (v);
            source (v, 0, 0.f, -6.f, 1.5f); source (v, 1, 1.f, -6.f, 1.5f); srcOnly (v, 2); listener (v, 0.f, 0.f);
            v.push_back ({ pOutdoor, 2.f }); v.push_back ({ pOutdoorLevel, -3.f }); v.push_back ({ pEchoOn, 1.f });
            v.push_back ({ pEchoDist, 90.f }); v.push_back ({ pEchoDist + 1, 150.f }); v.push_back ({ pEchoDist + 2, 220.f }); v.push_back ({ pEchoRefl, -3.f });
            v.push_back ({ pRolloff, 1 }); v.push_back ({ pRefDist, 5 }); v.push_back ({ pMaxDist, 400 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1 }); v.push_back ({ pEarlyOrder, 1 }); v.push_back ({ pLisZ, 1.7f });
        });
        add ("Open Field", [] (Vals& v)
        {   // nothing for miles: a long fall-off, and a faint open air
            noRooms (v);
            source (v, 0, 0.f, -40.f, 1.5f); source (v, 1, 1.f, -40.f, 1.5f); srcOnly (v, 2); listener (v, 0.f, 0.f);
            way (v, 0, 0.f, 0.f, 0.f); way (v, 1, 0.f, -36.f, 20.f); walk (v, 2, loopPingPong);
            v.push_back ({ pOutdoor, 4.f }); v.push_back ({ pOutdoorLevel, -6.f });
            v.push_back ({ pRolloff, 1 }); v.push_back ({ pRefDist, 5 }); v.push_back ({ pMaxDist, 400 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1 }); v.push_back ({ pEarlyOrder, 1 }); v.push_back ({ pLisZ, 1.7f });
        });
        add ("Pillared Hall", [] (Vals& v)
        {   // four stone columns between the sound and you: it goes round them and through them
            room (v, 0, 10, 10, 26, 14, 9, MatStone, MatFlagstone, MatVaultedStone); roomsOff (v, 1);
            object (v, 0, 17.f, 14.f, 1.4f, 1.4f, MatStone); object (v, 1, 17.f, 19.f, 1.4f, 1.4f, MatStone); object (v, 2, 25.f, 14.f, 1.4f, 1.4f, MatStone); object (v, 3, 25.f, 19.f, 1.4f, 1.4f, MatStone);
            source (v, 0, 12.f, 16.5f, 1.6f); source (v, 1, 12.f, 17.5f, 1.6f); srcOnly (v, 2); listener (v, 33.f, 17.f);
            way (v, 0, 33.f, 17.f, 0.f); way (v, 1, 21.f, 14.5f, 8.f); way (v, 2, 14.f, 17.f, 16.f); walk (v, 3, loopPingPong);
            v.push_back ({ pRolloff, 0.9f }); v.push_back ({ pRefDist, 4 }); v.push_back ({ pMaxDist, 200 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1.4f }); v.push_back ({ pEarlyOrder, 2 }); v.push_back ({ pLisZ, 1.7f });
        });
        add ("Market Square", [] (Vals& v)
        {   // stalls in an open square; you walk between them
            noRooms (v);
            object (v, 0, -9.f, -7.f, 4.f, 2.5f, MatWood); object (v, 1, 5.f, -7.f, 4.f, 2.5f, MatWood); object (v, 2, -9.f, 5.f, 4.f, 2.5f, MatWood); object (v, 3, 5.f, 5.f, 4.f, 2.5f, MatWood);
            source (v, 0, -7.f, -9.f, 1.5f); source (v, 1, 7.f, -9.f, 1.5f); srcOnly (v, 2); listener (v, 0.f, 10.f);
            way (v, 0, 0.f, 10.f, 0.f); way (v, 1, 0.f, 0.f, 8.f); way (v, 2, 0.f, -10.f, 16.f); walk (v, 3, loopPingPong);
            v.push_back ({ pOutdoor, 1.f }); v.push_back ({ pOutdoorLevel, -3.f }); v.push_back ({ pEchoOn, 1.f }); v.push_back ({ pEchoDist, 40.f }); v.push_back ({ pEchoDist + 1, 70.f }); v.push_back ({ pEchoDist + 2, 0.f });
            v.push_back ({ pRolloff, 1 }); v.push_back ({ pRefDist, 5 }); v.push_back ({ pMaxDist, 400 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1 }); v.push_back ({ pEarlyOrder, 1 }); v.push_back ({ pLisZ, 1.7f });
        });
        add ("Car Park", [] (Vals& v)
        {   // a low concrete deck with cars: long, hard, cluttered
            room (v, 0, 10, 10, 40, 20, 2.6f, MatStone, MatStone, MatStone); roomsOff (v, 1);
            object (v, 0, 16.f, 13.f, 4.5f, 1.9f, MatMetal); object (v, 1, 16.f, 22.f, 4.5f, 1.9f, MatMetal); object (v, 2, 28.f, 13.f, 4.5f, 1.9f, MatMetal); object (v, 3, 28.f, 22.f, 4.5f, 1.9f, MatMetal);
            source (v, 0, 46.f, 20.f, 0.8f); source (v, 1, 46.f, 21.f, 0.8f); srcOnly (v, 2); listener (v, 14.f, 20.f);
            way (v, 0, 14.f, 20.f, 0.f); way (v, 1, 40.f, 20.f, 18.f); walk (v, 2, loopPingPong);
            v.push_back ({ pRolloff, 0.9f }); v.push_back ({ pRefDist, 4 }); v.push_back ({ pMaxDist, 200 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1.4f }); v.push_back ({ pEarlyOrder, 2 }); v.push_back ({ pLisZ, 1.7f });
        });
        add ("Subway Platform", [] (Vals& v)
        {   // a long tiled platform with a row of steel columns
            room (v, 0, 10, 10, 40, 7, 4.5f, MatFlagstone, MatFlagstone, MatFlagstone); roomsOff (v, 1);
            object (v, 0, 20.f, 13.f, 0.8f, 0.8f, MatMetal); object (v, 1, 28.f, 13.f, 0.8f, 0.8f, MatMetal); object (v, 2, 36.f, 13.f, 0.8f, 0.8f, MatMetal);
            source (v, 0, 47.f, 13.5f, 1.5f); source (v, 1, 47.f, 14.5f, 1.5f); srcOnly (v, 2); listener (v, 13.f, 13.5f);
            way (v, 0, 13.f, 13.5f, 0.f); way (v, 1, 40.f, 13.5f, 20.f); walk (v, 2, loopPingPong);
            v.push_back ({ pRolloff, 1 }); v.push_back ({ pRefDist, 2.5f }); v.push_back ({ pMaxDist, 80 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1 }); v.push_back ({ pEarlyOrder, 3 }); v.push_back ({ pLisZ, 1.7f });
        });
        add ("Elevator Shaft", [] (Vals& v)
        {   // a steel box: tiny and ringing
            room (v, 0, 10, 10, 2, 2, 2.4f, MatMetal, MatMetal, MatMetal); roomsOff (v, 1);
            source (v, 0, 10.6f, 10.8f, 1.2f); source (v, 1, 11.4f, 10.8f, 1.2f); srcOnly (v, 2); listener (v, 11.f, 11.4f);
            v.push_back ({ pRolloff, 1.2f }); v.push_back ({ pRefDist, 1.5f }); v.push_back ({ pMaxDist, 30 }); v.push_back ({ pAir, 0 }); v.push_back ({ pScatter, 1 }); v.push_back ({ pEarlyOrder, 3 }); v.push_back ({ pLisZ, 1.7f });
        });
        add ("Concert Hall", [] (Vals& v)
        {   // a big wooden hall: the stage at one end, you in the stalls
            room (v, 0, 10, 10, 30, 22, 14, MatWood, MatWood, MatPlaster); roomsOff (v, 1);
            source (v, 0, 14.f, 20.f, 1.5f); source (v, 1, 14.f, 22.f, 1.5f); srcOnly (v, 2); listener (v, 32.f, 21.f);
            v.push_back ({ pRolloff, 0.9f }); v.push_back ({ pRefDist, 4 }); v.push_back ({ pMaxDist, 200 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1.2f }); v.push_back ({ pEarlyOrder, 2 }); v.push_back ({ pLisZ, 1.2f });
        });
        add ("Cave System", [] (Vals& v)
        {   // three chambers joined by wide openings; the sound is in the last one
            room (v, 0, 10, 10, 12, 8, 5, MatStone, MatEarth, MatStone); room (v, 1, 22, 12, 10, 6, 4, MatStone, MatEarth, MatStone); room (v, 2, 32, 10, 12, 10, 7, MatStone, MatEarth, MatStone); roomsOff (v, 3);
            door (v, 0, 22.f, 15.f, 3.f, 100.f, 3.f); door (v, 1, 32.f, 15.f, 2.5f, 100.f, 3.f);
            source (v, 0, 40.f, 14.f, 1.2f); source (v, 1, 40.f, 16.f, 1.2f); srcOnly (v, 2); listener (v, 12.f, 14.f);
            way (v, 0, 12.f, 14.f, 0.f); way (v, 1, 21.f, 15.f, 8.f); way (v, 2, 28.f, 15.f, 14.f); way (v, 3, 36.f, 15.f, 20.f); walk (v, 4, loopPingPong);
            v.push_back ({ pRolloff, 1 }); v.push_back ({ pRefDist, 2.5f }); v.push_back ({ pMaxDist, 80 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1.2f }); v.push_back ({ pEarlyOrder, 3 }); v.push_back ({ pLisZ, 1.7f }); v.push_back ({ pWallLoss, 1.2f });
        });
        add ("Castle Gate", [] (Vals& v)
        {   // a vaulted gatehouse between the road and the courtyard; you walk in
            room (v, 0, 10, 10, 10, 6, 6, MatStone, MatFlagstone, MatVaultedStone); roomsOff (v, 1);
            door (v, 0, 10.f, 13.f, 3.f, 100.f, 4.f); door (v, 1, 20.f, 13.f, 3.f, 100.f, 4.f);
            source (v, 0, 28.f, 12.f, 1.5f); source (v, 1, 28.f, 14.f, 1.5f); srcOnly (v, 2); listener (v, 0.f, 13.f);
            way (v, 0, 0.f, 13.f, 0.f); way (v, 1, 15.f, 13.f, 8.f); way (v, 2, 26.f, 13.f, 16.f); walk (v, 3, loopPingPong);
            v.push_back ({ pOutdoor, 1.f }); v.push_back ({ pOutdoorLevel, -3.f }); v.push_back ({ pEchoOn, 1.f }); v.push_back ({ pEchoDist, 30.f }); v.push_back ({ pEchoDist + 1, 0.f }); v.push_back ({ pEchoDist + 2, 0.f });
            v.push_back ({ pRolloff, 1 }); v.push_back ({ pRefDist, 2.5f }); v.push_back ({ pMaxDist, 80 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1.2f }); v.push_back ({ pEarlyOrder, 3 }); v.push_back ({ pLisZ, 1.7f }); v.push_back ({ pWallLoss, 1.2f });
        });
        add ("Ship Cabin and Deck", [] (Vals& v)
        {   // a small wooden cabin with the deck outside its door
            room (v, 0, 10, 10, 5, 3, 2.2f, MatWood, MatWood, MatWood); roomsOff (v, 1);
            door (v, 0, 15.f, 11.5f, 0.7f, 100.f);
            source (v, 0, 22.f, 11.f, 1.5f); source (v, 1, 22.f, 12.f, 1.5f); srcOnly (v, 2); listener (v, 12.f, 11.5f);
            v.push_back ({ pOutdoor, 4.f }); v.push_back ({ pOutdoorLevel, -6.f });
            v.push_back ({ pRolloff, 1.2f }); v.push_back ({ pRefDist, 1.5f }); v.push_back ({ pMaxDist, 30 }); v.push_back ({ pAir, 0 }); v.push_back ({ pScatter, 0.8f }); v.push_back ({ pEarlyOrder, 3 }); v.push_back ({ pLisZ, 1.7f }); v.push_back ({ pWallLoss, 1 });
        });

        // ---- 1.7.0: 15 more scenes ------------------------------------------------------------------------------------------------------------
        add ("Boiler Room", [] (Vals& v)
        {   // pipes and tanks in a steel-and-stone cellar
            room (v, 0, 10, 10, 12, 9, 3.2f, MatStone, MatMetal, MatStone); roomsOff (v, 1);
            object (v, 0, 14.f, 12.f, 2.5f, 2.5f, MatMetal); object (v, 1, 14.f, 16.f, 2.5f, 2.5f, MatMetal);
            source (v, 0, 20.f, 14.f, 1.0f); source (v, 1, 20.f, 15.f, 1.0f); srcOnly (v, 2); listener (v, 11.5f, 14.5f);
            v.push_back ({ pRolloff, 1 }); v.push_back ({ pRefDist, 2.5f }); v.push_back ({ pMaxDist, 80 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1.2f }); v.push_back ({ pEarlyOrder, 3 }); v.push_back ({ pLisZ, 1.7f });
        });
        add ("School Corridor", [] (Vals& v)
        {   // a long hall with a classroom: the door is open a hand's width
            room (v, 0, 10, 10, 30, 3, 3, MatPlaster, MatFlagstone, MatPlaster); room (v, 1, 20, 13, 8, 7, 3, MatPlaster, MatWood, MatPlaster); roomsOff (v, 2);
            door (v, 0, 24.f, 13.f, 1.0f, 30.f);
            source (v, 0, 24.f, 16.f, 1.4f); source (v, 1, 25.f, 16.f, 1.4f); srcOnly (v, 2); listener (v, 18.f, 11.5f);
            way (v, 0, 18.f, 11.5f, 0.f); way (v, 1, 24.f, 11.5f, 6.f); way (v, 2, 32.f, 11.5f, 14.f); walk (v, 3, loopPingPong);
            v.push_back ({ pRolloff, 1 }); v.push_back ({ pRefDist, 2.5f }); v.push_back ({ pMaxDist, 80 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1 }); v.push_back ({ pEarlyOrder, 3 }); v.push_back ({ pLisZ, 1.7f }); v.push_back ({ pWallLoss, 1 });
        });
        add ("Classroom", [] (Vals& v)
        {
            room (v, 0, 10, 10, 9, 7, 3, MatPlaster, MatWood, MatPlaster); roomsOff (v, 1);
            object (v, 0, 12.f, 12.f, 5.f, 3.f, MatWood);
            source (v, 0, 11.f, 11.f, 1.6f); source (v, 1, 11.5f, 11.f, 1.6f); srcOnly (v, 2); listener (v, 16.f, 15.f);
            v.push_back ({ pRolloff, 1 }); v.push_back ({ pRefDist, 2.5f }); v.push_back ({ pMaxDist, 80 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1 }); v.push_back ({ pEarlyOrder, 3 }); v.push_back ({ pLisZ, 1.2f });
        });
        add ("Hospital Ward", [] (Vals& v)
        {   // a long ward, hard floors, curtains between the beds
            room (v, 0, 10, 10, 26, 8, 3, MatPlaster, MatFlagstone, MatPlaster); roomsOff (v, 1);
            object (v, 0, 15.f, 11.f, 0.2f, 3.f, MatTapestry); object (v, 1, 20.f, 11.f, 0.2f, 3.f, MatTapestry); object (v, 2, 25.f, 11.f, 0.2f, 3.f, MatTapestry);
            source (v, 0, 33.f, 14.f, 1.0f); source (v, 1, 33.f, 15.f, 1.0f); srcOnly (v, 2); listener (v, 12.f, 14.5f);
            way (v, 0, 12.f, 14.5f, 0.f); way (v, 1, 30.f, 14.5f, 16.f); walk (v, 2, loopPingPong);
            v.push_back ({ pRolloff, 1 }); v.push_back ({ pRefDist, 2.5f }); v.push_back ({ pMaxDist, 80 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1 }); v.push_back ({ pEarlyOrder, 3 }); v.push_back ({ pLisZ, 1.5f });
        });
        add ("Theatre Backstage", [] (Vals& v)
        {   // the stage is through a door in the wall; the house is beyond it
            room (v, 0, 10, 10, 8, 6, 4, MatWood, MatWood, MatPlaster); room (v, 1, 18, 8, 20, 14, 12, MatPlaster, MatWood, MatPlaster); roomsOff (v, 2);
            door (v, 0, 18.f, 13.f, 1.2f, 100.f, 2.4f);
            source (v, 0, 28.f, 14.f, 1.6f); source (v, 1, 28.f, 16.f, 1.6f); srcOnly (v, 2); listener (v, 12.f, 13.f);
            way (v, 0, 12.f, 13.f, 0.f); way (v, 1, 17.f, 13.f, 5.f); way (v, 2, 24.f, 13.f, 10.f); walk (v, 3, loopPingPong);
            v.push_back ({ pRolloff, 1 }); v.push_back ({ pRefDist, 2.5f }); v.push_back ({ pMaxDist, 80 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1 }); v.push_back ({ pEarlyOrder, 3 }); v.push_back ({ pLisZ, 1.6f }); v.push_back ({ pWallLoss, 1 });
        });
        add ("Greenhouse", [] (Vals& v)
        {   // glass walls: the outside is half in the room
            room (v, 0, 10, 10, 14, 8, 4, MatGlass, MatEarth, MatGlass); roomsOff (v, 1);
            object (v, 0, 14.f, 13.f, 1.0f, 1.0f, MatEarth);
            source (v, 0, 27.f, 14.f, 1.5f); source (v, 1, 27.f, 15.f, 1.5f); srcOnly (v, 2); listener (v, 16.f, 14.f);
            v.push_back ({ pOutdoor, 3.f }); v.push_back ({ pOutdoorLevel, -9.f });
            v.push_back ({ pRolloff, 1 }); v.push_back ({ pRefDist, 2.5f }); v.push_back ({ pMaxDist, 80 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1 }); v.push_back ({ pEarlyOrder, 3 }); v.push_back ({ pLisZ, 1.7f });
        });
        add ("Lighthouse", [] (Vals& v)
        {   // a tall narrow stone tower with the wind outside the door
            room (v, 0, 10, 10, 5, 5, 22, MatStone, MatStone, MatStone); roomsOff (v, 1);
            door (v, 0, 15.f, 12.5f, 0.9f, 100.f);
            source (v, 0, 23.f, 12.f, 1.5f); source (v, 1, 23.f, 13.f, 1.5f); srcOnly (v, 2); listener (v, 12.5f, 12.5f);
            v.push_back ({ pOutdoor, 4.f }); v.push_back ({ pOutdoorLevel, -3.f });
            v.push_back ({ pRolloff, 1 }); v.push_back ({ pRefDist, 2.5f }); v.push_back ({ pMaxDist, 80 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1.2f }); v.push_back ({ pEarlyOrder, 3 }); v.push_back ({ pLisZ, 1.7f }); v.push_back ({ pWallLoss, 1.2f });
        });
        add ("Bunker Corridors", [] (Vals& v)
        {   // three concrete rooms in a row, doors between them: the first open, the second ajar
            room (v, 0, 10, 10, 8, 5, 2.6f, MatStone, MatStone, MatStone); room (v, 1, 18, 10, 8, 5, 2.6f, MatStone, MatStone, MatStone); room (v, 2, 26, 10, 8, 5, 2.6f, MatStone, MatStone, MatStone); roomsOff (v, 3);
            door (v, 0, 18.f, 12.5f, 0.9f, 100.f, 2.0f); door (v, 1, 26.f, 12.5f, 0.9f, 25.f, 2.0f);
            source (v, 0, 31.f, 12.f, 1.2f); source (v, 1, 31.f, 13.f, 1.2f); srcOnly (v, 2); listener (v, 12.f, 12.5f);
            way (v, 0, 12.f, 12.5f, 0.f); way (v, 1, 22.f, 12.5f, 8.f); way (v, 2, 28.f, 12.5f, 16.f); walk (v, 3, loopPingPong);
            v.push_back ({ pRolloff, 1 }); v.push_back ({ pRefDist, 2.5f }); v.push_back ({ pMaxDist, 80 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1.2f }); v.push_back ({ pEarlyOrder, 3 }); v.push_back ({ pLisZ, 1.7f }); v.push_back ({ pWallLoss, 1.2f });
        });
        add ("Airlock", [] (Vals& v)
        {   // a metal chamber and a metal corridor; the inner door is shut
            room (v, 0, 10, 10, 3, 3, 2.6f, MatMetal, MatMetal, MatMetal); room (v, 1, 13, 9, 14, 5, 2.8f, MatMetal, MatMetal, MatMetal); roomsOff (v, 2);
            door (v, 0, 13.f, 11.5f, 0.9f, 0.f, 2.0f);
            source (v, 0, 22.f, 11.5f, 1.4f); source (v, 1, 22.f, 12.5f, 1.4f); srcOnly (v, 2); listener (v, 11.5f, 11.5f);
            v.push_back ({ pRolloff, 1.2f }); v.push_back ({ pRefDist, 1.5f }); v.push_back ({ pMaxDist, 30 }); v.push_back ({ pAir, 0 }); v.push_back ({ pScatter, 1 }); v.push_back ({ pEarlyOrder, 3 }); v.push_back ({ pLisZ, 1.7f }); v.push_back ({ pWallLoss, 1 });
        });
        add ("Antechamber and Throne", [] (Vals& v)
        {   // a small stone anteroom and the great room behind a tall double door
            room (v, 0, 10, 10, 6, 8, 5, MatStone, MatFlagstone, MatVaultedStone); room (v, 1, 16, 6, 22, 16, 12, MatStone, MatFlagstone, MatVaultedStone); roomsOff (v, 2);
            door (v, 0, 16.f, 14.f, 2.4f, 100.f, 3.6f);
            source (v, 0, 33.f, 12.f, 1.6f); source (v, 1, 33.f, 15.f, 1.6f); srcOnly (v, 2); listener (v, 12.f, 14.f);
            way (v, 0, 12.f, 14.f, 0.f); way (v, 1, 20.f, 14.f, 8.f); way (v, 2, 28.f, 14.f, 16.f); walk (v, 3, loopPingPong);
            v.push_back ({ pRolloff, 1 }); v.push_back ({ pRefDist, 2.5f }); v.push_back ({ pMaxDist, 80 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1.2f }); v.push_back ({ pEarlyOrder, 3 }); v.push_back ({ pLisZ, 1.7f }); v.push_back ({ pWallLoss, 1.2f });
        });
        add ("Cabin in the Woods", [] (Vals& v)
        {   // a wooden cabin among trunks, the door facing the trees
            room (v, 0, 10, 10, 6, 5, 2.6f, MatWood, MatWood, MatWood); roomsOff (v, 1);
            door (v, 0, 16.f, 12.5f, 0.9f, 100.f);
            object (v, 0, 20.f, 8.f, 0.9f, 0.9f, MatWood); object (v, 1, 24.f, 14.f, 0.9f, 0.9f, MatWood); object (v, 2, 28.f, 10.f, 0.9f, 0.9f, MatWood); object (v, 3, 22.f, 18.f, 0.9f, 0.9f, MatWood);
            source (v, 0, 30.f, 13.f, 1.5f); source (v, 1, 30.f, 14.f, 1.5f); srcOnly (v, 2); listener (v, 12.f, 12.5f);
            way (v, 0, 12.f, 12.5f, 0.f); way (v, 1, 18.f, 12.5f, 5.f); way (v, 2, 26.f, 12.f, 12.f); walk (v, 3, loopPingPong);
            v.push_back ({ pOutdoor, 3.f }); v.push_back ({ pOutdoorLevel, -3.f }); v.push_back ({ pEchoOn, 1.f }); v.push_back ({ pEchoDist, 60.f }); v.push_back ({ pEchoDist + 1, 0.f }); v.push_back ({ pEchoDist + 2, 0.f });
            v.push_back ({ pRolloff, 1 }); v.push_back ({ pRefDist, 2.5f }); v.push_back ({ pMaxDist, 80 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1 }); v.push_back ({ pEarlyOrder, 3 }); v.push_back ({ pLisZ, 1.7f }); v.push_back ({ pWallLoss, 1 });
        });
        add ("Mountain Pass", [] (Vals& v)
        {   // rocks in a narrow pass, the cliffs far off on both sides
            noRooms (v);
            object (v, 0, -10.f, -8.f, 5.f, 4.f, MatStone); object (v, 1, 6.f, -14.f, 6.f, 5.f, MatStone); object (v, 2, -4.f, -22.f, 4.f, 3.f, MatStone);
            source (v, 0, 0.f, -30.f, 1.5f); source (v, 1, 1.f, -30.f, 1.5f); srcOnly (v, 2); listener (v, 0.f, 0.f);
            way (v, 0, 0.f, 0.f, 0.f); way (v, 1, 0.f, -26.f, 18.f); walk (v, 2, loopPingPong);
            v.push_back ({ pOutdoor, 2.f }); v.push_back ({ pOutdoorLevel, -3.f }); v.push_back ({ pEchoOn, 1.f });
            v.push_back ({ pEchoDist, 35.f }); v.push_back ({ pEchoDist + 1, 60.f }); v.push_back ({ pEchoDist + 2, 140.f });
            v.push_back ({ pRolloff, 1 }); v.push_back ({ pRefDist, 5 }); v.push_back ({ pMaxDist, 400 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1 }); v.push_back ({ pEarlyOrder, 1 }); v.push_back ({ pLisZ, 1.7f });
        });
        add ("Rooftop", [] (Vals& v)
        {   // a low parapet, the city below and the buildings across the street answering
            noRooms (v);
            object (v, 0, -8.f, 6.f, 16.f, 0.5f, MatStone); object (v, 1, 6.f, -6.f, 3.f, 3.f, MatMetal);
            source (v, 0, -4.f, -6.f, 1.5f); source (v, 1, -3.f, -6.f, 1.5f); srcOnly (v, 2); listener (v, 2.f, 3.f);
            v.push_back ({ pOutdoor, 1.f }); v.push_back ({ pOutdoorLevel, -3.f }); v.push_back ({ pEchoOn, 1.f });
            v.push_back ({ pEchoDist, 28.f }); v.push_back ({ pEchoDist + 1, 55.f }); v.push_back ({ pEchoDist + 2, 0.f }); v.push_back ({ pEchoAng, 180.f });
            v.push_back ({ pRolloff, 1 }); v.push_back ({ pRefDist, 5 }); v.push_back ({ pMaxDist, 400 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1 }); v.push_back ({ pEarlyOrder, 1 }); v.push_back ({ pLisZ, 1.7f });
        });
        add ("City Alley", [] (Vals& v)
        {   // two brick walls close on each side: flutter echoes down a narrow street
            noRooms (v);
            object (v, 0, -20.f, -3.f, 40.f, 1.5f, MatStone); object (v, 1, -20.f, 3.f, 40.f, 1.5f, MatStone);
            source (v, 0, 16.f, 0.f, 1.5f); source (v, 1, 16.f, 0.8f, 1.5f); srcOnly (v, 2); listener (v, -14.f, 0.f);
            way (v, 0, -14.f, 0.f, 0.f); way (v, 1, 10.f, 0.f, 14.f); walk (v, 2, loopPingPong);
            v.push_back ({ pOutdoor, 1.f }); v.push_back ({ pOutdoorLevel, -6.f }); v.push_back ({ pEchoOn, 1.f });
            v.push_back ({ pEchoDist, 30.f }); v.push_back ({ pEchoDist + 1, 50.f }); v.push_back ({ pEchoDist + 2, 0.f });
            v.push_back ({ pRolloff, 1 }); v.push_back ({ pRefDist, 5 }); v.push_back ({ pMaxDist, 400 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1 }); v.push_back ({ pEarlyOrder, 1 }); v.push_back ({ pLisZ, 1.7f });
        });
        add ("Cloister", [] (Vals& v)
        {   // a stone walk round an open garden: a row of columns, the sound across the square
            room (v, 0, 10, 10, 24, 3, 4, MatStone, MatFlagstone, MatVaultedStone); roomsOff (v, 1);
            object (v, 0, 15.f, 10.2f, 0.6f, 0.6f, MatStone); object (v, 1, 20.f, 10.2f, 0.6f, 0.6f, MatStone); object (v, 2, 25.f, 10.2f, 0.6f, 0.6f, MatStone);
            source (v, 0, 32.f, 11.5f, 1.5f); source (v, 1, 32.f, 12.5f, 1.5f); srcOnly (v, 2); listener (v, 11.5f, 11.5f);
            way (v, 0, 11.5f, 11.5f, 0.f); way (v, 1, 30.f, 11.5f, 18.f); walk (v, 2, loopPingPong);
            v.push_back ({ pRolloff, 1 }); v.push_back ({ pRefDist, 2.5f }); v.push_back ({ pMaxDist, 80 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1.2f }); v.push_back ({ pEarlyOrder, 3 }); v.push_back ({ pLisZ, 1.7f });
        });
        add ("Closet off the Cathedral", [] (Vals& v)
        {   // a dead tapestry closet beside a stone nave, the door open: with Coupling the nave's tail leaks in and rings the closet (a second, slower decay)
            room (v, 0, 10, 10, 5, 4, 2.6f, MatTapestry, MatCarpet, MatTapestry); room (v, 1, 15, 2, 30, 20, 12, MatVaultedStone, MatFlagstone, MatVaultedStone); roomsOff (v, 2);
            door (v, 0, 15.f, 12.f, 1.8f, 100.f);
            source (v, 0, 11.5f, 11.5f, 1.4f); source (v, 1, 35.f, 12.f, 1.6f); srcOnly (v, 2); listener (v, 13.5f, 12.f);
            v.push_back ({ pCoupling, 70.f }); v.push_back ({ pTailPos, 50.f });
            v.push_back ({ pRolloff, 1 }); v.push_back ({ pRefDist, 2.5f }); v.push_back ({ pMaxDist, 80 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1 }); v.push_back ({ pEarlyOrder, 3 }); v.push_back ({ pLisZ, 1.7f }); v.push_back ({ pWallLoss, 1 });
        });
        add ("Two Doors, Two Ways", [] (Vals& v)
        {   // two stone halls joined by two doors far apart: Routes 2 lets the second door be heard on its own side; Tail Position leans the tail towards the open doors as you walk
            room (v, 0, 10, 10, 12, 10, 4, MatStone, MatFlagstone, MatVaultedStone); room (v, 1, 22, 10, 12, 10, 4, MatStone, MatFlagstone, MatVaultedStone); roomsOff (v, 2);
            door (v, 0, 22.f, 12.5f, 1.2f, 100.f); door (v, 1, 22.f, 17.5f, 1.2f, 100.f);
            source (v, 0, 30.f, 15.f, 1.5f); srcOnly (v, 1); listener (v, 14.f, 15.f); way (v, 0, 14.f, 15.f, 0.f); way (v, 1, 19.f, 15.f, 6.f); way (v, 2, 12.f, 12.f, 12.f); walk (v, 3, loopPingPong);
            v.push_back ({ pRoutes, 2.f }); v.push_back ({ pTailPos, 60.f }); v.push_back ({ pCoupling, 30.f });
            v.push_back ({ pRolloff, 1 }); v.push_back ({ pRefDist, 2.5f }); v.push_back ({ pMaxDist, 80 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1 }); v.push_back ({ pEarlyOrder, 3 }); v.push_back ({ pLisZ, 1.7f }); v.push_back ({ pWallLoss, 1 });
        });
        // 1.28.0: scenes for wall thickness, door materials, object heights, aimed sources and Mix
        add ("Bank Vault", [] (Vals& v)
        {   // an alarm in a stone vault behind a shut metal door (the door is the weak point, not the walls): automate its Open to let it out
            room (v, 0, 10, 10, 9, 6, 3, MatPlaster, MatCarpet, MatPlaster); room (v, 1, 19, 10, 5, 6, 2.8f, MatStone, MatMetal, MatStone); roomsOff (v, 2);
            v.push_back ({ pThick (1), 400.f }); door (v, 0, 19.f, 13.f, 1.2f, 0.f); v.push_back ({ pDoorMat (0), (float) (MatMetal + 1) });
            source (v, 0, 21.5f, 12.5f, 1.8f); source (v, 1, 21.5f, 13.5f, 1.8f); srcOnly (v, 2); listener (v, 14.f, 13.f);
            v.push_back ({ pRolloff, 1 }); v.push_back ({ pRefDist, 2.5f }); v.push_back ({ pMaxDist, 80 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1 }); v.push_back ({ pEarlyOrder, 3 }); v.push_back ({ pLisZ, 1.7f }); v.push_back ({ pWallLoss, 1 });
        });
        add ("Thin Motel Wall", [] (Vals& v)
        {   // the neighbours through a wall a third as thick as it should be, no door between
            room (v, 0, 10, 10, 5, 6, 2.5f, MatPlaster, MatCarpet, MatPlaster); room (v, 1, 15, 10, 5, 6, 2.5f, MatPlaster, MatCarpet, MatPlaster); roomsOff (v, 2);
            v.push_back ({ pThick (0), 35.f }); v.push_back ({ pThick (1), 35.f });
            source (v, 0, 17.f, 12.5f, 1.2f); source (v, 1, 17.5f, 13.5f, 1.2f); srcOnly (v, 2); listener (v, 12.5f, 13.f);
            v.push_back ({ pRolloff, 1 }); v.push_back ({ pRefDist, 2.5f }); v.push_back ({ pMaxDist, 80 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1 }); v.push_back ({ pEarlyOrder, 3 }); v.push_back ({ pLisZ, 1.7f }); v.push_back ({ pWallLoss, 1 });
        });
        add ("Behind the Curtain", [] (Vals& v)
        {   // a wide doorway closed by a heavy curtain between a stage and the wings: next to the metal door of the vault, cloth hardly stops anything
            room (v, 0, 10, 10, 6, 8, 5, MatWood, MatWood, MatPlaster); room (v, 1, 16, 10, 14, 8, 6, MatWood, MatWood, MatPlaster); roomsOff (v, 2);
            door (v, 0, 16.f, 14.f, 3.0f, 0.f, 3.5f); v.push_back ({ pDoorMat (0), (float) (MatTapestry + 1) });
            source (v, 0, 22.f, 13.5f, 1.6f); source (v, 1, 22.f, 14.5f, 1.6f); srcOnly (v, 2); listener (v, 13.f, 14.f);
            v.push_back ({ pRolloff, 1 }); v.push_back ({ pRefDist, 2.5f }); v.push_back ({ pMaxDist, 80 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1 }); v.push_back ({ pEarlyOrder, 3 }); v.push_back ({ pLisZ, 1.7f }); v.push_back ({ pWallLoss, 1 });
        });
        add ("Low Cover", [] (Vals& v)
        {   // chest-high stone blocks in the open: standing you hear over them; bring Listener Height down to 0.8 to crouch behind one
            noRooms (v);
            object (v, 0, 21.8f, 14.5f, 0.8f, 5.f, MatStone); object (v, 1, 17.f, 9.f, 0.8f, 4.f, MatStone); object (v, 2, 26.f, 21.f, 0.8f, 4.f, MatStone);
            v.push_back ({ pObjHeight (0), 1.3f }); v.push_back ({ pObjHeight (1), 1.3f }); v.push_back ({ pObjHeight (2), 1.3f });
            source (v, 0, 13.f, 16.8f, 1.5f); source (v, 1, 13.f, 17.2f, 1.5f); srcOnly (v, 2); listener (v, 23.3f, 17.f);
            v.push_back ({ pOutdoor, 4 }); v.push_back ({ pRolloff, 1 }); v.push_back ({ pRefDist, 4 }); v.push_back ({ pMaxDist, 200 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1 }); v.push_back ({ pEarlyOrder, 2 }); v.push_back ({ pLisZ, 1.7f });
        });
        add ("Round the Guard", [] (Vals& v)
        {   // a voice that faces one way in a stone hall; you walk round behind it and back, and it dulls as it turns away from you
            room (v, 0, 10, 10, 14, 12, 5, MatStone, MatFlagstone, MatWood); roomsOff (v, 1);
            source (v, 0, 17.f, 16.f, 1.6f); srcOnly (v, 1); v.push_back ({ pAim (0, afFocus), 85.f }); v.push_back ({ pAim (0, afAim), 180.f }); v.push_back ({ pAim (0, afTrack), 0.f });
            listener (v, 17.f, 19.f); way (v, 0, 17.f, 19.f, 0.f); way (v, 1, 20.f, 17.5f, 2.5f); way (v, 2, 20.f, 14.5f, 5.f); way (v, 3, 17.f, 13.f, 7.5f); way (v, 4, 14.f, 14.5f, 10.f); way (v, 5, 14.f, 17.5f, 12.5f); walk (v, 6, loopPingPong);
            v.push_back ({ pRolloff, 1 }); v.push_back ({ pRefDist, 2.5f }); v.push_back ({ pMaxDist, 80 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1 }); v.push_back ({ pEarlyOrder, 3 }); v.push_back ({ pLisZ, 1.7f }); v.push_back ({ pWallLoss, 1 });
        });
        add ("Close Voice, Stone Room", [] (Vals& v)
        {   // Mix: the dry track stays in front and in time, with the room around it
            room (v, 0, 10, 10, 8, 10, 4, MatStone, MatFlagstone, MatVaultedStone); roomsOff (v, 1);
            source (v, 0, 14.f, 13.f, 1.6f); srcOnly (v, 1); listener (v, 14.f, 17.f); v.push_back ({ pMix, 45.f });
            v.push_back ({ pRolloff, 1 }); v.push_back ({ pRefDist, 2.5f }); v.push_back ({ pMaxDist, 80 }); v.push_back ({ pAir, 1 }); v.push_back ({ pScatter, 1 }); v.push_back ({ pEarlyOrder, 3 }); v.push_back ({ pLisZ, 1.7f }); v.push_back ({ pWallLoss, 1 });
        });
        return ps;
    }
    inline const std::vector<sk::Preset>& presets() { static const std::vector<sk::Preset> p = makePresets(); return p; }

    inline const char* help (int p)
    {
        static thread_local std::string s;
        if (p >= pRoomBase && p < pPortalBase)
        {
            static const char* const t[kRF] = { "Puts this room in the scene. A room that stands between you and a sound muffles it: the sound goes round it and over its roof, quieter and duller, and a little comes through its walls.", "Where the room's west wall is (metres).", "Where the room's north wall is (metres).", "Width, west to east.", "Depth, north to south.", "Ceiling height.",
                                                "The material of the four walls. Its absorption (shared with Hollow and Masonry) sets the room's decay and what its reflections lose; it also decides how much of a sound gets through the wall to the next room.",
                                                "The floor's material.", "The ceiling's material." };
            return t[(p - pRoomBase) % kRF];
        }
        if (p >= pPortalBase && p < pSourceBase)
        {
            static const char* const t[kQF] = { "Puts this door or window in the scene. It must sit on a wall of a room (or between two rooms) to count.", "Where it is, east-west.", "Where it is, north-south.",
                                                "How wide the opening is. Sound reaches you through it from its direction, bent around it (darker the sharper the turn), and the room's reverb leaks out in proportion to its area.",
                                                "How open it is: 100 is open, 0 is a closed door (most of the sound is stopped, some leaks through the wood). Automate it, or drive it from Puppeteer, to open and close a door.",
                                                "How high the opening is: a door is 2.1 m, a window 1 m or less (it sets the area that lets sound and reverb through)." };
            return t[(p - pPortalBase) % kQF];
        }
        if (p >= pTwistBase && p < pDensityBase)
        {
            static const char* const t[kTW] = { "Where this door really leads. As built: into the room (or the open) the wall says. A room: the door opens into THAT room instead, wherever it stands, at the exit point. An impossible door: walk through and you are somewhere the map cannot place. Sound goes in at the door and comes out at the exit, so it arrives from there, with the distance only counted on either side of it.",
                                                "Where the sound comes out, east of the target room's centre (metres). Drag the ring on the map.",
                                                "Where the sound comes out, south of the target room's centre (metres). Drag the ring on the map." };
            return t[(p - pTwistBase) % kTW];
        }
        if (p >= pDensityBase && p < pKeepLevel)
            return "How dense this object is. 1 is what its material is (a stone block 1.5 m thick stops 30 dB in the mids, wood 14). Higher stops more sound (a thick, heavy thing) and bounces more of it back; lower lets more through (a thin screen, a crowd). The sound that goes round its corners is shadowed deeper the denser it is.";
        if (p == pMix)
            return "The dry track against the scene. 100 is the scene alone. Below that the track itself comes in, untouched and in time, with the echoes and reverb around it: the travel time and Doppler are left out, so the two line up. 0 is the dry track. The dry track is not stopped by anything, so walls and rooms in the way are heard most at 100.";
        if (p == pCoupling)
            return "How much the rooms feed each other through their open doors. 0 is as before: you hear another room's tail through the door but it never excites the room you are in. Up, the reverberant sound of a room flows through each open door (by its area and how open it is) into its neighbour's reverb, and that room's own walls shape it: a cathedral heard from a closet makes the closet ring, and a dead room beside a live one gets a second, slower decay. 100 is the physical amount; it cannot run away (the energy given on is always less than the room loses through the doors).";
        if (p == pTailPos)
            return "The tail of the room you stand in is the same everywhere by default. Up, it leans: more of it comes from the direction of the open doors and of the more reflective end of the room (a wall without a door), and it is a little louder towards the reflective end and quieter by a door. It follows you as you walk, smoothly. 0 is as before; the total energy stays within 1.5 dB.";
        if (p == pCharacter)
            return "How the materials sound. 0 is measured absorption: stone, flagstone, metal and water are all hard and close to each other. 100 pushes each towards what a game would give it: wood warm and short, glass bright, carpet and cloth dead, metal ringing, stone long. It changes reverb and reflections, not how much gets through a wall or a door.";
        if (p >= pThickBase && p < pDoorMatBase)
            return "How thick this room's walls are, against the usual for the material. Twice as thick stops about 6 dB more and lets less of the highs through; half as thick the reverse. A wall between two rooms takes the more blocking of the two.";
        if (p >= pObjHeightBase && p < kNumParams)
            return "How tall this object is. At 10 m it reaches the ceiling and sound can only go round or through it. Lower than the line between a source and your ears and the sound passes over it; a little higher and it bends over the top.";
        if (p >= pDoorMatBase && p < pObjHeightBase)
            return "What this door is made of. It only matters while the door is not fully open: cloth barely muffles, wood passes a dull murmur, stone, metal and glass stop much more. Plain is the door as it was before 1.26.0.";
        if (p == pRoutes)
            return "How many ways the tail of another room reaches you. 1 is the best way only, as before. 2 or 3 add the next best ways through other doors, each with its own delay, level and direction, added as separate sounds (not in phase): two equal open doors give a tail about 3 dB louder, from two directions. A door you close fades its way out.";
        if (p >= pAimBase && p < pCoupling)
        {
            static const char* const t[kAF] = { "How much this source beams its sound one way. 0 sends it everywhere alike. Higher is more like a voice, then a loudspeaker: behind it the direct sound is up to 12 dB quieter and dull, so you hear more of the room.",
                                                "Which way the source points: 0 is north (up the plan), 90 east. Drag the arrow on the plan. It is heard once Focus is above 0.",
                                                "On: the source keeps pointing at you, wherever you go. Off: it points where Aim says, and walking round it changes the sound." };
            return t[(p - pAimBase) % kAF];
        }
        if (p == pKeepLevel)
            return "On: the sound is never louder than what went in. A small hard room piles the direct sound, echoes and reverb on top of each other and can come out 10 dB louder than it went in; this holds that down (slowly, so it does not pump) and leaves everything quieter than the input alone. Off: the physical level, which may clip. It can hide part of what a room in the way takes off.";
        if (p >= pObstacleBase && p < pListenerBase)
        {
            static const char* const t[kOF] = { "Puts an object in the scene: a pillar, a car, a wall segment, a crowd. Sound that has to pass it is stopped by its material and bends round its corners.", "Where its west side is.", "Where its north side is.", "Its width, west to east.", "Its depth, north to south.", "What it is made of: how much it stops (at 1.5 m thick: stone 30 dB, wood 14, tapestry 4, ...)." };
            return t[(p - pObstacleBase) % kOF];
        }
        if (p >= pSourceBase && p < pObstacleBase)
        {
            static const char* const t[kSF] = { "Plays this input channel as a sound in the scene. The channels are the track's own: mono is one source, stereo two, 5.1 six, 7.1 eight.", "Where it stands, east-west.", "Where it stands, north-south.", "How high it is (the distance counts it).", "Its level at the reference distance." };
            return t[(p - pSourceBase) % kSF];
        }
        switch (p)
        {
            case pLisX: return "Where you stand, east-west (while the Path is off).";
            case pLisY: return "Where you stand, north-south.";
            case pLisZ: return "Ear height.";
            case pFace: return "Which way you face: 0 is north (up the plan), 90 east.";
            case pFaceMode: return "Fixed: the Facing dial. Walking direction: you look where the path goes. Source 1: you keep looking at the first source.";
            case pPathOn: return "Walks you along the waypoints (the listener moves, the sounds keep their places).";
            case pPathLoop: return "What happens at the last waypoint: stop, start again, or walk back.";
            case pPathCount: return "How many waypoints the path uses (2 to 6).";
            case pPathSync: return "On: the path time is the host's timeline position, so a render gives the same walk every time and scrubbing moves you. Off: it runs by itself when you play.";
            case pPathSpeed: return "Plays the path faster or slower (the timings scale).";
            case pRolloff: return "How fast sounds fade with distance: 1 is real (6 dB per doubling), 0 does not fade, 2 fades twice as fast.";
            case pRefDist: return "The distance at which a source is at its own Level: closer than this it stops getting louder, beyond it the level falls 6 dB per doubling (at Rolloff 1). 3 m by default: raise it for sounds that should carry, lower it for tight game attenuation.";
            case pMaxDist: return "Beyond this distance a source fades out completely.";
            case pDoppler: return "On: moving sources and a moving listener shift the pitch as in life (every delay is real). Off: no pitch shifts, and the travel time is left out, so everything stays in time with the track.";
            case pAir: return "The highs fade with distance.";
            case pEarly: return "The first echoes from the walls of the room you are in.";
            case pReverb: return "The reverb of every room; its level in the room you stand in is physical (it does not fall with distance, the direct sound does).";
            case pWallLoss: return "How much sound goes through walls: 1 is the material's number, 0 lets everything through, 2 doubles the loss.";
            case pEchoOn: return "Echoes from distant surfaces when the sound and you are outdoors: three cliffs, walls or tree lines at the directions and distances below.";
            case pAutoTime: return "The pre-delay and the onset of every room's tail follow the room: the pre-delay is how much later the first echo comes than the direct sound, the onset when the echoes get dense (later in a big room). Timing Scale multiplies them.";
            case pTimeScale: return "Scales the automatic pre-delay and onset (1 is what the room gives).";
            case pSmooth: return "How fast gains, tones and places follow a change (a door moving, a source dragged, you walking): short is quick, long is smooth.";
            case pEarlyOrder: return "How many bounces the early echoes follow in the room you are in (1 to 3).";
            case pScatter: return "How much of each early echo is scattered by a rough wall instead of mirrored: 0 is smooth mirrors, 1 is the material's own roughness, 2 doubles it.";
            case pOutdoor: return "The air outdoors: a faint tail for the open (a courtyard, a canyon, a forest, open air) when the sound and you are outside, also heard through doors from inside. A room or a big object between you and the sound dulls it too.";
            case pOutdoorLevel: return "The level of the outdoor tail.";
            case pEchoRefl: return "How much of the sound each distant surface returns.";
            case pOutput: return "Output level.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            default:
                if (p >= pWayBase && p < pRolloff)
                {
                    static const char* const t[3] = { "A waypoint of the path: east-west.", "A waypoint of the path: north-south.", "When the listener is there, in seconds from the start of the path." };
                    return t[(p - pWayBase) % 3];
                }
                if (p >= pEchoAng && p < pEchoAng + 3) return "Which way this distant surface lies, as a compass direction from the middle of the scene (0 north, 90 east).";
                if (p >= pEchoDist && p < pEchoDist + 3) return "How far away it is; 0 leaves it out.";
                return "";
        }
        (void) s;
    }
}
