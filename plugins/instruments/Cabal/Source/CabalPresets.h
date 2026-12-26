#pragma once
// Cabal: the factory presets as text, and the reader that turns one into dials and a State. Plain C++, no JUCE, message thread.
// Everything is called by its name. A word the reader does not know, or a number out of range, is an error (Preset::errors), and tests/presets_test.cpp fails on it.
//
// The presets are in CabalPresets<Kind>.h, one list per kind, one string per preset:
//
//   Vault Door                                                 its name
//   A steel slab dropped home. Try low keys and Weight.        what it is and what to try, one line
//   metal, heavy, door                                         tags
//   main 6 3.5                                                 Main in dB, and Effects output where Main alone does not do; presets_test -calibrate writes both
//   layer Slab: Iron / Plate / Armour / Hammer, Hardness 70, Decay 2, mix -4, level 1.3, amp 0 1.2 0 1.2, to f1 f2
//                                                              mix: how loud the layer should be against the others; presets_test -balance finds the level that does it. The engine ignores it
//   layer Sub: Legion / Bass drum, Decay 60, octave -2, to effects, mute          (a muted layer still drives its ties)
//   layer Clock: Idol, amp 0 0.15 0 0.02, loop, mute         strikes another layer again and again. An engine that dies away starts with the note even when its amp is delayed: for a late hit
//                                                              strike it from a muted layer with a delay (Cue: Idol, delay 0.5, amp 0 0.02 0 0.02, mute; tie Cue > Slab strike 100, own 0)
//   tie Latch > Slab strike 70, threshold -40, own 0           one per line; kinds: strike excite vocode fm ring duck. "own" has the kind's own default, and its name in the window: dry, floor, unvoiced. In a vocode the first layer is the carrier, the second the mouth
//   filter 1: State low to high, cutoff 900, reso 10, character 20          a filter without a line is off
//   filter 2: Vowel Ah to Oh, cutoff 600, mix 50               a filter's name is written without its comma
//   fx Reverb: Cave, size 60, decay 4, mix 30                  an effect without a line is off. fx EQ: Bell 300 4 1.2, High shelf 6000 -3 0.7 (up to eight bands: Hz, dB, Q)
//   env 2: attack 0.01, decay 0.4, sustain 0                   env 2: draw 0:0 0.2:1 1:0 (x:y or x:y:bend, over attack + hold + decay). env 1 draws the amp of every layer
//   lfo 1: Sine, rate 5, rise 0.3       random 1: rate 8, smooth 40       steps 1: rate 1/16, count 4, values 1 0 0.5 0.2
//   gesture 1.6: once, key C3, pitch 0:0 0.2:-12 1:-24, level 0:0 0.1:1 1:0, lane 1 0:0 1:1         once, loop or hold; pitch in semitones; also: exact (tails end with it), no keys
//   route env 2 > Slab.Size to 4                               the dial gets there when the source is at its top; without "to" the number is the matrix's own per cent
//   route lfo 1 > f1.cutoff 20, both, via wheel                also: rise 0.1, fall 0.1, low, high, offset, depth, bend, shared
//   macro Weight: Sub.level by 6, Latch>Slab.amount to 90, Reverb.mix 20       eight of them, in order; "by" adds, here 6 dB
//   set glide 0.1, play Mono, filter routing Parallel          any other control, by its full name in CabalTable.h
//   hold 2                                                     only for the tests: how long the key is held when there is no gesture
//
// Engine dials are written with a capital as in the window, everything else small. A gesture's pitch reaches a layer times its key follow: 0 leaves it alone, 200 doubles it.
// Semitone moves in steps; for a smooth move of one layer use Fine, or a dial such as Iron's Size, Strings' Size or Idol's Tune.
#include "CabalStateText.h"
#include "CabalEngines.h"
#include "CabalTies.h"
#include "CabalFilters.h"

namespace cnc::factory
{
    // GRIMOIRE's types, in its order (PageGrimoire.cpp)
    inline const char* const kKind[] = { "Impacts", "Whooshes", "Creatures", "Machines", "Weapons", "Magic", "Ambiences", "Interface", "Risers and falls", "Textures", "Drones", "Pads", "Basses", "Keys and plucks" };
    constexpr int kKinds = 14;

    struct Preset { std::string name, about; int kind = -1; std::array<float, kNumParams> host {}; State st; float hold = 1; std::vector<std::string> errors; };

    class Reader
    {
        using Sv = std::string_view; using Words = std::vector<Sv>;
        Preset& p; std::vector<std::string> layers; int rows = 0, ties = 0, macros = 0, bands = 0; Sv line;
        struct Move { int source, dest; std::string text; bool macro; }; std::vector<Move> moves;      // read last: "to" needs the dial as the preset leaves it

    public:
        Reader (Preset& x, int kind, const char* text) : p (x)
        {
            p.kind = kind; for (int c = 0; c < kNumParams; ++c) p.host[(size_t) c] = control (c).def;
            for (int l = 0; l < kLayers; ++l) set (layerS (l, sEngine), eEmpty);
            set (filterS (0, gOn), 0); set (glob (uSubFilter), 1); set (glob (uMonoLow), 1); p.st.presetType = (std::int8_t) kind;
            int n = 0; for (Sv all (text); ! all.empty();)
            {
                const auto e = all.find ('\n'); line = trim (all.substr (0, e)); all = e == Sv::npos ? Sv() : all.substr (e + 1); if (line.empty()) continue;
                if (n == 0) p.name = line; else if (n == 1) p.about = line; else if (n == 2) { if (line.size() > 95) bad ("tags too long"); text::setWords (p.st.tags, line); } else statement(); ++n;
            }
            for (const auto& m : moves) { line = m.text; move (m); }
            if (macros != 8) { line = p.name; bad ("needs eight macros, has " + std::to_string (macros)); }
        }

