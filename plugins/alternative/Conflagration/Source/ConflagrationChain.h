#pragma once

// The rack's view of a patch: its sounding cards in signal order, and adding, removing and reordering them. Rewiring is only offered when the
// audio runs in one straight line from the Input to one Out; any other patch is shown, but rewired in the patch view. No JUCE here.

#include "ConflagrationRack.h"
#include <algorithm>
#include <vector>

namespace cfl::chain
{
    // `in` is the Input, or -1 when the line begins with a card that makes its own sound (then ids[0], which stays first)
    struct Chain { std::vector<int> ids; bool serial = false; int in = -1, out = -1; };
    inline int lead (const Chain& c) { return c.in < 0 && ! c.ids.empty() ? 1 : 0; }

    inline int firstAudio (const std::vector<PortDef>& p) { for (int i = 0; i < (int) p.size(); ++i) if (p[(size_t) i].type == Sig::Audio) return i; return -1; }
    inline bool isType (const Graph& g, int id, const char* t) { return g.get (id) != nullptr && std::string (g.get (id)->type()) == t; }

    // audio fuses into a card, and out of it
    inline int audioIn (const Graph& g, int id) { int n = 0; for (const auto& f : g.allFuses()) if (f.tm == id && f.tp < kParamBase && g.insOf (id)[(size_t) f.tp].type == Sig::Audio) ++n; return n; }
    // more than the line feeding it (a "key" only listens, so it does not count)
    inline bool mixed (const Graph& g, int id)
    {
        const int line = firstAudio (g.insOf (id));
        for (const auto& f : g.allFuses()) if (f.tm == id && f.tp < kParamBase && f.tp != line && g.insOf (id)[(size_t) f.tp].type == Sig::Audio && std::string (g.insOf (id)[(size_t) f.tp].id) != "key") return true;
        return false;
    }
    inline int audioOut (const Graph& g, int id) { int n = 0; for (const auto& f : g.allFuses()) if (f.fm == id && g.outsOf (id)[(size_t) f.fp].type == Sig::Audio) ++n; return n; }
    inline bool isSource (const Graph& g, int id) { return isType (g, id, "siren") || isType (g, id, "static") || isType (g, id, "stair"); }
    inline int feeder (const Graph& g, int id, int port) { for (const auto& f : g.allFuses()) if (f.tm == id && f.tp == port) return f.fm; return -1; }

    inline Chain read (const Graph& g)
    {
        Chain c; int outs = 0, input = -1;
        for (int id : g.ids()) { if (isType (g, id, "out") || isType (g, id, "nave")) { c.out = id; ++outs; } if (isType (g, id, "input") && input < 0) input = id; }
        if (outs == 1)
        {
            std::vector<int> back; int at = c.out; bool straight = false;
            for (int guard = 0; guard <= kMaxModules; ++guard)
            {
                const int port = firstAudio (g.insOf (at)), from = port < 0 ? -1 : feeder (g, at, port);
                if (from < 0 || mixed (g, at)) break;
                if (isType (g, from, "input")) { c.in = from; straight = true; break; }
                if (audioOut (g, from) != 1) break;
                bool first = false; for (const auto& f : g.allFuses()) if (f.fm == from && f.tm == at && f.fp == firstAudio (g.outsOf (from))) first = true;
                if (! first) break;
                back.push_back (from); at = from;
                const int in = firstAudio (g.insOf (from));
                if (in < 0 || (isSource (g, from) && feeder (g, from, in) < 0)) { straight = true; break; }   // a card that makes its own sound
            }
            if (straight) { c.ids.assign (back.rbegin(), back.rend()); c.serial = true; return c; }
        }
        c.in = input;
        for (int id : g.order())
            if (g.valid (id) && (g.isLive (id) || g.isOff (id)) && ! isType (g, id, "input") && ! isType (g, id, "out") && firstAudio (g.outsOf (id)) >= 0) c.ids.push_back (id);
        return c;
    }

