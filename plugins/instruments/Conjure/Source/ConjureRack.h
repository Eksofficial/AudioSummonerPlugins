#pragma once

// The Rack: Summoner FX you own, inside Conjure (3 slots, after the master built-ins, before the limiter).
//
// The engines are compiled in (the kit's plain-C++ `Dsp` of each plugin); a slot can use one only if you own
// it: free plugins when they are installed (a <Name>.vst3 in the usual VST3 folders), paid ones with a license
// key (a checker the plugin supplies). Locked entries are listed greyed out. An engine can sit in one slot at a time.
// Engines for the entries you own are built in prepare(), so choosing never allocates on the audio thread.
// A generic panel in the editor shows each engine's parameters from its own ParamInfo table.
//
// Rack FX start from a plugin's defaults; presets are the plugin's own factory presets.
//
// Test: tests/t_tools.cpp (Rack section).

#include "ConjureEngine.h"
#include "SkParams.h"
#include "SkSpatial.h"
#include <atomic>
#include <filesystem>
#include <memory>
#include <string>

#include "../../../cantrips/Gnomicide/Source/GnomicideDsp.h"
#include "../../../cantrips/Mimic/Source/MimicDsp.h"
#include "../../../cantrips/Bonecrawl/Source/BonecrawlDsp.h"
#include "../../../cantrips/Sieve/Source/SieveDsp.h"
#include "../../../cantrips/Behemoth/Source/BehemothDsp.h"
#include "../../../cantrips/Polymorph/Source/PolymorphDsp.h"
#include "../../../cantrips/ItsComing/Source/ItsComingDsp.h"

namespace conjure { namespace rack
{
    constexpr int kEntries = 7, kSlots = 3, kMaxParams = 40;

    struct Entry
    {
        const char* id;
        const char* name;
        const char* bundle;      // <bundle>.vst3 when installed
        int product;             // 0 = free; otherwise a license product number the checker understands
        int numParams;
        const sk::ParamInfo* params;
        const std::vector<sk::Preset>& (*presets)();
    };

    inline const Entry* entries()
    {
        static const Entry t[kEntries] = {
            { "gnomicide", "Gnomicide", "Gnomicide", 0, gnm::kNumParams,  gnm::kParams,  &gnm::presets },
            { "mimic",     "Mimic",     "Mimic",     0, mmc::kNumParams,  mmc::kParams,  &mmc::presets },
            { "bonecrawl", "Bonecrawl", "Bonecrawl", 0, bcr::kNumParams,  bcr::kParams,  &bcr::presets },
            { "sieve",     "Sieve",     "Sieve",     0, siv::kNumParams,  siv::kParams,  &siv::presets },
            { "behemoth",  "Behemoth",  "Behemoth",  0, bhm::kNumParams,  bhm::kParams,  &bhm::presets },
            { "polymorph", "Polymorph", "Polymorph", 0, poly::kNumParams, poly::kParams, &poly::presets },
            { "itscoming", "It's Coming", "ItsComing", 0, itc::kNumParams, itc::kParams, &itc::presets },
        };
        return t;
    }

    // ---------------------------------------------------------------- ownership
    // Bit i set = entry i may be used. The default allows all (tests, offline renders); the plugin sets it at load.
    inline std::atomic<unsigned>& ownedMask()
    {
        static std::atomic<unsigned> m { (1u << kEntries) - 1u };
        return m;
    }

    inline std::vector<std::filesystem::path> vst3Folders()
    {
        std::vector<std::filesystem::path> d;
        auto env = [] (const char* n) { const char* v = std::getenv (n); return v ? std::string (v) : std::string(); };
        if (auto pf = env ("CommonProgramFiles"); ! pf.empty()) d.push_back (std::filesystem::path (pf) / "VST3");
        d.push_back ("C:/Program Files/Common Files/VST3");
        if (auto la = env ("LOCALAPPDATA"); ! la.empty()) d.push_back (std::filesystem::path (la) / "Programs" / "Common" / "VST3");
        d.push_back ("/Library/Audio/Plug-Ins/VST3");
        if (auto h = env ("HOME"); ! h.empty()) { d.push_back (std::filesystem::path (h) / "Library/Audio/Plug-Ins/VST3"); d.push_back (std::filesystem::path (h) / ".vst3"); }
        d.push_back ("/usr/lib/vst3");
        d.push_back ("/usr/local/lib/vst3");
        return d;
    }

