// Plays the cases reference_render.js made through DeadfallMachine.h and compares them sample by sample.
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include "DeadfallMachine.h"

int main (int argc, char** argv)
{
    const std::string dir = argc > 1 ? argv[1] : ".";
    std::ifstream in (dir + "/cases.txt"); std::string line; int n = 0, bad = 0;
    while (std::getline (in, line))
    {
        std::istringstream s (line); dfl::Pars p; double note, fall; std::string name;
        s >> note >> p.decay >> p.drop >> p.settle >> p.stiff >> p.hard >> p.heft >> p.click >> p.frame >> p.rubble >> p.twang >> p.growl >> p.hold >> p.drive >> p.floorAt >> p.beat
          >> p.growlKind >> p.stack >> p.body >> p.ground >> p.fallKind >> fall >> name;
        p.fall = fall > 0.5;
        std::ifstream f (dir + "/" + std::to_string (n) + ".f64", std::ios::binary);
        std::vector<double> ref (115200); f.read ((char*) ref.data(), (long) (ref.size() * 8));
        dfl::Machine m; m.prepare (48000.0); m.strike (p, 440.0 * std::pow (2.0, (note - 69.0) / 12.0), 0.9, 1);
        double err = 0.0, sig = 0.0, pk = 0.0; int first = -1;
        for (size_t i = 0; i < ref.size(); ++i)
        {
            if (i == 72000) m.release();
            const double y = m.process (p).mid, e = y - ref[i];
            err += e * e; sig += ref[i] * ref[i]; pk = std::max (pk, std::abs (e));
            if (first < 0 && std::abs (e) > 1.0e-3) first = (int) i;
        }
        const double db = 10.0 * std::log10 ((err + 1e-30) / (sig + 1e-30));
        const bool ok = db < (p.fall ? -35.0 : -100.0);   // (the plugin stops pressing a weight that has landed; the preview never did: a slow push far under 18 Hz)
        if (! ok) ++bad;
        std::printf ("%-16s %s  difference %7.1f dB  largest %.2e  first over 0.001 at %d\n", name.c_str(), ok ? "ok  " : "LOOK", db, pk, first); ++n;
    }
    std::printf ("%d cases, %d to look at\n", n, bad);
    return bad ? 1 : 0;
}
