// Chisel 1.29.0: Make room (tracks found by name), the EQ switch, the curve the window draws, and Learn's 10 dB limit.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console/Chisel/Source plugins/console/Chisel/tests/t_room.cpp
#include "ChiselLearn.h"
#include <cstdio>
#include <random>
#include <thread>
using namespace rkn;
static int fails = 0, n = 0;
static void check (bool c, const char* m) { ++n; std::printf ("%s %s\n", c ? "ok  " : "FAIL", m); if (! c) ++fails; }
struct Rig
{
    Multi d; float v[kNumParams]; double SR;
    explicit Rig (double sr = 48000.0) : SR (sr) { d.prepare (SR); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; v[pCompOn] = 0; d.setParams (v); }
    void set (int p, float x) { v[p] = x; d.setParams (v); }
    Multi::View view() const { Multi::View w; d.fillView (w); return w; }
};
static double tone (Rig& r, double hz, double secs = 0.4)                    // the gain at hz, dB
{
    double o[8], ei = 0, eo = 0; const long N = (long) (r.SR * secs);
    for (long i = 0; i < N; ++i) { const double x = 0.05 * std::sin (6.283185307179586 * hz * i / r.SR); r.d.process (x, x, o); if (i > N / 2) { ei += x * x; eo += o[0] * o[0]; } }
    return 10.0 * std::log10 (eo / ei);
}
// run two plugins side by side in real time steps (the block's clock is the wall clock)
static void both (Rig& a, double fa, double ga, Rig& b, double fb, double gb, double secs)
{
    double o[8]; const long N = (long) (a.SR * secs);
    for (long i = 0; i < N; ++i)
    {
        const double xa = ga * std::sin (6.283185307179586 * fa * i / a.SR), xb = gb * std::sin (6.283185307179586 * fb * i / a.SR);
        a.d.process (xa, xa, o); b.d.process (xb, xb, o);
    }
}
static float deepest (const Multi::View& w) { float m = 0; for (float c : w.carveCut) m = std::max (m, c); return m; }

