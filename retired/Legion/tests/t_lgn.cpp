// Offline test of the Legion engine (no JUCE):
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/batch3/Legion/Source plugins/batch3/Legion/tests/t_lgn.cpp -o t_lgn && ./t_lgn
// Legion makes no sounds of its own, so the test loads stand-in "user" sounds (short
// noise/tone bursts per bank). Renders every preset, each mood and environment, band sizes,
// speeds, walking vs fighting, an empty engine (must be silent); NaN, levels, CPU, seeds
// repeat, all output modes.
#include "LegionDsp.h"
#include <chrono>
#include <cstdio>
#include <memory>
#include <vector>
#include <string>
#if defined(__SSE__) || defined(__x86_64__)
#include <xmmintrin.h>
#endif

using namespace lgn;
static const double SR = 48000.0;

struct Stats { double peak = 0, rms = 0, cpu = 0, hash = 0; bool bad = false; };

static void loadSounds (Dsp& d, bool all = true)
{
    auto& a = d.memAudio();
    auto& m = d.memMeta();
    const int cap = d.memSlotCap();
    sk::Rng r; r.seed (4321u);
    static const double lenS[kBanks] = { 0.25, 0.9, 0.4, 0.6, 2.2, 1.0, 2.9 };
    static const double tone[kBanks] = { 90, 2800, 1500, 70, 150, 600, 300 };
    for (int bk = 0; bk < kBanks; ++bk)
        for (int k = 0; k < kBankCount[bk]; ++k)
        {
            const int s = kBankFirst[bk] + k;
            if (! all) { m[(size_t) (s * 3)] = m[(size_t) (s * 3 + 1)] = m[(size_t) (s * 3 + 2)] = 0.0f; continue; }
            const int len = std::min (cap - 1, (int) ((lenS[bk] * (0.75 + 0.15 * k)) * SR));
            float pk = 0;
            for (int i = 0; i < len; ++i)
            {
                const double t = i / SR, f = tone[bk] * (1.0 + 0.25 * k);
 const double env = bk == 4 || bk == bBeds ? std::min (1.0, t / 0.05) * std::min (1.0, (len - i) / (0.1 * SR)) : std::exp (-t / (lenS[bk] * 0.25));
                const double x = (0.6 * r.bip() + std::sin (6.2831853 * f * t)) * env;
                a[(size_t) s * (size_t) cap + (size_t) i] = (float) x;
                pk = std::max (pk, (float) std::abs (x));
            }
            m[(size_t) (s * 3)] = (float) len; m[(size_t) (s * 3 + 1)] = pk; m[(size_t) (s * 3 + 2)] = 1.0f;
        }
}

struct Change { double t; int p; float v; };

// A stand-in performance for Build From Input: footsteps (thuds), clashes (bright bursts), a voice
// (a pitched, gliding buzz with two formant-ish bands), and a texture (noise), in a 12 s loop.
static double performance (long i)
{
    const double t = std::fmod (i / SR, 12.0);
    sk::Rng r; r.seed ((uint32_t) i * 2654435761u + 99u);   // noise from the sample index: the same performance every time
    double y = 0.0;
    if (t < 4.0) { const double u = std::fmod (t, 0.5); y += (0.5 * r.bip() + std::sin (6.2831853 * 90.0 * u)) * std::exp (-u / 0.03) * 0.5; }
    else if (t < 6.0) { const double u = std::fmod (t - 4.0, 0.7); y += r.bip() * std::exp (-u / 0.05) * 0.6 + std::sin (6.2831853 * 2300.0 * u) * std::exp (-u / 0.2) * 0.2; }
    else if (t < 9.0) { const double u = std::fmod (t - 6.0, 1.5); const double f = 140.0 + 30.0 * u; const double ph = std::fmod (f * u, 1.0);
                        y += (2.0 * ph - 1.0) * 0.3 * std::min (1.0, u / 0.05) * std::min (1.0, (1.4 - u) / 0.1) * (u < 1.4 ? 1.0 : 0.0); }
    else y += r.bip() * 0.08;
    return y;
}

