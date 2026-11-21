// Loot 2.2.0: Rarity Blend, Mythic and Flavour. g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/batch2/Loot/Source plugins/batch2/Loot/tests/t_rarity.cpp
// (synthetic: it shows the numbers move the right way and that the defaults are the 2.1.4 sound; not how the loot sounds)
// Compile with -DOLD and the 2.1.4 headers first on the include path to print the old checksum.
#include "LootDsp.h"
#include <cstdio>
using namespace lot;
static int fails = 0;
static void check (bool ok, const char* w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }
static const double SR = 48000.0;
struct R { std::vector<float> L, Rr; bool bad = false; double sum = 0; };
static R render (const std::vector<std::pair<int, float>>& set, double secs = 5.0)
{
    float p[kNumParams]; for (int i = 0; i < kNumParams; ++i) p[i] = kParams[i].def;
    p[pDry] = 0;
    for (auto& kv : set) p[kv.first] = kv.second;
    Dsp d; d.prepare (SR); d.setOutput (sk::OutMode::stereo, 0.0); d.setParams (p); d.regenerate (7); d.command (cmdPlay);
    R r; double o[8]; const int n = (int) (secs * SR); r.L.resize ((size_t) n); r.Rr.resize ((size_t) n);
    for (int i = 0; i < n; ++i) { d.process (0, 0, o); r.L[(size_t) i] = (float) o[0]; r.Rr[(size_t) i] = (float) o[1]; if (! std::isfinite (o[0]) || std::abs (o[0]) > 4) r.bad = true; r.sum += o[0] * 1.0000001 + o[1] * 0.9999999; }
    return r;
}
static double rms (const std::vector<float>& x, double a, double b) { double s = 0; int n = 0; for (int i = (int) (a * SR); i < (int) (b * SR) && i < (int) x.size(); ++i, ++n) s += (double) x[(size_t) i] * x[(size_t) i]; return std::sqrt (s / std::max (1, n)); }
static double tailEnd (const std::vector<float>& x) { for (int i = (int) x.size() - 1; i > 0; --i) if (std::abs (x[(size_t) i]) > 1e-3f) return i / SR; return 0.0; }
int main()
{
    const auto base = render ({});
    std::printf ("checksum %.9f\n", base.sum);
#ifndef OLD
    const auto e = render ({ { pRarity, 3 }, { pRarityBlend, 0 } }), eh = render ({ { pRarity, 3 }, { pRarityBlend, 49 } }), l = render ({ { pRarity, 4 } });
    const double te = tailEnd (e.L), teh = tailEnd (eh.L), tl = tailEnd (l.L);
    std::printf ("ring length: Epic %.2f s, Epic +49 %% %.2f s, Legendary %.2f s\n", te, teh, tl);
    check (teh > te + 0.02 || rms (eh.L, 0.0, 2.0) > rms (e.L, 0.0, 2.0) * 1.02, "Epic +49 % is bigger than Epic (the ring or the level grows smoothly)");
    const auto m = render ({ { pRarity, 5 } });
    std::printf ("Legendary: ring %.2f s, level %.1f dB; Mythic: ring %.2f s, level %.1f dB\n", tl, 20 * std::log10 (rms (l.L, 0, 3)), tailEnd (m.L), 20 * std::log10 (rms (m.L, 0, 3)));
    check (tailEnd (m.L) > tl + 0.1 || rms (m.L, 0, 3) > rms (l.L, 0, 3) * 1.05, "Mythic rings longer or hits harder than Legendary");
    check (! m.bad && ! eh.bad, "no NaN");
    const auto pure = render ({ { pFlavour, 0 }, { pFlavourAmt, 100 } });
    check (pure.sum == base.sum, "Flavour Pure is bit for bit the unflavoured sound");
    auto hf = [&] (const R& r) { double a = 0, b = 1e-12; for (size_t i = 1; i < r.L.size(); ++i) { const double d = r.L[i] - r.L[i - 1]; a += d * d; b += (double) r.L[i] * r.L[i]; } return a / b; };
    const auto cur = render ({ { pFlavour, 1 }, { pFlavourAmt, 100 } }), cor = render ({ { pFlavour, 2 }, { pFlavourAmt, 100 } }), div = render ({ { pFlavour, 3 }, { pFlavourAmt, 100 } }), anc = render ({ { pFlavour, 4 }, { pFlavourAmt, 100 } });
    std::printf ("brightness (sample-to-sample change): pure %.3f, cursed %.3f, corrupted %.3f, divine %.3f, ancient %.3f\n", hf (pure), hf (cur), hf (cor), hf (div), hf (anc));
    check (hf (cur) < hf (pure) * 0.8, "Cursed is darker");
    check (hf (anc) < hf (pure) * 0.8, "Ancient is duller");
    check (hf (div) > hf (pure) * 1.05, "Divine is airier");
    double dc = 0; for (size_t i = 0; i < cor.L.size(); ++i) dc += std::abs (cor.L[i] - pure.L[i]);
    check (dc > 1.0, "Corrupted changes the sound");
    check (! cur.bad && ! cor.bad && ! div.bad && ! anc.bad, "no NaN");
    bool bad = false; for (const auto& pr : presets()) { std::vector<std::pair<int, float>> s (pr.values.begin(), pr.values.end()); bad = bad || render (s, 3.0).bad; }
    check (! bad, "every preset renders clean");
#endif
    std::printf (fails ? "FAILED %d\n" : "ALL OK\n", fails);
    return fails ? 1 : 0;
}
