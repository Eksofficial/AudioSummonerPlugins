// Plays the cases reference_render.js made through CaltropMachine.h and compares them sample by sample.
// Loose things bounce, so the last digit of a sine grows into another bounce after a while: each case is compared exactly for
// as long as the two agree, and by its loudness in five bands after that.
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include "CaltropMachine.h"

static void bands (const std::vector<double>& x, size_t a, size_t n, double* e)
{
    static const double fc[4] = { 300, 1200, 3500, 8000 }; double lp[4][2] {}; for (int i = 0; i < 5; ++i) e[i] = 0;
    for (size_t i = a; i < a + n; ++i) { double in = x[i]; for (int q = 0; q < 4; ++q) { const double k = 1 - std::exp (-clt::kTau * fc[q] / 48000); lp[q][0] += k * (in - lp[q][0]); lp[q][1] += k * (lp[q][0] - lp[q][1]); e[q] += lp[q][1] * lp[q][1]; in -= lp[q][1]; } e[4] += in * in; }
}
int main (int argc, char** argv)
{
    const std::string dir = argc > 1 ? argv[1] : "."; std::ifstream in (dir + "/cases.txt"); std::string line; int n = 0, bad = 0;
    while (std::getline (in, line))
    {
        std::istringstream s (line); clt::Pars p; int play; double tail, tailT; std::string name;
        s >> p.under >> p.loose >> p.roll >> p.tip >> p.spot >> p.tune >> p.bend >> p.ring >> p.amount >> p.gap >> p.smooth >> p.drive >> p.rate >> p.bpm >> p.wash >> p.noise >> p.shut >> p.low >> play >> tail >> tailT >> name;
        std::ifstream f (dir + "/" + std::to_string (n) + ".f64", std::ios::binary); std::vector<double> ref (96000), got (96000); f.read ((char*) ref.data(), (long) (ref.size() * 8));
        clt::Machine m; m.prepare (48000); m.setWidth (0); m.setPars (p); m.startLid (1.0); clt::Yard yd; yd.prepare (48000); yd.setLength (tailT); m.play (play, .9);
        size_t same = 0; bool on = true; double pk = 0;
        for (size_t i = 0; i < ref.size(); ++i)
        {
            if (i == 57600) m.release();
            double y = m.process().mid; if (tail > 0) { double o[4]; yd.process (y, o); y += o[0] * tail; } got[i] = y; pk = std::max (pk, std::abs (ref[i])); if (on && std::abs (y - ref[i]) > 1e-4) { on = false; same = i; }
        }
        if (on) same = ref.size();
        double a[5], b[5], worst = 0, tot = 0; bands (ref, 0, 96000, a); bands (got, 0, 96000, b); for (double q : a) tot += q; for (int i = 0; i < 5; ++i) if (a[i] > tot * 1e-3) worst = std::max (worst, std::abs (10 * std::log10 ((b[i] + 1e-12) / (a[i] + 1e-12))));
        const bool ok = (same > 480 && worst < 1.5) || worst < .5; if (! ok) ++bad;
        std::printf ("%-16s %s  the same for %6.1f ms, bands within %.2f dB, peak %.2f\n", name.c_str(), ok ? "ok  " : "LOOK", same / 48.0, worst, pk); ++n;
    }
    std::printf ("%d cases, %d to look at\n", n, bad); return bad ? 1 : 0;
}
