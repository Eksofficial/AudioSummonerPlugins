#pragma once

// The patch generator: Roll builds a patch from a seed and a style, Breed mixes two patches. Both work on a scratch Graph (never the one the audio thread
// runs), render a second or two to be sure the result makes sound, place the cards so no cable crosses one, and hand back the patch as text. No JUCE here.

#include <array>
#include <atomic>
#include "ConflagrationAutoLayout.h"
#include "ConflagrationRack.h"
#include "ConflagrationLevel.h"
#include <cmath>
#include <cstring>
#include <map>
#include <memory>
#include <random>
#include <set>

namespace cfl::gen
{
    enum class Style { Drone, Rhythm, Pad, Drums, Fx, Wild };
    inline const char* styleName (Style s)
    {
        switch (s) { case Style::Drone: return "Drone"; case Style::Rhythm: return "Rhythm"; case Style::Pad: return "Pad"; case Style::Drums: return "Drums"; case Style::Fx: return "On your sound"; default: return "Wild"; }
    }
    constexpr int kStyles = 6;

    struct Options { unsigned seed = 1; Style style = Style::Fx; int size = 8; std::set<int> locked; };
    struct Report { bool ok = false; int tries = 0; unsigned seed = 0; std::string text, note; };

    struct Rng
    {
        std::mt19937 r;
        explicit Rng (unsigned s) : r (s * 2654435761u + 12345u) {}
        float f() { return (float) (r() % 100000) / 100000.0f; }
        float range (float a, float b) { return a + (b - a) * f(); }
        int i (int n) { return n <= 1 ? 0 : (int) (r() % (unsigned) n); }
        bool chance (float p) { return f() < p; }
        template <class T> const T& pick (const std::vector<T>& v) { return v[(size_t) i ((int) v.size())]; }
    };

    enum class Role { Voice, Trigger, Mod, Shaper, Fx, Mixer, Other };
    inline Role roleOf (const std::string& t)
    {
        if (t == "siren" || t == "static" || t == "stair") return Role::Voice;
        if (t == "beads" || t == "runes" || t == "morse" || t == "candle") return Role::Trigger;
        if (t == "tide" || t == "hound" || t == "sigil" || t == "relics" || t == "bones" || t == "ember") return Role::Mod;
        if (t == "filter" || t == "drive" || t == "shroud" || t == "altar" || t == "scythe" || t == "scorch" || t == "pitch" || t == "vigil") return Role::Shaper;
        if (t == "echo" || t == "reverb" || t == "labyrinth" || t == "mimic" || t == "canticle" || t == "crypt") return Role::Fx;
        if (t == "offering" || t == "gathering") return Role::Mixer;
        return Role::Other;
    }

    //==========================================================================
    // building
    struct Build
    {
        Graph& g; Rng& rng; std::set<int> kept; std::vector<int> pool;            // the locked cards (their dials stay), and the locked cards nobody has used yet
        Build (Graph& graph, Rng& r) : g (graph), rng (r) {}

        int portIn (int id, const char* name) const { const auto& v = g.insOf (id); for (size_t i = 0; i < v.size(); ++i) if (std::strcmp (v[i].id, name) == 0) return (int) i; return -1; }
        int portOut (int id, const char* name) const { const auto& v = g.outsOf (id); for (size_t i = 0; i < v.size(); ++i) if (std::strcmp (v[i].id, name) == 0) return (int) i; return -1; }
        int dialOf (int id, const char* name) const { const auto pd = g.get (id)->params(); for (size_t k = 0; k < pd.size(); ++k) if (std::strcmp (pd[k].id, name) == 0) return (int) k; return -1; }
        int firstIn (int id, Sig t) const { const auto& v = g.insOf (id); for (size_t i = 0; i < v.size(); ++i) if (v[i].type == t) return (int) i; return -1; }
        int firstOut (int id, Sig t) const { const auto& v = g.outsOf (id); for (size_t i = 0; i < v.size(); ++i) if (v[i].type == t) return (int) i; return -1; }
        bool has (int id) const { return g.valid (id); }

        void setDial (int id, const char* name, float v) { const int k = dialOf (id, name); if (k >= 0) g.get (id)->setParam (k, v); }
        void pickDial (int id, const char* name, int index)
        {
            const int k = dialOf (id, name); if (k < 0) return;
            g.get (id)->setParam (k, stepValue (index, std::max (1, g.get (id)->params()[(size_t) k].nNames)));
        }