int main()
{
    // 1. the EQ switch
    {
        Rig r; r.set (pG (2), 9.0f); r.set (pF (2), 1000.0f); r.set (pHP, 200.0f); r.set (pLP, 5000.0f);
        const double on = tone (r, 1000.0), lo = tone (r, 50.0); r.set (pEqOn, 0.0f); tone (r, 1000.0, 0.1);
        const double off = tone (r, 1000.0), lo2 = tone (r, 50.0), hi2 = tone (r, 15000.0);
        check (on > 8.0 && lo < -15.0 && std::abs (off) < 0.02 && std::abs (lo2) < 0.02 && std::abs (hi2) < 0.02, "off: the nodes and both cuts are out");
        r.set (pEqOn, 1.0f); tone (r, 1000.0, 0.2); check (std::abs (tone (r, 1000.0) - on) < 0.01, "on again: the same EQ");
        double o[8], prev = 0, step = 0, base = 0; Rig q; q.set (pG (2), 9.0f);
        for (long i = 0; i < 96000; ++i) { if (i == 40000) q.set (pEqOn, 0.0f); if (i == 60000) q.set (pEqOn, 1.0f); const double x = 0.05 * std::sin (6.283185307179586 * 1000.0 * i / 48000.0); q.d.process (x, x, o); const double d = std::abs (o[0] - prev); prev = o[0]; if (i > 20000 && i < 39000) base = std::max (base, d); if (i >= 39000) step = std::max (step, d); }
        check (step < base * 1.05, "it fades: no step at the switch");
    }
    // 2. the curve the window draws is what is heard, at every rate: nodes, low and high cut, an auto cut at work, Make room
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        Rig r (sr); r.set (pHP, 60.0f); r.set (pLP, 15000.0f); r.set (pG (1), -5.0f); r.set (pG (3), 6.0f); r.set (pF (3), 9000.0f); r.set (pTypeBase + 5, 2.0f); r.set (pG (5), 4.0f);
        double worst = 0; for (double f : { 80.0, 250.0, 1000.0, 5000.0, 9000.0, 14000.0, 18000.0 }) { const double m = tone (r, f, 0.3); const auto w = r.view(); float l[kNumParams]; std::memcpy (l, r.v, sizeof l); Dsp::liveNodes (l, w); worst = std::max (worst, std::abs (m - Dsp::liveDb (l, w, f))); }
        std::printf ("     %.0f Hz: worst %.3f dB\n", sr, worst); check (worst < 0.1, "the drawn curve is the measured one");
    }
    {   // an auto cut that works while a ring sounds: freeze it in the middle of the ring and compare the drawn cut with the measured one
        Rig r; r.set (pHelper0, 2000.0f); r.set (pHelper0 + 1, 3.0f); r.set (pHelper0 + 2, -9.0f); double o[8], ei = 0, eo = 0; std::mt19937 g (3); std::uniform_real_distribution<double> u (-0.05, 0.05); Bq a, b; a.c = b.c = bandpass (48000.0, 2000.0, 8.0); double drawn = 0; int m = 0;
        for (long i = 0; i < 48000 * 6; ++i)
        {
            const double t = i / 48000.0, ph = std::fmod (t, 1.5), x = u (g) + (ph < 0.3 ? 0.3 * std::sin (6.283185307179586 * 2000.0 * t) : 0.0); r.d.process (x, x, o);
            const double ya = a.process (x), yb = b.process (o[0]);
            if (t > 4.5 && ph > 0.15 && ph < 0.28) { ei += ya * ya; eo += yb * yb; if (i % 480 == 0) { const auto w = r.view(); float l[kNumParams]; std::memcpy (l, r.v, sizeof l); Dsp::liveNodes (l, w); drawn += Dsp::liveDb (l, w, 2000.0); ++m; } }
        }
        std::printf ("     auto cut: drawn %.2f, measured %.2f dB\n", drawn / m, 10.0 * std::log10 (eo / ei)); check (drawn / m < -5.0 && std::abs (drawn / m - 10.0 * std::log10 (eo / ei)) < 0.5, "an auto cut at work is in the curve");
    }
    // 3. Make room
    {
        auto gtr = std::make_unique<Rig>(), vox = std::make_unique<Rig>();
        auto& G = *gtr->d.roomClient(); auto& V = *vox->d.roomClient();
        const uint64_t base = (uint64_t) Link::nowMs() * 1000 + 17;
        G.beat (base + 1, 0, "Guitars"); V.beat (base + 2, 0, "Vocal");
        bool seen = false; for (auto& o : G.others()) if (o.id == base + 2 && o.name == "Vocal") seen = true;
        bool me = false; for (auto& o : G.others()) if (o.id == base + 1) me = true;
        check (seen && ! me, "the list has the other track by name, and not this one");
        gtr->set (pCarveMode, 2); gtr->set (pCarveSlot, 6); both (*gtr, 3000, 0.1, *vox, 3000, 0.2, 0.2);
        check (deepest (gtr->view()) < 0.01f, "nothing is picked: nothing is cut");
        G.setPartners ({ { base + 2, "" } }); both (*gtr, 3000, 0.1, *vox, 3000, 0.2, 1.0);
        auto w = gtr->view(); std::printf ("     deepest cut %.2f dB at depth 50\n", deepest (w));
        check (deepest (w) > 8.0f && w.carveLive && w.roomLive[0], "it makes room for the picked track");
        check (deepest (vox->view()) < 0.01f, "the other track is not touched and needs no setting");
        check (G.partners()[0].name == "Vocal", "the partner's name is kept for the session");
        { double o[8], ei = 0, eo = 0; const auto s = gtr->view(); for (int i = 0; i < 4800; ++i) { const double x = 0.1 * std::sin (6.283185307179586 * 3000.0 * i / 48000.0); gtr->d.process (x, x, o); if (i > 1000) { ei += x * x; eo += o[0] * o[0]; } }
          float l[kNumParams]; std::memcpy (l, gtr->v, sizeof l); Dsp::liveNodes (l, s); const double m = 10.0 * std::log10 (eo / ei), dr = Dsp::liveDb (l, s, 3000.0); std::printf ("     room: drawn %.2f, measured %.2f dB\n", dr, m); check (std::abs (m - dr) < 0.5, "what it gives up is in the curve"); }
        V.beat (base + 2, 0, "Lead Vocal"); G.beat (base + 1, 0, "Guitars"); check (G.partners()[0].name == "Lead Vocal", "a renamed track is followed");
        // Lock Randomness copies a clean engine over this one: its place and its partner stay
        { Multi clean; clean.prepare (48000.0); const auto* before = gtr->d.roomClient().get(); gtr->d = clean; gtr->d.setParams (gtr->v); both (*gtr, 3000, 0.1, *vox, 3000, 0.2, 1.0); check (gtr->d.roomClient().get() == before && deepest (gtr->view()) > 8.0f, "a restart keeps the link"); }
        // two that pick each other settle, and stay finite
        vox->set (pCarveMode, 2); V.setPartners ({ { base + 1, "" } }); both (*gtr, 3000, 0.1, *vox, 3000, 0.1, 1.0);
        check (deepest (gtr->view()) <= 9.01f && deepest (vox->view()) <= 9.01f, "two that pick each other stay inside the depth"); vox->set (pCarveMode, 0);
        // the project is open twice: the copies find each other
        {
            Rig g2, v2; auto& G2 = *g2.d.roomClient(); auto& V2 = *v2.d.roomClient(); G2.setPartners ({ { base + 2, "Lead Vocal" } }); G2.beat (base + 11, base + 1, "Guitars");
            check (G2.partners()[0].id == base + 2, "a copied track alone still makes room for the first vocal"); V2.beat (base + 12, base + 2, "Lead Vocal"); G2.beat (base + 11, base + 1, "Guitars");
            check (G2.partners()[0].id == base + 12 && G.partners()[0].id == base + 2, "a project open twice: each guitar has its own vocal");
        }
        // three tracks, an unnamed one, a picked track that goes away, this one picked by mistake
        Rig third; third.d.roomClient()->beat (base + 3, 0, ""); bool unn = false; for (auto& o : G.others()) if (o.id == base + 3 && o.name.rfind ("Chisel ", 0) == 0) unn = true; check (unn, "a track without a name is Chisel and a number");
        G.setPartners ({ { base + 1, "" }, { base + 2, "" }, { base + 3, "" } }); check (! G.found (0) && G.found (1) && G.found (2), "never itself; three partners");
        G.setPartners ({ { base + 2, "Lead Vocal" } }); vox.reset(); G.beat (base + 1, 0, "Guitars"); check (! G.found (0) && G.partners()[0].name == "Lead Vocal", "a removed track: not found, its name is kept");
        std::this_thread::sleep_for (std::chrono::milliseconds (600)); both (*gtr, 3000, 0.1, third, 3000, 0.1, 1.5); check (deepest (gtr->view()) < 0.05f, "and the cut lets go");
        // the letters of before, with no partner picked
        Rig s, rcv; s.set (pCarveMode, 1); s.set (pCarveSlot, 5); rcv.set (pCarveMode, 2); rcv.set (pCarveSlot, 5); both (rcv, 3000, 0.1, s, 3000, 0.2, 1.0); check (deepest (rcv.view()) > 8.0f && ! rcv.view().roomLive[0], "an old pair on a letter works as before");
    }
    {   // 64 places, more Chisels than that: the last ones are left out and nothing breaks
        std::vector<std::unique_ptr<RoomClient>> c; const uint64_t base = (uint64_t) Link::nowMs() * 1000 + 500000; for (int i = 0; i < 80; ++i) { c.push_back (std::make_unique<RoomClient>()); c.back()->beat (base + (uint64_t) i, 0, "T" + std::to_string (i)); }
        const auto others = c[0]->others().size(); double b8[8] = {}; for (auto& x : c) x->publish (b8); check (others == 63, "80 Chisels: 64 are in the list"); c.clear();
        RoomClient x; x.beat (base + 100, 0, "after"); check (x.others().empty(), "every place is given back");
    }
    // 4. Learn: a node and the auto cuts near it take off at most 10 dB together
    for (double ring : { 0.1, 0.2, 0.4 })
    {
        Rig r; std::mt19937 g (3); std::uniform_real_distribution<double> u (-0.05, 0.05); Learner L; double o[8];
        for (long i = 0; i < 48000 * 8; ++i) { const double t = i / 48000.0, x = u (g) + (std::fmod (t, 1.5) < 0.3 ? ring * std::sin (6.283185307179586 * 2000.0 * t) : 0.0) + 0.04 * std::sin (6.283185307179586 * 350.0 * t); r.d.process (x, x, o); if (i % 1600 == 0) { const auto w = r.view(); L.feed (w.specLearn, w.inLevel, 1.0 / 30.0); } }
        const Fit f = L.fit (false, 100.0f); double worst = 0;
        for (double x = 45; x < 16000; x *= 1.01) { double s = 0, c = 0; for (auto& k : f.node) if (k.used) s += magDb (peaking (48000.0, k.f, k.g, k.q), x, 48000.0); for (auto& k : f.helper) if (k.used) c += magDb (peaking (48000.0, k.f, k.cut, k.q), x, 48000.0); if (c < -0.05) worst = std::min (worst, s + c); }
        std::printf ("     ring %.1f: %d nodes, %d auto cuts, together %.2f dB\n", ring, f.used, f.helpers, worst); check (worst > -10.2 && f.used > 0 && f.helpers > 0, "auto cuts are placed, and no spot is cut more than 10 dB");
    }
    std::printf ("%d checks, %d failed\n", n, fails); return fails ? 1 : 0;
}
