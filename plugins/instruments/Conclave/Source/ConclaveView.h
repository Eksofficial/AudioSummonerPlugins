#pragma once
// Conclave: the one snapshot the window draws from. The engine fills it; the window never computes a value of its own.
#include "ConclaveSpirit.h"
#include "ConclaveParams.h"
namespace cnc
{
    struct View
    {
        std::array<SpiritView, kLayers> spirit {};      // newest note
        std::array<float, kLayers> layerLevel {}, padGain {};
        std::array<std::array<float, 96>, kLayers> layerWave {};
        float padX = 0, padY = 0, padPhase = 0;
        struct TieV { float drive = 0, flow = 0; std::uint32_t hits = 0; bool loop = false; }; std::array<TieV, kTies> tie {};   // drive: source level 0..1; flow: a running phase
        std::array<std::array<float, 256>, 3> tieWave {}; int tieShown = 0;   // source, drive, result of tieShown
        // the room: where each layer is heard from now (degrees, 0 in front, right is plus; metres), the Input after them, and the peak of every speaker (L R C LFE Ls Rs Lsr Rsr)
        struct Spot { float angle = 0, distance = 2, width = 30, level = 0; }; std::array<Spot, kLayers + 1> spot {}; std::array<float, 8> speaker {}; int outputs = 2;
        // the flight: progress 0..1 of the whole run (-1 = not started), its length and the main path's hit in s; x, y, speed: the main path now (metres, m/s); each moving layer's own
        struct FlightV { bool on = false; float progress = -1, seconds = 0, hit = 0, x = 0, y = 0, speed = 0; struct L { bool moving = false; float x = 0, y = 0, speed = 0, level = 0; }; std::array<L, kLayers> layer {}; } flight {};
        float inputLevel = 0, inputRaw = 0; std::array<float, 96> inputWave {};       // Raw: as the trigger hears it, before its level
        std::array<int, kLayers> order {};
        std::array<float, kSources> mod {};             // newest note, -1..1
        std::array<float, kRows> rowOut {};             // what each row adds now, -1..1
        std::array<float, kNumControls> live {};        // normalised offset from the set value, per control
        struct Cursor { float x = 0, y = 0; }; std::array<std::array<Cursor, 8>, 4> env {}; std::array<std::array<Cursor, 8>, 6> lfo {}; int cursors = 0;
        std::array<std::array<float, 128>, 2> filterCurve {}; std::array<float, 128> spectrum {};   // dB, 20 Hz to 20 kHz log
        std::array<int, 2> seqStep { -1, -1 }; int arpStep = -1, arpPattern = 0, chainPos = 0, heldCount = 0; float stutPos = -1; std::array<std::int8_t, 16> held {};
        std::array<std::uint8_t, 128> keyLit {};        // 0 = up, else 1 + the layer that plays it
        std::array<float, kFx> fxLevel {}; std::array<std::array<float, 256>, kFx> fxA {}, fxB {}; std::array<float, kFx> fxPos {};   // meaning per effect: docs/CONCLAVE.md
        float cpu = 0; int voices = 0; std::uint32_t frame = 0;
    };
}
