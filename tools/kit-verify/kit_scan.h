#pragma once

// The kit scan: one verification template for any engine that follows the kit's Dsp contract (prepare, regenerate, setOutput, setParams, process,
// getLatencySamples), plain C++, no JUCE. A plugin needs only a short adaptor (see plugins/batch1/Beastiary/tests/kit_scan.cpp):
//
//     struct Adaptor : kit::AdaptorBase {
//         using Dsp = bst::Dsp;
//         static const char* name() { return "Beastiary"; }
//         static int numParams() { return bst::kNumParams; }
//         static const sk::ParamInfo* params() { return bst::kParams; }
//         static const std::vector<sk::Preset>& presets() { return bst::presets(); }
//         static constexpr kit::Stim stim = kit::Stim::Hum;            // Tone, Pink, Voice or Hum (a steady vowel: use it unless the engine needs gaps)
//         static void setup (Dsp&) {}                                   // optional: load a sound, start a render ...
//         static void tick (Dsp&, long sample) {}                       // optional: called before every sample (retrigger ...)
//     };
//     int main (int c, char** v) { return kit::scanMain<Adaptor> (c, v); }
//
// Modes (kit_scan [mode] [--threads N] [--golden FILE]):
//   golden  every factory preset and the defaults, rendered on the stimulus: a summary (name, latency, rms, peak, hash) in the format
//           tools/vessel-verify/compare_render.py compares (summary mode: identical hash = unchanged)
//   nan     one NaN and one Inf input sample at 0.5 s into the default settings and three presets: does the engine's output stay finite
//   click   every parameter is jumped once (a continuous one 40 % of the way to its far end, a choice or toggle to another value) while the
//           engine runs; the largest sample-to-sample step in the 150 ms after the change is divided by the same window of an unchanged run
//           of the same engine (same seed), so the stimulus's own steps and the engine's own movement cancel. > 2 is a jump (clicks)
//   all     the three above
// Everything is deterministic and runs on all cores (the engines are built per thread; a threaded result equals a single-threaded one).

