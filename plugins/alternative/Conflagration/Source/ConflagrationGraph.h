#pragma once

// Conflagration engine core (plain C++, no JUCE): a patch of modules joined by fuses.
//
// A patch is a directed graph. Every module has typed ports (Audio, Control, Gate, Clock) and is run one sample at a
// time, in an order worked out whenever the patch changes (a plan). Editing happens on the message thread and ends in
// compile(), which builds a new immutable Plan and publishes it with an atomic pointer; the audio thread picks it up,
// dips the output for a few milliseconds around the swap and never allocates or locks.
//
// Fuses: same type, plus audio into control (an envelope follower), gate into control and clock into gate (a short pulse).
// Each input takes one fuse. A loop is refused unless it passes through a Return, which delays its signal by one sample.
// Modules that do not lead to an Out do no work (and their fuses show dark in the editor).

#include "SkDsp.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace cfl
{
    enum class Sig { Audio, Control, Gate, Clock };

    // everything can be patched into everything: a gate can play a pitch, a control signal can be heard, audio can steer a dial.
    // (the colours still say what a jack is meant for)
    inline bool compatible (Sig, Sig) { return true; }
    inline const char* sigName (Sig s)
    {
        switch (s) { case Sig::Audio: return "audio"; case Sig::Control: return "control"; case Sig::Gate: return "gate"; default: return "clock"; }
    }

    struct Val { double l = 0.0, r = 0.0; };                 // audio: stereo; control, gate and clock use l only
    struct PortDef { const char* id; const char* name; Sig type; };
    // every module dial is 0..1; a dial with names (Filter's Type) is a row of steps and shows the name of the step
    struct ParamDef { const char* id; const char* name; float def; const char* const* names = nullptr; int nNames = 0; };
    inline int stepOf (float v, int n) { return std::clamp ((int) (v * (float) n), 0, n - 1); }
    inline float stepValue (int i, int n) { return ((float) i + 0.5f) / (float) n; }

    // where the fire takes a dial: its hot place, and which way it may turn it (1 up only, -1 down only, 0 either)
    namespace fire { struct Hot { const char* dial; float to; int dir; }; inline const std::vector<Hot>& usual (const char* type); }

    constexpr int kSlots = 16;
    constexpr int kMaxModules = 32, kMaxIn = 6, kMaxOut = 8, kMaxParams = 10, kMaxFuses = 96;
    // a fuse's target is an input jack (0 .. kMaxIn - 1) or a dial: kParamBase + the dial's number
    constexpr int kParamBase = 16, kMaxTargets = kParamBase + kMaxParams;

    struct Context { double sr = 48000.0, inL = 0.0, inR = 0.0, bpm = 120.0, ppq = 0.0; bool playing = false; };   // ppq: the host's position in quarter notes

    // The host's beat as a clock, for a module that needs one when nothing is patched into its Clock jack: it follows the song's position while the
    // transport plays, and keeps time at the host's tempo when it does not. Returns true on a tick, `perQuarter` ticks to a quarter note.
    struct HostClock
    {
        double acc = 0.0, lastQ = 0.0; bool was = false;
        void reset() { acc = 0.0; lastQ = 0.0; was = false; }
        bool step (const Context& c, double perQuarter)
        {
            if (c.playing)
            {
                const double q = std::floor (c.ppq * perQuarter + 1.0e-9);
                bool t = false;
                if (! was) lastQ = q; else if (q != lastQ) { t = true; lastQ = q; }
                was = true; return t;
            }
            was = false;
            acc += c.bpm / 60.0 * perQuarter / c.sr;
            if (acc >= 1.0) { acc -= 1.0; return true; }
            return false;
        }
        static double perQuarterOf (float v) { static const double d[4] = { 1.0, 2.0, 4.0, 8.0 }; return d[std::clamp ((int) (v * 4.0f), 0, 3)]; }
    };
    // dial text helpers: short, so they fit inside a dial
    inline std::string dbText (double lin) { char b[24]; if (lin < 0.001) return "-inf"; std::snprintf (b, sizeof b, "%+.0fdB", 20.0 * std::log10 (lin)); return b; }
    inline std::string hzText (double hz) { char b[24]; if (hz >= 9950.0) std::snprintf (b, sizeof b, "%.0fk", hz / 1000.0); else if (hz >= 995.0) std::snprintf (b, sizeof b, "%.1fk", hz / 1000.0); else if (hz >= 99.5) std::snprintf (b, sizeof b, "%.0fHz", hz); else std::snprintf (b, sizeof b, "%.1fHz", hz); return b; }
    inline std::string msText (double s) { char b[24]; if (s >= 0.995) std::snprintf (b, sizeof b, "%.1fs", s); else if (s >= 0.0995) std::snprintf (b, sizeof b, "%.0fms", s * 1000.0); else std::snprintf (b, sizeof b, "%.1fms", s * 1000.0); return b; }

    inline const char* const kRateNames[4] = { "1/4", "1/8", "1/16", "1/32" };
    inline const char* const kOffOn[2] = { "Off", "On" };

    //==========================================================================
    class Module
    {
    public:
        Module() { for (auto& v : p) v.store (0.0f, std::memory_order_relaxed); for (auto& v : eff) v.store (0.0f, std::memory_order_relaxed); for (auto& v : hot) v.store (-1.0f, std::memory_order_relaxed); for (auto& v : hotDir) v.store (0, std::memory_order_relaxed); }
        virtual ~Module() = default;

        virtual const char* type() const = 0;
        virtual const char* title() const = 0;
        virtual std::vector<PortDef> ins() const { return {}; }
        virtual std::vector<PortDef> outs() const { return {}; }
        virtual std::vector<ParamDef> params() const { return {}; }
        virtual bool breaksCycle() const { return false; }     // a Return: its outputs are read one sample late
        virtual bool isSink() const { return false; }          // an Out: where the patch is heard
        virtual Val sinkValue() const { return {}; }
        virtual const double* sinkMulti() const { return nullptr; }   // a sink of eight channels (L R C LFE Ls Rs Lsr Rsr): Nave; it is not added to the stereo Out
        virtual void prepare (double sampleRate) { sr = sampleRate; }
        virtual void reset() {}
        virtual void process (const Context& c, const Val* in, Val* out) = 0;   // one sample

        virtual void setText (const std::string&) {}           // a module with writing (Morse)
        virtual std::string getText() const { return {}; }
        virtual int latency() const { return 0; }               // samples (Pitch)
        // dial k at value v (0..1) in the module's own units ("1.2k", "375ms"); empty: the window shows a percentage
        virtual std::string valueText (int /*k*/, float /*v*/) const { return {}; }
        // which inputs have a fuse on them (set by the graph whenever the patch changes)
        void setConnected (unsigned mask) { conn.store (mask, std::memory_order_relaxed); }
        bool connected (int i) const { return (conn.load (std::memory_order_relaxed) >> i) & 1u; }

        // param(): what the dial means right now (the audio thread's view: smoothed, plus whatever is patched into the dial).
        // base(): where the dial is set (the window's, the saved patch's, a Slot's view).
        float param (int i) const { return eff[(size_t) i].load (std::memory_order_relaxed); }
        float base (int i) const { return p[(size_t) i].load (std::memory_order_relaxed); }
        void setParam (int i, float v) { p[(size_t) i].store (std::clamp (v, 0.0f, 1.0f), std::memory_order_relaxed); }
        void applyDefaults()
        {
            const auto d = params(); nParams = (int) std::min (d.size(), (size_t) kMaxParams);
            for (int i = 0; i < kMaxParams; ++i) { stepMask[(size_t) i] = i < nParams && d[(size_t) i].names != nullptr; }
            for (int i = 0; i < nParams; ++i) { setParam (i, d[(size_t) i].def); sm[(size_t) i] = d[(size_t) i].def; eff[(size_t) i].store (d[(size_t) i].def, std::memory_order_relaxed); last[(size_t) i] = d[(size_t) i].def; }
        }
        // audio thread, once a sample: the dials glide to where they are set (no zipper noise; a row of steps snaps), and what is patched into them is added
        // Fire: where the flame takes each dial (ConflagrationFire.h). The dial itself is never touched: `heat` (0 to 1) leans the dial toward its hot place,
        // before what is patched into it. A place with a direction never turns a dial the other way (a dial already past its hot place stays put).
        void setHot (int i, float to, int dir) { if (i >= 0 && i < kMaxParams) { hot[(size_t) i].store (to, std::memory_order_relaxed); hotDir[(size_t) i].store (dir, std::memory_order_relaxed); } }
        void clearHot() { for (auto& h : hot) h.store (-1.0f, std::memory_order_relaxed); }
        void setHotCurveOf (int i, int c) { if (i >= 0 && i < kMaxParams) hotCurve[(size_t) i].store (c, std::memory_order_relaxed); }   // 0 even, 1 late, 2 early
        int hotDirOf (int i) const { return i >= 0 && i < kMaxParams ? hotDir[(size_t) i].load (std::memory_order_relaxed) : 0; }
        // where dial i stands when the fire is all the way up (below zero: the fire leaves it)
        float hotShown (int i) const { const float to = hotOf (i); if (to < 0.0f) return -1.0f; const int d = hotDirOf (i); const float s = base (i); return d > 0 ? std::max (s, to) : d < 0 ? std::min (s, to) : to; }
        float hotOf (int i) const { return i >= 0 && i < kMaxParams ? hot[(size_t) i].load (std::memory_order_relaxed) : -1.0f; }    // below zero: the fire leaves this dial alone
        bool hasHot() const { for (int i = 0; i < nParams; ++i) if (hotOf (i) >= 0.0f) return true; return false; }

        // The drop: what an echo or a reverb still holds from the fire must not ring over the first beat. Every module with a tail reads it through fresh():
        // sound from before the drop fades out in 5 ms and is never heard again, sound from after it passes.
        void dropTail() { coolAge = 0.0; oldG = 1.0; coolDone = false; }
        void tickCool()
        {
            if (coolAge < 0.0) return;
            coolAge += 1.0;
            if (oldG > 0.0) { oldG = std::max (0.0, oldG - 1.0 / (0.005 * sr)); }
            else if (! coolDone) { coolDone = true; clearTail(); }
            if (coolAge > 12.0 * sr) coolAge = -1.0;
        }

        void beginParams() { for (int i = 0; i < nParams; ++i) mod[(size_t) i] = 0.0f; }
        void addMod (int i, double v) { if (i >= 0 && i < nParams) mod[(size_t) i] += (float) v; }
        void tickParams (double k, float heat = 0.0f)
        {
            for (int i = 0; i < nParams; ++i)
            {
                const float t = p[(size_t) i].load (std::memory_order_relaxed);
                float& s = sm[(size_t) i];
                if (s != t) { s = stepMask[(size_t) i] || std::abs (t - s) < 1.0e-5f ? t : s + (t - s) * (float) k; }
                float lean = s;
                if (heat > 0.0f)
                    if (const float to = hotOf (i); to >= 0.0f)
                    {
                        const int dir = hotDir[(size_t) i].load (std::memory_order_relaxed), cv = hotCurve[(size_t) i].load (std::memory_order_relaxed);
                        const float h = cv == 1 ? heat * heat : cv == 2 ? heat * (2.0f - heat) : heat;
                        const float at = dir > 0 ? std::max (s, to) : dir < 0 ? std::min (s, to) : to;
                        // a switch or a row of steps only moves where the patch itself says so (dir 0), and jumps half way
                        if (! stepMask[(size_t) i]) lean = s + (at - s) * h;
                        else if (dir == 0 && h >= 0.5f) lean = at;
                    }
                const float e = std::clamp (lean + mod[(size_t) i], 0.0f, 1.0f);
                if (e != last[(size_t) i]) { last[(size_t) i] = e; eff[(size_t) i].store (e, std::memory_order_relaxed); }
            }
        }
        int paramCount() const { return nParams; }
        void snapParams() { for (int i = 0; i < nParams; ++i) { sm[(size_t) i] = p[(size_t) i].load(); last[(size_t) i] = sm[(size_t) i]; eff[(size_t) i].store (sm[(size_t) i], std::memory_order_relaxed); } }   // a module that is about to start playing: its dials are where they are set, no glide

    protected:
        double sr = 48000.0;
        virtual void clearTail() {}                              // 5 ms after a drop: a tail that cannot be read through fresh() is emptied here
        // how much of a sound that is `delay` samples old passes: all of it but for a while after a drop
        double fresh (double delay) const
        {
            if (coolAge < 0.0) return 1.0;
            const double x = (coolAge - delay) / 96.0;
            return x >= 1.0 ? 1.0 : std::max (x < 0.0 ? 0.0 : x, oldG);
        }
        double oldTail() const { return coolAge < 0.0 || coolDone ? 1.0 : oldG; }     // for a tail that is emptied: out in 5 ms, then clean
    public:
        void stopCooling() { coolAge = -1.0; oldG = 0.0; coolDone = true; }
    private:
        double coolAge = -1.0, oldG = 0.0; bool coolDone = true;
        std::array<std::atomic<float>, kMaxParams> hot;
        std::array<std::atomic<int>, kMaxParams> hotDir;
        std::array<std::atomic<int>, kMaxParams> hotCurve {};
        std::array<std::atomic<float>, kMaxParams> p, eff;
        std::array<float, kMaxParams> sm {}, mod {}, last {};
        std::array<bool, kMaxParams> stepMask {};
        int nParams = 0;
        std::atomic<unsigned> conn { 0u };
    };

    //==========================================================================
    // What the audio thread runs. Built on the message thread, never changed once published.
    // delay compensation: a short path that meets a longer one (Pitch has latency) is held back so both arrive together
    struct DelayLine
    {
        explicit DelayLine (int need) { unsigned n = 2048; while ((int) n <= need) n <<= 1; buf.assign (n, Val {}); mask = n - 1; }
        std::vector<Val> buf; unsigned mask = 0, w = 0;
    };

    struct Plan
    {
        struct In { int sm = -1, sp = 0; bool delayed = false; int conv = 0; int srcType = 0; int comp = 0; DelayLine* dl = nullptr; bool mono = false, dup = false; };   // conv: 0 none, 2 a clock pulse stretched to 2 ms; srcType: 0 audio, 1 control, 2 gate, 3 clock; mono: audio into a non-audio jack; dup: a non-audio signal into an audio jack
        int version = 0, latency = 0;
        Module* slotMod[kSlots] {};
        int slotParam[kSlots] {};
        int count = 0;
        int order[kMaxModules] {};
        bool used[kMaxModules] {}, live[kMaxModules] {};
        bool pass[kMaxModules][kMaxOut] {};              // audio in 0 to out 0, in 1 to out 1...: what a bypassed module lets through
        Module* mod[kMaxModules] {};
        int nIn[kMaxModules] {}, nOut[kMaxModules] {};
        In in[kMaxModules][kMaxTargets];
        // Fire: where along the burn (0 to 1) each card catches; below zero: it does not burn. The last one catches before the flame reaches the Out at 1.
        double fireAt[kMaxModules] {};
        double fireEnd[kMaxModules] {};   // a card with its own timing: fully hot here (0: by the cables)
        int fireSteps = 0;
        bool quiet = false;                              // only the fire's order changed: no fade is needed to swap this plan in
        std::vector<int> par[kMaxModules];               // the dials that have something patched into them
        std::vector<std::shared_ptr<DelayLine>> keep;   // the delay lines this plan uses stay alive as long as it does
    };

    struct Refusal { bool ok = true; std::string why; };

    //==========================================================================
    class Graph
    {
    public:
        struct Fuse { int fm, fp, tm, tp; };
        using Factory = std::function<std::unique_ptr<Module> (const std::string&)>;

        Graph() { for (auto& row : amt) for (auto& a : row) a.store (1.0f); for (auto& row : swg) for (auto& a : row) a.store (0.0f); for (auto& row : bnd) for (auto& a : row) a.store (0.0f); for (auto& row : peek) for (auto& a : row) a.store (0.0f); for (auto& row : lvl) for (auto& a : row) a.store (0.0f);
                   for (auto& row : scopeF) for (auto& a : row) a.store (0.0f);
                   for (auto& row : scopeS) for (auto& a : row) a.store (0.0f); }

        void prepare (double sampleRate)
        {
            sr = sampleRate; fadeN = std::max (8, (int) (0.003 * sr)); smoothK = 1.0 - std::exp (-1.0 / (0.006 * sr)); swingK = 1.0 - std::exp (-1.0 / (0.025 * sr)); heatK = 1.0 - std::exp (-1.0 / (0.008 * sr)); coolK = 1.0 - std::exp (-1.0 / (0.05 * sr));   // dials glide over about 6 ms
            for (auto& s : slots) if (s.m) s.m->prepare (sr);
            for (auto& g : vals) for (auto& v : g) v = {};
            for (auto& g : held) for (auto& v : g) v = {};
            std::memset (conv, 0, sizeof conv);
            for (auto& g : offG) g = 0.0; offK = 1.0 - std::exp (-1.0 / (0.003 * sr));
            for (auto& row : delays) for (auto& d : row) d.reset();
            compile();
        }

        // Every module of the patch starts over, as after prepare(): tails, phases, dice. Any thread; the audio thread does it at its next sample.
        void restart() { again.store (true, std::memory_order_release); }

        // while a Batch is alive, edits only check the patch; one plan is published when the last Batch ends (a preset or a pasted patch then makes one swap, not dozens)
        struct Batch { Graph& g; explicit Batch (Graph& x) : g (x) { ++g.batch; } ~Batch() { if (--g.batch == 0) g.flush(); } };

        // while a OneStep is alive every edit belongs to one step of undo (loading a preset)
        struct OneStep { Graph& g; explicit OneStep (Graph& x) : g (x) { g.mark(); ++g.noMark; } ~OneStep() { --g.noMark; } };

        // ---- undo (message thread) ----
        // Every edit that changes the patch first keeps the patch as text; dial and card drags and wheel turns call mark() themselves, once per gesture.
        void mark (const std::string& key = std::string())
        {
            if (noMark > 0) return;
            const auto now = std::chrono::duration<double> (std::chrono::steady_clock::now().time_since_epoch()).count();
            if (! key.empty() && key == markKey && now - markAt < 1.0) { markAt = now; return; }
            markKey = key; markAt = now;
            undoText.push_back (saveText()); if (undoText.size() > 100) undoText.erase (undoText.begin());
            redoText.clear();
        }
        bool canUndo() const { return ! undoText.empty(); }
        bool canRedo() const { return ! redoText.empty(); }
        bool undo (const Factory& make) { return step (undoText, redoText, make); }
        bool redo (const Factory& make) { return step (redoText, undoText, make); }
        void clearHistory() { undoText.clear(); redoText.clear(); markKey.clear(); }

        // ---- power and collapse (message thread; both are saved in the patch) ----
        // A module that is off lets its audio through (input 0 to output 0 and so on) and silences everything else; an Out that is off is silent.
        bool isOff (int id) const { return valid (id) && offT[(size_t) id].load (std::memory_order_relaxed); }
        void setOff (int id, bool off) { if (! valid (id) || isOff (id) == off) return; mark(); offT[(size_t) id].store (off, std::memory_order_relaxed); orderFire(); }
        bool isCollapsed (int id) const { return valid (id) && coll[(size_t) id]; }
        void setCollapsed (int id, bool c) { if (! valid (id) || coll[(size_t) id] == c) return; mark(); coll[(size_t) id] = c; }

        // ---- the fire (message thread but for setFire) ----
        // `f` 0 to 1: how far the flame has come. It starts at the cards farthest from the Out, and every card that has somewhere hot to go catches as it arrives.
        void setFire (float f) { fireTo.store (std::clamp (f, 0.0f, 1.0f), std::memory_order_relaxed); }                       // any thread
        float fire() const { return fireTo.load (std::memory_order_relaxed); }
        void setTails (bool ring) { ringOut.store (ring, std::memory_order_relaxed); }   // when the fire drops: let the tails ring, or cut them
        float heatOf (int id) const { return id >= 0 && id < kMaxModules ? heatSeen[id].load (std::memory_order_relaxed) : 0.0f; }   // for the window
        double catchesAt (int id) const { const Plan* p = cur.load (std::memory_order_acquire); return p != nullptr && id >= 0 && id < kMaxModules && p->used[id] ? p->fireAt[id] : -1.0; }
        int fireSteps() const { const Plan* p = cur.load (std::memory_order_acquire); return p != nullptr ? p->fireSteps : 0; }
        // a card the fire passes over
        bool isFireproof (int id) const { return valid (id) && proof[(size_t) id]; }
        void setFireproof (int id, bool on) { if (! valid (id) || proof[(size_t) id] == on) return; mark(); proof[(size_t) id] = on; orderFire(); }
        // a patch's own hot place for a dial, instead of the module's usual one (below zero: back to the usual)
        void setHotPlace (int id, int k, float to)
        {
            if (! valid (id) || k < 0 || k >= slots[(size_t) id].m->paramCount()) return;
            mark (dialKey ("hot", id, k)); own[(size_t) id][(size_t) k] = to < 0.0f ? -1.0f : std::min (to, 1.0f); if (to >= 0.0f) stay[(size_t) id][(size_t) k] = false; reheat (id);
        }
        float hotPlace (int id, int k) const { return dial (id, k) ? own[(size_t) id][(size_t) k] : -1.0f; }   // the patch's own (below zero: the usual)
        bool staysPut (int id, int k) const { return dial (id, k) && stay[(size_t) id][(size_t) k]; }
        void setStaysPut (int id, int k, bool on) { if (! dial (id, k) || stay[(size_t) id][(size_t) k] == on) return; mark(); stay[(size_t) id][(size_t) k] = on; if (on) own[(size_t) id][(size_t) k] = -1.0f; reheat (id); }
        int hotCurve (int id, int k) const { return dial (id, k) ? curv[(size_t) id][(size_t) k] : 0; }
        void setHotCurve (int id, int k, int c) { c = std::clamp (c, 0, 2); if (! dial (id, k) || curv[(size_t) id][(size_t) k] == c) return; mark(); curv[(size_t) id][(size_t) k] = c; reheat (id); }
        void usualHot (int id, int k) { if (! dial (id, k)) return; mark(); own[(size_t) id][(size_t) k] = -1.0f; stay[(size_t) id][(size_t) k] = false; curv[(size_t) id][(size_t) k] = 0; reheat (id); }
        // start and end change places: the dial goes where the fire took it, and the fire brings it back
        void swapHot (int id, int k)
        {
            if (! dial (id, k)) return;
            Module& m = *slots[(size_t) id].m; const float to = m.hotShown (k), from = m.base (k);
            if (to < 0.0f) return;
            OneStep one (*this); m.setParam (k, to); setHotPlace (id, k, from);
        }
        // the fire on Mix (0..1) and on Output (dB); kNoHot: it leaves them alone
        static constexpr float kNoHot = -1000.0f;
        float mixHot() const { return mixTo.load (std::memory_order_relaxed); }
        float outHot() const { return outTo.load (std::memory_order_relaxed); }
        void setMixHot (float v) { mark ("mixhot"); mixTo.store (v < 0.0f ? kNoHot : std::min (v, 1.0f), std::memory_order_relaxed); }
        void setOutHot (float db) { mark ("outhot"); outTo.store (db <= kNoHot ? kNoHot : std::clamp (db, -24.0f, 12.0f), std::memory_order_relaxed); }
        // a card's own timing: heat 0 at `from` of the fire, fully hot at `to` (below zero: by its place in the cables, as ever)
        void setTiming (int id, float from, float to)
        {
            if (! valid (id)) return;
            if (from >= 0.0f) { from = std::clamp (from, 0.0f, 0.95f); to = std::clamp (to, from + 0.05f, 1.0f); } else from = to = -1.0f;
            if (tFrom[(size_t) id] == from && tTo[(size_t) id] == to) return;
            mark ("time" + std::to_string (id)); tFrom[(size_t) id] = from; tTo[(size_t) id] = to; orderFire();
        }
        bool timing (int id, float& from, float& to) const { if (! valid (id) || tFrom[(size_t) id] < 0.0f) return false; from = tFrom[(size_t) id]; to = tTo[(size_t) id]; return true; }
        // where a burning card stands on the road, for the window: its own timing or the cables'
        bool burnSpan (int id, float& from, float& to) const { const double a = catchesAt (id); if (a < 0.0) return false; if (timing (id, from, to)) return true; from = (float) a; to = 1.0f; return true; }

        // what evens out the patch's loudness, in dB: at rest, then with the flame just lit and at 25, 50, 75 and 100 % (worked out once, saved with the patch; a new patch has none)
        using Trim = std::array<float, 6>;
        void setTrim (const Trim& t) { for (size_t i = 0; i < t.size(); ++i) trim[i].store (std::isfinite (t[i]) ? std::clamp (t[i], -30.0f, 24.0f) : 0.0f, std::memory_order_relaxed); }
        Trim getTrim() const { Trim t; for (size_t i = 0; i < t.size(); ++i) t[i] = trim[i].load (std::memory_order_relaxed); return t; }

        // ---- message thread ----
        int add (std::unique_ptr<Module> m)
        {
            for (int i = 0; i < kMaxModules; ++i) if (! slots[(size_t) i].m) return addAt (i, std::move (m));
            return -1;   // 32 modules at most
        }

        int addAt (int id, std::unique_ptr<Module> m)
        {
            if (! m || id < 0 || id >= kMaxModules || slots[(size_t) id].m) return -1;
            mark();
            auto& s = slots[(size_t) id];
            m->applyDefaults(); m->prepare (sr); m->reset();
            s.ins = m->ins(); s.outs = m->outs(); s.x = s.y = 0.0f;
            offT[(size_t) id].store (false, std::memory_order_relaxed); coll[(size_t) id] = false; proof[(size_t) id] = false; clearDials (id);
            if ((int) s.ins.size() > kMaxIn || (int) s.outs.size() > kMaxOut) { s.ins.clear(); s.outs.clear(); return -1; }
            s.m = std::move (m);
            heatUp (id);
            compile();
            return id;
        }

        bool remove (int id)
        {
            if (! valid (id)) return false;
            mark();
            fuses.erase (std::remove_if (fuses.begin(), fuses.end(), [id] (const Fuse& f) { return f.fm == id || f.tm == id; }), fuses.end());
            for (auto& a : assign) if (a.m == id) a = {};
            retire (id);
            compile();                                         // the new plan no longer has it; it is freed once the audio thread has moved on
            return true;
        }

        void removeAll()
        {
            mark();
            fuses.clear(); for (auto& a : assign) a = {};
            mixTo.store (kNoHot); outTo.store (kNoHot);
            for (auto& row : amt) for (auto& a : row) a.store (1.0f);
            for (auto& row : swg) for (auto& a : row) a.store (0.0f);
            for (int i = 0; i < kMaxModules; ++i) if (slots[(size_t) i].m) retire (i);
            setTrim ({});
            compile();
        }

        Refusal connect (int fm, int fp, int tm, int tp)
        {
            if (! valid (fm) || ! valid (tm)) return { false, "no such module" };
            if (fm == tm) return { false, "a module cannot feed itself" };
            const auto& fs = slots[(size_t) fm]; const auto& ts = slots[(size_t) tm];
            if (fp < 0 || fp >= (int) fs.outs.size()) return { false, "no such output" };
            const bool toDial = tp >= kParamBase;
            if (tp < 0 || (! toDial && tp >= (int) ts.ins.size()) || (toDial && tp - kParamBase >= ts.m->paramCount())) return { false, "no such input" };
            const Sig a = fs.outs[(size_t) fp].type, b = toDial ? Sig::Control : ts.ins[(size_t) tp].type;
            if (! compatible (a, b))
                return { false, std::string ("a ") + sigName (a) + " fuse cannot feed a " + sigName (b) + " jack" };
            if ((int) fuses.size() >= kMaxFuses) return { false, "too many fuses" };
            mark();
            const auto saved = fuses;
            fuses.erase (std::remove_if (fuses.begin(), fuses.end(), [&] (const Fuse& f) { return f.tm == tm && f.tp == tp; }), fuses.end());   // an input takes one fuse
            fuses.push_back ({ fm, fp, tm, tp });
            const float keep = amt[tm][tp].load();
            amt[tm][tp].store (1.0f); swg[tm][tp].store (0.0f);
            if (! compile())
            {
                fuses = saved; amt[tm][tp].store (keep); compile();
                return { false, "that would make a loop: put a Return in it" };
            }
            return {};
        }

        void disconnect (int tm, int tp)
        {
            mark(); NoMark quiet (*this);
            fuses.erase (std::remove_if (fuses.begin(), fuses.end(), [&] (const Fuse& f) { return f.tm == tm && f.tp == tp; }), fuses.end());
            setAmount (tm, tp, 1.0f); setSwing (tm, tp, 0.0f);
            compile();
        }

        // the 16 host automation Slots: a Slot moves one dial of one module
        void assignSlot (int slot, int module, int param)
        {
            if (slot < 0 || slot >= kSlots) return;
            mark();
            assign[slot] = (valid (module) && param >= 0 && param < kMaxParams) ? Assign { module, param } : Assign {};
            compile();
        }
        void clearSlots() { mark(); NoMark quiet (*this); for (int i = 0; i < kSlots; ++i) assignSlot (i, -1, -1); }
        int slotModule (int slot) const { return slot >= 0 && slot < kSlots ? assign[slot].m : -1; }
        int slotParam (int slot) const { return slot >= 0 && slot < kSlots ? assign[slot].p : -1; }

        // how much of a fuse gets through (-1 to 1, 1 = all of it; audio and control fuses): read by the audio thread directly, so turning it needs no new plan
        float amount (int tm, int tp) const { return (tm >= 0 && tm < kMaxModules && tp >= 0 && tp < kMaxTargets) ? amt[tm][tp].load (std::memory_order_relaxed) : 1.0f; }
        void setAmount (int tm, int tp, float a) { if (tm >= 0 && tm < kMaxModules && tp >= 0 && tp < kMaxTargets) amt[tm][tp].store (std::clamp (a, -1.0f, 1.0f), std::memory_order_relaxed); }

        // Swing: a cord the player can swing. Its setting (0 to 1) is how far a swing moves the cord's amount (amount * (1 + swing * bend)); the bend (-1 to 1) is where the window has
        // the cord's middle just now. Both are read by the audio thread directly, like the amount.
        float swing (int tm, int tp) const { return (tm >= 0 && tm < kMaxModules && tp >= 0 && tp < kMaxTargets) ? swg[tm][tp].load (std::memory_order_relaxed) : 0.0f; }
        void setSwing (int tm, int tp, float a) { if (tm >= 0 && tm < kMaxModules && tp >= 0 && tp < kMaxTargets) swg[tm][tp].store (std::clamp (a, 0.0f, 1.0f), std::memory_order_relaxed); }
        void setBend (int tm, int tp, float b) { if (tm >= 0 && tm < kMaxModules && tp >= 0 && tp < kMaxTargets) bnd[tm][tp].store (std::clamp (b, -1.0f, 1.0f), std::memory_order_relaxed); }

        // the latest value at an output (control and gate: the signal, -1 to 1; audio: its level) and what arrives at an input after its fuse's amount:
        // for the window to draw, refreshed every 16 samples
        float peekOut (int m, int o) const { return (m >= 0 && m < kMaxModules && o >= 0 && o < kMaxOut) ? peek[m][o].load (std::memory_order_relaxed) : 0.0f; }
        // how loud an output has been lately, 0 up (audio: the peak; the others: the size of the value)
        float levelOut (int m, int o) const { return (m >= 0 && m < kMaxModules && o >= 0 && o < kMaxOut) ? lvl[m][o].load (std::memory_order_relaxed) : 0.0f; }
        float peekIn (int tm, int tp) const
        {
            for (const auto& f : fuses) if (f.tm == tm && f.tp == tp) return peekOut (f.fm, f.fp) * amount (tm, tp);
            return 0.0f;
        }

        void setPos (int id, float x, float y) { if (valid (id)) { slots[(size_t) id].x = x; slots[(size_t) id].y = y; } }
        void getPos (int id, float& x, float& y) const { x = valid (id) ? slots[(size_t) id].x : 0.0f; y = valid (id) ? slots[(size_t) id].y : 0.0f; }
        const std::vector<PortDef>& insOf (int id) const { return slots[(size_t) id].ins; }
        const std::vector<PortDef>& outsOf (int id) const { return slots[(size_t) id].outs; }

        // the type and the name of a target: an input jack, or a dial (kParamBase + its number)
        Sig inType (int id, int port) const { return port >= kParamBase ? Sig::Control : slots[(size_t) id].ins[(size_t) port].type; }
        std::string inName (int id, int port) const
        {
            if (port < kParamBase) return slots[(size_t) id].ins[(size_t) port].name;
            const auto pd = slots[(size_t) id].m->params(); const int k = port - kParamBase;
            return k < (int) pd.size() ? std::string (pd[(size_t) k].name) : std::string();
        }
        bool valid (int id) const { return id >= 0 && id < kMaxModules && slots[(size_t) id].m != nullptr; }
        Module* get (int id) const { return valid (id) ? slots[(size_t) id].m.get() : nullptr; }
        std::vector<int> ids() const { std::vector<int> o; for (int i = 0; i < kMaxModules; ++i) if (slots[(size_t) i].m) o.push_back (i); return o; }
        const std::vector<Fuse>& allFuses() const { return fuses; }
        bool isLive (int id) const { const Plan* p = cur.load (std::memory_order_acquire); return p != nullptr && id >= 0 && id < kMaxModules && p->live[id]; }
        std::vector<int> order() const { std::vector<int> o; const Plan* p = cur.load (std::memory_order_acquire); if (p) for (int i = 0; i < p->count; ++i) o.push_back (p->order[i]); return o; }
        int moduleCount() const { int n = 0; for (auto& s : slots) if (s.m) ++n; return n; }
        int latency() const { const Plan* p = cur.load (std::memory_order_acquire); return p ? p->latency : 0; }
        int patchVersion() const { return compiles; }
        void collect() { purge(); }                            // frees what the audio thread has moved on from (the editor's timer calls it)

        // ---- the patch as text ----
        std::string saveText() const
        {
            std::ostringstream o; o.precision (6);
            o << "CFL1\n";
            for (int i = 0; i < kMaxModules; ++i)
            {
                const auto& s = slots[(size_t) i];
                if (! s.m) continue;
                o << "m " << i << ' ' << s.m->type() << ' ' << s.x << ' ' << s.y;
                const int np = (int) s.m->params().size();
                for (int k = 0; k < np; ++k) o << ' ' << s.m->base (k);
                o << '\n';
                const std::string t = s.m->getText();
                if (! t.empty()) { o << "t " << i << ' '; for (char ch : t) { if (ch == '\n') o << "\\n"; else if (ch == '\\') o << "\\\\"; else o << ch; } o << '\n'; }
                if (offT[(size_t) i].load (std::memory_order_relaxed)) o << "o " << i << '\n';
                if (coll[(size_t) i]) o << "c " << i << '\n';
                if (proof[(size_t) i]) o << "b " << i << '\n';                                                         // (a version without the fire skips these lines)
                writeDials (o, i, i, np);
            }
            if (const float v = mixHot(); v > kNoHot) o << "x m " << v << '\n';
            if (const float v = outHot(); v > kNoHot) o << "x o " << v << '\n';
            if (const Trim t = getTrim(); t != Trim {}) { o << 'l'; for (float d : t) o << ' ' << d; o << '\n'; }
            for (const auto& f : fuses) { o << "f " << f.fm << ' ' << f.fp << ' ' << f.tm << ' ' << f.tp; const float a = amount (f.tm, f.tp), w = swing (f.tm, f.tp); if (a != 1.0f || w != 0.0f) o << ' ' << a; if (w != 0.0f) o << ' ' << w; o << '\n'; }
            for (int i = 0; i < kSlots; ++i) if (assign[i].m >= 0) o << "s " << i << ' ' << assign[i].m << ' ' << assign[i].p << '\n';
            return o.str();
        }

        // one card as text, to copy it or to duplicate it (it starts CFLM1, so a card is never mistaken for a whole patch)
        std::string cardText (int id) const
        {
            if (! valid (id)) return {};
            const auto& s = slots[(size_t) id];
            std::ostringstream o; o.precision (6);
            o << "CFLM1\nm 0 " << s.m->type() << ' ' << s.x << ' ' << s.y;
            const int np = (int) s.m->params().size();
            for (int k = 0; k < np; ++k) o << ' ' << s.m->base (k);
            o << '\n';
            const std::string t = s.m->getText();
            if (! t.empty()) { o << "t 0 "; for (char ch : t) { if (ch == '\n') o << "\\n"; else if (ch == '\\') o << "\\\\"; else o << ch; } o << '\n'; }
            writeDials (o, id, 0, np);
            return o.str();
        }
        // adds the card in `text` (no cables), moved by dx, dy; -1 if it is not a card or the patch is full
        int pasteCard (const std::string& text, const Factory& make, float dx, float dy)
        {
            if (text.rfind ("CFLM1", 0) != 0) return -1;
            std::istringstream in (text); std::string line; std::getline (in, line);
            std::unique_ptr<Module> mod; float x = 0, y = 0; std::vector<float> pv; std::string txt; bool hasText = false;
            std::vector<std::pair<int, float>> hots; std::vector<std::pair<int, int>> curves; std::vector<int> stays; float wa = -1.0f, wb = -1.0f;
            while (std::getline (in, line))
            {
                std::istringstream ls (line); std::string tag; ls >> tag;
                if (tag == "m") { int id; std::string type; ls >> id >> type >> x >> y; mod = make (type); float v; while (ls >> v) pv.push_back (v); }
                else if (tag == "h") { int id, k; float to; if (ls >> id >> k >> to) hots.push_back ({ k, to }); }
                else if (tag == "hc") { int id, k, c; if (ls >> id >> k >> c) curves.push_back ({ k, c }); }
                else if (tag == "hs") { int id, k; if (ls >> id >> k) stays.push_back (k); }
                else if (tag == "w") { int id; if (! (ls >> id >> wa >> wb)) wa = wb = -1.0f; }
                else if (tag == "t")
                {
                    int id; ls >> id; std::string rest; std::getline (ls, rest);
                    if (! rest.empty() && rest[0] == ' ') rest.erase (0, 1);
                    for (size_t i = 0; i < rest.size(); ++i) { if (rest[i] == '\\' && i + 1 < rest.size()) { ++i; txt += rest[i] == 'n' ? '\n' : rest[i]; } else txt += rest[i]; }
                    hasText = true;
                }
            }
            if (! mod) return -1;
            Batch batched (*this);
            const int id = add (std::move (mod));
            if (id < 0) return -1;
            setPos (id, x + dx, y + dy);
            for (size_t k = 0; k < pv.size() && k < (size_t) slots[(size_t) id].m->paramCount(); ++k) slots[(size_t) id].m->setParam ((int) k, pv[k]);
            if (hasText) slots[(size_t) id].m->setText (txt);
            { NoMark quiet (*this); for (const auto& h : hots) setHotPlace (id, h.first, h.second); for (const auto& c : curves) setHotCurve (id, c.first, c.second); for (int k : stays) setStaysPut (id, k, true); if (wa >= 0.0f) setTiming (id, wa, wb); }
            return id;
        }
        // the dials and fire places of a saved card of the same type, onto this one (its cables and place stay)
        bool applyCard (int id, const std::string& text)
        {
            if (! valid (id) || text.rfind ("CFLM1", 0) != 0) return false;
            std::istringstream in (text); std::string line; std::getline (in, line);
            std::vector<float> pv; std::vector<std::pair<int, float>> hots; std::vector<std::pair<int, int>> curves; std::vector<int> stays; bool mine = false;
            while (std::getline (in, line))
            {
                std::istringstream ls (line); std::string tag; ls >> tag;
                if (tag == "m") { int i; std::string type; float x, y, v; ls >> i >> type >> x >> y; mine = type == slots[(size_t) id].m->type(); while (ls >> v) pv.push_back (v); }
                else if (tag == "h") { int i, k; float to; if (ls >> i >> k >> to) hots.push_back ({ k, to }); }
                else if (tag == "hc") { int i, k, c; if (ls >> i >> k >> c) curves.push_back ({ k, c }); }
                else if (tag == "hs") { int i, k; if (ls >> i >> k) stays.push_back (k); }
            }
            if (! mine) return false;
            OneStep step (*this); mark(); Batch batched (*this); NoMark quiet (*this);
            auto& m = *slots[(size_t) id].m;
            for (int k = 0; k < m.paramCount(); ++k) { usualHot (id, k); if (k < (int) pv.size()) m.setParam (k, pv[(size_t) k]); }
            for (const auto& h : hots) setHotPlace (id, h.first, h.second); for (const auto& c : curves) setHotCurve (id, c.first, c.second); for (int k : stays) setStaysPut (id, k, true);
            return true;
        }
        int duplicate (int id, const Factory& make) { return pasteCard (cardText (id), make, 36.0f, 36.0f); }

        // false (and the patch untouched) if the text is not a patch
        bool loadText (const std::string& text, const Factory& make)
        {
            if (text.rfind ("CFL1", 0) != 0) return false;     // not a patch: leave the one we have alone
            mark(); NoMark quiet (*this); Batch batched (*this);
            removeAll();
            std::istringstream in (text); std::string line;
            std::getline (in, line);
            struct F { int a, b, c, d; float amount, swing; }; std::vector<F> fs; std::vector<std::array<int, 3>> sl;
            while (std::getline (in, line))
            {
                std::istringstream ls (line); std::string tag; ls >> tag;
                if (tag == "m")
                {
                    int id; std::string type; float x, y; ls >> id >> type >> x >> y;
                    auto m = make (type);
                    if (! m || addAt (id, std::move (m)) < 0) continue;
                    setPos (id, x, y);
                    const int np = (int) slots[(size_t) id].m->params().size();
                    for (int k = 0; k < np; ++k) { float v; if (ls >> v) slots[(size_t) id].m->setParam (k, v); }
                }
                else if (tag == "t")
                {
                    int id; ls >> id; std::string rest; std::getline (ls, rest);
                    if (! rest.empty() && rest[0] == ' ') rest.erase (0, 1);
                    std::string t; for (size_t i = 0; i < rest.size(); ++i) { if (rest[i] == '\\' && i + 1 < rest.size()) { ++i; t += rest[i] == 'n' ? '\n' : rest[i]; } else t += rest[i]; }
                    if (valid (id)) slots[(size_t) id].m->setText (t);
                }
                else if (tag == "f") { F f; f.amount = 1.0f; f.swing = 0.0f; if (ls >> f.a >> f.b >> f.c >> f.d) { float am, sw; if (ls >> am) { f.amount = am; if (ls >> sw) f.swing = sw; } fs.push_back (f); } }
                else if (tag == "s") { int a, b, c; if (ls >> a >> b >> c) sl.push_back ({ a, b, c }); }
                else if (tag == "o") { int id; if (ls >> id && valid (id)) offT[(size_t) id].store (true, std::memory_order_relaxed); }
                else if (tag == "c") { int id; if (ls >> id && valid (id)) coll[(size_t) id] = true; }
                else if (tag == "b") { int id; if (ls >> id && valid (id)) proof[(size_t) id] = true; }
                else if (tag == "h") { int id, k; float to; if (ls >> id >> k >> to && valid (id)) setHotPlace (id, k, to); }
                else if (tag == "hc") { int id, k, c; if (ls >> id >> k >> c && valid (id)) setHotCurve (id, k, c); }
                else if (tag == "hs") { int id, k; if (ls >> id >> k && valid (id)) setStaysPut (id, k, true); }
                else if (tag == "w") { int id; float a, b; if (ls >> id >> a >> b && valid (id) && std::isfinite (a) && std::isfinite (b)) setTiming (id, a, b); }
                else if (tag == "x") { char w; float v; if (ls >> w >> v && std::isfinite (v)) { if (w == 'm') setMixHot (v); else if (w == 'o') setOutHot (v); } }
                else if (tag == "l") { Trim t {}; for (float& d : t) if (! (ls >> d)) d = 0.0f; setTrim (t); }
            }
            for (const auto& f : fs) if (connect (f.a, f.b, f.c, f.d).ok) { setAmount (f.c, f.d, f.amount); setSwing (f.c, f.d, f.swing); }
            for (const auto& q : sl) assignSlot (q[0], q[1], q[2]);
            return true;
        }

        // ---- audio thread ----
        // the host's Slot values (0..1): a changed Slot moves the dial it is assigned to
        inline void applySlots (const float* v)
        {
            if (active == nullptr) return;
            for (int i = 0; i < kSlots; ++i)
            {
                if (slotInit && v[i] != slotLast[i] && active->slotMod[i] != nullptr) active->slotMod[i]->setParam (active->slotParam[i], v[i]);
                slotLast[i] = v[i];
            }
            slotInit = true;
        }

        inline void process (const Context& c, double& outL, double& outR)
        {
            const Plan* want = cur.load (std::memory_order_acquire);
            if (active == nullptr) { active = want; if (active) activeVersion.store (active->version, std::memory_order_release); }
            else if (want != active && fadeDir == 0)
            {
                if (want->quiet && want->version == active->version + 1) { active = want; activeVersion.store (active->version, std::memory_order_release); }
                else fadeDir = -1;
            }
            if (fadeDir < 0)
            {
                fade -= 1.0 / (double) fadeN;
                if (fade <= 0.0) { fade = 0.0; active = cur.load (std::memory_order_acquire); activeVersion.store (active->version, std::memory_order_release); fadeDir = 1; }
            }
            else if (fadeDir > 0)
            {
                fade += 1.0 / (double) fadeN;
                if (fade >= 1.0) { fade = 1.0; fadeDir = 0; }
            }
            outL = outR = 0.0; anyMulti = false;
            for (double& d : multi) d = 0.0;
            if (active == nullptr) return;
            const Plan& pl = *active;
            if (again.exchange (false, std::memory_order_acq_rel)) startOver (pl);
            const double flame = fireTo.load (std::memory_order_relaxed);
            burning = burning || flame > 0.0;
            if (burning)
            {
                // the drop: the fire goes out all at once (not turned down by hand)
                wasHot += (flame - wasHot) * coolK;
                if (flame > 0.02) dropped = false;
                else if (! dropped && wasHot > 0.3 && flameSeen > 0.02 && ! ringOut.load (std::memory_order_relaxed)) { dropped = true; for (int k = 0; k < pl.count; ++k) if (heat[pl.order[k]] > 0.1f) pl.mod[pl.order[k]]->dropTail(); }
                flameSeen = flame;
                if (flame <= 0.0 && wasHot < 1.0e-4) { burning = false; wasHot = 0.0; for (auto& h : heat) h = 0.0f; for (auto& h : heatSeen) h.store (0.0f, std::memory_order_relaxed); }
            }
            Val in[kMaxIn], out[kMaxOut];
                        // one fuse's signal arriving: delay compensation, the fuse's amount, the clock stretch, and mono or stereo to suit the jack
            auto fetch = [&] (int m, int t, const Plan::In& e) -> Val
            {
                Val v = e.delayed ? held[e.sm][e.sp] : vals[e.sm][e.sp];
                if (e.comp > 0) { DelayLine& d = *e.dl; d.buf[d.w & d.mask] = v; v = d.buf[(d.w - (unsigned) e.comp) & d.mask]; ++d.w; }
                if (e.srcType <= 2)
                {
                    float a = amt[m][t].load (std::memory_order_relaxed);
                    const float w = swg[m][t].load (std::memory_order_relaxed);
                    if (w != 0.0f) { bs[m][t] += ((double) bnd[m][t].load (std::memory_order_relaxed) - bs[m][t]) * swingK; a *= 1.0f + w * (float) bs[m][t]; }
                    if (a != 1.0f) { v.l *= (double) a; v.r *= (double) a; }
                }
                if (e.conv == 2)
                {
                    if (v.l > 0.5) conv[m][t] = 0.002 * c.sr;
                    v = { conv[m][t] > 0.0 ? 1.0 : 0.0, 0.0 };
                    if (conv[m][t] > 0.0) conv[m][t] -= 1.0;
                }
                if (e.mono) v = { 0.5 * (v.l + v.r), 0.0 };
                else if (e.dup) v.r = v.l;
                return v;
            };
            for (int k = 0; k < pl.count; ++k)
            {
                const int m = pl.order[k];
                Module& mod = *pl.mod[m];
                mod.beginParams();
                for (int pk : pl.par[m]) { const Plan::In& e = pl.in[m][kParamBase + pk]; if (e.sm >= 0) mod.addMod (pk, fetch (m, kParamBase + pk, e).l); }
                if (burning)
                {
                    const double at = pl.fireAt[m];
                    const double end = pl.fireEnd[m];                                   // (own timing: a straight climb from nothing; the cables': the card catches half hot)
                    const float to = at < 0.0 || flame <= at ? 0.0f : end > 0.0 ? (float) std::min (1.0, (flame - at) / (end - at))
                                                                   : (float) (kCatch + (1.0 - kCatch) * std::min (1.0, (flame - at) / std::max (0.2, 1.0 - at)));
                    float& h = heat[m];
                    h += (to - h) * (float) heatK; if (std::abs (to - h) < 1.0e-4f) h = to;
                    if ((peekTick & 255) == 0) heatSeen[m].store (h, std::memory_order_relaxed);
                    mod.tickParams (smoothK, h);
                }
                else mod.tickParams (smoothK);
                mod.tickCool();
                for (int i = 0; i < pl.nIn[m]; ++i)
                {
                    const Plan::In& e = pl.in[m][i];
                    in[i] = e.sm < 0 ? Val {} : fetch (m, i, e);
                }
                for (int o = 0; o < kMaxOut; ++o) out[o] = {};
                mod.process (c, in, out);
                double& og = offG[m];
                { const double ot = offT[m].load (std::memory_order_relaxed) ? 1.0 : 0.0; og += (ot - og) * offK; if (std::abs (ot - og) < 1.0e-5) og = ot; }
                if (og > 0.0)                                      // power off: the dry audio through, the rest faded out
                    for (int o = 0; o < pl.nOut[m]; ++o)
                    {
                        const Val dry = pl.pass[m][o] ? in[o] : Val {};
                        out[o] = { out[o].l + (dry.l - out[o].l) * og, out[o].r + (dry.r - out[o].r) * og };
                    }
                for (int o = 0; o < pl.nOut[m]; ++o)
                {
                    vals[m][o] = out[o];
                    const float a = (float) std::max (std::abs (out[o].l), std::abs (out[o].r));
                    if (a > lvlAcc[m][o]) lvlAcc[m][o] = a;
                }
                scopeNow[m] = pl.nOut[m] > 0 ? (float) out[0].l : 0.0f;
                if (mod.isSink())
                {
                    if (const double* mm = mod.sinkMulti()) { for (int q = 0; q < 8; ++q) multi[q] += mm[q] * (1.0 - og); anyMulti = true; scopeNow[m] = (float) mm[0]; }
                    else { const Val s = mod.sinkValue(); outL += s.l * (1.0 - og); outR += s.r * (1.0 - og); scopeNow[m] = (float) s.l; }
                }
                if (std::abs (scopeNow[m]) >= std::abs (scopeHold[m])) scopeHold[m] = scopeNow[m];       // a one-sample pulse still shows on the slow scope
            }
            for (int k = 0; k < pl.count; ++k)
            {
                const int m = pl.order[k];
                if (pl.mod[m]->breaksCycle()) for (int o = 0; o < pl.nOut[m]; ++o) held[m][o] = vals[m][o];   // read one sample late
            }
            if ((++peekTick & 15) == 0)
                for (int k = 0; k < pl.count; ++k)
                {
                    const int m = pl.order[k];
                    for (int o = 0; o < pl.nOut[m]; ++o) peek[m][o].store ((float) vals[m][o].l, std::memory_order_relaxed);
                }
            if ((peekTick & 255) == 0)                                                    // how loud each output has been lately (a peak with a short release): what the cords show
                for (int k = 0; k < pl.count; ++k)
                {
                    const int m = pl.order[k];
                    for (int o = 0; o < pl.nOut[m]; ++o) { lvl[m][o].store (std::max (lvlAcc[m][o], lvl[m][o].load (std::memory_order_relaxed) * 0.9f), std::memory_order_relaxed); lvlAcc[m][o] = 0.0f; }
                }
            // the tiny scopes: the first output (the sound going in, for the Out): every sample for audio-rate views, one per 256 for slow ones
            const unsigned n = ++scopeTick;
            {
                const unsigned w = n & (kScopeFast - 1);
                for (int k = 0; k < pl.count; ++k) scopeF[pl.order[k]][w].store (scopeNow[pl.order[k]], std::memory_order_relaxed);
                scopeFW.store ((w + 1) & (kScopeFast - 1), std::memory_order_release);
            }
            if ((n & 255u) == 0)
            {
                const unsigned w = (n >> 8) & (kScopeSlow - 1);
                for (int k = 0; k < pl.count; ++k) { scopeS[pl.order[k]][w].store (scopeHold[pl.order[k]], std::memory_order_relaxed); scopeHold[pl.order[k]] = 0.0f; }
                scopeSW.store ((w + 1) & (kScopeSlow - 1), std::memory_order_release);
            }
            {   // the patch's own loudness correction, along the flame
                const double x = std::clamp (flame, 0.0, 1.0) * 4.0; const size_t i = (size_t) std::min (3, (int) x);
                const double a = trim[i + 1].load (std::memory_order_relaxed), b = trim[i + 2].load (std::memory_order_relaxed);
                const double db = flame <= 0.0 ? (double) trim[0].load (std::memory_order_relaxed) : a + (b - a) * (x - (double) i);
                if (db != trimDb) { trimDb = db; trimTo = db == 0.0 ? 1.0 : std::pow (10.0, db / 20.0); }
                if (trimNow != trimTo) { trimNow += (trimTo - trimNow) * heatK; if (std::abs (trimTo - trimNow) < 1.0e-6) trimNow = trimTo; }
                if (trimNow != 1.0) { outL *= trimNow; outR *= trimNow; if (anyMulti) for (double& d : multi) d *= trimNow; }
            }
            outL *= fade; outR *= fade;
            if (anyMulti) for (double& d : multi) d *= fade;
        }
        // the eight channels of a Nave (zero when there is none): valid after process()
        bool hasMulti() const { return anyMulti; }
        const double* multiOut() const { return multi; }

        // editor thread: the last `n` scope points of a module, oldest first. fast = audio rate (every 2nd sample, 512 kept); slow = every 256th sample (128 kept)
        void scopeCopy (int m, bool fast, float* dst, int n) const
        {
            if (m < 0 || m >= kMaxModules) { for (int i = 0; i < n; ++i) dst[i] = 0.0f; return; }
            const unsigned size = fast ? kScopeFast : kScopeSlow;
            n = std::min<int> (n, (int) size);
            const unsigned w = (fast ? scopeFW : scopeSW).load (std::memory_order_acquire);
            for (int i = 0; i < n; ++i)
            {
                const unsigned idx = (w + size - (unsigned) n + (unsigned) i) & (size - 1);
                dst[i] = (fast ? scopeF[m][idx] : scopeS[m][idx]).load (std::memory_order_relaxed);
            }
        }
        static constexpr unsigned kScopeFast = 1024, kScopeSlow = 128;

    private:
        int batch = 0; bool dirty = false;
        void flush() { if (dirty) { dirty = false; compileImpl (true); } }
        struct NoMark { Graph& g; explicit NoMark (Graph& x) : g (x) { ++g.noMark; } ~NoMark() { --g.noMark; } };
        bool step (std::vector<std::string>& from, std::vector<std::string>& to, const Factory& make)
        {
            const std::string cur = saveText();
            while (! from.empty())
            {
                const std::string t = from.back(); from.pop_back();
                if (t == cur) continue;                          // an edit that changed nothing
                to.push_back (cur);
                markKey.clear();
                NoMark quiet (*this);
                return loadText (t, make);
            }
            return false;
        }
        std::vector<std::string> undoText, redoText;
        std::string markKey; double markAt = 0.0; int noMark = 0;

        struct Slot { std::unique_ptr<Module> m; std::vector<PortDef> ins, outs; float x = 0.0f, y = 0.0f; };
        struct Grave { std::unique_ptr<Module> m; int at; };
        struct Assign { int m = -1, p = -1; };

        // where the flame takes this card's dials: the module's usual places, and the patch's own on top
        void heatUp (int id)
        {
            Module& m = *slots[(size_t) id].m;
            m.clearHot();
            const auto pd = m.params();
            for (const auto& h : fire::usual (m.type()))
                for (size_t k = 0; k < pd.size() && k < (size_t) kMaxParams; ++k) if (std::strcmp (pd[k].id, h.dial) == 0) m.setHot ((int) k, h.to, h.dir);
            for (size_t k = 0; k < pd.size() && k < (size_t) kMaxParams; ++k) if (own[(size_t) id][k] >= 0.0f) m.setHot ((int) k, own[(size_t) id][k], 0);
            for (int k = 0; k < kMaxParams; ++k) { if (stay[(size_t) id][(size_t) k]) m.setHot (k, -1.0f, 0); m.setHotCurveOf (k, curv[(size_t) id][(size_t) k]); }
        }
        bool dial (int id, int k) const { return valid (id) && k >= 0 && k < slots[(size_t) id].m->paramCount(); }
        static std::string dialKey (const char* what, int id, int k) { return std::string (what) + std::to_string (id) + "_" + std::to_string (k); }
        // the fire's order only changes when a card gains or loses its last hot dial
        void reheat (int id) { Module& m = *slots[(size_t) id].m; const bool was = m.hasHot(); heatUp (id); if (m.hasHot() != was) orderFire(); }
        void clearDials (int id) { tFrom[(size_t) id] = tTo[(size_t) id] = -1.0f; own[(size_t) id].fill (-1.0f); stay[(size_t) id].fill (false); curv[(size_t) id].fill (0); }
        void writeDials (std::ostream& o, int i, int as, int np) const
        {
            if (tFrom[(size_t) i] >= 0.0f) o << "w " << as << ' ' << tFrom[(size_t) i] << ' ' << tTo[(size_t) i] << '\n';
            for (int k = 0; k < np && k < kMaxParams; ++k)
            {
                if (own[(size_t) i][(size_t) k] >= 0.0f) o << "h " << as << ' ' << k << ' ' << own[(size_t) i][(size_t) k] << '\n';
                if (curv[(size_t) i][(size_t) k] != 0) o << "hc " << as << ' ' << k << ' ' << curv[(size_t) i][(size_t) k] << '\n';   // (an older version skips these two)
                if (stay[(size_t) i][(size_t) k]) o << "hs " << as << ' ' << k << '\n';
            }
        }
        void orderFire() { if (batch > 0) { dirty = true; return; } quietNext = true; compileImpl (true); quietNext = false; }

        void retire (int id)
        {
            grave.push_back ({ std::move (slots[(size_t) id].m), compiles + 1 });   // gone from the next plan: freed once the audio thread runs that plan or a later one
            slots[(size_t) id].ins.clear(); slots[(size_t) id].outs.clear();
            offT[(size_t) id].store (false, std::memory_order_relaxed); coll[(size_t) id] = false; proof[(size_t) id] = false; clearDials (id);
        }

        // plans and modules the audio thread can no longer be using
        void purge()
        {
            const int av = activeVersion.load (std::memory_order_acquire);
            const Plan* c = cur.load (std::memory_order_acquire);
            plans.erase (std::remove_if (plans.begin(), plans.end(), [&] (const std::unique_ptr<Plan>& p) { return p.get() != c && p->version < av; }), plans.end());
            grave.erase (std::remove_if (grave.begin(), grave.end(), [&] (const Grave& g) { return g.at <= av; }), grave.end());
        }

        // builds a plan from the modules and fuses; false if there is a loop with no Return in it
        bool compile() { if (batch > 0) { dirty = true; return compileImpl (false); } return compileImpl (true); }

        // builds a plan from the modules and fuses; false if there is a loop with no Return in it. publish = false only checks the patch (used while a whole patch is being built)
        bool compileImpl (bool publish)
        {
            auto up = std::make_unique<Plan>();
            Plan& pl = *up;
            pl.version = compiles + 1;
            for (int i = 0; i < kMaxModules; ++i)
                if (slots[(size_t) i].m)
                {
                    pl.used[i] = true; pl.mod[i] = slots[(size_t) i].m.get();
                    pl.nIn[i] = (int) slots[(size_t) i].ins.size(); pl.nOut[i] = (int) slots[(size_t) i].outs.size();
                }
            int indeg[kMaxModules] {};
            unsigned mask[kMaxModules] {};
            for (const auto& f : fuses) if (f.tp < kMaxIn) mask[f.tm] |= 1u << f.tp;
            for (const auto& f : fuses)
            {
                Plan::In e; e.sm = f.fm; e.sp = f.fp; e.delayed = slots[(size_t) f.fm].m->breaksCycle();
                const Sig a = slots[(size_t) f.fm].outs[(size_t) f.fp].type, b = f.tp >= kParamBase ? Sig::Control : slots[(size_t) f.tm].ins[(size_t) f.tp].type;
                e.conv = (a == Sig::Clock && b != Sig::Clock) ? 2 : 0;
                e.mono = (a == Sig::Audio && b != Sig::Audio); e.dup = (a != Sig::Audio && b == Sig::Audio);
                e.srcType = a == Sig::Audio ? 0 : a == Sig::Control ? 1 : a == Sig::Gate ? 2 : 3;
                if (f.tp >= kParamBase) pl.par[f.tm].push_back (f.tp - kParamBase);
                pl.in[f.tm][f.tp] = e;
                if (! e.delayed) ++indeg[f.tm];
            }
            // liveness: back from every Out along every fuse
            bool again = true;
            for (int i = 0; i < kMaxModules; ++i) if (pl.used[i] && pl.mod[i]->isSink()) pl.live[i] = true;
            while (again)
            {
                again = false;
                for (const auto& f : fuses) if (pl.live[f.tm] && ! pl.live[f.fm]) { pl.live[f.fm] = true; again = true; }
            }
            // order: lowest id first among those ready (stable)
            bool done[kMaxModules] {};
            int placed = 0, usedCount = 0, lat[kMaxModules] {};
            for (int i = 0; i < kMaxModules; ++i) if (pl.used[i]) ++usedCount;
            while (placed < usedCount)
            {
                int pick = -1;
                for (int i = 0; i < kMaxModules; ++i) if (pl.used[i] && ! done[i] && indeg[i] == 0) { pick = i; break; }
                if (pick < 0) return false;                    // a loop: this plan is thrown away
                done[pick] = true; ++placed;
                int inLat = 0;
                auto isAudioEdge = [] (const Plan::In& e) { return e.sm >= 0 && ! e.delayed && e.conv == 0 && e.srcType == 0 && ! e.mono; };
                for (int k = 0; k < pl.nIn[pick]; ++k) { const auto& e = pl.in[pick][k]; if (isAudioEdge (e)) inLat = std::max (inLat, lat[e.sm]); }
                for (int k = 0; k < pl.nIn[pick]; ++k)           // hold the earlier audio paths back to meet the latest one
                {
                    auto& e = pl.in[pick][k]; auto& dl = delays[pick][k];
                    const int d = (pl.live[pick] && isAudioEdge (e)) ? inLat - lat[e.sm] : 0;
                    if (d > 0 && d < 65536)
                    {
                        if (! dl || (int) dl->buf.size() <= d) dl = std::make_shared<DelayLine> (d);
                        e.comp = d; e.dl = dl.get(); pl.keep.push_back (dl);
                    }
                    else dl.reset();
                }
                lat[pick] = inLat + pl.mod[pick]->latency();
                if (pl.live[pick]) { pl.order[pl.count++] = pick; if (pl.mod[pick]->isSink()) pl.latency = std::max (pl.latency, lat[pick]); }
                for (const auto& f : fuses) if (f.fm == pick && ! slots[(size_t) f.fm].m->breaksCycle()) --indeg[f.tm];
            }
            for (int i = 0; i < kMaxModules; ++i) if (pl.used[i]) pl.mod[i]->setConnected (mask[i]);
            for (int i = 0; i < kMaxModules; ++i)
                if (pl.used[i])
                    for (int o = 0; o < pl.nOut[i] && o < pl.nIn[i]; ++o)
                        pl.pass[i][o] = slots[(size_t) i].ins[(size_t) o].type == Sig::Audio && slots[(size_t) i].outs[(size_t) o].type == Sig::Audio;
            for (int i = 0; i < kSlots; ++i) if (assign[i].m >= 0 && valid (assign[i].m)) { pl.slotMod[i] = slots[(size_t) assign[i].m].m.get(); pl.slotParam[i] = assign[i].p; }
            if (! publish) return true;
            {   // the fire's road: how many cards stand between each card and an Out (the longest way), then the cards that can burn in that order, evenly along the burn
                int far[kMaxModules] {};
                for (int i = 0; i < kMaxModules; ++i) { pl.fireAt[i] = -1.0; pl.fireEnd[i] = 0.0; }
                for (int k = pl.count - 1; k >= 0; --k)
                {
                    const int m = pl.order[k];
                    if (pl.mod[m]->breaksCycle()) continue;                          // (the way back through a Return is not a road to the Out)
                    for (const auto& f : fuses) if (f.fm == m && pl.live[f.tm]) far[m] = std::max (far[m], far[f.tm] + 1);
                }
                std::vector<int> steps;
                auto keyOnly = [&] (int m)                                       // heard only by a Key jack (a gate, a compressor): lit, it would hold that shut for good
                {
                    int to = 0; for (const auto& f : fuses) if (f.fm == m && pl.live[f.tm]) { ++to; if (f.tp >= (int) slots[(size_t) f.tm].ins.size() || std::strcmp (slots[(size_t) f.tm].ins[(size_t) f.tp].id, "key") != 0) return false; }
                    return to > 0;
                };
                auto burns = [&] (int m) { return ! proof[(size_t) m] && ! offT[m].load (std::memory_order_relaxed) && pl.mod[m]->hasHot() && ! keyOnly (m); };
                for (int k = 0; k < pl.count; ++k) if (burns (pl.order[k])) steps.push_back (far[pl.order[k]]);
                std::sort (steps.begin(), steps.end(), std::greater<int>()); steps.erase (std::unique (steps.begin(), steps.end()), steps.end());
                pl.fireSteps = (int) steps.size();
                for (int k = 0; k < pl.count; ++k)
                {
                    const int m = pl.order[k]; if (! burns (m)) continue;
                    const auto at = std::find (steps.begin(), steps.end(), far[m]) - steps.begin();
                    pl.fireAt[m] = (double) at / (double) steps.size() * 0.96;
                    if (tFrom[(size_t) m] >= 0.0f) { pl.fireAt[m] = tFrom[(size_t) m]; pl.fireEnd[m] = tTo[(size_t) m]; }
                }
                pl.quiet = quietNext;
            }
            {
                const Plan* prev = cur.load (std::memory_order_acquire);                 // a module new to the patch starts with its dials where they are set
                for (int i = 0; i < kMaxModules; ++i) if (pl.used[i] && (prev == nullptr || prev->mod[i] != pl.mod[i])) pl.mod[i]->snapParams();
            }
            ++compiles;
            plans.push_back (std::move (up));
            cur.store (plans.back().get(), std::memory_order_release);
            purge();
            return true;
        }

        double sr = 48000.0;
        std::array<Slot, kMaxModules> slots;
        Assign assign[kSlots];
        std::vector<Fuse> fuses;
        std::vector<Grave> grave;
        std::shared_ptr<DelayLine> delays[kMaxModules][kMaxIn];
        std::vector<std::unique_ptr<Plan>> plans;
        int compiles = 0;
        std::atomic<const Plan*> cur { nullptr };
        std::atomic<int> activeVersion { 0 };
        std::atomic<bool> again { false };
        void startOver (const Plan& pl)
        {
            for (int k = 0; k < pl.count; ++k)
            {
                const int m = pl.order[k];
                pl.mod[m]->snapParams(); pl.mod[m]->reset(); pl.mod[m]->stopCooling();
                for (int o = 0; o < kMaxOut; ++o) vals[m][o] = held[m][o] = {};
                for (int t = 0; t < kMaxTargets; ++t)
                {
                    conv[m][t] = 0.0; bs[m][t] = 0.0;
                    if (const Plan::In& e = pl.in[m][t]; e.comp > 0 && e.dl != nullptr) { std::fill (e.dl->buf.begin(), e.dl->buf.end(), Val {}); e.dl->w = 0; }
                }
            }
        }
        // audio thread
        const Plan* active = nullptr;
        Val vals[kMaxModules][kMaxOut] {}, held[kMaxModules][kMaxOut] {};
        double conv[kMaxModules][kMaxTargets] {};
        double multi[8] {}; bool anyMulti = false;
        float slotLast[kSlots] {}; bool slotInit = false;
        std::atomic<float> amt[kMaxModules][kMaxTargets], swg[kMaxModules][kMaxTargets], bnd[kMaxModules][kMaxTargets];
        double bs[kMaxModules][kMaxTargets] {};      // the bend as the audio thread follows it
        std::atomic<float> peek[kMaxModules][kMaxOut], lvl[kMaxModules][kMaxOut];
        float lvlAcc[kMaxModules][kMaxOut] {};
        unsigned peekTick = 0, scopeTick = 0;
        float scopeNow[kMaxModules] {}, scopeHold[kMaxModules] {};
        std::atomic<float> scopeF[kMaxModules][kScopeFast], scopeS[kMaxModules][kScopeSlow];
        std::atomic<unsigned> scopeFW { 0 }, scopeSW { 0 };
        // the fire
        static constexpr double kCatch = 0.5;                  // how hot a card is the moment it catches
        std::array<bool, kMaxModules> proof {};                // message thread: cards the fire passes over
        std::array<std::array<bool, kMaxParams>, kMaxModules> stay {};
        std::array<std::array<int, kMaxParams>, kMaxModules> curv {};
        std::array<float, kMaxModules> tFrom = none(), tTo = none();
        static std::array<float, kMaxModules> none() { std::array<float, kMaxModules> a; a.fill (-1.0f); return a; }
        std::atomic<float> mixTo { kNoHot }, outTo { kNoHot };
        std::atomic<bool> ringOut { false };
        std::array<std::array<float, kMaxParams>, kMaxModules> own = [] { std::array<std::array<float, kMaxParams>, kMaxModules> a; for (auto& r : a) r.fill (-1.0f); return a; }();
        bool quietNext = false;
        std::atomic<float> fireTo { 0.0f }, heatSeen[kMaxModules] {};
        std::array<std::atomic<float>, 6> trim {};
        float heat[kMaxModules] {};
        bool burning = false, dropped = false; double wasHot = 0.0, flameSeen = 0.0, heatK = 0.001, coolK = 0.001;
        double trimDb = 0.0, trimTo = 1.0, trimNow = 1.0;
        double fade = 1.0, smoothK = 0.003, swingK = 0.001; int fadeDir = 0, fadeN = 144;
        std::atomic<bool> offT[kMaxModules] {};       // powered off (the audio thread follows it with a short glide: offG)
        bool coll[kMaxModules] {};                    // card collapsed in the window (message thread only)
        double offG[kMaxModules] {}, offK = 0.01;
    };
}

#include "ConflagrationFire.h"
