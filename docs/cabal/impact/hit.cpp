// One hit of an instrument's preset, as raw interleaved stereo float at 48 kHz. Built once per instrument: -DDEADFALL, -DCALTROP, ...
//   hit list | hit <preset> <key> <out.f32> [stones]
#include <cstdio>
#include <cstdlib>
#include <cstring>
#if defined DEADFALL
  #include "DeadfallRender.h"
  using namespace dfl;
  #define KEY(j,k) j.note = k
#elif defined CALTROP
  #include "CaltropRender.h"
  using namespace clt;
  #define KEY(j,k) j.pad = k
#elif defined SPRINGALD
  #include "SpringaldRender.h"
  using namespace spr;
  #define KEY(j,k) j.note = k
#elif defined TESTUDO
  #include "TestudoRender.h"
  using namespace tst;
  #define KEY(j,k) j.shield = k
#else
  #include "PalisadeRender.h"
  using namespace pal;
  #define KEY(j,k) j.stake = k
#endif
int main (int argc, char** argv)
{
    const auto& ps = presets();
    if (argc < 4) { for (size_t i = 0; i < ps.size(); ++i) std::printf ("%zu\t%s\n", i, ps[i].name); return 0; }
    const int i = std::atoi (argv[1]);
    render::Job j; j.params = sk::presetValues (ps[(size_t) i], kParams, (int) (sizeof kParams / sizeof kParams[0])); j.maxSec = 6.0;
    KEY (j, std::atoi (argv[2]));
#if ! defined DEADFALL && ! defined CALTROP && ! defined SPRINGALD && ! defined TESTUDO
    j.stones = argc > 4;
#endif
    const auto a = render::take (j, 0);
    FILE* f = std::fopen (argv[3], "wb"); if (! f) return 1; std::fwrite (a.data(), 4, a.size(), f); std::fclose (f);
}
