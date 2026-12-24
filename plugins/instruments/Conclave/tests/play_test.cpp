// Conclave players: chords, arpeggiator, routing, stutter, MIDI file. Hand-worked cases, then random settings under random transport jumps: every on has its off, any block size gives the same events.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/instruments/Conclave/Source plugins/instruments/Conclave/tests/play_test.cpp    [seeds, default 400]
#include "ConclavePlay.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <new>
using namespace cnc;
static int fails = 0, checks = 0; static long allocs = 0;
void* operator new (std::size_t n) { ++allocs; void* p = std::malloc (n ? n : 1); if (! p) throw std::bad_alloc(); return p; }
void operator delete (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }
static void yes (const char* w, bool ok, double v = 0) { ++checks; if (! ok) { if (++fails < 40) std::printf ("  FAIL %s (%g)\n", w, v); } }

struct Ev { long t; int type, ch, note, mask, vel; bool slide; bool operator== (const Ev& o) const { return t == o.t && type == o.type && ch == o.ch && note == o.note && mask == o.mask && vel == o.vel && slide == o.slide; } };
struct StE { long t; int lane, block; long since; bool operator== (const StE& o) const { return t == o.t && lane == o.lane && block == o.block && std::labs (since - o.since) <= 1; } };
struct Cmd { long t; int kind, a, b, c; double x = 0; };   // kind 0 midi (a type, b note, c vel; x channel), 1 play from ppq x, 2 stop, 3 set control a to x, 4 tempo x
struct Run { std::vector<Ev> ev; std::vector<StE> st; int left = 0; };

static Run play (const State& s0, std::vector<Cmd> cmd, long len, int size, double sr, int cap = 2048)
{
    auto s = std::make_unique<State> (s0); auto p = std::make_unique<Players>(); p->prepare (sr); std::vector<float> host ((size_t) kNumParams, 0.0f); Run r; r.ev.reserve (200000); r.st.reserve (100000); std::vector<Players::Out> o (2048); Players::Stut q[256];
    double bpm = 120, ppq0 = 0; long at0 = 0; bool on = false; size_t c = 0; long t = 0; const long before = allocs;
    while (t < len)
    {
        for (; c < cmd.size() && cmd[c].t <= t && cmd[c].kind != 0; ++c)
        {
            const auto& k = cmd[c]; if (k.kind == 1) { on = true; ppq0 = k.x; at0 = t; } else if (k.kind == 2) { ppq0 += on ? (double) (t - at0) * bpm / 60 / sr : 0; at0 = t; on = false; } else if (k.kind == 3) s->set (k.a, (float) k.x); else if (k.kind == 4) { if (on) { ppq0 += (double) (t - at0) * bpm / 60 / sr; at0 = t; } bpm = k.x; }
        }
        long n = std::min ((long) size, len - t); size_t d = c; for (; d < cmd.size() && cmd[d].t < t + n; ++d) if (cmd[d].kind != 0) { n = cmd[d].t - t; break; }   // a host cuts its blocks where it jumps
        if (n <= 0) { p->midiEvent (cmd[c].a, (int) cmd[c].x, cmd[c].b, cmd[c].c, 0); ++c; continue; }
        for (; c < d; ++c) p->midiEvent (cmd[c].a, (int) cmd[c].x, cmd[c].b, cmd[c].c, (int) (cmd[c].t - t));
        p->setTransport (bpm, on ? ppq0 + (double) (t - at0) * bpm / 60 / sr : ppq0, on);
        const int m = p->block (*s, host.data(), (int) n, o.data(), cap); int last = 0; for (int i = 0; i < m; ++i) { yes ("offsets in order", o[i].offset >= last && o[i].offset < n); last = o[i].offset; r.ev.push_back ({ t + o[i].offset, o[i].type, o[i].ch, o[i].note, o[i].layerMask, (int) std::lround (o[i].velocity * 127), o[i].slide }); }
        const int k = p->stutter (q, 256); for (int i = 0; i < k; ++i) r.st.push_back ({ t + q[i].offset, q[i].lane, q[i].block, (long) q[i].since }); t += n;
    }
    if (allocs != before) yes ("no allocation", false, (double) (allocs - before));
    r.left = p->sounding(); return r;
}
static void balanced (const Run& r, const char* what, double id)
{
    std::map<int, int> on; for (const auto& e : r.ev) { if (e.type == 1) { auto& x = on[e.ch * 128 + e.note]; if (x) yes ("a note never starts twice", false, id); x = e.mask; yes ("a note goes somewhere", e.mask != 0); } else if (e.type == 2) { auto& x = on[e.ch * 128 + e.note]; if (! x) yes ("an off without its on", false, id); if (x != e.mask) yes ("the same mask", false, id); x = 0; } }
    int hang = 0; for (auto& x : on) hang += x.second != 0; yes (what, hang == 0 && r.left == 0, id);
}
static std::vector<Ev> ons (const Run& r) { std::vector<Ev> v; for (auto& e : r.ev) if (e.type == 1) v.push_back (e); return v; }