    // Which entries this computer owns. `isLicensed` answers for paid entries (null: paid entries stay locked).
    inline unsigned installedMask (bool (*isLicensed) (int product) = nullptr)
    {
        unsigned m = 0;
        const auto dirs = vst3Folders();
        for (int i = 0; i < kEntries; ++i)
        {
            const Entry& e = entries()[i];
            if (e.product != 0) { if (isLicensed && isLicensed (e.product)) m |= 1u << i; continue; }
            for (const auto& dir : dirs)
            {
                std::error_code ec;
                if (std::filesystem::exists (dir / (std::string (e.bundle) + ".vst3"), ec)) { m |= 1u << i; break; }
            }
        }
        return m;
    }

    // ---------------------------------------------------------------- engines
    struct FxBase
    {
        virtual ~FxBase() = default;
        virtual void prepare (double sr) = 0;
        virtual void reset() = 0;
        virtual void set (const float* v) = 0;
        virtual void process (double& l, double& r) = 0;
        virtual int latency() const = 0;
    };

    template <class D>
    struct FxImpl final : FxBase
    {
        D dsp;
        std::vector<float> v;
        int count = 0, n = 0;
        explicit FxImpl (int numParams) : v ((size_t) numParams, 0.0f), n (numParams) {}
        void prepare (double sr) override { dsp.prepare (sr); dsp.regenerate (1u); dsp.setOutput (sk::OutMode::stereo, 0.0); count = 0; }
        void reset() override { dsp.reset(); count = 0; }
        void set (const float* x) override { for (int i = 0; i < n; ++i) v[(size_t) i] = x[i]; count = 0; }
        void process (double& l, double& r) override
        {
            if (count-- <= 0) { dsp.setParams (v.data()); count = 63; }     // the kit calls setParams once per block
            double out[sk::MaxOut];
            dsp.process (l, r, out);
            l = out[0]; r = out[1];
        }
        int latency() const override { return dsp.getLatencySamples(); }
    };

    inline std::unique_ptr<FxBase> makeFx (int entry)
    {
        const int n = entries()[entry].numParams;
        switch (entry)
        {
            case 0: return std::make_unique<FxImpl<gnm::Dsp>> (n);
            case 1: return std::make_unique<FxImpl<mmc::Dsp>> (n);
            case 2: return std::make_unique<FxImpl<bcr::Dsp>> (n);
            case 3: return std::make_unique<FxImpl<siv::Dsp>> (n);
            case 4: return std::make_unique<FxImpl<bhm::Dsp>> (n);
            case 5: return std::make_unique<FxImpl<poly::Dsp>> (n);
            case 6: return std::make_unique<FxImpl<itc::Dsp>> (n);
            default: return nullptr;
        }
    }

    // What is in the three slots: saved with the session and sent to the editor.
    struct State
    {
        int entry[kSlots] = { -1, -1, -1 };
        float v[kSlots][kMaxParams] = {};
    };

    class Rack
    {
    public:
        Rack() = default;
        Rack (const Rack&) = delete;
        // Lock Randomness restarts the engine from a clean copy: same slots and values, engines reset (no allocation).
        Rack& operator= (const Rack& o)
        {
            if (this == &o) return *this;
            state = o.state;
            for (auto& f : fx) if (f) f->reset();
            pushAll();
            return *this;
        }