    private:
        // ---- words
        static Sv trim (Sv s) { while (! s.empty() && (unsigned char) s.front() <= ' ') s.remove_prefix (1); while (! s.empty() && (unsigned char) s.back() <= ' ') s.remove_suffix (1); return s; }
        static Words split (Sv s, char by) { Words o; for (;;) { const auto e = s.find (by); const auto w = trim (s.substr (0, e)); if (! w.empty()) o.push_back (w); if (e == Sv::npos) return o; s.remove_prefix (e + 1); } }
        static bool same (Sv a, Sv b) { return a.size() == b.size() && std::equal (a.begin(), a.end(), b.begin(), [] (char x, char y) { return std::tolower ((unsigned char) x) == std::tolower ((unsigned char) y); }); }
        static bool eat (Sv& s, Sv word) { if (s.size() < word.size() || ! same (s.substr (0, word.size()), word) || (s.size() > word.size() && s[word.size()] != ' ' && s[word.size()] != ':')) return false; s = trim (s.substr (word.size())); return true; }      // the first word or words of s
        void bad (const std::string& why) { p.errors.push_back (p.name + ": " + why + "  [" + std::string (line) + "]"); }
        void bad (const char* what, Sv w) { bad (std::string (what) + " \"" + std::string (w) + "\""); }
        bool number (Sv s, float& v) { double d; if (! text::readNumber (s, d)) { bad ("not a number:", s); return false; } v = (float) d; return true; }
        static int find (Sv w, const char* const* n, int count) { for (int i = 0; i < count; ++i) if (same (w, n[i])) return i; return -1; }

        // ---- controls
        void set (int c, float v) { if (c < kNumParams) p.host[(size_t) c] = v; else p.st.set (c, v); }
        float get (int c) const { return c < kNumParams ? p.host[(size_t) c] : p.st.get (c); }
        static int engineDial (int c) { return c < pFilters && c % kLayerP < kDials ? c % kLayerP : -1; }
        const DialInfo& dialOf (int c) const { const int l = c / kLayerP; return dialInfo ((int) get (layerS (l, sEngine)), c % kLayerP, (int) get (layerS (l, sOpt))); }
        bool inRange (float v, float lo, float hi) { if (v >= lo - 1e-4f && v <= hi + 1e-4f) return true; bad ("out of range:", std::to_string (v) + " is not " + std::to_string (lo) + " to " + std::to_string (hi)); return false; }
        bool readValue (int c, Sv s, float& v)      // in the control's own unit; a dial becomes 0..1
        {
            const auto& i = control (c);
            if (i.kind == 2) { int k = find (s, i.choices, i.numChoices); if (k < 0) { bad ("no such choice:", s); return false; } v = (float) k; return true; }
            if (i.kind == 1) { if (same (s, "on") || same (s, "off")) { v = same (s, "on"); return true; } bad ("on or off, not", s); return false; }
            if (! number (s, v)) return false;
            if (engineDial (c) >= 0) { const auto& d = dialOf (c); if (! inRange (v, d.lo, d.hi)) return false; v = unwarp (v, d.lo, d.hi, d.centre); return true; }
            return inRange (v, i.lo, i.hi);
        }
        void give (int c, Sv s) { float v; if (readValue (c, s, v)) set (c, v); }