        static constexpr float kSemi = 1.0f / 72.0f;                                      // a Siren's Pitch dial is six octaves
        static float onNote (float v) { return std::clamp (std::round (v * 72.0f) * kSemi, 0.0f, 1.0f); }

        // dials at musical places, not anywhere
        void randomise (int id)
        {
            auto* m = g.get (id); const auto pd = m->params();
            for (size_t k = 0; k < pd.size(); ++k)
            {
                const std::string n = pd[k].id;
                float v;
                if (pd[k].names != nullptr)
                {
                    const int c = std::max (1, pd[k].nNames);
                    m->setParam ((int) k, stepValue (rng.i (c), c)); continue;
                }
                if (n == "level" || (n == "gain" && std::strcmp (m->type(), "shroud") != 0)) v = rng.range (0.55f, 0.8f);
                else if (n == "gain") v = rng.range (0.0f, 0.3f);                          // (a Shroud's gain is up to 24 dB of drive: leave it somewhere to go)
                else if (n == "mix") v = rng.range (0.25f, 0.65f);
                else if (n == "size" || n == "decay" || n == "tithe") v = rng.range (0.3f, 0.75f);
                else if (n == "res" || n == "fb" || n == "drive" || n == "amt" || n == "doubt" || n == "chaos" || n == "wander" || n == "crackle" || n == "pingamt") v = rng.range (0.05f, 0.55f);
                else if (n == "attack" || n == "att1" || n == "att2" || n == "atkA" || n == "atkB") v = rng.range (0.0f, 0.3f);
                else if (n == "burn") v = rng.range (0.0f, 0.1f);
                else if (n == "depth") v = rng.range (0.4f, 0.9f);
                else if (n == "cut") v = rng.range (0.25f, 0.85f);
                else v = rng.range (0.12f, 0.88f);
                // pitches stand on notes: a voice on a semitone, a shifter on an interval
                if (n == "pitch" && std::strcmp (m->type(), "siren") == 0) v = onNote (v);
                if (n == "semi" || (n == "pitch" && std::strcmp (m->type(), "canticle") == 0)) { static const std::vector<int> iv = { -12, -12, -5, 0, 7, 7, 12, 12 }; v = 0.5f + (float) rng.pick (iv) / 48.0f; }
                m->setParam ((int) k, v);
            }
            if (std::strcmp (m->type(), "runes") == 0)                 // a pattern of its own: four rows of eight steps, a few notes of a scale
            {
                std::string t; const float chance[4] = { 0.6f, 0.45f, 0.35f, 0.3f };
                for (int c = 0; c < 4; ++c)
                    for (int st = 0; st < 8; ++st)
                    {
                        const bool on = (c == 0 && st % 4 == 0) || rng.chance (chance[c] * (st % 2 == 0 ? 1.0f : 0.7f));
                        t += std::to_string ((int) (rng.i (8) * 1000 / 12)) + ":" + std::to_string (on ? 1 : 0) + " ";
                    }
                m->setText (t);
            }
        }

        // a locked card of this role that is not wired yet, or -1
        int take (Role r)
        {
            for (size_t i = 0; i < pool.size(); ++i)
                if (has (pool[i]) && roleOf (g.get (pool[i])->type()) == r) { const int id = pool[i]; pool.erase (pool.begin() + (long) i); return id; }
            return -1;
        }
        int takeType (const char* type)
        {
            for (size_t i = 0; i < pool.size(); ++i) if (has (pool[i]) && std::strcmp (g.get (pool[i])->type(), type) == 0) { const int id = pool[i]; pool.erase (pool.begin() + (long) i); return id; }
            return -1;
        }
        int make (const char* type) { const int id = g.add (makeModule (type)); if (id >= 0) randomise (id); return id; }
        // a locked card of the role if there is one, else a new card of one of the types
        int get (Role r, const std::vector<const char*>& types) { const int id = take (r); return id >= 0 ? id : make (rng.pick (types)); }

