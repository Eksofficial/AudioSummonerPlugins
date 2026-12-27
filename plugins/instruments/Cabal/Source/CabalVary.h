#pragma once
// Cabal: one sound into many. Plain C++, no JUCE, never on the audio thread (it allocates).
//   roll()     Randomise and variations: every control has a musical range (musical()); a small distance (reach) moves what is there, a large one draws it new.
//   cross()    two sounds into one, part by part.
//   Renderer   an engine of its own that plays a Score offline, exactly as the live engine would: same grid, same seed, same samples.
//   fit()      renders a rolled sound, brings its layers to the level of the sound it came from, and refuses silence, NaN and what cannot be matched.
//   finish()   trims, matches loudness, limits what still sticks out, fades. features(), alike(): what Similar compares.
// Everything comes from the seed by hashing (seed, control), so a lock never changes what another control gets, and nothing depends on order or thread.
#include "CabalDsp.h"
#include "CabalEngines.h"
#include "CabalMarks.h"
#include "CabalStateText.h"
#include <map>

namespace cnc::vary
{
    using Host = std::array<float, kNumParams>; using Rec = std::shared_ptr<const Recording>; using Flag = std::atomic<bool>;
    using Lib = std::map<std::pair<std::uint64_t, int>, Rec>;                                 // recordings by content hash and by the engine they were analysed for
    struct Sound { Host host {}; State st; std::shared_ptr<const Lib> lib; float get (int c) const { return c < kNumParams ? host[(size_t) c] : st.get (c); } void set (int c, float v) { if (c < kNumParams) host[(size_t) c] = v; else st.set (c, v); } int geti (int c) const { return (int) std::lround (get (c)); }
                   int engine (int l) const { return geti (layerS (l, sEngine)); } bool used (int l) const { return engine (l) < kEngines; } int layers() const { int n = 0; for (int l = 0; l < kLayers; ++l) n += used (l); return n; }
                   bool ownSound (int l) const { return st.sound[(size_t) l] != 0 || st.nZones[(size_t) l] > 0; } };
    inline Sound plain() { Sound s; for (int i = 0; i < kNumParams; ++i) s.host[(size_t) i] = control (i).def; return s; }

    inline std::shared_ptr<const LayerData> layerData (const Sound& s, int l)                 // as CabalProcessor::syncLayers makes it
    {
        const auto n = (size_t) l; const int e = s.engine (l); auto d = std::make_shared<LayerData>(); auto find = [&] (std::uint64_t id) -> Rec { if (id == 0 || s.lib == nullptr) return {}; auto i = s.lib->find ({ id, e }); return i == s.lib->end() ? Rec {} : i->second; };
        if (e == eWitness && s.st.nZones[n] > 0) { for (int i = 0; i < std::min ((int) kZones, s.st.nZones[n]); ++i) { const auto& z = s.st.zone[n][(size_t) i]; if (auto r = find (z.sound)) d->zones.push_back ({ r, z.keyLo, z.keyHi, z.velLo, z.velHi, z.root, z.robin }); } } else d->sound = find (s.st.sound[n]);
        if (e == eWitness) { d->slices.assign (s.st.slice[n].begin(), s.st.slice[n].begin() + std::max (0, std::min ((int) kSlices, s.st.nSlices[n]))); d->sliceFx.assign (s.st.sliceFx[n].begin(), s.st.sliceFx[n].begin() + (std::ptrdiff_t) d->slices.size()); } d->curve = s.st.layerCurve[n]; d->opEnv = s.st.opEnv[n]; d->drawn = s.st.drawn[n]; return d;
    }

    inline std::shared_ptr<const LayerData> swellData (const Sound& s)                        // the recording before the hit, as syncLayers makes it
    {
        if (s.st.swellSound == 0 || s.lib == nullptr) return {}; const auto i = s.lib->find ({ s.st.swellSound, eWitness }); if (i == s.lib->end()) return {};
        auto d = std::make_shared<LayerData>(); d->sound = i->second; return d;
    }

    //========================================================================== what may be rolled, and how reach
    inline const char* const kGroupName[kLockGroups] = { "Engines", "Sounds", "Filters", "Envelopes", "LFOs and steps", "Matrix", "Ties", "Effects", "Players", "Gesture", "Macros", "Levels, pans, mix pad", "Flight" };
    inline int groupOf (int c)                                                                // LockGroup, or -1: never rolled (output level, tuning, MIDI, key zones, mute and solo, quality)
    {
        if (c == pModAmount) return -1;
        if (c < pFilters) { const int p = c % kLayerP; return p < 12 ? gEngines : p == lLevel || p == lPan ? gMixPad : p == lBalance ? gFilters : p == lDrive || (p >= lUniVoices && p <= lUniWidth) ? gEngines : p >= lA && p <= lR ? gEnvelopes : -1; }
        if (c < pMacros) return gFilters; if (c < pPadX) return gMacros; if (c < pFx) return gMixPad; if (c < pSendA) return gEffects; if (c < pEnvs) return -1; if (c < pLfos) return gEnvelopes; if (c < pMain) return gModulators; if (c < pTies) return -1; if (c < pRows) return gTies; if (c >= pFxMore && c < kNumParams) return gEffects; if (c < kNumParams) return gMatrix;
        if (c < sFilters) { const int p = (c - sLayers) % kLayerS; return p <= sOpt + kOpts - 1 ? gEngines : p >= sDelay && p <= sAmpLoop ? gEnvelopes : p >= sToF1 && p <= sToDir ? gFilters : p == sStartRand || p >= sSub ? gEngines : -1; }
        if (c < sEnvs) return gFilters; if (c < sLfos) return gEnvelopes; if (c < sTies) return gModulators; if (c < sFx) return gTies; if (c < sGlobal) return gEffects;
        if (c >= sTone) return -1; if (c >= sSends) return gEffects;      // a layer's own filter is never rolled: at an end it can take the layer away
        const int g = c - sGlobal; return g == uRouting ? gFilters : g == uSpread || g == uDrift || g == uAnalog ? gEngines : g >= uPadMode && g <= uPadFollowY ? gMixPad : g >= uChordOn && g <= uStutMix && g != uTempoOwn && g != uTempo && g != uStutKey && g != uKey && g != uMode ? gPlayers : -1;
    }
    // with a swell before the hit (CabalSwell.h) the layers' delays are what keeps the hit behind it
    inline bool isFree (const State& st, int c) { const int g = groupOf (c); if (st.swellSound != 0 && c >= sLayers && c < sFilters && (c - sLayers) % kLayerS == sDelay) return false; return g >= 0 && ! st.lockedGroup (g) && ! st.locked (c); }

    struct Dice { std::uint32_t seed; float u (int a, int b = 0) const { return md::hash01 (seed, (std::uint32_t) a + 0x51edu, (std::uint32_t) b); } int i (int n, int a, int b = 0) const { return std::min (n - 1, (int) (u (a, b) * (float) n)); } bool p (float x, int a, int b = 0) const { return u (a, b) < x; } float f (float lo, float hi, int a, int b = 0) const { return lo + (hi - lo) * u (a, b); } };
    inline std::uint32_t seedOf (std::uint32_t a, int b, int c = 0) { return md::hash (a, (std::uint32_t) b + 1u, (std::uint32_t) c + 77u) | 1u; }

    struct Span { float lo, hi; };
    inline float nOf (int c, float v) { const auto& p = control (c); return unwarp (v, p.lo, p.hi, p.skewCentre); }
    inline float vOf (int c, float n) { const auto& p = control (c); const float v = warp (n, p.lo, p.hi, p.skewCentre); return p.step >= 1 ? std::round (v) : v; }

