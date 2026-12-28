// What a cancel costs: every block of a run with a cut in it, timed. The same run is made again and again, each block's cost is the median of
// its times (this thread's own time), so what else the machine does falls away; the worst block of the run is what is reported.
// A machine that is slowed down as a whole still makes all of it dearer, so a case that comes out over the limit is measured again, at most twice; every try is printed.
#include "fsk_test.h"
#include <time.h>
static double cpu() { timespec t; clock_gettime (CLOCK_THREAD_CPUTIME_ID, &t); return t.tv_sec + 1e-9 * t.tv_nsec; }
int main()
{
    struct Case { double sr; int block, nch; bool look = false; };
    for (const Case k : { Case { 96000, 64, 2 }, Case { 96000, 64, 8 }, Case { 48000, 64, 2 }, Case { 48000, 64, 8 }, Case { 48000, 32, 2 }, Case { 96000, 64, 8, true } })
    {
        St in[4]; for (int i = 0; i < 4; ++i) in[i] = makeSound (std::array<int, 4> { sSpell, sEngine, sCharge, sVoice }[(size_t) i], k.sr, 1.2);
        const int cut = (int) (0.6 * k.sr) / k.block * k.block, from = cut - 8 * k.block, blocks = 8 + (int) (0.45 * k.sr) / k.block, reps = k.sr > 90000 ? 9 : 11;
        for (int attempt = 0; attempt < 3; ++attempt)
        {
        double worst = 0, after = 0, idle = 0, mean = 0; const char* who = "";
        for (int e = 0; e < kNumEndings; ++e)
        {
            auto d = std::make_unique<Dsp>(); d->prepare (k.sr); if (k.nch > 2) d->setLayoutMask (0xFF);
            auto p = defaults(); p[pEnding] = (float) e; p[pGrab] = 400; p[pLength] = 1.0f; p[pScatter] = 60; p[pTone] = 30; p[pLayer] = 50; if (k.look) { p[pWay] = wayBest; p[pLook] = 0; }
            std::vector<std::vector<double>> t ((size_t) blocks);
            for (int rep = 0; rep < reps; ++rep)
            {
                d->reset(); p[pCancel] = 0; d->setParams (p.data()); double x[8], o[8];
                auto one = [&] (int i) { const size_t q = (size_t) (i % (int) in[0].L.size()); for (int c = 0; c < k.nch; ++c) x[c] = c & 1 ? in[c / 2].R[q] : in[c / 2].L[q]; d->processMulti (x, k.nch, o); };
                for (int i = 0; i < from; ++i) one (i);
                for (int b = 0; b < blocks; ++b)
                {
                    const double t0 = cpu(); p[pCancel] = b >= 8; d->setParams (p.data());
                    for (int i = 0; i < k.block; ++i) one (from + b * k.block + i);
                    t[(size_t) b].push_back ((cpu() - t0) * k.sr / k.block);
                }
            }
            for (int b = 0; b < blocks; ++b)
            {
                auto& v = t[(size_t) b]; std::sort (v.begin(), v.end()); const double m = v[v.size() / 2];
                if (b < 8) idle = std::max (idle, m); else { mean += m / (blocks - 8) / kNumEndings; if ((k.look ? m > worst : b == 8 && m > worst)) { worst = m; who = kEndingNames[e]; } if (b > 8) after = std::max (after, m); }
            }
        }
        printf ("%.0f Hz, blocks of %d, %s: the block of the cut %.0f %% (%s), the worst after it %.0f %%, ending on average %.1f %%, just passing %.1f %%\n", k.sr, k.block, k.nch == 2 ? "stereo" : k.look ? "7.1, looking ahead" : "7.1", 100 * worst, who, 100 * after, 100 * mean, 100 * idle);
        if (k.block != 64 || std::max (worst, after) < 0.40) break;
        CHECK (attempt < 2, "over 40 %% of the block three times");
        }
    }
    printf ("%s\n", fails ? "FAILED" : "ok"); return fails != 0;
}