        // the control whose name (without `front`) begins `s`: the longest that fits. What is left of s is its value
        int named (Sv& s, const std::string& front, int from, int to) const
        {
            int best = -1; std::size_t len = 0;
            for (int c = from; c < to; ++c)
            {
                Sv n (control (c).name); if (n.substr (0, front.size()) != front) continue; n = n.substr (front.size());
                if (n.size() > len && n.size() <= s.size() && same (s.substr (0, n.size()), n) && (n.size() == s.size() || s[n.size()] == ' ')) { best = c; len = n.size(); }
            }
            if (best >= 0) s = trim (s.substr (len));
            return best;
        }
        int inLayer (int l, Sv& s) const
        {
            const int e = (int) get (layerS (l, sEngine)); if (e < kEngines && ! s.empty() && s[0] >= 'A' && s[0] <= 'Z') { int best = -1; std::size_t len = 0; for (int d = 0; d < kDials; ++d) { const Sv n (dialInfo (e, d, (int) get (layerS (l, sOpt))).name); if (n.size() > len && s.substr (0, n.size()) == n && (n.size() == s.size() || s[n.size()] == ' ')) { best = layerP (l, d); len = n.size(); } } if (best >= 0) s = trim (s.substr (len)); return best; }
            struct Short { const char* n; int c; }; const Short q[] = { { "delay", layerS (l, sDelay) }, { "hold", layerS (l, sHold) }, { "curve", layerS (l, sCurve) }, { "velocity", layerS (l, sVel) }, { "balance", layerP (l, lBalance) }, { "voices", layerP (l, lUniVoices) } };
            for (const auto& i : q) if (eat (s, i.n)) return i.c;
            const auto front = "L" + std::to_string (l + 1) + " "; const int c = named (s, front, layerP (l, kDials), layerP (l, kLayerP)); return c >= 0 ? c : named (s, front, layerS (l, sDelay), layerS (l, kLayerS));
        }
        int layerNamed (Sv w) const { for (std::size_t i = 0; i < layers.size(); ++i) if (w == layers[i]) return (int) i; return -1; }
        static const char* const* fxNames() { static const char* const n[kFx] = { "Drive", "Chorus", "Transient", "EQ", "Compressor", "Tape stop", "Delay", "Grain", "Afterimage", "Reverb" }; return n; }
        int inFx (int f, Sv& s) const { static const char* const front[kFx] = { "Drive ", "Chorus ", "Transient ", "EQ ", "Comp ", "Tape ", "Delay ", "Grain ", "Afterimage ", "Reverb " }; if (f == xDrive && eat (s, "amount")) return fxP (f, 0); if (f == xTape && eat (s, "stop time")) return fxP (f, 0); if (f == xTape && eat (s, "start time")) return fxP (f, 2); return named (s, front[f], fxP (f, 0), fxP (f, kFxDials[f])); }
        int tieNamed (Sv s) const      // "Latch>Slab", or "Latch>Slab fm" when two layers have more than one
        {
            const auto e = s.find ('>'); if (e == Sv::npos) return -1; Sv to = trim (s.substr (e + 1)); int kind = -1; const int a = layerNamed (trim (s.substr (0, e))); if (const auto g = to.rfind (' '); g != Sv::npos) if (kind = kindNamed (to.substr (g + 1)); kind >= 0) to = trim (to.substr (0, g)); const int b = layerNamed (to);
            for (int k = 0; k < ties; ++k) { const auto& t = p.st.tie[(size_t) k]; if (t.from == a && t.to == b && (kind < 0 || t.kind == kind)) return k; } return -1;
        }
        static int kindNamed (Sv w) { static const char* const n[] = { "strike", "excite", "vocode", "fm", "ring", "duck" }; return find (w, n, kTieKinds); }
        int inTie (int k, Sv& s) const { for (int d = 0; d < 2; ++d) if (eat (s, kTieDial[(int) p.st.tie[(size_t) k].kind][d].name)) return d == 0 ? tieP (k, yThresh) : tieS (k, zDial4); if (eat (s, kTieOwnName[(int) p.st.tie[(size_t) k].kind])) return tieS (k, zOwn); const auto front = "Tie " + std::to_string (k + 1) + " "; const int c = named (s, front, tieP (k, 0), tieP (k, kTieP)); return c >= 0 ? c : named (s, front, tieS (k, 0), tieS (k, kTieS)); }
        // the two dials that change with the kind, in their own unit
        bool tieValue (int k, int c, Sv s, float& v) { const int d = c == tieP (k, yThresh) ? 0 : c == tieS (k, zDial4) ? 1 : -1; if (d < 0) return readValue (c, s, v); const auto& i = kTieDial[(int) p.st.tie[(size_t) k].kind][d]; if (! number (s, v) || ! inRange (v, i.lo, i.hi)) return false; v = unwarp (v, i.lo, i.hi, i.centre); return true; }

        template <int N> void points (Sv s, Curve<N>& c, float mid = 0, float range = 1)      // "0:0 0.2:1:0.5 1:0"; y = mid + value / range
        {
            c.n = 0; for (auto w : split (s, ' ')) { const auto q = split (w, ':'); CurvePt a; if (q.size() < 2 || q.size() > 3 || c.n >= N) { bad ("not a point, or too many:", w); return; } float y = 0; if (! number (q[0], a.x) || ! number (q[1], y) || (q.size() > 2 && ! number (q[2], a.bend))) return; a.y = mid + y / range; if (! inRange (a.x, 0, 1) || ! inRange (a.y, 0, 1) || ! inRange (a.bend, -1, 1)) return; if (c.n > 0 && a.x < c.p[(size_t) c.n - 1].x) { bad ("points out of order"); return; } c.p[(size_t) c.n++] = a; }
            if (c.n < 2) bad ("a curve needs two points");
        }