    // The engine dials whose whole range is not musical, in the dial's own unit. lo > hi: never rolled (it would move the tuning, or cut the player's sound).
    inline bool dialSpan (int e, int mode, int d, Span& s)
    {
        if (e == eLegion && d == 0 && mode >= kFirstOrganic && mode < kFirstOrganic + 4) return false;      // a material, a weapon, a section, a kind: a take does not swap the instrument
        struct D { int e, d; float lo, hi; }; static const D t[] = {
            { eRelic,0,0,90 }, { eRelic,1,25,200 }, { eRelic,2,0,40 }, { eRelic,3,0,60 }, { eRelic,4,-12,12 }, { eRelic,5,1500,20000 }, { eRelic,6,24,400 }, { eRelic,7,-6,6 }, { eRelic,8,-1.5f,1.5f }, { eRelic,9,0,70 }, { eRelic,10,20,160 }, { eRelic,11,0,70 },
            { eCodex,2,0,16 }, { eCodex,3,0,40 }, { eCodex,4,0,5 }, { eCodex,5,1800,20000 }, { eCodex,6,-70,70 }, { eCodex,7,1,5 }, { eCodex,8,0,60 }, { eCodex,10,-8,4 },
            { eDust,0,0,92 }, { eDust,1,0,800 }, { eDust,2,-60,120 }, { eDust,3,8,110 }, { eDust,4,1,0 }, { eDust,6,40,450 }, { eDust,7,0,45 }, { eDust,8,0,60 }, { eDust,9,0,25 }, { eDust,10,0,45 }, { eDust,11,0,60 },
            { eIron,0,12,95 }, { eIron,1,0.3f,6 }, { eIron,2,0,50 }, { eIron,3,0.3f,12 }, { eIron,4,5,75 }, { eIron,5,16,48 }, { eIron,6,6,94 }, { eIron,7,6,94 }, { eIron,8,1,0 }, { eIron,9,-14,14 }, { eIron,10,0,60 },
            { eStrings,0,4,45 }, { eStrings,1,15,90 }, { eStrings,2,0.8f,8 }, { eStrings,3,0,50 }, { eStrings,4,4,46 }, { eStrings,5,10,100 }, { eStrings,6,0.6f,15 }, { eStrings,7,5,70 }, { eStrings,8,0,45 }, { eStrings,9,0,60 }, { eStrings,10,-7,7 }, { eStrings,11,0,70 },
            { eBreath,0,2.1f,4.2f }, { eBreath,1,0,35 }, { eBreath,2,1,0 }, { eBreath,3,20,80 }, { eBreath,4,40,200 }, { eBreath,5,1,0 }, { eBreath,6,30,70 }, { eBreath,7,0.4f,1.1f }, { eBreath,8,12,55 }, { eBreath,9,0,50 }, { eBreath,10,2,60 }, { eBreath,11,0,45 },
            { eChoir,1,-6,6 }, { eChoir,2,15,90 }, { eChoir,3,20,400 }, { eChoir,4,0,70 }, { eChoir,5,15,85 }, { eChoir,6,1,7 }, { eChoir,7,0,24 }, { eChoir,8,0,80 }, { eChoir,10,0,50 }, { eChoir,11,4,6.5f },
            { eFlame,0,60,100 }, { eFlame,1,0,95 }, { eFlame,2,0,80 }, { eFlame,3,0,80 }, { eFlame,4,10,90 }, { eFlame,5,0,55 }, { eFlame,10,0,8 }, { eFlame,11,5,80 },
            { eIdol,1,50,100 }, { eIdol,3,0,90 }, { eIdol,4,0,70 }, { eIdol,5,0,30 }, { eIdol,6,12,88 }, { eIdol,7,1,0 }, { eIdol,8,12,88 }, { eIdol,11,0,8 },
            { eWitness,0,1,0 }, { eWitness,1,1,0 }, { eWitness,2,1,0 }, { eWitness,3,1,0 }, { eWitness,4,1,0 }, { eWitness,5,2,300 }, { eWitness,7,20,400 }, { eWitness,8,2000,20000 }, { eWitness,9,0,45 }, { eWitness,10,1,0 }, { eWitness,11,0.05f,10 },
            { eNoise,0,10,90 }, { eNoise,1,0,80 }, { eNoise,2,0,80 }, { eNoise,4,2000,20000 }, { eNoise,6,0,70 }, { eNoise,7,100,4000 }, { eGeiger,0,3,400 }, { eGeiger,2,0,70 }, { eGeiger,3,900,5000 }, { eGeiger,4,5,70 }, { eGeiger,5,35,95 }, { eGeiger,6,5,70 }, { eLegion,0,8,92 }, { eLegion,1,8,92 }, { eLegion,2,8,92 }, { eLegion,4,0,10 }, { eLegion,5,-6,6 }, { eLegion,6,0.25f,20 }, { eLegion,7,15,90 }, { eLegion,8,0,45 }, { eLegion,10,10,200 }, { eLegion,11,2500,20000 } };
        const auto& i = dialInfo (e, d, mode);
        if (e == eStrings && mode == 1 && d < 6) { static const Span b[6] = { { 6,24 }, { 30,75 }, { 9,50 }, { 20,90 }, { 4,46 }, { 10,100 } }; s = { unwarp (b[d].lo, i.lo, i.hi, i.centre), unwarp (b[d].hi, i.lo, i.hi, i.centre) }; return true; }
        if (e == eBreath && mode > 0)
        {
            if (d == 2 || (mode == 1 && d == 6) || (mode == 2 && d == 5)) return false; const float x = i.def; s = { unwarp (x, i.lo, i.hi, i.centre), 0 }; s.hi = std::min (1.0f, s.lo + 0.14f); s.lo = std::max (0.0f, s.lo - 0.14f); return true;   // lips and flute speak only near their middle
        }
        for (const auto& q : t) if (q.e == e && q.d == d) { if (q.lo > q.hi) return false; s = { unwarp (q.lo, i.lo, i.hi, i.centre), unwarp (q.hi, i.lo, i.hi, i.centre) }; return true; }
        s = { 0.03f, 0.97f }; return true;
    }
    // Every other continuous control, in its own unit. False = left alone.
    inline bool musical (const Sound& s, int c, Span& o)
    {
        if (groupOf (c) < 0) return false; auto own = [&] (float a, float b) { o = { nOf (c, a), nOf (c, b) }; return true; };
        if (c < pFilters)
        {
            const int l = c / kLayerP, p = c % kLayerP; if (! s.used (l)) return false; if (p < kDials) return dialSpan (s.engine (l), s.geti (layerS (l, sOpt)), p, o);
            switch (p) { case lLevel: return own (-14, 0); case lPan: return own (-55, 55); case lBalance: return own (0, 100); case lDrive: return own (0, 11); case lUniDetune: return own (3, 30); case lUniBlend: return own (25, 90); case lUniWidth: return own (30, 100); case lA: return own (0, 1.2f); case lD: return own (0.08f, 5); case lS: return own (15, 100); case lR: return own (0.04f, 3); default: return false; }
        }
        if (c < pFilterBalance)
        {
            const int f = (c - pFilters) / kFilterP, p = (c - pFilters) % kFilterP; if (s.geti (filterS (f, gOn)) == 0) return false; const int t = s.geti (filterS (f, gType)); const bool high = t == 3 || t == 7 || t == 9, band = t == 2 || t == 6 || t == 10 || (t >= 12 && t < 22);
            switch (p) { case fCutoff: return high ? own (40, 900) : band ? own (250, 4500) : own (420, 16000); case fReso: return own (0, 68); case fDrive: return own (0, 11); case fOwn: return own (0, 80); case fMix: return own (55, 100); case fPan: return own (-30, 30); case fLevel: return false; default: return own (0, 110); }
        }
        if (c == pFilterBalance) return own (15, 85); if (c < pPadX) return own (0, 100); if (c < pFx) { static const Span q[7] = { { -0.8f,0.8f }, { -0.8f,0.8f }, { 0,70 }, { 0,80 }, { 0.02f,0.8f }, { -60,-20 }, { 30,100 } }; return own (q[c - pPadX].lo, q[c - pPadX].hi); }
        if (c < pSendA)
        {
            int f = 0; while (f + 1 < kFx && c >= fxOn (f + 1)) ++f; const int d = c - fxOn (f) - 1; if (d < 0 || s.geti (fxOn (f)) == 0) return false;
            if (f == xEq) { if (d >= 24) return false; return d % 3 == 0 ? false : d % 3 == 1 ? own (-6, 6) : own (0.4f, 3); } if (f == xDelay) { if (d < 12) return d % 3 == 0 ? false : d % 3 == 1 ? own (d < 3 ? 40.0f : 0.0f, d < 3 ? 100.0f : 70.0f) : own (-70, 70); static const Span q[7] = { { 8,62 }, { 20,500 }, { 1600,14000 }, { -12,0 }, { 0,40 }, { 50,100 }, { 8,36 } }; return own (q[d - 12].lo, q[d - 12].hi); }
            static const Span q[kFx][8] = { { { 2,17 }, { -40,40 }, { 20,200 }, { 2200,20000 }, { 1,0 }, { 20,85 } }, { { 1,0 }, { 0.08f,3 }, { 0.5f,8 }, { 3,22 }, { -55,55 }, { 0,16 }, { 40,100 }, { 12,52 } }, { { -5,9 }, { -6,6 }, { 4,40 }, { 60,500 }, { 1,0 }, { 50,100 } }, {}, { { -32,-10 }, { 1.5f,8 }, { 3,18 }, { 1,60 }, { 40,600 }, { 20,200 }, { 1,0 }, { 50,100 } },
                { { 1,0 }, { 1,0 }, { 1,0 }, { 1,0 }, { 1,0 }, { 1,0 } }, {}, { { 30,300 }, { 8,70 }, { 40,1000 }, { 0,60 }, { 0,60 }, { 10,48 } }, { { 0.8f,10 }, { 10,80 }, { -50,-22 }, { 1,0 }, { -6,6 }, { 10,42 } }, { { 8,60 }, { 0.5f,8 }, { 0,60 }, { 0.6f,2 }, { 0.2f,1 }, { -24,-3 }, { 0,50 }, { 8,44 } } };
            const int e = f == xComp && d >= 7 ? (d == 18 ? 7 : -1) : d; if (e < 0 || e >= 8) return false;      // the compressor's band dials stay
            if (q[f][e].lo > q[f][e].hi) return false; return own (q[f][e].lo, q[f][e].hi);
        }
        if (c < pLfos) { static const Span q[kEnvP] = { { 0,0.2f }, { 0.001f,1.5f }, { 0,0.2f }, { 0.08f,4 }, { 0,90 }, { 0.05f,3 }, { -40,70 }, { 0,80 } }; const int p = (c - pEnvs) % kEnvP; return own (q[p].lo, q[p].hi); }
        if (c < pMain) return (c - pLfos) % kLfoP == oRate ? own (0.05f, 8) : own (30, 100);
        if (c < pRows) { const int k = (c - pTies) / kTieP, p = (c - pTies) % kTieP; if (! s.st.tie[(size_t) k].used() || p == yOn) return false; if (p == yTone) return own (1200, 18000); if (p == yAmount) return own (12, 85); o = { 0.15f, 0.85f }; return true; }
        if (c >= pSpread && c < kNumParams) return false;
        if (c < kNumParams) { const auto& r = s.st.row[(size_t) (c - pRows)]; if (! r.used()) return false; if (r.dest < pFilters && r.dest % kLayerP >= lOct && r.dest % kLayerP <= lKeyFollow) return false; return own (-60, 60); }
        if (c < sFilters) { const int l = (c - sLayers) / kLayerS, p = (c - sLayers) % kLayerS; if (! s.used (l)) return false; switch (p) { case sDelay: return own (0, 0.12f); case sHold: return own (0, 0.2f); case sCurve: return own (-40, 70); case sVel: return own (20, 80); case sStartRand: return own (0, 40); default: return false; } }
        if (c < sLfos) return false; if (c < sRnds) { switch ((c - sLfos) % kLfoS) { case hPhase: return own (0, 360); case hRise: return own (0, 2); case hDelay: return own (0, 1); case hSmooth: return own (0, 55); default: return false; } }
        if (c < sSeqs) { switch ((c - sRnds) % kRndS) { case rRate: return own (0.3f, 12); case rSpread: return own (30, 100); case rSmooth: return own (0, 100); case rBias: return own (-30, 30); case rSeed: return own (1, 999); default: return false; } }
        if (c < sTies) { switch ((c - sSeqs) % kSeqS) { case qSwing: return own (50, 66); case qSmooth: return own (0, 70); case qDepth: return own (30, 100); default: return false; } }
        if (c < sFx) { const int k = (c - sTies) / kTieS; if (! s.st.tie[(size_t) k].used()) return false; switch ((c - sTies) % kTieS) { case zDial4: o = { 0.15f, 0.85f }; return true; case zAttack: return own (0.5f, 40); case zHold: return own (0, 120); case zRelease: return own (10, 700); case zVel: return own (0, 60); case zLowCut: return own (20, 300); case zDelay: return own (0, 12); default: return false; } }
        if (c < sGlobal) return false; switch (c - sGlobal) { case uSpread: return own (0, 50); case uDrift: return own (0, 25); case uStrum: return own (0, 45); case uTilt: return own (-50, 50); case uHuman: return own (0, 18); case uArpGate: return own (30, 130); case uArpSwing: return own (50, 66); case uStutMix: return own (40, 100); default: return false; }
    }
    // the value a control gets: near the old one for a small distance, drawn new for the largest
    inline float moved (const Dice& d, int c, float n, Span s, float reach_)
    {
        const float w = std::max (0.0f, std::min (1.0f, (reach_ - 0.45f) / 0.55f)), lo = s.lo + (std::min (s.lo, n) - s.lo) * (1 - w), hi = s.hi + (std::max (s.hi, n) - s.hi) * (1 - w);
        const float nudged = n + (d.u (c, 1) + d.u (c, 2) - 1) * 0.55f * reach_ * (hi - lo), fresh = lo + (hi - lo) * d.u (c, 3); return std::max (0.0f, std::min (1.0f, std::max (lo, std::min (hi, nudged + (fresh - nudged) * w * w * (3 - 2 * w)))));
    }