        bool link (int a, int b)                                      // a's audio out into b's audio in
        {
            if (! has (a) || ! has (b)) return false;
            const int o = firstOut (a, Sig::Audio), i = firstIn (b, Sig::Audio);
            return o >= 0 && i >= 0 && g.connect (a, o, b, i).ok;
        }
        bool linkPorts (int a, const char* ap, int b, const char* bp)
        {
            if (! has (a) || ! has (b)) return false;
            const int o = portOut (a, ap), i = portIn (b, bp);
            return o >= 0 && i >= 0 && g.connect (a, o, b, i).ok;
        }
        // any control (or, failing that, any non-audio) output of src into a dial of dst, through an Atten half of the time
        bool modulate (int src, int dst, bool useAtten = true)
        {
            if (! has (src) || ! has (dst) || src == dst) return false;
            int o = firstOut (src, Sig::Control);
            if (o < 0) o = firstOut (src, Sig::Gate);
            if (o < 0) return false;
            const auto pd = g.get (dst)->params();
            std::vector<int> ok;
            for (size_t k = 0; k < pd.size(); ++k)
            {
                const std::string n = pd[k].id;
                if (pd[k].names == nullptr && n != "level" && n != "gain" && n != "mix" && n != "seed" && n != "semi" && n != "pitch") ok.push_back ((int) k);
            }
            if (ok.empty()) return false;
            const int k = ok[(size_t) rng.i ((int) ok.size())];
            const float amount = rng.range (0.25f, 0.7f) * (rng.chance (0.25f) ? -1.0f : 1.0f);
            if (useAtten && rng.chance (0.5f) && g.moduleCount() < kMaxModules - 2)
            {
                const int a = g.add (makeModule ("atten"));
                if (a >= 0)
                {
                    const int ai = firstIn (a, Sig::Control) >= 0 ? firstIn (a, Sig::Control) : 0;
                    if (g.connect (src, o, a, ai).ok && g.connect (a, 0, dst, kParamBase + k).ok) { setDial (a, "amount", rng.range (0.3f, 0.8f)); return true; }
                    g.remove (a);
                }
            }
            if (! g.connect (src, o, dst, kParamBase + k).ok) return false;
            g.setAmount (dst, kParamBase + k, amount);
            return true;
        }
        bool fed (int id, int port) const { for (const auto& f : g.allFuses()) if (f.tm == id && f.tp == port) return true; return false; }
        bool wired (int id) const { for (const auto& f : g.allFuses()) if (f.tm == id || f.fm == id) return true; return false; }
        int feederOf (int id, int port) const { for (const auto& f : g.allFuses()) if (f.tm == id && f.tp == port) return f.fm; return -1; }
    };

