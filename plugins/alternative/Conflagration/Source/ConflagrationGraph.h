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
#include <cstring>
#include <functional>
#include <memory>
#include <sstream>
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
    // every module dial is 0..1; a dial with names (Filter's Type) is a row of steps and shows the name of the step
    struct ParamDef { const char* id; const char* name; float def; const char* const* names = nullptr; int nNames = 0; };
    inline int stepOf (float v, int n) { return std::clamp ((int) (v * (float) n), 0, n - 1); }
    inline float stepValue (int i, int n) { return ((float) i + 0.5f) / (float) n; }

    constexpr int kSlots = 16;
    constexpr int kMaxModules = 32, kMaxIn = 6, kMaxOut = 8, kMaxParams = 10, kMaxFuses = 64;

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
        virtual std::string getText() const { return {}; }
        virtual int latency() const { return 0; }               // samples (Pitch)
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
    // delay compensation: a short path that meets a longer one (Pitch has latency) is held back so both arrive together
    struct DelayLine
    {
        explicit DelayLine (int need) { unsigned n = 2048; while ((int) n <= need) n <<= 1; buf.assign (n, Val {}); mask = n - 1; }
        std::vector<Val> buf; unsigned mask = 0, w = 0;
    };

    struct Plan
    {
        struct In { int sm = -1, sp = 0; bool delayed = false; int conv = 0; int srcType = 0; int comp = 0; DelayLine* dl = nullptr; };   // conv: 0 none, 1 follower, 2 clock pulse; srcType: 0 audio, 1 control, 2 gate, 3 clock
        int version = 0, latency = 0;
        Module* slotMod[kSlots] {};
        int slotParam[kSlots] {};
        int count = 0;
        int order[kMaxModules] {};
        bool used[kMaxModules] {}, live[kMaxModules] {};
        Module* mod[kMaxModules] {};
        int nIn[kMaxModules] {}, nOut[kMaxModules] {};
        In in[kMaxModules][kMaxIn];
        std::vector<std::shared_ptr<DelayLine>> keep;   // the delay lines this plan uses stay alive as long as it does
    };

    struct Refusal { bool ok = true; std::string why; };

    //==========================================================================
    class Graph
    {
    public:
        struct Fuse { int fm, fp, tm, tp; };
        using Factory = std::function<std::unique_ptr<Module> (const std::string&)>;

        Graph() { for (auto& row : amt) for (auto& a : row) a.store (1.0f); for (auto& row : peek) for (auto& a : row) a.store (0.0f);
                   for (auto& row : scopeF) for (auto& a : row) a.store (0.0f);
                   for (auto& row : scopeS) for (auto& a : row) a.store (0.0f); }

        void prepare (double sampleRate)
        {
            sr = sampleRate; fadeN = std::max (8, (int) (0.003 * sr));
            for (auto& s : slots) if (s.m) s.m->prepare (sr);
            for (auto& g : vals) for (auto& v : g) v = {};
            for (auto& g : held) for (auto& v : g) v = {};
            std::memset (conv, 0, sizeof conv);
            for (auto& row : delays) for (auto& d : row) d.reset();
            compile();
        }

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
            if ((int) s.ins.size() > kMaxIn || (int) s.outs.size() > kMaxOut) { s.ins.clear(); s.outs.clear(); return -1; }
            s.m = std::move (m);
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
            for (auto& row : amt) for (auto& a : row) a.store (1.0f);
            for (int i = 0; i < kMaxModules; ++i) if (slots[(size_t) i].m) retire (i);
            compile();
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
            mark();
            const auto saved = fuses;
            fuses.erase (std::remove_if (fuses.begin(), fuses.end(), [&] (const Fuse& f) { return f.tm == tm && f.tp == tp; }), fuses.end());   // an input takes one fuse
            fuses.push_back ({ fm, fp, tm, tp });
            const float keep = amt[tm][tp].load();
            amt[tm][tp].store (1.0f);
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
            setAmount (tm, tp, 1.0f);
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
        float amount (int tm, int tp) const { return (tm >= 0 && tm < kMaxModules && tp >= 0 && tp < kMaxIn) ? amt[tm][tp].load (std::memory_order_relaxed) : 1.0f; }
        void setAmount (int tm, int tp, float a) { if (tm >= 0 && tm < kMaxModules && tp >= 0 && tp < kMaxIn) amt[tm][tp].store (std::clamp (a, -1.0f, 1.0f), std::memory_order_relaxed); }

        // the latest value at an output (control and gate: the signal, -1 to 1; audio: its level) and what arrives at an input after its fuse's amount:
        // for the window to draw, refreshed every 16 samples
        float peekOut (int m, int o) const { return (m >= 0 && m < kMaxModules && o >= 0 && o < kMaxOut) ? peek[m][o].load (std::memory_order_relaxed) : 0.0f; }
        float peekIn (int tm, int tp) const
        {
            for (const auto& f : fuses) if (f.tm == tm && f.tp == tp) return peekOut (f.fm, f.fp) * amount (tm, tp);
            return 0.0f;
        }

        void setPos (int id, float x, float y) { if (valid (id)) { slots[(size_t) id].x = x; slots[(size_t) id].y = y; } }
        void getPos (int id, float& x, float& y) const { x = valid (id) ? slots[(size_t) id].x : 0.0f; y = valid (id) ? slots[(size_t) id].y : 0.0f; }
        const std::vector<PortDef>& insOf (int id) const { return slots[(size_t) id].ins; }
        const std::vector<PortDef>& outsOf (int id) const { return slots[(size_t) id].outs; }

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
                for (int k = 0; k < np; ++k) o << ' ' << s.m->param (k);
                o << '\n';
                const std::string t = s.m->getText();
                if (! t.empty()) { o << "t " << i << ' '; for (char ch : t) { if (ch == '\n') o << "\\n"; else if (ch == '\\') o << "\\\\"; else o << ch; } o << '\n'; }
            }
            for (const auto& f : fuses) { o << "f " << f.fm << ' ' << f.fp << ' ' << f.tm << ' ' << f.tp; const float a = amount (f.tm, f.tp); if (a != 1.0f) o << ' ' << a; o << '\n'; }
            for (int i = 0; i < kSlots; ++i) if (assign[i].m >= 0) o << "s " << i << ' ' << assign[i].m << ' ' << assign[i].p << '\n';
            return o.str();
        }

        // false (and the patch untouched) if the text is not a patch
        bool loadText (const std::string& text, const Factory& make)
        {
            if (text.rfind ("CFL1", 0) != 0) return false;     // not a patch: leave the one we have alone
            mark(); NoMark quiet (*this);
            removeAll();
            std::istringstream in (text); std::string line;
            std::getline (in, line);
            struct F { int a, b, c, d; float amount; }; std::vector<F> fs; std::vector<std::array<int, 3>> sl;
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
                else if (tag == "f") { F f; f.amount = 1.0f; if (ls >> f.a >> f.b >> f.c >> f.d) { float am; if (ls >> am) f.amount = am; fs.push_back (f); } }
                else if (tag == "s") { int a, b, c; if (ls >> a >> b >> c) sl.push_back ({ a, b, c }); }
            }
            for (const auto& f : fs) if (connect (f.a, f.b, f.c, f.d).ok) setAmount (f.c, f.d, f.amount);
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
            else if (want != active && fadeDir == 0) { fadeDir = -1; }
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
                    if (e.comp > 0) { DelayLine& d = *e.dl; d.buf[d.w & d.mask] = v; v = d.buf[(d.w - (unsigned) e.comp) & d.mask]; ++d.w; }
                    if (e.srcType <= 1) { const float a = amt[m][i].load (std::memory_order_relaxed); if (a != 1.0f) { v.l *= (double) a; v.r *= (double) a; } }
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
                scopeNow[m] = pl.nOut[m] > 0 ? (float) out[0].l : 0.0f;
                if (pl.mod[m]->isSink()) { const Val s = pl.mod[m]->sinkValue(); outL += s.l; outR += s.r; scopeNow[m] = (float) s.l; }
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
            // the tiny scopes: the first output (the sound going in, for the Out), every other sample for audio-rate views and one per 256 for slow ones
            const unsigned n = ++scopeTick;
            if ((n & 1u) == 0)
            {
                const unsigned w = (n >> 1) & (kScopeFast - 1);
                for (int k = 0; k < pl.count; ++k) scopeF[pl.order[k]][w].store (scopeNow[pl.order[k]], std::memory_order_relaxed);
                scopeFW.store ((w + 1) & (kScopeFast - 1), std::memory_order_release);
            }
            if ((n & 255u) == 0)
            {
                const unsigned w = (n >> 8) & (kScopeSlow - 1);
                for (int k = 0; k < pl.count; ++k) { scopeS[pl.order[k]][w].store (scopeHold[pl.order[k]], std::memory_order_relaxed); scopeHold[pl.order[k]] = 0.0f; }
                scopeSW.store ((w + 1) & (kScopeSlow - 1), std::memory_order_release);
            }
            outL *= fade; outR *= fade;
        }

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
        static constexpr unsigned kScopeFast = 512, kScopeSlow = 128;

    private:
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

        void retire (int id)
        {
            grave.push_back ({ std::move (slots[(size_t) id].m), compiles + 1 });   // gone from the next plan: freed once the audio thread runs that plan or a later one
            slots[(size_t) id].ins.clear(); slots[(size_t) id].outs.clear();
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
        bool compile()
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
            for (const auto& f : fuses) mask[f.tm] |= 1u << f.tp;
            for (const auto& f : fuses)
            {
                Plan::In e; e.sm = f.fm; e.sp = f.fp; e.delayed = slots[(size_t) f.fm].m->breaksCycle();
                const Sig a = slots[(size_t) f.fm].outs[(size_t) f.fp].type, b = slots[(size_t) f.tm].ins[(size_t) f.tp].type;
                e.conv = (a == Sig::Audio && b == Sig::Control) ? 1 : (a == Sig::Clock && b == Sig::Gate) ? 2 : 0;
                e.srcType = a == Sig::Audio ? 0 : a == Sig::Control ? 1 : a == Sig::Gate ? 2 : 3;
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
                auto isAudioEdge = [] (const Plan::In& e) { return e.sm >= 0 && ! e.delayed && e.conv == 0 && e.srcType == 0; };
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
            for (int i = 0; i < kSlots; ++i) if (assign[i].m >= 0 && valid (assign[i].m)) { pl.slotMod[i] = slots[(size_t) assign[i].m].m.get(); pl.slotParam[i] = assign[i].p; }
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
        // audio thread
        const Plan* active = nullptr;
        Val vals[kMaxModules][kMaxOut] {}, held[kMaxModules][kMaxOut] {};
        double conv[kMaxModules][kMaxIn] {};
        float slotLast[kSlots] {}; bool slotInit = false;
        std::atomic<float> amt[kMaxModules][kMaxIn];
        std::atomic<float> peek[kMaxModules][kMaxOut];
        unsigned peekTick = 0, scopeTick = 0;
        float scopeNow[kMaxModules] {}, scopeHold[kMaxModules] {};
        std::atomic<float> scopeF[kMaxModules][kScopeFast], scopeS[kMaxModules][kScopeSlow];
        std::atomic<unsigned> scopeFW { 0 }, scopeSW { 0 };
        double fade = 1.0; int fadeDir = 0, fadeN = 144;
    };
}