    inline void defaultDials (Sound& s, int l, int e) { for (int k = 0; k < kDials; ++k) if (! s.st.locked (layerP (l, k))) { const auto& i = dialInfo (e, k, s.geti (layerS (l, sOpt))); s.host[(size_t) layerP (l, k)] = unwarp (i.def, i.lo, i.hi, i.centre); } }
    inline void setTie (Sound& s, int k, int from, int to, int kind, float amount)
    {
        s.st.tie[(size_t) k] = { (std::int8_t) from, (std::int8_t) to, (std::int8_t) kind }; for (int p = 0; p < kTieP; ++p) s.host[(size_t) tieP (k, p)] = control (tieP (k, p)).def; for (int p = 0; p < kTieS; ++p) s.st.set (tieS (k, p), control (tieS (k, p)).def);
        s.host[(size_t) tieP (k, yOn)] = 1; s.host[(size_t) tieP (k, yAmount)] = amount; s.host[(size_t) tieP (k, yThresh)] = tieDialDefault (kind, 0); s.st.set (tieS (k, zDial4), tieDialDefault (kind, 1)); s.st.set (tieS (k, zOwn), kTieOwnDef[kind]);
    }
    inline float tieAmount (const Dice& d, int kind, int k) { static const Span q[kTieKinds] = { { 30,85 }, { 20,75 }, { 30,100 }, { 10,50 }, { 15,65 }, { 20,65 } }; return d.f (q[kind].lo, q[kind].hi, 9100 + k); }