    //==========================================================================
    // the voices of each style: returns the module whose audio is the sound, and fills `chainable` with the cards a modulator may move
    inline int buildVoices (Build& b, Style style, int size, std::vector<int>& movable, std::vector<int>& gates)
    {
        Rng& rng = b.rng;
        auto note = [&] (int id) { movable.push_back (id); return id; };
        switch (style)
        {
            case Style::Drone:
            {
                const int n = std::clamp (1 + size / 5, 1, 3);
                std::vector<int> v;
                const float root = Build::onNote (rng.range (0.12f, 0.34f));                                             // one root, the other voices an octave or a fifth from it
                for (int i = 0; i < n; ++i) v.push_back (note (b.get (Role::Voice, { "siren", "siren", "static", "stair" })));
                for (size_t i = 0; i < v.size(); ++i)
                    if (b.has (v[i]) && std::strcmp (b.g.get (v[i])->type(), "siren") == 0) { static const std::vector<int> iv = { 7, 12, 12, 19, 24 }; b.setDial (v[i], "sustain", rng.range (0.7f, 1.0f)); if (! b.kept.count (v[i])) b.setDial (v[i], "pitch", root + (i == 0 ? 0.0f : (float) rng.pick (iv) * Build::kSemi)); }
                if (v.size() == 1) return v[0];
                const int mx = b.get (Role::Mixer, { "offering" });
                static const char* ins[4] = { "a", "b", "c", "d" };
                for (size_t i = 0; i < v.size() && i < 4; ++i) b.linkPorts (v[i], "out", mx, ins[i]);
                return mx;
            }
            case Style::Pad:
            {
                const int n = std::clamp (2 + size / 8, 2, 3);
                std::vector<int> v;
                const float root = Build::onNote (rng.range (0.2f, 0.45f));
                static const std::vector<std::array<int, 3>> chords = { { 0, 7, 12 }, { 0, 3, 7 }, { 0, 3, 10 }, { 0, 5, 12 }, { 0, 4, 7 }, { 0, 7, 15 } };
                const auto chord = rng.pick (chords);
                for (int i = 0; i < n; ++i)
                {
                    int id = b.take (Role::Voice); if (id < 0) id = b.make ("siren");
                    if (b.has (id) && std::strcmp (b.g.get (id)->type(), "siren") == 0) { if (! b.kept.count (id)) b.setDial (id, "pitch", root + (float) chord[(size_t) i] * Build::kSemi); b.setDial (id, "sustain", 1.0f); b.setDial (id, "attack", rng.range (0.2f, 0.5f)); }
                    v.push_back (note (id));
                }
                const int mx = b.get (Role::Mixer, { "offering" });
                static const char* ins[4] = { "a", "b", "c", "d" };
                for (size_t i = 0; i < v.size() && i < 4; ++i) b.linkPorts (v[i], "out", mx, ins[i]);
                return mx;
            }
            case Style::Rhythm:
            {
                const bool useRunes = rng.chance (0.55f);
                int siren = b.take (Role::Voice); if (siren < 0) siren = b.make (rng.chance (0.8f) ? "siren" : "stair");
                note (siren);
                if (useRunes)
                {
                    int r = b.takeType ("runes"); if (r < 0) r = b.make ("runes");
                    b.linkPorts (r, "g1", siren, "gate"); b.linkPorts (r, "c1", siren, "pitch");
                    gates.push_back (r); note (r);
                }
                else
                {
                    int c = b.takeType ("candle"); if (c < 0) c = b.make ("candle");
                    int bd = b.takeType ("beads"); if (bd < 0) bd = b.make ("beads");
                    int bo = b.takeType ("bones"); if (bo < 0) bo = b.make ("bones");
                    b.linkPorts (c, "tick", bd, "clock"); b.linkPorts (c, "tick", bo, "clock");
                    b.linkPorts (bd, "gate", siren, "gate"); b.linkPorts (bo, "dice", siren, "pitch");
                    gates.push_back (bd); note (c);
                }
                if (b.has (siren) && std::strcmp (b.g.get (siren)->type(), "siren") == 0) { b.setDial (siren, "decay", rng.range (0.15f, 0.5f)); b.setDial (siren, "attack", rng.range (0.0f, 0.12f)); b.setDial (siren, "sustain", rng.range (0.3f, 0.8f)); }
                if (size >= 9)                                         // a second voice an octave off, on the second step row
                {
                    const int s2 = b.make ("siren");
                    if (s2 >= 0 && useRunes && b.has (gates[0])) { b.linkPorts (gates[0], "g2", s2, "gate"); b.linkPorts (gates[0], "c2", s2, "pitch"); b.setDial (s2, "decay", rng.range (0.2f, 0.6f)); note (s2);
                        const int mx = b.make ("offering"); b.linkPorts (siren, "out", mx, "a"); b.linkPorts (s2, "out", mx, "b"); return mx; }
                    if (s2 >= 0) b.g.remove (s2);
                }
                return siren;
            }
            case Style::Drums:
            {
                int r = b.takeType ("runes"); if (r < 0) r = b.make ("runes");
                gates.push_back (r); note (r);
                // a kick: a low Siren on step row 1, a hat: noise through a Shroud opened by an Ember on row 2
                int kick = b.take (Role::Voice); if (kick < 0 || std::strcmp (b.g.get (kick)->type(), "siren") != 0) kick = b.make ("siren");
                b.linkPorts (r, "g1", kick, "gate"); b.setDial (kick, "pitch", rng.range (0.05f, 0.2f)); b.setDial (kick, "decay", rng.range (0.12f, 0.3f)); b.setDial (kick, "attack", 0.0f); b.setDial (kick, "sustain", 0.0f);
                note (kick);
                const int nz = b.make ("static"), em = b.make ("ember"), sh = b.make ("shroud");
                b.linkPorts (nz, "out", sh, "in1"); b.linkPorts (r, "g2", em, "trigA"); b.linkPorts (em, "a", sh, "cv1");
                b.setDial (em, "atkA", 0.0f); b.setDial (em, "decA", rng.range (0.05f, 0.25f)); b.setDial (nz, "colour", rng.range (0.6f, 0.95f)); b.setDial (nz, "crackle", 0.0f);
                note (sh);
                int mx = b.make ("offering");
                b.linkPorts (kick, "out", mx, "a"); b.linkPorts (sh, "out1", mx, "b");
                if (size >= 9) { const int s3 = b.make ("siren"); if (s3 >= 0) { b.linkPorts (r, "g3", s3, "gate"); b.linkPorts (r, "c3", s3, "pitch"); b.setDial (s3, "decay", rng.range (0.1f, 0.3f)); b.setDial (s3, "sustain", 0.0f); b.linkPorts (s3, "out", mx, "c"); note (s3); } }
                return mx;
            }
            case Style::Fx:
            {
                int in = b.takeType ("input"); if (in < 0) in = b.g.add (makeModule ("input"));
                return in;
            }
            default: break;
        }
        return -1;
    }

