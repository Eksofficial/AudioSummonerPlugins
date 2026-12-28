// Atlas 1.21.0 tests: Coupling, Tail Position, Routes (synthetic signals only: nothing here was heard).
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Atlas/Source plugins/alternative/Atlas/tests/atlas_rooms2.cpp -o atlas_rooms2
//   (add -fsanitize=address,undefined -g for the fuzz run; "quick" as the first argument skips the sample-rate sweep and the 60 s stability run)
#include "audit_common.h"
#include <cstring>

static const double SR = 48000.0;
static bool quick = false;

// ---- helpers ------------------------------------------------------------------------------------------------------------------------
static uint64_t fnv (const std::vector<float>& v) { uint64_t h = 0xcbf29ce484222325ull; const unsigned char* p = (const unsigned char*) v.data(); for (size_t i = 0; i < v.size() * 4; ++i) { h ^= p[i]; h *= 0x100000001b3ull; } return h; }

// the same render as tests/atlas_dump.cpp (stereo, 8 noise channels, 3 s): the numbers below are the recorded renders of these scenes
static std::vector<float> renderScene (size_t k, double secs)
{
    const auto& P = presets();
    std::vector<float> p ((size_t) numParams());
    for (int i = 0; i < numParams(); ++i) p[(size_t) i] = (i == pCoupling || i == pCharacter || (i >= pDoorMatBase && i < pObjHeightBase) ? 0.f : params()[i].def);   // (these checks were written with Coupling off)
    for (auto& kv : P[k].values) p[(size_t) kv.first] = kv.second;
    Dsp d; d.prepare (SR); d.setOutput (sk::OutMode::stereo, 0.0); d.setParams (p.data());
    std::mt19937 rng (11 + (unsigned) k); std::uniform_real_distribution<double> u (-1, 1);
    const long long n = (long long) (secs * SR);
    std::vector<float> o; o.reserve ((size_t) n * 8);
    double in[8], out[8];
    for (long long i = 0; i < n; ++i)
    {
        if (i % 256 == 0) d.setParams (p.data());
        const double env = std::fmod ((double) i / SR, 1.0) < 0.5 ? 1.0 : 0.15;
        for (int c = 0; c < 8; ++c) in[c] = 0.2 * env * u (rng);
        d.processMulti (in, 8, out);
        for (int c = 0; c < 8; ++c) o.push_back ((float) out[c]);
    }
    return o;
}

// Schroeder backward integral of the energy of the sum of the first two channels, in dB re the total, sampled every sample from 'from'
static std::vector<double> edc (const Out& o, size_t from, int chans = 2)
{
    std::vector<double> e (o.y.size() - from), s (o.y.size() - from);
    for (size_t i = from; i < o.y.size(); ++i) { double x = 0; for (int c = 0; c < chans; ++c) x += o.y[i][(size_t) c] * o.y[i][(size_t) c]; e[i - from] = x; }
    double acc = 0; for (size_t i = e.size(); i-- > 0;) { acc += e[i]; s[i] = acc; }
    const double tot = s[0]; for (auto& v : s) v = 10 * std::log10 (v / tot + 1e-30);
    return s;
}
// time (s) the EDC takes to fall from a dB to b dB (-1 when it never gets there)
static double tFall (const std::vector<double>& s, double a, double b, double sr)
{
    size_t ia = 0, ib = 0; bool fa = false, fb = false;
    for (size_t i = 0; i < s.size(); ++i) { if (! fa && s[i] <= a) { ia = i; fa = true; } if (! fb && s[i] <= b) { ib = i; fb = true; break; } }
    return fa && fb ? (double) (ib - ia) / sr : -1.0;
}
static double slopeRT (const std::vector<double>& s, double a, double b, double sr) { const double t = tFall (s, a, b, sr); return t > 0 ? t * 60.0 / std::abs (b - a) : -1.0; }   // T60 from the slope between a and b dB
static double winDb (const Out& o, int ch, double a, double b) { return rmsDb (o, ch, a, b); }

// a dead closet next to a big stone hall, one open door between them
static void closetAndHall (Scene& sc)
{
    sc.noRooms(); sc.set (pKeepLevel, 0); sc.set (pAir, 1); sc.set (pEarlyOrder, 1);
    sc.room (0, 0, 0, 5, 4, 2.6f, sk::room::MatTapestry, sk::room::MatCarpet, sk::room::MatTapestry);
    sc.room (1, 5, -8, 30, 20, 12, sk::room::MatStone, sk::room::MatFlagstone, sk::room::MatVaultedStone);
    sc.door (0, 5.f, 2.f, 1.8f, 100.f);
    sc.set (pRefDist, 1); sc.set (pCeiling, 0); sc.set (pOutput, -12);
}

