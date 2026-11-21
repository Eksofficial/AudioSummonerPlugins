// Tumbler offline test (synthetic recordings only: it shows the state machine and the routing work, not how it sounds with real locks).
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips3/Tumbler/Source plugins/cantrips3/Tumbler/tests/t_tmb.cpp
#include "TumblerDsp.h"
#include <chrono>
#include <cstdio>
#include <functional>
#include <random>
using namespace tmb;
static const double SR = 48000.0;
static int fails = 0;
static void check (bool ok, const char* w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }

// synthetic recordings: a click, a pin, a spring, a scrape, a catch, a servo, a jam, a release
static void load (Dsp& d, unsigned mask)
{
    std::mt19937 g (3); std::normal_distribution<double> nd (0, 1);
    for (int s = 0; s < 8; ++s)
    {
        if (! (mask & (1u << s))) continue;
        const double len = s == 3 ? 0.9 : s == 5 ? 1.2 : 0.25;
        const int n = (int) (len * SR);
        float peak = 0;
        for (int i = 0; i < n; ++i)
        {
            const double t = i / SR; double x;
            switch (s) {
                case 3: x = nd (g) * 0.3 * (0.6 + 0.4 * std::sin (2 * 3.14159265358979 * 9 * t)); break;            // scrape: noise with a wobble
                case 5: x = 0.5 * std::sin (2 * 3.14159265358979 * (180 + 120 * t) * t) + 0.1 * nd (g); break;      // servo: a rising whine
                case 2: x = 0.6 * std::exp (-t / 0.05) * std::sin (2 * 3.14159265358979 * 1900 * t); break;           // spring
                case 6: x = 0.9 * std::exp (-t / 0.06) * std::sin (2 * 3.14159265358979 * 90 * t) + 0.3 * nd (g) * std::exp (-t / 0.01); break;   // jam: a thud
                default: x = (0.8 * std::exp (-t / (0.004 + 0.01 * s)) * std::sin (2 * 3.14159265358979 * (900 + 400 * s) * t) + 0.4 * nd (g) * std::exp (-t / 0.002)); break;
            }
            d.memAudio()[(size_t) s * (size_t) d.memSlotCap() + (size_t) i] = (float) x; peak = std::max (peak, (float) std::abs (x));
        }
        d.memMeta()[(size_t) s * 3] = (float) n; d.memMeta()[(size_t) s * 3 + 1] = peak; d.memMeta()[(size_t) s * 3 + 2] = 1.0f;
    }
}
struct Run { std::vector<float> L; Dsp::View v; bool bad = false; double cpu = 0; double peak = 0; };
static Run run (const std::vector<std::pair<int, float>>& set, double secs, unsigned mask, const std::function<void (Dsp&, int)>& hook = nullptr, const std::vector<float>* in = nullptr)
{
    float p[kNumParams]; for (int i = 0; i < kNumParams; ++i) p[i] = kParams[i].def;
    for (auto& kv : set) p[kv.first] = kv.second;
    Dsp d; d.prepare (SR); d.setParams (p); load (d, mask);
    Run r; const int n = (int) (secs * SR); r.L.resize ((size_t) n); double o[8];
    const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < n; ++i)
    {
        if (hook && i % 480 == 0) hook (d, i);
        const double x = in ? (double) (*in)[(size_t) i] : 0.0;
        d.process (x, x, o);
        if (! std::isfinite (o[0]) || std::abs (o[0]) > 4) r.bad = true;
        r.L[(size_t) i] = (float) o[0]; r.peak = std::max (r.peak, std::abs (o[0]));
    }
    r.cpu = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / secs * 100.0;
    d.fillView (r.v);
    return r;
}
static double rms (const std::vector<float>& x, double a, double b) { double s = 0; int n = 0; for (int i = (int) (a * SR); i < (int) (b * SR) && i < (int) x.size(); ++i, ++n) s += (double) x[(size_t) i] * x[(size_t) i]; return std::sqrt (s / std::max (1, n)); }

