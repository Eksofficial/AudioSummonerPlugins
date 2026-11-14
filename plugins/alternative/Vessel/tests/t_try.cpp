// Try one parameter set: t_try amount=-40 splash=70 ...  (names are the kParams ids). Prints the per-signal metrics.
#include "vsl_audit.h"
#include <cstring>
#include <cstdlib>
using namespace vslaudit;
int main (int argc, char** argv)
{
    std::vector<float> p ((size_t) kNumParams); for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def;
    for (int a = 1; a < argc; ++a) { char* e = strchr (argv[a], '='); if (! e) continue; *e = 0; bool ok = false; for (int i = 0; i < kNumParams; ++i) if (! strcmp (kParams[i].id, argv[a])) { p[(size_t) i] = (float) atof (e + 1); ok = true; } if (! ok) printf ("unknown %s\n", argv[a]); }
    const Feat f = render (p);
    for (int s = 0; s < kSig; ++s)
    {
        printf ("%-6s loud %+5.1f peak %+5.1f crest %+5.1f range %+5.1f tr %+5.1f tl %+5.1f | shape:", kSigName[s], f.loud[s], f.peakDb[s], f.crest[s], f.range[s], f.tr[s], f.tl[s]);
        for (int b = 0; b < kBands; ++b) printf (" %+.0f", f.shape[s][b]); printf ("\n");
    }
    printf ("strength %.2f\n", strength (f));
}
