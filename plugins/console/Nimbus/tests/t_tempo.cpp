// Nimbus 1.4: tempo sync, Freeze On Beat / Bar, Fold the Room In. Compares with the previous engine (/tmp/oldnmb) when given -DOLD.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console/Nimbus/Source plugins/console/Nimbus/tests/t_tempo.cpp
#include "NimbusDsp.h"
#include <cstdio>
#include <random>
using namespace nmb;
static int fails = 0;
static void check (bool ok, const char* w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }
static const double SR = 48000.0;
struct Rig { Dsp d; float v[kNumParams]; Rig() { d.prepare (SR); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; d.setParams (v); } void set (int p, float x) { v[p] = x; d.setParams (v); } };
int main()
{
    std::mt19937 rng (4); std::normal_distribution<double> nd (0.0, 0.2);
    // 1. a preset with the new controls at their defaults sounds as before: every old preset, 2 s, against the previous engine
#ifdef OLD
    {
        extern int oldCompare();
        check (oldCompare() == 0, "every old preset renders bit for bit as before");
    }
#endif
    // 2. Looping Delay with Tempo Sync: the echo comes one note after the sound
    for (int note : { 1, 3 })
    {
        Rig r; r.set (pMode, 2); r.set (pSync, 1); r.set (pNote, (float) note); r.set (pMix, 100); r.set (pReverb, 0); r.set (pFeedback, 0); r.set (pScatter, 0); r.set (pTexture, 0); r.set (pSize, 30);
        r.d.setTransport (120.0, 0.0, true);
        const size_t t0 = (size_t) (SR * 4); std::vector<double> o ((size_t) (SR * 6)); double out[8];     // the buffer is filled with silence first
        for (size_t i = 0; i < o.size(); ++i) { const double x = (i >= t0 && i < t0 + 200) ? 0.8 : 0.0; r.d.process (x, x, out); o[i] = out[0]; }
        // the echo: the loudest block after the first 50 ms
        double best = 0; int at = 0; for (int b = (int) t0 + 4800; b + 480 < (int) o.size(); b += 480) { double e = 0; for (int k = 0; k < 480; ++k) e += o[(size_t) (b + k)] * o[(size_t) (b + k)]; if (e > best) { best = e; at = b; } }
        const double want = kNoteBeats[note] * 0.5, got = (at - (int) t0) / SR; std::printf ("     note %s at 120 bpm: echo at %.3f s (wanted %.3f)\n", kNoteNames[note], got, want);
        char w[80]; std::snprintf (w, sizeof w, "Tempo Sync %s: the echo is one note after the sound", kNoteNames[note]); check (std::abs (got - want) < 0.03 && best > 1e-6, w);
    }
    // 3. Freeze On Beat: it takes hold only on a beat
    {
        Rig r; r.set (pFreezeQ, 1); r.d.setTransport (120.0, 0.0, false);
        double out[8]; Dsp::View v; int firstFrozen = -1;
        for (int i = 0; i < (int) (SR * 2); ++i)
        {
            if (i == (int) (SR * 0.7)) r.set (pFreeze, 1);
            const double x = nd (rng); r.d.process (x, x, out); r.d.fillView (v); if (v.frozen && firstFrozen < 0) firstFrozen = i;
        }
        const double t = firstFrozen / SR; std::printf ("     asked at 0.70 s, frozen at %.3f s (the beat is 0.5 s)\n", t);
        check (t >= 1.0 - 0.005 && t < 1.05, "Freeze On Beat waits for the next beat (1.0 s)");
        Rig q; q.d.setTransport (120.0, 0.0, false); int ff = -1;
        for (int i = 0; i < (int) (SR * 2); ++i) { if (i == (int) (SR * 0.7)) q.set (pFreeze, 1); const double x = nd (rng); q.d.process (x, x, out); q.d.fillView (v); if (v.frozen && ff < 0) ff = i; }
        check (ff >= 0 && ff / SR < 0.75, "Freeze Now: at once");
        Rig b; b.set (pFreezeQ, 2); b.d.setTransport (120.0, 0.0, false); int fb = -1;
        for (int i = 0; i < (int) (SR * 4); ++i) { if (i == (int) (SR * 0.7)) b.set (pFreeze, 1); const double x = nd (rng); b.d.process (x, x, out); b.d.fillView (v); if (v.frozen && fb < 0) fb = i; }
        std::printf ("     On Bar: frozen at %.3f s (the bar is 2.0 s)\n", fb / SR);
        check (fb / SR >= 2.0 - 0.005 && fb / SR < 2.05, "Freeze On Bar waits for the next bar");
    }
    // 4. Fold the Room In: a sound only in a surround channel reaches the cloud
    {
        auto wet = [&] (bool fold) { Rig r; r.set (pFold, fold ? 1.0f : 0.0f); r.set (pMix, 100); r.set (pReverb, 0); double in[8] = {}, out[8], e = 0;
            for (int i = 0; i < 48000; ++i) { in[4] = nd (rng); r.d.processMulti (in, 6, out); if (i > 24000) for (int c = 0; c < 6; ++c) e += out[c] * out[c]; } return e; };
        const double off = wet (false), on = wet (true); std::printf ("     only Ls playing, Mix 100: cloud energy off %.5f, on %.5f\n", off, on);
        check (on > 100.0 * std::max (off, 1e-9), "Fold: the surround channel feeds the cloud");
    }
    std::printf ("%s (%d failed)\n", fails ? "FAILED" : "all passed", fails);
    return fails ? 1 : 0;
}