    //========================================================================== the roll
    // reach 0..1. fresh structure (engines, ties, rows, filter types, effects on and off) comes in from about 0.35 up. The locks are the sound's own (State::lockGroups, lockControl).
    inline void roll (Sound& s, std::uint32_t seed, float reach_)
    {
        reach_ = md::clip01 (reach_); if (reach_ <= 0) return; const Dice d { seed }; const State keep = s.st; const float w = std::max (0.0f, std::min (1.0f, (reach_ - 0.35f) / 0.65f)); auto can = [&keep] (int c) { return isFree (keep, c); }; auto open = [&keep] (int g) { return ! keep.lockedGroup (g); };
        auto choose = [&] (int c, int n, float chance) { if (can (c) && d.p (chance, c, 11)) s.set (c, (float) d.i (n, c, 12)); }; const float opt = std::max (0.0f, (reach_ - 0.25f) * 0.9f);

        // ---- engines
        bool wasUsed[kLayers]; for (int l = 0; l < kLayers; ++l) wasUsed[l] = s.used (l);
        auto fresh = [&] (int l) { static const int pool[] = { eCodex, eIron, eStrings, eBreath, eChoir, eFlame, eIdol, eLegion, eFlame, eIron, eCodex, eLegion }; const int e = pool[d.i (12, 700, l)]; for (int k = 0; k < kOpts; ++k) if (can (layerS (l, sOpt + k))) s.st.set (layerS (l, sOpt + k), 0);
            s.st.set (layerS (l, sEngine), (float) e); if (can (layerS (l, sOpt))) s.st.set (layerS (l, sOpt), e == eLegion ? (float) d.i (kModels, 701, l) : e == eCodex && open (gSounds) ? (float) d.i (SpiritCodex::kTables, 702, l) : e == eStrings ? (float) d.p (0.4f, 703, l) : e == eBreath ? (float) d.i (3, 704, l) : 0.0f); defaultDials (s, l, e); };
        if (open (gEngines))
        {
            const int cap = std::max (4, s.layers()); auto tied = [&] (int l) { if (open (gTies)) return false; for (const auto& t : s.st.tie) if (t.used() && (t.from == l || t.to == l)) return true; return false; };
            for (int l = 0; l < kLayers; ++l)
            {
                const bool canEngine = can (layerS (l, sEngine)) && ! s.ownSound (l); if (! canEngine) continue;
                if (s.used (l)) { if (s.layers() > 2 && ! tied (l) && d.p (0.35f * (w - 0.5f), 710, l)) { s.st.set (layerS (l, sEngine), (float) eEmpty); continue; } if (d.p (0.85f * w, 711, l)) fresh (l); }
                else if (s.layers() < cap && s.layers() < 4 && d.p (0.9f * (w - 0.35f), 712, l)) { fresh (l); if (can (layerP (l, lLevel))) s.host[(size_t) layerP (l, lLevel)] = d.f (-14, -3, 713, l); if (can (layerP (l, lPan))) s.host[(size_t) layerP (l, lPan)] = d.f (-45, 45, 714, l); }
            }
            if (s.layers() == 0) for (int l = 0; l < kLayers; ++l) if (can (layerS (l, sEngine))) { fresh (l); break; }
            for (int l = 0; l < kLayers; ++l) if (s.used (l))
            {
                const int e = s.engine (l); auto o = [l] (int k) { return layerS (l, sOpt + k); }; if (e == eCodex) { if (open (gSounds) && s.geti (o (0)) < SpiritCodex::kTables) choose (o (0), SpiritCodex::kTables, opt); choose (o (1), 2, opt); choose (o (2), 4, opt * 0.7f); choose (o (3), 5, opt * 0.5f); }
                else if (e == eRelic) choose (o (0), 4, opt * 0.5f); else if (e == eDust) { choose (o (2), 4, opt); choose (o (0), 2, opt * 0.5f); } else if (e == eIron) { choose (o (0), 4, opt); choose (o (1), kIronMaterials, opt); choose (o (2), 4, opt); } else if (e == eStrings) { choose (o (1), 4, opt); choose (o (4), 3, opt); } else if (e == eBreath) choose (o (1), 3, opt * 0.6f);
                else if (e == eChoir) { choose (o (0), 4, opt); for (int k = 1; k < 3; ++k) choose (o (k), 5, opt); choose (o (3), 3, opt * 0.6f); } else if (e == eFlame) { choose (o (0), 11, opt); if (can (o (1)) && d.p (opt * 0.4f, o (1), 21)) s.st.set (o (1), (float) (d.i (3, o (1), 22) | d.i (3, o (1), 23) << 3)); } else if (e == eIdol) { choose (o (0), 2, opt * 0.5f); }
                if (e == eFlame) for (int k = 6; k < 10; ++k) if (can (layerP (l, k)) && d.p (0.7f * w, layerP (l, k), 21)) { static const float a[3] = { 0.5f, 1, 2 }, b[10] = { 0.5f, 1, 1, 2, 3, 4, 5, 7, 1.5f, 9 }; const auto& i = dialInfo (e, k); s.host[(size_t) layerP (l, k)] = unwarp (k == 6 ? a[d.i (3, 720, l)] : b[d.i (10, 720 + k, l)], i.lo, i.hi, i.centre); }
                if (e == eIdol && can (layerP (l, 9)) && d.p (0.6f * w, layerP (l, 9), 21)) { static const float a[6] = { -12, -5, 0, 7, 12, 19 }; s.host[(size_t) layerP (l, 9)] = (a[d.i (6, 730, l)] + 36) / 72; }
                if (can (layerP (l, lUniVoices)) && d.p (0.4f * w, 731, l)) { static const int a[4] = { 1, 1, 2, 3 }; s.host[(size_t) layerP (l, lUniVoices)] = (float) std::max (1, a[d.i (4, 732, l)]); }
            }
        }
        // a new layer has no life of its own yet in the parts that are locked: it takes the first old layer's envelope
        for (int l = 0; l < kLayers; ++l) if (s.used (l) && ! wasUsed[l]) for (int q = 0; q < kLayers; ++q) if (wasUsed[q]) { for (int p = lA; p <= lR; ++p) if (! s.st.locked (layerP (l, p))) s.host[(size_t) layerP (l, p)] = s.host[(size_t) layerP (q, p)]; break; }

        // ---- ties
        if (open (gTies))
        {
            int used[kLayers], n = 0; for (int l = 0; l < kLayers; ++l) if (s.used (l)) used[n++] = l; int have = 0; auto lockedTie = [&keep] (int k) { for (int p = 0; p < kTieP; ++p) if (keep.locked (tieP (k, p))) return true; for (int p = 0; p < kTieS; ++p) if (keep.locked (tieS (k, p))) return true; return false; };
            for (int k = 0; k < kTies; ++k) { auto& t = s.st.tie[(size_t) k]; if (! t.used() || lockedTie (k)) { have += t.used(); continue; } if (n >= 2 && (d.p (0.8f * w, 800, k) || ! s.used (t.from) || ! s.used (t.to))) { const int a = d.i (n, 801, k), b = (a + 1 + d.i (n - 1, 802, k)) % n, kind = d.i (kTieKinds, 803, k); setTie (s, k, used[a], used[b], kind, tieAmount (d, kind, k)); } else if (n < 2 || ! s.used (t.from) || ! s.used (t.to)) t = Tie {}; have += t.used(); }
            for (int k = 0; k < kTies && n >= 2 && have < 3; ++k) if (! s.st.tie[(size_t) k].used() && ! lockedTie (k)) { if (! d.p (0.9f * (w - 0.2f), 810, have)) break; const int a = d.i (n, 811, k), b = (a + 1 + d.i (n - 1, 812, k)) % n, kind = d.i (kTieKinds, 813, k); setTie (s, k, used[a], used[b], kind, tieAmount (d, kind, k)); ++have; }
        }
        // ---- filters
        for (int f = 0; f < 2; ++f)
        {
            if (can (filterS (f, gOn)) && d.p (0.5f * w, 820, f)) s.st.set (filterS (f, gOn), f == 0 || d.p (0.45f, 821, f) ? 1.0f : 0.0f);
            if (can (filterS (f, gType)) && d.p (0.75f * w, 822, f)) { static const int t[] = { 0, 1, 4, 5, 8, 0, 4, 2, 6, 11, 12, 16, 17, 20, 10, 3 }; const int was = s.geti (filterS (f, gType)), now = t[d.i (16, 823, f)]; if (now != was) { s.st.set (filterS (f, gType), (float) now); const int c = filterP (f, fCutoff); Span q; if (can (c) && musical (s, c, q)) s.host[(size_t) c] = vOf (c, q.lo + (q.hi - q.lo) * d.f (0.3f, 0.95f, 824, f)); } }
        }
        if (can (glob (uRouting))) choose (glob (uRouting), 2, 0.4f * w);
        // ---- effects
        for (int f = 0; f < kFx; ++f)
        {
            if (f == xTape) continue; const int c = fxOn (f); static const float on[kFx] = { 0.35f, 0.4f, 0.2f, 0.25f, 0.2f, 0, 0.35f, 0.18f, 0.2f, 0.55f }; const bool was = s.host[(size_t) c] > 0.5f; if (can (c) && d.p (0.7f * w, c, 31)) s.host[(size_t) c] = d.p (on[f], c, 32) ? 1.0f : 0.0f;
            const bool now = s.host[(size_t) c] > 0.5f; static const int kinds[kFx] = { 5, 3, 1, 1, 1, 1, 4, 1, 1, 5 }; if (now && kinds[f] > 1) choose (fxS (f, vA), kinds[f], opt * 0.8f);
            if (now && f == xDelay) for (int n = 0; n < 4; ++n) { const int t = delayLine (n, 0); static const float q[7] = { 0.25f, 0.33333f, 0.5f, 0.75f, 1, 1.5f, 2 }; if (can (t) && d.p (! was ? 1.0f : 0.8f * w, t, 33)) s.host[(size_t) t] = q[d.i (7, t, 34)]; }
        }
        // ---- the matrix: rows of an engine that is gone move something else
        if (open (gMatrix))
        {
            static const int src[] = { mEnv1 + 1, mEnv1 + 1, mLfo1, mLfo1, mLfo1 + 1, mRnd1, mSeq1, mVel, mMacro1, mMacro1 + 1, mMacro1 + 2, mWheel }; int have = 0;
            auto dest = [&] (int k) -> int { int used[kLayers], n = 0; for (int l = 0; l < kLayers; ++l) if (s.used (l)) used[n++] = l; if (n == 0) return -1; const int l = used[d.i (n, 831, k)]; if (d.p (0.6f, 832, k)) for (int a = 0; a < 6; ++a) { const int q = d.i (kDials, 833 + a, k); Span z; if (dialSpan (s.engine (l), s.geti (layerS (l, sOpt)), q, z)) return layerP (l, q); }
                for (int f = 0; f < 2; ++f) if (s.geti (filterS (f, gOn)) && d.p (0.6f, 840 + f, k)) return filterP (f, fCutoff); for (int t = 0; t < kTies; ++t) if (s.st.tie[(size_t) t].used() && d.p (0.4f, 850 + t, k)) return tieP (t, yAmount); return layerP (l, lPan); };
            for (int k = 0; k < kRows; ++k)
            {
                auto& r = s.st.row[(size_t) k]; const bool lk = keep.locked (pRows + k), gone = r.used() && ! md::rowLives (r, s.st); if (lk) { have += r.used(); continue; }
                const bool add = ! r.used() && have < 6 && k < 8 && d.p (0.85f * (w - 0.25f), 860, k); if (! add && ! gone && ! (r.used() && d.p (0.6f * w, 861, k))) { have += r.used(); continue; } const int to = dest (k); if (to < 0) { r = Row {}; continue; }
                const bool replaced = ! r.used() || gone; Row q; q.source = (std::int16_t) (r.used() && ! add ? (d.p (w, 862, k) ? src[d.i (12, 863, k)] : r.source) : src[d.i (12, 863, k)]); q.dest = (std::int16_t) to; q.on = true; q.engine = to < pFilters && to % kLayerP < kDials ? (std::int8_t) s.engine (to / kLayerP) : (std::int8_t) -1; r = q; ++have; if (replaced || d.p (w, 864, k)) s.host[(size_t) (pRows + k)] = d.f (10, 45, 865, k) * (d.p (0.35f, 866, k) ? -1.0f : 1.0f);
            }
        }
        // ---- LFO shapes, steps
        for (int n = 0; n < 6; ++n) if (can (lfoS (n, hShape)) && s.geti (lfoS (n, hShape)) != 0 && d.p (0.6f * w, 870, n)) s.st.set (lfoS (n, hShape), (float) (1 + d.i (4, 871, n)));
        for (int n = 0; n < 2; ++n) { if (can (seqS (n, qSteps)) && d.p (0.6f * w, 872, n)) { static const int q[5] = { 4, 6, 8, 12, 16 }; s.st.set (seqS (n, qSteps), (float) q[d.i (5, 873, n)]); } if (open (gModulators)) for (int i = 0; i < 64; ++i) { auto& v = s.st.seq[(size_t) n][(size_t) i].value; const float lo = s.geti (seqS (n, qBoth)) ? -1.0f : 0.0f; v = std::max (lo, std::min (1.0f, d.p (0.8f * w, 880 + n, i) ? d.f (lo, 1, 882 + n, i) : v + (v != 0 || w > 0.3f ? reach_ * 0.4f * (2 * d.u (884 + n, i) - 1) : 0.0f))); } }
        // ---- players: only what is switched on
        if (open (gPlayers)) { if (s.geti (glob (uArpOn))) { choose (glob (uArpOrder), 5, 0.6f * reach_); if (can (glob (uArpOct)) && d.p (0.4f * reach_, 890)) s.st.set (glob (uArpOct), (float) (1 + d.i (3, 891))); if (s.geti (glob (uStepOn))) Players::randomise (s.st.pattern[(size_t) std::max (0, std::min (kPatterns - 1, s.geti (glob (uPattern))))], seed, reach_ * 0.6f); } if (s.geti (glob (uChordOn))) { choose (glob (uVoicing), 4, 0.6f * reach_); choose (glob (uStrumDir), 4, 0.5f * reach_); } }
        if (open (gGesture)) varyGesture (s.st.gesture, seedOf (seed, 5), reach_, { true, true, false, false });      // its length and its pitch stay
        if (open (gFlight) && s.st.flight.on) varyFlight (s.st.flight, seedOf (seed, 6), reach_);

        // ---- every continuous control
        const float chance = std::min (1.0f, 0.3f + 1.1f * reach_);
        for (int c = 0; c < kNumControls; ++c) { Span q; if (control (c).kind != 0 || ! can (c) || ! musical (s, c, q)) continue; if (c < pFilters && ! wasUsed[c / kLayerP] && c % kLayerP == lLevel) continue; if (! d.p (chance, c)) continue; s.set (c, vOf (c, moved (d, c, nOf (c, s.get (c)), q, reach_))); }
        // one character for all amps when the sound is new: struck, played, swelling or held
        if (open (gEnvelopes) && w > 0.4f) { const int kind = d.i (4, 900); for (int l = 0; l < kLayers; ++l) if (s.used (l)) { static const Span A[4] = { { 0.0005f,0.004f }, { 0.002f,0.03f }, { 0.25f,0.9f }, { 0.02f,0.2f } }, D[4] = { { 0.25f,2.5f }, { 0.2f,1.5f }, { 0.5f,3 }, { 0.5f,3 } }, S[4] = { { 0,25 }, { 40,85 }, { 65,100 }, { 75,100 } }, R[4] = { { 0.15f,1.5f }, { 0.08f,0.4f }, { 0.5f,2 }, { 0.2f,1 } }; auto put = [&] (int p, Span q) { const int c = layerP (l, p); if (can (c)) s.host[(size_t) c] = d.f (q.lo, q.hi, 901 + p, l); }; put (lA, A[kind]); put (lD, D[kind]); put (lS, S[kind]); put (lR, R[kind]); } }
        text::clean (s.st); for (int c = 0; c < kNumControls; ++c) if (keep.locked (c) || (groupOf (c) >= 0 && keep.lockedGroup (groupOf (c)))) if (c >= kNumParams) s.st.set (c, keep.get (c));
    }
    // the rest of what a variation may change: times by up to half an octave, pitch by up to two semitones, the gesture. Each only when wanted and not locked
    struct Extra { bool time = true, pitch = true, gesture = true; };
    inline float shift (Sound& s, std::uint32_t seed, float reach_, Extra x)                     // returns what the length of a held note is multiplied by
    {
        const Dice d { seedOf (seed, 9) }; const float a = md::clip01 (reach_), t = x.time ? std::exp2 (0.5f * a * (2 * d.u (1) - 1)) : 1.0f, p = x.pitch ? 200 * a * (2 * d.u (2) - 1) : 0.0f; auto by = [&] (int c, float m) { if (! isFree (s.st, c)) return; const auto& i = control (c); s.set (c, std::max (i.lo, std::min (i.hi, s.get (c) * m))); };
        if (x.time) { for (int l = 0; l < kLayers; ++l) for (int k : { (int) lA, (int) lD, (int) lR }) by (layerP (l, k), t); for (int e = 1; e < 4; ++e) for (int k : { (int) nDelay, (int) nA, (int) nHold, (int) nD, (int) nR }) by (envP (e, k), t); }
        if (x.pitch && ! s.st.gesture.on) for (int l = 0; l < kLayers; ++l) if (s.used (l) && ! s.st.locked (layerP (l, lFine)) && ! s.st.locked (layerP (l, lSemi))) { const float c = std::max (-1300.0f, std::min (1300.0f, 100 * std::round (s.get (layerP (l, lSemi))) + s.get (layerP (l, lFine)) + p)), semi = std::max (-12.0f, std::min (12.0f, std::round (c / 100))); s.set (layerP (l, lSemi), semi); s.set (layerP (l, lFine), std::max (-100.0f, std::min (100.0f, c - 100 * semi))); }
        if (s.st.gesture.on && ! s.st.lockedGroup (gGesture)) varyGesture (s.st.gesture, seedOf (seed, 5), a, { ! x.time, ! x.pitch, ! x.gesture, ! x.gesture });
        return t;
    }

