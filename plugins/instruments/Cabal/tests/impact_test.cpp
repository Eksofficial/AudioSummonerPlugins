// The front's engine, no JUCE: every preset of the six instruments at its own settings and at the ends of every big control, every source
// and every effect, for NaN, level, repeatability and time.      impact_test [instrument 0..5 | sources | fx] [folder for wav files]
#include <chrono>
#include <cstdio>
#include <cstring>
#include <tuple>
#include "ImpactEngine.h"
using namespace cnc::impact;
static int fails = 0;
static void check (bool ok, const std::string& what, double got) { if (! ok) { std::printf ("FAIL %s %g\n", what.c_str(), got); ++fails; } }
static void wav (const std::string& path, const Hit& h)
{
    FILE* f = std::fopen (path.c_str(), "wb"); if (! f) return;
    const std::uint32_t sr = (std::uint32_t) h.sr, data = (std::uint32_t) h.audio.size() * 3, riff = 36 + data, rate = sr * 6, fmt = 16; const std::uint16_t pcm = 1, ch = 2, block = 6, bits = 24;
    std::fwrite ("RIFF", 1, 4, f); std::fwrite (&riff, 4, 1, f); std::fwrite ("WAVEfmt ", 1, 8, f); std::fwrite (&fmt, 4, 1, f); std::fwrite (&pcm, 2, 1, f); std::fwrite (&ch, 2, 1, f);
    std::fwrite (&sr, 4, 1, f); std::fwrite (&rate, 4, 1, f); std::fwrite (&block, 2, 1, f); std::fwrite (&bits, 2, 1, f); std::fwrite ("data", 1, 4, f); std::fwrite (&data, 4, 1, f);
    for (float v : h.audio) { const int s = (int) std::lround (v * 8388607.0f); std::fwrite (&s, 3, 1, f); }
    std::fclose (f);
}
static bool fine (const Hit& h) { for (float v : h.audio) if (! std::isfinite (v) || std::abs (v) > 0.8915f) return false; return true; }
static float floorOf (int i) { return i == iWorld ? -40.0f : -30.0f; }
int main (int argc, char** argv)
{
    const std::string what = argc > 1 ? argv[1] : "0"; Maker m;
    if (what == "sources")
    {
        int n = 0;
        for (int g = 0; g < kEngineSources + kMachines; ++g) for (int k = 0; k < (g < kEngineSources ? 10 : 3); ++k)
        {
            Settings s (iImpact); s.part[1].source = { g, k }; s.part[1].solo = true;
            const Ref back = refOf (idOf ({ g, k })); check (back.group == g && back.item == k, "id round trip " + idOf ({ g, k }), back.group);
            const auto h = m.make (s, 48000); ++n; check (fine (*h) && h->loudDb > -40, "source " + idOf ({ g, k }), h->loudDb);
        }
        std::printf ("%d sources\n", n);
    }
    else if (what == "fx")
    {
        for (int f = 0; f < kEffects; ++f) for (int k = 0; k < 10; ++k)
        {
            Settings s (iImpact); s.part[1].fx = f; s.part[1].fxPreset = k; s.part[1].solo = true;
            const auto h = m.make (s, 48000); check (fine (*h) && h->loudDb > -45, std::string ("fx ") + kEffectName[f] + " " + std::to_string (k), h->loudDb);
        }
        std::printf ("100 effect presets\n");
    }
    else
    {
        const int in = std::atoi (what.c_str());
        for (int p = 0; p < (int) presets (in).size(); ++p)
        {
            Settings s (in); s.load (p);
            const auto t0 = std::chrono::steady_clock::now(); const auto a = m.make (s, 48000); const double cold = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            const auto t1 = std::chrono::steady_clock::now(); const auto b = m.make (s, 48000); const double warm = std::chrono::duration<double> (std::chrono::steady_clock::now() - t1).count();
            check (fine (*a), "finite and under the ceiling", p); check (a->audio == b->audio, "repeats", p); check (a->loudDb > floorOf (in), "loud enough", a->loudDb);
            float solo[4]; for (int q = 0; q < 4; ++q) { Settings o = s; o.part[(size_t) q].solo = true; const auto h = m.make (o, 48000); solo[q] = h->loudDb; check (h->peakDb > -40, std::string ("part alone ") + kDef[in].part[q] + " of " + presets (in)[(size_t) p].name, h->peakDb); }
            std::printf ("%-8s %-19s %5.1f s, peak %5.1f, loudest %5.1f, first %.1f s, again %.2f s, parts %.0f %.0f %.0f %.0f\n", kDef[in].name, presets (in)[(size_t) p].name, a->seconds(), a->peakDb, a->loudDb, cold, warm, solo[0], solo[1], solo[2], solo[3]);
            if (argc > 2) wav (std::string (argv[2]) + "/" + kDef[in].name + " " + presets (in)[(size_t) p].name + ".wav", *a);
        }
        { Maker other; Settings s (in); check (other.make (s, 48000)->audio == m.make (s, 48000)->audio, "repeats in a new maker", 0); check (fine (*m.make (s, 96000)), "96 kHz", 0); }
        for (int k = 0; k < kBig; ++k) for (float v : { 0.0f, 1.0f }) { Settings s (in); s.big[(size_t) k] = v; const auto h = m.make (s, 48000); check (fine (*h) && h->loudDb > floorOf (in) - 5, std::string (kDef[in].big[k]) + " " + std::to_string (v), h->loudDb); }
        for (float v : { 0.0f, 1.0f }) { Settings s (in); s.mark = v; for (auto& q : s.part) { q.knob = v; q.level = v; } const auto h = m.make (s, 44100); check (fine (*h), "knobs and mark", v); }
        { Settings s (in); s.distance = 50; const auto h = m.make (s, 48000); check (fine (*h), "distance", h->loudDb); for (auto& p : s.part) p.mute = true; check (m.make (s, 48000)->peakDb < -100, "all muted is silent", 0); }
    }
    std::printf ("%s: %d fails\n", what.c_str(), fails); return fails > 0;
}
