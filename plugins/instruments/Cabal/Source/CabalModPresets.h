#pragma once
// Cabal: MODULATION presets, apart from the sound's presets (how: docs/cabal/modulation/SPEC.md). Plain C++.
// Loading one replaces the modulators (LFO 1-6, ENV 2-4, Random 1-2, Steps 1-2, Plant) and the matrix rows, and leaves the sound alone:
// engines, dials, amp envelope, filters, effects, ties, players. Rows driven by macros, the gesture and the flight stay, so those still work.
// apply() loads one; capture() writes the current modulation as the same four strings, for the player's own.
#include "CabalModPresetData.h"
#include "CabalStateText.h"
#include "CabalMod.h"
#include <string>
#include <vector>

namespace cnc::modpresets
{
    // each engine's dial for "timbre" and for "movement" (0 = the first): Relic ... Noise
    constexpr int kTone[kEngines] = { 0,  0, 0, 6, 0, 8, 0, 4, 0, 0, 0, 3, 0 };     // Position, Frame, Position, Place, Place, Damping, Vowel, Depth, Shape 1, Start, model 1, Tube, Colour
    constexpr int kMove[kEngines] = { 4,  6, 1, 4, 1, 1, 1, 5, 6, 9, 1, 1, 7 };     // Formant, Bend, Spray, Damping, Force, Vibrato, Throat, Feedback, Width 1, Grit, model 2, Closeness, Tone

    inline const char* const kSourceName[kSources] = { "none", "vel", "key", "press", "slide", "wheel", "env1", "env2", "env3", "env4", "lfo1", "lfo2", "lfo3", "lfo4", "lfo5", "lfo6",
        "rnd1", "rnd2", "seq1", "seq2", "l1", "l2", "l3", "l4", "l5", "l6", "l7", "l8", "mac1", "mac2", "mac3", "mac4", "mac5", "mac6", "mac7", "mac8", "g1", "g2", "g3", "g4",
        "ang", "dist", "spd", "near", "plant1", "plant2", "plant3", "plant4" };
    static_assert (mPlant4 + 1 == kSources, "a new modulation source needs a name here");
    inline int sourceByName (std::string_view s) { for (int i = 1; i < kSources; ++i) if (s == kSourceName[i]) return i; return -1; }

    // the controls a modulation preset owns: all of them are set on load
    inline const std::vector<int>& owned()
    {
        static const auto v = []
        {
            std::vector<int> o;
            for (int e = 1; e <= 3; ++e) { for (int p = 0; p < kEnvP; ++p) o.push_back (envP (e, p)); o.push_back (envS (e, 0)); o.push_back (envS (e, 1)); }
            for (int n = 0; n < 6; ++n) { o.push_back (lfoP (n, oRate)); o.push_back (lfoP (n, oDepth)); for (int s = 0; s < kLfoS; ++s) o.push_back (lfoS (n, s)); }
            for (int n = 0; n < 2; ++n) { for (int s = 0; s < kRndS; ++s) o.push_back (rndS (n, s)); for (int s = 0; s < kSeqS; ++s) o.push_back (seqS (n, s)); }
            for (int g : { (int) uPlantRate, (int) uPlantSense, (int) uPlantSmooth, (int) uPlantSeed }) o.push_back (glob (g));
            o.push_back (pModAmount);
            return o;
        }();
        return v;
    }
    // a row the preset must not take away: it belongs to a macro knob, the gesture or the flight
    inline bool keeps (const Row& r) { return r.used() && ! md::scaled (r); }

    struct Result { int rows = 0, dropped = 0, unknown = 0; };          // dropped: the matrix was full. unknown: a name this build does not know

