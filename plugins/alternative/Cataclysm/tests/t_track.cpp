// Cataclysm: pitch and level tracking battery (synthetic input only).
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Cataclysm/Source plugins/alternative/Cataclysm/tests/t_track.cpp
#include "CataclysmDsp.h"
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <memory>
#include <string>
using namespace cat;
static const double sr = 48000.0, tw = 6.283185307179586;

struct Rnd { uint32_t s = 12345; double bip() { s = s * 1664525u + 1013904223u; return ((s >> 8) * (1.0 / 8388608.0)) - 1.0; } };

// a signal is a function of sample index returning the sample; truth(t) returns the true f0 (0 = silent / none)
struct Sig { const char* name; std::function<double (long)> x; std::function<double (double)> truth; double secs; };

struct Saw { double ph = 0; double next (double f) { ph += f / sr; ph -= std::floor (ph); return 2 * ph - 1; } };

static std::vector<Sig> battery()
{
    std::vector<Sig> v;
    auto sine = [] (double f) { return Sig { "", nullptr, nullptr, 1.2 }; (void) f; };
    (void) sine;
    for (double f : { 40.0, 55.0, 80.0, 110.0 })
    {
        static char names[4][32]; static int n = 0; std::snprintf (names[n], 32, "sine %.0f Hz", f);
        auto ph = std::make_shared<double> (0.0);
        v.push_back ({ names[n++], [=] (long i) { return 0.35 * std::sin (tw * f * i / sr); }, [=] (double t) { return t > 0.0 ? f : 0.0; }, 1.2 });
    }
    {   // weak fundamental: the second harmonic is the loudest
        v.push_back ({ "weak fundamental 55", [] (long i) { const double t = i / sr; return 0.1 * std::sin (tw * 55 * t) + 0.3 * std::sin (tw * 110 * t) + 0.2 * std::sin (tw * 165 * t) + 0.1 * std::sin (tw * 220 * t); }, [] (double t) { return t > 0.0 ? 55.0 : 0.0; }, 1.2 });
    }
    {   // a kick: 160 -> 50 Hz in 80 ms, then 50 Hz decaying; every 0.5 s
        auto ph = std::make_shared<double> (0.0);
        v.push_back ({ "kick (160>50 Hz), 2 per s", [=] (long i) {
            const double t = std::fmod (i / sr, 0.5);
            const double f = 50.0 + 110.0 * std::exp (-t / 0.025);
            if (t < 0.002) *ph = 0.0;
            *ph += tw * f / sr;
            return 0.7 * std::exp (-t / 0.18) * std::sin (*ph); },
            [] (double t) { const double u = std::fmod (t, 0.5); return u > 0.12 && u < 0.4 ? 50.0 : 0.0; }, 2.0 });
    }
    {   // legato saw bass, notes every 250 ms, low-passed
        static const double notes[] = { 55.0, 65.41, 73.42, 49.0, 55.0, 41.2, 61.74, 55.0 };
        auto saw = std::make_shared<Saw>(); auto lp = std::make_shared<double> (0.0);
        v.push_back ({ "legato saw bass, 250 ms notes", [=] (long i) {
            const double f = notes[((long) (i / sr / 0.25)) % 8];
            const double s = saw->next (f); *lp += 0.06 * (s - *lp); return 0.5 * *lp * 3.0; },
            [] (double t) { return notes[((long) (t / 0.25)) % 8]; }, 2.0 });
    }
    {   // a bass with noise at -12 dB
        auto r = std::make_shared<Rnd>();
        v.push_back ({ "55 Hz + noise (-12 dB)", [=] (long i) { return 0.3 * std::sin (tw * 55 * i / sr) + 0.08 * r->bip(); }, [] (double t) { return t > 0.0 ? 55.0 : 0.0; }, 1.2 });
    }
    {   // a male voice-ish buzz, 110 Hz, with formants at 500-900 and a vibrato
        auto ph = std::make_shared<double> (0.0); auto s1 = std::make_shared<std::array<double, 4>>(); 
        v.push_back ({ "voice-like 110 Hz saw + vibrato", [=] (long i) {
            const double t = i / sr, f = 110.0 * (1.0 + 0.012 * std::sin (tw * 5.5 * t));
            *ph += f / sr; *ph -= std::floor (*ph);
            const double s = 2 * *ph - 1;
            auto& z = *s1; z[0] += 0.25 * (s - z[0]); z[1] += 0.25 * (z[0] - z[1]);   // a soft low-pass at ~2 kHz
            return 0.35 * z[1]; },
            [] (double t) { return 110.0 * (1.0 + 0.012 * std::sin (tw * 5.5 * t)); }, 1.5 });
    }
    {   // a drum-like thump (noise through a low-pass), no pitch: it must not make wild notes
        auto r = std::make_shared<Rnd>(); auto lp = std::make_shared<double> (0.0);
        v.push_back ({ "unpitched thumps", [=] (long i) { const double t = std::fmod (i / sr, 0.4); *lp += 0.08 * (r->bip() - *lp); return 1.5 * std::exp (-t / 0.1) * *lp; }, [] (double) { return 0.0; }, 2.0 });
    }
    return v;
}

