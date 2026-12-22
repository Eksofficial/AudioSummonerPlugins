// Materials, thickness, doors, objects and outdoors through the real engine (1.26.0). Synthetic noise only.
// Build: g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Atlas/Source -I plugins/alternative/Atlas/tests plugins/alternative/Atlas/tests/material_test.cpp
#include "audit_common.h"
using namespace sk::room;

static const char* const kM[kNumMaterials] = { "Stone", "Wood", "Plaster", "Tapestry", "Glass", "Flagstone", "Vaulted", "OpenAir", "Carpet", "Metal", "Earth", "Water" };
struct M { double lvl, tilt; };   // total level (dB), highs (2-6 kHz) less lows (125-500 Hz) in dB
static double gPeak = 0.0; static bool gFinite = true;

static Out render (Scene& sc, double secs = 2.5)
{
    static Dsp d; d.prepare (48000.0); d.reset();
    Out o = run (d, sc, 48000.0, (long long) (secs * 48000.0), 1, noiseIn (0.25, secs, 48000.0, 11));
    gFinite = gFinite && finite (o); gPeak = std::max (gPeak, peakAbs (o)); return o;
}
static M meas (Scene& sc)
{
    Out o = render (sc);
    double lo = 0, hi = 0; const size_t N = 8192;
    for (size_t a = 48000; a + N <= o.y.size(); a += N)
        for (int c = 0; c < 2; ++c)
        {
            auto p = spectrum (o, c, a, N);
            for (size_t k = 0; k < p.size(); ++k) { const double f = k * 48000.0 / N; if (f >= 125 && f < 500) lo += p[k]; else if (f >= 2000 && f < 6000) hi += p[k]; }
        }
    return { powDb (o, 1.0, 2.5), 10 * std::log10 ((hi + 1e-20) / (lo + 1e-20)) };
}
static Scene base (float ch, bool dryOnly)
{
    Scene s; s.noRooms(); s.set (pCharacter, ch); s.set (pAir, 0); s.set (pCeiling, 0); s.set (pRolloff, 1); s.set (pRefDist, 1); s.set (pEchoOn, 0); s.set (pOutdoor, 0);
    if (dryOnly) { s.set (pEarly, -36); s.set (pReverb, -36); }
    s.only (0); return s;
}
static void pr (const M& m) { std::printf (" %6.1f %6.1f |", m.lvl, m.tilt); }