    // Wild: any modules, any cables that make no loop
    inline int buildWild (Build& b, int size, std::vector<int>& movable)
    {
        Rng& rng = b.rng;
        std::vector<std::string> pool = { "siren", "siren", "static", "stair", "filter", "filter", "drive", "shroud", "altar", "scythe", "scorch", "pitch", "echo", "reverb", "labyrinth", "mimic", "canticle", "crypt", "vigil", "offering", "sunder", "invert", "atten", "tide", "hound", "bones", "sigil", "ember", "runes", "beads", "candle", "bell" };
        std::vector<int> audio;
        int first = b.take (Role::Voice); if (first < 0) first = b.make (rng.chance (0.7f) ? "siren" : "static");
        audio.push_back (first); movable.push_back (first);
        std::vector<int> all { first };
        for (int i = 1; i < size; ++i)
        {
            const int id = b.make (rng.pick (pool).c_str());
            if (id < 0) continue;
            all.push_back (id);
            const auto& ins = b.g.insOf (id);
            for (size_t p = 0; p < ins.size(); ++p)
            {
                if (! rng.chance (ins[p].type == Sig::Audio && p == 0 ? 0.95f : 0.45f)) continue;
                std::vector<int> cands;
                for (int o : all) if (o != id) cands.push_back (o);
                if (cands.empty()) continue;
                const int src = rng.pick (cands);
                // the cable carries whatever type the source has: audio from audio, otherwise control, gate or clock
                const auto& outs = b.g.outsOf (src);
                if (outs.empty()) continue;
                int want = -1;
                for (int tries = 0; tries < 4 && want < 0; ++tries) { const int o = rng.i ((int) outs.size()); if (outs[(size_t) o].type == ins[p].type) want = o; }
                if (want < 0) for (size_t o = 0; o < outs.size(); ++o) if (outs[o].type == ins[p].type) { want = (int) o; break; }
                if (want >= 0) b.g.connect (src, want, id, (int) p);
            }
            if (b.firstOut (id, Sig::Audio) >= 0) audio.push_back (id);
            movable.push_back (id);
        }
        // the sound that goes out: the last card with an audio output that something audible feeds
        return audio.back();
    }

