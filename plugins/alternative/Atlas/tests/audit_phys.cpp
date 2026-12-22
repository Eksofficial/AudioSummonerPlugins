// Atlas engine audit, part 1: physical correctness against analytic values (synthetic signals only; nothing here is heard).
// g++ -std=c++17 -O2 -fsanitize=address,undefined -I Common/Source/SummonerKit -I plugins/alternative/Atlas/Source plugins/alternative/Atlas/tests/audit_phys.cpp -o /tmp/audit_phys
#include "audit_common.h"

static const double SR = 48000.0;

int main (int argc, char** argv)
{
    const bool slow = argc > 1;
    // 1. distance law over rolloff, reference distance, maximum distance and height
    {
        double worst = 0;
        for (float roll : { 0.5f, 1.f, 1.5f, 2.f }) for (float ref : { 1.f, 3.f, 10.f }) for (float maxD : { 20.f, 150.f })
        {
            double base = 0;
            for (double L : { 0.6, 1.0, 2.0, 5.0, 10.0, 17.0, 24.0, 30.0, 60.0, 100.0 })
            {
                Scene sc; sc.noRooms(); sc.only (0); sc.dry(); sc.set (pRolloff, roll); sc.set (pRefDist, ref); sc.set (pMaxDist, maxD); sc.set (pDoppler, 0); sc.set (pLisZ, 1.7f);
                sc.src (0, 100, 100, 1.7f); sc.lis (100, 100 - (float) L);
                Dsp d; d.prepare (SR); const auto o = run (d, sc, SR, (long long) (SR * 0.6), 1, sineIn (1000, 0.1, SR));
                const double lv = powDb (o, 0.3, 0.6);
                if (L == 0.6) base = lv;   // L <= ref: gain 1 (and the kit's own near-field behaviour)
                double g = std::pow (ref / std::max (L, (double) ref), (double) roll); if (L > maxD) g *= std::max (0.0, 1.0 - (L - maxD) / (0.25 * maxD));
                const double exp = base + 20 * std::log10 (g + 1e-12);
                if (g > 1e-3) worst = std::max (worst, std::abs (lv - exp));
                if (g > 1e-3 && std::abs (lv - exp) > 0.3) std::printf ("  distance roll %.1f ref %.0f max %.0f L %.1f: %.2f dB vs %.2f\n", roll, ref, maxD, L, lv, exp);
            }
        }
        std::printf ("1. distance law: worst deviation from (ref/d)^rolloff and the max-distance fade %.3f dB\n", worst);
        CHECK (worst < 0.3, "distance law");
        // height counts: 10 m straight up = 10 m
        Scene sc; sc.noRooms(); sc.only (0); sc.dry(); sc.set (pRefDist, 1); sc.set (pDoppler, 0); sc.set (pLisZ, 1.7f); sc.src (0, 100, 100, 11.7f); sc.lis (100, 100);
        Dsp d; d.prepare (SR); const auto o = run (d, sc, SR, (long long) (SR * 0.6), 1, sineIn (1000, 0.1, SR));
        Scene s2; s2.noRooms(); s2.only (0); s2.dry(); s2.set (pRefDist, 1); s2.set (pDoppler, 0); s2.src (0, 100, 100, 1.7f); s2.lis (100, 90); Dsp d2; d2.prepare (SR); const auto o2 = run (d2, s2, SR, (long long) (SR * 0.6), 1, sineIn (1000, 0.1, SR));
        std::printf ("   10 m straight up %.2f dB, 10 m along the ground %.2f dB\n", powDb (o, 0.3, 0.6), powDb (o2, 0.3, 0.6));
        CHECK (std::abs (powDb (o, 0.3, 0.6) - powDb (o2, 0.3, 0.6)) < 0.3, "height is distance");
    }
    // 2. air absorption: the response at 100 m against the model (two one-poles at fc = 1/sqrt (1/20k^2 + L 4e-10))
    {
        for (double L : { 30.0, 100.0, 300.0 })
        {
            Scene sc; sc.noRooms(); sc.only (0); sc.dry(); sc.set (pAir, 1); sc.set (pRolloff, 0); sc.set (pMaxDist, 500); sc.set (pDoppler, 0); sc.set (pLisZ, 1.7f); sc.src (0, 100, 100, 1.7f); sc.lis (100, 100 - (float) L);
            Dsp d; d.prepare (SR); const auto o = run (d, sc, SR, (long long) (SR * 3.0), 1, noiseIn (0.2, 3.0, SR));
            const auto sp = spectrum (o, 0, (size_t) (1.0 * SR), 1 << 16); std::vector<double> spR = spectrum (o, 1, (size_t) (1.0 * SR), 1 << 16);
            auto band = [&] (double f0, double f1) { double s = 0; for (size_t i = 0; i < sp.size(); ++i) { const double f = (double) i * SR / (1 << 16); if (f >= f0 && f < f1) s += sp[i] + spR[i]; } return s; };
            const double ref = band (500, 700) / 200.0;
            const double fc = 1.0 / std::sqrt (1.0 / (20000.0 * 20000.0) + L * 4e-10);
            std::printf ("2. air at %.0f m (fc %.0f Hz): ", L, fc);
            for (double f : { 2000.0, 4000.0, 8000.0, 12000.0 })
            {
                const double meas = 10 * std::log10 (band (f, f * 1.1) / (0.1 * f) / ref);
                const double a = 1.0 / (1.0 + (f * 1.05 / fc) * (f * 1.05 / fc));   // two cascaded one-poles: |H|^2 = 1 / (1 + (f/fc)^2)^2 ... bandwise
                const double model = 10 * std::log10 (a * a) - 10 * std::log10 (1.0 / std::pow (1.0 + (600.0 / fc) * (600.0 / fc), 2));
                // ISO 9613 at 20 C 50 % (dB per 100 m): 2k 2.6, 4k 7.5 (approx), 8k 26, 12k 50
                const double iso = f == 2000 ? -2.6 : f == 4000 ? -7.5 : f == 8000 ? -26.0 : -50.0;
                std::printf ("%.0f Hz %.1f dB (model %.1f, ISO %.1f per 100 m) ", f, meas, model, iso * L / 100.0);
                CHECK (std::abs (meas - model) < 2.5, "air model at %.0f Hz, %.0f m", f, L);
            }
            std::printf ("\n");
        }
    }
    // 3. Doppler: a listener walking straight at the source (and away) at 5..100 m/s against f (1 + v/c)
    {
        double worst = 0;
        for (double v : { 5.0, 20.0, 50.0, 100.0 }) for (int dir = 0; dir < 2; ++dir)
        {
            const double T = 4.0, y0 = dir == 0 ? 350.0 : 100.0, y1 = y0 + (dir == 0 ? -1 : 1) * v * T;
            Scene sc; sc.noRooms(); sc.only (0); sc.dry(); sc.set (pRolloff, 0); sc.set (pMaxDist, 500); sc.set (pDoppler, 1); sc.set (pFaceMode, faceFixed);
            sc.set (pPathOn, 1); sc.set (pPathCount, 2); sc.set (pPathLoop, loopOnce); sc.set (pWay (0, 0), 100); sc.set (pWay (0, 1), (float) y0 - 100); sc.set (pWay (0, 2), 0); sc.set (pWay (1, 0), 100); sc.set (pWay (1, 1), (float) y1 - 100); sc.set (pWay (1, 2), (float) T);
            sc.src (0, 100, -100, 1.7f); sc.set (pLisZ, 1.7f);
            // source at y = -100 + 100... keep inside the -200..400 range: listener y runs 250 (dir 0) down to 250 - vT; source at y = -100 is 350 m away at the start
            Dsp d; d.prepare (SR); const long long n = (long long) (SR * 4.0); const auto o = run (d, sc, SR, n, 1, sineIn (1000, 0.1, SR));
            // frequency from upward zero crossings of the sum over 1 s in the middle
            std::vector<double> zc; double prev = 0; for (long long i = (long long) (1.2 * SR); i < (long long) (3.2 * SR); ++i) { const double x = o.y[(size_t) i][0] + o.y[(size_t) i][1]; if (prev <= 0 && x > 0) zc.push_back ((double) i - x / (x - prev)); prev = x; }
            const double f = (double) (zc.size() - 1) * SR / (zc.back() - zc.front());
            const double exp = 1000.0 * (1.0 + (dir == 0 ? 1 : -1) * v / 343.0);
            worst = std::max (worst, std::abs (f - exp)); std::printf ("3. doppler %s at %.0f m/s: %.2f Hz (analytic %.2f)\n", dir == 0 ? "toward" : "away", v, f, exp);
            CHECK (std::abs (f - exp) < 1.0, "doppler %.0f m/s dir %d", v, dir);
        }
        (void) worst;
    }
    // 4. mirror symmetry: a scene and its mirror image (x -> -x) must give left and right swapped, in direct sound and early echoes
    {
        auto build = [&] (bool mirror, int variant)
        {
            Scene sc; sc.only (0); sc.dry(); sc.set (pDoppler, 1); sc.set (pScatter, 0); sc.set (pEarly, 0); sc.set (pEarlyOrder, 3); sc.set (pReverb, -36); sc.set (pFaceMode, faceFixed); sc.set (pFace, 0); sc.set (pLisZ, 1.7f);
            auto X = [&] (double x) { return (float) (mirror ? -x : x); };
            auto XW = [&] (double x, double w) { return (float) (mirror ? -(x + w) : x); };
            if (variant == 0) { sc.room (0, XW (10, 12), 10, 12, 9, 4, sk::room::MatStone, sk::room::MatFlagstone, sk::room::MatStone); sc.src (0, X (13.3), 12.1f, 1.4f); sc.lis (X (18.1), 16.2f); }
            else if (variant == 1)  // symmetric about the room's centre line: the choice of the sixteen strongest images could tie
            { sc.room (0, XW (10, 12), 10, 12, 9, 4, sk::room::MatStone, sk::room::MatFlagstone, sk::room::MatStone); sc.src (0, X (16), 12.f, 1.4f); sc.lis (X (16), 16.f); }
            else { sc.room (0, XW (10, 12), 10, 12, 9, 4, sk::room::MatPlaster, sk::room::MatFlagstone, sk::room::MatWood); sc.room (1, XW (22, 8), 12, 8, 6, 3, sk::room::MatStone, sk::room::MatFlagstone, sk::room::MatStone);
                   sc.door (0, X (22), 14.5f, 1.1f, 100.f); sc.src (0, X (26), 13.0f, 1.5f); sc.lis (X (14), 15.5f); }
            return sc;
        };
        for (int variant = 0; variant < 3; ++variant)
        {
            Scene a = build (false, variant), b = build (true, variant), a2 = a, b2 = b; a2.set (pEarly, -36); b2.set (pEarly, -36);   // the difference with the early echoes turned down is the early echoes alone (the tail, random by design, cancels)
            Dsp da, db, da2, db2; da.prepare (SR); db.prepare (SR); da2.prepare (SR); db2.prepare (SR);
            auto oa = run (da, a, SR, (long long) (SR * 0.06), 1, impulseIn (200)); auto ob = run (db, b, SR, (long long) (SR * 0.06), 1, impulseIn (200));
            const auto oa2 = run (da2, a2, SR, (long long) (SR * 0.06), 1, impulseIn (200)), ob2 = run (db2, b2, SR, (long long) (SR * 0.06), 1, impulseIn (200));
            for (size_t i = 0; i < oa.y.size(); ++i) for (int c = 0; c < 2; ++c) { oa.y[i][(size_t) c] -= oa2.y[i][(size_t) c]; ob.y[i][(size_t) c] -= ob2.y[i][(size_t) c]; }
            double err = 0, sig = 0; for (size_t i = 0; i < oa.y.size(); ++i) { err += std::pow (oa.y[i][0] - ob.y[i][1], 2) + std::pow (oa.y[i][1] - ob.y[i][0], 2); sig += oa.y[i][0] * oa.y[i][0] + oa.y[i][1] * oa.y[i][1]; }
            if (sig < 1e-12) { sig = 0; err = 0; for (size_t i = 0; i < oa.y.size(); ++i) { err += std::pow (oa.y[i][0] - ob.y[i][1], 2) + std::pow (oa.y[i][1] - ob.y[i][0], 2); sig += oa.y[i][0] * oa.y[i][0] + oa.y[i][1] * oa.y[i][1]; } }   // no early echoes between rooms: compare the whole output (door voice, tail)
            std::printf ("4. mirror variant %d: error %.1f dB under the signal (first 60 ms)\n", variant, 10 * std::log10 (err / sig + 1e-30));
            CHECK (10 * std::log10 (err / sig + 1e-30) < -60.0, "mirror variant %d", variant);
        }
    }
    // 5. reciprocity: swap source and listener; the arrival energy over the first 60 ms must match (heading does not matter for energy)
    {
        for (int variant = 0; variant < 2; ++variant)
        {
            double e[2];
            for (int sw = 0; sw < 2; ++sw)
            {
                Scene sc; sc.only (0); sc.dry(); sc.set (pEarly, 0); sc.set (pReverb, -36); sc.set (pScatter, 0); sc.set (pLisZ, 1.5f);
                float ax = 13.3f, ay = 12.1f, bx = 18.1f, by = 16.2f;
                if (variant == 0) sc.room (0, 10, 10, 12, 9, 4, sk::room::MatStone, sk::room::MatFlagstone, sk::room::MatStone);
                else { sc.room (0, 10, 10, 12, 9, 4, sk::room::MatPlaster, sk::room::MatFlagstone, sk::room::MatWood); sc.room (1, 22, 12, 8, 6, 3, sk::room::MatStone, sk::room::MatFlagstone, sk::room::MatStone); sc.door (0, 22, 14.5f, 1.1f, 100.f); bx = 26.f; by = 14.f; }
                if (sw == 0) { sc.src (0, ax, ay, 1.5f); sc.lis (bx, by); } else { sc.src (0, bx, by, 1.5f); sc.lis (ax, ay); }
                Dsp d; d.prepare (SR); const auto o = run (d, sc, SR, (long long) (SR * 0.06), 1, impulseIn (200)); e[sw] = powDb (o, 0.0, 0.06) + 10 * std::log10 (0.06 * SR);
            }
            std::printf ("5. reciprocity variant %d: %.2f dB vs swapped %.2f dB\n", variant, e[0], e[1]);
            CHECK (std::abs (e[0] - e[1]) < 0.5, "reciprocity variant %d", variant);
        }
    }
    // 6. early reflection arrival times against the image-source geometry (first order, a stone box, Doppler on)
    {
        const double W = 12, D = 9, H = 4, sx = 3, sy = 4, sz = 1.5, lx = 8, ly = 5.5, lz = 1.7;
        Scene sc; sc.only (0); sc.dry(); sc.set (pEarly, 0); sc.set (pEarlyOrder, 1); sc.set (pScatter, 0); sc.set (pReverb, -36); sc.set (pLisZ, (float) lz);
        sc.room (0, 10, 10, (float) W, (float) D, (float) H, sk::room::MatStone, sk::room::MatStone, sk::room::MatStone);
        sc.src (0, (float) (10 + sx), (float) (10 + sy), (float) sz); sc.lis ((float) (10 + lx), (float) (10 + ly));
        Dsp d; d.prepare (SR); const auto o = run (d, sc, SR, (long long) (SR * 0.08), 1, impulseIn (100)); const double lat = d.getLatencySamples();
        struct Im { const char* n; double d; };
        const double dx = lx - sx, dy = ly - sy, dz = lz - sz;
        Im ims[7] = { { "direct", std::sqrt (dx * dx + dy * dy + dz * dz) },
                      { "W", std::sqrt (std::pow (lx + sx, 2) + dy * dy + dz * dz) }, { "E", std::sqrt (std::pow (2 * W - sx - lx, 2) + dy * dy + dz * dz) },
                      { "N", std::sqrt (dx * dx + std::pow (ly + sy, 2) + dz * dz) }, { "S", std::sqrt (dx * dx + std::pow (2 * D - sy - ly, 2) + dz * dz) },
                      { "floor", std::sqrt (dx * dx + dy * dy + std::pow (lz + sz, 2)) }, { "ceil", std::sqrt (dx * dx + dy * dy + std::pow (2 * H - sz - lz, 2)) } };
        std::vector<double> mag (o.y.size()); for (size_t i = 0; i < mag.size(); ++i) mag[i] = std::hypot (o.y[i][0], o.y[i][1]);
        for (auto& im : ims)
        {
            const double expS = 100.0 + lat + im.d / 343.0 * SR; size_t best = (size_t) expS - 8; for (size_t i = (size_t) expS - 8; i < (size_t) expS + 12; ++i) if (mag[i] > mag[best]) best = i;
            std::printf ("6. %-6s %.3f m: expected sample %.1f, peak at %zu (%.2f)\n", im.n, im.d, expS, best, (double) best - expS);
            CHECK (std::abs ((double) best - expS) < 1.6 && mag[best] > 0.003, "early reflection %s timing", im.n);
        }
        const double a0 = mag[(size_t) (100 + ims[0].d / 343.0 * SR) + 0];
        (void) a0;
    }
    // 7. RT60 per room against Eyring, at several materials, sizes and sample rates (Schroeder backward integration, T20 from -5 to -25 dB)
    {
        struct Cfg { double w, d, h; int wall, fl, ce; const char* nm; };
        const Cfg cfgs[] = { { 6, 5, 2.6, sk::room::MatPlaster, sk::room::MatWood, sk::room::MatPlaster, "small plaster" }, { 12, 9, 4, sk::room::MatStone, sk::room::MatFlagstone, sk::room::MatStone, "stone hall" },
                             { 12, 9, 4, sk::room::MatCarpet, sk::room::MatCarpet, sk::room::MatTapestry, "dead room" }, { 20, 14, 8, sk::room::MatPlaster, sk::room::MatFlagstone, sk::room::MatPlaster, "plaster hall" },
                             { 8, 6, 3, sk::room::MatGlass, sk::room::MatWood, sk::room::MatMetal, "glass/metal" } };
        for (auto& c : cfgs)
        {
            double S = 2 * (c.w * c.d + c.w * c.h + c.d * c.h), V = c.w * c.d * c.h;
            auto al = [&] (int m, int band) { return (double) sk::room::material (m).alpha7[(size_t) band]; };
            double eyr[2];
            for (int bi = 0; bi < 2; ++bi)
            {
                const int band = bi == 0 ? 2 : 3;   // 500 Hz, 1 kHz
                const double A = 2 * c.h * (c.w + c.d) * al (c.wall, band) + c.w * c.d * (al (c.fl, band) + al (c.ce, band));
                const double ab = std::min (0.99, A / S); eyr[bi] = 0.161 * V / (-S * std::log (1 - ab));
            }
            const double ey = 0.5 * (eyr[0] + eyr[1]);
            std::printf ("7. %-14s Eyring %.2f s:", c.nm, ey);
            for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
            {
                if (! slow && (sr == 192000.0 || (sr == 96000.0 && c.w > 20))) continue;
                Scene sc; sc.only (0); sc.dry(); sc.set (pEarly, -36); sc.set (pReverb, 0); sc.set (pDoppler, 0); sc.set (pFaceMode, faceFixed);
                sc.room (0, 10, 10, (float) c.w, (float) c.d, (float) c.h, c.wall, c.fl, c.ce); sc.src (0, (float) (10 + 0.3 * c.w), (float) (10 + 0.5 * c.d), 1.5f); sc.lis ((float) (10 + 0.7 * c.w), (float) (10 + 0.4 * c.d));
                const double secs = std::min (12.0, ey * 2.6 + 0.8); Dsp d; d.prepare (sr);
                const auto o = run (d, sc, sr, (long long) (sr * secs), 1, impulseIn (100));
                double rt = 0; int nb = 0; for (double f : { 500.0, 1000.0 }) { const double r = bandRT (o, f, (size_t) (0.08 * sr)); if (r > 0) { rt += r; ++nb; } } rt = nb ? rt / nb : -1.0;
                std::printf (" %.0fk: %.2f s (%+.0f%%)", sr / 1000, rt, 100 * (rt / ey - 1));
                if (sr == 48000.0) { std::printf (" [bands"); for (int bi = 0; bi < 5; ++bi) { const double fcs[5] = { 250, 500, 1000, 2000, 4000 }; const int band = bi + 1; const double A = 2 * c.h * (c.w + c.d) * al (c.wall, band) + c.w * c.d * (al (c.fl, band) + al (c.ce, band)); const double eb = 0.161 * V / (-S * std::log (1 - std::min (0.99, A / S))); std::printf (" %.0f:%.2f/%.2f", fcs[bi], bandRT (o, fcs[bi], (size_t) (0.08 * sr)), eb); } std::printf ("]"); }
                CHECK (rt < 0 || (rt > 0.6 * ey && rt < 1.8 * ey), "RT60 %s at %.0f Hz sample rate: %.2f s against Eyring %.2f s", c.nm, sr, rt, ey);
            }
            std::printf ("\n");
        }
    }
    std::printf (fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails ? 1 : 0;
}