int main()
{
    // (a) next room through a shared wall
    for (float ch : { 100.f, 0.f })
    {
        std::printf ("\n(a) through a shared wall, Character %.0f: level / highs-lows (dB); wall thickness 25, 100, 400 %%; last: full scene 100 %%\n", ch);
        for (int m = 0; m < kNumMaterials; ++m)
        {
            std::printf ("  %-9s", kM[m]);
            M r[3]; int i = 0;
            for (float th : { 25.f, 100.f, 400.f, 100.f })
            {
                Scene s = base (ch, i < 3);
                s.room (0, 0, 0, 8, 8, 3, m, MatWood, MatPlaster); s.room (1, 8, 0, 8, 8, 3, m, MatWood, MatPlaster);
                s.set (pThick (0), th); s.set (pThick (1), th); s.lis (4, 4); s.src (0, 12, 4);
                const M x = meas (s); pr (x); if (i < 3) r[i] = x; ++i;
            }
            std::printf ("\n");
            if (m != MatOpenAir) CHECK (r[0].lvl >= r[1].lvl - 0.5 && r[1].lvl >= r[2].lvl - 0.5, "%s: thicker is not quieter (%.1f %.1f %.1f)", kM[m], r[0].lvl, r[1].lvl, r[2].lvl);
        }
    }
    // (b) door
    for (float ch : { 100.f, 0.f })
    {
        std::printf ("\n(b) door in a plaster wall, source next room, Character %.0f, dry: closed | 1 %% | 5 %% | half | open; then full scene closed | open\n", ch);
        M open0 { 0, 0 };
        for (int dm = 0; dm <= kNumMaterials; ++dm)
        {
            std::printf ("  %-9s", dm == 0 ? "Plain" : kM[dm - 1]);
            M r[7]; int i = 0;
            for (float op : { 0.f, 1.f, 5.f, 50.f, 100.f, 0.f, 100.f })
            {
                Scene s = base (ch, i < 5);
                s.room (0, 0, 0, 8, 8, 3, MatPlaster, MatWood, MatPlaster); s.room (1, 8, 0, 8, 8, 3, MatPlaster, MatWood, MatPlaster);
                s.door (0, 8, 4, 1.2f, op); s.set (pDoorMat (0), (float) dm); s.lis (4, 4); s.src (0, 12, 4);
                r[i] = meas (s); pr (r[i]); ++i;
            }
            std::printf ("\n");
            if (dm == 0) open0 = r[4]; else CHECK (std::abs (r[4].lvl - open0.lvl) < 0.3 && std::abs (r[4].tilt - open0.tilt) < 0.5, "open door depends on material %s (%.2f vs %.2f)", kM[dm - 1], r[4].lvl, open0.lvl);
            CHECK (r[0].lvl <= r[3].lvl + 0.5 && r[3].lvl <= r[4].lvl + 0.5, "door %d: closed/half/open out of order (%.1f %.1f %.1f)", dm, r[0].lvl, r[3].lvl, r[4].lvl);
            CHECK (std::abs (r[1].lvl - r[0].lvl) < 3.0, "door %d: jumps %.1f dB from closed to 1 %% open", dm, r[1].lvl - r[0].lvl);
        }
    }
    // (c) object between source and listener
    for (float ch : { 100.f, 0.f })
    {
        std::printf ("\n(c) object between, Character %.0f: dry thin 0.2 m | 1.5 m | 4 m (3 m across); dry wall-to-wall 0.2 | 1.5; full 1.5 m\n", ch);
        for (int m = -1; m < kNumMaterials; ++m)
        {
            std::printf ("  %-9s", m < 0 ? "none" : kM[m]);
            M r[6]; int i = 0;
            const float wd[6] = { 0.2f, 1.5f, 4.f, 0.2f, 1.5f, 1.5f };
            for (; i < 6; ++i)
            {
                Scene s = base (ch, i < 5);
                s.room (0, 0, 0, 16, 10, 4, MatPlaster, MatWood, MatPlaster); s.lis (3, 5); s.src (0, 13, 5);
                if (m >= 0) { Vals v; const bool wall = i == 3 || i == 4; atl::object (v, 0, 8.f - wd[i] * 0.5f, wall ? 0.f : 3.5f, wd[i], wall ? 10.f : 3.f, m); s.apply (v); }
                r[i] = meas (s); pr (r[i]);
            }
            std::printf ("\n");
            if (m >= 0 && m != MatOpenAir) CHECK (r[3].lvl >= r[4].lvl - 0.5, "%s: thick wall-to-wall object louder than thin (%.1f %.1f)", kM[m], r[3].lvl, r[4].lvl);
        }
    }
    // (d) outdoors
    for (float ch : { 100.f, 0.f })
    {
        std::printf ("\n(d) outdoors, Character %.0f, full: source out/listener in: closed | open door ; listener out/source in: closed | open ; open-air ceiling, source out, no door\n", ch);
        for (int m = 0; m < kNumMaterials; ++m)
        {
            std::printf ("  %-9s", kM[m]);
            M r[5]; int i = 0;
            for (; i < 5; ++i)
            {
                Scene s = base (ch, false); s.set (pOutdoor, 1); s.set (pOutdoorLevel, 0);
                s.room (0, 0, 0, 8, 8, 3, MatPlaster, MatWood, i == 4 ? (int) MatOpenAir : (int) MatPlaster);
                if (i == 4) { s.set (pRoom (0, rfWall), (float) m); }
                else { s.door (0, 8, 4, 1.2f, (i & 1) ? 100.f : 0.f); s.set (pDoorMat (0), (float) m + 1); }
                if (i == 2 || i == 3) { s.lis (12, 4); s.src (0, 4, 4); } else { s.lis (4, 4); s.src (0, 12, 4); }
                r[i] = meas (s); pr (r[i]);
            }
            std::printf ("\n");
            CHECK (r[0].lvl <= r[1].lvl + 0.5, "%s door: closed louder than open, outside to in (%.1f %.1f)", kM[m], r[0].lvl, r[1].lvl);
            CHECK (r[2].lvl <= r[3].lvl + 0.5, "%s door: closed louder than open, inside to out (%.1f %.1f)", kM[m], r[2].lvl, r[3].lvl);
        }
    }
    // (e) repeats
    {
        Scene s = base (100, false); s.room (0, 0, 0, 8, 8, 3, MatStone, MatCarpet, MatWood); s.room (1, 8, 0, 8, 8, 3, MatMetal, MatWood, MatPlaster); s.door (0, 8, 4, 1.2f, 30); s.lis (4, 4); s.src (0, 12, 5); s.set (pCoupling, 100);
        auto fresh = [&s] { auto d = std::make_unique<Dsp>(); d->prepare (48000.0); return run (*d, s, 48000.0, 120000, 1, noiseIn (0.25, 2.5, 48000.0, 11)); };
        Out a = fresh(), b = fresh();
        bool same = a.y == b.y; CHECK (same, "two renders differ");
        std::printf ("\n(e) finite %s, peak %.2f, repeats %s\n", gFinite ? "yes" : "NO", gPeak, same ? "yes" : "NO");
        CHECK (gFinite, "not finite"); CHECK (gPeak < 2.0, "peak %.2f", gPeak);
    }
    std::printf (fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails ? 1 : 0;
}