    // the rest: shapers and effects in a chain, modulators, the Out
    inline void buildChain (Build& b, Style style, int size, int src, std::vector<int>& movable, std::vector<int>& gates, std::string& note)
    {
        Rng& rng = b.rng;
        int used = b.g.moduleCount();
        const int mods = std::clamp (size / 3, 1, 4);
        int room = std::max (2, size - used - mods);
        int nShape = std::max (1, room * 5 / 9), nFx = std::max (1, room - nShape);
        if (style == Style::Fx) { nShape = std::clamp (room / 2, 1, 4); nFx = std::clamp (room - nShape, 1, 4); }
        static const std::vector<const char*> shapers = { "filter", "filter", "drive", "scorch", "altar", "scythe", "pitch", "shroud" };
        static const std::vector<const char*> shapersDrums = { "scorch", "scythe", "filter", "altar", "drive" };
        static const std::vector<const char*> fxs = { "echo", "reverb", "labyrinth", "mimic", "canticle", "crypt", "echo", "reverb" };
        int cur = src;
        auto add = [&] (int id)
        {
            if (id < 0) return;
            if (b.link (cur, id)) { cur = id; movable.push_back (id); }
            else b.g.remove (id);
        };
        for (int i = 0; i < nShape; ++i) add (b.get (Role::Shaper, style == Style::Drums ? shapersDrums : shapers));
        for (int i = 0; i < nFx; ++i) add (b.get (Role::Fx, fxs));
        // the Out
        int out = -1; for (int id : b.g.ids()) if (std::strcmp (b.g.get (id)->type(), "out") == 0) out = id;
        if (out < 0) out = b.g.add (makeModule ("out"));
        if (out >= 0)
        {
            if (b.fed (out, 0)) { const int mx = b.make ("offering"); const int old = b.feederOf (out, 0); b.link (old, mx); b.linkPorts (cur, "out", mx, "b"); if (mx >= 0) b.link (mx, out); }
            else b.link (cur, out);
        }
        // modulators: Tides and Hounds mostly; Sigils and Bones when a gate or a clock is around
        std::vector<const char*> modTypes = { "tide", "tide", "tide", "hound", "bones" };
        if (! gates.empty()) modTypes.push_back ("sigil");
        std::vector<int> mm;
        for (int i = 0; i < mods; ++i)
        {
            int id = b.take (Role::Mod); if (id < 0) id = b.make (rng.pick (modTypes));
            if (id < 0) continue;
            if (std::strcmp (b.g.get (id)->type(), "hound") == 0) b.link (src, id);
            if (std::strcmp (b.g.get (id)->type(), "sigil") == 0 && ! gates.empty()) { const int g0 = gates[0]; const int o = b.firstOut (g0, Sig::Gate); if (o >= 0) b.g.connect (g0, o, id, b.portIn (id, "trig")); }
            mm.push_back (id);
        }
        for (int id : mm)
        {
            const int n = rng.chance (0.5f) ? 2 : 1;
            for (int j = 0; j < n && ! movable.empty(); ++j) b.modulate (id, rng.pick (movable));
        }
        // locked cards still on the pool: shapers and effects go in front of the Out, voices into a mixer, modulators onto a dial
        for (int id : std::vector<int> (b.pool))
        {
            if (! b.has (id) || b.wired (id)) continue;
            const Role r = roleOf (b.g.get (id)->type());
            if ((r == Role::Shaper || r == Role::Fx) && out >= 0)
            {
                const int feed = b.feederOf (out, 0);
                if (feed >= 0 && b.link (feed, id)) b.link (id, out);
            }
            else if (r == Role::Voice && out >= 0)
            {
                const int feed = b.feederOf (out, 0), mx = b.make ("offering");
                if (mx >= 0 && feed >= 0) { b.link (feed, mx); b.linkPorts (id, "out", mx, "b"); b.link (mx, out); }
            }
            else if (r == Role::Mod && ! movable.empty()) b.modulate (id, rng.pick (movable));
        }
        (void) note;
    }

    //==========================================================================
    // does the patch make sound? A second and a half through the engine on a test signal (a tone and bursts of noise)
    inline bool makesSound (const std::string& text, std::string& why)
    {
        auto gp = std::make_unique<Graph>(); Graph& g = *gp;
        g.prepare (48000.0);
        if (! g.loadText (text, makeModule)) { why = "the patch would not load"; return false; }
        Context c; c.sr = 48000.0; c.bpm = 120.0;
        double l = 0, r = 0, peak = 0, sum2 = 0; int n2 = 0;
        std::mt19937 noise (7);
        const int total = 96000;
        for (int i = 0; i < total; ++i)
        {
            const double burst = (i / 12000) % 2 == 0 ? 1.0 : 0.0;
            c.inL = c.inR = 0.2 * std::sin (6.2831853 * 220.0 * (double) i / 48000.0) + burst * 0.1 * ((double) (noise() % 2000) / 1000.0 - 1.0);
            g.process (c, l, r);
            if (! std::isfinite (l) || ! std::isfinite (r)) { why = "it blew up"; return false; }
            peak = std::max (peak, std::max (std::abs (l), std::abs (r)));
            if (i >= total / 2) { sum2 += l * l + r * r; ++n2; }
        }
        const double rms = std::sqrt (sum2 / (2.0 * (double) n2));
        if (rms < 0.004) { why = "it was silent"; return false; }
        if (peak > 6.0) { why = "it was far too loud"; return false; }
        return true;
    }

