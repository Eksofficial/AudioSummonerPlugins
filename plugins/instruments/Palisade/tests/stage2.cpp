// Palisade, stage 2: the other materials, the rail and the circuit. stage2 check | stage2 levels | stage2 phrases <dir>
#include "common.h"
static const char* const kName[] = { "hide", "wood", "iron", "bamboo", "tongue", "circuit" };
static Skin mk (int m, double hz, double ring, double shape = 0, double body = 0.5, double buzz = 0, double range = 1) { Skin s; s.material = m; s.hz = hz; s.ring = ring; s.shape = shape; s.body = body; s.buzz = buzz; s.range = range; s.pressLoss = 0.6; return s; }
static Blow by (int k, double v, double stick, double soft = 1, double place = -1) { Blow b = bl (k, v, stick, place); b.soft = soft; return b; }
struct Hit { double at; int s; Blow b; };
struct Bend { double at; int s; double to, over; };
struct Song { std::vector<Skin> skin; std::vector<double> pan, gain; std::vector<Hit> h; std::vector<Bend> q; double rail = 0.3; Rng r; Song() { r.seed (6, 6); }
    void put (double t, int s, Blow b) { b.vel = std::clamp (b.vel + r.b() * 0.04, 0.05, 1.0); b.take = (std::uint32_t) h.size() + 1; h.push_back ({ 0.1 + t + r.b() * 0.003, s, b }); }
    void play (const std::string& f, double secs, double room)
    {
        const int sr = 48000; const size_t n = (size_t) ((secs + 0.1) * sr) / 16 * 16; Buf L (n), R (n), S (n); Row row; row.prepare (sr); row.setRail (rail); const int k = (int) skin.size(); struct B { double cur = 0, from = 0, to = 0, t0 = 0, over = 1; } b[8];
        for (int i = 0; i < k; ++i) row[i].setSkin (skin[(size_t) i]);
        std::vector<std::vector<int>> at (n); for (size_t i = 0; i < h.size(); ++i) if (const auto x = (size_t) (h[i].at * sr); x < n) at[x].push_back ((int) i);
        float buf[8][1]; float* y[8]; for (int i = 0; i < 8; ++i) y[i] = buf[i];
        for (size_t i = 0; i < n; ++i)
        {
            const double t = (double) i / sr; for (const auto& e : q) if ((size_t) ((e.at + 0.1) * sr) == i) { auto& c = b[e.s]; c.from = c.cur; c.to = e.to; c.t0 = t; c.over = std::max (0.002, e.over); }
            if (i % 16 == 0) for (int s = 0; s < k; ++s) { auto& c = b[s]; const double u = std::clamp ((t - c.t0) / c.over, 0.0, 1.0); c.cur = c.from + (c.to - c.from) * u * u * (3 - 2 * u); row[s].setPress (c.cur); }
            for (int e : at[i]) row[h[(size_t) e].s].strike (h[(size_t) e].b);
            row.render (y, 1); for (int s = 0; s < k; ++s) { const double a = (pan[(size_t) s] + 1) * kPi / 4, v = buf[s][0] * gain[(size_t) s]; L[i] += v * std::cos (a); R[i] += v * std::sin (a); S[i] += v; }
        }
        finish (f, L, R, S, secs, room);
    } };
static double hz (double midi) { return 440 * std::exp2 ((midi - 69) / 12); }