int main (int argc, char** argv)
{
    const double stability = argc > 1 ? std::atof (argv[1]) : 50.0;
    std::printf ("stability %.0f\n%-34s %8s %8s %8s %10s\n", stability, "signal", "right %", "oct err %", "wild %", "lock ms");
    double sumRight = 0;
    auto bat = battery();
    for (auto& s : bat)
    {
        Dsp d; d.prepare (sr);
        std::array<float, kNumParams> p; for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def;
        p[pDry] = 0; p[pFold] = 0; p[pGlide] = 0; p[pQuant] = 0; p[pTranspose] = 0; p[pFollowSrc] = 0; p[pStability] = (float) stability;
        d.setParams (p.data());
        double out[sk::MaxOut]; Dsp::View v;
        long n = (long) (s.secs * sr), frames = 0, right = 0, oct = 0, wild = 0;
        double lockStart = -1, lockSum = 0; int lockN = 0;
        double lastTruth = 0;
        for (long i = 0; i < n; ++i)
        {
            const double x = s.x (i);
            d.process (x, x, out);
            if (i % 960 == 0 && i > 0)   // every 20 ms
            {
                d.fillView (v);
                const double t = i / sr, tr = s.truth (t);
                if (tr > 0.0)
                {
                    if (tr != lastTruth) { lastTruth = tr; lockStart = t; }
                    const double cents = 1200.0 * std::log2 (std::max (v.pitchHz, 1.0f) / tr);
                    ++frames;
                    if (std::abs (cents) < 50.0) { ++right; if (lockStart >= 0) { lockSum += (t - lockStart) * 1000.0; ++lockN; lockStart = -1; } }
                    else if (std::abs (std::abs (cents) - 1200.0) < 80.0) ++oct;
                    else if (std::abs (cents) > 150.0) ++wild;
                }
                else if (tr == 0.0 && s.truth (t - 0.001) == 0.0 && std::string (s.name) == "unpitched thumps")
                {
                    ++frames;
                    if (v.pitchHz > 400.0 || v.pitchHz < 22.0) ++wild;
                }
                else lastTruth = 0;
            }
        }
        const double r = frames ? 100.0 * right / frames : 0.0;
        sumRight += r;
        std::printf ("%-34s %7.1f%% %7.1f%% %7.1f%% %8.0f\n", s.name, r, frames ? 100.0 * oct / frames : 0.0, frames ? 100.0 * wild / frames : 0.0, lockN ? lockSum / lockN : 0.0);
    }
    std::printf ("mean right %.1f %%\n", sumRight / (double) bat.size());

    // amplitude tracking: ripple on a low sine, and the step response
    std::printf ("\nlevel follower: a 40 Hz sine at -12 dBFS (Follow 100)\n");
    for (double attackMs : { 1.0, 8.0 })
    {
        Dsp d; d.prepare (sr);
        std::array<float, kNumParams> p; for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def;
        p[pDry] = 0; p[pTrack] = 0; p[pFollow] = 100; p[pAttack] = (float) attackMs; p[pRelease] = 300; p[pThresh] = -50; p[pWindow] = 40;
        d.setParams (p.data());
        double out[sk::MaxOut]; Dsp::View v;
        double mn = 9, mx = -9, sum = 0; long cnt = 0;
        double t90 = -1;
        for (long i = 0; i < (long) (1.5 * sr); ++i)
        {
            const double t = i / sr;
            const double x = t < 0.2 ? 0.0 : 0.25 * std::sin (tw * 40 * t);
            d.process (x, x, out);
            if (i % 16 == 0)
            {
                d.fillView (v);
                if (t > 0.2 && t90 < 0 && v.level > 0.9 * 0.5) t90 = (t - 0.2) * 1000.0;   // 0.5 is about where the steady level sits
                if (t > 0.8) { mn = std::min<double> (mn, v.level); mx = std::max<double> (mx, v.level); sum += v.level; ++cnt; }
            }
        }
        std::printf ("  attack %4.0f ms: steady level %.3f, ripple %.1f %% (peak to peak over the mean), reaches 90%% in %.0f ms\n", attackMs, sum / cnt, 100.0 * (mx - mn) / (sum / cnt), t90);
    }
}