static Stats render (std::vector<float> v, double seconds, unsigned seed = 7u, sk::OutMode m = sk::OutMode::stereo, bool sounds = true,
                     std::vector<Change> plan = {}, bool show = false, double hostFrom = -1.0, double showEvery = 2.0, bool perform = false,
                     Dsp** keep = nullptr)
{
    auto d = std::make_unique<Dsp>();
    d->prepare (SR);
    loadSounds (*d, sounds);
    d->regenerate (seed);
    d->reset();
    d->setOutput (m, 0.5);
    d->setTransport (120.0, 0.0, true);
    Stats st;
    const long n = (long) (seconds * SR);
    double out[8], acc = 0;
    auto t0 = std::chrono::steady_clock::now();
    for (long i = 0; i < n; ++i)
    {
        if ((i & 511) == 0)
        {
            if (hostFrom >= 0.0) d->setTransport (120.0, (hostFrom + i / SR) * 2.0, true);   // the song position, at 120 bpm
            for (auto& c : plan) if (c.t >= 0.0 && i >= (long) (c.t * SR)) { v[(size_t) c.p] = c.v; c.t = -1.0; }
            d->setParams (v.data());
            if (show && (i % (long) (showEvery * SR)) < 512)
            {
                Dsp::View w; d->fillView (w);
                if (w.legs > 0) std::printf ("   leg %2d/%2d at %6.1f s  env %-13s camp %.2f", w.leg, w.legs, w.campaignT, kEnvironments[w.environment], w.camp);
                std::printf ("   t %5.1f  scene %d  foe state %d vis %.2f dist %6.1f az %5.0f  contact %.2f  spm %5.1f foe spm %5.1f  travel %6.1f m\n",
                             i / SR, w.scene, w.foeState, w.foeVis, w.foeDist, w.foeAz * 57.3, w.contact, w.spm, w.foeSpm, w.travel);
            }
        }
        const double in = perform ? performance (i) : 0.0;
        d->process (in, in, out);
        for (int c = 0; c < 8; ++c)
        {
            if (! std::isfinite (out[c])) st.bad = true;
            st.peak = std::max (st.peak, std::abs (out[c]));
            if (c < 2) { acc += out[c] * out[c]; st.hash += out[c] * (double) ((i % 89) + 1); }
        }
    }
    st.cpu = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / seconds;
    if (keep != nullptr) *keep = d.release();
    st.rms = 10.0 * std::log10 (acc / (2.0 * n) + 1e-20);
    return st;
}

static std::vector<float> defaults()
{
    std::vector<float> v (kNumParams);
    for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = kParams[i].def;
    v[pCeiling] = 0.0f;
    return v;
}

