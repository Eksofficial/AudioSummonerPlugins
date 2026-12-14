// Renders reference_script.txt through the C++ port (GurdyEngine.h) and writes interleaved float32 stereo, to be
// compared with ref_render.js, which plays the same events through the prototype. Run by reference.sh.
// The engine runs with proto on: the prototype's behaviour, without the plugin's fixes (docs/GURDY.md).
// g++ -std=c++17 -O2 -I plugins/instruments/Gurdy/Source plugins/instruments/Gurdy/tests/reference_render.cpp
#include "GurdyEngine.h"
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

int main (int argc, char** argv)
{
    if (argc < 5) { std::fprintf (stderr, "usage: render <script> <sampleRate> <seed> <out.f32>\n"); return 1; }
    const double sr = std::atof (argv[2]);
    gdy::Engine e; e.proto = true; e.rng.seed ((std::uint32_t) std::strtoul (argv[3], nullptr, 10)); e.prepare (sr);
    struct Ev { long blk; std::vector<std::string> w; };
    std::vector<Ev> ev;
    std::ifstream in (argv[1]); std::string line;
    while (std::getline (in, line))
    {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream ss (line); long s48; ss >> s48; Ev x; x.blk = (long) std::floor ((double) (s48 / 32) * sr / 48000.0 + 0.5);
        std::string t; while (ss >> t) x.w.push_back (t); ev.push_back (x);
    }
    auto num = [] (const std::string& s) { return std::atof (s.c_str()); };
    auto apply = [&] (const std::vector<std::string>& w)
    {
        const std::string& c = w[0];
        if (c == "on") e.noteOn ((int) num (w[1]), (int) num (w[2]), num (w[3]));
        else if (c == "off") e.noteOff ((int) num (w[1]));
        else if (c == "drum") e.drum ((int) num (w[1]), num (w[2]));
        else if (c == "inst") e.inst = (int) num (w[1]);
        else if (c == "macro") e.macros[(int) num (w[1])][(int) num (w[2])] = num (w[3]);
        else if (c == "p")
        {
            auto& p = e.p; const double v = num (w[2]); const std::string& k = w[1];
            if (k == "bpm") p.bpm = v; else if (k == "swing") p.swing = v; else if (k == "rv") p.rv = v; else if (k == "size") p.size = v;
            else if (k == "ec") p.ec = v; else if (k == "fb") p.fb = v; else if (k == "cons") p.cons = v; else if (k == "drive") p.drive = v;
            else if (k == "kpitch") p.kpitch = v; else if (k == "kdec") p.kdec = v; else if (k == "klvl") p.klvl = v; else if (k == "vol") p.vol = v;
            else if (k == "drone") p.drone = v; else if (k == "dlvl") p.dlvl = v;
        }
        else if (c == "scale") e.setScale ((int) num (w[1]), (int) num (w[2]), (int) num (w[3]));
        else if (c == "pat")
        {
            for (int r = 0; r < gdy::kKit; ++r) for (int s = 0; s < gdy::kSteps; ++s) e.pat().drums[r][s] = w[1 + r][s] == 'x' ? 1 : 0;
            std::istringstream ms (w[13]); std::string v; int s = 0; while (std::getline (ms, v, ',') && s < gdy::kSteps) e.pat().mel[s++] = (std::int8_t) std::atoi (v.c_str());
        }
        else if (c == "play") e.setPlaying (num (w[1]) != 0);
        else if (c == "punch") e.punch ((int) num (w[1]), num (w[2]) != 0);
        else if (c == "panic") e.panic();
    };
    const long blocks = (long) std::ceil (46 * sr / 32);
    std::vector<float> o ((size_t) blocks * 64);
    double L[32], R[32]; size_t k = 0;
    for (long b = 0; b < blocks; ++b)
    {
        while (k < ev.size() && ev[k].blk <= b) apply (ev[k++].w);
        e.block (L, R, 0, 32);
        for (int i = 0; i < 32; ++i) { o[(size_t) ((b * 32 + i) * 2)] = (float) L[i]; o[(size_t) ((b * 32 + i) * 2 + 1)] = (float) R[i]; }
    }
    std::FILE* f = std::fopen (argv[4], "wb"); std::fwrite (o.data(), sizeof (float), o.size(), f); std::fclose (f);
    return 0;
}
