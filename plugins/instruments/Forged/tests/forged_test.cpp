// Forged offline test: every factory pad and every mode of every type, in stereo, 5.1 and 7.1.
// Checks: no NaN or Inf, peaks under 1, not silent, seeds repeat, CPU. Writes WAVs when given a folder.
#include "ForgedEngine.h"
#include <chrono>
#include <xmmintrin.h>
#include <cstdio>
#include <string>
using namespace fgd;

static int fails = 0;
static void check (bool ok, const std::string& what) { if (! ok) { ++fails; std::printf ("FAIL %s\n", what.c_str()); } }

static void writeWav (const std::string& path, const std::vector<float>& x, int nc, double sr)
{
    FILE* f = std::fopen (path.c_str(), "wb"); if (! f) return;
    const long frames = (long) (x.size() / kMaxCh); const int bps = 2; const unsigned data = (unsigned) (frames * nc * bps);
    auto w32 = [&] (unsigned v) { std::fwrite (&v, 4, 1, f); }; auto w16 = [&] (unsigned short v) { std::fwrite (&v, 2, 1, f); };
    std::fwrite ("RIFF", 1, 4, f); w32 (36 + data); std::fwrite ("WAVEfmt ", 1, 8, f); w32 (16); w16 (1); w16 ((unsigned short) nc);
    w32 ((unsigned) sr); w32 ((unsigned) sr * nc * bps); w16 ((unsigned short) (nc * bps)); w16 (16); std::fwrite ("data", 1, 4, f); w32 (data);
    for (long i = 0; i < frames; ++i) for (int c = 0; c < nc; ++c) { int v = (int) std::lround (clampv (x[(size_t) i * kMaxCh + c], -1.0f, 1.0f) * 32767.0f); short s = (short) v; std::fwrite (&s, 2, 1, f); }
    std::fclose (f);
}

struct Stats { double peak = 0, rms = 0, tail = 0; bool finite = true; double chPeak[kMaxCh] {}; };
static Stats stats (const std::vector<float>& x, double sr)
{
    Stats s; const long N = (long) (x.size() / kMaxCh); double sum = 0; long last = 0;
    for (long i = 0; i < N; ++i) for (int c = 0; c < kMaxCh; ++c)
    {
        const double v = x[(size_t) i * kMaxCh + c]; if (! std::isfinite (v)) s.finite = false;
        const double a = std::abs (v); s.peak = std::max (s.peak, a); s.chPeak[c] = std::max (s.chPeak[c], a); sum += v * v;
        if (a > 1e-3) last = i;
    }
    s.rms = std::sqrt (sum / std::max (1L, N * 2)); s.tail = last / sr; return s;
}