static void woodSong (const std::string& d)
{   // claves in son, two woodblocks answering, a log drum under them
    Song s; const double e = 60.0 / 110 / 2; s.skin = { mk (wood, 2480, 0.16, 0, 0.1), mk (wood, 830, 0.10, 0, 0.9), mk (wood, 620, 0.12, 0, 0.9), mk (wood, hz (50), 0.55, 1, 0.7), mk (wood, hz (55), 0.5, 1, 0.7), mk (wood, hz (57), 0.45, 1, 0.7), mk (wood, hz (62), 0.4, 1, 0.7) }; s.pan = { 0.3, -0.5, -0.35, -0.1, 0.05, 0.15, 0.3 }; s.gain = { 0.55, 0.8, 0.85, 1.3, 1.3, 1.25, 1.2 };
    for (int b = 0; b < 4; ++b) { const double o = b * 16; for (double x : { 0.0, 3.0, 6.0, 10.0, 12.0 }) s.put ((o + x) * e, 0, by (open, 0.8, 1));
        if (b) for (int i = 0; i < 16; ++i) { static constexpr int p[16] = { 1, 0, 1, 2, 0, 1, 0, 2, 1, 0, 2, 0, 1, 1, 0, 2 }; if (p[i]) s.put ((o + i) * e, p[i], by (i % 5 == 2 ? slap : open, i % 4 ? 0.55 : 0.75, 1)); }
        if (b > 1) for (int i = 0; i < 16; ++i) { static constexpr int p[16] = { 3, 0, 0, 4, 0, 5, 0, 0, 6, 0, 5, 4, 0, 3, 0, 4 }; if (p[i]) s.put ((o + i) * e, p[i], by (open, i % 8 ? 0.7 : 0.85, 1, 3.5)); } }
    s.put (64 * e, 3, by (open, 0.9, 1, 3.5)); s.put (64 * e, 0, by (open, 0.8, 1)); s.play (d + "/1_wood.wav", 64 * e + 1.2, 0.2);
}
static void ironSong (const std::string& d)
{   // a cowbell keeps time, two agogos talk, a bell ends it
    Song s; const double e = 60.0 / 116 / 2; s.skin = { mk (iron, 560, 0.35, 0, 0.3), mk (iron, 880, 0.7, 0.35, 0.1), mk (iron, 1175, 0.6, 0.35, 0.1), mk (iron, hz (69), 3.2, 1, 0) }; s.pan = { -0.25, 0.25, 0.4, 0 }; s.gain = { 1, 0.85, 0.8, 0.8 };
    for (int b = 0; b < 7; ++b) { const double o = b * 8; for (int i = 0; i < 8; ++i) if (i % 2 == 0 || b % 2) s.put ((o + i) * e, 0, by (i % 4 == 0 ? open : i % 2 ? mute : slap, i % 4 == 0 ? 0.8 : 0.5, 1, 1.4));
        if (b > 1) { static constexpr int p[2][8] = { { 2, 0, 2, 1, 0, 1, 1, 0 }, { 2, 2, 0, 1, 0, 1, 0, 1 } }; for (int i = 0; i < 8; ++i) if (p[b % 2][i]) s.put ((o + i) * e, p[b % 2][i], by (open, i % 3 ? 0.6 : 0.8, 1)); } }
    s.put (56 * e, 3, by (open, 0.85, 1, 2)); s.put (56 * e, 0, by (open, 0.7, 1)); s.play (d + "/2_iron.wav", 56 * e + 3.0, 0.2);
}
static void bambooSong (const std::string& d)
{   // tubes in a minor pentatonic, and a jar whose mouth the hand opens and shuts
    Song s; const double e = 60.0 / 96 / 4; s.skin = { mk (bamboo, hz (57), 0.32), mk (bamboo, hz (60), 0.3), mk (bamboo, hz (62), 0.28), mk (bamboo, hz (64), 0.27), mk (bamboo, hz (67), 0.25), mk (bamboo, hz (69), 0.23), mk (bamboo, hz (38), 0.6, 1, 0.5, 0, 9), mk (bamboo, hz (50), 0.3, 1, 0.5) }; s.pan = { -0.5, -0.3, -0.1, 0.1, 0.3, 0.5, 0, 0.1 }; s.gain = { 0.85, 0.85, 0.85, 0.85, 0.8, 0.8, 1.5, 0.9 };
    static constexpr int p[4][16] = { { 1, 0, 3, 4, 0, 6, 0, 4, 5, 0, 4, 0, 3, 0, 2, 0 }, { 1, 0, 3, 0, 4, 5, 0, 6, 0, 5, 0, 4, 3, 4, 0, 2 }, { 6, 0, 5, 6, 0, 4, 0, 5, 3, 0, 4, 0, 2, 3, 0, 1 }, { 1, 2, 3, 4, 5, 0, 6, 0, 6, 5, 0, 3, 0, 2, 0, 3 } };
    for (int b = 0; b < 4; ++b) { const double o = b * 16; for (int i = 0; i < 16; ++i) if (p[b][i]) s.put ((o + i) * e, p[b][i] - 1, by (i % 7 == 5 ? slap : open, i % 4 ? 0.6 : 0.8, 0.6, 2)); for (double x : { 0.0, 6.0, 10.0 }) { const double t = (o + x) * e; s.q.push_back ({ t - 0.02, 6, x == 6 ? 0.6 : 0.0, 0.01 }); s.put (t, 6, by (bass, 0.85, 0)); s.q.push_back ({ t + 0.04, 6, x == 6 ? 0.0 : 0.8, 0.18 }); } s.put ((o + 4) * e, 7, by (slap, 0.7, 0)); s.put ((o + 12) * e, 7, by (slap, 0.8, 0)); s.put ((o + 14) * e, 7, by (mute, 0.5, 0)); }
    s.put (64 * e, 0, by (open, 0.8, 0.6, 2)); s.q.push_back ({ 64 * e - 0.02, 6, 0, 0.01 }); s.put (64 * e, 6, by (bass, 0.95, 0)); s.q.push_back ({ 64 * e + 0.05, 6, 1, 0.3 }); s.play (d + "/3_bamboo.wav", 64 * e + 1.4, 0.2);
}
static void tongueSong (const std::string& d)
{   // a kalimba with its buzz, and the same tune on a steel tongue drum with the rail wide open
    Song s; const double e = 60.0 / 92 / 4; static constexpr int note[8] = { 60, 64, 67, 69, 71, 72, 74, 76 }; static constexpr int p[2][16] = { { 1, 0, 3, 5, 0, 6, 0, 4, 0, 3, 2, 0, 3, 0, 0, 5 }, { 1, 0, 4, 6, 0, 8, 0, 7, 6, 0, 4, 0, 3, 2, 0, 0 } };
    for (int part = 0; part < 2; ++part)
    {
        Song t; t.rail = part ? 1.0 : 0.35; for (int i = 0; i < 8; ++i) { t.skin.push_back (part ? mk (tongue, hz (note[i] - 5), 2.6, 1, 0.3) : mk (tongue, hz (note[i]), 1.1, 0, 0.6, i % 3 == 0 ? 0.7 : 0.35)); t.pan.push_back (-0.5 + i / 7.0); t.gain.push_back (1); }
        for (int b = 0; b < 3; ++b) for (int i = 0; i < 16; ++i) if (const int k = p[b % 2][i]) { t.put ((b * 16 + i) * e, k - 1, by (open, i % 4 ? 0.6 : 0.8, part ? 1 : 0.4, part ? 3 : 1, part ? 0.8 : 0.95)); if (i % 8 == 0) t.put ((b * 16 + i) * e, 0, by (open, 0.6, part ? 1 : 0.4, part ? 3 : 1, 0.9)); }
        t.play (d + (part ? "/5_tongue_drum.wav" : "/4_kalimba.wav"), 48 * e + 2.2, 0.2);
    }
}
static void circuitSong (const std::string& d)
{
    Song s; const double e = 60.0 / 118 / 4; s.rail = 0; s.skin = { mk (circuit, 110, 0.35, 0, 0), mk (circuit, 165, 0.3, 0, 0), mk (circuit, 247, 0.25, 0, 0), mk (circuit, 562, 0.3, 0.5, 0), mk (circuit, 196, 0.22, 1, 0), mk (circuit, 880, 0.08, 0.25, 0) }; s.pan = { -0.3, 0, 0.3, 0.15, -0.4, 0.5 }; s.gain = { 1.1, 1, 0.9, 0.5, 0.6, 0.5 };
    static constexpr int p[2][16] = { { 1, 0, 0, 3, 0, 2, 0, 0, 1, 0, 3, 0, 2, 0, 3, 3 }, { 1, 0, 2, 0, 0, 3, 0, 3, 1, 0, 0, 2, 0, 3, 2, 0 } };
    for (int b = 0; b < 4; ++b) for (int i = 0; i < 16; ++i) { const double t = (b * 16 + i) * e; if (const int k = p[b % 2][i]) s.put (t, k - 1, by (i % 5 == 3 ? slap : open, i % 4 ? 0.65 : 0.85, 0)); if (b && i % 4 == 2) s.put (t, 3, by (i % 8 == 6 ? mute : open, 0.7, 0)); if (b > 1 && (i == 7 || i == 15)) s.put (t, 4, by (open, 0.8, 0)); if (b > 1 && i % 3 == 1) s.put (t, 5, by (open, 0.5 + 0.03 * i, 0)); }
    s.put (64 * e, 0, by (open, 0.9, 0)); s.put (64 * e, 4, by (slap, 0.9, 0)); s.play (d + "/6_circuit.wav", 64 * e + 1.0, 0.16);
}
static void mixedSong (const std::string& d)
{   // one window: two congas, a clave, a cowbell, a tube, a tongue, a talking drum, a blip
    Song s; const double e = 60.0 / 104 / 4; Skin lo, hi, talk; lo.hz = 185; lo.ring = 0.65; hi.hz = 247; hi.ring = 0.5; talk.hz = 147; talk.ring = 0.75; talk.loaded = 0.15; talk.range = 12; talk.pressLoss = 0.35;
    s.skin = { lo, hi, mk (wood, 2300, 0.15, 0, 0.1), mk (iron, 587, 0.3, 0, 0.3), mk (bamboo, hz (62), 0.3), mk (tongue, hz (74), 1.0, 0, 0.6, 0.4), talk, mk (circuit, 740, 0.09, 0.3, 0) }; s.pan = { -0.2, 0.2, 0.45, -0.45, -0.6, 0.6, 0, 0.7 }; s.gain = { 1.1, 1.1, 0.35, 0.45, 0.7, 0.6, 0.8, 0.35 }; s.rail = 0.5;
    for (int b = 0; b < 6; ++b)
    {
        const double o = b * 16; auto T = [&] (double i) { return (o + i) * e; };
        for (int i = 0; i < 16; ++i) { static constexpr int k[16] = { 4, 0, 3, 0, 2, 0, 3, 0, 4, 0, 3, 0, 1, 0, 1, 0 }; if (k[i]) s.put (T (i), 0, by (k[i] == 4 ? bass : k[i] == 3 ? mute : k[i] == 2 ? slap : open, k[i] == 3 ? 0.45 : 0.8, 0)); }
        if (b > 0) for (double x : { 0.0, 3.0, 6.0, 10.0, 12.0 }) s.put (T (x), 2, by (open, 0.7, 1)); if (b > 0) { s.put (T (7), 1, by (open, 0.75, 0)); s.put (T (11), 1, by (slap, 0.8, 0)); if (b % 2) { s.put (T (14.5), 1, by (open, 0.7, 0)); s.put (T (15), 1, by (open, 0.8, 0)); } }
        if (b > 1) for (int i = 0; i < 16; i += 4) s.put (T (i), 3, by (i % 8 ? mute : open, 0.65, 1, 1.4)); if (b > 1) for (int i : { 2, 5, 9, 13 }) s.put (T (i), 4, by (open, 0.65, 0.6, 2));
        if (b > 2) { static constexpr int t[2][4] = { { 0, 3, 8, 14 }, { 2, 6, 9, 11 } }; for (int i : t[b % 2]) s.put (T (i), 5, by (open, 0.7, 0.4, 1, 0.95)); for (int i : { 1, 7, 10 }) s.put (T (i), 7, by (open, 0.6, 0)); }
        if (b > 3) { double at = 4; for (double to : { 0.7, 0.2, 1.0 }) { s.q.push_back ({ T (at) - 0.03, 6, to > 0.5 ? 0.1 : 0.8, 0.02 }); s.put (T (at), 6, by (open, 0.75, 0.85, 1, 0.35)); s.q.push_back ({ T (at) + 0.04, 6, to, 0.2 }); at += 4; } }
    }
    s.put (96 * e, 0, by (open, 0.95, 0)); s.put (96 * e, 1, by (slap, 0.9, 0)); s.put (96 * e, 5, by (open, 0.8, 0.4, 1, 0.95)); s.put (96 * e, 3, by (open, 0.7, 1, 1.4)); s.play (d + "/7_mixed_row.wav", 96 * e + 1.8, 0.2);
}
static void levels() { for (int m = 0; m < kNumMaterials; ++m) for (int k = 0; k < 4; ++k) { const Skin s = mk (m, m == iron ? 560 : m == wood ? 620 : 220, 0.5); auto x = one (48000, s, by (k, 0.8, m == wood || m == iron ? 1 : 0), 1.0); double pk = 0; for (double v : x) pk = std::max (pk, std::abs (v)); std::printf ("%-8s %s  peak %.3f  rms %.4f  centre %5.0f Hz  20 dB down after %3.0f ms\n", kName[m], k == 0 ? "open" : k == 1 ? "edge" : k == 2 ? "held" : "flat", pk, rms (x, 48000, 0, 0.2), centroid (x, 48000), fall (x, 48000) * 1000); } }