int main (int argc, char** argv)
{
    quick = argc > 1 && std::strcmp (argv[1], "quick") == 0;
    const bool explore = argc > 1 && std::strcmp (argv[1], "explore") == 0;
    (void) explore;

    // ---- 0. reference renders: scenes with nothing in the way are still 1.20.1's; 1, 7, 20, 33 and 45 were re-recorded at 1.26.0 (walls and objects filter anew), 33 and 45 again at 1.29.0 (the outdoor air) ----------------------------------------------------------------------------------
    {
        const size_t ks[] = { 0, 1, 3, 4, 7, 12, 20, 33, 45 };
        const uint64_t want[] = { 0xb127e9ba89bb484dull, 0x473f007632916664ull, 0x996f2aa5f285f562ull, 0x43598bc8f94c4533ull, 0xf5254d84470fa71bull, 0x8336f0810bef5e64ull, 0x6c3b1a77d22cb56bull, 0x51ae4d61724b8976ull, 0x37229077f810a6d6ull };
        int same = 0;
        for (size_t i = 0; i < 9; ++i) { const bool ok = fnv (renderScene (ks[i], 3.0)) == want[i]; same += ok; CHECK (ok, "scene %zu (%s) no longer renders as recorded", ks[i], presets()[ks[i]].name); if (! ok) std::printf ("   now 0x%llxull\n", (unsigned long long) fnv (renderScene (ks[i], 3.0))); }
        std::printf ("0. defaults: %d of 9 scenes are bit for bit what is recorded (Coupling 0, Tail Position 0, Routes 1)\n", same);
        CHECK (params()[pCoupling].def == 100.f && params()[pTailPos].def == 0.f && params()[pRoutes].def == 1.f, "Coupling is on by default (1.25.0), Tail Position and Routes off");
        CHECK (pTailPos == pCoupling + 1 && pRoutes == pCoupling + 2 && pCharacter == pCoupling + 3, "the parameters keep their places");
    }

    // ---- 1. Coupling ------------------------------------------------------------------------------------------------------------------------
    {
        // (a) a dead closet beside a live hall: source and listener in the closet, an impulse. Coupling 0: the closet decays by itself (one slope, nothing after it);
        // Coupling 100: the hall is excited through the open door and gives it back: a second, slower slope with the hall's own rate
        auto ir = [&] (float coupling, double secs, int hall = 1, float srcX = 1.5f, float srcY = 1.5f, float lisX = 3.5f, float lisY = 2.f)
        {
            Scene sc; closetAndHall (sc); sc.set (pCoupling, coupling);
            if (! hall) sc.set (pRoom (1, rfOn), 0);
            sc.only (0); sc.src (0, srcX, srcY, 1.4f); sc.lis (lisX, lisY);
            Dsp d; d.prepare (SR);
            return run (d, sc, SR, (long long) (secs * SR), 1, impulseIn (2000), sk::OutMode::stereo);
        };
        const double T = 14.0;
        const Out o0 = ir (0, T), o1 = ir (100, T), o50 = ir (50, T);
        CHECK (finite (o0) && finite (o1) && finite (o50), "finite");
        Scene sh; sh.noRooms(); sh.set (pKeepLevel, 0); sh.room (0, 5, -8, 30, 20, 12, sk::room::MatStone, sk::room::MatFlagstone, sk::room::MatVaultedStone); sh.set (pRefDist, 1); sh.set (pCeiling, 0); sh.set (pOutput, -12);
        sh.only (0); sh.src (0, 12.f, 2.f, 1.5f); sh.lis (16.f, 3.f);
        Dsp dh; dh.prepare (SR); const Out ohall = run (dh, sh, SR, (long long) (T * SR), 1, impulseIn (2000), sk::OutMode::stereo);
        const double rtHall = slopeRT (edc (ohall, 2000), -10, -40, SR);
        const auto e0 = edc (o0, 2000), e1 = edc (o1, 2000), e50 = edc (o50, 2000);
        const double early0 = slopeRT (e0, -3, -15, SR), early1 = slopeRT (e1, -3, -15, SR), late1 = slopeRT (e1, -30, -40, SR), late50 = slopeRT (e50, -34, -44, SR);
        std::printf ("1a. Coupling: source and listener in a dead closet (5 x 4 x 2.6 m, tapestry and carpet), a stone hall (30 x 20 x 12 m) behind an open 1.8 m door\n");
        std::printf ("    the hall alone: T60 %.1f s. Closet, Coupling 0: EDC %.0f dB at 1 s, %.0f at 4 s (T60 early %.2f s). Coupling 50: EDC %.1f at 1 s, %.1f at 4 s, late T60 %.1f s. Coupling 100: EDC %.1f at 1 s, %.1f at 4 s, T60 early %.2f s, late %.1f s\n",
                    rtHall, e0[(size_t) SR], e0[(size_t) (4 * SR)], early0, e50[(size_t) SR], e50[(size_t) (4 * SR)], late50, e1[(size_t) SR], e1[(size_t) (4 * SR)], early1, late1);
        CHECK (e0[(size_t) (4 * SR)] < -100.0, "Coupling 0: nothing is left of the closet's own decay after 4 s (%.1f dB)", e0[(size_t) (4 * SR)]);
        CHECK (e1[(size_t) (2 * SR)] > -45.0 && e1[(size_t) (2 * SR)] < -15.0, "Coupling 100: a second, slower decay is there at 2 s (%.1f dB)", e1[(size_t) (2 * SR)]);
        CHECK (late1 > 0.7 * rtHall && late1 < 1.3 * rtHall, "the late slope (%.1f s) is the hall's rate (%.1f s)", late1, rtHall);
        CHECK (early1 > 0.2 && early1 < 0.45 && std::abs (early1 - early0) < 0.05, "the closet's own decay is as it was (%.2f s against %.2f s)", early1, early0);
        CHECK (e50[(size_t) (2 * SR)] < e1[(size_t) (2 * SR)] - 1.5 && e50[(size_t) (2 * SR)] > e1[(size_t) (2 * SR)] - 10.0, "Coupling 50 is between 0 and 100 (%.1f dB against %.1f dB at 2 s)", e50[(size_t) (2 * SR)], e1[(size_t) (2 * SR)]);

        // (b) the cathedral heard from the closet: the source is in the hall, you are in the closet: the closet's own reverb is fed by the hall
        {
            auto far = [&] (float coupling) { Scene sc; closetAndHall (sc); sc.set (pCoupling, coupling); sc.only (0); sc.src (0, 20.f, 2.f, 1.5f); sc.lis (2.5f, 2.f);
                                              Dsp d; d.prepare (SR); return run (d, sc, SR, (long long) (8.0 * SR), 1, noiseIn (0.3, 1.0, SR), sk::OutMode::stereo); };
            const Out f0 = far (0), f1 = far (100);
            double w0 = 0, w1 = 0; int n = 0; for (double t = 1.6; t < 2.9; t += 0.1) { w0 += std::pow (10.0, powDb (f0, t, t + 0.1) / 10.0); w1 += std::pow (10.0, powDb (f1, t, t + 0.1) / 10.0); ++n; }
            const double gain = 10 * std::log10 (w1 / w0);
            std::printf ("1b. the hall's tail heard from the closet (the source in the hall, a 1 s noise burst): 0.6 to 1.9 s after it ends, Coupling 100 is %.1f dB against 0\n", gain);
            CHECK (gain > 0.5 && gain < 12.0,   /* 1.22.0: was 9, a guess; tests/ray_test.cpp holds this case to a ray tracer (about 7 dB at 1 kHz, Atlas 3 to 4 dB over it) */
                   "the closet rings with the hall's tail (%.1f dB)", gain);
        }

        // (c) the worst case: four long rooms, six open doors, Coupling 100, a loud burst, then silence: finite, bounded, and the sound dies away
        {
            Scene sc; sc.noRooms(); sc.set (pKeepLevel, 0); sc.set (pCeiling, 0); sc.set (pRefDist, 1);
            sc.room (0, 0, 0, 40, 30, 20, sk::room::MatStone, sk::room::MatStone, sk::room::MatVaultedStone); sc.room (1, 40, 0, 40, 30, 20, sk::room::MatVaultedStone, sk::room::MatStone, sk::room::MatVaultedStone);
            sc.room (2, 0, 30, 40, 30, 20, sk::room::MatVaultedStone, sk::room::MatVaultedStone, sk::room::MatVaultedStone); sc.room (3, 40, 30, 40, 30, 20, sk::room::MatStone, sk::room::MatVaultedStone, sk::room::MatVaultedStone);
            sc.door (0, 40.f, 15.f, 8.f, 100.f, 6.f); sc.door (1, 20.f, 30.f, 8.f, 100.f, 6.f); sc.door (2, 60.f, 30.f, 8.f, 100.f, 6.f); sc.door (3, 40.f, 45.f, 8.f, 100.f, 6.f);
            sc.door (4, 40.f, 25.f, 8.f, 100.f, 6.f); sc.door (5, 40.f, 35.f, 8.f, 100.f, 6.f);
            sc.set (pCoupling, 100); sc.only (0); sc.src (0, 20.f, 15.f, 1.5f); sc.lis (60.f, 15.f);
            Dsp d; d.prepare (SR);
            const double secs = quick ? 40.0 : 90.0;
            const Out o = run (d, sc, SR, (long long) (secs * SR), 1, noiseIn (0.9, 2.0, SR), sk::OutMode::stereo);
            double prev = powDb (o, 4, 8); bool decays = true; double lv[8]; int k = 0;
            for (double t = 4; t + 8 <= secs && k < 8; t += 8, ++k) { lv[k] = powDb (o, t, t + 8); if (k > 0 && lv[k] > prev - 0.5) decays = false; prev = lv[k]; }
            std::printf ("1c. worst case (four stone rooms of 40 x 30 x 20 m, six open 8 m doors, Coupling 100): peak %.3f, loop share %.2f, level in 8 s windows from 4 s:", peakAbs (o), d.couplingLoopGain());
            for (int i = 0; i < k; ++i) std::printf (" %.1f", lv[i]);
            std::printf (" dB\n");
            CHECK (finite (o) && peakAbs (o) <= 1.0, "bounded");
            CHECK (decays, "the tail dies away window by window");
            CHECK (d.couplingLoopGain() <= 0.85 + 1e-9 && d.couplingLoopGain() > 0.3, "the energy a room gives on stays under 85 %% of what its doors take away (%.2f)", d.couplingLoopGain());
        }
    }

    // (d) 1.22.0: what goes through the door is the sound, not noise of its power: a chord in the hall is still a chord in the closet
    {
        Scene sc; closetAndHall (sc); sc.set (pCoupling, 100); sc.only (0); sc.src (0, 20.f, 2.f); sc.lis (2.5f, 2.f);
        const double fq[3] = { 220.0, 554.4, 1318.5 };
        Dsp d; d.prepare (SR);
        const Out o = run (d, sc, SR, (long long) (4.2 * SR), 1, [&] (long long i, int c) { const double t = (double) i / SR; double y = 0; if (c == 0 && t < 2) for (double f : fq) y += 0.2 * std::sin (2 * M_PI * f * t); return y; }, sk::OutMode::stereo);
        double r[2]; int k = 0;
        for (double t : { 1.0, 2.6 }) { double ton = 0, rest = 0; for (int c : { 0, 1 }) { const auto p = spectrum (o, c, (size_t) (t * SR), 65536); for (size_t i = 20; i < p.size(); ++i) { const double f = (double) i * SR / 65536; bool n = false; for (double q : fq) n = n || std::abs (f - q) < q * 0.02 + 4; (n ? ton : rest) += p[i]; } } r[k++] = 10 * std::log10 (ton / rest); }
        std::printf ("1d. a chord in the hall, heard in the closet, Coupling 100: the notes are %.1f dB over everything else while it plays, %.1f dB in the tail\n", r[0], r[1]);
        CHECK (r[0] > 12.0 && r[1] > 10.0, "the coupled sound keeps its pitch (%.1f, %.1f dB)", r[0], r[1]);
    }
    // (e) 1.22.0: small hard rooms with very big doors, where a plain feedback of the sound rings for ever
    for (int m : { (int) sk::room::MatStone, (int) sk::room::MatMetal, (int) sk::room::MatGlass })
    {
        Scene sc; sc.noRooms(); sc.set (pKeepLevel, 0); sc.set (pCeiling, 0); sc.set (pRefDist, 1); sc.set (pOutput, -20); sc.set (pCoupling, 100);
        for (int r = 0; r < 4; ++r) sc.room (r, 6.f * (float) (r % 2), 6.f * (float) (r / 2), 6, 6, 6, m, m, m);
        sc.door (0, 6, 3, 4, 100, 5); sc.door (1, 3, 6, 4, 100, 5); sc.door (2, 9, 6, 4, 100, 5); sc.door (3, 6, 9, 4, 100, 5);
        sc.only (0); sc.src (0, 3, 3); sc.lis (2, 3); Dsp d; d.prepare (SR);
        const Out o = run (d, sc, SR, (long long) (9 * SR), 1, noiseIn (0.3, 1.0, SR), sk::OutMode::stereo);
        const double a = powDb (o, 1, 3), b = powDb (o, 4, 6), c = powDb (o, 7, 9);
        std::printf ("1e. four 6 m rooms of one hard material, 4 x 5 m doors: %.0f, %.0f, %.0f dB at 1, 4 and 7 s\n", a, b, c);
        CHECK (b < a - 15 && (c < b - 15 || c < -120), "the loop dies away");
    }

    // ---- 2. Tail Position -------------------------------------------------------------------------------------------------------------------
    {
        // a stone room of 12 x 9 x 4 m with one open door in its west wall; the source in the middle, a 1 s noise burst; the tail alone is measured (0.4 to 1.4 s after the
        // burst) on the seven speakers of a 7.1 output, you facing north: the door is at -90 degrees (Ls), the far wall at +90 (Rs)
        auto room2 = [&] (float lx, float ly, float tp, float heading = 0.f, bool mirror = false, double* g8 = nullptr)
        {
            Scene sc; sc.noRooms(); sc.set (pKeepLevel, 0); sc.set (pCeiling, 0); sc.set (pRefDist, 1); sc.set (pOutput, -6);
            sc.room (0, 0, 0, 12, 9, 4, sk::room::MatStone, sk::room::MatFlagstone, sk::room::MatVaultedStone);
            sc.door (0, mirror ? 12.f : 0.f, 4.5f, 1.2f, 100.f);
            sc.only (0); sc.src (0, 6.f, mirror ? 3.f : 3.f, 1.5f); sc.lis (mirror ? 12.f - lx : lx, ly); sc.set (pFace, heading); sc.set (pTailPos, tp);
            Dsp d; d.prepare (SR);
            const Out o = run (d, sc, SR, (long long) (3.0 * SR), 1, noiseIn (0.3, 1.0, SR), sk::OutMode::surround71);
            if (g8) for (int c = 0; c < 8; ++c) g8[c] = d.tailPositionGain (c);
            return o;
        };
        auto chDb = [&] (const Out& o, int c) { return rmsDb (o, c, 1.4, 2.4); };
        const int spk[7] = { 0, 1, 2, 4, 5, 6, 7 }; const char* nm[7] = { "L", "R", "C", "Ls", "Rs", "Lsr", "Rsr" };
        std::printf ("2. Tail Position: a stone room 12 x 9 x 4 m, one open 1.2 m door in the west wall, you facing north, the tail alone (1.4 to 2.4 s), Tail Position 100 against 0 (dB per speaker)\n");
        const float xs[5] = { 1.f, 3.f, 6.f, 9.f, 11.f };
        double tot[5], g[5][8];
        for (int i = 0; i < 5; ++i)
        {
            const Out a = room2 (xs[i], 6.f, 0.f), b = room2 (xs[i], 6.f, 100.f, 0.f, false, g[i]);
            double pa = 0, pb = 0; std::printf ("   x = %4.1f m:", xs[i]);
            for (int k = 0; k < 7; ++k) { std::printf (" %s %+5.1f", nm[k], chDb (b, spk[k]) - chDb (a, spk[k])); pa += std::pow (10.0, chDb (a, spk[k]) / 10.0); pb += std::pow (10.0, chDb (b, spk[k]) / 10.0); }
            tot[i] = 10 * std::log10 (pb / pa); std::printf ("  | total %+.2f dB\n", tot[i]);
        }
        for (int i = 0; i < 5; ++i) { std::printf ("   gains x = %4.1f:", xs[i]); for (int c = 0; c < 8; ++c) std::printf (" %.3f", g[i][c]); std::printf ("\n"); }
        for (int i = 0; i < 5; ++i) CHECK (std::abs (tot[i]) < 1.6, "Tail Position keeps the energy within 1.6 dB (%.2f dB at x = %.0f m)", tot[i], xs[i]);
        {
            const Out a = room2 (3.f, 6.f, 0.f), b = room2 (3.f, 6.f, 100.f);
            const double lean = (chDb (b, 4) - chDb (a, 4)) - (chDb (b, 5) - chDb (a, 5));
            std::printf ("   near the door (x = 3 m) the tail is %.1f dB more on the door's side (Ls against Rs)\n", lean);
            CHECK (lean > 2.0, "the tail leans towards the door (%.1f dB)", lean);
            const Out h = room2 (3.f, 6.f, 100.f, 90.f), h0 = room2 (3.f, 6.f, 0.f, 90.f);   // facing east: the door is behind you
            const double back = (chDb (h, 6) - chDb (h0, 6)) + (chDb (h, 7) - chDb (h0, 7)) - (chDb (h, 0) - chDb (h0, 0)) - (chDb (h, 1) - chDb (h0, 1));
            std::printf ("   facing east the door is behind you: rear speakers %.1f dB against the front pair\n", back * 0.5);
            CHECK (back * 0.5 > 1.5, "turning round turns the lean (%.1f dB)", back * 0.5);
        }
        {   // mirror symmetry: a door in the east wall and you mirrored give the left and right gains swapped
            double gm[8], go[8]; room2 (3.f, 6.f, 100.f, 0.f, false, go); room2 (3.f, 6.f, 100.f, 0.f, true, gm);
            const int pr[4][2] = { { 0, 1 }, { 4, 5 }, { 6, 7 }, { 2, 2 } }; double worst = 0;
            for (auto& p : pr) worst = std::max (worst, std::abs (go[p[0]] - gm[p[1]]));
            std::printf ("   mirror symmetry: the biggest difference between a gain and its mirror %.2e\n", worst);
            CHECK (worst < 1e-6, "mirror symmetry (%.2e)", worst);
        }
        {   // walking across the room at 1 m/s: the gains move in small steps, every channel, and the output has no clicks that Tail Position 0 does not have
            auto walk = [&] (float tp, double* maxStep, double* clickMax)
            {
                Scene sc; sc.noRooms(); sc.set (pKeepLevel, 0); sc.set (pCeiling, 0); sc.set (pRefDist, 1); sc.set (pOutput, -6);
                sc.room (0, 0, 0, 12, 9, 4, sk::room::MatStone, sk::room::MatFlagstone, sk::room::MatVaultedStone); sc.door (0, 0.f, 4.5f, 1.2f, 100.f);
                sc.only (0); sc.src (0, 6.f, 3.f, 1.5f); sc.set (pTailPos, tp);
                Dsp d; d.prepare (SR); d.setOutput (sk::OutMode::surround71, 0.0);
                double in[8] = {}, out[8], prev[8] = {}, g0[8]; *maxStep = 0; *clickMax = 0; bool have = false;
                std::vector<double> y1 (8, 0.0), y2 (8, 0.0); std::mt19937 rng (4); std::uniform_real_distribution<double> u (-1, 1);
                const long long n = (long long) (12.0 * SR);
                for (long long i = 0; i < n; ++i)
                {
                    if (i % 256 == 0) { sc.lis (0.5f + (float) (i / SR) * 0.9f, 6.f); d.setParams (sc.p.data()); }
                    in[0] = 0.2 * u (rng); d.processMulti (in, 1, out);
                    if (i % 256 == 255 && i > SR) { for (int c = 0; c < 8; ++c) { const double gg = d.tailPositionGain (c); if (have) *maxStep = std::max (*maxStep, std::abs (gg - g0[c])); g0[c] = gg; } have = true; }
                    if (i > 2 * SR) for (int c = 0; c < 8; ++c) { const double d2 = std::abs (out[c] - 2 * y1[(size_t) c] + y2[(size_t) c]); *clickMax = std::max (*clickMax, d2); y2[(size_t) c] = y1[(size_t) c]; y1[(size_t) c] = out[c]; }
                }
                (void) prev;
            };
            double st0, ck0, st1, ck1; walk (0.f, &st0, &ck0); walk (100.f, &st1, &ck1);
            std::printf ("   walking from 0.5 m to 11.3 m at 0.9 m/s: the biggest gain step per 256 samples %.4f, the biggest second difference of the output %.4f (Tail Position 0: %.4f)\n", st1, ck1, ck0);
            CHECK (st1 < 0.01, "the gains move smoothly (%.4f per 256 samples)", st1);
            CHECK (ck1 < 1.3 * ck0 + 1e-6, "no clicks (%.4f against %.4f)", ck1, ck0);
        }
    }

    // ---- 3. Routes ---------------------------------------------------------------------------------------------------------------------------
    {
        // two 10 x 10 m rooms side by side, two equal 1.2 m doors in the wall between them at y = 2.5 and 7.5; the source is in the right room, you in the left, both on the
        // line y = 5, so the two ways are the same length. A third door off the line of sight can be added. The tail alone is measured (1.5 to 2.5 s after a 1 s burst)
        auto scene = [&] (int routes, float open2, bool third)
        {
            Scene sc; sc.noRooms(); sc.set (pKeepLevel, 0); sc.set (pCeiling, 0); sc.set (pRefDist, 1); sc.set (pOutput, -6);
            sc.room (0, 0, 0, 10, 10, 4, sk::room::MatStone, sk::room::MatFlagstone, sk::room::MatVaultedStone); sc.room (1, 10, 0, 10, 10, 4, sk::room::MatStone, sk::room::MatFlagstone, sk::room::MatVaultedStone);
            sc.door (0, 10.f, 2.5f, 1.2f, 100.f); sc.door (1, 10.f, 7.5f, 1.2f, open2);
            if (third) sc.door (2, 10.f, 9.f, 1.2f, 100.f);   // a third door, off the line of sight
            sc.only (0); sc.src (0, 17.f, 5.f, 1.5f); sc.lis (5.f, 5.f); sc.set (pRoutes, (float) routes);
            return sc;
        };
        auto tail = [&] (int routes, float open2, bool third, sk::OutMode m = sk::OutMode::surround71)
        { Scene sc = scene (routes, open2, third); Dsp d; d.prepare (SR); return run (d, sc, SR, (long long) (3.0 * SR), 1, noiseIn (0.3, 1.0, SR), m); };
        auto tdb = [&] (const Out& o) { return powDb (o, 1.5, 2.5); };
        const Out r1 = tail (1, 100.f, false), r2 = tail (2, 100.f, false), r3 = tail (3, 100.f, false), t1 = tail (1, 100.f, true), t3 = tail (3, 100.f, true);
        std::printf ("3. Routes: two equal open doors between the rooms (1.2 m), the same way length, the tail alone: Routes 1 %.1f dB, Routes 2 %.1f dB (%+.2f dB), Routes 3 %.1f dB (%+.2f dB, no third way yet)\n",
                    tdb (r1), tdb (r2), tdb (r2) - tdb (r1), tdb (r3), tdb (r3) - tdb (r1));
        const Out t2 = tail (2, 100.f, true);
        std::printf ("   with a third door (further off, 9 m up the wall): Routes 1 %.1f dB, Routes 2 %.1f dB, Routes 3 %.1f dB (%+.2f dB over Routes 2)\n", tdb (t1), tdb (t2), tdb (t3), tdb (t3) - tdb (t2));
        CHECK (std::abs (tdb (r2) - tdb (r1) - 3.0) < 1.2, "two equal ways are about 3 dB louder than one (%.2f dB): they add as power", tdb (r2) - tdb (r1));
        CHECK (std::abs (tdb (r3) - tdb (r2)) < 0.3, "Routes 3 with only two ways is Routes 2");
        CHECK (tdb (t3) - tdb (t2) > 0.2 && tdb (t3) - tdb (t2) < 3.0, "a third way adds a little (%.2f dB)", tdb (t3) - tdb (t2));
        // the directions: the doors are 63 and 117 degrees from where you face (north): R (30), Rs (90), Rsr (150)
        {
            const double a = (rmsDb (r2, 7, 1.5, 2.5) - rmsDb (r2, 1, 1.5, 2.5)) - (rmsDb (r1, 7, 1.5, 2.5) - rmsDb (r1, 1, 1.5, 2.5));
            std::printf ("   Rsr against R: %+.1f dB with Routes 2 (the second door is further round behind you)\n", a);
            CHECK (a > 2.0, "the second way comes from its own direction (%.1f dB)", a);
        }
        // closing a door fades its way out (Routes 2): the level moves in steps of no more than with one way
        {
            auto closing = [&] (int routes)
            {
                Scene sc = scene (routes, 100.f, false); Dsp d; d.prepare (SR);
                const Out o = run (d, sc, SR, (long long) (8.0 * SR), 1, noiseIn (0.3, 8.0, SR), sk::OutMode::stereo, [&] (long long i, Scene& s) { const double t = (double) i / SR; s.set (pPortal (1, qfOpen), (float) std::clamp (100.0 - 100.0 * (t - 2.0) / 2.0, 0.0, 100.0)); });
                double worst = 0, prev = 0; for (int w = 0; w < 80; ++w) { const double l = powDb (o, w * 0.1, w * 0.1 + 0.1); if (w > 2) worst = std::max (worst, std::abs (l - prev)); prev = l; }
                return std::make_pair (worst, powDb (o, 6, 8) - powDb (o, 0.5, 1.5));
            };
            const auto c2 = closing (2), c1 = closing (1);
            std::printf ("   door 2 closing over 2 s: the biggest step between 100 ms windows %.2f dB with Routes 2 (%.2f dB with Routes 1); level after against before %+.1f dB (Routes 1 %+.1f dB)\n", c2.first, c1.first, c2.second, c1.second);
            CHECK (c2.first < 1.0, "closing a door is smooth (%.2f dB)", c2.first);
            CHECK (c2.second < c1.second - 0.5, "the closed door's way has faded out (%.1f dB against %.1f dB)", c2.second, c1.second);
        }
    }

    // ---- 4. Robustness: the three at their extremes (and NaN), every sample rate, every layout, the busiest presets -------------------------------
    {
        const double rates[] = { 8000, 11025, 22050, 32000, 44100, 48000, 88200, 96000, 176400, 192000 };
        const sk::OutMode modes[] = { sk::OutMode::stereo, sk::OutMode::binaural, sk::OutMode::surround51, sk::OutMode::surround71 };
        const float vals[3][4] = { { 0.f, 100.f, 1e9f, NAN }, { 0.f, 100.f, -5.f, NAN }, { 1.f, 3.f, 99.f, NAN } };
        int runs = 0; bool allFinite = true; double peak = 0;
        const size_t presetsToUse[] = { 7, 12, 20, 33, 45 };
        for (double sr : rates)
        {
            if (quick && sr != 8000 && sr != 48000 && sr != 192000) continue;
            for (size_t pi = 0; pi < 5; ++pi)
                for (int vi = 0; vi < 4; ++vi)
                {
                    const auto& P = presets();
                    std::vector<float> p ((size_t) numParams());
                    for (int i = 0; i < numParams(); ++i) p[(size_t) i] = (i == pCoupling || i == pCharacter || (i >= pDoorMatBase && i < pObjHeightBase) ? 0.f : params()[i].def);   // (these checks were written with Coupling off)
                    for (auto& kv : P[presetsToUse[pi]].values) p[(size_t) kv.first] = kv.second;
                    p[(size_t) pCoupling] = vals[0][vi]; p[(size_t) pTailPos] = vals[1][vi]; p[(size_t) pRoutes] = vals[2][vi];
                    Dsp d; d.prepare (sr); d.setOutput (modes[(pi + (size_t) vi) % 4], 0.0); d.setParams (p.data());
                    std::mt19937 rng (3); std::uniform_real_distribution<double> u (-1, 1);
                    const int numIn = (int[]) { 1, 2, 4, 6, 8 }[pi]; double in[8] = {}, out[8];
                    const long long n = (long long) (quick ? 1.0 : 2.0) * (long long) sr;
                    for (long long i = 0; i < n; ++i)
                    {
                        if (i % 512 == 0) { if (i % 1024 == 0) p[(size_t) pCoupling] = (i / 1024) % 2 ? 100.f : vals[0][vi]; d.setParams (p.data()); }
                        for (int c = 0; c < numIn; ++c) in[c] = 0.5 * u (rng);
                        d.processMulti (in, numIn, out);
                        for (int c = 0; c < 8; ++c) { if (! std::isfinite (out[c])) allFinite = false; peak = std::max (peak, std::abs (out[c])); }
                    }
                    ++runs;
                }
        }
        std::printf ("4. robustness: %d runs (8 to 192 kHz, stereo / binaural / 5.1 / 7.1, 1 to 8 inputs, the three set to 0, 100, 1e9, -5, 3, 99 and NaN, Coupling flipped every 1024 samples): all finite %s, peak %.2f\n", runs, allFinite ? "yes" : "NO", peak);
        CHECK (allFinite, "every sample finite");
        CHECK (peak <= 4.0, "bounded (%.2f)", peak);
    }

    std::printf (fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails ? 1 : 0;
}