        // ---- statements
        void statement()
        {
            Sv s = line; const auto colon = s.find (':'); const auto rest = colon == Sv::npos ? Sv() : trim (s.substr (colon + 1)), head = trim (s.substr (0, colon));
            auto digit = [&] (const char* word, int lo, int hi, int& n) { Sv h = head; float v; if (! eat (h, word) || h.size() != 1) return false; n = h[0] - '0'; v = (float) n; return inRange (v, (float) lo, (float) hi); }; int n = 0;
            if (eat (s, "main")) { const auto w = split (s, ' '); if (w.empty() || w.size() > 2) bad ("main takes one number or two"); else { give (pMain, w[0]); if (w.size() > 1) give (pFxOut, w[1]); } }
            else if (eat (s, "hold")) number (s, p.hold);
            else if (eat (s, "layer")) layer (trim (head.substr (5)), rest);
            else if (eat (s, "tie")) tie (s);
            else if (eat (s, "fx")) effect (trim (head.substr (2)), rest);
            else if (eat (s, "gesture")) gesture (trim (head.substr (7)), rest);
            else if (eat (s, "set")) { for (auto w : split (s, ',')) { const int c = named (w, "", pFilterBalance, kNumControls); if (c < 0) bad ("no such control:", w); else give (c, w); } }
            else if (eat (s, "route")) { const auto g = s.find ('>'); const int from = g == Sv::npos ? -1 : source (trim (s.substr (0, g))); if (from < 0) bad ("no such source:", s.substr (0, g)); else moves.push_back ({ from, 0, std::string (trim (s.substr (g + 1))), false }); }
            else if (eat (s, "macro")) { const auto name = trim (head.substr (5)); if (macros >= 8 || name.empty() || name.size() > 15) { bad ("macro name missing, longer than 15 letters, or a ninth macro"); return; } text::setWords (p.st.macroName[(size_t) macros], name); const auto w = split (rest, ','); if (w.empty()) bad ("a macro that does nothing"); for (auto m : w) moves.push_back ({ mMacro1 + macros, 0, std::string (m), true }); ++macros; }
            else if (digit ("filter", 1, 2, n)) filter (n - 1, rest);
            else if (digit ("env", 1, 4, n)) { for (auto w : split (rest, ',')) if (eat (w, "draw")) points (w, p.st.env[(size_t) n - 1]); else if (n == 1) bad ("env 1 only draws"); else plain (w, "Env " + std::to_string (n) + " ", envP (n - 1, 0), envP (n - 1, kEnvP), envS (n - 1, 0), envS (n - 1, 2)); }
            else if (digit ("lfo", 1, 6, n)) { for (auto w : split (rest, ',')) if (const int k = find (w, names::shape, 5); k >= 0) set (lfoS (n - 1, hShape), (float) k); else if (eat (w, "draw")) { points (w, p.st.lfo[(size_t) n - 1]); set (lfoS (n - 1, hShape), 0); } else plain (w, "LFO " + std::to_string (n) + " ", lfoP (n - 1, 0), lfoP (n - 1, kLfoP), lfoS (n - 1, 0), lfoS (n - 1, kLfoS)); }
            else if (digit ("random", 1, 2, n)) { for (auto w : split (rest, ',')) plain (w, "Random " + std::to_string (n) + " ", 0, 0, rndS (n - 1, 0), rndS (n - 1, kRndS)); }
            else if (digit ("steps", 1, 2, n)) { for (auto w : split (rest, ',')) if (eat (w, "values")) { int i = 0; for (auto v : split (w, ' ')) { float x; if (i < 64 && number (v, x) && inRange (x, -1, 1)) p.st.seq[(size_t) n - 1][(size_t) i++].value = x; } set (seqS (n - 1, qSteps), (float) i); } else plain (w, "Steps " + std::to_string (n) + " ", 0, 0, seqS (n - 1, 0), seqS (n - 1, kSeqS)); }
            else bad ("cannot read this line");
        }
        void plain (Sv w, const std::string& front, int a0, int a1, int b0, int b1) { int c = named (w, front, a0, a1); if (c < 0) c = named (w, front, b0, b1); if (c < 0) bad ("no such setting:", w); else give (c, w); }