#include "SkParams.h"
#include "SkSpatial.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace kit
{
    enum class Stim { Tone, Pink, Voice, Hum };   // Voice: 0.8 s on, 0.7 s off (the 0.9 s change falls in the gap); Hum: the same vowel, on for 2.4 s of every 3 s

    struct AdaptorBase
    {
        template <class D> static void setup (D&) {}
        template <class D> static void tick (D&, long) {}
        static void tune (std::vector<float>&) {}   // optional: change the starting settings of every render (the click scan's jumps start from them)
        static constexpr int maxThreads = 1024;   // an engine with shared static state (Coven) sets 1: threaded renders would differ from single-threaded ones
        template <class D> static void feed (D& d, double x, double* out) { d.process (x, x, out); }   // a multichannel engine (processMulti) overrides this
    };

    constexpr double kSr = 48000.0;

    // a deterministic stimulus, one sample at a time
    struct Stimulus
    {
        Stim kind; uint32_t s = 12345u; double b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;
        explicit Stimulus (Stim k) : kind (k) {}
        double bip() { s = s * 1664525u + 1013904223u; return ((s >> 8) & 0xFFFF) / 32768.0 - 1.0; }
        double next (long i)
        {
            const double t = (double) i / kSr, tp = 6.283185307179586;
            switch (kind)
            {
                case Stim::Tone:  return 0.3 * std::sin (tp * 220.0 * t) + 0.1 * std::sin (tp * 1100.0 * t);
                case Stim::Voice: { const double env = std::fmod (t, 1.5) < 0.8 ? 1.0 : 0.0; return 0.3 * env * (std::sin (tp * 180.0 * t) + 0.5 * std::sin (tp * 360.0 * t) + 0.25 * std::sin (tp * 900.0 * t)); }
                case Stim::Hum:   { const double env = std::fmod (t, 3.0) < 2.4 ? 1.0 : 0.0; return 0.3 * env * (std::sin (tp * 180.0 * t) + 0.5 * std::sin (tp * 360.0 * t) + 0.25 * std::sin (tp * 900.0 * t)); }
                case Stim::Pink:
                {
                    const double w = bip();
                    b0 = .99886 * b0 + w * .0555179; b1 = .99332 * b1 + w * .0750759; b2 = .969 * b2 + w * .153852;
                    b3 = .8665 * b3 + w * .3104856; b4 = .55 * b4 + w * .5329522; b5 = -.7616 * b5 - w * .016898;
                    const double y = (b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * .5362) * .11; b6 = w * .115926; return 0.8 * y;
                }
            }
            return 0.0;
        }
    };

    struct Rendered { std::vector<float> l, r; int latency = 0; bool finite = true; long lastBad = -1; };

    // one run of an engine: parameters p0, optionally p1 from sample `changeAt`, optionally a bad input sample at `badAt`
    template <class A>
    Rendered render (const std::vector<float>& p0, int n, long changeAt = -1, const std::vector<float>* p1 = nullptr, long badAt = -1, double bad = 0.0)
    {
        auto d = std::make_unique<typename A::Dsp>();
        d->prepare (kSr); d->regenerate (1u); d->setOutput (sk::OutMode::stereo, 0.0); d->setParams (p0.data());
        A::setup (*d);
        Stimulus st (A::stim); Rendered o; o.l.resize ((size_t) n); o.r.resize ((size_t) n); o.latency = d->getLatencySamples(); double out[sk::MaxOut];
        for (long i = 0; i < n; ++i)
        {
            if (i == changeAt && p1 != nullptr) d->setParams (p1->data());
            A::tick (*d, i);
            double x = st.next (i); if (i == badAt) x = bad;
            A::feed (*d, x, out);
            o.l[(size_t) i] = (float) out[0]; o.r[(size_t) i] = (float) out[1];
            for (int c = 0; c < sk::MaxOut; ++c) if (! std::isfinite (out[c])) { o.finite = false; o.lastBad = i; }
        }
        return o;
    }

    template <class A>
    std::vector<float> defaults()
    {
        std::vector<float> p ((size_t) A::numParams()); for (int i = 0; i < A::numParams(); ++i) p[(size_t) i] = A::params()[i].def; A::tune (p); return p;
    }

    inline void parallelFor (int n, int threads, const std::function<void (int)>& fn)
    {
        std::atomic<int> next { 0 }; std::vector<std::thread> pool;
        for (int t = 0; t < std::max (1, threads); ++t) pool.emplace_back ([&] { for (int i; (i = next++) < n;) fn (i); });
        for (auto& th : pool) th.join();
    }

    inline uint64_t fnv (uint64_t h, const void* p, size_t n) { const unsigned char* c = (const unsigned char*) p; for (size_t i = 0; i < n; ++i) { h ^= c[i]; h *= 1099511628211ull; } return h; }

    //==========================================================================
    template <class A>
    int golden (const char* file, int threads)
    {
        const auto& P = A::presets(); const int n = (int) (1.5 * kSr);
        std::vector<std::string> lines (P.size() + 1);
        parallelFor ((int) P.size() + 1, threads, [&] (int k)
        {
            std::vector<float> p = defaults<A>(); std::string name = "default";
            if (k > 0) { p = sk::presetValues (P[(size_t) k - 1], A::params(), A::numParams()); name = P[(size_t) k - 1].name; }
            const auto r = render<A> (p, n); double s2 = 0, pk = 0;
            for (int i = 0; i < n; ++i) { s2 += (double) r.l[(size_t) i] * r.l[(size_t) i]; pk = std::max (pk, (double) std::max (std::abs (r.l[(size_t) i]), std::abs (r.r[(size_t) i]))); }
            uint64_t h = 1469598103934665603ull; h = fnv (h, r.l.data(), r.l.size() * 4); h = fnv (h, r.r.data(), r.r.size() * 4);
            for (auto& ch : name) if (ch == ' ') ch = '_';
            char buf[320]; std::snprintf (buf, sizeof buf, "%s %d %.3f %.3f %016llx%s", name.c_str(), r.latency, 10 * std::log10 (s2 / n + 1e-20), 20 * std::log10 (pk + 1e-10), (unsigned long long) h, r.finite ? "" : "  NONFINITE");
            lines[(size_t) k] = buf;
        });
        FILE* f = file != nullptr ? std::fopen (file, "w") : stdout; if (f == nullptr) { std::fprintf (stderr, "cannot write %s\n", file); return 2; }
        std::fprintf (f, "# name  latency  rms_dB  peak_dB  hash(L+R float32)   (kit_scan golden, %s)\n", A::name());
        int bad = 0; for (auto& l : lines) { std::fprintf (f, "%s\n", l.c_str()); if (l.find ("NONFINITE") != std::string::npos) ++bad; }
        if (f != stdout) std::fclose (f);
        std::printf ("golden: %zu renders%s%s\n", lines.size(), file ? " -> " : "", file ? file : ""); if (bad) std::printf ("  %d render(s) with non-finite output\n", bad);
        return 0;
    }

    template <class A>
    int nanScan (int threads)
    {
        const auto& P = A::presets(); const int n = (int) (1.5 * kSr); const long at = (long) (0.5 * kSr);
        std::vector<std::vector<float>> sets; std::vector<std::string> names;
        sets.push_back (defaults<A>()); names.push_back ("default");
        for (size_t k = 0; k < std::min<size_t> (3, P.size()); ++k) { sets.push_back (sk::presetValues (P[k], A::params(), A::numParams())); names.push_back (P[k].name); }
        std::vector<std::string> res (sets.size() * 2); std::vector<int> poisoned (sets.size() * 2, 0), passed (sets.size() * 2, 0);
        parallelFor ((int) res.size(), threads, [&] (int k)
        {
            const auto& p = sets[(size_t) k / 2]; const double bad = (k % 2) ? std::numeric_limits<double>::infinity() : std::numeric_limits<double>::quiet_NaN();
            const auto ctl = render<A> (p, n), hit = render<A> (p, n, -1, nullptr, at, bad);
            char buf[220];
            if (hit.l == ctl.l && hit.r == ctl.r) std::snprintf (buf, sizeof buf, "  %-26s %s input: no effect on the output (input unused, or ignored here)", names[(size_t) k / 2].c_str(), (k % 2) ? "Inf" : "NaN");
            else if (hit.lastBad >= 0 && hit.lastBad - at < 96) { std::snprintf (buf, sizeof buf, "  %-26s %s input: passes through (non-finite for under 2 ms, then recovers)", names[(size_t) k / 2].c_str(), (k % 2) ? "Inf" : "NaN"); passed[(size_t) k] = 1; }
            else if (hit.finite) std::snprintf (buf, sizeof buf, "  %-26s %s input: survives (output stays finite)", names[(size_t) k / 2].c_str(), (k % 2) ? "Inf" : "NaN");
            else { poisoned[(size_t) k] = 1; std::snprintf (buf, sizeof buf, "  %-26s %s input: POISONED (last non-finite sample at %.2f s of 1.5 s)", names[(size_t) k / 2].c_str(), (k % 2) ? "Inf" : "NaN", (double) hit.lastBad / kSr); }
            res[(size_t) k] = buf;
        });
        std::printf ("nan:\n"); int p = 0; for (size_t k = 0; k < res.size(); ++k) { std::printf ("%s\n", res[k].c_str()); p += poisoned[k]; }
        int q = 0; for (int v : passed) q += v;
        std::printf ("nan: %d of %zu runs poisoned (the output stays non-finite), %d pass the one sample through and recover\n", p, res.size(), q);
        return 0;
    }

    template <class A>
    int clickScan (int threads)
    {
        const int n = (int) (2.0 * kSr); const long at = (long) (0.9 * kSr), win = (long) (0.15 * kSr);
        const auto base = defaults<A>(); const auto ctl = render<A> (base, n);
        auto maxStep = [&] (const Rendered& r, long a, long b) { double m = 0; for (long i = std::max (1L, a); i < b; ++i) m = std::max (m, (double) std::abs (r.l[(size_t) i] - r.l[(size_t) i - 1])); return m; };
        const long w0 = at, w1 = at + ctl.latency + win;
        const double ctlStep = std::max (maxStep (ctl, w0, w1), 1e-6);
        struct Row { std::string name; double ratio; float to; bool same; };
        std::vector<Row> rows ((size_t) A::numParams());
        parallelFor (A::numParams(), threads, [&] (int i)
        {
            const auto& pi = A::params()[i]; auto p1 = base; float v = base[(size_t) i];
            if (pi.kind == 1) v = base[(size_t) i] > 0.5f ? 0.0f : 1.0f;
            else if (pi.kind == 2) v = (float) (((int) base[(size_t) i] + 1) % std::max (1, pi.numChoices));
            else { const float far = (base[(size_t) i] - pi.lo) < (pi.hi - base[(size_t) i]) ? pi.hi : pi.lo; v = base[(size_t) i] + 0.4f * (far - base[(size_t) i]); if (pi.step > 0.0f) v = pi.lo + std::round ((v - pi.lo) / pi.step) * pi.step; }
            p1[(size_t) i] = v;
            const auto r = render<A> (base, n, at, &p1);
            rows[(size_t) i] = { pi.name, maxStep (r, w0, w1) / ctlStep, v, r.l == ctl.l };
        });
        // the unchanged run must repeat itself, or the ratios mean nothing
        const auto again = render<A> (base, n); const bool det = again.l == ctl.l;
        std::printf ("click: the control run is %s; its largest step in the window is %.5f\n", det ? "deterministic" : "NOT deterministic (ratios are not reliable)", ctlStep);
        std::vector<Row> sorted = rows; std::sort (sorted.begin(), sorted.end(), [] (const Row& a, const Row& b) { return a.ratio > b.ratio; });
        int jumps = 0, silent = 0; for (auto& r : rows) { if (r.ratio > 2.0) ++jumps; if (r.same) ++silent; }
        std::printf ("click: %d of %d parameters jump (ratio > 2); %d change nothing audible in this test\n", jumps, A::numParams(), silent);
        std::printf ("  worst ten:\n"); for (size_t k = 0; k < std::min<size_t> (10, sorted.size()); ++k) std::printf ("    %-26s ratio %7.1f%s\n", sorted[k].name.c_str(), sorted[k].ratio, sorted[k].same ? "  (no change in output)" : "");
        std::map<std::string, std::pair<double, int>> groups;   // by the first word of the name
        for (auto& r : rows) { auto w = r.name.substr (0, r.name.find (' ')); auto& g = groups[w]; g.first = std::max (g.first, r.ratio); ++g.second; }
        std::printf ("  by group (max ratio):"); for (auto& g : groups) std::printf (" %s %.1f (%d);", g.first.c_str(), g.second.first, g.second.second); std::printf ("\n");
        std::printf ("  parameters with no audible effect here:"); int shown = 0; for (auto& r : rows) if (r.same && shown++ < 14) std::printf (" %s;", r.name.c_str()); std::printf ("%s\n", silent > 14 ? " ..." : "");
        return 0;
    }

    template <class A>
    int scanMain (int argc, char** argv)
    {
        std::string mode = argc > 1 && argv[1][0] != '-' ? argv[1] : "all"; int threads = (int) std::max (1u, std::thread::hardware_concurrency()); const char* gfile = nullptr;
        for (int a = 1; a < argc; ++a) { if (! std::strcmp (argv[a], "--threads") && a + 1 < argc) threads = std::atoi (argv[++a]); else if (! std::strcmp (argv[a], "--golden") && a + 1 < argc) gfile = argv[++a]; }
        threads = std::min (threads, A::maxThreads);
        const auto t0 = std::chrono::steady_clock::now();
        std::printf ("kit_scan %s: %d parameters, %zu presets, %d thread(s)\n", A::name(), A::numParams(), A::presets().size(), threads);
        int rc = 0;
        if (mode == "golden" || mode == "all") rc |= golden<A> (gfile, threads);
        if (mode == "nan" || mode == "all") rc |= nanScan<A> (threads);
        if (mode == "click" || mode == "all") rc |= clickScan<A> (threads);
        std::printf ("kit_scan %s: %.1f s\n", A::name(), std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count());
        return rc;
    }
}