int main (int argc, char** argv)
{
    _mm_setcsr (_mm_getcsr() | 0x8040);   // flush denormals to zero, as the plugin does (ScopedNoDenormals)
    const std::string dir = argc > 1 ? argv[1] : "";
    const double sr = argc > 2 ? std::atof (argv[2]) : 48000.0;
    const char* fmtName[3] = { "stereo", "5.1", "7.1" }; const int fmtCh[3] = { 2, 6, 8 };
    Engine e; e.prepare (sr);
    const Bank fac = factoryBank();
    double worstRT = 0;
    std::printf ("%-22s %-6s %7s %7s %6s %6s\n", "pad", "fmt", "peak", "rmsdB", "tail", "xRT");
    for (int f = 0; f < 3; ++f)
        for (int pad = 0; pad < kPads; ++pad)
        {
            e.reset(); e.setFormat (f); e.update();
            const double secs = 6.0;
            e.mgr = 1.0; auto t0 = std::chrono::steady_clock::now();
            auto x = renderPad (e, pad, 0.9, 1234u + (unsigned) pad, secs);
            const double el = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            const Stats s = stats (x, sr); const double xrt = el / secs; worstRT = std::max (worstRT, xrt);
            std::printf ("%-22s %-6s %7.3f %7.1f %6.2f %6.3f  GR %5.1f dB\n", fac.pads[pad].name, fmtName[f], s.peak, 20 * std::log10 (s.rms + 1e-12), s.tail, xrt, 20 * std::log10 (e.mgr));
            check (s.finite, std::string ("finite ") + fac.pads[pad].name + " " + fmtName[f]);
            check (s.peak < 1.0, std::string ("peak ") + fac.pads[pad].name);
            check (s.peak > 0.05, std::string ("not silent ") + fac.pads[pad].name + " " + fmtName[f]);
            for (int c = fmtCh[f]; c < kMaxCh; ++c) check (s.chPeak[c] == 0.0, "unused channel silent");
            if (! dir.empty()) writeWav (dir + "/" + std::to_string (pad) + "_" + fmtName[f] + ".wav", x, fmtCh[f], sr);
            if (f == 0)
            {
                e.reset(); auto y = renderPad (e, pad, 0.9, 1234u + (unsigned) pad, secs);
                check (x == y, std::string ("seed repeats ") + fac.pads[pad].name);
                e.reset(); auto z = renderPad (e, pad, 0.9, 999u, secs);
                check (! (x == z), std::string ("seeds differ ") + fac.pads[pad].name);
            }
        }
    // every mode of every type alone at its defaults, then every knob alone at 0 and at 1
    std::printf ("\n%-8s %-10s %7s %7s %6s\n", "type", "mode", "peak", "rmsdB", "tail");
    for (int t = 0; t < kNumTypes; ++t)
        for (int m = 0; m < typeInfo (t).nModes; ++m)
        {
            e.reset(); e.setFormat (0); e.update();
            Pad& P = e.bank.pads[0]; P.n = 1; P.vary = 0; Layer L; L.type = t; L.mode = m; L.defaults(); P.L[0] = L;
            auto x = renderPad (e, 0, 1.0, 77u, 6.0); const Stats s = stats (x, sr);
            std::printf ("%-8s %-10s %7.3f %7.1f %6.2f\n", typeInfo (t).name, typeInfo (t).modes[m], s.peak, 20 * std::log10 (s.rms + 1e-12), s.tail);
            check (s.finite && s.peak > 0.02, std::string ("mode ") + typeInfo (t).modes[m]);
            if (! dir.empty()) writeWav (dir + "/mode_" + typeInfo (t).name + "_" + typeInfo (t).modes[m] + ".wav", x, 2, sr);
            for (int k = 0; k < typeInfo (t).nKnobs; ++k)
                for (float val : { 0.0f, 1.0f })
                {
                    e.reset(); Layer L2 = L; L2.p[k] = val; P.L[0] = L2;
                    auto y = renderPad (e, 0, 1.0, 77u, 4.0); const Stats q = stats (y, sr);
                    if (! q.finite || q.peak < 0.02) std::printf ("  weak: %s %s %s=%g peak %.4f\n", typeInfo (t).name, typeInfo (t).modes[m], typeInfo (t).knobs[k].name, val, q.peak);
                    check (q.finite, "finite knob");
                }
        }
    e.bank = factoryBank();
    // texture: a pad with the texture off and full
    for (double tm : { 0.0, 1.0 })
    {
        e.reset(); e.p.tmix = tm; e.p.tfb = 1.0; e.p.tdrive = 1.0; e.p.tmotion = 1.0; e.update();
        auto x = renderPad (e, 11, 1.0, 5u, 8.0); const Stats s = stats (x, sr);
        std::printf ("texture mix %.0f fb 1: peak %.3f rms %.1f tail %.2f\n", tm, s.peak, 20 * std::log10 (s.rms + 1e-12), s.tail);
        check (s.finite && s.peak < 1.0, "texture extreme");
    }
    // a burst of 40 hits across pads (voice stealing)
    {
        e.p = Master(); e.reset(); e.update(); bool fin = true; double pk = 0;
        for (int i = 0; i < 200; ++i) { if (i % 5 == 0) e.trigger ((i / 5) % kPads, 1.0, (unsigned) i + 1); for (int b = 0; b < 30; ++b) { e.block (kBlk); for (int j = 0; j < kBlk; ++j) for (int c = 0; c < 2; ++c) { const double v = e.outBlk[j][c]; fin &= std::isfinite (v); pk = std::max (pk, std::abs (v)); } } }
        check (fin && pk < 1.0, "burst");
        std::printf ("burst peak %.3f\n", pk);
    }
    // bank text round trip
    { Bank b; check (bankFromText (bankToText (factoryBank()), b) && bankToText (b) == bankToText (factoryBank()), "bank text round trip"); }
    std::printf ("worst CPU %.3f x real time (one pad, %g Hz)\n%s (%d failures)\n", worstRT, sr, fails ? "FAILED" : "ALL PASS", fails);
    return fails ? 1 : 0;
}