    //========================================================================== cross
    enum Part { cEngines, cTies, cFilters, cEffects, cMods, cMacros, kParts };                // each 0 = from A, 1 = mix, 2 = from B
    inline const char* const kPartName[kParts] = { "Engines", "Ties", "Filters", "Effects", "Modulators", "Macros" };
    inline void copyLayer (Sound& to, int t, const Sound& from, int f)
    {
        const auto a = (size_t) t, b = (size_t) f; for (int i = 0; i < kLayerP; ++i) to.host[(size_t) layerP (t, i)] = from.host[(size_t) layerP (f, i)]; for (int i = 0; i < kLayerS; ++i) to.st.set (layerS (t, i), from.st.get (layerS (f, i))); for (int k = 0; k < 2; ++k) to.st.set (layerSend (t, k), from.st.get (layerSend (f, k))); to.st.set (layerTone (t), from.st.get (layerTone (f)));
        to.st.sound[a] = from.st.sound[b]; to.st.zone[a] = from.st.zone[b]; to.st.nZones[a] = from.st.nZones[b]; to.st.layerCurve[a] = from.st.layerCurve[b]; to.st.opEnv[a] = from.st.opEnv[b]; to.st.sliceFx[a] = from.st.sliceFx[b]; to.st.drawn[a] = from.st.drawn[b]; to.st.slice[a] = from.st.slice[b]; to.st.nSlices[a] = from.st.nSlices[b];
    }
    inline Sound cross (const Sound& A, const Sound& B, const std::array<int, kParts>& pick, float fromA, std::uint32_t seed, int child)
    {
        Sound s = A; const Dice d { seedOf (seed, child) }; auto lib = std::make_shared<Lib>(); for (const auto* q : { &A, &B }) if (q->lib) lib->insert (q->lib->begin(), q->lib->end()); s.lib = lib; const State& keep = A.st;
        auto fromB = [&] (Part p, int i) { return pick[(size_t) p] == 2 || (pick[(size_t) p] == 1 && d.u (100 + p, i) >= fromA); }; auto range = [&] (int a, int b, bool take, bool mix, int salt) { for (int c = a; c < b; ++c) { if (keep.locked (c)) continue; const float x = A.get (c), y = B.get (c); if (mix && control (c).kind == 0) s.set (c, vOf (c, nOf (c, x) + (nOf (c, y) - nOf (c, x)) * md::clip01 (1 - fromA + 0.5f * (d.u (200, salt) - 0.5f)))); else s.set (c, take ? y : x); } };
        for (int l = 0; l < kLayers; ++l)
        {
            bool b = fromB (cEngines, l); const bool a1 = A.used (l), b1 = B.used (l); if (pick[cEngines] == 1 && a1 != b1 && (b ? ! b1 : ! a1) && d.p (0.5f, 110, l)) b = ! b; if (b) copyLayer (s, l, B, l);
            if (pick[cEngines] == 1 && a1 && b1 && A.engine (l) == B.engine (l) && A.geti (layerS (l, sOpt)) == B.geti (layerS (l, sOpt))) range (layerP (l, 0), layerP (l, kDials), b, true, l);
        }
        if (s.layers() == 0) for (int l = 0; l < kLayers; ++l) if (A.used (l) || B.used (l)) copyLayer (s, l, A.used (l) ? A : B, l);
        for (int k = 0; k < kTies; ++k) { const bool b = fromB (cTies, k); const Sound& q = b ? B : A; s.st.tie[(size_t) k] = q.st.tie[(size_t) k]; range (tieP (k, 0), tieP (k, kTieP), b, false, 0); range (tieS (k, 0), tieS (k, kTieS), b, false, 0); auto& t = s.st.tie[(size_t) k]; if (t.used() && (! s.used (t.from) || ! s.used (t.to))) t = Tie {}; }
        for (int f = 0; f < 2; ++f) { const bool b = fromB (cFilters, f), same = pick[cFilters] == 1 && A.geti (filterS (f, gType)) == B.geti (filterS (f, gType)); range (filterP (f, 0), filterP (f, kFilterP), b, same, 20 + f); range (filterS (f, 0), filterS (f, kFilterS), b, false, 0); } range (pFilterBalance, pFilterBalance + 1, fromB (cFilters, 2), false, 0); range (glob (uRouting), glob (uRouting) + 1, fromB (cFilters, 2), false, 0);
        for (int f = 0; f < kFx; ++f) { const bool b = fromB (cEffects, f), same = pick[cEffects] == 1 && A.geti (fxOn (f)) && B.geti (fxOn (f)) && A.geti (fxS (f, vA)) == B.geti (fxS (f, vA)); range (fxOn (f), fxOn (f) + 1, b, false, 0); range (fxP (f, 0), fxP (f, kFxDials[f]), b, same, 30 + f); range (fxM (f, 0), fxM (f, kFxMore[f]), b, false, 0); range (fxS (f, 0), fxS (f, kFxS), b, false, 0); if (f == xEq) range (sEqType, sEqType + 16, b, false, 0); }
        const bool fb = pick[cEffects] == 2 || (pick[cEffects] == 1 && fromA < 0.5f); if (fb) { s.st.fxOrder = B.st.fxOrder; s.st.fxSendAt = B.st.fxSendAt; s.st.fxReturnAt = B.st.fxReturnAt; } range (pSendA, pFxOut + 1, fb, false, 0);
        for (int e = 1; e < 4; ++e) { const bool b = fromB (cMods, e); range (envP (e, 0), envP (e, kEnvP), b, false, 0); range (envS (e, 0), envS (e, 2), b, false, 0); s.st.env[(size_t) e] = (b ? B : A).st.env[(size_t) e]; } for (int n = 0; n < 6; ++n) { const bool b = fromB (cMods, 10 + n); range (lfoP (n, 0), lfoP (n, kLfoP), b, false, 0); range (lfoS (n, 0), lfoS (n, kLfoS), b, false, 0); s.st.lfo[(size_t) n] = (b ? B : A).st.lfo[(size_t) n]; }
        for (int n = 0; n < 2; ++n) { const bool b = fromB (cMods, 20 + n), c = fromB (cMods, 24 + n); range (rndS (n, 0), rndS (n, kRndS), b, false, 0); range (seqS (n, 0), seqS (n, kSeqS), c, false, 0); s.st.seq[(size_t) n] = (c ? B : A).st.seq[(size_t) n]; }
        for (int m = 0; m < 8; ++m) { const bool b = fromB (cMacros, m); range (pMacros + m, pMacros + m + 1, b, pick[cMacros] == 1, 40 + m); s.st.macroName[(size_t) m] = (b ? B : A).st.macroName[(size_t) m]; }
        int at = 0; std::array<Row, kRows> rows {}; std::array<float, kRows> amount {}; for (const auto* q : { &A, &B }) for (int k = 0; k < kRows && at < kRows; ++k)      // a row comes along when its source does and what it moves is still there
        { const auto& r = q->st.row[(size_t) k]; if (! r.used()) continue; const bool b = q == &B, macro = familyOf (r.source) == famMacro; const Part p = macro ? cMacros : cMods; const int i = macro ? r.source - mMacro1 : r.source >= mSeq1 && r.source < mSeq1 + 2 ? 24 + r.source - mSeq1 : r.source >= mRnd1 && r.source < mRnd1 + 2 ? 20 + r.source - mRnd1 : r.source >= mLfo1 && r.source < mLfo1 + 6 ? 10 + r.source - mLfo1 : r.source >= mEnv1 && r.source < mEnv1 + 4 ? r.source - mEnv1 : 30 + k; if (fromB (p, i) != b || ! md::rowLives (r, s.st)) continue; rows[(size_t) at] = r; amount[(size_t) at++] = q->host[(size_t) (pRows + k)]; }
        s.st.row = rows;
        // the flight: B's when everything is B's, A's when everything is A's, else either (one that is on rather than one that is off)
        if (! keep.lockedGroup (gFlight))
        {
            bool allA = true, allB = true; for (int p : pick) { allA = allA && p == 0; allB = allB && p == 2; }
            const bool b = allB || (! allA && (A.st.flight.on != B.st.flight.on ? B.st.flight.on : d.u (130) >= fromA)); if (b) s.st.flight = B.st.flight;
            if (! allA && ! allB && s.st.flight.on && child > 0) varyFlight (s.st.flight, seedOf (seed, child, 6), 0.12f * (float) child);
        }
        for (int k = 0; k < kRows; ++k) s.host[(size_t) (pRows + k)] = amount[(size_t) k]; bool mixed = false; for (int p : pick) mixed = mixed || p == 1; text::keepSetup (A.st, s.st); text::clean (s.st); if (! mixed && child > 0) roll (s, seedOf (seed, child, 3), 0.12f * (float) child); return s;      // nothing to mix: the four differ by a small roll
    }

