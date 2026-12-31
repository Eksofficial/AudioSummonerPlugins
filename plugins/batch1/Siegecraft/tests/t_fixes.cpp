// What 2.18.0 fixed, held down. Plain C++:
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/batch1/Siegecraft/Source plugins/batch1/Siegecraft/tests/t_fixes.cpp -o t_fixes && ./t_fixes
#include "SiegecraftDsp.h"
#include "SiegecraftRender.h"
#include "SiegecraftStarter.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

using namespace sgc;

static int failed = 0;
static void ok (bool b, const char* what) { std::printf ("%s  %s\n", b ? "ok  " : "FAIL", what); if (! b) ++failed; }

static const double sr = 48000.0;
static starter::Kit kit;

static std::vector<float> values (const char* preset = "Init")
{
    std::vector<float> v (kNumParams);
    for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = kParams[i].def;
    for (const auto& p : presets()) if (std::string (p.name) == preset) for (const auto& kv : p.values) v[(size_t) kv.first] = kv.second;
    return v;
}

// the starter kit, packed into tile arrays as the processor would hand them over
static void sounds (const Dsp& d, std::vector<float>& a, std::vector<float>& m, const std::vector<int>& banks = {})
{
    const int cap = d.memSlotCap();
    a.assign ((size_t) kSlots * (size_t) cap, 0.0f); m.assign ((size_t) kSlots * 3, 0.0f);
    for (int bk = 0; bk < kBanks; ++bk)
    {
        if (! banks.empty() && std::find (banks.begin(), banks.end(), bk) == banks.end()) continue;
        for (int k = 0; k < kBankCount[bk]; ++k)
        {
            const int s = kBankFirst[bk] + k;
            const int len = std::min (cap, (int) kit.audio[(size_t) s].size());
            if (len == 0) continue;
            std::memcpy (a.data() + (size_t) s * (size_t) cap, kit.audio[(size_t) s].data(), sizeof (float) * (size_t) len);
            m[(size_t) s * 3] = (float) len; m[(size_t) s * 3 + 1] = kit.peak[(size_t) s]; m[(size_t) s * 3 + 2] = 1.0f;
        }
    }
}
static std::unique_ptr<Dsp> make (unsigned seed, const std::vector<int>& banks = {}, sk::OutMode mode = sk::OutMode::stereo)
{
    auto d = std::make_unique<Dsp>();
    d->prepare (sr);
    d->regenerate (seed);
    sounds (*d, d->memAudio(), d->memMeta(), banks);
    d->memorySwapped();
    d->memoryReady();
    d->setOutput (mode, 0.3);
    return d;
}

// runs as the processor does: setTransport and setParams at the head of every block
struct Run
{
    Dsp& d; std::vector<float>& v; int block = 512; double bpm = 120.0; long long at = 0;
    void go (double seconds, std::vector<float>* out = nullptr)
    {
        double o[8];
        for (long long i = 0, n = (long long) (seconds * sr); i < n; ++i, ++at)
        {
            if (at % block == 0) { d.setTransport (bpm, (double) at * bpm / (60.0 * sr), true); d.setParams (v.data()); }
            d.process (0.0, 0.0, o);
            if (out != nullptr) out->push_back ((float) o[0]);
        }
    }
};