    // joins a straight chain up; fuses already in place keep their amounts
    inline void wire (Graph& g, const Chain& c)
    {
        std::vector<int> road; if (c.in >= 0) road.push_back (c.in); road.insert (road.end(), c.ids.begin(), c.ids.end()); road.push_back (c.out);
        std::vector<size_t> redo;
        for (size_t i = 1; i < road.size(); ++i)
        {
            const int port = firstAudio (g.insOf (road[i]));
            if (feeder (g, road[i], port) != road[i - 1]) { redo.push_back (i); g.disconnect (road[i], port); }
        }
        for (size_t i : redo) g.connect (road[i - 1], firstAudio (g.outsOf (road[i - 1])), road[i], firstAudio (g.insOf (road[i])));
        for (size_t i = 0; i < road.size(); ++i) g.setPos (road[i], 20.0f + 250.0f * (float) i, 40.0f);
    }

    // a new card at place `at` of the chain; in a branched patch, just before the Out. -1: no room
    inline int insert (Graph& g, const char* type, int at)
    {
        Graph::OneStep step (g); Graph::Batch batched (g);
        Chain c = read (g);
        auto module = makeModule (type); if (module == nullptr) return -1;
        const bool fresh = (c.in < 0 && ! c.serial) || c.out < 0;
        if (c.in < 0 && ! c.serial) { c.in = g.add (makeModule ("input")); g.setPos (c.in, 20.0f, 40.0f); }
        if (c.out < 0) { c.out = g.add (makeModule ("out")); g.setPos (c.out, 520.0f, 40.0f); }
        const int id = g.add (std::move (module));
        if (id < 0 || c.out < 0 || (c.in < 0 && ! c.serial)) return -1;
        const int in = firstAudio (g.insOf (id)), out = firstAudio (g.outsOf (id)), to = firstAudio (g.insOf (c.out));
        if (c.serial && ! fresh) { c.ids.insert (c.ids.begin() + std::clamp (at, lead (c), (int) c.ids.size()), id); wire (g, c); return id; }
        int from = feeder (g, c.out, to), fp = -1;
        for (const auto& f : g.allFuses()) if (f.tm == c.out && f.tp == to) fp = f.fp;
        if (from < 0) { from = c.in; fp = 0; }
        if (in >= 0) g.connect (from, fp, id, in);
        g.connect (id, out, c.out, to);
        float x = 0.0f, y = 0.0f; g.getPos (c.out, x, y); g.setPos (id, x, y + 380.0f);
        return id;
    }

    inline bool remove (Graph& g, int id)
    {
        Graph::OneStep step (g); Graph::Batch batched (g);
        Chain c = read (g);
        const auto it = std::find (c.ids.begin(), c.ids.end(), id);
        if (! c.serial || it == c.ids.end() || it - c.ids.begin() < lead (c)) return false;
        c.ids.erase (it); g.remove (id); wire (g, c);
        return true;
    }

    // another effect in this one's place (straight chains; the card that makes the sound at the head stays)
    inline int replace (Graph& g, int id, const char* type)
    {
        Graph::OneStep step (g); Graph::Batch batched (g);
        Chain c = read (g);
        const auto it = std::find (c.ids.begin(), c.ids.end(), id);
        if (! c.serial || it == c.ids.end() || it - c.ids.begin() < lead (c)) return -1;
        auto module = makeModule (type); if (module == nullptr) return -1;
        const size_t at = (size_t) (it - c.ids.begin());
        float x = 0.0f, y = 0.0f; g.getPos (id, x, y);
        g.remove (id); const int made = g.add (std::move (module)); if (made < 0) return -1;
        c.ids[at] = made; wire (g, c);
        return made;
    }

    inline bool move (Graph& g, int id, int to)
    {
        Graph::OneStep step (g); Graph::Batch batched (g);
        Chain c = read (g);
        const auto it = std::find (c.ids.begin(), c.ids.end(), id);
        if (! c.serial || it == c.ids.end() || it - c.ids.begin() < lead (c)) return false;
        c.ids.erase (it); c.ids.insert (c.ids.begin() + std::clamp (to, lead (c), (int) c.ids.size()), id); wire (g, c);
        return true;
    }
}