static void checks()
{
    { double worst = 0; for (double sr : { 44100.0, 48000.0, 96000.0 }) for (int m = wood; m < kNumMaterials; ++m) for (double S : { 0.0, 1.0 }) for (double f : { 110.0, 440.0, 1760.0 }) { if (m == circuit && S > 0) continue; auto x = one (sr, mk (m, f, 2.5, S, 0), bl (open, 0.5), 1.4); double best = 0, at = 0; for (double c = -20; c <= 20; c += 0.5) { const double p = power (x, sr, f * std::exp2 (c / 1200), 0.4, 1.4); if (p > best) { best = p; at = c; } } if (std::abs (at) > worst) { worst = std::abs (at); if (worst > 3) std::printf ("      %s %g at %g Hz: %g\n", kName[m], S, f, at); } } check (worst <= 3, "every material on its note, 110 to 1760 Hz, three rates (cents off)", worst); }
    for (int m = wood; m < circuit; ++m) { const Skin s = mk (m, 440, 0.5); auto o = one (48000, s, bl (open, 0.8), 1), e = one (48000, s, bl (slap, 0.8), 1), h = one (48000, s, bl (mute, 0.8), 1); check (centroid (e, 48000) > 1.02 * centroid (o, 48000), (std::string (kName[m]) + ": the edge is brighter (times)").c_str(), centroid (e, 48000) / centroid (o, 48000)); check (fall (h, 48000) < 0.6 * fall (o, 48000), "      held is shorter", fall (h, 48000) / fall (o, 48000)); }
    {   // the rail
        auto hum = [] (double rail, double other) { Row r; r.prepare (48000); r.setRail (rail); r[0].setSkin (mk (tongue, 440, 1.5)); r[1].setSkin (mk (tongue, other, 1.5)); float b[8][64]; float* y[8]; for (int i = 0; i < 8; ++i) y[i] = b[i]; r[0].strike (bl (open, 0.8)); double e = 0; for (int i = 0; i < 1000; ++i) { r.render (y, 64); for (int t = 0; t < 64; ++t) e += b[1][t] * b[1][t]; } return std::sqrt (e / 64000); };
        const double same = hum (1, 440), off = hum (1, 466); check (same > 4 * off && same > 1e-4, "a stake on the same note hums, one beside it hardly (times)", same / off); check (hum (0, 440) == 0, "with the rail shut nothing passes", 0);
        Row r; r.prepare (48000); r.setRail (1); for (int i = 0; i < 8; ++i) r[i].setSkin (mk (tongue, 440, 8, 1, 1)); float b[8][480]; float* y[8]; for (int i = 0; i < 8; ++i) y[i] = b[i]; for (int i = 0; i < 8; ++i) r[i].strike (bl (open, 1)); double early = 0, late = 0; for (int i = 0; i < 3000; ++i) { r.render (y, 480); double e = 0; for (int s = 0; s < 8; ++s) for (int t = 0; t < 480; ++t) e += b[s][t] * b[s][t]; if (i > 20 && i < 120) early += e; if (i >= 2900) late += e; } check (late < early * 1e-3, "eight alike with the rail open: they still die away (dB in 30 s)", 10 * std::log10 (late / early));
    }
    {   // block sizes
        auto run = [] (int mode) { Row r; r.prepare (48000); r.setRail (0.6); for (int i = 0; i < 8; ++i) r[i].setSkin (mk (i % 6, 200 + 60 * i, 0.6, i / 7.0, 0.5, i % 2 * 0.5)); Rng d; d.seed (3, (std::uint32_t) mode); std::vector<float> o; float b[8][700]; float* y[8]; for (int i = 0; i < 8; ++i) y[i] = b[i]; int at = 0, next = 0; while (at < 48000) { if (at == next) { r[next / 3001 % 8].strike (bl (next / 3001 % 4, 0.8)); next += 3001; } int n = mode == 0 ? 1 : mode == 1 ? 512 : 1 + (int) (d.u() * 699); n = std::min ({ n, next - at, 48000 - at }); r.render (y, n); for (int t = 0; t < n; ++t) { float a = 0; for (int s = 0; s < 8; ++s) a += b[s][t]; o.push_back (a); } at += n; } return o; };
        const auto a = run (0); check (a == run (1) && a == run (2), "any block size gives the very same samples", 1);
    }
    {   // anything at all
        Rng r; r.seed (12, 8); int bad = 0, silent = 0; double top = 0; for (int q = 0; q < 60; ++q) { const double sr = q % 3 == 0 ? 44100 : q % 3 == 1 ? 48000 : 96000; Row w; w.prepare (sr); w.setRail (r.u()); for (int i = 0; i < 8; ++i) { Skin s = mk ((int) (r.u() * 6), 40 * std::pow (60.0, r.u()), 0.03 + 5 * r.u() * r.u(), r.u(), r.u(), r.u(), 12 * r.u()); s.dark = 0.4 + r.u() * 1.2; w[i].setSkin (s); } float b[8][256]; float* y[8]; for (int i = 0; i < 8; ++i) y[i] = b[i]; double p[8] {}; int hit[8] {}; for (int i = 0; i < (int) (sr * 1.5) / 256; ++i) { if (i % 12 == 0) { const int s = (int) (r.u() * 8); w[s].strike (by ((int) (r.u() * 4), 0.1 + 0.9 * r.u(), r.u() < 0.5 ? 0 : r.u(), 0.5 + 3 * r.u(), r.u() < 0.5 ? -1 : r.u())); hit[s] = 1; } if (i % 9 == 0) w[(int) (r.u() * 8)].setPress (r.u()); w.render (y, 256); for (int s = 0; s < 8; ++s) for (float v : b[s]) { if (! std::isfinite (v)) ++bad; p[s] = std::max (p[s], (double) std::abs (v)); } } for (int s = 0; s < 8; ++s) { silent += hit[s] && p[s] < 1e-3; top = std::max (top, p[s]); } }
        check (bad == 0, "60 random rows: no bad samples", bad); check (silent == 0, "none silent", silent); check (top < 14, "loudest (the limiter comes with stage 4)", top);
    }
    for (int m = 0; m <= kNumMaterials; ++m) { Row w; w.prepare (48000); w.setRail (0.5); for (int i = 0; i < 8; ++i) w[i].setSkin (mk (m == kNumMaterials ? i % 6 : m, 180 + 40 * i, 0.6)); float b[8][256]; float* y[8]; for (int i = 0; i < 8; ++i) y[i] = b[i]; const auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < 188 * 4; ++i) { if (i % 23 == 0) for (int s = 0; s < 8; ++s) w[s].strike (bl (i / 23 % 4, 0.8)); w.render (y, 256); } const double c = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / (188 * 4 * 256 / 48000.0) * 100; check (c < 10, (std::string ("CPU, all eight struck eight times a second, ") + (m == kNumMaterials ? "mixed" : kName[m])).c_str(), c); }
}
int main (int n, char** a)
{
    const std::string what = n > 1 ? a[1] : "check", dir = n > 2 ? a[2] : ".";
    if (what == "check") checks();
    if (what == "levels") levels();
    if (what == "phrases") { woodSong (dir); ironSong (dir); bambooSong (dir); tongueSong (dir); circuitSong (dir); mixedSong (dir); }
    std::printf ("%s: %d failed\n", what.c_str(), failed); return failed > 0;
}
