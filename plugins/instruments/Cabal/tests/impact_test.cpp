// The front's engine, no JUCE: every preset of the six instruments at its own settings and at the ends of every big control, every source
// and every effect, for NaN, level, repeatability and time.      impact_test [instrument 0..5 | sources | fx | epic | surprise [instrument]] [folder for wav files]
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
// a steady 1 kHz tone as the Tone part: what its pitch and its side do as it goes past
static void pathChecks (Maker& m)
{
    auto tone = std::make_shared<dsp::Wave> (48000 * 2);
    for (int i = 0; i < 48000; ++i) (*tone)[(size_t) i * 2] = (*tone)[(size_t) i * 2 + 1] = 0.5f * (float) std::sin (6.283185307 * 1000.0 * i / 48000.0);
    Settings s (iWhoosh); s.load (5); s.big.fill (0.5f); s.big[4] = 0.0f; s.mark = s.bend = 0.5f; auto& part = s.part[2]; part = {}; part.source = { -1, 0 }; part.file = "tone"; part.wave = tone; part.solo = true;
    const auto hz = [] (const Hit& h, int ear, double from, double to)
    {
        int count = 0; double first = 0, last = 0;
        for (int i = (int) (from * h.sr) + 1; i < (int) (to * h.sr); ++i)
        {
            const float a = h.audio[(size_t) (i - 1) * 2 + (size_t) ear], b = h.audio[(size_t) i * 2 + (size_t) ear];
            if (a < 0 && b >= 0) { const double at = i - 1 + a / (a - b); if (count++ == 0) first = at; last = at; }
        }
        return count > 1 ? (count - 1) * h.sr / (last - first) : 0.0;
    };
    const auto power = [] (const Hit& h, int ear, double from, double to) { double p = 0; for (int i = (int) (from * h.sr); i < (int) (to * h.sr); ++i) p += std::pow ((double) h.audio[(size_t) i * 2 + (size_t) ear], 2); return p / ((to - from) * h.sr); };
    for (float dop : { 0.0f, 0.5f, 1.0f }) for (float bend : { 0.0f, 0.5f, 1.0f })
    {
        s.big[3] = dop; s.bend = bend; const auto h = m.make (s, 48000); const double secs = h->seconds(), pass = secs * wayPass (s);
        const double a = hz (*h, 0, pass - 0.3 * secs, pass - 0.15 * secs), b = hz (*h, 1, pass + 0.15 * secs, pass + 0.3 * secs), fall = 12.0 * std::log2 (a / b);
        const double before = 10.0 * std::log10 (power (*h, 0, pass - 0.3 * secs, pass - 0.1 * secs) / power (*h, 1, pass - 0.3 * secs, pass - 0.1 * secs));
        const double after = 10.0 * std::log10 (power (*h, 0, pass + 0.1 * secs, pass + 0.3 * secs) / power (*h, 1, pass + 0.1 * secs, pass + 0.3 * secs));
        double best = 0, when = 0; for (double t = 0; t + 0.05 < secs; t += 0.01) { const double p = power (*h, 0, t, t + 0.05) + power (*h, 1, t, t + 0.05); if (p > best) { best = p; when = t + 0.025; } }
        std::printf ("Doppler %.1f bend %.1f: %.0f Hz -> %.0f Hz (falls %.1f semitones), left over right %.1f dB before, %.1f dB after, loudest at %.2f s, pass %.2f s\n", dop, bend, a, b, fall, before, after, when, pass);
        if (dop == 0.0f) check (std::abs (fall) < 0.2, "no Doppler, no fall", fall); else check (fall > (bend > 0.2f ? 2.0 : 0.3), "pitch falls through the pass", fall);      // wrapped round the listener it barely comes nearer
        check (before > 3 && after < -3, "goes from left to right", before - after); check (std::abs (when - pass) < 0.12 * secs, "loudest at the pass", when - pass);
    }
    for (float mark : { 0.0f, 1.0f }) { Settings o = s; o.mark = mark; const auto h = m.make (o, 48000); check (fine (*h), "mark ends", mark); }
    { const auto a = m.make (s, 48000, 1); check (a->audio == m.make (s, 48000, 1)->audio && a->audio != m.make (s, 48000)->audio, "takes differ and repeat", 1); }
    for (float close : { 0.0f, 0.5f, 1.0f }) for (float spd : { 0.0f, 1.0f }) for (double bend : { -0.04, 0.0, 0.5, 1.0, 1.04 })
    {
        Settings o (iWhoosh); o.big[2] = close; o.big[0] = spd; const Way w (o, 2.0, 0.3, bend); const auto mid = w.at (w.pass);
        for (double u = 0; u <= 2.0; u += 0.01) { const auto p = w.at (u); check (std::hypot (p.first, p.second) > std::hypot (mid.first, mid.second) * 0.999, "the pass is the nearest point", std::hypot (p.first, p.second) / w.nearest); }
    }
}
static float floorOf (int i) { return i == iWorld ? -40.0f : -30.0f; }
// Epic is a tail and nothing else: what the sound opens with is as strong with it as without, and what comes later is louder
static void epicChecks (Maker& m)
{
    const auto part = [] (const Hit& h, double from, double to) { double p = 0; const int a = (int) (from * h.sr) * 2, b = std::min ((int) h.audio.size(), (int) (to * h.sr) * 2); for (int i = a; i < b; ++i) p += (double) h.audio[(size_t) i] * h.audio[(size_t) i]; return 10 * std::log10 (p / std::max (1, b - a) + 1e-12); };
    for (int in : { (int) iImpact, (int) iMachine }) for (int pr = 0; pr < 4; ++pr)
    {
        Settings s (in); s.load (pr); s.bass = s.ott = 0; s.epic = 0; const auto dry = m.make (s, 48000); s.epic = 1; const auto big = m.make (s, 48000);
        const double open = part (*big, 0, 0.02) - part (*dry, 0, 0.02), late = part (*big, 1, 2) - part (*dry, 1, 2);
        std::printf ("Epic on %-7s %-14s the first 20 ms %+.1f dB, from 1 to 2 s %+.1f dB\n", kDef[in].name, presets (in)[(size_t) pr].name, open, late);
        check (open < 4.0, "Epic adds no hit", open);      // (the blast it had until 1.26 made a loop open 50 dB louder)
         check (late > 1.0, "Epic adds a tail", late);
    }
}
// Surprise me: every knob moves, nothing chosen by name does, a seed repeats, and every one of them can be heard
static void surpriseChecks (Maker& m, int in)
{
    float quiet = 99, loud = -99; int silent = 0; const int each = in == iWorld ? 4 : 10;
    for (int pr = 0; pr < (int) presets (in).size(); pr += 3) for (int k = 0; k < each; ++k)
    {
        Settings was (in); was.load (pr); was.part[1].mute = pr == 3; Settings s = was; const auto seed = (std::uint32_t) (1000 * pr + 37 * k + 1); surprise (s, seed); Settings again = was; surprise (again, seed);
        bool kept = s.preset == was.preset && s.phrase == was.phrase && s.distance == was.distance, moved = s.mark != was.mark && s.bend != was.bend && s.cut != was.cut, same = s.big == again.big && s.cut == again.cut; int still = 0;
        for (int i = 0; i < kBig; ++i) still += s.big[(size_t) i] == was.big[(size_t) i];
        for (int q = 0; q < kParts; ++q)
        {
            const auto &a = s.part[(size_t) q], &b = was.part[(size_t) q]; kept = kept && a.source.group == b.source.group && a.source.item == b.source.item && a.fx == b.fx && a.fxPreset == b.fxPreset && a.mute == b.mute && a.solo == b.solo;
            still += (a.knob == b.knob) + (a.level == b.level) + (a.fx >= 0 && a.fxAmount == b.fxAmount); same = same && a.knob == again.part[(size_t) q].knob && a.level == again.part[(size_t) q].level;
        }
        check (kept, "Surprise me leaves the preset, sources and effects", seed); check (moved && still == 0, "Surprise me moves every knob", still); check (same, "a seed repeats", seed);
        const auto h = m.make (s, 48000); check (fine (*h), "Surprise me stays in range", seed); if (h->loudDb < floorOf (in)) { ++silent; std::printf ("quiet: %s seed %u %.1f dB, Filter %.2f\n", presets (in)[(size_t) pr].name, seed, h->loudDb, s.cut); }
        quiet = std::min (quiet, h->loudDb); loud = std::max (loud, h->loudDb);
    }
    std::printf ("Surprise me on %-9s loudest %.1f to %.1f dB, %d too quiet\n", kDef[in].name, quiet, loud, silent); check (silent == 0, "Surprise me can be heard", silent);
}
int main (int argc, char** argv)
{
    const std::string what = argc > 1 ? argv[1] : "0"; Maker m;
    if (what == "epic") { epicChecks (m); std::printf ("%d failed\n", fails); return fails != 0; }
    if (what == "surprise") { for (int in = 0; in < kInstruments; ++in) if (argc < 3 || in == std::atoi (argv[2])) surpriseChecks (m, in); std::printf ("%d failed\n", fails); return fails != 0; }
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
            for (const auto& q : presets (in)[(size_t) p].part) check (idOf (refOf (q.source)) == q.source, std::string ("no such source ") + q.source, p);      // a wrong name would quietly play another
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
        if (in == iWhoosh) pathChecks (m);
        { Settings s (in); s.distance = 50; const auto h = m.make (s, 48000); check (fine (*h), "distance", h->loudDb); for (auto& p : s.part) p.mute = true; check (m.make (s, 48000)->peakDb < -100, "all muted is silent", 0); }
    }
    std::printf ("%s: %d fails\n", what.c_str(), fails); return fails > 0;
}