    //========================================================================== playing it offline
    struct Score
    {
        struct Ev { double at = 0; int type = 1, ch = 1, a = 0, b = 0; float v = 0; };         // seconds; types as in Dsp::midiEvent, and: 20 play the gesture, 21 stop it, 22 a host parameter a takes v, 23 the transport (a: playing, v: bpm, b: ppq * 1000), 24 states[a]
        std::vector<Ev> ev; double length = 1, tail = 8; bool until = true;                    // length: at least this long; then until it is silent, tail at most
        std::vector<std::shared_ptr<const Sound>> states;
        // the Play button: the gesture, the flight's length when a flight is on (Dsp stands a held note in for a gesture that is off)
        static Score play (const State& st, double tail = 8)
        {
            Gesture g = st.gesture; const bool fly = st.flight.on && st.flight.n > 0; const double run = fly ? flightRunSeconds (st.flight) : 0;
            if (fly && ! g.on) { g.seconds = (float) run; g.ends = st.flight.loop ? 1 : 0; }
            Score s = gesture (g, tail); s.length = std::max (s.length, run); return s;
        }
        static Score notes (std::vector<int> n, double hold, int vel = 100, double tail = 8) { Score s; for (int k : n) { s.ev.push_back ({ 0, 1, 1, k, vel }); s.ev.push_back ({ hold, 2, 1, k, 0 }); } s.length = hold; s.tail = tail; s.sort(); return s; }
        static Score gesture (const Gesture& g, double tail = 8) { Score s; s.ev.push_back ({ 0, 20 }); s.length = g.seconds; if (g.ends != 0) s.ev.push_back ({ g.seconds, 21 }); s.tail = tail; return s; }
        void sort() { std::stable_sort (ev.begin(), ev.end(), [] (const Ev& a, const Ev& b) { return a.at < b.at; }); }
    };
    // hit: where a flight passes nearest, in samples (-1: no flight, or not in this clip); turn: a looping flight's period in samples
    struct Clip { double sr = 48000; std::vector<std::vector<float>> ch; float gainDb = 0; long long hit = -1, turn = 0; size_t size() const { return ch.empty() ? 0 : ch[0].size(); } double seconds() const { return (double) size() / sr; } };
    struct Setup { double sr = 48000; bool best = false; int voices = 0; sk::OutMode mode = sk::OutMode::stereo; double lfe = 0; std::uint32_t seed = 1; double bpm = 120; double hitAt = -1; };

    class Renderer                                                                            // one per thread
    {
    public:
        Dsp d; const Flag* cancel = nullptr; std::atomic<float>* progress = nullptr;
        Renderer() { d.loadSays = 0; }
        bool stopped() const { return cancel != nullptr && cancel->load (std::memory_order_relaxed); }
        // false: cancelled or not a finite sound
        bool render (const Sound& s, const Score& sc, const Setup& u, Clip& out)
        {
            hand (s, u); d.setOffline (u.best); if (u.sr != rate || d.needsPrepare()) { d.prepare (u.sr); rate = u.sr; } h = s.host; d.setParams (h.data()); d.setOutput (u.mode, u.lfe); d.regenerate (u.seed); d.restart();
            double o[8]; for (int i = 0; i < 2 * kBlock; ++i) d.process (0, 0, o); d.service(); d.regenerate (u.seed); d.restart(); d.setParams (h.data());     // the first blocks tell how many unison voices are wanted
            const int nc = u.mode == sk::OutMode::stereo ? 2 : u.mode == sk::OutMode::surround51 ? 6 : 8; out.sr = u.sr; out.gainDb = 0; out.ch.assign ((size_t) nc, {}); const long lat = d.getLatencySamples(), held = (long) std::lround (sc.length * u.sr), most = held + (long) (sc.tail * u.sr);
            const auto swell = swellData (s); const long least = swell != nullptr && swell->sound->sr > 0 ? std::max (held, std::min (most, (long) (((double) swell->sound->L.size() / swell->sound->sr + 0.5) * u.sr))) : held;      // a quiet start of a swell is not the end for (auto& c : out.ch) c.reserve ((size_t) std::min (most, least + (long) u.sr));
            size_t e = 0; double bpm = u.bpm, ppq = 0; bool playing = false; long quiet = 0; float peak = 0; const long hush = (long) (0.25 * u.sr);
            for (long i = 0; i < most + lat; ++i)
            {
                if ((i & 1023) == 0) { if (stopped()) return false; d.service(); if (progress != nullptr) progress->store (std::min (0.99f, (float) i / (float) (least + std::min (most - least, (long) (1.5 * u.sr))))); }
                while (e < sc.ev.size() && std::lround (sc.ev[e].at * u.sr) <= i) { const auto& v = sc.ev[e++]; if (v.type == 20) d.play (true); else if (v.type == 21) d.play (false); else if (v.type == 22) { if (v.a >= 0 && v.a < kNumParams) { h[(size_t) v.a] = v.v; dirty = true; } } else if (v.type == 23) { playing = v.a != 0; if (v.v > 0) bpm = v.v; ppq = v.b * 0.001; } else if (v.type == 24) { if (v.a >= 0 && v.a < (int) sc.states.size()) hand (*sc.states[(size_t) v.a], u); } else d.midiEvent (v.type, v.ch, v.a, v.b); }
                if (dirty) { d.setParams (h.data()); dirty = false; } if ((i & 31) == 0 || i == 0) d.setTransport (bpm, ppq, playing); if (playing) ppq += bpm / (60 * u.sr);
                d.process (0, 0, o); float m = 0; for (int c = 0; c < nc; ++c) { if (! std::isfinite (o[c])) return false; m = std::max (m, (float) std::fabs (o[c])); } if (i < lat) continue; for (int c = 0; c < nc; ++c) out.ch[(size_t) c].push_back ((float) o[c]);
                peak = std::max (peak, m); quiet = m > std::max (3.0e-5f, 1.0e-4f * peak) ? 0 : quiet + 1; if (i - lat >= least && e >= sc.ev.size() && quiet > hush) break;
            }
            mark (s.st, sc, out);
            if (u.hitAt >= 0 && out.hit < 0) for (const auto& v : sc.ev) if (v.type == 1 || v.type == 20) { const long long at = std::llround ((v.at + u.hitAt) * out.sr); if (at >= 0 && at < (long long) out.size()) out.hit = at; break; }      // where the event's strike lies, for the hit marker of a file
            if (d.badBlocks() > 0) return false; if (progress != nullptr) progress->store (1); return true;
        }
    private:
        static void mark (const State& st, const Score& sc, Clip& c)
        {
            c.hit = -1; c.turn = 0; if (! st.flight.on || st.flight.n <= 0) return;
            for (const auto& e : sc.ev) if (e.type == 1 || e.type == 20)      // the first note, or Play, starts it
            {
                const long long at = std::llround ((e.at + planFlight (st.flight).main) * c.sr); if (at < (long long) c.size()) c.hit = at;
                if (st.flight.loop) c.turn = std::llround (flightRunSeconds (st.flight) * c.sr); return;
            }
        }
        double rate = 0; Host h {}; bool dirty = false; std::array<std::shared_ptr<const LayerData>, kLayers> data {};
        void hand (const Sound& s, const Setup& u)
        {
            State st = s.st; if (u.voices > 0) st.set (glob (uVoices), std::min ((float) u.voices, st.get (glob (uVoices)))); for (int l = 0; l < kLayers; ++l) { if (s.engine (l) == eCodex && s.geti (layerS (l, sOpt)) < SpiritCodex::kTables) SpiritCodex::buildTable (s.geti (layerS (l, sOpt))); if (s.used (l)) d.setLayer (l, layerData (s, l)); }
            d.setSwell (swellData (s));
            d.setState (st);
        }
    };

    //========================================================================== measuring
    struct Level { float lufs = -120, moment = -120, peak = -120; };                          // LUFS over the loudest 3 s (or the whole when shorter), the loudest 0.4 s, dBFS
    inline float dB (double x) { return (float) (20 * std::log10 (std::max (1e-6, x))); }
    inline Level measure (const Clip& c, size_t from = 0, size_t to = ~(size_t) 0)
    {
        Level v; to = std::min (to, c.size()); if (to <= from) return v; const size_t n = to - from; const int hop = std::max (1, (int) (0.05 * c.sr)); std::vector<double> e (n / (size_t) hop + 1, 0.0); double pk = 0;
        for (size_t k = 0; k < c.ch.size(); ++k)
        {
            if (c.ch.size() > 2 && k == 3) continue; const double w = c.ch.size() > 2 && k > 3 ? 1.41 : 1;      // ITU-R BS.1770: a high shelf, then a high-pass
            struct Bq { double b0, b1, b2, a1, a2, x1 = 0, x2 = 0, y1 = 0, y2 = 0; double run (double x) { const double y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2; x2 = x1; x1 = x; y2 = y1; y1 = y; return y; } }; Bq p, q;
            { const double K = std::tan (3.14159265358979 * 1681.974450955533 / c.sr), Vh = std::pow (10.0, 3.999843853973347 / 20), Vb = std::pow (Vh, 0.4996667741545416), Q = 0.7071752369554196, a0 = 1 + K / Q + K * K; p = { (Vh + Vb * K / Q + K * K) / a0, 2 * (K * K - Vh) / a0, (Vh - Vb * K / Q + K * K) / a0, 2 * (K * K - 1) / a0, (1 - K / Q + K * K) / a0 }; }
            { const double K = std::tan (3.14159265358979 * 38.13547087602444 / c.sr), Q = 0.5003270373238773, a0 = 1 + K / Q + K * K; q = { 1, -2, 1, 2 * (K * K - 1) / a0, (1 - K / Q + K * K) / a0 }; }
            for (size_t i = 0; i < n; ++i) { const double x = c.ch[k][from + i], y = q.run (p.run (x)); e[i / (size_t) hop] += w * y * y; pk = std::max (pk, std::fabs (x)); }
        }
        auto best = [&] (int hops) { double s = 0, m = 0; const int N = (int) e.size(), H = std::min (hops, N); for (int i = 0; i < N; ++i) { s += e[(size_t) i]; if (i >= H) s -= e[(size_t) (i - H)]; m = std::max (m, s); } const double len = std::min ((double) n, (double) H * hop); return (float) (-0.691 + 10 * std::log10 (std::max (1e-12, m / len))); };
        v.lufs = best (60); v.moment = best (8); v.peak = dB (pk); return v;
    }