static void known()
{
    const double sr = 48000; State s; auto g = [&] (int c, double v) { s.set (glob (c), (float) v); }; const std::vector<Cmd> tri = { { 0, 1, 0, 0, 0, 0.0 }, { 0, 0, 1, 60, 100, 1 }, { 0, 0, 1, 64, 100, 1 }, { 0, 0, 1, 67, 100, 1 }, { 96000, 0, 2, 60, 0, 1 }, { 96000, 0, 2, 64, 0, 1 }, { 96000, 0, 2, 67, 0, 1 } };
    { auto r = play (s, tri, 100000, 64, sr); auto o = ons (r); yes ("plain keys pass", o.size() == 3 && o[0].t == 0 && o[2].note == 67 && r.ev.back().t == 96000); balanced (r, "plain", 0); }
    g (uArpOn, 1);   // 1/8 at 120: 12000 samples; gate 80 %
    auto want = [&] (const char* w, std::vector<int> notes) { auto r = play (s, tri, 100000, 64, sr); auto o = ons (r); bool ok = o.size() >= notes.size(); for (size_t i = 0; ok && i < notes.size(); ++i) ok = o[i].note == notes[i]; yes (w, ok); if (! ok) { for (auto& e : o) std::printf (" %d@%ld", e.note, e.t); std::printf ("\n"); } balanced (r, w, 0); return r; };
    { auto r = want ("up", { 60,64,67,60,64,67,60,64 }); auto o = ons (r); yes ("eight steps in two seconds", o.size() == 8 && o[3].t == 36000); yes ("gate 80 %", r.ev[1].type == 2 && r.ev[1].t == 9600, (double) r.ev[1].t); }
    g (uArpOrder, 1); want ("down", { 67,64,60,67 }); g (uArpOrder, 2); want ("up and down", { 60,64,67,64,60,64 }); g (uArpOrder, 0); g (uArpOct, 2); want ("two octaves", { 60,64,67,72,76,79,60 }); g (uArpOct, 1); g (uArpRepeat, 2); want ("repeat", { 60,60,64,64,67,67 }); g (uArpRepeat, 1);
    g (uArpSwing, 75); { auto o = ons (want ("swing", { 60,64,67 })); yes ("the second eighth at three quarters", o[1].t == 18000 && o[2].t == 24000, (double) o[1].t); } g (uArpSwing, 50); g (uArpFeel, 1); { auto o = ons (want ("triplet", { 60,64,67 })); yes ("triplet times", o[1].t == 8000); } g (uArpFeel, 0);
    g (uArpOrder, 5); { auto o = ons (want ("chord order", { 60,64,67,60,64,67 })); yes ("together", o[2].t == 0 && o[3].t == 12000); } g (uArpOrder, 3);
    { auto t2 = tri; std::swap (t2[1], t2[3]); auto o = ons (play (s, t2, 50000, 64, sr)); yes ("as played", o[0].note == 67 && o[1].note == 64 && o[2].note == 60); } g (uArpOrder, 0);
    // steps by hand, lanes of other lengths, rest, slide, layer
    g (uStepOn, 1); g (uArpSteps, 4); auto& p = s.pattern[0]; p.step[0].note = 60; p.step[1].note = 72; p.step[2].rest = true; p.step[3].note = -1; p.laneLen[1] = 3; p.step[2].octave = 1;
    { auto o = ons (want ("by hand", { 60, 72, 60 })); yes ("octave lane of 3 falls on step 6", o[4].note == 84, o[4].note); } p.step[1].note = 60; p.step[1].slide = true; { auto o = ons (play (s, tri, 48000, 64, sr)); yes ("same note and slide: goes on", o.size() == 2 && o[1].t == 36000); }
    p.step[1].note = 62; { auto r = play (s, tri, 48000, 64, sr); yes ("slide: new on before old off", r.ev[1].type == 1 && r.ev[1].slide && r.ev[1].t == 12000 && r.ev[2].type == 2 && r.ev[2].t == 12000 && r.ev[2].note == 60); }
    p.step[0].layer = 1; s.set (layerS (1, sEngine), eIron); { auto o = ons (play (s, tri, 48000, 64, sr)); yes ("layer lane", o[0].mask == 1 && o[1].mask == 3); }
    // the pattern changes on the next bar; a chain
    s = State(); g (uArpOn, 1); g (uStepOn, 1); g (uArpSteps, 8); s.pattern[0].step[0].octave = 0; for (auto& x : s.pattern[1].step) x.octave = 1; { auto c = tri; for (int i = 4; i < 7; ++i) c[(size_t) i].t = 300000; c.insert (c.begin() + 4, { 30000, 3, glob (uPattern), 0, 0, 1.0 }); auto o = ons (play (s, c, 200000, 64, sr)); yes ("pattern waits for the bar", o[7].note < 72 && o[8].t == 96000 && o[8].note >= 72, o[8].note); }
    g (uChainOn, 1); s.chainLen = 2; s.chain[0] = 1; s.chain[1] = 0; { auto c = tri; for (int i = 4; i < 7; ++i) c[(size_t) i].t = 300000; auto o = ons (play (s, c, 200000, 64, sr)); yes ("chain", o[0].note == 72 && o[8].note == 60 && o[16].note == 72); }
    // latch, stop, a late key, a key between steps
    s = State(); g (uArpOn, 1); g (uLatch, 1); { auto c = tri; for (int i = 4; i < 7; ++i) c[(size_t) i].t = 5000; c.push_back ({ 200000, 2, 0, 0, 0, 0 }); auto r = play (s, c, 300000, 64, sr); auto o = ons (r); yes ("latched until the host stops", o.back().t == 192000, (double) o.back().t); balanced (r, "latch and stop", 0); } g (uLatch, 0);
    { auto o = ons (play (s, { { 0, 1, 0, 0, 0, 0.0 }, { 12500, 0, 1, 60, 100, 1 }, { 40000, 0, 2, 60, 0, 1 } }, 60000, 64, sr)); yes ("10 ms late: at once, then on the grid", o[0].t == 12500 && o[1].t == 24000); o = ons (play (s, { { 0, 1, 0, 0, 0, 0.0 }, { 16000, 0, 1, 60, 100, 1 }, { 40000, 0, 2, 60, 0, 1 } }, 60000, 64, sr)); yes ("between steps: waits", o[0].t == 24000); o = ons (play (s, { { 16000, 0, 1, 60, 100, 1 }, { 40000, 0, 2, 60, 0, 1 } }, 60000, 64, sr)); yes ("host stands still: at once", o[0].t == 16000 && o[1].t == 28000); }
    // the same notes whether played from the start or from bar 3 (Carry on)
    g (uRetrig, 0); g (uArpOrder, 4); { auto a = ons (play (s, { { 0, 1, 0, 0, 0, 0.0 }, { 1, 0, 1, 60, 100, 1 }, { 1, 0, 1, 64, 100, 1 }, { 1, 0, 1, 67, 100, 1 } }, 288000, 64, sr)), b = ons (play (s, { { 0, 1, 0, 0, 0, 8.0 }, { 1, 0, 1, 60, 100, 1 }, { 1, 0, 1, 64, 100, 1 }, { 1, 0, 1, 67, 100, 1 } }, 96000, 64, sr)); bool ok = b.size() == 8; for (size_t i = 1; ok && i < 8; ++i) ok = a[16 + i].note == b[i].note; yes ("from bar 3 = played up to bar 3", ok); }
    // chords
    s = State(); g (uChordOn, 1); int n[7]; auto is = [&] (const char* w, int key, std::vector<int> v) { const int k = ply::chordOf (s, key, n); bool ok = k == (int) v.size(); for (int i = 0; ok && i < k; ++i) ok = n[i] == v[(size_t) i]; yes (w, ok); if (! ok) { for (int i = 0; i < k; ++i) std::printf (" %d", n[i]); std::printf ("\n"); } };
    is ("C", 60, { 60,64,67 }); is ("D minor", 62, { 62,65,69 }); is ("B diminished", 71, { 71,74,77 }); is ("C# counts as C", 61, { 60,64,67 }); g (uChord, 1); is ("G7", 67, { 67,71,74,77 }); g (uChord, 0); g (uKey, 9); g (uMode, 5); is ("A minor", 69, { 69,72,76 }); is ("G in A minor", 67, { 67,71,74 }); g (uMode, 7); is ("E in A harmonic minor", 64, { 64,68,71 }); g (uKey, 0); g (uMode, 0);
    g (uVoicing, 1); is ("open", 60, { 60,67,76 }); g (uVoicing, 2); is ("drop 2", 60, { 52,60,67 }); g (uVoicing, 3); is ("spread", 60, { 48,67,76 }); g (uVoicing, 0); g (uChord, 5); is ("sus 2", 60, { 60,62,67 }); g (uChord, 6); is ("sus 4", 60, { 60,65,67 }); g (uMode, 8); g (uChord, 0); is ("chromatic", 61, { 61,65,68 }); g (uMode, 0); g (uChord, 7); s.customChord[1][0] = 7; s.customChord[1][1] = 12; is ("custom on D", 62, { 62,69,74 }); g (uChord, 0);
    g (uStrum, 20); { auto r = play (s, { { 0, 0, 1, 60, 100, 1 }, { 480, 0, 2, 60, 0, 1 } }, 20000, 64, sr); auto o = ons (r); yes ("strum up over 20 ms", o.size() == 3 && o[0].note == 60 && o[1].t == 480 && o[2].t == 960); balanced (r, "a strum longer than its key", 0); yes ("the last note is as long as the key", r.ev.back().t == 1440, (double) r.ev.back().t); } g (uStrumDir, 0); { auto o = ons (play (s, { { 0, 0, 1, 60, 100, 1 } }, 20000, 64, sr)); yes ("strum down", o[0].note == 67); } g (uStrumDir, 3); { auto o = ons (play (s, { { 0, 0, 1, 60, 100, 1 } }, 20000, 64, sr)); yes ("all at once", o[2].t == 0); }
    { auto r = play (s, { { 0, 0, 1, 60, 100, 1 }, { 100, 0, 1, 64, 100, 1 }, { 200, 0, 2, 64, 0, 1 }, { 9000, 0, 2, 60, 0, 1 } }, 20000, 64, sr); balanced (r, "shared notes", 0); long e64 = 0; for (auto& e : r.ev) if (e.type == 2 && e.note == 64) e64 = e.t; yes ("a note that another chord still holds stays", e64 == 9000, (double) e64); }
    // routing
    s = State(); for (int l = 0; l < 3; ++l) s.set (layerS (l, sEngine), eIdol); auto masks = [&] (std::vector<int> keys) { std::vector<Cmd> c; long t = 0; for (int k : keys) { c.push_back ({ t, 0, 1, k, 100, 1 }); c.push_back ({ t + 50, 0, 2, k, 0, 1 }); t += 100; } auto o = ons (play (s, c, 3000, 64, sr)); std::vector<int> m; for (auto& e : o) m.push_back (e.mask); return m; };
    yes ("all", masks ({ 60 }) == std::vector<int> { 7 }); g (uNotesTo, 1); yes ("split", masks ({ 30, 60, 90 }) == std::vector<int> { 1, 2, 4 }); s.set (layerS (0, sKeyHi), 50); s.set (layerS (1, sKeyLo), 51); yes ("split at the layers' own limits", masks ({ 30, 60 }) == std::vector<int> { 5, 6 }); s.set (layerS (0, sKeyHi), 127); s.set (layerS (1, sKeyLo), 0);
    g (uNotesTo, 2); yes ("rotate", masks ({ 60, 60, 60, 60 }) == std::vector<int> { 1, 2, 4, 1 }); s.set (layerS (1, sRouteNotes), 0); yes ("rotate over the ticked ones", masks ({ 60, 60, 60 }) == std::vector<int> { 1, 4, 1 }); g (uNotesTo, 3); { auto m = masks (std::vector<int> (30, 60)); int a = 0; for (int x : m) { yes ("one at a time", x == 1 || x == 4); a += x == 1; } yes ("random uses both", a > 5 && a < 25, a); }
    // the stutter: 1/16 grid, 2 bars; lane 0 over lane 3
    s = State(); g (uStutOn, 1); s.nStutter = 2; s.stutter[0] = { 3, 0, 8, 0 }; s.stutter[1] = { 0, 2, 2, 5 }; g (uStutNext, 1);
    { auto r = play (s, { { 0, 1, 0, 0, 0, 0.0 }, { 10000, 0, 1, 24, 100, 1 }, { 90000, 0, 2, 24, 0, 1 } }, 100000, 64, sr); yes ("no note from its key", ons (r).empty()); const std::vector<StE> w = { { 24000, 3, 0, 0 }, { 36000, 0, 1, 0 }, { 48000, 3, 0, 24000 }, { 72000, -1, -1, 0 } }; yes ("stutter from the next beat, the top lane wins", r.st == w, (double) r.st.size()); if (! (r.st == w)) for (auto& e : r.st) std::printf ("  %ld lane %d block %d since %ld\n", e.t, e.lane, e.block, e.since); }
    g (uStutAlways, 1); { auto r = play (s, { { 0, 1, 0, 0, 0, 8.0 } }, 200000, 64, sr); yes ("always on: in step with the bars", r.st.size() >= 5 && r.st[0].t == 0 && r.st[4].t == 192000); }
    // the MIDI file
    s = State(); g (uArpGate, 50); auto f = Players::patternMidi (s, nullptr, 0); int on = 0, off = 0; yes ("file header", f.size() > 40 && f[0] == 'M' && f[14] == 'M' && f[17] == 'k'); const size_t trk = (size_t) f[18] << 24 | (size_t) f[19] << 16 | (size_t) f[20] << 8 | f[21]; yes ("track length", trk + 22 == f.size()); size_t i = 22; long tick = 0, firstOff = -1, lastTick = 0; while (i < f.size()) { long d = 0; while (f[i] & 128) d = d << 7 | (f[i++] & 127); d = d << 7 | f[i++]; tick += d; if (f[i] == 0xff) { const int k = f[i + 1]; i += 3u + f[i + 2]; if (k == 0x2f) break; } else { const bool isOn = f[i] >> 4 == 9; if (isOn) ++on; else { ++off; if (firstOff < 0) firstOff = tick; } i += 3; } lastTick = tick; } yes ("16 notes on and off", on == 16 && off == 16, on); yes ("first note is a 16th long at gate 50 %", firstOff == 240, (double) firstOff); yes ("two bars of 1/8", tick == 7680 && i == f.size(), (double) tick); (void) lastTick;
    yes ("an empty pattern gives no file", [&] { for (auto& x : s.pattern[2].step) x.length = 0; return Players::patternMidi (s, nullptr, 2).empty(); }());
}