int main()
{
    const std::function<void (Dsp&, int)> solve = [] (Dsp& d, int i) { if (i == 480) d.command (cmdSolve); };
    // 1. no recordings: silence, no crash
    { const auto r = run ({}, 2.0, 0u, solve); check (r.peak < 1e-9 && ! r.bad, "with no recordings it is silent"); }
    // 2. a perfect operator opens a Lock: every part set, then it opens
    {
        const auto r = run ({ { pSkill, 100 }, { pWear, 0 }, { pParts, 5 } }, 12.0, 0xFF, solve);
        std::printf ("Skill 100, 5 pins: set %d of %d, open %d, attempts %d, peak %.2f\n", r.v.nSet, r.v.parts, (int) r.v.open, r.v.attempts, r.peak);
        check (r.v.open && r.v.nSet == 5 && r.v.attempts == 5, "a perfect operator sets 5 pins in 5 attempts and opens");
        check (r.peak > 0.05 && ! r.bad, "and it makes sound");
    }
    // 3. a clumsy operator: failures wear it, the state persists
    {
        const auto r = run ({ { pSkill, 25 }, { pWear, 80 }, { pParts, 6 }, { pPersist, 20 } }, 40.0, 0xFF, solve);
        std::printf ("Skill 25, Wear 80: open %d, set %d of 6, attempts %d, wear %.2f, jam %d\n", (int) r.v.open, r.v.nSet, r.v.attempts, r.v.wear, (int) r.v.jam);
        check (r.v.wear > 0.3, "failures wear the mechanism");
        check (r.v.attempts > 6 || r.v.open, "it takes more attempts than parts");
    }
    // 4. same seed, same sequence; another seed, another
    {
        const auto a = run ({ { pSkill, 50 } }, 14.0, 0xFF, solve), b = run ({ { pSkill, 50 } }, 14.0, 0xFF, solve), c = run ({ { pSkill, 50 }, { pSeed, 41 } }, 14.0, 0xFF, solve);
        double dab = 0, dac = 0; for (size_t i = 0; i < a.L.size(); ++i) { dab += std::abs (a.L[i] - b.L[i]); dac += std::abs (a.L[i] - c.L[i]); }
        std::printf ("repeat difference %.6f, other seed %.2f\n", dab, dac);
        check (dab == 0.0, "the same seed gives the same sequence, sample for sample");
        check (dac > 1.0, "another seed gives another");
    }
    // 5. PICK does one action at a time and the state stays between presses
    {
        const auto r = run ({ { pSkill, 100 }, { pWear, 0 }, { pParts, 5 }, { pPace, 100 } }, 6.0, 0xFF, [] (Dsp& d, int i) { if (i == 480 || i == 48000 || i == 96000) d.command (cmdPick); });
        check (r.v.nSet == 3, "three PICKs set three parts, and they stay set");
    }
    // 6. a wrong attempt, JIGGLE, RESET
    {
        const auto r = run ({ { pSkill, 100 }, { pWear, 100 } }, 6.0, 0xFF, [] (Dsp& d, int i) { if (i == 480) d.command (cmdPick); if (i == 48000) d.command (cmdPick); if (i == 96000) d.command (cmdWrong); });
        std::printf ("2 picks then a WRONG: attempts %d, set %d, wear %.2f\n", r.v.attempts, r.v.nSet, r.v.wear);
        check (r.v.attempts == 3 && r.v.wear > 0.05, "WRONG forces a failure that wears it");
        const auto z = run ({ { pSkill, 100 } }, 6.0, 0xFF, [] (Dsp& d, int i) { if (i == 480) d.command (cmdPick); if (i == 48000) d.command (cmdReset); });
        check (z.v.nSet == 0 && z.v.attempts == 0, "RESET makes a new mechanism");
    }
    // 7. overwind: another action on an open mechanism breaks it
    {
        const auto r = run ({ { pSkill, 100 }, { pWear, 0 }, { pParts, 3 } }, 16.0, 0xFF, [] (Dsp& d, int i) { if (i == 480) d.command (cmdSolve); if (i == 480000) d.command (cmdPick); });
        check (r.v.broken && r.v.open, "another turn of an open mechanism overwinds and breaks it");
    }
    // 8. a handful of recordings is enough: only a Click loaded, every template makes sound
    {
        bool allSound = true;
        for (int t = 0; t < 5; ++t) { const auto r = run ({ { pTemplate, (float) t }, { pSkill, 100 }, { pWear, 0 } }, 12.0, 0x01, solve); allSound = allSound && r.peak > 0.02 && r.v.open; }
        check (allSound, "with one recording in one slot every mechanism still works");
    }
    // 9. every template with every slot, finite, CPU
    {
        bool bad = false; double cpu = 0;
        for (int t = 0; t < 5; ++t) for (int w = 0; w < 2; ++w)
        { const auto r = run ({ { pTemplate, (float) t }, { pSkill, w ? 20.f : 70.f }, { pWear, w ? 100.f : 20.f }, { pLoose, w ? 100.f : 30.f }, { pPace, 60 } }, 14.0, 0xFF, solve); bad = bad || r.bad; cpu = std::max (cpu, r.cpu); }
        std::printf ("all five templates, easy and rough: finite %d, worst CPU %.1f %%\n", (int) ! bad, cpu);
        check (! bad && cpu < 10.0, "finite and under 10 % of a core");
    }
    // 10. Input Hits: each hit on the track is one action
    {
        std::vector<float> in ((size_t) (SR * 8), 0.0f); std::mt19937 g (2); std::normal_distribution<double> nd (0, 1);
        for (int k = 0; k < 6; ++k) for (int i = 0; i < 2400; ++i) in[(size_t) (SR * (0.5 + 1.2 * k)) + (size_t) i] = (float) (0.5 * nd (g) * std::exp (-i / 400.0));
        const auto r = run ({ { pTrigger, 1 }, { pSkill, 100 }, { pWear, 0 }, { pParts, 8 }, { pPace, 60 } }, 8.0, 0xFF, nullptr, &in);
        std::printf ("6 hits on the track: %d actions\n", r.v.attempts);
        check (r.v.attempts == 6, "every hit on the track is one action");
    }
    // 11. the dry track
    { std::vector<float> in ((size_t) (SR * 2), 0.3f); const auto r = run ({ { pDry, 100 } }, 2.0, 0xFF, nullptr, &in); check (rms (r.L, 1.0, 1.9) > 0.25, "Dry lets the track through"); }
    std::printf (fails ? "FAILED %d\n" : "ALL OK\n", fails);
    return fails ? 1 : 0;
}