    // What a sound is played with when it is only looked at: its own gesture, or one key held long enough for its attack.
    inline Score trial (const Sound& s, double most = 2) { if (s.st.gesture.on) { auto q = Score::gesture (s.st.gesture, 0.4); q.length = std::min (q.length, most); return q; } float a = 0; for (int l = 0; l < kLayers; ++l) if (s.used (l)) a = std::max (a, s.get (layerP (l, lA)) + s.get (layerS (l, sDelay))); return Score::notes ({ 60 }, std::max (0.6, std::min (most, 0.5 + 1.2 * a)), 100, 0.4); }
    inline Setup quick() { Setup u; u.voices = 6; return u; }
    constexpr float kSilent = -50;                                                            // LUFS of the loudest 0.4 s

    // Brings the layers of a new sound to `want` (loudest 0.4 s, LUFS). Main and Effects output are never touched. False: silent, broken, or out of reach.
    inline bool fit (Renderer& r, Sound& s, float want, Clip* heard = nullptr)
    {
        want = std::max (-34.0f, std::min (-9.0f, want)); Clip c; Clip& o = heard != nullptr ? *heard : c;
        for (int go = 0; go < 4; ++go)
        {
            if (! r.render (s, trial (s), quick(), o)) return false; const auto v = measure (o); if (v.moment < kSilent) return false; const float by = want - v.moment; if (std::fabs (by) < 1.5f && v.peak < -0.2f) return true; if (go == 3) return std::fabs (by) < 4;
            bool any = false; for (int l = 0; l < kLayers; ++l) if (s.used (l) && ! s.st.locked (layerP (l, lLevel)) && ! s.st.lockedGroup (gMixPad)) { auto& x = s.host[(size_t) layerP (l, lLevel)]; const float y = std::max (-60.0f, std::min (6.0f, x + std::max (-30.0f, std::min (24.0f, by)))); any = any || y != x; x = y; }
            if (! any) { bool held = s.st.lockedGroup (gMixPad); for (int l = 0; l < kLayers; ++l) held = held || (s.used (l) && s.st.locked (layerP (l, lLevel))); return by > -3 && by < (held ? 12 : 4); }      // locked levels: quieter is taken, louder is not
        }
        return false;
    }
    // Rolls until one is good: attempt 0, 1, 2 ... of the seed. What comes back depends only on the sound, the seed and reach.
    inline bool rollGood (Renderer& r, const Sound& from, std::uint32_t seed, float reach_, Sound& out, float want, Clip* heard = nullptr, int tries = 40)
    { for (int k = 0; k < tries; ++k) { if (r.stopped()) return false; out = from; roll (out, k == 0 ? seed : seedOf (seed, 1000 + k), k < 12 ? reach_ : reach_ * 0.6f); if (fit (r, out, want, heard)) return true; } return false; }

    //========================================================================== a file from a clip
    inline void trim (Clip& c, double head = 0.001, double tail = 0.02)                       // below -60 dB of its peak in front, -66 behind
    {
        float pk = 0; for (const auto& k : c.ch) for (float x : k) pk = std::max (pk, std::fabs (x)); if (pk <= 0) return; const size_t n = c.size(); size_t a = n, b = 0; for (const auto& k : c.ch) { size_t i = 0; while (i < n && std::fabs (k[i]) < pk * 0.001f) ++i; a = std::min (a, i); size_t j = n; while (j > 0 && std::fabs (k[j - 1]) < pk * 0.0005f) --j; b = std::max (b, j); }
        const auto h = (size_t) (head * c.sr), t = (size_t) (tail * c.sr); a = a > h ? a - h : 0; b = std::min (n, b + t); if (b <= a) return; for (auto& k : c.ch) k = std::vector<float> (k.begin() + (long) a, k.begin() + (long) b);
        if (c.hit >= 0) { c.hit = std::max (0LL, c.hit - (long long) a); if (c.hit >= (long long) (b - a)) c.hit = -1; }      // a hit in the trimmed silence is the first sample
    }
    inline void fades (Clip& c, double in, double out) { const size_t n = c.size(), a = std::min (n / 4, (size_t) (in * c.sr)), b = std::min (n / 4, (size_t) (out * c.sr)); for (auto& k : c.ch) { for (size_t i = 0; i < a; ++i) k[i] *= 0.5f - 0.5f * std::cos (3.14159265f * (float) i / (float) a); for (size_t i = 0; i < b; ++i) k[n - 1 - i] *= 0.5f - 0.5f * std::cos (3.14159265f * (float) i / (float) b); } }
    inline void scale (Clip& c, float g) { for (auto& k : c.ch) for (auto& x : k) x *= g; }
    inline void limit (Clip& c, float ceilingDb) { wdn::TruePeakLimiter l; l.prepare (c.sr, 5.0, 60); l.setCeiling (std::pow (10.0, ceilingDb / 20)); const int nc = (int) c.ch.size(); const size_t lat = (size_t) l.latency(), n = c.size(); double io[8]; for (size_t i = 0; i < n + lat; ++i) { for (int k = 0; k < nc; ++k) io[k] = i < n ? c.ch[(size_t) k][i] : 0; l.process (io, nc); if (i >= lat) for (int k = 0; k < nc; ++k) c.ch[(size_t) k][i - lat] = (float) io[k]; } }
    inline bool finish (Clip& c, float lufs)                                                  // trimmed, faded, at this loudness, peaks at -1 dBFS at most; false when it cannot be brought within 0.8 dB
    {
        trim (c); fades (c, 0.0015, std::min (0.03, 0.1 * c.seconds())); if (measure (c).moment < kSilent) return false; const Clip raw = c; float g = 0; for (int k = 0; k < 6; ++k) { const float off = lufs - measure (c).lufs; if (k > 0 && std::fabs (off) < 0.3f) break; g += off; if (g > 36) return false; c = raw; scale (c, std::pow (10.0f, g / 20)); if (measure (c).peak > -4.5f) limit (c, -1.2f); }      // (the peak between samples can stand above the samples; limit leaves what stays under untouched)
        c.gainDb = g; return std::fabs (lufs - measure (c).lufs) < 0.8f && measure (c).peak < -0.5f;
    }

    //========================================================================== variation sets
    struct SetPlan { std::uint32_t seed = 1; float reach_ = 0.3f, hold = 1, lufs = -18; int note = 60; Extra extra; Setup setup; bool holdDelays = false; };      // holdDelays: every layer starts where it did, so the hit keeps its frame
    inline std::uint32_t slotSeed (const SetPlan& p, int slot, int turn) { return seedOf (p.seed, slot, turn); }
    inline Score planScore (const Sound& s, const SetPlan& p, float stretch = 1) { if (s.st.gesture.on) return Score::play (s.st); const double run = s.st.flight.on && s.st.flight.n > 0 ? flightRunSeconds (s.st.flight) : 0.0; return Score::notes ({ p.note }, std::max ((double) (p.hold * stretch), run)); }
    inline void aim (Renderer& r, const Sound& s, SetPlan& p) { Clip c; if (r.render (s, planScore (s, p), p.setup, c)) { trim (c); const auto v = measure (c); if (v.lufs > kSilent) p.lufs = std::max (-36.0f, std::min (-18.0f, v.lufs - 4 - v.peak)); } }      // as loud as the sound itself with its peak at -4 dBFS, -18 LUFS at most (the presets' own loudness)
    // slot `slot` in its `turn`th reroll. The same plan and sound give the same samples on any thread, in any order.
    inline bool vary (Renderer& r, const Sound& from, const SetPlan& p, int slot, int turn, Clip& c, Sound* made = nullptr)
    {
        const auto first = slotSeed (p, slot, turn); for (int k = 0; k < 10; ++k) { if (r.stopped()) return false; Sound s = from; const auto sd = k == 0 ? first : seedOf (first, 2000 + k); const float f = k < 7 ? p.reach_ : p.reach_ * 0.4f; roll (s, sd, f); const float t = shift (s, sd, f, p.extra); if (p.holdDelays) for (int l = 0; l < kLayers; ++l) s.st.set (layerS (l, sDelay), from.st.get (layerS (l, sDelay))); if (! p.extra.time) s.st.flight.seconds = from.st.flight.seconds; if (s.st.gesture.on && ! p.extra.gesture) { const auto secs = s.st.gesture.seconds; const auto pitch = s.st.gesture.pitch; s.st.gesture = from.st.gesture; if (p.extra.time) s.st.gesture.seconds = secs; if (p.extra.pitch) s.st.gesture.pitch = pitch; } if (made != nullptr) *made = s; auto u = p.setup; if (u.hitAt >= 0 && ! p.holdDelays) u.hitAt = marks::hitSeconds ([&s] (int c) { return s.get (c); }, s.st, u.bpm);      // where this one strikes, not the sound it came from
            if (r.render (s, planScore (s, p, t), u, c) && finish (c, p.lufs)) return true; } return false;
    }