int main (int argc, char** argv)
{
    const bool onlyInput = argc > 1 && std::string (argv[1]) == "input";
#if defined(__SSE__) || defined(__x86_64__)
    _mm_setcsr (_mm_getcsr() | 0x8040);   // flush denormals, as the plugin does (ScopedNoDenormals)
#endif
    struct Case { const char* name; std::vector<std::pair<int, float>> set; };
    std::vector<Case> cases = {
        { "default (60, grim, 100/min)", {} },
        { "1 soldier",                   { { pSize, 1 } } },
        { "8 soldiers",                  { { pSize, 8 } } },
        { "500 soldiers",                { { pSize, 500 } } },
        { "standing still (speed 0)",    { { pSpeed, 0 } } },
        { "running (180/min)",           { { pSpeed, 180 } } },
        { "fighting 100%",               { { pFight, 100 } } },
        { "fighting 50%, fierce",        { { pFight, 50 }, { pMood, mFierce } } },
        { "drums 100%",                  { { pDrums, 100 } } },
        { "horns 100% + charge",         { { pHorns, 100 }, { pCharge, 1 } } },
        { "horns 100%, triumphant",      { { pHorns, 100 }, { pMood, mTriumphant } } },
        { "step to tempo",               { { pSync, 1 } } },
        { "ragged 100%",                 { { pRagged, 100 } } },
        { "ragged 0%",                   { { pRagged, 0 } } },
        { "spread 200%",                 { { pSpread, 200 } } },
        { "weight -9",                   { { pWeight, -9 } } },
        { "scene alert",                 { { pScene, sAlert } } },
        { "scene ambush",                { { pScene, sAmbush } } },
        { "scene battle",                { { pScene, sBattle } } },
        { "scene battle, fast approach", { { pScene, sBattle }, { pFoeApproach, 3 }, { pFoeDist, 40 } } },
        { "scene aftermath",             { { pScene, sAftermath } } },
        { "scene rout",                  { { pScene, sRout } } },
        { "scene camp",                  { { pScene, sCamp } } },
        { "camp, no beds",               { { pScene, sCamp }, { pBeds, 0 }, { pAmbience, 0 } } },
        { "camp, beds only",             { { pScene, sCamp }, { pCampSounds, 0 }, { pHorns, 0 }, { pAmbience, 0 } } },
        { "march, ambience only",        { { pSteps, 0 }, { pArmour, 0 }, { pHorns, 0 }, { pAmbience, 100 } } },
        { "camp, 500 soldiers, all 100", { { pScene, sCamp }, { pSize, 500 }, { pCampSounds, 100 }, { pBeds, 100 }, { pAmbience, 100 } } },
        { "battle, no foe",              { { pScene, sBattle }, { pFoeSize, 0 } } },
        { "battle, 500 foes, ring",      { { pScene, sBattle }, { pFoeSize, 500 }, { pFormation, 4 }, { pFoeApproach, 5 } } },
        { "battle, foe behind",          { { pScene, sBattle }, { pFoeBearing, 180 }, { pFoeApproach, 6 }, { pFoeDist, 50 } } },
    };
    for (int m = 0; m < kMoodCount; ++m) { static char nm[kMoodCount][24]; std::snprintf (nm[m], 24, "mood %s", kMoods[m]); cases.push_back ({ nm[m], { { pMood, (float) m } } }); }
    for (int e = 0; e < kEnvCount; ++e) { static char nm[kEnvCount][32]; std::snprintf (nm[e], 32, "env %s", kEnvironments[e]); cases.push_back ({ nm[e], { { pEnvironment, (float) e } } }); }

    if (! onlyInput) {
    std::printf ("%-30s %8s %8s %6s\n", "case", "rms dB", "peak", "cpu%");
    for (auto& c : cases)
    {
        auto v = defaults();
        for (auto& p : c.set) v[(size_t) p.first] = p.second;
        auto st = render (v, 12.0);
        std::printf ("%-30s %8.1f %8.3f %6.1f %s\n", c.name, st.rms, st.peak, st.cpu * 100.0, st.bad ? "NaN!" : "");
    }

    std::printf ("\n%-26s %8s %8s %6s\n", "preset", "rms dB", "peak", "cpu%");
    for (auto& pr : presets())
    {
        auto v = defaults();
        for (auto& pv : pr.values) v[(size_t) pv.first] = pv.second;
        v[pCeiling] = 0.0f;
        auto st = render (v, 12.0);
        std::printf ("%-26s %8.1f %8.3f %6.1f %s\n", pr.name, st.rms, st.peak, st.cpu * 100.0, st.bad ? "NaN!" : "");
    }

    {   // a story: march, alert, battle (fast approach), aftermath, march, ambush, rout, camp
        std::printf ("\nscene story (every 2 s):\n");
        auto v = defaults(); v[pFoeApproach] = 10; v[pFoeDist] = 80; v[pSceneTime] = 4;
        const auto st = render (v, 64.0, 3u, sk::OutMode::stereo, true,
                                { { 4, pScene, sAlert }, { 10, pScene, sBattle }, { 26, pScene, sAftermath }, { 34, pScene, sMarch },
                                  { 38, pScene, sAmbush }, { 50, pScene, sRout }, { 58, pScene, sCamp } }, true);
        std::printf ("story: rms %.1f dB peak %.3f cpu %.1f%% %s\n", st.rms, st.peak, st.cpu * 100.0, st.bad ? "NaN!" : "ok");
    }
    // campaigns: every arc, 3 minutes on its own clock
    for (int arc = 1; arc < kArcCount; ++arc)
    {
        auto v = defaults(); v[pArc] = (float) arc; v[pLength] = 3; v[pClock] = 1; v[pFoeApproach] = 8; v[pSceneTime] = 4;
        std::printf ("\ncampaign %s, 3 min (every 15 s):\n", kArcs[arc]);
        const auto st = render (v, 180.0, 21u, sk::OutMode::stereo, true, {}, true, -1.0, 15.0);
        std::printf ("campaign %s: rms %.1f dB peak %.3f cpu %.1f%% %s\n", kArcs[arc], st.rms, st.peak, st.cpu * 100.0, st.bad ? "NaN!" : "ok");
    }
    {   // the host's timeline: start the song at 100 s, the campaign is there; a Scene chosen by hand takes over until the next leg
        auto v = defaults(); v[pArc] = aInvasion; v[pLength] = 4; v[pClock] = 0;
        std::printf ("\nhost timeline from 100 s (Invasion, 4 min), Scene set to Camp at 6 s:\n");
        const auto st = render (v, 30.0, 21u, sk::OutMode::stereo, true, { { 6.0, pScene, sCamp } }, true, 100.0, 3.0);
        std::printf ("host timeline: rms %.1f dB %s\n", st.rms, st.bad ? "NaN!" : "ok");
        auto w = defaults(); w[pArc] = aPursuit; w[pLength] = 3; w[pClock] = 1;
        const auto a1 = render (w, 30.0, 33u), a2 = render (w, 30.0, 33u), a3 = render (w, 30.0, 34u);
        std::printf ("campaign seed repeats: %s, new seed differs: %s\n", a1.hash == a2.hash ? "yes" : "NO", a1.hash != a3.hash ? "yes" : "NO");
    }
    }
    {   // Build From Input: nothing loaded, a performance plays in
        Dsp* d = nullptr;
        auto v = defaults(); v[pFight] = 40; v[pDrums] = 60; v[pHorns] = 60; v[pScene] = sMarch;
        const auto st = render (v, 40.0, 5u, sk::OutMode::stereo, false, {}, false, -1.0, 2.0, true, &d);
        Dsp::View w; d->fillView (w);
        int built = 0; std::printf ("\nbuild from input (nothing loaded, 40 s of a stand-in performance):\n  ");
        for (int bk = 0; bk < kBanks; ++bk)
        {
            int n = 0; for (int k = 0; k < kBankCount[bk]; ++k) n += w.slotFlag[(size_t) (kBankFirst[bk] + k)] == 2;
            built += n; std::printf ("%s %d/%d  ", kBankNames[bk], n, kBankCount[bk]);
        }
        std::printf ("\n  events heard %d, takes made %d, slots built %d/%d, input %.1f dB\n", w.heard, w.made, built, kSlots, w.inputDb);
        std::printf ("  render: rms %.1f dB peak %.3f cpu %.1f%% %s\n", st.rms, st.peak, st.cpu * 100.0, st.bad ? "NaN!" : "ok");
        // every forged take is finite and within its slot
        bool okTakes = true;
        for (int s = 0; s < kSlots; ++s)
            if (w.slotFlag[(size_t) s] == 2)
                for (int i = 0; i < (int) d->memMeta()[(size_t) (s * 3)]; ++i)
                    if (! std::isfinite (d->memAudio()[(size_t) s * (size_t) d->memSlotCap() + (size_t) i])) okTakes = false;
        std::printf ("  takes finite: %s\n", okTakes ? "yes" : "NO");
        delete d;

        // loaded sounds are never touched; with it off, the input is ignored
        auto dl = std::make_unique<Dsp>(); dl->prepare (SR); loadSounds (*dl, true); dl->regenerate (5u); dl->reset(); dl->setOutput (sk::OutMode::stereo, 0.5);
        const auto before = dl->memAudio(); const auto metaB = dl->memMeta();
        double out[8];
        for (long i = 0; i < (long) (20 * SR); ++i) { if ((i & 511) == 0) dl->setParams (v.data()); const double in = performance (i); dl->process (in, in, out); }
        bool same = true;
        for (int s = 0; s < kSlots; ++s) if (metaB[(size_t) (s * 3)] > 64.0f)
            for (int i = 200; i < (int) metaB[(size_t) (s * 3)] - 200; ++i) if (std::abs (dl->memAudio()[(size_t) s * (size_t) dl->memSlotCap() + (size_t) i] - before[(size_t) s * (size_t) dl->memSlotCap() + (size_t) i]) > 0.05f) { same = false; break; }
        std::printf ("  loaded sounds kept (only their ends faded and any DC offset taken off by the sound check): %s\n", same ? "yes" : "NO");
        auto off = v; off[pFromInput] = 0;
        const auto so = render (off, 10.0, 5u, sk::OutMode::stereo, false, {}, false, -1.0, 2.0, true);
        std::printf ("  Build From Input off, nothing loaded: peak %.6f %s\n", so.peak, so.peak < 1e-6 ? "(silent)" : "NOT SILENT");
        const auto r1 = render (v, 20.0, 8u, sk::OutMode::stereo, false, {}, false, -1.0, 2.0, true), r2 = render (v, 20.0, 8u, sk::OutMode::stereo, false, {}, false, -1.0, 2.0, true);
        std::printf ("  same input and seed repeat: %s\n", r1.hash == r2.hash ? "yes" : "NO");
    }
    {
        const auto e = render (defaults(), 10.0, 5u, sk::OutMode::stereo, false);
        std::printf ("\nno sounds loaded: peak %.6f %s\n", e.peak, e.peak < 1e-6 ? "(silent, as it must be)" : "NOT SILENT");
    }
    {   // Variation: at 0 every play of a sound is the same sound, at 100 it is not
        auto lo = defaults(), hi = defaults();
        lo[pVariation] = 0; hi[pVariation] = 100; lo[pPitchSpread] = 0;
        const auto a = render (lo, 10.0, 9u), b = render (hi, 10.0, 9u);
        std::printf ("\nvariation 0: rms %.1f dB, variation 100: rms %.1f dB, differ: %s\n", a.rms, b.rms, a.hash != b.hash ? "yes" : "NO");
    }
    {   // 3.2: the soundfield is wide (a clear left and right), the story breathes, a lull stops everyone, bad sounds are caught, the map hears the plays
        auto v0 = defaults(); v0[pSize] = 120; v0[pSteps] = 100; v0[pArmour] = 60; v0[pDistance] = 15; v0[pFormation] = 5; v0[pScene] = sMarch; v0[pBanners] = 3; v0[pBearing1] = -60; v0[pBearing2] = 0; v0[pBearing3] = 60;
        auto d = std::make_unique<Dsp>(); d->prepare (SR); loadSounds (*d, true); d->regenerate (5u); d->reset(); d->setOutput (sk::OutMode::stereo, 0.0); d->setTransport (120.0, 0.0, true);
        double out[8]; std::vector<double> sec; double lAcc = 0, rAcc = 0, accS = 0, side = 0, tot = 0; long cnt = 0;
        for (long i = 0; i < (long) (150 * SR); ++i)
        {
            if ((i & 511) == 0) d->setParams (v0.data());
            d->process (0, 0, out);
            lAcc += out[0] * out[0]; rAcc += out[1] * out[1]; accS += 0.5 * (out[0] * out[0] + out[1] * out[1]);
            side += std::abs (out[0] - out[1]); tot += std::abs (out[0]) + std::abs (out[1]);
            if (++cnt == (long) (0.5 * SR)) { sec.push_back (accS / cnt); accS = 0; cnt = 0; }
        }
        std::printf ("\nthe wide field: |L-R| / (|L|+|R|) = %.2f (0 is mono, 1 is hard-panned); left %.1f dB, right %.1f dB\n", side / std::max (tot, 1e-9), 10 * std::log10 (lAcc + 1e-12), 10 * std::log10 (rAcc + 1e-12));
        double mn = 1e9, mx = 0; for (size_t k = 8; k < sec.size(); ++k) { mn = std::min (mn, sec[k]); mx = std::max (mx, sec[k]); }
        std::printf ("the story over 150 s (0.5 s windows): quietest %.1f dB, loudest %.1f dB (%.1f dB range)\n", 10 * std::log10 (mn + 1e-12), 10 * std::log10 (mx + 1e-12), 10 * std::log10 ((mx + 1e-12) / (mn + 1e-12)));
        std::printf ("the army breathes (more than 6 dB between its quietest and loudest half second): %s\n", 10 * std::log10 ((mx + 1e-12) / (mn + 1e-12)) > 6.0 ? "yes" : "NO");
        Dsp::View w; d->fillView (w);
        int recent = 0; for (auto& e : w.ev) if (e.bank >= 0 && e.age < 3.0f) ++recent;
        float pmin = 99, pmax = -99; for (int k = 0; k < Dsp::NF; ++k) { pmin = std::min (pmin, w.e[(size_t) k].pitch); pmax = std::max (pmax, w.e[(size_t) k].pitch); }
        std::printf ("the map hears %d plays in the last 3 s; the soldiers' own pitches run %.1f to %.1f st\n", recent, pmin, pmax);
        // bad sounds: a clipped, DC-offset slot is caught
        auto& a = d->memAudio(); auto& m = d->memMeta(); const int cap = d->memSlotCap();
        for (int i = 0; i < 20000; ++i) a[(size_t) kBankFirst[bFight] * cap + i] = std::max (-1.0f, std::min (1.0f, 4.0f * (float) std::sin (i * 0.05))) * 0.99f + 0.15f;
        m[(size_t) kBankFirst[bFight] * 3] = 20000; m[(size_t) kBankFirst[bFight] * 3 + 1] = 1.0f; m[(size_t) kBankFirst[bFight] * 3 + 2] = 1.0f;
        for (long i = 0; i < (long) (3 * SR); ++i) d->process (0, 0, out);
        d->fillView (w);
        std::printf ("a clipped slot with a DC offset: warn bits %d (1 clipped + 2 DC = 3)\n", (int) w.slotWarn[(size_t) kBankFirst[bFight]]);
    }
    auto v = defaults();
    v[pHorns] = 80; v[pMood] = mTriumphant; v[pRagged] = 60;
    const auto a = render (v, 8.0, 11u), b = render (v, 8.0, 11u), c = render (v, 8.0, 12u);
    std::printf ("seed repeats: %s, new seed differs: %s\n", a.hash == b.hash ? "yes" : "NO", a.hash != c.hash ? "yes" : "NO");
    for (int m = 1; m <= 3; ++m)
    {
        auto st = render (v, 8.0, 3u, (sk::OutMode) m);
        std::printf ("out mode %d: peak %.3f cpu %.1f%% %s\n", m, st.peak, st.cpu * 100.0, st.bad ? "NaN!" : "ok");
    }
}
