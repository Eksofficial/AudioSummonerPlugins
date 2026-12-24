// SkSteps.h: g++ -std=c++17 -O2 -I Common/Source/SummonerKit Common/Source/SummonerKit/tests/steps_test.cpp -o /tmp/steps && /tmp/steps
#include "SkSteps.h"
#include <cstdio>
#include <functional>
#include <random>
#include <vector>
using namespace sk::steps;
static int fails = 0;
static void check (bool ok, const char* what, double v = 0) { std::printf ("%s  %-70s %g\n", ok ? "pass" : "FAIL", what, v); if (! ok) ++fails; }
struct Fire { double at; Hit h; }; struct Off { double at; int note; };
struct Run
{
    Pattern p; Player q; std::vector<Fire> on; std::vector<Off> off; long n = 0; double sr = 48000, bpm = 120, ppq = 0; bool playing = true;
    Run() { q.prepare (sr); }
    void block (int len) { q.begin (p, bpm, ppq, playing); for (int i = 0; i < len; ++i) { const double t = (double) n++; q.tick (p, [&] (const Hit& h) { on.push_back ({ t, h }); }, [&] (int k) { off.push_back ({ t, k }); }); } if (playing) ppq += len * bpm / 60 / sr; }
};
int main()
{
    std::mt19937 rng (5); auto R = [&] (int a, int b) { return (int) (rng() % (unsigned) (b - a + 1)) + a; };
    {   // every step, whatever the block sizes, rate, swing, length and tempo
        double worst = 0; int miscount = 0, total = 0, wrongV = 0;
        for (int c = 0; c < 200; ++c)
        {
            Run r; r.bpm = R (50, 220) + R (0, 99) * .01; r.p.length = R (1, 32); r.p.rate = R (0, 5); r.p.swing = R (0, 100); for (int i = 0; i < 32; ++i) { r.p.on[i] = R (0, 1); r.p.velocity[i] = (std::uint8_t) R (1, 127); }
            const long N = 48000 * 6; const int fixed = c % 3 == 0 ? 480 : 0; while (r.n < N) r.block (fixed ? fixed : R (1, 900));
            std::vector<std::pair<double, int>> want; const double st = rateQuarters (r.p.rate), spq = 48000 * 60 / r.bpm;
            for (int k = 0;; ++k) { const double t = (k + (k & 1 ? .005 * r.p.swing : 0)) * st * spq; if (t > r.n - 2) break; const int i = k % r.p.length; if (r.p.on[i]) want.push_back ({ t, i }); }
            total += (int) want.size(); if (want.size() != r.on.size()) { ++miscount; continue; }
            for (size_t i = 0; i < want.size(); ++i) { worst = std::max (worst, std::abs (r.on[i].at - want[i].first)); if (r.on[i].h.step != want[i].second || r.on[i].h.velocity != r.p.velocity[want[i].second]) ++wrongV; }
            if (r.off.size() + 1 < r.on.size()) ++miscount;
        }
        check (miscount == 0 && total > 3000, "200 patterns: every step once, every note let go", miscount); check (worst <= 1.01, "worst distance from its place (samples)", worst); check (wrongV == 0, "right step and velocity", wrongV);
    }
    {   Run r; for (int i = 0; i < 16; i += 4) r.p.on[i] = 1; for (int b = 0; b < 400; ++b) { if (std::abs (r.ppq - 4.0) < 1e-6) r.ppq = 0; r.block (480); }
        check (r.on.size() == 8 && r.on[4].h.step == 0 && std::abs (r.on[4].at - 96000) < 2, "a host loop starts again on step 1", (double) r.on.size()); }
    {   Run r; r.p.on[0] = r.p.on[8] = 1; r.ppq = 2.0; r.block (480); check (r.on.size() == 1 && r.on[0].h.step == 8, "start in the middle of the bar"); r.playing = false; const auto k = r.off.size(); r.block (480); r.block (480); check (r.off.size() == k + 1 && r.on.size() == 1 && r.p.now == -1, "stop lets the note go"); }
    {   Run r; r.ppq = -1.0; r.p.on[12] = 1; r.block (4800); check (r.on.size() == 1 && r.on[0].h.step == 12 && r.on[0].at == 0, "count-in before bar 1"); }
    {   Run r; r.playing = false; r.p.on[0] = r.p.on[4] = 1; r.block (4800); check (r.on.empty(), "host stopped: silent"); r.p.play = true; for (int i = 0; i < 20; ++i) r.block (4800); check (r.on.size() == 2 && r.on[0].at == 4800 && std::abs (r.on[1].at - 28800) < 2, "Play runs it alone", (double) r.on.size());
        r.playing = true; r.ppq = 0; r.block (480); check (! r.p.play && r.on.size() == 3 && r.on[2].h.step == 0, "the host takes over from Play"); }
    {   Run r; r.p.withHost = false; r.p.on[0] = 1; for (int i = 0; i < 50; ++i) r.block (480); check (r.on.empty(), "With host off: silent while the host plays"); }
    {   Run r; for (int i = 0; i < 50; ++i) r.block (4800); check (r.on.empty() && r.off.empty(), "an empty pattern plays nothing"); }
    {   // a sound that lands a beat after its note
        Run r; r.q.lead = 1.0; r.p.on[0] = r.p.on[8] = r.p.on[9] = 1; while (r.n < 48000 * 8) r.block (R (32, 512)); double worst = 0; int bad = 0;
        for (size_t i = 0; i < r.on.size(); ++i) { const double land = r.on[i].at + r.on[i].h.early * 48000, ideal = std::round (land / 6000) * 6000; worst = std::max (worst, std::abs (land - ideal)); if ((int) (ideal / 6000) % 16 != r.on[i].h.step) ++bad; if (i && r.on[i].at <= r.on[i - 1].at + r.on[i - 1].h.early * 48000) ++bad; }
        check (r.on.size() == 13 && bad == 0 && worst < 2, "hits that land later start early and land on their step", (double) r.on.size());
        Run f; f.q.lead = 1.0; f.playing = false; f.p.play = true; f.p.on[0] = 1; for (int i = 0; i < 100; ++i) f.block (480); check (f.on.size() == 1 && f.on[0].at < 2 && std::abs (f.on[0].h.early - .5) < 1e-3, "Play waits for the first landing"); }
    {   Run r; for (int i = 0; i < 16; ++i) r.p.on[i] = 1; int dup = 0; for (int b = 0; b < 800; ++b) { r.bpm = 100 + 40 * std::sin (b * .05); if (b % 97 == 0) r.p.rate = R (0, 5); r.p.swing = R (0, 100); r.p.length = R (1, 32); r.block (R (1, 700)); } for (size_t i = 1; i < r.on.size(); ++i) if (r.on[i].at - r.on[i - 1].at < 200) ++dup; check (r.on.size() > 20, "tempo, rate, swing and length moved while playing: it goes on", (double) r.on.size()); check (dup < (int) r.on.size() / 4, "  hits close together", dup); }
    {   Pattern a, b; a.length = 23; a.rate = 1; a.swing = 41; a.note = 29; a.withHost = false; a.keyChosen = true; for (int i = 0; i < 32; ++i) { a.on[i] = R (0, 1); a.mark[i] = R (0, 1); a.velocity[i] = (std::uint8_t) R (1, 127); } b.load (a.save()); check (a.save() == b.save() && b.length == 23 && ! b.withHost, "save and load");
        check (! b.load ("") && b.empty() && b.length == 16, "no pattern in the session: empty"); b.load ("steps1;999;-4;x;;;1:900,,,3"); check (b.length == 32 && b.rate == 0, "nonsense is held in range"); }
    {   // a note for each step, for the engines that ask for it; the others keep their saved text to the letter
        Pattern plain; for (int i = 0; i < 32; ++i) plain.row[i] = (std::uint8_t) i; plain.scale = 3; plain.note = 40; check (plain.save().find ("tune") == std::string::npos && plain.noteOf (9) == 40, "one key: rows change nothing, nothing more is saved");
        Run r; r.p.tuned = true; r.p.note = 45; r.p.scale = 0; const int rows[4] = { 0, 2, 7, 14 }, want[4] = { 45, 48, 57, 69 }; for (int i = 0; i < 4; ++i) { r.p.on[i * 4] = 1; r.p.row[i * 4] = (std::uint8_t) rows[i]; } for (int b = 0; b < 190; ++b) r.block (480);
        int wrong = 0; for (size_t i = 0; i < r.on.size(); ++i) if (r.on[i].h.note != want[i % 4]) ++wrong; for (size_t i = 0; i < r.off.size(); ++i) if (r.off[i].note != want[i % 4]) ++wrong; check (r.on.size() == 4 && wrong == 0, "tuned: each step plays its own note and lets go of that one", wrong);
        Pattern a, b, c; a.tuned = b.tuned = true; a.scale = 4; a.note = 33; for (int i = 0; i < 32; ++i) { a.on[i] = R (0, 1); a.row[i] = (std::uint8_t) R (0, 14); } b.load (a.save()); check (a.save() == b.save() && b.scale == 4 && b.noteOf (3) == a.noteOf (3), "tuned: save and load");
        c.load (a.save()); check (c.note == 33 && c.on[5] == a.on[5], "a plain pattern reads a tuned one"); a.load (plain.save()); check (a.scale == 0 && a.row[9] == 0 && a.note == 40, "and a tuned one a plain one"); b.load ("steps1;16;3;0;36;1;0;1:100;tune1;9;99,,-3"); check (b.scale < kScales && b.row[0] < kRows, "tuned: nonsense is held in range"); }
    {   // voices: a row is one of the engine's own sounds, and a mark may stand alone
        Run r; r.p.tuned = true; r.p.voices = 5; r.p.markAlone = true; r.p.note = 36; r.p.on[0] = r.p.on[8] = 1; r.p.row[8] = 4; r.p.mark[4] = r.p.mark[8] = 1; for (int b = 0; b < 190; ++b) r.block (480);
        check (r.on.size() == 3 && r.on[0].h.note == 36 && r.on[0].h.on && ! r.on[0].h.mark && ! r.on[1].h.on && r.on[1].h.mark && r.on[1].h.step == 4 && r.on[2].h.note == 40 && r.on[2].h.on && r.on[2].h.mark, "voices: the row picks the sound, a mark plays by itself", (double) r.on.size());
        Pattern a, b; for (auto* q : { &a, &b }) { q->tuned = true; q->voices = 5; q->markAlone = true; } a.mark[3] = 1; a.on[7] = 1; a.row[7] = 3; b.load (a.save()); check (a.save() == b.save() && ! b.empty() && b.noteOf (7) == 39, "voices: save and load"); b.load ("steps1;16;3;0;36;1;0;1:100;tune1;0;9"); check (b.row[0] == 4, "voices: a row outside is held in range", b.row[0]);
        Pattern m; m.mark[3] = 1; check (m.empty() && ! m.plays (3), "without markAlone a mark alone still plays nothing"); }
    std::printf ("%d failed\n", fails); return fails;
}