    inline int outsCount (Graph& g) { int n = 0; for (int id : g.ids()) if (std::strcmp (g.get (id)->type(), "out") == 0) ++n; return n; }

    //==========================================================================
    // Roll: `liveText` is the patch now (its locked cards stay)
    // stop: set when nobody waits for the patch any more (the window closed)
    inline Report roll (const std::string& liveText, const Options& opt, int maxTries = 10, const std::atomic<bool>* stop = nullptr)
    {
        Report rep;
        for (int t = 0; t < maxTries; ++t)
        {
            if (stop != nullptr && stop->load()) break;
            const unsigned seed = opt.seed + (unsigned) t * 7919u;
            Rng rng (seed);
            auto gp = std::make_unique<Graph>(); Graph& g = *gp;
            g.prepare (48000.0);
            Graph::Batch batched (g);
            if (! liveText.empty()) g.loadText (liveText, makeModule);
            for (int id : g.ids()) if (opt.locked.count (id) == 0) g.remove (id);
            Build b (g, rng);
            for (int id : g.ids()) if (opt.locked.count (id) && std::strcmp (g.get (id)->type(), "out") != 0 && ! b.wired (id)) b.pool.push_back (id);
            b.kept = opt.locked;
            std::vector<int> movable, gates;
            const int size = std::clamp (opt.size, 4, 14);
            int src;
            if (opt.style == Style::Wild) src = buildWild (b, size, movable);
            else src = buildVoices (b, opt.style, size, movable, gates);
            if (src < 0) continue;
            buildChain (b, opt.style, size, src, movable, gates, rep.note);
            rep.tries = t + 1; rep.seed = seed;
            // Wild may leave modules unreachable: that is part of it, but there has to be a road from something to the Out
            autolay::place (g, 2, 3500);
            const std::string text = g.saveText();
            std::string why;
            if (makesSound (text, why)) { rep.ok = true; rep.text = level::evened (text, stop); rep.note = ""; return rep; }
            rep.note = why;
        }
        return rep;
    }

    //==========================================================================
    // Breed: the front of one patch joined to the back of another, then their dials nudged
    struct Parent
    {
        std::unique_ptr<Graph> g; std::vector<int> ids; std::map<int, int> layer; int maxLayer = 0;
    };
    inline bool readParent (Parent& p, const std::string& text)
    {
        p.g = std::make_unique<Graph>(); p.g->prepare (48000.0);
        if (! p.g->loadText (text, makeModule)) return false;
        p.ids = p.g->ids();
        for (int id : p.ids) p.layer[id] = 0;
        for (size_t pass = 0; pass < p.ids.size() + 1; ++pass)
            for (const auto& f : p.g->allFuses()) { if (std::strcmp (p.g->get (f.tm)->type(), "return") == 0) continue; p.layer[f.tm] = std::max (p.layer[f.tm], p.layer[f.fm] + 1); }
        for (const auto& kv : p.layer) p.maxLayer = std::max (p.maxLayer, kv.second);
        return true;
    }

