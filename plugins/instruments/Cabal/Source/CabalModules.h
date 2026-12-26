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
    constexpr int kEach = 14;
    inline int count (int engine) { return kSourceCount[engine]; }                      // factory presets of a source: they differ (Legion has one per model)
    inline const Preset& source (int engine, int i) { return kSource[engine][i < 0 || i >= count (engine) ? 0 : i]; }      // engine eRelic..eNoise
    // the model a Legion preset plays (its option 1)
    inline int legionModel (int i)
    {
        const std::string_view v (source (eLegion, i).values); constexpr std::string_view key = "l{n}s_opt1=";
        const auto at = v.find (key); return at == std::string_view::npos ? 0 : std::atoi (v.data() + at + key.size());
    }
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
            double x = 0; if (! text::readNumber (v, x)) { x = text::engineByName (v); if (x < 0) { all = false; continue; } }      // not strtof: a host may have set a locale with a decimal comma
            set (found->second, (float) x);
        }
        return all;
    }
    // "x y bend,x y bend,...": what is not three numbers is left out
    template <int N> void points (std::string_view s, Curve<N>& c)
    {
        c = {};
        while (! s.empty() && c.n < N)
        {
            const auto comma = s.find (','); auto item = s.substr (0, comma); s.remove_prefix (comma == std::string_view::npos ? s.size() : comma + 1); double v[3] {}; int n = 0;
            while (! item.empty() && n < 3) { const auto gap = item.find (' '); const auto w = item.substr (0, gap); item.remove_prefix (gap == std::string_view::npos ? item.size() : gap + 1); if (w.empty()) continue; if (! text::readNumber (w, v[n])) break; ++n; }
            if (n == 3) c.p[(size_t) c.n++] = { (float) v[0], (float) v[1], (float) v[2] };
        }
        text::cleanCurve (c);
    }
    // what a source preset changes beside the controls: the layer's drawn amp curve goes, and Flame gets its operator envelopes
    inline void curves (const Preset& m, int layer, State& st)
    {
        st.layerCurve[(size_t) layer] = {};
        std::string_view all (m.curves); if (all.empty()) return;
        for (int op = 0; op < 4; ++op)
        {
            auto& c = st.opEnv[(size_t) layer][(size_t) op]; c = {}; const auto bar = all.find ('|'); const auto one = all.substr (0, bar); all.remove_prefix (bar == std::string_view::npos ? all.size() : bar + 1);
            points (one, c);
        }
    }
}