    namespace detail
    {
        inline std::string_view cut (std::string_view& s, char at) { const auto k = s.find (at); auto r = s.substr (0, k); s.remove_prefix (k == std::string_view::npos ? s.size() : k + 1); return r; }
        template <int N> void points (std::string_view s, Curve<N>& c)
        {
            c = {};
            while (! s.empty() && c.n < N) { auto item = cut (s, ','); double v[3] {}; int n = 0; while (! item.empty() && n < 3) { const auto w = cut (item, ' '); if (w.empty()) continue; if (! text::readNumber (w, v[n])) break; ++n; } if (n == 3) c.p[(size_t) c.n++] = { (float) v[0], (float) v[1], (float) v[2] }; }
            text::cleanCurve (c);
        }
        template <int N> std::string write (const Curve<N>& c)
        {
            std::string o; for (int i = 0; i < c.n && i < N; ++i) { const auto& q = c.p[(size_t) i]; if (i) o += ','; o += text::writeNumber (q.x) + " " + text::writeNumber (q.y) + " " + text::writeNumber (q.bend); } return o;
        }
    }

    // st is changed in place; set (control, value) is called for every host and soft control the preset changes, the row amounts included,
    // and must put a soft control into st (the rows look at the engines and at Steps "Both ways").
    template <class Set> Result apply (const Preset& m, State& st, Set&& set)
    {
        Result res;
        for (const int c : owned()) set (c, control (c).def);
        for (std::string_view s (m.values); ! s.empty();)
        {
            auto item = detail::cut (s, ';'); if (item.empty()) continue; const auto id = detail::cut (item, '=');
            const auto found = text::ids().find (id); double x = 0; if (found == text::ids().end() || ! text::readNumber (item, x)) { ++res.unknown; continue; }
            set (found->second, text::cleanValue (found->second, (float) x));
        }
        const State blank {};
        for (int e = 1; e <= 3; ++e) st.env[(size_t) e] = {};           // env[0] belongs to the amp envelopes and stays
        st.lfo = blank.lfo; st.seq = blank.seq;
        for (std::string_view s (m.steps); ! s.empty();)
        {
            auto item = detail::cut (s, ';'); if (item.empty()) continue; const auto which = detail::cut (item, ':'); const int q = which == "1" ? 0 : which == "2" ? 1 : -1; if (q < 0) { ++res.unknown; continue; }
            for (int i = 0; i < 64 && ! item.empty(); ++i)
            {
                auto one = detail::cut (item, ','); SeqStep step; double v = 0;
                auto f = detail::cut (one, ' '); if (text::readNumber (f, v)) step.value = (float) v;
                if (! one.empty() && text::readNumber (detail::cut (one, ' '), v)) step.chance = (float) v;
                if (! one.empty() && text::readNumber (detail::cut (one, ' '), v)) step.length = (float) v;
                if (! one.empty()) step.slide = one == "1";
                st.seq[(size_t) q][(size_t) i] = step;
            }
        }
        for (std::string_view s (m.curves); ! s.empty();)
        {
            auto item = detail::cut (s, ';'); if (item.empty()) continue; const auto id = detail::cut (item, ':');
            if (id.size() == 4 && id.substr (0, 3) == "lfo" && id[3] >= '1' && id[3] <= '6') detail::points (item, st.lfo[(size_t) (id[3] - '1')]);
            else if (id.size() == 4 && id.substr (0, 3) == "env" && id[3] >= '2' && id[3] <= '4') detail::points (item, st.env[(size_t) (id[3] - '1')]);
            else ++res.unknown;
        }

        for (int i = 0; i < kRows; ++i) if (! keeps (st.row[(size_t) i])) { st.row[(size_t) i] = Row {}; set (pRows + i, 0.0f); }
        int next = 0;
        auto place = [&] (std::string_view spec, int layer)
        {
            std::string one (spec); const int engine = layer < 0 ? -1 : (int) std::lround (st.get (layerS (layer, sEngine)));
            if (layer >= 0)
            {
                auto put = [&one] (const char* what, const std::string& with) { for (auto k = one.find (what); k != std::string::npos; k = one.find (what)) one.replace (k, std::string_view (what).size(), with); };
                auto dial = [] (int d) { return std::string (d < 9 ? "_d0" : "_d") + std::to_string (d + 1); };
                put ("{n}_tone", "{n}" + dial (kTone[engine])); put ("{n}_move", "{n}" + dial (kMove[engine])); put ("{n}", std::to_string (layer + 1));
            }
            std::string_view s (one); auto head = detail::cut (s, ' '); const auto from = detail::cut (head, '>'); const auto to = detail::cut (head, '=');
            Row r; const int source = sourceByName (from); const auto found = text::ids().find (to); double amount = 0;
            if (source < 0 || found == text::ids().end() || ! routable (found->second) || ! text::readNumber (head, amount)) { ++res.unknown; return; }
            r.source = (std::int16_t) source; r.dest = (std::int16_t) found->second; r.on = true; r.both = false;
            if (r.dest < pFilters ? r.dest % kLayerP < kDials : (r.dest >= sLayers && r.dest < sFilters && (r.dest - sLayers) % kLayerS >= sOpt && (r.dest - sLayers) % kLayerS < sOpt + kOpts)) r.engine = (std::int8_t) engine;
            while (! s.empty())
            {
                auto flag = detail::cut (s, ' '); if (flag.empty()) continue;
                if (flag == "both") { r.both = true; continue; } if (flag == "shared") { r.shared = true; continue; } if (flag == "off") { r.on = false; continue; }
                const auto key = detail::cut (flag, '='); double v = 0;
                if (key == "via") { const int via = sourceByName (flag); if (via < 0) ++res.unknown; else r.via = (std::int16_t) via; continue; }
                if (key == "curve" || key == "vcurve") { std::string p (flag); for (auto& c : p) c = c == '_' ? ' ' : c; detail::points (p, key == "curve" ? r.curve : r.viaCurve); if (key == "curve") r.drawn = true; continue; }
                if (! text::readNumber (flag, v)) { ++res.unknown; continue; }
                if (key == "viadepth") r.viaDepth = (float) v; else if (key == "rise") r.rise = (float) v; else if (key == "fall") r.fall = (float) v; else if (key == "low") r.low = (float) v;
                else if (key == "high") r.high = (float) v; else if (key == "offset") r.offset = (float) v; else if (key == "bend") r.bend = (float) v; else ++res.unknown;
            }
            while (next < kRows && st.row[(size_t) next].used()) ++next;
            if (next >= kRows) { ++res.dropped; return; }
            st.row[(size_t) next] = r; set (pRows + next, text::cleanValue (pRows + next, (float) amount)); ++res.rows;
        };
        std::vector<std::string_view> perLayer;
        for (std::string_view s (m.rows); ! s.empty();) { const auto item = detail::cut (s, ';'); if (item.empty()) continue; if (item.find ("{n}") != std::string_view::npos) perLayer.push_back (item); else place (item, -1); }
        for (int l = 0; l < kLayers; ++l) if ((int) std::lround (st.get (layerS (l, sEngine))) < kEngines) for (const auto item : perLayer) place (item, l);
        return res;
    }

