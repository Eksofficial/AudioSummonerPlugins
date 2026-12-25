// SkSteps.h: g++ -std=c++17 -O2 -I Common/Source/SummonerKit Common/Source/SummonerKit/tests/steps_test.cpp -o /tmp/steps && /tmp/steps
#include "SkSteps.h"
#include <array>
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
    {   // rows: several on one step, a mark may stand alone, and the older text (one voice for each step) still loads
        Run r; r.p.tuned = true; r.p.voices = 5; r.p.markAlone = true; r.p.note = 36; r.p.on[0] = r.p.on[Pattern::cell (4, 0)] = r.p.on[Pattern::cell (4, 8)] = 1; r.p.mark[4] = r.p.mark[Pattern::cell (4, 8)] = 1; for (int b = 0; b < 190; ++b) r.block (480);
        check (r.on.size() == 4 && r.on[0].h.note == 36 && r.on[1].h.note == 40 && r.on[1].at == r.on[0].at && ! r.on[2].h.on && r.on[2].h.mark && r.on[2].h.step == 4 && r.on[3].h.note == 40 && r.on[3].h.lane == 4 && r.on[3].h.mark, "rows: two on one step, a mark plays by itself", (double) r.on.size());
        Pattern a, b; for (auto* q : { &a, &b }) { q->tuned = true; q->voices = 5; q->markAlone = true; } b.load ("steps1;16;3;0;36;1;0;1:100,0:100,0:100,2:100,0:100,1:80;tune1;0;0,0,0,0,0,3"); const int c = Pattern::cell (3, 5);
        check (b.on[0] == 1 && b.on[5] == 0 && b.on[c] == 1 && b.velocity[c] == 80 && b.mark[3] == 1 && b.noteOf (c) == 39, "rows: a voice for each step becomes rows"); a.load (b.save()); check (a.save() == b.save() && a.on[c] == 1, "rows: save and load");
        Pattern m; m.mark[3] = 1; check (m.empty() && ! m.plays (3), "without markAlone a mark alone still plays nothing"); }
    {   // repeats, inside a swung step too, and with a lead
        Run r; r.p.on[0] = r.p.on[1] = r.p.on[8] = 1; r.p.repeats[0] = 4; r.p.repeats[1] = 2; r.p.repeats[8] = 3; r.p.swing = 40; while (r.n < 60000) r.block (R (100, 400)); std::vector<double> want; for (int j = 0; j < 4; ++j) want.push_back (j * 7200 / 4.0); for (int j = 0; j < 2; ++j) want.push_back (7200 + j * 2400.0); for (int j = 0; j < 3; ++j) want.push_back (48000 + j * 2400.0);
        double worst = r.on.size() == want.size() ? 0 : 99; for (size_t i = 0; i < std::min (want.size(), r.on.size()); ++i) worst = std::max (worst, std::abs (r.on[i].at - want[i])); check (worst <= 1.01 && r.off.size() == want.size(), "repeats share their step evenly, each let go (samples off)", worst);
        Run l; l.q.lead = .5; l.p.on[0] = l.p.on[4] = 1; l.p.repeats[4] = 4; while (l.n < 96000) l.block (256); double off = 0; for (auto& f : l.on) { const double land = f.at + f.h.early * 48000; off = std::max (off, std::abs (land - std::round (land / 1500) * 1500)); } check (l.on.size() >= 5 && off < 2, "with a lead the repeats still land in place", off); }
    {   // chance: the share that plays, the same at every playback, and nothing depends on the block size
        auto go = [&] (int block, std::vector<double>& at) { Run r; for (int i = 0; i < 16; ++i) { r.p.on[i] = 1; r.p.chance[i] = 30; } while (r.n < 48000L * 400) r.block (block); for (auto& f : r.on) at.push_back (std::round (f.at / 6000)); }; std::vector<double> a, b; go (480, a); go (333, b); a.resize (std::min (a.size(), b.size())); b.resize (a.size()); const double share = (double) a.size() / 3200 * 100; check (share > 26 && share < 34, "chance 30: what plays (%)", share); check (a == b, "the dice come from the place in the song, not from the blocks");
        std::vector<double> k (16); for (double t : a) k[(size_t) ((long) t % 16)] += 1; const auto lo = *std::min_element (k.begin(), k.end()), hi = *std::max_element (k.begin(), k.end()); check (lo > 35 && hi < 90, "every step gets its share (fewest of 200)", lo);
        Run r; for (int i = 0; i < 16; ++i) { r.p.on[i] = 1; r.p.chance[i] = 50; } std::vector<std::vector<int>> bars (4); for (int c = 0; c < 4; ++c) { r.ppq = 0; const size_t from = r.on.size(); for (int i = 0; i < 200; ++i) r.block (480); for (size_t i = from; i < r.on.size(); ++i) bars[(size_t) c].push_back (r.on[i].h.step); } check (bars[0] != bars[1] && bars[1] != bars[2], "a looped bar is not the same bar every time"); }
    {   // slide and tie
        Run r; r.p.tuned = true; r.p.on[0] = r.p.on[2] = r.p.on[6] = r.p.on[8] = 1; r.p.row[2] = 2; r.p.slide[2] = 1; r.p.row[6] = 2; r.p.slide[6] = 1; for (int b = 0; b < 190; ++b) r.block (480);
        check (r.on.size() == 3 && r.on[1].h.slide && r.on[1].h.step == 2 && std::abs (r.off[0].at - r.on[1].at) < 1 && r.on[2].h.step == 8, "a slide overlaps the note before; to the same note it is a tie", (double) r.on.size()); check (r.off.size() == 3 && r.off[1].at > 36000 + 5000 && r.off[1].at < 48000, "the tied note lasts to the end of the tie", r.off[1].at);
        Run j; j.p.tuned = true; j.p.on[0] = j.p.on[12] = 1; j.p.slide[12] = 1; j.block (4800); j.ppq = 2; j.block (4800); check (j.off.size() == 1, "a jump lets a tied note go"); j.playing = false; j.block (480); check (j.off.size() == j.on.size(), "stop leaves nothing held"); }
    {   // four patterns
        Run r; r.p.on[0] = 1; r.p.copyTo (1); r.p.kept[1].on[0] = 0; for (int i = 0; i < 12; i += 2) r.p.kept[1].on[i] = 1; r.p.kept[1].length = 12; r.p.kept[1].rate = 1; for (int b = 0; b < 50; ++b) r.block (480); r.p.want (1); check (r.p.slot == 0, "a change waits"); while (r.n < 96000 + 48000 * 6) r.block (R (30, 700));
        int bad = 0; for (size_t i = 1; i < r.on.size(); ++i) { const double k = (r.on[i].at - 96000) / 24000; if (std::abs (k - std::round (k)) > 1e-3) ++bad; } check (r.p.slot == 1 && r.on.size() >= 13 && r.on.size() <= 14 && std::abs (r.on[1].at - 96000) < 2 && bad == 0, "it comes in on the bar, with its own length and step", (double) r.on.size());
        Run l; l.q.lead = 1.0; l.p.on[0] = l.p.on[14] = 1; l.p.kept[1].on[0] = 1; for (int b = 0; b < 100; ++b) l.block (480); l.p.want (1); while (l.n < 180000) l.block (512); std::vector<int> land; for (auto& f : l.on) land.push_back ((int) std::lround ((f.at + f.h.early * 48000) / 6000)); check (land == std::vector<int> ({ 0, 14, 16, 32 }) || land == std::vector<int> ({ 0, 14, 16 }), "with a lead the old one ends and the new one starts on time", (double) land.size());
        Pattern a, b; a.on[3] = 1; a.want (2); Player q; q.prepare (48000); q.begin (a, 120, 0, false); check (a.slot == 2 && a.on[3] == 0 && a.kept[0].on[3] == 1, "at rest it changes at once"); a.on[5] = 1; a.repeats[5] = 3; a.chance[5] = 60; a.slide[5] = 1; b.load (a.save()); check (b.slot == 2 && b.repeats[5] == 3 && b.chance[5] == 60 && b.slide[5] == 1 && b.kept[0].on[3] == 1 && a.save() == b.save(), "all four are saved");
        std::mt19937 g (9); int odd = 0; for (int k = 0; k < 400; ++k) { auto t = a.save(); for (int c = 0; c < 4; ++c) t[g() % t.size()] = (char) (32 + g() % 90); Pattern c; c.load (t); if (c.length < 1 || c.length > 32 || c.slot > 3 || c.repeats[5] < 1 || c.repeats[5] > 8 || c.velocity[9] < 1) ++odd; } check (odd == 0, "damaged text is held in range", odd); }
    {   // two machines, different patterns and block sizes, one clock
        Run a, b; for (int i = 0; i < 16; ++i) { a.p.on[i] = b.p.on[i] = 1; a.p.chance[i] = b.p.chance[i] = 50; } b.p.length = 12; for (int i = 0; i < 12; ++i) b.p.chance[i] = 50; while (a.n < 480000) a.block (512); while (b.n < 480000) b.block (64); bool same = a.on.size() == b.on.size(); for (size_t i = 0; same && i < a.on.size(); ++i) same = std::abs (a.on[i].at - b.on[i].at) < 1.01; check (same, "together: the same dice at the same place", (double) a.on.size());
        Run c; c.playing = false; c.p.play = true; c.p.on[0] = 1; double shared = 3.9; c.n = 0; c.q.begin (c.p, 120, 0, false, &shared); int at = -1; for (int i = 0; i < 9600; ++i) c.q.tick (c.p, [&] (const Hit&) { if (at < 0) at = i; }, [] (int) {}); check (std::abs (at - 2400) < 2, "started together: it joins where the others are (samples)", at); }
    {   // the MIDI file
        Pattern p; p.tuned = true; p.on[0] = p.on[2] = 1; p.row[2] = 2; p.slide[2] = 1; p.repeats[0] = 2; p.chance[0] = 10; const auto m = midiFile (p, 120, false); int ons = 0, offs = 0; for (size_t i = 22; i + 2 < m.size(); ++i) { if ((std::uint8_t) m[i] == 0x90) ++ons; if ((std::uint8_t) m[i] == 0x80) ++offs; } check (m.substr (0, 4) == "MThd" && ons == 3 && offs == 3 && p.now == -1, "as a MIDI file", (double) m.size()); if (FILE* f = std::fopen ("steps.mid", "wb")) { std::fwrite (m.data(), 1, m.size(), f); std::fclose (f); } }
    {   // Undo of the steps
        Pattern p; p.on[0] = 1; const auto first = p.save(); p.remember (first); p.on[1] = 1; const auto second = p.save(); p.remember (second); p.on[2] = 1; p.remember (p.save());
        check (p.undo() && p.save() == second, "Undo: one step back, past an entry that changed nothing"); check (p.undo() && p.save() == first && ! p.undo(), "Undo: and the one before");
        p.remember (p.save()); p.on[5] = 1; p.forgetUndo(); check (! p.canUndo() && ! p.undo() && p.on[5] == 1, "Undo: a loaded project forgets it");
        for (int i = 0; i < 80; ++i) { p.remember (p.save()); p.on[8 + i % 16] ^= 1; } int n = 0; while (p.undo()) ++n; check (n == 60, "Undo: sixty steps are kept", n);
    }
    {   // the MIDI file: rows on one key each end, a note that starts early goes to the end of the loop, a mark may follow its hit
        auto events = [] (const std::string& m) { std::vector<std::array<long, 4>> out; size_t i = 22 + 7; long t = 0; while (i < m.size()) { long d = 0; int b; do { b = (unsigned char) m[i++]; d = (d << 7) | (b & 127); } while (b & 128); t += d; const int st = (unsigned char) m[i++]; if (st == 0xff) break; const int a = (unsigned char) m[i++], c = (unsigned char) m[i++]; out.push_back ({ t, st, a, c }); } return out; };
        Pattern p; p.voices = 3; p.note = 42; p.on[Pattern::cell (1, 4)] = 1; p.on[Pattern::cell (2, 4)] = 1; p.laneKey[0] = 42; p.laneKey[1] = 38; p.laneKey[2] = 38;
        int ons = 0, offs = 0; for (auto& e : events (midiFile (p, 120, true))) { ons += (e[1] & 0xf0) == 0x90; offs += (e[1] & 0xf0) == 0x80; } check (ons == 2 && offs == 2, "MIDI: two rows on one key, both notes end", offs);
        Pattern q; q.tuned = true; q.on[0] = q.on[8] = 1; std::vector<long> at; for (auto& e : events (midiFile (q, 120, false, -1, {}, 1.0))) if (e[1] == 0x90) at.push_back (e[0]);
        check (at == std::vector<long> { 960, 2880 }, "MIDI: with a lead the first step's note stands at the end of the loop", at.empty() ? -1 : (double) at[0]);
        at.clear(); for (auto& e : events (midiFile (q, 120, false, -1, {}, 12.0))) if (e[1] == 0x90) at.push_back (e[0]); check (at.size() == 2, "MIDI: a lead longer than the loop still writes every note", (double) at.size());
        Pattern m; m.on[0] = m.mark[0] = 1; std::vector<long> keys; for (auto& e : events (midiFile (m, 120, false, 46, [] (Hit& h) { h.markNote = 8; h.markVelocity = 33; h.markLast = true; }))) if (e[1] == 0x90) { keys.push_back (e[2]); if (e[2] == 8) keys.push_back (e[3]); }
        check (keys == std::vector<long> { 36, 8, 33 }, "MIDI: a mark's own key and strength, after its hit", (double) keys.size());
    }
    std::printf ("%d failed\n", fails); return fails;
}
