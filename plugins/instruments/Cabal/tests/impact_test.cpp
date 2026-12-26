// Impact's engine, no JUCE: every hit at two rates and at the ends of every control, for NaN, level, repeatability and time.
//   impact_test [folder for wav files]
#include <chrono>
#include <cstdio>
#include <cstring>
#include "ImpactEngine.h"
using namespace cnc::impact;
static int fails = 0;
static void check (bool ok, const char* what, double got) { if (! ok) { std::printf ("FAIL %s %g\n", what, got); ++fails; } }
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
int main (int argc, char** argv)
{
    for (int q = 0; q < kParts; ++q) for (const auto& s : sources (q))      // every source makes a sound on its own
    {
        Maker m; Settings st; st.part[(size_t) q].source = sourceNamed (q, s.name); st.part[(size_t) q].solo = true;
        const auto h = m.make (st, 48000); check (fine (*h) && h->loudDb > -30, (std::string ("source ") + s.name).c_str(), h->loudDb);
    }
    Maker m;
    for (int p = 0; p < (int) presets().size(); ++p)
    {
        Settings s; s.load (p);
        const auto t0 = std::chrono::steady_clock::now(); const auto a = m.make (s, 48000); const double cold = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        const auto t1 = std::chrono::steady_clock::now(); const auto b = m.make (s, 48000); const double warm = std::chrono::duration<double> (std::chrono::steady_clock::now() - t1).count();
        Maker other; const auto c = other.make (s, 48000);
        check (fine (*a), "finite and under the ceiling", p); check (a->audio == c->audio, "repeats", p);
        std::printf ("%-13s %.2f s long, peak %5.1f dB, loudest %5.1f dB, first %.2f s, again %.2f s\n", presets()[(size_t) p].name, a->seconds(), a->peakDb, a->loudDb, cold, warm);
        if (argc > 1) wav (std::string (argv[1]) + "/" + presets()[(size_t) p].name + ".wav", *a);
        check (fine (*m.make (s, 96000)), "96 kHz", p);
    }
    for (int k = 0; k < kBig; ++k) for (float v : { 0.0f, 1.0f }) { Settings s; s.big[(size_t) k] = v; const auto h = m.make (s, 48000); check (fine (*h) && h->loudDb > -30, kBigName[k], v); }
    for (int q = 0; q < kParts; ++q) for (float v : { 0.0f, 1.0f }) { Settings s; s.part[(size_t) q].knob = v; s.part[(size_t) q].level = v; const auto h = m.make (s, 48000); check (fine (*h) && h->loudDb > -30, kKnobName[q], v); }
    { Settings s; s.distance = 50; const auto h = m.make (s, 44100); check (fine (*h) && h->loudDb > -35, "distance", h->loudDb); }
    { Settings s; for (auto& p : s.part) p.mute = true; const auto h = m.make (s, 48000); check (fine (*h) && h->peakDb < -100, "all muted is silent", h->peakDb); }
    std::printf ("%d fails\n", fails); return fails > 0;
}