    // ---- the player's own
    struct Saved { std::string values, rows, steps, curves; Preset preset (const char* name, const char* about) const { return { "Yours", name, about, values.c_str(), rows.c_str(), steps.c_str(), curves.c_str() }; } };

    // value (control): the current value of any control, host or soft
    template <class Get> Saved capture (const State& st, Get&& value)
    {
        Saved o;
        for (const int c : owned()) { const float v = text::cleanValue (c, value (c)); if (v != control (c).def) o.values += std::string (control (c).id) + "=" + text::writeNumber (v) + ";"; }
        if (value (filterS (0, gOn)) > 0.5f) o.values += "f1s_on=1;";
        const State blank {};
        for (int q = 0; q < 2; ++q)
        {
            int n = 64; while (n > 0) { const auto &a = st.seq[(size_t) q][(size_t) n - 1], &b = blank.seq[0][0]; if (a.value != b.value || a.chance != b.chance || a.length != b.length || a.slide != b.slide) break; --n; }
            if (n == 0) continue; o.steps += std::to_string (q + 1) + ":";
            for (int i = 0; i < n; ++i) { const auto& a = st.seq[(size_t) q][(size_t) i]; if (i) o.steps += ','; o.steps += text::writeNumber (a.value); if (a.chance != 100 || a.length != 100 || a.slide) o.steps += " " + text::writeNumber (a.chance) + " " + text::writeNumber (a.length) + (a.slide ? " 1" : " 0"); }
            o.steps += ';';
        }
        for (int n = 0; n < 6; ++n) if (st.lfo[(size_t) n].n > 0) o.curves += "lfo" + std::to_string (n + 1) + ":" + detail::write (st.lfo[(size_t) n]) + ";";
        for (int e = 1; e <= 3; ++e) if (st.env[(size_t) e].n > 0) o.curves += "env" + std::to_string (e + 1) + ":" + detail::write (st.env[(size_t) e]) + ";";

        std::vector<int> sounding; for (int l = 0; l < kLayers; ++l) if ((int) std::lround (value (layerS (l, sEngine))) < kEngines) sounding.push_back (l);
        // one row as text, and the same with its layer written as {n}
        auto words = [&] (int i, int& layer)
        {
            const Row& r = st.row[(size_t) i]; layer = -1; std::string to = control (r.dest).id;
            if ((r.dest < pFilters) || (r.dest >= sLayers && r.dest < sFilters))
            {
                layer = r.dest < pFilters ? r.dest / kLayerP : (r.dest - sLayers) / kLayerS; const std::string head = "l" + std::to_string (layer + 1);
                to = "l{n}" + to.substr (head.size());
                const int e = (int) std::lround (value (layerS (layer, sEngine)));
                if (e < kEngines && r.dest < pFilters && r.dest % kLayerP == kTone[e]) to = "l{n}_tone"; else if (e < kEngines && r.dest < pFilters && r.dest % kLayerP == kMove[e]) to = "l{n}_move";
            }
            std::string s = std::string (kSourceName[r.source]) + ">" + to + "=" + text::writeNumber (value (pRows + i));
            if (r.both) s += " both"; if (r.shared) s += " shared"; if (! r.on) s += " off";
            if (r.via > 0) s += " via=" + std::string (kSourceName[r.via]);
            const std::pair<const char*, std::pair<float, float>> nums[] = { { "viadepth", { r.viaDepth, 100.0f } }, { "rise", { r.rise, 0.0f } }, { "fall", { r.fall, 0.0f } }, { "low", { r.low, 0.0f } }, { "high", { r.high, 100.0f } }, { "offset", { r.offset, 0.0f } }, { "bend", { r.bend, 0.0f } } };
            for (const auto& [key, v] : nums) if (v.first != v.second) s += std::string (" ") + key + "=" + text::writeNumber (v.first);
            auto curve = [&] (const char* key, const Curve<16>& c) { if (c.n <= 0) return; auto p = detail::write (c); for (auto& ch : p) ch = ch == ' ' ? '_' : ch; s += std::string (" ") + key + "=" + p; };
            if (r.drawn) curve ("curve", r.curve); curve ("vcurve", r.viaCurve);
            return s;
        };
        std::vector<std::pair<std::string, int>> rows;
        for (int i = 0; i < kRows; ++i) if (const auto& r = st.row[(size_t) i]; r.used() && ! keeps (r)) { int l = -1; auto s = words (i, l); rows.push_back ({ std::move (s), l }); }
        std::vector<bool> done (rows.size(), false);
        for (size_t i = 0; i < rows.size(); ++i)
        {
            if (done[i]) continue; const auto& [s, layer] = rows[i];
            if (layer < 0) { o.rows += s + ";"; continue; }
            std::vector<size_t> same; for (const int l : sounding) for (size_t j = 0; j < rows.size(); ++j) if (! done[j] && rows[j].second == l && rows[j].first == s) { same.push_back (j); break; }
            if (! sounding.empty() && same.size() == sounding.size()) { for (const auto j : same) done[j] = true; o.rows += s + ";"; }         // on every sounding layer: it follows the sound
            else { std::string one = s; for (auto k = one.find ("{n}"); k != std::string::npos; k = one.find ("{n}")) one.replace (k, 3, std::to_string (layer + 1));
                   const int e = (int) std::lround (value (layerS (layer, sEngine))); auto dial = [] (int d) { return std::string (d < 9 ? "_d0" : "_d") + std::to_string (d + 1); };
                   if (e < kEngines) { if (const auto k = one.find ("_tone"); k != std::string::npos) one.replace (k, 5, dial (kTone[e])); if (const auto k = one.find ("_move"); k != std::string::npos) one.replace (k, 5, dial (kMove[e])); }
                   o.rows += one + ";"; }
        }
        return o;
    }
}
