#pragma once
// Cabal: where the moments of an event sound lie, worked out from its layers: the hit is the start of the loudest layer that strikes at once. Plain C++.
#include "CabalMod.h"

namespace cnc::marks
{
    constexpr float kStruck = 0.06f;                                 // an attack up to this is a strike
    template <class Get> bool heard (Get&& get, int l)
    {
        if (get (layerS (l, sEngine)) >= (float) kEngines - 0.5f || get (layerP (l, lMute)) > 0.5f) return false;
        for (int i = 0; i < kLayers; ++i) if (get (layerP (i, lSolo)) > 0.5f && get (layerS (i, sEngine)) < (float) kEngines - 0.5f) return get (layerP (l, lSolo)) > 0.5f;
        return true;
    }
    // the layer that makes the hit, -1 when nothing sounds: the loudest of those that strike, else the loudest of all
    template <class Get> int hitLayer (Get&& get, const State& st, double bpm)
    {
        int best = -1, any = -1; float bl = -1.0e9f, al = -1.0e9f;
        for (int l = 0; l < kLayers; ++l)
        {
            if (! heard (get, l)) continue; const float level = get (layerP (l, lLevel)); const EnvSet e = ampEnvSet (get, l, st, bpm);
            if (level > al) { al = level; any = l; }
            if (e.attack <= kStruck && level > bl) { bl = level; best = l; }
        }
        return best >= 0 ? best : any;
    }
    template <class Get> double hitSeconds (Get&& get, const State& st, double bpm) { const int l = hitLayer (get, st, bpm); return l < 0 ? 0.0 : (double) ampEnvSet (get, l, st, bpm).delay; }
}
