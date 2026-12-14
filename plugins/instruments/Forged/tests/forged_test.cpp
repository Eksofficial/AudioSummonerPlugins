// Forged offline test: every factory pad and every mode of every type, in stereo, 5.1 and 7.1.
// Checks: no NaN or Inf, peaks under 1, not silent, seeds repeat, CPU. Writes WAVs when given a folder.
// 0.2.0 adds: true peaks under -1 dBTP on every pad, a full voice pool keeps a new hit, the same level at every rate,
// master parameters glide. 0.4.0 adds: every pad of every kit and 64 randomized pads are finite, sound, stay under
// -1 dBTP at full volume and survive the bank text.
#include "ForgedEngine.h"
#include "ForgedKits.h"
#include <chrono>
#include <memory>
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

// true peak: 4x oversampled with a 64-tap windowed sinc, over the first nc channels
static double truePeak (const std::vector<float>& x, int nc)
{
    const int L = 4, taps = 16; double best = 0;
    static double h[L * taps * 2]; static bool made = false;
    if (! made) { for (int k = 0; k < L * taps * 2; ++k) { const double t = (k - L * taps) / (double) L; const double s = std::abs (t) < 1e-9 ? 1.0 : std::sin (kPi * t) / (kPi * t); h[k] = s * (0.5 - 0.5 * std::cos (kTau * (k + 0.5) / (L * taps * 2))); } made = true; }
    const long N = (long) (x.size() / kMaxCh);
    for (int c = 0; c < nc; ++c)
        for (long n = taps; n + taps < N; ++n)
            for (int ph = 0; ph < L; ++ph)
            {
                double acc = 0; for (int j = -taps; j < taps; ++j) { const int k = (j + taps) * L + ph; acc += x[(size_t) (n + j) * kMaxCh + (size_t) c] * h[k]; }
                best = std::max (best, std::abs (acc));
            }
    return best;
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

    // 0.2.0: the limiter holds -1 dBTP on every pad, at Volume 85 and at 150 (true peak read 4x oversampled, 64 taps)
    {
        std::printf ("\n%-22s %8s %8s %8s %8s\n", "pad (stereo)", "peak", "dBTP", "pk@150", "dBTP@150");
        double worst = 0.0;
        for (int pad = 0; pad < kPads; ++pad)
        {
            double r[4];
            for (int k = 0; k < 2; ++k)
            {
                e.p = Master(); e.p.vol = k ? 1.5 : 0.85; e.reset(); e.setFormat (0); e.update();
                auto x = renderPad (e, pad, 1.0, 4242u + (unsigned) pad, 4.0);
                r[k * 2] = stats (x, sr).peak; r[k * 2 + 1] = truePeak (x, 2);
                worst = std::max (worst, r[k * 2 + 1]);
            }
            std::printf ("%-22s %8.3f %8.2f %8.3f %8.2f\n", fac.pads[pad].name, r[0], 20 * std::log10 (r[1]), r[2], 20 * std::log10 (r[3]));
        }
        check (worst <= 0.8913 * 1.006, "true peak under -1 dBTP (worst " + std::to_string (20 * std::log10 (worst)) + " dBTP)");
        e.p = Master(); e.reset(); e.update();
    }
    // 0.2.0: a full pool keeps every layer of a new hit (the voice that was just played is never stolen)
    {
        e.reset(); e.update();
        Pad keep = e.bank.pads[0]; Pad& P = e.bank.pads[0]; P.n = 1; P.vary = 0; Layer L; L.type = tBrass; L.mode = 0; L.defaults(); L.p[2] = 1.0f; P.L[0] = L;
        for (int i = 0; i < 40; ++i) { e.trigger (0, 1.0, (unsigned) i + 1); e.block (kBlk); }
        for (int b = 0; b < 100; ++b) e.block (kBlk);
        e.trigger (15, 1.0, 7u);   // Suck to boom: four layers, three of them waiting for the end of the suck
        int got = 0; for (const auto& v : e.voices) got += v.live && v.pad == 15 && ! v.fading() ? 1 : 0;
        check (got == e.bank.pads[15].n, "a full pool keeps all " + std::to_string (e.bank.pads[15].n) + " layers of Suck to boom (" + std::to_string (got) + ")");
        e.bank.pads[0] = keep; e.reset();
    }
    // 0.2.0: the same loudness at every rate (dry master, 4 takes each): 96 and 192 kHz run the models at 48 kHz
    {
        struct M { int t, m; } modes[4] = { { tStrike, 2 }, { tSwing, 4 }, { tBrass, 0 }, { tRise, 0 } };
        std::printf ("\n%-8s %-10s %8s %8s %8s %8s  (dB of the dry layer)\n", "type", "mode", "44.1", "48", "96", "192");
        for (const auto& q : modes)
        {
            double lv[4]; const double rates[4] = { 44100, 48000, 96000, 192000 };
            for (int r = 0; r < 4; ++r)
            {
                auto f = std::make_unique<Engine>(); f->prepare (rates[r]); f->p.rv = 0; f->p.tmix = 0; f->p.smash = 0; f->p.glue = 0; f->p.drive = 0; f->p.vol = 0.1; f->settled = false; f->update();
                Pad& P = f->bank.pads[0]; P.n = 1; P.vary = 0; Layer L; L.type = q.t; L.mode = q.m; L.defaults(); P.L[0] = L;
                double pw = 0;
                for (unsigned sd = 1; sd <= 4; ++sd) { f->reset(); auto x = renderPad (*f, 0, 1.0, sd * 31u, 3.0); for (size_t i = 0; i < x.size(); i += kMaxCh) pw += (double) x[i] * x[i] + (double) x[i + 1] * x[i + 1]; }
                lv[r] = 10 * std::log10 (pw / (rates[r] * 3.0 * 4.0) + 1e-30);
            }
            std::printf ("%-8s %-10s %8.2f %8.2f %8.2f %8.2f\n", typeInfo (q.t).name, typeInfo (q.t).modes[q.m], lv[0], lv[1], lv[2], lv[3]);
            check (std::abs (lv[2] - lv[1]) < 1.0 && std::abs (lv[3] - lv[1]) < 1.0 && std::abs (lv[0] - lv[1]) < 1.5, std::string ("rate-independent level ") + typeInfo (q.t).modes[q.m]);
        }
    }
    // 0.2.0: master parameters glide (Drive 0 to 100 at a block edge on a steady brass note: no step)
    {
        e.p = Master(); e.p.drive = 0.0; e.p.rv = 0; e.p.tmix = 0; e.reset(); e.update();
        Pad keep = e.bank.pads[0]; Pad& P = e.bank.pads[0]; P.n = 1; P.vary = 0; Layer L; L.type = tBrass; L.mode = 0; L.defaults(); L.p[2] = 1.0f; L.p[1] = 0.0f; P.L[0] = L;
        e.trigger (0, 1.0, 3u);
        double before = 0, after = 0, prev = 0;
        for (int b = 0; b < 1500; ++b)
        {
            if (b == 1000) e.p.drive = 1.0;
            e.block (kBlk);
            for (int j = 0; j < kBlk; ++j) { const double y = e.outBlk[j][0], d = std::abs (y - prev); prev = y; if (b >= 900 && b < 1000) before = std::max (before, d); if (b >= 1000 && b < 1010) after = std::max (after, d); }
        }
        std::printf ("Drive 0 to 100: largest step %.4f after, %.4f before\n", after, before);
        check (after < before * 2.0, "Drive glides (no step)");
        e.bank.pads[0] = keep;
    }
    // 0.4.0: the kits and Randomize
    {
        double worst = 0.0; bool ok = true;
        for (int k = 1; k < kNumKits; ++k)
        {
            const Bank kb = kitBank (k); Bank back;
            check (bankFromText (bankToText (kb), back) && bankToText (back) == bankToText (kb), std::string ("kit text round trip ") + kitName (k));
            e.bank = kb;
            for (int pad = 0; pad < kPads; ++pad)
            {
                e.p = Master(); e.p.vol = 1.5; e.reset(); e.setFormat (0); e.update();
                auto x = renderPad (e, pad, 1.0, 99u + (unsigned) pad, 3.0); const Stats s = stats (x, sr); const double tp = truePeak (x, 2);
                worst = std::max (worst, tp);
                if (! s.finite || s.peak < 0.05) { ok = false; std::printf ("kit %s pad %s: peak %.3f\n", kitName (k), kb.pads[pad].name, s.peak); }
            }
        }
        check (ok, "every kit pad sounds and is finite");
        check (worst <= 0.8913 * 1.006, "kits: true peak under -1 dBTP (worst " + std::to_string (20 * std::log10 (worst)) + " dBTP)");
        Rng r (12345u); bool rok = true; double rw = 0.0; Bank rb = factoryBank();
        for (int i = 0; i < 64; ++i)
        {
            randomizePad (r, rb.pads[i % kPads]); e.bank = rb;
            const Pad& P = rb.pads[i % kPads];
            rok = rok && P.n >= 1 && P.n <= kLayers && P.name[0] != 0;
            e.p = Master(); e.p.vol = 1.5; e.reset(); e.update();
            auto x = renderPad (e, i % kPads, 1.0, 7u + (unsigned) i, 3.0); const Stats s = stats (x, sr); rw = std::max (rw, truePeak (x, 2));
            if (! s.finite || s.peak < 0.05) { rok = false; std::printf ("random pad %d (%s): peak %.3f\n", i, P.name, s.peak); }
            if (i < 8) std::printf ("random pad: %s (%d layers)\n", P.name, P.n);
            Bank back; rok = rok && bankFromText (bankToText (rb), back) && bankToText (back) == bankToText (rb);
        }
        check (rok, "64 randomized pads: named, finite, sound, survive the bank text");
        check (rw <= 0.8913 * 1.006, "randomized pads: true peak under -1 dBTP");
        e.bank = factoryBank(); e.p = Master(); e.reset(); e.update();
    }
    std::printf ("worst CPU %.3f x real time (one pad, %g Hz)\n%s (%d failures)\n", worstRT, sr, fails ? "FAILED" : "ALL PASS", fails);
    return fails ? 1 : 0;
}