int main()
{
    starter::build (sr, kit, [] { return false; });

    {   // Drums on Tempo: the same at any buffer size
        auto v = values ("Drummers' Duel");
        std::vector<float> ref;
        bool same = true;
        for (int block : { 512, 64, 441, 1024 })
        {
            auto d = make (7); std::vector<float> out;
            Run r { *d, v, block, 90.0 }; r.go (12.0, &out);
            if (ref.empty()) ref = out;
            else for (size_t i = 0; i < out.size(); ++i) if (std::abs (out[i] - ref[i]) > 1.0e-4f) { same = false; break; }
        }
        ok (same, "Drums on Tempo sounds the same at 64, 441, 512 and 1024 samples a buffer");
    }

    {   // new sounds while the battle plays: it fades, then carries on
        auto v = values(); v[pRoar] = 100; v[pMurmur] = 100; v[pReverb] = 0; v[pEcho] = 0; v[pFar] = 0;
        v[pWall] = v[pArchers] = v[pCavalry] = v[pSiege] = v[pDrums] = v[pHorns] = 0;
        double worst = 0.0, worstDrop = 0.0;
        for (int t = 0; t < 8; ++t)
        {
            auto d = make (100u + (unsigned) t);
            std::vector<float> out;
            Run r { *d, v }; r.go (3.0 + 0.021 * t, &out);
            const size_t at = out.size();
            std::vector<float> a = d->memAudio(), m = d->memMeta();
            const int gate = kBankFirst[bGate]; m[(size_t) gate * 3] = 0.0f;   // one tile cleared
            bool in = false;
            for (int k = 0; k < 12; ++k) { if (! in && d->readyForSwap()) { d->memAudio() = a; d->memMeta() = m; d->memorySwapped(); in = true; } r.go (512.0 / sr, &out); }
            double ref = 0.0, got = 0.0, before = 0.0, after = 0.0;
            for (size_t i = at - 48000; i < out.size() - 2; ++i)
            {
                const double dd = std::abs (out[i + 2] - 2.0 * out[i + 1] + out[i]);
                if (i + 2 < at) ref = std::max (ref, dd); else got = std::max (got, dd);
            }
            for (size_t i = at - 2400; i < at; ++i) before += out[i] * out[i];
            for (size_t i = at + 1024; i < at + 3424; ++i) after += out[i] * out[i];
            worst = std::max (worst, got / (ref + 1.0e-12));
            worstDrop = std::min (worstDrop, 10.0 * std::log10 ((after + 1.0e-20) / (before + 1.0e-20)));
        }
        ok (worst < 2.0, "a sound swapped while it plays makes no click");
        ok (worstDrop > -9.0, "and the battle is still there right after it");
    }

    {   // sounds come in already measured
        Dsp::MemPrep p;
        auto d = make (1);
        std::vector<float> a, m;
        sounds (*d, a, m);
        Dsp::prepareMemory (a, m, sr, p);
        int measured = 0;
        for (int s = 0; s < kSlots; ++s) measured += p.prep.get (s).valid ? 1 : 0;
        ok (measured == 22, "a loaded kit is level-matched before it is first heard");
    }

    {   // Journey automated, and Walk Time changed, mid-battle
        auto v = values(); v[pJourney] = 80;
        auto d = make (7); Run r { *d, v }; r.go (2.0);
        Dsp::View w; d->fillView (w); const float stood = w.ly;
        v[pWalk] = 60; r.go (0.05); d->fillView (w);
        const float setOff = w.ly;
        r.go (20.0); d->fillView (w); const float walked = w.ly;
        v[pWalk] = 40; r.go (0.05); d->fillView (w);
        ok (std::abs (setOff - stood) < 3.0f && std::abs (w.ly - walked) < 3.0f, "turning Walk Time on or changing it does not teleport you");
        v[pWalk] = 0; r.go (0.05); d->fillView (w); const float home = w.ly;
        ok (std::abs (home - walked) < 5.0f, "turning it off walks you back instead of jumping");
    }

    {   // stopped timeline: the meters rest
        auto v = values ("The Battle Unfolds");
        auto d = make (7); d->setHostClock (true);
        Run r { *d, v }; r.go (9.0);
        double o[8];
        d->setTransport (120.0, 0.0, false);
        for (long long i = 0; i < (long long) (6 * sr); ++i) { if (i % 512 == 0) d->setParams (v.data()); d->process (0.0, 0.0, o); }
        Dsp::View w; d->fillView (w);
        ok (w.drum < 0.01f && w.horn < 0.01f && w.roar < 0.01f, "with the timeline stopped the meters come to rest");
    }

    {   // a loop under Lock Randomness: every pass is the same battle
        auto v = values ("The Battle Unfolds"); v[pReverb] = 0; v[pEcho] = 0;
        auto d = make (7);
        d->setHostFlags (true, false);
        std::vector<float> first, second;
        double o[8];
        for (int pass = 0; pass < 2; ++pass)
            for (long long i = 0; i < (long long) (8 * sr); ++i)
            {
                if (i % 512 == 0) { d->setTransport (120.0, (double) i * 2.0 / sr, true); d->setPlayhead (i, true); d->setHostFlags (true, false); d->setParams (v.data()); }
                d->process (0.0, 0.0, o);
                (pass == 0 ? first : second).push_back ((float) o[0]);
            }
        double diff = 0.0, level = 0.0;
        for (size_t i = (size_t) (1 * sr); i < first.size(); ++i) { diff += std::pow (first[i] - second[i], 2.0); level += std::pow (first[i], 2.0); }
        ok (diff < 0.02 * level, "with Lock Randomness a loop plays the same battle each pass");
    }

    {   // headphones switched mid-battle
        auto v = values ("The Battle Unfolds");
        auto d = make (7); Run r { *d, v }; std::vector<float> out; r.go (4.0, &out);
        const size_t at = out.size();
        d->setOutput (sk::OutMode::binaural, 0.3); r.go (0.2, &out);
        double ref = 0.0, got = 0.0;
        for (size_t i = at - 24000; i < out.size() - 2; ++i)
        {
            const double dd = std::abs (out[i + 2] - 2.0 * out[i + 1] + out[i]);
            if (i + 2 < at) ref = std::max (ref, dd); else got = std::max (got, dd);
        }
        ok (got < 2.0 * ref, "switching Headphones makes no click");
    }

    {   // RENDER: the length asked for, then an ending that dies away
        for (const char* name : { "Init", "Endless War" })
        {
            auto v = values (name);
            auto d = make (3);
            std::vector<std::vector<float>> ch;
            const bool made = take::render (*d, v.data(), sr, 90.0, 20.0, 2, [] { return false; }, ch);
            const size_t n = made ? ch[0].size() : 0;
            double tailPeak = 0.0;
            for (size_t i = n > 4800 ? n - 4800 : 0; i < n; ++i) tailPeak = std::max (tailPeak, (double) std::abs (ch[0][i]));
            std::printf ("      %s: %.1f s, last 0.1 s peak %.5f\n", name, n / sr, tailPeak);
            ok (made && n >= (size_t) (20.0 * sr) && n < (size_t) (41.0 * sr) && tailPeak < 0.003, "a take runs its length and ends in silence");
        }
    }

    {   // what a preset is about
        int safe = -1, loaded = -1;
        for (int i = 0; i < (int) presets().size(); ++i)
        {
            if (std::string (presets()[(size_t) i].name) == "Safe Ceiling") safe = i;
            if (std::string (presets()[(size_t) i].name) == "Loaded Sounds Only") loaded = i;
        }
        float db = 0.0f;
        ok (presetNames (safe, pCeiling, &db) && db == -6.0f && presetNames (loaded, pFromInput) && ! presetNames (0, pFromInput), "Safe Ceiling and Loaded Sounds Only say what they are about");
    }

    std::printf ("%d failed\n", failed);
    return failed == 0 ? 0 : 1;
}
