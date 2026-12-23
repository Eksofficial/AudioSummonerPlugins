// The engine as a host runs it: the pass-through, a cancel at any place and block size, MIDI, the ways back, files against live, the
// audition, ARM INPUT, random settings, and the cost.
#include "fsk_test.h"
#include <time.h>
// this thread's own time: other programs on the machine do not count
static double cpu() { timespec t; clock_gettime (CLOCK_THREAD_CPUTIME_ID, &t); return t.tv_sec + 1e-9 * t.tv_nsec; }
struct Host
{
    Dsp d; std::vector<float> p = defaults(); double sr; Buf L, R; double worstBlock = 0;
    explicit Host (double s, unsigned seed = 1) : sr (s) { d.prepare (sr); d.regenerate (seed); d.reset(); d.setParams (p.data()); }
    // at each place in `ev` (samples) fn is called at the start of a new block
    template <class F> void run (const St& s, int from, int to, int block, F at)
    {
        for (int i = from; i < to;)
        {
            at (i); d.setParams (p.data());
            const double t0 = cpu();
            const int n = std::min (block, to - i);
            for (int k = 0; k < n; ++k, ++i) { double o[8]; const bool in = i < (int) s.L.size(); d.process (in ? s.L[(size_t) i] : 0, in ? s.R[(size_t) i] : 0, o); L.push_back ((float) o[0]); R.push_back ((float) o[1]); CHECK (o[2] == 0 && o[7] == 0, "unused channel"); }
            worstBlock = std::max (worstBlock, (cpu() - t0) / (n / sr));
        }
    }
};
static double diff (const Buf& a, int ao, const Buf& b, int bo, int n) { double m = 0; for (int i = 0; i < n; ++i) m = std::max (m, (double) std::abs (a[(size_t) (ao + i)] - b[(size_t) (bo + i)])); return m; }
static void loadSound (Dsp& d, const St& s)
{
    auto& a = d.memAudio(); auto& m = d.memMeta(); const int n = (int) s.L.size();
    std::copy (s.L.begin(), s.L.end(), a.begin()); std::copy (s.R.begin(), s.R.end(), a.begin() + d.memSlotCap());
    for (int c = 0; c < 2; ++c) { m[(size_t) c * 3] = (float) n; m[(size_t) c * 3 + 1] = 0.5f; m[(size_t) c * 3 + 2] = 1; } d.memorySwapped();
}
int main()
{
    const double sr = 48000; Voice v; v.prepare (sr); Buf eL, eR;
    {   // passing through: only late by the limiter
        Host h (sr); const St s = makeSound (sSpell, sr); h.run (s, 0, 96000, 512, [] (int) {}); const int lat = h.d.getLatencySamples();
        const double e = diff (h.L, lat, s.L, 0, 96000 - lat); printf ("pass-through: latency %d samples, largest difference %.2g\n", lat, e); CHECK (e < 1e-7, "pass");
        Host z (sr); St q = s; std::fill (q.L.begin(), q.L.end(), 0.f); std::fill (q.R.begin(), q.R.end(), 0.f); z.p[pLayer] = 100; z.p[pSpace] = 100;
        z.run (q, 0, 48000, 512, [&] (int i) { z.p[pCancel] = i > 10000; }); CHECK (rms (z.L, 0, 48000) == 0.0, "silence in, sound out");
    }
    {   // live = file, at any place, block size and ending
        sk::Rng r; r.seed (5); double worst = 0, step = 0; int n = 0;
        for (int e = 0; e < kNumEndings; ++e) for (int k = 0; k < 4; ++k)
        {
            const int block = std::array<int, 6> { 1, 32, 57, 128, 512, 2048 }[(size_t) ((e + k * 5) % 6)], snd = std::array<int, 4> { sSpell, sEngine, sCharge, sVoice }[(size_t) k];
            const St s = makeSound (snd, sr); Host h (sr, 9); h.p[pEnding] = (float) e; const int cut = (20000 + r.below (60000)) / block * block; const int lat = h.d.getLatencySamples();
            h.run (s, 0, cut + 60000, block, [&] (int i) { h.p[pCancel] = i >= cut; });
            renderCancel (v, s.L.data(), s.R.data(), (int) s.L.size(), cut, sr, h.p.data(), 9, 0, false, eL, eR);
            auto jump = [&] (int a, int b) { double w = 0; for (int i = a; i < b; ++i) w = std::max (w, (double) std::abs (h.L[(size_t) (cut + lat + i)] - h.L[(size_t) (cut + lat + i - 1)])); return w; };
            const int m = std::min ((int) eL.size(), 60000 - lat); worst = std::max ({ worst, diff (h.L, cut + lat, eL, 0, m), diff (h.R, cut + lat, eR, 0, m) }); step = std::max (step, jump (-2, 240) / jump (-1440, -2)); ++n;
        }
        printf ("live against file: %d cuts, largest difference %.2g, largest jump at the cut %.2f of the sound's own\n", n, worst, step); CHECK (worst < 1e-6, "live differs"); CHECK (step < 1.8, "live step");
    }
    {   // MIDI between two samples of a block; the way back
        const St s = makeSound (sTone, sr, 4.0);
        for (int mode = 0; mode < 3; ++mode)
        {
            St x = s; if (mode == raNextSound) for (int i = 90000; i < 110000; ++i) x.L[(size_t) i] = x.R[(size_t) i] = 0;
            Host h (sr); h.p[pRearm] = (float) mode; h.p[pLength] = 0.4f; h.p[pSpace] = 0; h.p[pReturn] = 5; h.p[pEnding] = eDrop; h.p[pScatter] = 0;
            int back = -1; for (int i = 0; i < 180000; ++i) { if (i % 64 == 0) h.d.setParams (h.p.data()); if (i == 50013) h.d.midiEvent (1, 1, 60, 90); if (i == 80007) h.d.midiEvent (2, 1, 60, 0); double o[8]; h.d.process (x.L[(size_t) i], x.R[(size_t) i], o); h.L.push_back ((float) o[0]); Dsp::View vw; h.d.fillView (vw); if (i > 50014 && back < 0 && ! vw.cancelled) back = i; }
            double jump = 0; for (int i = 49000; i < 130000; ++i) if (std::abs (i - 110072) > 80 && std::abs (i - 90072) > 80) jump = std::max (jump, (double) std::abs (h.L[(size_t) i + 1] - h.L[(size_t) i]));
            printf ("%-18s cut at 50013 (step %.2f), back at %d, silent in between %.5f, largest jump %.4f (the tone's own is 0.0173)\n", kRearmNames[mode], stepAt (h.L, 50013 + 72, sr), back, mode == 0 ? rms (h.L, 73000, 80000) : mode == 1 ? rms (h.L, 73000, 109000) : 0.0, jump);
            CHECK (std::abs (back - (mode == 0 ? 80007 : mode == 1 ? 110000 : 50013 + 19200)) < 40, "back at %d", back); CHECK (stepAt (h.L, 50013 + 72, sr) < 2.5, "midi step"); CHECK (rms (h.L, 140000, 170000) > 0.2, "not back");
        }
    }
    {   // the audition is the file; stopping it does not click
        const St s = makeSound (sSpell, sr); Host h (sr, 4); loadSound (h.d, s); St q = s; std::fill (q.L.begin(), q.L.end(), 0.f); std::fill (q.R.begin(), q.R.end(), 0.f);
        const int cut = 57600, lat = h.d.getLatencySamples(); h.d.event (evAudition, 0.6f, -1, 0); h.run (q, 0, 120000, 480, [] (int) {});
        renderCancel (v, s.L.data(), s.R.data(), (int) s.L.size(), cut, sr, h.p.data(), 4, 0, true, eL, eR); const double e = diff (h.L, lat, eL, 0, (int) eL.size()); printf ("audition against file: %.2g\n", e); CHECK (e < 1e-6, "audition");
        Dsp::View vw; h.d.fillView (vw); CHECK (! vw.playing && ! vw.playEnding, "audition goes on");
        Host g (sr, 4); loadSound (g.d, makeSound (sTone, sr)); g.d.event (evAudition, 0.9f, -1, 0); g.run (q, 0, 60000, 480, [&] (int i) { if (i == 24000) g.d.command (cmdStop); if (i == 48000) g.d.event (evAudition, 0.5f, 0.3f, 0); });
        double jump = 0; for (int i = 1; i < 60000; ++i) jump = std::max (jump, (double) std::abs (g.L[(size_t) i] - g.L[(size_t) i - 1])); printf ("stopping it: largest jump %.4f (own 0.0173)\n", jump); CHECK (jump < 0.025, "stop clicks");
    }
    {   // ARM keeps the stereo sound
        St s = makeSound (sTone, sr, 1.0); s.L.insert (s.L.begin(), 24000, 0.f); s.R.insert (s.R.begin(), 24000, 0.f); s.L.resize (120000); s.R.resize (120000);
        Host h (sr); h.d.command (cmdArm); h.run (s, 0, 120000, 256, [] (int) {}); Dsp::View vw; h.d.fillView (vw); const int n = h.d.soundLength();
        const double l = rms (Buf (h.d.memAudio().begin(), h.d.memAudio().begin() + n), 2000, 40000), rr = rms (Buf (h.d.memAudio().begin() + h.d.memSlotCap(), h.d.memAudio().begin() + h.d.memSlotCap() + n), 2000, 40000);
        printf ("armed: %d take, %.2f s, left %.3f right %.3f\n", vw.captures, n / sr, l, rr); CHECK (vw.captures == 1 && ! vw.armed && std::abs (n / sr - 1.06) < 0.06 && std::abs (l / rr - 1.5) < 0.02, "capture");
    }
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {   // random settings, moving, with cancels: finite, under the ceiling
        Host h (fs); const St s = makeSound (sSpell, fs, 3.0); sk::Rng r; r.seed (99); double top = 0; bool ok = true;
        for (int k = 0; k < 5; ++k)
        {
            h.L.clear(); h.R.clear();
            h.run (s, 0, (int) (3 * fs), 200, [&] (int) { if (r.chance (0.2)) { const int i = r.below (kNumParams); h.p[(size_t) i] = (float) r.range (kParams[i].lo, kParams[i].hi); } h.p[pCeiling] = -0.3f; h.p[pMidi] = 1; if (r.chance (0.03)) h.d.command (cmdCancel); if (r.chance (0.05)) h.d.midiEvent (r.chance (0.5) ? 1 : 2, 1, 60, 100); });
            for (float x : h.L) { ok = ok && std::isfinite (x); top = std::max (top, (double) std::abs (x)); }
        }
        printf ("%.0f Hz, random settings: %s, top %.3f\n", fs, ok ? "finite" : "NOT FINITE", top); CHECK (ok && top < 0.967, "random");
        // the cost: average with an ending always sounding, and the block of the cut
        for (int block : { 64, 128, 512 })
        {
            double worst = 0, all = 0; const char* who = ""; for (int e = 0; e < kNumEndings; ++e)
            {
                Host c (fs); c.p[pEnding] = (float) e; c.p[pGrab] = 400; c.p[pLength] = 2; c.p[pScatter] = 60; double best = 1e9;
                for (int rep = 0; rep < 3; ++rep) { c.worstBlock = 0; const double t0 = cpu(); c.run (s, 0, (int) (2.6 * fs), block, [&] (int i) { c.p[pCancel] = i > (int) (0.6 * fs); }); all += (cpu() - t0); best = std::min (best, c.worstBlock); }
                if (best > worst) { worst = best; who = kEndingNames[e]; }
            }
            printf ("  blocks of %d: average %.1f %% of a core, the heaviest block (the cut, Grab 400) %.0f %% (%s)\n", block, 100 * all / (3 * kNumEndings * 2.6), 100 * worst, who); CHECK (worst < 1.0 || (fs > 90000 && block < 128), "the cut overruns a block of %d", block);
        }
    }
    printf ("%s\n", fails ? "FAILED" : "ok"); return fails != 0;
}
