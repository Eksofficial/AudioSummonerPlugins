// Offline test for Sporedom's picture (plain C++, no JUCE).
//   g++ -std=c++17 -O2 -Wall -Wextra -I plugins/cantrips/Sporedom/Source plugins/cantrips/Sporedom/tests/sporedom_art_test.cpp -o sporedom_art_test && ./sporedom_art_test <outdir>
// Grows a village for an hour, renders frames at several moments, seasons and weathers to <outdir>/*.ppm (convert them with any
// viewer or PIL), and checks that drawing stays inside the buffer, is deterministic, and is quick enough.

#include "SporedomArt.h"
#include <chrono>
#include <cstdio>
#include <string>

using namespace spda;

static void savePpm (const std::string& path, const std::vector<Col>& px)
{
    FILE* f = fopen (path.c_str(), "wb"); if (! f) return;
    fprintf (f, "P6\n%d %d\n255\n", W, H);
    for (Col c : px) { unsigned char b[3] = { (unsigned char) cr (c), (unsigned char) cg (c), (unsigned char) cb (c) }; fwrite (b, 1, 3, f); }
    fclose (f);
}

int main (int argc, char** argv)
{
    const std::string dir = argc > 1 ? argv[1] : ".";
    int fails = 0;
    auto check = [&] (bool ok, const std::string& w) { std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", w.c_str()); if (! ok) ++fails; };

    spd::Sim sim; sim.reset (7u); spd::In in; in.seasonLen = 240.0;
    Art art; std::vector<Col> out; double t = 0; double worstMs = 0; bool allOpaque = true;
    auto frame = [&] (const char* name, bool storm = false, bool fest = false)
    {
        spd::View v; sim.fillView (v); if (storm) v.storm = 1.0f; if (fest) v.festival = 1.0f;
        const double day = v.dayT > 0.78f ? 0.62 : 1.0;
        const auto t0 = std::chrono::steady_clock::now();
        art.render (v, t, day, out, true);
        worstMs = std::fmax (worstMs, std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count());
        for (Col c : out) if ((c >> 24) != 0xffu) allOpaque = false;
        savePpm (dir + "/" + name + ".ppm", out);
    };
    frame ("t000_start");
    long step = 0;
    const char* names[] = { "t010min", "t020min", "t030min", "t040min", "t050min", "t060min" };
    for (int m = 0; m < 6; ++m)
    {
        for (long i = 0; i < 6000; ++i, ++step) { sim.step (in); t += 0.1; }
        frame (names[m]);
    }
    // a frame of every season at the full village, plus a storm and a festival, plus a night
    for (int s = 0; s < 4; ++s)
    {
        spd::State st = sim.state(); st.season = s; st.out.season = s; st.seasonT = 10.0; st.out.seasonT = 0.1f;
        spd::Sim tmp; tmp.adopt (st);
        spd::View v; tmp.fillView (v); art.render (v, t, 1.0, out, true);
        char nm[64]; std::snprintf (nm, sizeof (nm), "season%d", s); savePpm (dir + "/" + nm + ".ppm", out);
    }
    frame ("storm", true); frame ("festival", false, true);
    {
        spd::State st = sim.state(); st.dayT = 0.9; spd::Sim tmp; tmp.adopt (st); spd::View v; tmp.fillView (v);
        art.render (v, t, 0.62, out, true); savePpm (dir + "/night.ppm", out);
    }
    check (allOpaque, "every pixel is opaque");

    // determinism
    {
        spd::View v; sim.fillView (v); std::vector<Col> a, b; Art x, y; x.render (v, 12.5, 1.0, a, true); y.render (v, 12.5, 1.0, b, true);
        check (a == b, "the same village at the same moment draws the same picture");
    }
    // cost: a still change (a season, a building) versus an ordinary frame
    {
        spd::View v; sim.fillView (v); Art x; std::vector<Col> o;
        auto t0 = std::chrono::steady_clock::now(); x.render (v, 1.0, 1.0, o, true);
        const double first = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
        t0 = std::chrono::steady_clock::now(); for (int i = 0; i < 100; ++i) x.render (v, 1.0 + i * 0.05, 1.0, o, true);
        const double each = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count() / 100.0;
        std::printf ("      first frame (draws the still picture) %.1f ms, an ordinary frame %.2f ms (at 20 fps: %.1f%% of one core)\n", first, each, each * 20.0 / 10.0);
        check (each < 8.0, "an ordinary frame costs under 8 ms");
        check (first < 60.0, "redrawing the still picture costs under 60 ms");
    }
    // a hostile view must not crash (out-of-range positions and layers)
    {
        spd::View v; sim.fillView (v); for (auto& p : v.v) { p.x = -500.0f; p.layer = 2; } v.v[0].x = 1.0e6f; v.v[1].layer = 0; v.v[1].x = 1.0e6f; v.pairA[0] = 0; v.pairB[0] = 1;
        for (int i = 0; i < spd::kMaxThing; ++i) { v.progress[i] = (i % 3) * 0.7f; v.damage[i] = 2.0f; }
        Art x; std::vector<Col> o; x.render (v, 3.0, 0.5, o, true);
        check (o.size() == (size_t) (W * H), "out-of-range folk and states are drawn without harm");
    }
    std::printf ("%d failure(s)\n", fails);
    return fails ? 1 : 0;
}