static void tinyCap()   // far more events than fit: late, but in order, and no off is overtaken by the next on of its key
{
    State s; s.set (glob (uArpOn), 1); s.set (glob (uArpRate), 0); s.set (glob (uArpOrder), 5); s.set (glob (uArpGate), 100); std::vector<Cmd> c { { 0, 1, 0, 0, 0, 0.0 } }; for (int i = 0; i < 12; ++i) c.push_back ({ 0, 0, 1, 40 + 3 * i, 100, 1 }); for (int i = 0; i < 12; ++i) c.push_back ({ 48000, 0, 2, 40 + 3 * i, 0, 1 });
    const Run a = play (s, c, 300000, 64, 48000); balanced (a, "many events", 0); yes ("the same keys again and again", ons (a).size() == 32 * 12,   // 2 beats of 1/64, 12 keys
         (double) ons (a).size());
    for (int cap : { 1, 2, 3, 7 }) { const Run b = play (s, c, 300000, 64, 48000, cap); balanced (b, "tiny list", cap); bool same = a.ev.size() == b.ev.size(); long worst = 0; for (size_t i = 0; same && i < a.ev.size(); ++i) { same = a.ev[i].type == b.ev[i].type && a.ev[i].note == b.ev[i].note && b.ev[i].t >= a.ev[i].t; worst = std::max (worst, b.ev[i].t - a.ev[i].t); } yes ("tiny list: the same events in the same order", same, cap); std::printf ("event list of %d: at most %ld samples late\n", cap, worst); }
    // a flood of controllers in between must not push a note-off out
    std::vector<Cmd> f = c; for (int i = 0; i < 40000; ++i) f.push_back ({ 100 + i * 5 / 4, 0, 4, 11, i & 127, 1.0 }); std::stable_sort (f.begin(), f.end(), [] (const Cmd& x, const Cmd& y) { return x.t < y.t; });
    for (int cap : { 1, 2 }) { const Run b = play (s, f, 400000, 64, 48000, cap); balanced (b, "controller flood", cap); yes ("controller flood: no note is lost", ons (b).size() == ons (a).size(), (double) ons (b).size()); }
}
static int pedalsLeft (const Run& r, int& downs) { std::map<int, bool> d; downs = 0; for (const auto& e : r.ev) if (e.type == 4 && e.note == 64) { d[e.ch] = e.vel >= 64; downs += e.vel >= 64; } int n = 0; for (auto& x : d) n += x.second; return n; }
static void pedals()   // a pedal that went down out there always comes up again
{
    State s; auto check = [&] (const char* what, std::vector<Cmd> c, int cap, int wantDowns) { std::stable_sort (c.begin(), c.end(), [] (const Cmd& x, const Cmd& y) { return x.t < y.t; }); const Run r = play (s, c, 500000, 64, 48000, cap); int downs = 0; const int left = pedalsLeft (r, downs); yes (what, left == 0, left); yes ("the pedal went down at all", downs >= wantDowns, downs); balanced (r, what, cap); };
    auto flood = [] (std::vector<Cmd>& c, int cc) { for (int i = 0; i < 40000; ++i) c.push_back ({ 100 + i * 5 / 4, 0, 4, cc, cc == 64 ? (i & 1) * 127 : i & 127, (double) (1 + (i / 2) % 16) }); };
    for (int cap : { 1, 2, 256 })
    {
        std::vector<Cmd> c; for (int ch = 1; ch <= 16; ++ch) { c.push_back ({ 0, 0, 1, 40 + ch, 100, (double) ch }); c.push_back ({ 50, 0, 4, 64, 127, (double) ch }); c.push_back ({ 40000 + ch, 0, 4, 64, 0, (double) ch }); c.push_back ({ 41000, 0, 2, 40 + ch, 0, (double) ch }); }
        check ("pedal, no flood", c, cap, 16); auto d = c; flood (d, 11); check ("pedal in a controller flood", d, cap, 16);
        d = c; flood (d, 64); for (int ch = 1; ch <= 16; ++ch) d.push_back ({ 60000, 0, 4, 64, 0, (double) ch }); check ("pedal flood", d, cap, 16);
        d = c; for (int i = 0; i < 2000; ++i) d.push_back ({ 40000, 0, 4, 11, i & 127, 1.0 }); check ("the input full of controllers", d, cap, 16);
        d.clear(); for (int ch = 1; ch <= 16; ++ch) { d.push_back ({ 0, 0, 1, 40 + ch, 100, (double) ch }); d.push_back ({ 50, 0, 4, 64, 127, (double) ch }); } for (int i = 0; i < 600; ++i) d.push_back ({ 40000, 0, 1, 60 + i % 40, 100, 1.0 }); for (int ch = 1; ch <= 16; ++ch) d.push_back ({ 40000, 0, 4, 64, 0, (double) ch }); check ("the input full of notes: everything ends, the pedals too", d, cap, 16);
        d.assign ({ { 0, 0, 1, 60, 100, 5 }, { 50, 0, 4, 64, 127, 5 }, { 20000, 3, glob (uArpOn), 0, 0, 1.0 }, { 40000, 0, 4, 64, 0, 5 }, { 41000, 0, 2, 60, 0, 5 } }); check ("the arpeggiator switched on under a pedal", d, cap, 1);
    }
}
static void randoms (int from, int to)
{
    long events = 0, stut = 0; for (int seed = from; seed < to; ++seed)
    {
        std::uint32_t k = 0; auto u = [&] { return (double) md::hash01 ((std::uint32_t) seed, ++k, 9); }; State s; const double sr = seed % 4 == 0 ? 44100 : seed % 4 == 1 ? 96000 : 48000;
        for (int c = uChordOn; c <= uStutMix; ++c) { const auto& p = control (glob (c)); if (u() < 0.6) s.set (glob (c), p.step > 0 ? (float) (p.lo + std::floor (u() * (p.hi - p.lo + 0.999))) : (float) (p.lo + u() * (p.hi - p.lo))); } if (u() < 0.7) s.set (glob (uArpOn), 1); if (u() < 0.6) s.set (glob (uStutOn), 1); s.set (glob (uArpRate), (float) (int) (u() * 6)); s.set (glob (uStutGrid), (float) (int) (u() * 6));
        for (auto& p : s.pattern) { Players::randomise (p, (std::uint32_t) (u() * 1e9), (float) u()); for (auto& l : p.laneLen) l = (std::uint8_t) (1 + u() * 64); for (auto& q : p.step) { if (u() < 0.3) q.note = (std::int8_t) (u() * 127); if (u() < 0.3) q.length = (std::uint8_t) (u() * 200); if (u() < 0.2) q.layer = (std::int8_t) (u() * 9); if (u() < 0.2) q.slide = true; } }
        s.chainLen = (int) (u() * 17); for (auto& c : s.chain) c = (std::int8_t) (u() * 8); s.nStutter = (int) (u() * 12); for (auto& b : s.stutter) b = { (std::int8_t) (u() * 5), (std::int16_t) (u() * 40), (std::int16_t) (1 + u() * 8), 0 };
        for (int l = 0; l < 8; ++l) { if (u() < 0.5) s.set (layerS (l, sEngine), (float) (int) (u() * 10)); if (u() < 0.2) s.set (layerS (l, sRouteNotes), 0); if (u() < 0.2) { s.set (layerS (l, sKeyLo), (float) (int) (u() * 70)); s.set (layerS (l, sVelHi), (float) (60 + (int) (u() * 67))); } }
        const long len = (long) (5 * sr); std::vector<Cmd> c; const int N = 90; for (int i = 0; i < N; ++i)
        {
            const long t = (long) (u() * 0.75 * (double) len); const double w = u(); const int key = u() < 0.1 ? (int) s.get (glob (uStutKey)) : 40 + (int) (u() * 30), ch = u() < 0.8 ? 1 : 2;
            if (w < 0.62) { c.push_back ({ t, 0, 1, key, 1 + (int) (u() * 126), (double) ch }); if (u() < 0.93) c.push_back ({ t + (long) (u() * u() * sr), 0, 2, key, 0, (double) ch }); } else if (w < 0.66) c.push_back ({ t, 0, 4, 64, u() < 0.5 ? 127 : 0, 1.0 }); else if (w < 0.68) c.push_back ({ t, 0, 3, 0, 0, 1.0 }); else if (w < 0.70) c.push_back ({ t, 0, 5, (int) (u() * 16383), 0, 1.0 }); else if (w < 0.72) c.push_back ({ t, 0, 7, key, 80, 1.0 });
            else if (w < 0.82) c.push_back ({ t, 1, 0, 0, 0, std::floor (u() * 32) / 2 + (u() < 0.3 ? u() : 0) }); else if (w < 0.86) c.push_back ({ t, 2, 0, 0, 0, 0 }); else if (w < 0.90) c.push_back ({ t, 4, 0, 0, 0, 40 + u() * 200 });
            else { const int id = uChordOn + (int) (u() * (uStutStop - uChordOn)); const auto& p = control (glob (id)); if (id == uArpRate || id == uStutGrid) c.push_back ({ t, 3, glob (id), 0, 0, std::floor (u() * 6) }); else c.push_back ({ t, 3, glob (id), 0, 0, p.step > 0 ? p.lo + std::floor (u() * (p.hi - p.lo + 0.999)) : p.lo + u() * (p.hi - p.lo) }); }
        }
        const long e = (long) (0.8 * (double) len); if (seed & 1) for (int i = 0; i < 128; ++i) { c.push_back ({ e, 0, 2, i, 0, 1.0 }); c.push_back ({ e, 0, 2, i, 0, 2.0 }); } else c.push_back ({ e, 0, 3, 0, 0, 1.0 }); c.push_back ({ e, 0, 4, 64, 0, 1.0 }); c.push_back ({ e + 1, 3, glob (uLatch), 0, 0, 0 }); c.push_back ({ e + 1, 3, glob (uStrum), 0, 0, 0 });
        std::stable_sort (c.begin(), c.end(), [] (const Cmd& a, const Cmd& b) { return a.t < b.t; }); const long end = len + (long) (4 * sr);
        Run a = play (s, c, end, 64, sr); if (a.left) { const Run z = play (s, c, len + (long) (45 * sr), 1024, sr); balanced (z, "nothing hangs", seed); a.ev.resize (0); a.left = 0; a = play (s, c, end, 64, sr); } events += (long) a.ev.size(); stut += (long) a.st.size(); if (! a.left) balanced (a, "nothing hangs", seed);   // very long gates get 45 s to end
        const int sizes[5] = { 1, 17, 32, 441, 1024 }; for (int z = 0; z < 5; ++z) { if (sizes[z] == 1 && seed % 4) continue; if (sizes[z] != 1 && (seed + z) % 2) continue; const Run b = play (s, c, end, sizes[z], sr); const bool same = a.ev == b.ev, st = a.st == b.st; yes ("any block size: the same notes", same, seed * 10000 + sizes[z]); yes ("any block size: the same stutter", st, seed * 10000 + sizes[z]);
            if (! same && fails < 6) { size_t i = 0; while (i < a.ev.size() && i < b.ev.size() && a.ev[i] == b.ev[i]) ++i; for (const Run* r : { (const Run*) &a, &b }) if (i < r->ev.size()) std::printf ("    event %zu: t %ld type %d note %d mask %d vel %d\n", i, r->ev[i].t, r->ev[i].type, r->ev[i].note, r->ev[i].mask, r->ev[i].vel); }
            if (! st && fails < 6) { size_t i = 0; while (i < a.st.size() && i < b.st.size() && a.st[i] == b.st[i]) ++i; for (const Run* r : { (const Run*) &a, &b }) if (i < r->st.size()) std::printf ("    stutter %zu: t %ld lane %d block %d since %ld\n", i, r->st[i].t, r->st[i].lane, r->st[i].block, r->st[i].since); } }
        if (seed % 3 == 0) { const Run b = play (s, c, len + (long) (45 * sr), 64, sr, 1 + seed % 4); balanced (b, "a tiny event list: order kept, nothing hangs", seed); }
    }
    std::printf ("random runs %d to %d: %ld events, %ld stutter changes\n", from, to, events, stut);
}
int main (int n, char** v)
{
    known(); tinyCap(); pedals(); randoms (0, n > 1 ? std::atoi (v[1]) : 400);
    { State s; s.set (glob (uArpOn), 1); s.set (glob (uArpRate), 0); s.set (glob (uArpOrder), 5); s.set (glob (uArpOct), 4); std::vector<Cmd> c { { 0, 1, 0, 0, 0, 0.0 } }; for (int i = 0; i < 8; ++i) c.push_back ({ 0, 0, 1, 40 + 3 * i, 100, 1 }); const auto a = std::chrono::steady_clock::now(); (void) play (s, c, 48000 * 20, 64, 48000); std::printf ("cpu: 32 notes on every 1/64: %.2f %%", std::chrono::duration<double> (std::chrono::steady_clock::now() - a).count() * 5); s.set (glob (uArpOn), 0); const auto b = std::chrono::steady_clock::now(); (void) play (s, c, 48000 * 20, 64, 48000); std::printf (", idle %.3f %%; size %zu bytes\n", std::chrono::duration<double> (std::chrono::steady_clock::now() - b).count() * 5, sizeof (Players)); }
    std::printf ("%d checks, %d failed\n", checks, fails); return fails != 0;
}