    inline Report breed (const std::string& textA, const std::string& textB, unsigned seed0, int maxTries = 10, const std::atomic<bool>* stop = nullptr)
    {
        Report rep;
        Parent A, B;
        if (! readParent (A, textA) || ! readParent (B, textB)) { rep.note = "a parent would not load"; return rep; }
        for (int t = 0; t < maxTries; ++t)
        {
            if (stop != nullptr && stop->load()) break;
            const unsigned seed = seed0 + (unsigned) t * 104729u;
            Rng rng (seed);
            const int cutA = A.maxLayer <= 1 ? 1 : 1 + rng.i (std::max (1, A.maxLayer - 1));
            const int cutB = B.maxLayer <= 1 ? 0 : rng.i (std::max (1, B.maxLayer - 1));
            auto gp = std::make_unique<Graph>(); Graph& g = *gp; g.prepare (48000.0);
            Graph::Batch batched (g);
            std::map<std::pair<int, int>, int> map;               // (parent 0/1, id) -> child id
            auto copy = [&] (Parent& P, int which, int lo, int hi)
            {
                for (int id : P.ids)
                {
                    auto* m = P.g->get (id); const std::string ty = m->type();
                    if (ty == "out" || ty == "input") continue;
                    const int L = P.layer[id];
                    if (which == 0 ? L > hi : L <= lo) continue;
                    auto nm = makeModule (ty); if (! nm) continue;
                    const int np = (int) m->params().size();
                    for (int k = 0; k < np; ++k)
                    {
                        float v = m->base (k);
                        if (m->params()[(size_t) k].names == nullptr && rng.chance (0.3f)) v = std::clamp (v + rng.range (-0.12f, 0.12f), 0.0f, 1.0f);
                        nm->setParam (k, v);
                    }
                    const std::string tx = m->getText(); if (! tx.empty()) nm->setText (tx);
                    const int nid = g.add (std::move (nm)); if (nid < 0) continue;
                    map[{ which, id }] = nid;
                }
                for (const auto& f : P.g->allFuses())
                {
                    const auto a = map.find ({ which, f.fm }), c = map.find ({ which, f.tm });
                    if (a == map.end() || c == map.end()) continue;
                    if (g.connect (a->second, f.fp, c->second, f.tp).ok) { g.setAmount (c->second, f.tp, P.g->amount (f.tm, f.tp)); g.setSwing (c->second, f.tp, P.g->swing (f.tm, f.tp)); }
                }
            };
            copy (A, 0, 0, cutA); copy (B, 1, cutB, 0);
            if (g.moduleCount() < 2) continue;
            Build b (g, rng);
            // the loose ends of the front: audio outputs nothing uses; the loose heads of the back: audio inputs nothing feeds
            std::vector<int> tails, heads;
            for (int id : g.ids())
            {
                const std::string ty = g.get (id)->type();
                if (b.firstOut (id, Sig::Audio) >= 0) { bool used = false; for (const auto& f : g.allFuses()) if (f.fm == id) used = true; if (! used) tails.push_back (id); }
                const int ai = b.firstIn (id, Sig::Audio);
                if (ai >= 0 && ! b.fed (id, ai)) { bool fromB = false; for (const auto& kv : map) if (kv.second == id && kv.first.first == 1) fromB = true; if (fromB) heads.push_back (id); }
            }
            // tails that come from B are the end of the chain; those from A are what feeds B's heads
            std::vector<int> aTails, bTails;
            for (int id : tails) { bool fromB = false; for (const auto& kv : map) if (kv.second == id && kv.first.first == 1) fromB = true; (fromB ? bTails : aTails).push_back (id); }
            for (size_t i = 0; i < heads.size() && ! aTails.empty(); ++i) b.link (aTails[i % aTails.size()], heads[i]);
            std::vector<int> sound = bTails.empty() ? aTails : bTails;
            if (sound.empty()) continue;
            const int out = g.add (makeModule ("out"));
            if (out >= 0)
            {
                if (sound.size() == 1) b.link (sound[0], out);
                else { const int mx = b.make ("offering"); static const char* ins[4] = { "a", "b", "c", "d" }; for (size_t i = 0; i < sound.size() && i < 4; ++i) b.linkPorts (sound[i], "out", mx, ins[i]); b.link (mx, out); }
            }
            // modulators that lost their targets get new ones
            std::vector<int> movable;
            for (int id : g.ids()) { const Role r = roleOf (g.get (id)->type()); if (r == Role::Shaper || r == Role::Fx || r == Role::Voice) movable.push_back (id); }
            for (int id : g.ids())
                if (roleOf (g.get (id)->type()) == Role::Mod && ! movable.empty())
                {
                    bool used = false; for (const auto& f : g.allFuses()) if (f.fm == id) used = true;
                    if (! used) { if (std::strcmp (g.get (id)->type(), "hound") == 0 && ! sound.empty()) b.link (sound[0], id); b.modulate (id, rng.pick (movable)); }
                }
            rep.tries = t + 1; rep.seed = seed;
            autolay::place (g, 2, 3500);
            const std::string text = g.saveText(); std::string why;
            if (makesSound (text, why)) { rep.ok = true; rep.text = level::evened (text, stop); rep.note = ""; return rep; }
            rep.note = why;
        }
        return rep;
    }
}
