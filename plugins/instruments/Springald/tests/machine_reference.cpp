// Plays the cases reference_render.js made through SpringaldMachine.h and compares them sample by sample.
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include "SpringaldParams.h"

int main (int argc, char** argv)
{
    const std::string dir = argc > 1 ? argv[1] : "."; std::ifstream in (dir + "/cases.txt"); std::string line; int n = 0, bad = 0;
    while (std::getline (in, line))
    {
        std::istringstream s (line); spr::Pars p; std::string name;
        s >> p.kind >> p.chord >> p.lands >> p.filter >> p.draw >> p.spot >> p.buzz >> p.twist >> p.range >> p.bright >> p.bite >> p.swoop >> p.drive >> p.yard >> p.yardT >> p.drift >> p.glide >> p.knock >> p.wide >> p.sub >> p.vary >> p.hit >> p.bend >> name;
        const size_t N = 192000; std::ifstream f (dir + "/" + std::to_string (n) + ".f64", std::ios::binary), e (dir + "/" + std::to_string (n) + ".ev"); std::vector<double> ref (2 * N); f.read ((char*) ref.data(), (long) (ref.size() * 8));
        long at = -1; int note = 0; double vel = 0; auto next = [&] { if (! (e >> at >> note >> vel)) at = -1; }; next();
        spr::Machine m; m.prepare (48000.0); double err = 0, sig = 0, own = 0, pk = 0, y[4]; long first = -1; std::uint32_t count = 0;
        for (size_t i = 0; i < N; ++i)
        {
            while (at == (long) i) { if (note < 0) m.release(); else m.shoot (p, note, vel, spr::seedOf (5, count++)); next(); }
            double l, r; m.process (p, l, r, y); l += y[0]; r += y[1]; m.nEv = 0;
            for (const double d : { l - ref[2 * i], r - ref[2 * i + 1] }) { err += d * d; pk = std::max (pk, std::abs (d)); if (first < 0 && std::abs (d) > 1.0e-3) first = (long) i; } own += l * l + r * r; sig += ref[2 * i] * ref[2 * i] + ref[2 * i + 1] * ref[2 * i + 1];
        }
        const double db = 10.0 * std::log10 ((err + 1e-30) / (sig + 1e-30)); const double level = 10.0 * std::log10 ((own + 1e-30) / (sig + 1e-30));
        // (a string that buzzes is chaotic: a change in the last digit grows until the two waves part, in the preview's engine too. There the start and the level have to agree)
        const bool wild = p.kind < 2 && (p.buzz > 0 || p.twist > 0), ok = wild ? first > 400 && std::abs (level) < 1.0 : db < -60.0; if (! ok) ++bad;
        std::printf ("%-20s %s  difference %7.1f dB  largest %.2e  first over 0.001 at %ld  level %+.2f dB\n", name.c_str(), ok ? "ok  " : "LOOK", db, pk, first, level); ++n;
    }
    std::printf ("%d cases, %d to look at\n", n, bad); return bad || n == 0 ? 1 : 0;
}
