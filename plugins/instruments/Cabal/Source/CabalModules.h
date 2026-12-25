#pragma once
// Cabal: loading a preset of one source into a layer, or of one effect (the data: CabalModuleData.h, how: docs/cabal/modules/SPEC.md). Plain C++.
// A source preset is complete for the layer's sound (engine, dials, amp envelope, tuning, unison) and leaves level, pan, routing, delay, ties,
// matrix rows and the layer's own recording alone. An effect preset switches the effect on and leaves its lane, order and bypass alone.
#include "CabalModuleData.h"
#include "CabalStateText.h"
#include <cstdlib>
#include <string>

namespace cnc::modules
{
    constexpr int kEach = 10;
    inline const Preset& source (int engine, int i) { return kSource[engine][i]; }      // engine eRelic..eLegion
    inline const Preset& effect (int fx, int i) { return kEffect[fx][i]; }             // fx xDrive..xReverb

    // set (control, value) for every control of the preset, in stored units. layer 0..7 (effects ignore it). false: an id that is not known
    template <class Set> bool values (const Preset& m, int layer, Set&& set)
    {
        bool all = true;
        for (std::string_view s (m.values); ! s.empty();)
        {
            const auto end = s.find (';'); const auto item = s.substr (0, end); s.remove_prefix (end == std::string_view::npos ? s.size() : end + 1);
            const auto eq = item.find ('='); if (eq == std::string_view::npos) continue;
            std::string id (item.substr (0, eq)); if (const auto n = id.find ("{n}"); n != std::string::npos) id.replace (n, 3, std::to_string (layer + 1));
            const std::string v (item.substr (eq + 1)); const auto found = text::ids().find (id); if (found == text::ids().end()) { all = false; continue; }
            char* rest = nullptr; float x = std::strtof (v.c_str(), &rest); if (rest == v.c_str()) x = (float) text::engineByName (v);
            set (found->second, x);
        }
        return all;
    }
    // what a source preset changes beside the controls: the layer's drawn amp curve goes, and Flame gets its operator envelopes
    inline void curves (const Preset& m, int layer, State& st)
    {
        st.layerCurve[(size_t) layer] = {};
        std::string_view all (m.curves); if (all.empty()) return;
        for (int op = 0; op < 4; ++op)
        {
            auto& c = st.opEnv[(size_t) layer][(size_t) op]; c = {}; const auto bar = all.find ('|'); std::string one (all.substr (0, bar)); all.remove_prefix (bar == std::string_view::npos ? all.size() : bar + 1);
            const char* p = one.c_str();
            while (*p != 0 && c.n < 8) { char* e = nullptr; auto& q = c.p[(size_t) c.n]; q.x = std::strtof (p, &e); p = e; q.y = std::strtof (p, &e); p = e; q.bend = std::strtof (p, &e); p = e; ++c.n; while (*p == ',' || *p == ' ') ++p; }
        }
    }
}
