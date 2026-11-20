#pragma once

// Rift parameter table and presets.
//
// Eight bands, each with a Width (100 % = as it is, 0 % = mono, 200 % = the side twice as loud), drawn as a curve across the spectrum.
// Then Span (scales the whole curve), Conjure (width from a mono sound), Anchor (keeps the middle still), the Ward (mono safety),
// Output and Ceiling.

#include "SkParams.h"
#include <string>
#include <vector>

namespace rft
{
    constexpr int kBands = 8;
    enum Param { pW0 = 0, pSpan = kBands, pConjure, pAnchor, pWard, pWardDb, pOutput, pCeiling, pMatch, pMono, kNumParams };

    inline const char* const kBandNames[kBands] = { "100", "200", "400", "800", "1.6k", "3.2k", "6.4k", "12k" };
    // the seven crossovers between the eight bands (Hz)
    inline constexpr float kCross[kBands - 1] = { 150.0f, 300.0f, 600.0f, 1200.0f, 2400.0f, 4800.0f, 9600.0f };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont ("w0", "Width 100",  0.0f, 300.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("w1", "Width 200",  0.0f, 300.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("w2", "Width 400",  0.0f, 300.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("w3", "Width 800",  0.0f, 300.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("w4", "Width 1.6k", 0.0f, 300.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("w5", "Width 3.2k", 0.0f, 300.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("w6", "Width 6.4k", 0.0f, 300.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("w7", "Width 12k",  0.0f, 300.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("span",    "Span",     0.0f, 200.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("conjure", "Conjure",  0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("anchor",  "Anchor",   0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::toggle ("ward",    "Ward",     true),
        sk::cont   ("wardDb",  "Ward Limit", 0.5f, 12.0f, 0.1f, 3.0f, 1, "dB"),
        sk::cont   ("output",  "Output",   -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling", "Ceiling",  -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::toggle ("match",   "Match Level", true),
        sk::toggle ("mono",    "Mono Check", false),
    };

    using Vals = std::vector<std::pair<int, float>>;
    inline void curve (Vals& v, std::initializer_list<float> w) { int i = 0; for (float x : w) v.push_back ({ pW0 + i++, x }); }

    inline std::vector<sk::Preset> makePresets()
    {
        std::vector<sk::Preset> ps;
        auto add = [&] (const char* name, auto build) { Vals v; build (v); ps.push_back ({ name, v }); };

        add ("Rift", [] (Vals&) {});
        add ("Gentle Wide",       [] (Vals& v) { curve (v, { 0, 40, 90, 110, 125, 140, 150, 150 }); });
        add ("Wide Top",          [] (Vals& v) { curve (v, { 0, 0, 80, 100, 130, 170, 200, 220 }); });
        add ("Big Mix Bus",       [] (Vals& v) { curve (v, { 0, 60, 100, 115, 125, 135, 140, 140 }); });
        add ("Mono Bass, Wide Air", [] (Vals& v) { curve (v, { 0, 0, 50, 100, 140, 180, 220, 250 }); });
        add ("Narrow It",         [] (Vals& v) { curve (v, { 0, 30, 50, 60, 60, 60, 60, 60 }); });
        add ("Mono",              [] (Vals& v) { curve (v, { 0, 0, 0, 0, 0, 0, 0, 0 }); });
        add ("Ambience Spread",   [] (Vals& v) { curve (v, { 0, 60, 120, 150, 170, 190, 200, 200 }); v.push_back ({ pAnchor, 60 }); });
        add ("Dialogue Anchor",   [] (Vals& v) { curve (v, { 0, 40, 100, 130, 140, 150, 160, 160 }); v.push_back ({ pAnchor, 90 }); });
        add ("Conjure Gently",    [] (Vals& v) { v.push_back ({ pConjure, 40 }); });
        add ("Conjure Wide",      [] (Vals& v) { curve (v, { 0, 50, 100, 120, 140, 160, 170, 170 }); v.push_back ({ pConjure, 75 }); });
        add ("Conjure Mono Ambience", [] (Vals& v) { v.push_back ({ pConjure, 100 }); v.push_back ({ pWardDb, 2.0f }); });
        add ("Hollow Sides",      [] (Vals& v) { curve (v, { 0, 0, 160, 120, 60, 40, 60, 100 }); });
        add ("Mid Focus",         [] (Vals& v) { curve (v, { 0, 20, 40, 40, 40, 70, 110, 140 }); v.push_back ({ pAnchor, 100 }); });
        add ("Extra Wide, Warded", [] (Vals& v) { curve (v, { 0, 60, 140, 190, 230, 260, 280, 300 }); v.push_back ({ pWardDb, 2.0f }); });
        return ps;
    }

    inline const std::vector<sk::Preset>& presets() { static const std::vector<sk::Preset> p = makePresets(); return p; }

    inline const char* help (int p)
    {
        if (p >= pW0 && p < pW0 + kBands)
        {
            static thread_local std::string s;
            s = std::string ("How wide the ") + kBandNames[p] + " Hz band is. 100 % leaves it as it is, 0 % makes it mono, 200 % doubles its side. Drag the dots on the rift to draw the curve: keep the bass narrow and let the highs open.";
            return s.c_str();
        }
        switch (p)
        {
            case pSpan: return "Scales the whole curve at once: 100 % is the curve as drawn, 0 % is no change at all (everything at 100 %), 200 % pushes every band twice as far from 100 %.";
            case pConjure: return "Makes width out of a sound that has little. It engages on a mono or nearly mono input (a lone voice, a mono ambience): a decorrelated copy of the middle (all-pass smear, a slow seeded drift, nothing under 250 Hz) is added to the sides; the mono sum stays exactly as it was. A sound that is already wide is left alone, so on a wide stereo file it does nothing.";
            case pAnchor: return "Keeps the middle still. The more the sound is centred right now (dialogue, a lead, a kick), the less the curve is allowed to move it; the wide parts around it still open fully.";
            case pWard: return "Mono safety. The widening may cost the mono fold-down at most the Ward Limit on top of what the sound already lost; beyond that it is held back. It only ever holds back the widening, it never narrows what arrived. It does nothing until you widen far enough to need it.";
            case pWardDb: return "How much more the mono fold-down may lose (in dB below the stereo power) because of the widening, on top of what the sound already had. 3 dB is a safe default; lower is stricter.";
            case pOutput: return "Output level.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            case pMatch: return "Keeps the output as loud as the input while you widen, so you judge the width and not the loudness (and not the extra brightness that comes with more side signal). It turns the whole signal down a little as the width grows.";
            case pMono: return "Plays the sound as a mono speaker would: left and right added. Use it to hear what the widening costs. Presets never touch it.";
            default: return "";
        }
    }
}