        void prepare (double sampleRate, unsigned owned)
        {
            sr = sampleRate;
            for (int i = 0; i < kEntries; ++i)
            {
                fx[(size_t) i].reset();
                if (owned & (1u << i)) { fx[(size_t) i] = makeFx (i); fx[(size_t) i]->prepare (sr); }
            }
            ownedBits = owned;
            State s = state;                        // keep what was set, drop what is no longer owned
            state = State();
            setState (s);
        }

        void reset() { for (auto& f : fx) if (f) f->reset(); }
        unsigned owned() const { return ownedBits; }
        const State& current() const { return state; }

        // Put an entry in a slot (-1 empties it). An entry that is already in another slot moves.
        bool setSlot (int slot, int entry)
        {
            if (slot < 0 || slot >= kSlots) return false;
            if (entry < 0) { state.entry[slot] = -1; return true; }
            if (entry >= kEntries || ! fx[(size_t) entry]) return false;
            for (int s = 0; s < kSlots; ++s) if (s != slot && state.entry[s] == entry) state.entry[s] = -1;
            state.entry[slot] = entry;
            const auto& e = entries()[entry];
            for (int i = 0; i < kMaxParams; ++i) state.v[slot][i] = i < e.numParams ? e.params[i].def : 0.0f;
            fx[(size_t) entry]->reset();
            push (slot);
            return true;
        }

        void setValue (int slot, int param, float value)
        {
            if (slot < 0 || slot >= kSlots || state.entry[slot] < 0) return;
            const auto& e = entries()[state.entry[slot]];
            if (param < 0 || param >= e.numParams) return;
            const auto& p = e.params[param];
            state.v[slot][param] = std::max (p.lo, std::min (p.hi, value));
            push (slot);
        }

        void applyPreset (int slot, int preset)
        {
            if (slot < 0 || slot >= kSlots || state.entry[slot] < 0) return;
            const auto& e = entries()[state.entry[slot]];
            const auto& list = e.presets();
            if (preset < 0 || preset >= (int) list.size()) return;
            for (int i = 0; i < e.numParams; ++i) state.v[slot][i] = e.params[i].def;
            for (const auto& kv : list[(size_t) preset].values) if (kv.first >= 0 && kv.first < e.numParams) state.v[slot][kv.first] = kv.second;
            push (slot);
        }

        void setState (const State& s)
        {
            for (int slot = 0; slot < kSlots; ++slot)
            {
                const int e = s.entry[slot];
                if (e < 0 || e >= kEntries || ! fx[(size_t) e]) { state.entry[slot] = -1; continue; }
                bool dup = false; for (int o = 0; o < slot; ++o) dup |= state.entry[o] == e;
                if (dup) { state.entry[slot] = -1; continue; }
                state.entry[slot] = e;
                const auto& en = entries()[e];
                for (int i = 0; i < kMaxParams; ++i) state.v[slot][i] = i < en.numParams ? std::max (en.params[i].lo, std::min (en.params[i].hi, s.v[slot][i])) : 0.0f;
            }
            pushAll();
        }

        void process (double& l, double& r)
        {
            for (int s = 0; s < kSlots; ++s)
                if (state.entry[s] >= 0) fx[(size_t) state.entry[s]]->process (l, r);
        }

        int latency() const
        {
            int n = 0;
            for (int s = 0; s < kSlots; ++s) if (state.entry[s] >= 0) n += fx[(size_t) state.entry[s]]->latency();
            return n;
        }
        int maxLatency() const
        {
            int n = 0;
            for (const auto& f : fx) if (f) n = std::max (n, f->latency());
            return n * kSlots;
        }

    private:
        void push (int slot) { if (state.entry[slot] >= 0) fx[(size_t) state.entry[slot]]->set (state.v[slot]); }
        void pushAll() { for (int s = 0; s < kSlots; ++s) push (s); }

        double sr = 48000.0;
        unsigned ownedBits = 0;
        std::unique_ptr<FxBase> fx[kEntries];
        State state;
    };
}}
