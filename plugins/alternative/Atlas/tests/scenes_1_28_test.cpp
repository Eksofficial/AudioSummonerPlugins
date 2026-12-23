// The scenes added in 1.28.0: each one's own setting must be heard, against the same scene with that setting at its default. Synthetic noise only.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Atlas/Source plugins/alternative/Atlas/tests/scenes_1_28_test.cpp
#include "audit_common.h"
#include <cstring>
static Scene scene (const char* n)
{
    Scene s; for (int i = 0; i < numParams(); ++i) s.p[(size_t) i] = params()[i].def;   // as a host opens it
    for (auto& p : presets()) if (! std::strcmp (p.name, n)) { s.apply (p.values); return s; }
    std::printf ("no scene %s\n", n); std::exit (1);
}
struct M { double lvl, tilt; };
static M meas (Scene s, double secs = 4.0, double a = 1.0, double b = 4.0, double* pk = nullptr)
{
    Dsp d; d.prepare (48000); const auto o = run (d, s, 48000, (long long) (secs * 48000), 2, noiseIn (0.2, secs, 48000, 11)); CHECK (finite (o), "not finite");
    double lo = 0, hi = 0; const size_t N = 8192;
    for (size_t i = (size_t) (a * 48000); i + N <= (size_t) (b * 48000); i += N) { auto p = spectrum (o, 0, i, N); for (size_t k = 0; k < p.size(); ++k) { const double f = k * 48000.0 / N; if (f >= 125 && f < 500) lo += p[k]; else if (f >= 2000 && f < 6000) hi += p[k]; } }
    if (pk) *pk = peakAbs (o); return { powDb (o, a, b), 10 * std::log10 ((hi + 1e-20) / (lo + 1e-20)) };
}
static void row (const char* w, M m) { std::printf ("  %-46s %6.1f dB, highs less lows %6.1f\n", w, m.lvl, m.tilt); }
int main()
{
    double pk;
    { auto s = scene ("Bank Vault"); const M a = meas (s, 4, 1, 4, &pk); auto t = s; t.set (pThick (1), 100); const M b = meas (t); t = s; t.set (pDoorMat (0), 2); const M c = meas (t); t = s; t.set (pPortal (0, qfOpen), 100); const M d = meas (t);
      row ("Bank Vault", a); row ("  walls 100 %", b); row ("  wooden door", c); row ("  door open", d); CHECK (a.lvl < c.lvl - 3 && a.lvl > -75 && d.lvl > a.lvl + 15, "vault"); CHECK (b.lvl >= a.lvl, "vault walls"); }
    { auto s = scene ("Thin Motel Wall"); const M a = meas (s); auto t = s; t.set (pThick (0), 100); t.set (pThick (1), 100); const M b = meas (t); row ("Thin Motel Wall", a); row ("  walls 100 %", b); CHECK (a.lvl > b.lvl + 3, "motel"); }
    { auto s = scene ("Behind the Curtain"); const M a = meas (s); auto t = s; t.set (pDoorMat (0), 2); const M b = meas (t); row ("Behind the Curtain", a); row ("  wooden door", b); CHECK (a.lvl > b.lvl + 3, "curtain"); }
    { auto s = scene ("Low Cover"); const M a = meas (s); auto t = s; t.set (pLisZ, 0.8f); const M b = meas (t); t = s; for (int o = 0; o < 3; ++o) t.set (pObjHeight (o), kFullHeight); const M c = meas (t);
      row ("Low Cover, standing", a); row ("  crouched", b); row ("  blocks to the ceiling", c); CHECK (a.tilt > b.tilt + 1.5 || a.lvl > b.lvl + 1.5, "cover crouch"); CHECK (a.lvl > c.lvl + 1 || a.tilt > c.tilt + 1.5, "cover height"); }
    { auto s = scene ("Round the Guard"); const M f = meas (s, 9, 0.1, 0.8), b = meas (s, 9, 7.0, 8.0); auto t = s; t.set (pAim (0, afFocus), 0); const M f0 = meas (t, 9, 0.1, 0.8), b0 = meas (t, 9, 7.0, 8.0);
      row ("Round the Guard, in front", f); row ("  behind", b); row ("  no Focus, in front", f0); row ("  no Focus, behind", b0); CHECK ((f.tilt - b.tilt) - (f0.tilt - b0.tilt) > 1.5, "guard"); }
    { auto s = scene ("Close Voice, Stone Room"); const M a = meas (s); auto t = s; t.set (pMix, 100); const M b = meas (t); row ("Close Voice, Stone Room", a); row ("  Mix 100", b); CHECK (std::abs (a.tilt - b.tilt) > 0.5 || std::abs (a.lvl - b.lvl) > 0.5, "mix"); }
    std::printf (fails ? "%d FAILED\n" : "all ok\n", fails); return fails;
}
