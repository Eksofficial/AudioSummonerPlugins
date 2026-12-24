#pragma once
// Cabal, Flight: nine whoosh materials. One of them turns one layer into a sound made for flying past: engine, dials, amp, level and where it goes.
// Plain C++, message thread. A material is a layer line as in CabalPresets.h, read by the same reader; tests/materials_test.cpp measures all nine on a fly-by.
// The path gives the swell, the pitch bend and the air, so each amp only opens, holds and closes. "to effects": past the two filters, which the layers share.
// Everything here belongs to one layer: no matrix row, modulator, filter or effect is touched.
#include "CabalPresets.h"

namespace cnc::materials
{
    struct Material { const char* name; const char* tip; const char* line; };
    inline constexpr int kCount = 9;
    inline const Material kAll[kCount] = {
        { "Air",     "Soft wind, broad and without a note",                 "Legion / Tuned noise, Filter 55, Clock 100, Resonance 0, Drift 9, octave 1, drive 12, level -2.9, amp 0.12 1 100 0.35" },
        { "Deep",    "A dark mass that you feel more than hear",            "Idol, Shape 1 0.2, Level 1 55, Shape 2 1, Level 2 45, Tune 2 0.12, Sub 60, Noise 60, Colour 0, Drift 8, octave -1, level -4.2, amp 0.2 1 100 0.5" },
        { "Cloth",   "A cloak that flaps as it goes by",                    "Idol, Level 1 0, Noise 100, Colour 1.05, level -0.8, amp 0.02 0.068 6 0.12, loop, curve 40" },
        { "Stick",   "A thin rod swung fast: a narrow whistle in the air",  "Legion / Tuned noise, Filter 50, Clock 100, Resonance 35, Drift 14, octave 3, level -9.6, amp 0.05 1 100 0.12" },
        { "Blade",   "A steel edge: bright metal hiss and ring",            "Legion / Cymbal, Colour 10, Tone 82, Spread 10, Blend 25, Drift 5, octave 1, level -1, amp 0.06 1 100 0.3" },
        { "Fly-by",  "An engine with a note, so you hear the pitch fall",   "Idol, Shape 1 2, Level 1 80, Shape 2 3, Level 2 60, Tune 2 0.14, Width 2 30, Sub 45, Noise 12, Colour 1, Drift 7, octave -1, drive 5, level -5.1, amp 0.1 1 100 0.3" },
        { "Fire",    "A torch: a roar that crackles",                       "Legion / Sparks, Scatter 100, Density 92, Filter 100, Blend 80, Drift 6, drive 24, voices 3, detune 60, blend 100, level 3.4, amp 0.1 1 100 0.5" },
        { "Shimmer", "High glass and light, slowly beating",                "Flame / Algorithm 10, Level 1 80, Level 2 70, Level 3 55, Level 4 40, Ratio 1 2, Ratio 2 3.01, Ratio 3 5.02, Ratio 4 8.05, Drift 8, Key damp 0, octave 2, voices 4, detune 14, level -7.2, amp 0.25 1 100 0.7" },
        { "Tech",    "A digital buzz, chopped fast",       "Codex / Binary Words, Frame 30, Jitter 12, Sync 3, Fold 30, High cut 9000, octave -1, level -2, amp 0.004 0.055 20 0.15, loop" },
    };

    struct Set { std::array<float, kLayerP> host {}; std::array<float, kLayerS> soft {}; std::vector<std::string> errors; };
    inline Set read (const Material& m)
    {
        factory::Preset p; std::string t = std::string (m.name) + "\n-\n-\nlayer M: " + m.line; for (char c = 'a'; c < 'i'; ++c) t += std::string ("\nmacro ") + c + ": M.level by 1";      // the reader wants eight macros; they are thrown away
        factory::Reader (p, 0, t.c_str()); Set s; s.errors = p.errors; for (int i = 0; i < kLayerP; ++i) s.host[(size_t) i] = p.host[(size_t) layerP (0, i)]; for (int i = 0; i < kLayerS; ++i) s.soft[(size_t) i] = p.st.get (layerS (0, i)); s.soft[sToF1] = s.soft[sToF2] = s.soft[sToDir] = 0; s.soft[sToFx] = 1; return s;
    }
    inline const Set& sound (int m) { static const std::array<Set, kCount> all = [] { std::array<Set, kCount> a; for (int i = 0; i < kCount; ++i) a[(size_t) i] = read (kAll[i]); return a; }(); return all[(size_t) m]; }

    // Puts material m on layer l. host (control, value) sets a host parameter. Left as they are: solo, the place in the room and which notes the layer takes.
    template <class Host> void put (int m, int l, State& st, Host&& host)
    {
        const auto& s = sound (m); for (int i = 0; i < sAzimuth; ++i) st.set (layerS (l, i), s.soft[(size_t) i]); st.opEnv[(size_t) l] = {}; st.layerCurve[(size_t) l] = {};
        for (int i = 0; i < kLayerP; ++i) if (i != lSolo) host (layerP (l, i), s.host[(size_t) i]);
    }

    // The layer a material goes to: `want` when it flies, else the first that flies, else `want`, which then has to start flying.
    template <class Used> int target (const State& st, int want, Used&& used) { auto flies = [&] (int l) { return ((st.flight.layers >> l) & 1) != 0 && used (l); }; if (flies (want)) return want; for (int l = 0; l < kLayers; ++l) if (flies (l)) return l; return want; }
}