        void layer (Sv name, Sv rest)
        {
            const int l = (int) layers.size(); if (l >= kLayers || name.empty() || layerNamed (name) >= 0 || find (name, fxNames(), kFx) >= 0 || name.find ('.') != Sv::npos || name.find ('>') != Sv::npos) { bad ("a ninth layer, or a name that is taken"); return; } layers.emplace_back (name);
            const auto items = split (rest, ','); if (items.empty()) { bad ("no engine"); return; } const auto what = split (items[0], '/'); const int e = text::engineByName (what[0]); if (e < 0 || e >= kEngines) { bad ("no such engine:", what[0]); return; }
            if (e == eRelic || e == eWitness || (e == eDust && what.size() < 2)) bad ("needs a sound of the player's own:", what[0]);
            set (layerS (l, sEngine), (float) e); for (std::size_t i = 1; i < what.size(); ++i) option (l, e, what[i]);
            if (e == eLegion && what.size() < 2) bad ("Legion needs a model");
            for (int d = 0; d < kDials; ++d) { const auto& i = dialOf (layerP (l, d)); set (layerP (l, d), unwarp (i.def, i.lo, i.hi, i.centre)); }
            for (std::size_t i = 1; i < items.size(); ++i) { line = items[i]; layerItem (l, e, items[i]); }
        }
        void option (int l, int e, Sv w)      // docs/CABAL.md, "Engine options"
        {
            struct O { int e; const char* n; int slot; float v; };
            static const O all[] = {
                { eCodex, "Cross-fade", 1, 0 }, { eCodex, "Spectral", 1, 1 }, { eCodex, "then Bend", 2, 1 }, { eCodex, "then Sync", 2, 2 }, { eCodex, "then Fold", 2, 3 }, { eCodex, "then FM", 2, 4 }, { eCodex, "Hard edge", 5, 1 },
                { eIron, "Bar", 0, 0 }, { eIron, "Plate", 0, 1 }, { eIron, "Drum", 0, 2 }, { eIron, "Bell", 0, 3 }, { eIron, "Mallet", 2, 0 }, { eIron, "Stick", 2, 1 }, { eIron, "Hammer", 2, 2 }, { eIron, "Hand", 2, 3 }, { eIron, "Rings on", 3, 1 },
                { eStrings, "Plucked", 0, 0 }, { eStrings, "Bowed", 0, 1 }, { eStrings, "Gut", 1, 0 }, { eStrings, "Steel", 1, 1 }, { eStrings, "Nylon", 1, 2 }, { eStrings, "Wire", 1, 3 }, { eStrings, "Two", 2, 1 }, { eStrings, "Down", 4, 0 }, { eStrings, "Up", 4, 1 }, { eStrings, "Turns", 4, 2 }, { eStrings, "Ring", 5, 1 },
                { eBreath, "Reed", 0, 0 }, { eBreath, "Lips", 0, 1 }, { eBreath, "Flute", 0, 2 }, { eBreath, "Tongued", 1, 0 }, { eBreath, "Slurred", 1, 1 }, { eBreath, "Breath", 1, 2 },
                { eChoir, "Bass", 0, 0 }, { eChoir, "Tenor", 0, 1 }, { eChoir, "Alto", 0, 2 }, { eChoir, "High", 0, 3 }, { eChoir, "Soft", 3, 0 }, { eChoir, "Hard", 3, 1 }, { eChoir, "Breath", 3, 2 }, { eChoir, "Breath end", 4, 1 }, { eChoir, "Cut end", 4, 2 }, { eChoir, "Chant", 5, 1 }, { eChoir, "Wail", 5, 2 },
                { eChoir, "from I", 1, 0 }, { eChoir, "from E", 1, 1 }, { eChoir, "from A", 1, 2 }, { eChoir, "from O", 1, 3 }, { eChoir, "from U", 1, 4 }, { eChoir, "to I", 2, 0 }, { eChoir, "to E", 2, 1 }, { eChoir, "to A", 2, 2 }, { eChoir, "to O", 2, 3 }, { eChoir, "to U", 2, 4 },
                { eFlame, "Phase reset", 3, 1 }, { eIdol, "Sync", 0, 1 }, { eIdol, "Springald strings", 4, 1 }, { eIdol, "Deadfall", 4, 2 }, { eIdol, "Springald supersaw", 4, 3 }, { eIdol, "Springald sync", 4, 4 }, { eIdol, "Springald FM", 4, 5 }, { eIdol, "Springald tables", 4, 6 },
                { eDust, "Curious", 5, 1 }, { eDust, "Mischief", 5, 2 }, { eDust, "Panic", 5, 3 }, { eDust, "Fury", 5, 4 }, { eDust, "Joy", 5, 5 }, { eIdol, "Ring", 1, 1 }, { eLegion, "Ping", 1, 1 }, { eLegion, "Held", 1, 2 },
                { eGeiger, "Classic", 0, 0 }, { eGeiger, "Scintillator", 0, 1 }, { eGeiger, "Alarm", 0, 2 }, { eNoise, "Colours", 0, 0 }, { eNoise, "Tape", 0, 1 }, { eNoise, "Vinyl", 0, 2 }, { eNoise, "Space", 0, 3 } };
            struct N { int e; const char* n; int slot; float lo, hi; };      // a word and a number
            static const N num[] = { { eCodex, "FM ratio", 3, 1, 8 }, { eCodex, "Random phase", 4, 0, 100 }, { eCodex, "Second warp", 6, 0, 100 }, { eIron, "Side", 4, 0, 20 }, { eStrings, "Apart", 3, 0, 100 }, { eBreath, "Overblow", 2, 0, 3 }, { eBreath, "Tip", 3, 0, 100 }, { eBreath, "Mass", 4, 0, 100 }, { eFlame, "Algorithm", 0, 0, 10 }, { eFlame, "Fixed", 4, 0, 15 }, { eFlame, "Fine 1", 6, -100, 100 }, { eFlame, "Fine 2", 7, -100, 100 }, { eFlame, "Fine 3", 8, -100, 100 }, { eFlame, "Fine 4", 9, -100, 100 }, { eIdol, "FM", 2, 0, 100 }, { eIdol, "Start", 3, 0, 100 } };
            auto put = [&] (int slot, float v) { set (layerS (l, sOpt + slot), v); };
            for (const auto& o : all) if (o.e == e && same (w, o.n)) { put (o.slot, o.v); return; }
            for (const auto& o : num) if (o.e == e) { Sv s = w; float v; if (eat (s, o.n)) { if (number (s, v) && inRange (v, o.lo, o.hi)) put (o.slot, v); return; } }
            if (e == eLegion) for (int k = 0; k < 2; ++k) { Sv s = w; float v; if (eat (s, k == 0 ? "Gate decay" : "Gate colour")) { if (number (s, v) && inRange (v, 0, 100)) put (2 + k, v - 50); return; } }      // stored from the middle
            if (e == eLegion) { for (int m = 0; m < kModels; ++m) if (same (w, kModel[m].name)) { put (0, (float) m); return; } }
            if (e == eCodex) { for (int t = 0; t < codex::kTables; ++t) if (same (w, codex::kName[t])) { put (0, (float) t); return; } }
            if (e == eIron) { if (const int m = find (w, kIronMaterial, kIronMaterials); m >= 0) { put (1, (float) m); return; } }
            if (e == eFlame) { Sv s = w; if (eat (s, "Waves")) { int bits = 0, i = 0; for (auto x : split (s, ' ')) { int k = -1; for (int q = 0; q < 8; ++q) if (same (x, SpiritFlame::waveName (q))) k = q; if (k < 0 || i > 3) { bad ("no such wave:", x); return; } bits |= k << (3 * i++); } put (1, (float) (bits & 63)); put (2, (float) (bits >> 6)); return; } }
            bad ("no such option:", w);
        }
        void layerItem (int l, int e, Sv s)
        {
            if (eat (s, "amp")) { const auto w = split (s, ' '); if (w.size() != 4) { bad ("amp needs attack, decay, sustain, release"); return; } for (int i = 0; i < 4; ++i) give (layerP (l, lA + i), w[(size_t) i]); return; }
            if (eat (s, "mix")) { float v; number (s, v); return; }      // only for presets_test -balance
            if (same (s, "mute")) { set (layerP (l, lMute), 1); return; }
            if (same (s, "starts at delay")) { set (layerS (l, sFromDelay), 1); return; }      // engine, strike and envelopes begin at the delay, not at the note
            if (same (s, "loop")) { set (layerS (l, sAmpLoop), 1); return; }      // the amp goes round: attack, decay, attack. Short and muted it is a clock for strikes
            if (eat (s, "to")) { for (int k : { (int) sToF1, (int) sToF2, (int) sToFx, (int) sToDir }) set (layerS (l, k), 0); for (auto w : split (s, ' ')) { static const char* const n[] = { "f1", "f2", "effects", "direct" }; if (const int k = find (w, n, 4); k >= 0) set (layerS (l, sToF1 + k), 1); else bad ("f1, f2, effects or direct, not", w); } return; }
            if (e == eFlame && s.size() > 3 && s.substr (0, 2) == "op") { const int o = s[2] - '1'; if (o < 0 || o > 3) { bad ("no such operator:", s); return; } auto& c = p.st.opEnv[(size_t) l][(size_t) o]; c.n = 0; for (auto w : split (s.substr (3), ' ')) { const auto q = split (w, ':'); float t, y; if (q.size() != 2 || c.n >= 8 || ! number (q[0], t) || ! number (q[1], y)) { bad ("op1 seconds:level ..., not", w); return; } if (inRange (t, 0, 10) && inRange (y, 0, 1)) c.p[(size_t) c.n++] = { std::cbrt (t / 10), y, 0 }; } return; }
            const int c = inLayer (l, s); if (c < 0) bad ("no such dial or setting:", s); else give (c, s);
        }
        void tie (Sv s)
        {
            const auto items = split (s, ','); const auto e = items.empty() ? Sv::npos : items[0].find ('>'); if (e == Sv::npos || ties >= kTies) { bad ("a tie is: From > To kind amount"); return; }
            const int a = layerNamed (trim (items[0].substr (0, e))); const auto w = split (items[0].substr (e + 1), ' '); if (w.size() < 3) { bad ("a tie is: From > To kind amount"); return; } const auto kind = w[w.size() - 2], amount = w.back(); const auto to = trim (items[0].substr (e + 1, (std::size_t) (kind.data() - items[0].data()) - e - 1));
            const int b = layerNamed (to), k = kindNamed (kind); if (a < 0 || b < 0 || a == b || k < 0) { bad ("no such layer or kind of tie"); return; } const int t = ties++;
            p.st.tie[(size_t) t] = { (std::int8_t) a, (std::int8_t) b, (std::int8_t) k }; set (tieP (t, yOn), 1); set (tieP (t, yThresh), tieDialDefault (k, 0)); set (tieS (t, zDial4), tieDialDefault (k, 1)); set (tieS (t, zOwn), kTieOwnDef[k]); give (tieP (t, yAmount), amount);
            for (std::size_t i = 1; i < items.size(); ++i) { Sv q = items[i]; const int c = inTie (t, q); float v; if (c < 0) bad ("no such setting of a tie:", q); else if (tieValue (t, c, q, v)) set (c, v); }
        }
        void filter (int f, Sv rest)
        {
            const auto items = split (rest, ','); int t = -1; for (int i = 0; i < flt::kTypes && ! items.empty(); ++i) { std::string q (names::filter[i]); q.erase (std::remove (q.begin(), q.end(), ','), q.end()); if (same (items[0], q)) t = i; } if (t < 0) { bad ("no such filter:", rest); return; } set (filterS (f, gOn), 1); set (filterS (f, gType), (float) t); set (filterP (f, fOwn), 100 * flt::ownStart (t));
            for (std::size_t i = 1; i < items.size(); ++i) plain (items[i], "Filter " + std::to_string (f + 1) + " ", filterP (f, 0), filterP (f, kFilterP), 0, 0);
        }
        void effect (Sv name, Sv rest)
        {
            const int f = find (name, fxNames(), kFx); if (f < 0) { bad ("no such effect:", name); return; } set (fxOn (f), 1);
            struct O { int f; const char* n; int slot; float v; };
            static const O all[] = {
                { xDrive, "Tape", vA, 0 }, { xDrive, "Tube", vA, 1 }, { xDrive, "Transformer", vA, 2 }, { xDrive, "Soft clip", vA, 3 }, { xDrive, "Hard clip", vA, 4 }, { xDrive, "Diode", vA, 5 }, { xDrive, "Fold", vA, 6 }, { xDrive, "Rectify", vA, 7 }, { xDrive, "Fuzz", vA, 8 }, { xDrive, "Crush", vA, 9 },
                { xChorus, "Ensemble", vA, 0 }, { xChorus, "Flanger", vA, 1 }, { xChorus, "Comb", vA, 2 }, { xTransient, "Full range", vA, 0 }, { xTransient, "Lows", vA, 1 }, { xTransient, "Mids", vA, 2 }, { xTransient, "Highs", vA, 3 }, { xTransient, "Soft clip", vC, 0 }, { xTransient, "Tape", vC, 0 }, { xTransient, "Clip", vC, 1 }, { xTransient, "Tube", vC, 2 }, { xTransient, "Diode", vC, 3 }, { xTransient, "Fold", vC, 4 }, { xTransient, "Fuzz", vC, 5 },
                { xDelay, "Clean", vA, 0 }, { xDelay, "Tape", vA, 1 }, { xDelay, "Dark", vA, 2 }, { xDelay, "Crushed", vA, 3 }, { xDelay, "Stones: Skipping Stone", vA, 4 }, { xDelay, "Stones: Dropped Coin", vA, 5 }, { xDelay, "Stones: Stair Boulder", vA, 6 }, { xDelay, "Stones: Into The Pit", vA, 7 }, { xDelay, "Stones: Moon Rocks", vA, 8 }, { xDelay, "Stones: Pinball Crypt", vA, 9 }, { xDelay, "Stones: Glass Rain", vA, 10 }, { xDelay, "Stones: Debris Field", vA, 11 }, { xDelay, "Stones: Cavern Collapse", vA, 12 }, { xDelay, "Stones: Ricochet", vA, 13 }, { xDelay, "Stones: Arrow Volley", vA, 14 }, { xDelay, "Stones: Shrapnel", vA, 15 }, { xDelay, "Stones: Spell Trail", vA, 16 }, { xDelay, "Stones: Falling Stars", vA, 17 }, { xDelay, "Stones: Summoning Circle", vA, 18 }, { xDelay, "Stones: Tumbling Arpeggio", vA, 19 }, { xDelay, "ms", vB, 1 }, { xDelay, "Ping-pong", vC, 1 },
                { xReverb, "Hall", vA, 0 }, { xReverb, "Room", vA, 1 }, { xReverb, "Plate", vA, 2 }, { xReverb, "Cave", vA, 3 }, { xReverb, "Spring", vA, 4 } };
            for (auto w : split (rest, ','))
            {
                bool done = false; for (const auto& o : all) if (o.f == f && same (w, o.n)) { set (fxS (f, o.slot), o.v); done = true; } if (done) continue;
                if (const int n = find (w, names::lane, 3); n >= 0) { set (fxS (f, vLane), (float) n); continue; }
                if (f == xEq) { int type = -1; Sv q = w; for (int t = 0; t < 6 && type < 0; ++t) if (eat (q, names::eqType[t])) type = t; if (type >= 0) { const auto v = split (q, ' '); if (v.size() != 3 || bands >= 8) { bad ("a band is: type Hz dB Q, up to eight"); return; } for (int i = 0; i < 3; ++i) give (eqBand (bands, i), v[(size_t) i]); set (sEqType + bands++, (float) type); continue; } }
                if (f == xComp && eat (w, "key")) { const int l = layerNamed (w); if (l < 0) bad ("no such layer:", w); else set (fxS (f, vA), (float) (l + 1)); continue; }
                const int c = inFx (f, w); if (c < 0) bad ("no such setting of this effect:", w); else give (c, w);
            }
        }
        void gesture (Sv secs, Sv rest)
        {
            auto& g = p.st.gesture; g.on = true; g.exact = false; if (! number (secs, g.seconds) || ! inRange (g.seconds, 0.05f, 60)) return; float range = 0;
            for (auto w : split (rest, ','))
            {
                if (same (w, "once")) g.ends = 0; else if (same (w, "loop")) g.ends = 1; else if (same (w, "hold")) g.ends = 2; else if (same (w, "exact")) g.exact = true; else if (same (w, "no keys")) g.keys = false;
                else if (eat (w, "key")) { static const char* const n[] = { "C","C#","D","Eb","E","F","F#","G","Ab","A","Bb","B" }; const auto o = w.size() > 1 ? w[w.size() - 1] - '0' : -1; const int k = find (w.substr (0, w.empty() ? 0 : w.size() - 1), n, 12); if (k < 0 || o < 0 || o > 8) bad ("no such key (C3 = 60):", w); else g.note = (std::int8_t) (k + 12 * (o + 2)); }
                else if (eat (w, "pitch")) { for (auto q : split (w, ' ')) { const auto v = split (q, ':'); float y; if (v.size() > 1 && number (v[1], y)) range = std::max (range, std::fabs (y)); } g.pitchRange = std::max (1.0f, std::min (96.0f, range)); points (w, g.pitch, 0.5f, 2 * g.pitchRange); }
                else if (eat (w, "level")) points (w, g.level); else if (eat (w, "lane")) { const int k = w.empty() ? -1 : w[0] - '1'; if (k < 0 || k > 3) bad ("lane 1 to 4"); else points (trim (w.substr (1)), g.lane[(size_t) k]); }
                else bad ("no such setting of the gesture:", w);
            }
        }
        // ---- the matrix
        int source (Sv s) const
        {
            struct S { const char* n; int s; }; static const S one[] = { { "velocity", mVel }, { "key", mKey }, { "pressure", mPress }, { "slide", mSlide }, { "wheel", mWheel } }; for (const auto& o : one) if (same (s, o.n)) return o.s;
            struct M { const char* n; int s, count; }; static const M many[] = { { "env", mEnv1, 4 }, { "lfo", mLfo1, 6 }, { "random", mRnd1, 2 }, { "steps", mSeq1, 2 }, { "lane", mGest1, 4 } }; for (const auto& o : many) { Sv q = s; if (eat (q, o.n)) return q.size() == 1 && q[0] >= '1' && q[0] < '1' + o.count ? o.s + q[0] - '1' : -1; }
            Sv q = s; if (eat (q, "level of")) { const int l = layerNamed (q); return l < 0 ? -1 : mLayer1 + l; } return -1;
        }
        void move (const Move& m)
        {
            const auto items = split (m.text, ','); Sv s = items[0]; auto dot = s.find ('.'); if (dot != Sv::npos && (dot + 1 >= s.size() || (s[dot + 1] >= '0' && s[dot + 1] <= '9' && s.substr (0, dot).find (' ') != Sv::npos))) dot = Sv::npos; if (rows >= kRows) { bad ("more than 64 routes"); return; } int c = -1, t = -1; const Sv all = s;
            if (dot != Sv::npos)
            {
                const auto who = trim (s.substr (0, dot)); s = s.substr (dot + 1);
                if (const int l = layerNamed (who); l >= 0) c = inLayer (l, s); else if (who == "f1" || who == "f2") c = named (s, "Filter " + std::string (who.substr (1)) + " ", pFilters, pFilterBalance); else if (const int f = find (who, fxNames(), kFx); f >= 0) c = inFx (f, s);
                else if (t = tieNamed (who); t >= 0) c = inTie (t, s); else { static const char* const n[] = { "env", "lfo", "random", "steps" }; static const char* const full[] = { "Env ", "LFO ", "Random ", "Steps " }; for (int i = 0; i < 4 && c < 0; ++i) { Sv w = who; if (eat (w, n[i])) c = named (s, full[i] + std::string (w) + " ", pEnvs, kNumControls); } }
            }
            else c = named (s, "", pFilterBalance, kNumControls);
            if (c < 0) { bad ("nothing to move here:", all); return; }
            for (int n = 0; n < 2; ++n) if ((c >= rndS (n, 0) && c < rndS (n, 0) + kRndS) || (c >= seqS (n, 0) && c < seqS (n, 0) + kSeqS)) { bad ("the engine does not move settings of random and steps:", all); return; }
            float v; bool to = eat (s, "to"); if (! to && eat (s, "by")) { float x; if (! number (s, x) || ! inRange (x, -60, 60)) return; if (engineDial (c) >= 0) { bad ("by is for settings with one unit, not dials:", all); return; } const auto& i = control (c); move_ (m, c, 100 * (nOf (i, std::max (i.lo, std::min (i.hi, get (c) + x))) - nOf (i, get (c))), items); return; }
            if (to) { if (! (t >= 0 ? tieValue (t, c, s, v) : readValue (c, s, v))) return; const auto& i = control (c); const bool d = engineDial (c) >= 0; v = 100 * ((d ? v : nOf (i, v)) - (d ? get (c) : nOf (i, get (c)))); } else if (! number (s, v) || ! inRange (v, -100, 100)) return;
            if (std::fabs (v) < 0.01f) bad ("moves nothing:", all);
            move_ (m, c, v, items);
        }
        static float nOf (const sk::ParamInfo& i, float x) { return i.skewCentre == 0 ? (x - i.lo) / (i.hi - i.lo) : unwarp (x, i.lo, i.hi, i.skewCentre); }
        void move_ (const Move& m, int c, float v, const Words& items)
        {
            auto& r = p.st.row[(size_t) rows]; r = Row {}; r.source = (std::int16_t) m.source; r.dest = (std::int16_t) c; r.on = true; if (c < pFilters && c % kLayerP < kDials) r.engine = (std::int8_t) get (layerS (c / kLayerP, sEngine)); set (pRows + rows++, v);
            for (std::size_t i = 1; i < items.size(); ++i)
            {
                Sv w = items[i]; if (same (w, "both")) { r.both = true; continue; } if (same (w, "shared")) { r.shared = true; continue; } if (eat (w, "via")) { const int q = source (w); if (q < 0) bad ("no such source:", w); else r.via = (std::int16_t) q; continue; }
                struct F { const char* n; float* x; float lo, hi; }; const F f[] = { { "rise", &r.rise, 0, 10 }, { "fall", &r.fall, 0, 10 }, { "low", &r.low, 0, 100 }, { "high", &r.high, 0, 100 }, { "offset", &r.offset, -100, 100 }, { "depth", &r.viaDepth, 0, 100 }, { "bend", &r.bend, -1, 1 } }; bool done = false; for (const auto& q : f) if (! done && eat (w, q.n)) { float x; if (number (w, x) && inRange (x, q.lo, q.hi)) *q.x = x; done = true; } if (! done) bad ("no such setting of a route:", w);
            }
        }
    };

