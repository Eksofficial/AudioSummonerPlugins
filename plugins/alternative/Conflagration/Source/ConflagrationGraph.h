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
#include <cmath>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace cfl
{
    enum class Sig { Audio, Control, Gate, Clock };

    inline bool compatible (Sig from, Sig to)
    {
        return from == to || (from == Sig::Audio && to == Sig::Control) || (from == Sig::Gate && to == Sig::Control) || (from == Sig::Clock && to == Sig::Gate);
    }
    inline const char* sigName (Sig s)
    {
        switch (s) { case Sig::Audio: return "audio"; case Sig::Control: return "control"; case Sig::Gate: return "gate"; default: return "clock"; }
    }

    struct Val { double l = 0.0, r = 0.0; };                 // audio: stereo; control, gate and clock use l only
    struct PortDef { const char* id; const char* name; Sig type; };
    struct ParamDef { const char* id; const char* name; float def; };   // every module dial is 0..1

    constexpr int kMaxModules = 32, kMaxIn = 4, kMaxOut = 8, kMaxParams = 8, kMaxFuses = 64;

    struct Context { double sr = 48000.0, inL = 0.0, inR = 0.0, bpm = 120.0, ppq = 0.0; bool playing = false; };   // ppq: the host's position in quarter notes

    //==========================================================================
    class Module
    {
    public:
        Module() { for (auto& v : p) v.store (0.0f, std::memory_order_relaxed); }
        virtual ~Module() = default;

        virtual const char* type() const = 0;
        virtual const char* title() const = 0;
        virtual std::vector<PortDef> ins() const { return {}; }
        virtual std::vector<PortDef> outs() const { return {}; }
        virtual std::vector<ParamDef> params() const { return {}; }
        virtual bool breaksCycle() const { return false; }     // a Return: its outputs are read one sample late
        virtual bool isSink() const { return false; }          // an Out: where the patch is heard
        virtual Val sinkValue() const { return {}; }
        virtual void prepare (double sampleRate) { sr = sampleRate; }
        virtual void reset() {}
        virtual void process (const Context& c, const Val* in, Val* out) = 0;   // one sample

        virtual void setText (const std::string&) {}           // a module with writing (Morse)
        // which inputs have a fuse on them (set by the graph whenever the patch changes)
        void setConnected (unsigned mask) { conn.store (mask, std::memory_order_relaxed); }
        bool connected (int i) const { return (conn.load (std::memory_order_relaxed) >> i) & 1u; }

        float param (int i) const { return p[(size_t) i].load (std::memory_order_relaxed); }
        void setParam (int i, float v) { p[(size_t) i].store (std::clamp (v, 0.0f, 1.0f), std::memory_order_relaxed); }
        void applyDefaults() { const auto d = params(); for (size_t i = 0; i < d.size() && i < (size_t) kMaxParams; ++i) setParam ((int) i, d[i].def); }

    protected:
        double sr = 48000.0;
    private:
        std::array<std::atomic<float>, kMaxParams> p;
        std::atomic<unsigned> conn { 0u };
    };

    //==========================================================================
    // What the audio thread runs. Built on the message thread, never changed once published.
    struct Plan
    {
        struct In { int sm = -1, sp = 0; bool delayed = false; int conv = 0; };   // conv: 0 none, 1 follower, 2 clock pulse
        int count = 0;
        int order[kMaxModules] {};
        bool used[kMaxModules] {}, live[kMaxModules] {};
        Module* mod[kMaxModules] {};
        int nIn[kMaxModules] {}, nOut[kMaxModules] {};
        In in[kMaxModules][kMaxIn];
    };

    struct Refusal { bool ok = true; std::string why; };

    //==========================================================================
    class Graph
    {
    public:
        struct Fuse { int fm, fp, tm, tp; };

        void prepare (double sampleRate)
        {
            sr = sampleRate; fadeN = std::max (8, (int) (0.003 * sr));
            for (auto& s : slots) if (s.m) s.m->prepare (sr);
            for (auto& g : vals) for (auto& v : g) v = {};
            for (auto& g : held) for (auto& v : g) v = {};
            std::memset (conv, 0, sizeof conv);
            compile();
        }

        // ---- message thread ----
        int add (std::unique_ptr<Module> m)
        {
            if (! m) return -1;
            for (int i = 0; i < kMaxModules; ++i)
                if (! slots[(size_t) i].m)
                {
                    auto& s = slots[(size_t) i];
                    m->applyDefaults(); m->prepare (sr); m->reset();
                    s.ins = m->ins(); s.outs = m->outs();
                    if ((int) s.ins.size() > kMaxIn || (int) s.outs.size() > kMaxOut) return -1;
                    s.m = std::move (m);
                    compile();
                    return i;
                }
            return -1;   // 32 modules at most
        }

        bool remove (int id)
        {
            if (! valid (id)) return false;
            fuses.erase (std::remove_if (fuses.begin(), fuses.end(), [id] (const Fuse& f) { return f.fm == id || f.tm == id; }), fuses.end());
            compile();                                         // the plan stops using it first
            grave.push_back ({ std::move (slots[(size_t) id].m), compiles });
            slots[(size_t) id].ins.clear(); slots[(size_t) id].outs.clear();
            return true;
        }

        Refusal connect (int fm, int fp, int tm, int tp)
        {
            if (! valid (fm) || ! valid (tm)) return { false, "no such module" };
            if (fm == tm) return { false, "a module cannot feed itself" };
            const auto& fs = slots[(size_t) fm]; const auto& ts = slots[(size_t) tm];
            if (fp < 0 || fp >= (int) fs.outs.size()) return { false, "no such output" };
            if (tp < 0 || tp >= (int) ts.ins.size()) return { false, "no such input" };
            const Sig a = fs.outs[(size_t) fp].type, b = ts.ins[(size_t) tp].type;
            if (! compatible (a, b))
                return { false, std::string ("a ") + sigName (a) + " fuse cannot feed a " + sigName (b) + " jack" };
            if ((int) fuses.size() >= kMaxFuses) return { false, "too many fuses" };
            const auto saved = fuses;
            fuses.erase (std::remove_if (fuses.begin(), fuses.end(), [&] (const Fuse& f) { return f.tm == tm && f.tp == tp; }), fuses.end());   // an input takes one fuse
            fuses.push_back ({ fm, fp, tm, tp });
            if (! compile())
            {
                fuses = saved; compile();
                return { false, "that would make a loop: put a Return in it" };
            }
            return {};
        }

        void disconnect (int tm, int tp)
        {
            fuses.erase (std::remove_if (fuses.begin(), fuses.end(), [&] (const Fuse& f) { return f.tm == tm && f.tp == tp; }), fuses.end());
            compile();
        }

        bool valid (int id) const { return id >= 0 && id < kMaxModules && slots[(size_t) id].m != nullptr; }
        Module* get (int id) const { return valid (id) ? slots[(size_t) id].m.get() : nullptr; }
        const std::vector<Fuse>& allFuses() const { return fuses; }
        bool isLive (int id) const { const Plan* p = cur.load (std::memory_order_acquire); return p != nullptr && id >= 0 && id < kMaxModules && p->live[id]; }
        std::vector<int> order() const { std::vector<int> o; const Plan* p = cur.load (std::memory_order_acquire); if (p) for (int i = 0; i < p->count; ++i) o.push_back (p->order[i]); return o; }
        int moduleCount() const { int n = 0; for (auto& s : slots) if (s.m) ++n; return n; }

        // ---- audio thread ----
        inline void process (const Context& c, double& outL, double& outR)
        {
            const Plan* want = cur.load (std::memory_order_acquire);
            if (active == nullptr) active = want;
            else if (want != active && fadeDir == 0) { fadeDir = -1; }
            if (fadeDir < 0)
            {
                fade -= 1.0 / (double) fadeN;
                if (fade <= 0.0) { fade = 0.0; active = cur.load (std::memory_order_acquire); fadeDir = 1; }
            }
            else if (fadeDir > 0)
            {
                fade += 1.0 / (double) fadeN;
                if (fade >= 1.0) { fade = 1.0; fadeDir = 0; }
            }
            outL = outR = 0.0;
            if (active == nullptr) return;
            const Plan& pl = *active;
            Val in[kMaxIn], out[kMaxOut];
            for (int k = 0; k < pl.count; ++k)
            {
                const int m = pl.order[k];
                for (int i = 0; i < pl.nIn[m]; ++i)
                {
                    const Plan::In& e = pl.in[m][i];
                    if (e.sm < 0) { in[i] = {}; continue; }
                    Val v = e.delayed ? held[e.sm][e.sp] : vals[e.sm][e.sp];
                    if (e.conv == 1)
                    {
                        const double x = std::max (std::abs (v.l), std::abs (v.r)), s = conv[m][i];
                        conv[m][i] = s + (x - s) * (x > s ? 0.2 : 0.002);
                        v = { std::min (1.0, conv[m][i] * 2.0), 0.0 };
                    }
                    else if (e.conv == 2)
                    {
                        if (v.l > 0.5) conv[m][i] = 0.002 * c.sr;
                        v = { conv[m][i] > 0.0 ? 1.0 : 0.0, 0.0 };
                        if (conv[m][i] > 0.0) conv[m][i] -= 1.0;
                    }
                    in[i] = v;
                }
                for (int o = 0; o < kMaxOut; ++o) out[o] = {};
                pl.mod[m]->process (c, in, out);
                for (int o = 0; o < pl.nOut[m]; ++o) vals[m][o] = out[o];
                if (pl.mod[m]->isSink()) { const Val s = pl.mod[m]->sinkValue(); outL += s.l; outR += s.r; }
            }
            for (int k = 0; k < pl.count; ++k)
            {
                const int m = pl.order[k];
                if (pl.mod[m]->breaksCycle()) for (int o = 0; o < pl.nOut[m]; ++o) held[m][o] = vals[m][o];   // read one sample late
            }
            outL *= fade; outR *= fade;
        }

    private:
        struct Slot { std::unique_ptr<Module> m; std::vector<PortDef> ins, outs; };
        struct Grave { std::unique_ptr<Module> m; int at; };

        // builds a plan from the modules and fuses; false if there is a loop with no Return in it
        bool compile()
        {
            Plan& pl = plans[(size_t) (planNext++ % 4)];
            pl = Plan();
            for (int i = 0; i < kMaxModules; ++i)
                if (slots[(size_t) i].m)
                {
                    pl.used[i] = true; pl.mod[i] = slots[(size_t) i].m.get();
                    pl.nIn[i] = (int) slots[(size_t) i].ins.size(); pl.nOut[i] = (int) slots[(size_t) i].outs.size();
                }
            int indeg[kMaxModules] {};
            unsigned mask[kMaxModules] {};
            for (const auto& f : fuses) mask[f.tm] |= 1u << f.tp;
            for (int i = 0; i < kMaxModules; ++i) if (pl.used[i]) pl.mod[i]->setConnected (mask[i]);
            for (const auto& f : fuses)
            {
                Plan::In e; e.sm = f.fm; e.sp = f.fp; e.delayed = slots[(size_t) f.fm].m->breaksCycle();
                const Sig a = slots[(size_t) f.fm].outs[(size_t) f.fp].type, b = slots[(size_t) f.tm].ins[(size_t) f.tp].type;
                e.conv = (a == Sig::Audio && b == Sig::Control) ? 1 : (a == Sig::Clock && b == Sig::Gate) ? 2 : 0;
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
            int placed = 0, usedCount = 0;
            for (int i = 0; i < kMaxModules; ++i) if (pl.used[i]) ++usedCount;
            while (placed < usedCount)
            {
                int pick = -1;
                for (int i = 0; i < kMaxModules; ++i) if (pl.used[i] && ! done[i] && indeg[i] == 0) { pick = i; break; }
                if (pick < 0) { --planNext; return false; }   // a loop: this plan is thrown away
                done[pick] = true; ++placed;
                if (pl.live[pick]) pl.order[pl.count++] = pick;
                for (const auto& f : fuses) if (f.fm == pick && ! slots[(size_t) f.fm].m->breaksCycle()) --indeg[f.tm];
            }
            ++compiles;
            for (size_t i = 0; i < grave.size();) { if (compiles - grave[i].at >= 3) grave.erase (grave.begin() + (long) i); else ++i; }
            cur.store (&pl, std::memory_order_release);
            return true;
        }

        double sr = 48000.0;
        std::array<Slot, kMaxModules> slots;
        std::vector<Fuse> fuses;
        std::vector<Grave> grave;
        Plan plans[4];
        int planNext = 0, compiles = 0;
        std::atomic<const Plan*> cur { nullptr };
        // audio thread
        const Plan* active = nullptr;
        Val vals[kMaxModules][kMaxOut] {}, held[kMaxModules][kMaxOut] {};
        double conv[kMaxModules][kMaxIn] {};
        double fade = 1.0; int fadeDir = 0, fadeN = 144;
    };
}