    // A loop of `seconds` cut from a longer sound: lead is left out, what follows the loop is faded into its beginning, so the end runs into the start as the sound itself went on.
    inline bool cutLoop (Clip& c, double lead, double seconds, double cross = 0.25, bool find = true)
    {
        const size_t a = (size_t) std::lround (lead * c.sr); size_t n = (size_t) std::lround (seconds * c.sr); size_t x = std::min (n / 2, (size_t) (cross * c.sr)); if (c.size() < a + n + x + 1) return false;
        if (find)      // up to 25 ms longer or shorter, where the two stretches are most alike; never when the length has to be in time
        { const int win = (int) std::min (x, (size_t) (0.05 * c.sr)), reach = (int) std::min ({ (double) (n / 8), 0.025 * c.sr, (double) (c.size() - a - n - x - 1) }); double top = -2; int at = 0; const auto& y = c.ch[0]; const auto& y2 = c.ch.size() > 1 ? c.ch[1] : y; for (int o = -reach; o <= reach; ++o) { double s = 0, p = 1e-12, q = 1e-12; for (int i = 0; i < win; i += 2) { const size_t j = a + (size_t) i, k = (size_t) ((long) (a + n) + o + i); const double u = y[j] + 0.7 * y2[j], v = y[k] + 0.7 * y2[k]; s += u * v; p += u * u; q += v * v; } const double r = s / std::sqrt (p * q); if (r > top + 1e-9) { top = r; at = o; } } n = (size_t) ((long) n + at); }
        double s = 0, p = 1e-12, q = 1e-12; for (size_t i = 0; i < x; ++i) { const double u = c.ch[0][a + i], v = c.ch[0][a + n + i]; s += u * v; p += u * u; q += v * v; } const double like = std::max (0.0, std::min (1.0, s / std::sqrt (p * q)));      // the more alike, the nearer to a straight fade; unlike sounds keep their power
        for (auto& k : c.ch) { std::vector<float> o ((size_t) n); for (size_t i = 0; i < n; ++i) { float v = k[a + i]; if (i < x) { const double t = (double) i / (double) x, in = t, ou = 1 - t, g = 1 / std::sqrt (in * in + ou * ou + 2 * like * in * ou); v = (float) (g * (in * v + ou * k[a + n + i])); } o[i] = v; } k = std::move (o); }
        if (c.hit >= 0) { long long h = c.hit - (long long) a; if (c.turn > 0) { h %= c.turn; if (h < 0) h += c.turn; } c.hit = h >= 0 && h < (long long) n ? h : -1; }
        return true;
    }

    //========================================================================== Similar
    struct Features { std::array<float, 24> band {}; std::array<float, 16> shape {}; float centre = 0, moves = 0, noise = 0, attack = 0, length = 0, width = 0; unsigned engines = 0; bool ok = false; };
    inline Features features (Clip c, const Sound& s)
    {
        Features f; for (int l = 0; l < kLayers; ++l) if (s.used (l)) f.engines |= 1u << s.engine (l); if (measure (c).moment < kSilent) return f; trim (c, 0.001, 0); const int N = 2048; const int n = (int) c.size(); std::vector<double> re ((size_t) N), im ((size_t) N); std::array<double, 24> sum {}; std::vector<double> cen, lev; double geo = 0, ari = 0; int cnt = 0;
        const auto& L = c.ch[0]; const auto& R = c.ch.size() > 1 ? c.ch[1] : L; double mid = 1e-12, side = 0; for (int i = 0; i < n; ++i) { const double a = L[(size_t) i] + R[(size_t) i], b = L[(size_t) i] - R[(size_t) i]; mid += a * a; side += b * b; } f.width = (float) std::min (1.0, side / mid);
        const int hop = std::max (N / 2, n / 40); for (int at = 0; at < std::max (1, n - N / 2); at += hop)
        {
            double e = 0; for (int i = 0; i < N; ++i) { const double x = at + i < n ? 0.5 * (L[(size_t) (at + i)] + R[(size_t) (at + i)]) : 0; re[(size_t) i] = x * (0.5 - 0.5 * std::cos (6.283185307 * i / N)); im[(size_t) i] = 0; e += x * x; }
            for (int i = 1, j = 0; i < N; ++i) { int b = N >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) std::swap (re[(size_t) i], re[(size_t) j]); } for (int len = 2; len <= N; len <<= 1) { const double an = -6.283185307179586 / len, wr = std::cos (an), wi = std::sin (an); for (int i = 0; i < N; i += len) { double cr = 1, ci = 0; for (int k = 0; k < len / 2; ++k) { const auto p = (size_t) (i + k), q = (size_t) (i + k + len / 2); const double x = re[q] * cr - im[q] * ci, y = re[q] * ci + im[q] * cr; re[q] = re[p] - x; im[q] = im[p] - y; re[p] += x; im[p] += y; const double t = cr * wr - ci * wi; ci = cr * wi + ci * wr; cr = t; } } }
            double tot = 1e-12, w = 0, lg = 0; int m = 0; for (int k = 2; k < N / 2; ++k) { const double hz = k * c.sr / N, p = re[(size_t) k] * re[(size_t) k] + im[(size_t) k] * im[(size_t) k]; if (hz < 40 || hz > 16000) continue; const int b = std::min (23, (int) (24 * std::log (hz / 40) / std::log (400.0))); sum[(size_t) b] += p; tot += p; w += p * std::log2 (hz / 40); lg += std::log (p + 1e-14); ++m; } cen.push_back (w / tot); lev.push_back (std::sqrt (e / N)); geo += std::exp (lg / std::max (1, m)) * e; ari += tot / std::max (1, m) * e; ++cnt;
        }
        double all = 1e-12; for (double x : sum) all += x; for (size_t b = 0; b < 24; ++b) f.band[b] = (float) std::max (-60.0, 10 * std::log10 (sum[b] / all + 1e-9)); double top = 1e-9, lw = 1e-9, cw = 0; for (size_t i = 0; i < lev.size(); ++i) { top = std::max (top, lev[i]); lw += lev[i]; cw += lev[i] * cen[i]; } f.centre = (float) (cw / lw); for (size_t i = 0; i < cen.size(); ++i) f.moves += (float) (lev[i] / lw * std::fabs (cen[i] - f.centre)); f.noise = (float) std::sqrt (geo / std::max (1e-30, ari));
        const int seg = std::max (1, n / 16); double pk = 1e-9; std::array<double, 16> z {}; for (int i = 0; i < 16; ++i) { double e = 0; for (int k = i * seg; k < std::min (n, (i + 1) * seg); ++k) e += (double) L[(size_t) k] * L[(size_t) k] + (double) R[(size_t) k] * R[(size_t) k]; z[(size_t) i] = std::sqrt (e / seg); pk = std::max (pk, z[(size_t) i]); } for (size_t i = 0; i < 16; ++i) f.shape[i] = (float) (z[i] / pk);
        { const int h = std::max (1, (int) (0.004 * c.sr)); std::vector<double> e; double m = 0; for (int i = 0; i + h <= n; i += h) { double q = 0; for (int k = 0; k < h; ++k) q += (double) L[(size_t) (i + k)] * L[(size_t) (i + k)]; e.push_back (std::sqrt (q)); m = std::max (m, e.back()); } size_t i = 0; while (i < e.size() && e[i] < 0.7 * m) ++i; f.attack = (float) std::log2 (1 + 1000 * 0.004 * (double) i); } f.length = (float) std::log2 (0.05 + c.seconds()); f.ok = true; return f;
    }
    inline float alike (const Features& a, const Features& b)                                 // 0..1; 1 = the same
    {
        if (! a.ok || ! b.ok) return 0; double s = 0; for (size_t i = 0; i < 24; ++i) { const double x = (std::max (-40.0f, a.band[i]) - std::max (-40.0f, b.band[i])) / 12; s += x * x / 24; } double t = 0; for (size_t i = 0; i < 16; ++i) t += (a.shape[i] - b.shape[i]) * (a.shape[i] - b.shape[i]) / 16; auto q = [] (double x, double u) { return (x / u) * (x / u); };
        const double d = 1.2 * s + 2.5 * t + 0.5 * q (a.centre - b.centre, 1.5) + 0.3 * q (a.moves - b.moves, 0.6) + 0.7 * q (a.noise - b.noise, 0.35) + 0.35 * q (a.attack - b.attack, 3) + 0.35 * q (a.length - b.length, 2) + 0.2 * q (a.width - b.width, 0.5); return (float) std::exp (-0.8 * std::sqrt (d));
    }

    // A slice of a Witness layer onto a layer of its own: played from all keys, its Start and End dials set to the slice.
    inline int slicesToLayers (Sound& s, int l)                                               // returns how many layers play a slice now
    {
        if (s.engine (l) != eWitness || s.st.nZones[(size_t) l] > 0) return 0; const int n = s.st.nSlices[(size_t) l] > 0 ? s.st.nSlices[(size_t) l] : 16; auto at = [&s, l, n] (int i) { return i >= n ? 1.0f : s.st.nSlices[(size_t) l] > 0 ? s.st.slice[(size_t) l][(size_t) i] : (float) i / (float) n; }; std::vector<Span> cut; for (int i = 0; i < n; ++i) if (at (i + 1) - at (i) > 1.0e-4f) cut.push_back ({ at (i), at (i + 1) });
        const Sound from = s; int k = 0; for (int step = 0; step < kLayers && k < (int) cut.size(); ++step) { const int to = (l + step) % kLayers; if (to != l && from.used (to)) continue; copyLayer (s, to, from, l); s.st.set (layerS (to, sOpt), 0); s.host[(size_t) layerP (to, 0)] = cut[(size_t) k].lo; s.host[(size_t) layerP (to, 1)] = cut[(size_t) k].hi; s.st.nSlices[(size_t) to] = 0; s.st.slice[(size_t) to].fill (0); ++k; } return k;
    }
}
