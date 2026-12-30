// CPU with the factory presets: 1, 4 and 16 notes held together, in per cent of one core, at the preset's own number of voices and live quality.
// Then the heaviest ones again with 16 notes and the CPU limit working, as in a host. Alone on a quiet machine; the numbers are for that machine.
//   g++ -std=c++17 -O2 -pthread -I ../../../Common/Source/SummonerKit -I Source -I ../../../retired/Ashes/Source -I ../../../retired/Gurdy/Source -I ../Forged/Source tests/cpu_test.cpp
//   ./cpu_test [part of parts]     for example 0 3, 1 3 and 2 3 at the same time
#include "../Source/CabalPresets.h"
#include "../Source/CabalVary.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <string>
#include <vector>
using namespace cnc;
static double cpuNow() { timespec t; clock_gettime (CLOCK_THREAD_CPUTIME_ID, &t); return (double) t.tv_sec + 1e-9 * (double) t.tv_nsec; }
static vary::Sound soundOf (const factory::Preset& p) { auto s = vary::plain(); for (int i = 0; i < kNumParams; ++i) s.host[(size_t) i] = p.host[(size_t) i]; s.st = p.st; return s; }
static double load (vary::Renderer& r, const vary::Sound& s, int notes, bool limited)
{
    static const int at[16] = { 0, 7, 12, 16, 19, 24, 3, 10, -5, -12, 14, 21, 5, 26, -7, 28 }; std::vector<int> k; for (int i = 0; i < notes; ++i) k.push_back (57 + at[i]); vary::Setup u; vary::Clip c;
    r.d.loadSays = limited ? -1.0f : 0.0f; const double hold = limited ? 3 : 1.2; auto sc = vary::Score::notes (k, hold, 100, 0); const double t = cpuNow(); r.render (s, sc, u, c); const double d = cpuNow() - t; r.d.loadSays = 0; return 100 * d / std::max (0.1, c.seconds());
}
int main (int argc, char** argv)
{
    const int part = argc > 2 ? std::atoi (argv[1]) : 0, parts = argc > 2 ? std::atoi (argv[2]) : 1; struct Row { std::string name; double one, four, all, eased; int voices; }; std::vector<Row> rows; vary::Renderer r; std::vector<factory::Preset> list; for (int i = part; i < factory::count(); i += parts) list.push_back (*factory::read (i));
    for (size_t i = 0; i < list.size(); ++i) { const auto s = soundOf (list[i]); rows.push_back ({ list[i].name, load (r, s, 1, false), load (r, s, 4, false), load (r, s, 16, false), 0, (int) std::lround (s.st.get (glob (uVoices))) }); }
    std::sort (rows.begin(), rows.end(), [] (const Row& a, const Row& b) { return a.all > b.all; }); for (size_t i = 0; i < rows.size(); ++i) if (i < 4) for (const auto& p : list) if (p.name == rows[i].name) rows[i].eased = load (r, soundOf (p), 16, true);
    for (const auto& q : rows) std::printf ("%6.1f %6.1f %6.1f %6.1f  %2d  %s\n", q.one, q.four, q.all, q.eased, q.voices, q.name.c_str());
}