    struct Source { int kind; const char* const* text; int count; };
}

#include "CabalPresetsImpacts.h"
#include "CabalPresetsWhooshes.h"
#include "CabalPresetsCreatures.h"
#include "CabalPresetsMachines.h"
#include "CabalPresetsWeapons.h"
#include "CabalPresetsMagic.h"
#include "CabalPresetsAmbiences.h"
#include "CabalPresetsInterface.h"
#include "CabalPresetsRisers.h"
#include "CabalPresetsTextures.h"
#include "CabalPresetsDrones.h"
#include "CabalPresetsPads.h"
#include "CabalPresetsBasses.h"
#include "CabalPresetsKeys.h"

namespace cnc::factory
{
    // every list, in the order of the menu: add a new one here
    inline const std::vector<Source>& sources()
    {
        #define CNC_KIND(kind, list) Source { kind, list, (int) (sizeof (list) / sizeof (list[0])) - (list[0][0] == 0) }
        static const std::vector<Source> s { CNC_KIND (0, kImpacts), CNC_KIND (1, kWhooshes), CNC_KIND (2, kCreatures), CNC_KIND (3, kMachines), CNC_KIND (4, kWeapons), CNC_KIND (5, kMagic), CNC_KIND (6, kAmbiences), CNC_KIND (7, kInterface),
                                             CNC_KIND (8, kRisers), CNC_KIND (9, kTextures), CNC_KIND (10, kDrones), CNC_KIND (11, kPads), CNC_KIND (12, kBasses), CNC_KIND (13, kKeys) };
        #undef CNC_KIND
        return s;
    }
    inline int count() { int n = 0; for (const auto& s : sources()) n += s.count; return n; }
    inline std::unique_ptr<Preset> read (int index) { for (const auto& s : sources()) { if (index < s.count) { auto p = std::make_unique<Preset>(); Reader (*p, s.kind, s.text[index]); return p; } index -= s.count; } return nullptr; }
}
