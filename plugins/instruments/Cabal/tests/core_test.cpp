// Cabal, the core: core_test [part]   parts: same, clicks, voices, misc, limit, cpu (none = all). Build line: docs/CABAL.md, plus -I .../Cabal/tests/fakes last.
#define RIG_WATCH_NEW
#include "rig.h"
using namespace rig;

// Timing on a machine that does other things too: the two that are compared take turns, stretch by stretch, so that both meet the same load, and the middle one of the ratios counts.
static double seconds (Rig& r, int n) { const auto t = std::chrono::steady_clock::now(); r.run (n); return std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count(); }
struct Pair { double a, b, ratio; };                 // the middle time of each, and the middle of b over a
static Pair turnAbout (Rig& a, Rig& b, int n, int times)
{
    std::vector<double> x, y, q; for (int i = 0; i < times; ++i) { const bool first = i & 1; double s = 0, t = 0; if (first) t = seconds (b, n); s = seconds (a, n); if (! first) t = seconds (b, n); x.push_back (s); y.push_back (t); q.push_back (t / std::max (1.0e-9, s)); }
    auto mid = [] (std::vector<double>& v) { std::sort (v.begin(), v.end()); return v[v.size() / 2]; }; return { mid (x), mid (y), mid (q) };
}

// a busy piece: notes, bends, wheel, pedal, all kinds of ties and a loop, path on the pad, two routes. blocks: the host's block size
static void scene (Rig& r, int seed, int mode)
{
    static const int eng[8] = { eIron, eChoir, eIdol, eStrings, eCodex, eRelic, eDust, eFlame };
    for (int l = 0; l < 6; ++l) r.engine (l, eng[(l + seed) % 8]);
    r.tie (0, 0, 1, tStrike, 80); r.tie (1, 1, 2, tVocode, 70); r.tie (2, 2, 3, tExcite, 60); r.tie (3, 3, 1, tFM, 40); r.tie (4, 4, 0, tRing, -50); r.tie (5, 0, 5, tDuck, 90); r.tie (6, 5, 4, tFM, 30);
    r.st.set (tieS (1, zNotes), 1); r.st.set (tieS (4, zNotes), 2); r.st.set (tieS (5, zPick), 2); r.st.set (tieS (3, zDelay), 12);
    r.st.set (glob (uPoly), (float) mode); r.st.set (glob (uGlide), mode ? 0.1f : 0.0f); r.st.set (glob (uDrift), 40); r.st.set (glob (uVoices), 6); r.st.set (glob (uPadMode), 1); r.st.nPath = 4;
    r.st.path[0] = { -0.8f, 0, 0 }; r.st.path[1] = { 0, 0.9f, 0 }; r.st.path[2] = { 0.7f, 0.1f, 0 }; r.st.path[3] = { 0, -0.8f, 0 }; r.st.set (glob (uPadLength), 4);
    r.st.set (layerS (2, sToDir), 1); r.st.set (layerS (3, sToF2), 1); r.st.set (filterS (1, gOn), 1); r.st.set (filterS (1, gType), 0);
    r.h[(size_t) pCloseness] = 60; r.h[(size_t) pPadSpread] = 30; r.h[(size_t) layerP (1, lUniVoices)] = 3; r.h[(size_t) layerP (3, lDrive)] = 12; r.h[(size_t) filterP (0, fCutoff)] = 3000; r.h[(size_t) filterP (0, fReso)] = 40; r.h[(size_t) pMain] = -10;
}
static std::vector<double> play (Rig& r, int blockSize, int total)
{
    struct E { int at, type, ch, a, b; }; std::vector<E> ev; fgd::Rng g (99); const int keys[7] = { 48, 52, 55, 59, 60, 64, 67 };
    for (int i = 0; i < 26; ++i) { const int at = (int) (g.next() * total * 0.8), k = keys[(int) (g.next() * 7)]; ev.push_back ({ at, 1, 1, k, 40 + (int) (g.next() * 87) }); ev.push_back ({ at + 500 + (int) (g.next() * 9000), 2, 1, k, 0 }); }
    for (int i = 0; i < 12; ++i) { ev.push_back ({ (int) (g.next() * total), 5, 1, (int) (g.next() * 16383), 0 }); ev.push_back ({ (int) (g.next() * total), 4, 1, i % 3 == 0 ? 64 : 1, i % 6 == 0 ? 127 : (int) (g.next() * 60) }); ev.push_back ({ (int) (g.next() * total), 6, 1, (int) (g.next() * 127), 0 }); }
    std::stable_sort (ev.begin(), ev.end(), [] (const E& a, const E& b) { return a.at < b.at; });
    std::vector<double> out; out.reserve ((size_t) total * 2); size_t e = 0; double o[8];
    for (int i = 0; i < total;)
    {
        const int n = std::min (blockSize, total - i); r.d->setTransport (128, i * 128.0 / (60 * 48000), true); r.d->setParams (r.h.data()); r.d->setOutput (sk::OutMode::stereo, 0);
        for (int k = 0; k < n; ++k, ++i) { while (e < ev.size() && ev[e].at <= i) { r.d->midiEvent (ev[e].type, ev[e].ch, ev[e].a, ev[e].b); ++e; } r.d->process (0, 0, o); out.push_back (o[0]); out.push_back (o[1]); }
    }
    return out;
}
static double apart (const std::vector<double>& a, const std::vector<double>& b) { double m = 0; for (size_t i = 0; i < std::min (a.size(), b.size()); ++i) m = std::max (m, std::fabs (a[i] - b[i])); return a.size() == b.size() ? m : 99; }

static void same()
{
    std::printf ("same: block sizes, seeds, restart, no allocation\n"); const int total = 48000;
    for (int mode = 0; mode < 3; ++mode)
    {
        Rig a; scene (a, mode, mode); a.prepare(); const auto ref = play (a, 32, total); double pk = 0; for (double x : ref) pk = std::max (pk, std::fabs (x));
        CHECK (pk > 0.01 && std::isfinite (pk), "mode %d peak %.4f", mode, pk); CHECK (a.d->badBlocks() == 0, "bad blocks %u", a.d->badBlocks());
        for (int bs : { 1, 17, 64, 441, 1024 }) { Rig b; scene (b, mode, mode); b.prepare(); const double x = apart (ref, play (b, bs, total)); CHECK (x == 0, "mode %d block %d differs by %.3g", mode, bs, x); }
        a.d->restart(); a.d->regenerate (7); gAllocs = 0; gWatch = true; std::vector<double> again; gWatch = false; again = play (a, 32, total); const double x = apart (ref, again); CHECK (x == 0, "mode %d restart differs by %.3g", mode, x);
        a.d->regenerate (8); a.d->restart(); const double y = apart (ref, play (a, 32, total)); CHECK (y > 1e-4, "another seed gives the same sound");
        std::printf ("  mode %d: peak %.3f, restart apart %.3g, other seed apart %.3g\n", mode, pk, x, y);
    }
    // no allocation in the audio path: every call it makes, with notes, steals, engine and tie changes on the way
    Rig a; scene (a, 0, 0); a.prepare(); Rig b; scene (b, 1, 0); double o[8]; View view; gAllocs = 0; State s2 = a.st; s2.set (layerS (0, sEngine), eFlame); s2.tie[2] = Tie {}; bool swapped = false;
    for (int i = 0; i < 96000; ++i)
    {
        if (i == 40000) { a.d->setState (s2); swapped = true; }     // the message thread's part, not watched
        gWatch = true; if (i % 1500 == 0) a.d->midiEvent (1, 1, 40 + (i / 1500) % 30, 100); if (i % 2300 == 0) a.d->midiEvent (2, 1, 40 + (i / 2300) % 30, 0); if (i % 480 == 0) { a.d->setParams (a.h.data()); a.d->setTransport (120, i / 24000.0, true); a.d->fillView (view); }
        if (i == 60000) a.d->restart();
        a.d->process (0, 0, o); gWatch = false;
    }
    CHECK (gAllocs == 0 && swapped, "%ld allocations in the audio path", gAllocs.load()); std::printf ("  allocations in the audio path: %ld\n", gAllocs.load());
}

// A layer's Drive is there from the first sample of a note (it used to pass the first 2 ms dry); turned up while a note sounds it still fades in.
static void driveStart()
{
    auto gain = [] (LayerDrive& d, int blocks, float db, int& at, int pick) { double got = 0; for (int b = 0; b < blocks; ++b) { float l[kBlock], r[kBlock]; double in = 0, out = 0; for (int i = 0; i < kBlock; ++i, ++at) { l[i] = r[i] = 0.02f * (float) std::sin (6.283185307 * 2000 * at / 48000.0); in += l[i] * l[i]; } d.process (l, r, db, 2); for (int i = 0; i < kBlock; ++i) out += l[i] * l[i]; const double g = 10 * std::log10 (out / in); if (b == pick) got = g; } return got; };
    LayerDrive d; d.reset(); int at = 0; const double start = gain (d, 2, 24, at, 1), later = gain (d, 20, 24, at, 19); LayerDrive e; e.reset(); at = 0; gain (e, 20, 0, at, 0); const double turned = gain (e, 2, 24, at, 1);
    std::printf ("  drive at 24 dB: gain in the second block %.1f dB, settled %.1f dB, just turned up %.1f dB\n", start, later, turned);
    CHECK (std::fabs (start - later) < 1.5, "the note starts at %.1f dB, settled %.1f dB", start, later); CHECK (std::fabs (turned) < 0.5, "turned up: jumps at once, %.1f dB", turned);
}
static void clicks()
{
    driveStart();
    std::printf ("clicks: what appears above 8 kHz from pure sines, dB below the tone\n");
    auto line = [] (const char* n, Rig& r, size_t a, size_t b, double limit) { const double c = std::max (click (r.L, a, b), click (r.R, a, b)), t = rms (r.L, a > 9000 ? a - 9000 : 0, a) + 1e-6, x = db (c / t); std::printf ("  %-34s %6.1f dB\n", n, x); CHECK (x < limit, "%s: %.1f dB", n, x); };
    auto two = [] (Rig& r) { r.d->factory = &sines; r.engine (0, eChoir); r.engine (1, eIron); r.h[(size_t) layerP (1, lSemi)] = 7; r.h[(size_t) pMain] = -6; r.st.set (filterS (0, gOn), 0); };
    { Rig r; two (r); r.prepare(); r.on (60); r.run (24000); r.run (12000); line ("nothing happens", r, 24000, 36000, -70); }
    { Rig r; two (r); r.st.set (glob (uVoices), 1); r.prepare(); r.on (60); r.run (24000); r.on (67); r.run (12000); line ("steal", r, 24000, 36000, -46); }
    { Rig r; two (r); r.prepare(); r.on (60); r.run (24000); r.on (60); r.run (12000); line ("same key again", r, 24000, 36000, -46); }
    { Rig r; two (r); r.prepare(); r.on (60); r.run (24000); r.h[(size_t) layerP (1, lMute)] = 1; r.push(); r.run (12000); line ("mute", r, 24000, 36000, -52); r.h[(size_t) layerP (1, lMute)] = 0; r.push(); r.run (12000); line ("unmute", r, 36000, 48000, -52); }
    { Rig r; two (r); r.prepare(); r.on (60); r.run (24000); r.st.set (layerS (1, sEngine), eStrings); r.push(); r.run (12000); line ("engine change", r, 24000, 36000, -52); r.st.set (layerS (1, sEngine), eEmpty); r.push(); r.run (12000); line ("engine to Empty", r, 36000, 48000, -52); }
    { Rig r; two (r); r.prepare(); r.on (60); r.run (24000); r.h[(size_t) layerP (0, lLevel)] = -20; r.h[(size_t) layerP (1, lPan)] = 100; r.push(); r.run (12000); line ("level and pan jump", r, 24000, 36000, -46); }
    { Rig r; two (r); r.prepare(); r.on (60); r.run (24000); r.h[(size_t) layerP (0, lDrive)] = 0.5f; r.push(); r.run (12000); line ("drive switched in", r, 24000, 36000, -46); r.h[(size_t) layerP (0, lDrive)] = 0; r.push(); r.run (12000); line ("drive switched out", r, 36000, 48000, -46); }
    { Rig r; two (r); r.st.set (glob (uPoly), 2); r.st.set (glob (uGlide), 0.2f); r.prepare(); r.on (60); r.run (24000); r.on (72); r.run (24000); line ("legato with glide", r, 24000, 48000, -52); r.d->midiEvent (5, 1, 16383, 0); r.run (12000); line ("bend jumps to the top", r, 48000, 60000, -52); }
    { Rig r; two (r); r.prepare(); r.on (60); r.run (24000); r.off (60); r.run (24000); line ("release", r, 24000, 48000, -52); CHECK (r.d->sounding() == 0, "note did not end"); }
    for (int k = 0; k < kTieKinds; ++k) for (int fall = 0; fall < 2; ++fall)
    {
        const std::string n = std::string (kKind[k]) + (fall ? " fallback" : ""); const int target = fall ? eIdol : eIron;
        Rig r; two (r); r.engine (1, target); r.prepare(); r.on (60); r.run (24000);
        r.tie (0, 0, 1, k, 50); r.push(); r.run (14400); const double floor = db (std::max (click (r.L, 33600, 38400), 1e-7) / rms (r.L, 15000, 24000));       // a tie may add highs of its own: the edge is judged against them
        const double in = db (click (r.L, 24000, 33600) / rms (r.L, 15000, 24000)); r.h[(size_t) tieP (0, yAmount)] = -50; r.push(); r.run (9600); const double cross = db (click (r.L, 38400, 48000) / rms (r.L, 15000, 24000)); r.run (4800); const double floor2 = db (std::max (click (r.L, 48000, 52800), 1e-7) / rms (r.L, 15000, 24000));
        r.st.tie[0] = Tie {}; r.push(); r.run (9600); const double cut = db (click (r.L, 52800, 62400) / rms (r.L, 15000, 24000)); const double lim = std::max (-46.0, std::max (floor, floor2) + 6);
        std::printf ("  tie %-16s in %6.1f  +50 to -50 %6.1f  cut %6.1f   (its own highs %6.1f, %6.1f)\n", n.c_str(), in, cross, cut, floor, floor2); CHECK (in < lim && cross < lim && cut < lim, "tie %s: %.1f %.1f %.1f over %.1f", n.c_str(), in, cross, cut, lim); CHECK (r.finite, "not finite");
    }
}

static double pitchOf (const std::vector<float>& x, size_t a, size_t b) { double first = -1, last = 0; int n = 0; for (size_t i = a + 1; i < b; ++i) if (x[i - 1] < 0 && x[i] >= 0) { const double t = (double) i - 1 + x[i - 1] / (x[i - 1] - x[i]); if (first < 0) first = t; else ++n; last = t; } return n ? 48000.0 * n / (last - first) : 0; }
static void voices()
{
    std::printf ("voices: limits, stealing, mono, legato, ranges, tuning, MPE\n");
    auto one = [] (Rig& r) { r.d->factory = &sines; r.engine (0, eIron); r.st.set (filterS (0, gOn), 0); };
    auto notes = [] (Rig& r) { std::vector<int> n; for (const auto& v : r.d->allVoices()) if (v.active && ! v.ghost) n.push_back (v.note); std::sort (n.begin(), n.end()); return n; };
    for (int how = 0; how < 4; ++how)
    {
        Rig r; one (r); r.st.set (glob (uVoices), 3); r.st.set (glob (uSteal), (float) how); r.prepare(); r.on (60, 120); r.run (4000); r.on (50, 30); r.run (4000); r.on (55, 90); r.run (4000); r.on (70, 100); r.run (4000); const auto n = notes (r);
        const std::vector<int> want[4] = { { 50, 55, 70 }, { 55, 60, 70 }, { 55, 60, 70 }, { 50, 55, 60 } }; CHECK (n == want[how], "steal mode %d: %d %d %d", how, n.size() > 0 ? n[0] : 0, n.size() > 1 ? n[1] : 0, n.size() > 2 ? n[2] : 0);
    }
    { Rig r; one (r); r.st.set (glob (uVoices), 32); r.prepare(); for (int i = 0; i < 40; ++i) { r.on (30 + i); r.run (700); } CHECK (r.d->sounding() == 32, "%d of 32", r.d->sounding()); for (int i = 0; i < 40; ++i) r.off (30 + i); r.run (24000); CHECK (r.d->sounding() == 0, "left over %d", r.d->sounding()); }
    { Rig r; one (r); r.st.set (glob (uPoly), 1); r.prepare(); r.on (60); r.run (9000); r.on (64); r.run (9000); CHECK (r.d->sounding() == 1, "mono"); r.off (64); r.run (12000); const double p = pitchOf (r.L, 22000, 29000); CHECK (std::fabs (p - 261.63) < 0.5, "back to the held key: %.2f", p); r.off (60); r.run (20000); CHECK (r.d->sounding() == 0, "mono release"); }
    { Rig r; one (r); r.st.set (glob (uPoly), 2); r.prepare(); r.on (60); r.run (9000); const auto b = [&] { for (const auto& v : r.d->allVoices()) if (v.active) return v.born; return std::uint64_t (0); }; const auto x = b(); r.on (64); r.run (9000); CHECK (b() == x, "legato started again"); const double p = pitchOf (r.L, 11000, 18000); CHECK (std::fabs (p - 329.63) < 0.5, "legato pitch %.2f", p); }
    { Rig r; one (r); r.st.set (layerS (0, sKeyLo), 60); r.st.set (layerS (0, sVelHi), 80); r.prepare(); r.on (59, 60); r.run (3000); CHECK (r.peak < 1e-6, "below its lowest key"); r.on (60, 100); r.run (3000); CHECK (r.peak < 1e-6, "over its highest velocity"); r.on (60, 60); r.run (3000); CHECK (r.peak > 0.01, "in range but silent"); }
    { Rig r; one (r); r.st.tuned = true; r.st.tuning[69] = 50; r.h[(size_t) layerP (0, lFine)] = 20; r.h[(size_t) layerP (0, lOct)] = 1; r.prepare(); r.on (69); r.run (24000); const double p = pitchOf (r.L, 5000, 24000), w = 880 * std::pow (2, 70 / 1200.0); CHECK (std::fabs (p - w) < 0.2, "tuned %.2f want %.2f", p, w); }
    { Rig r; one (r); r.h[(size_t) layerP (0, lKeyFollow)] = 50; r.prepare(); r.on (72); r.run (24000); const double p = pitchOf (r.L, 5000, 24000); CHECK (std::fabs (p - 440 * std::pow (2, -3 / 12.0)) < 0.2, "key follow 50 %%: %.2f", p); }
    { Rig r; one (r); r.st.set (glob (uMpe), 1); r.st.set (glob (uMpeChannels), 15); r.prepare(); r.on (69, 100, 2); r.d->midiEvent (5, 2, 8192 + 4096, 0); r.d->midiEvent (5, 3, 0, 0); r.run (24000); const double p = pitchOf (r.L, 5000, 24000), w = 440 * std::pow (2, 24 / 12.0); CHECK (std::fabs (p - w) < 1, "MPE bend %.2f want %.2f", p, w); }
    { Rig r; one (r); r.prepare(); r.on (69); r.d->midiEvent (4, 1, 64, 127); r.run (4000); r.off (69); r.run (24000); CHECK (r.d->sounding() == 1, "the pedal does not hold"); r.d->midiEvent (4, 1, 64, 0); r.run (24000); CHECK (r.d->sounding() == 0, "the pedal does not let go"); }
    { Rig r; one (r); r.st.set (glob (uGlide), 0.5f); r.prepare(); r.on (57); r.run (12000); r.on (69); r.off (57); r.run (48000); const double p = pitchOf (r.L, 52000, 60000); CHECK (std::fabs (p - 440) < 0.3, "after the glide %.2f", p); }
    { Rig r; r.d->factory = &sines; r.engine (0, eIron); r.st.set (filterS (0, gOn), 0); r.h[(size_t) layerP (0, lUniVoices)] = 8; r.prepare(); r.on (60); r.run (24000); CHECK (r.d->shared().pool.arena[eIron].inUse == 8, "unison %d", r.d->shared().pool.arena[eIron].inUse); std::printf ("  8 unison copies: rms %.3f (one copy %.3f)\n", rms (r.L, 9000, 24000), 0.25 * 0.707); }
}

// A shared-smoothing row follows the newest note at every sample rate, and a Tape stop key held while the engine restarts does not stay down.
static void newestAndRestart()
{
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        Rig r; r.d->factory = &sines; r.engine (0, eIdol); auto& w = r.st.row[0]; w.source = mVel; w.dest = (std::int16_t) layerP (0, lPan); w.on = true; w.low = 0; w.high = 100; w.shared = true; w.rise = w.fall = 0.01f; r.h[(size_t) pRows] = 80; r.prepare (sr);
        r.on (60, 30); r.run (2000); r.on (62, 30); r.run (2000); r.off (60); r.run (30000); r.on (64, 127); r.run (30000);
        float pan = -999; for (auto& v : r.d->allVoices()) if (v.active && v.note == 64) pan = v.mod.value (layerP (0, lPan));
        CHECK (pan > 90, "%.0f Hz: the shared row follows an older note, pan %.1f", sr, pan);
    }
    Rig r; r.d->factory = &sines; r.engine (0, eIdol); r.h[(size_t) fxOn (xTape)] = 1; r.st.set (fxS (xTape, vC), 1); r.st.set (layerS (0, sToFx), 1); r.st.set (layerS (0, sToF1), 0); r.prepare();
    r.on (24); r.run (4800); r.d->restart(); r.on (60); r.run (96000); const double x = rms (r.L, 80000, 100800); CHECK (x > 0.01, "a Tape stop key held over a restart silences the instrument: rms %.5f", x);
}
// After a restart the same notes give the same sound, sample for sample as on a new instrument: a used string or EQ keeps nothing from before.
static void usedPartsRestart()
{
    for (int what = 0; what < 2; ++what)
    {
        const int key = what ? 48 : 84;      // a short loop for the strings: the first block is then heard
        auto once = [&] (int before)
        {
            Rig r; r.engine (0, eStrings); if (what == 0) { r.st.set (layerS (0, sOpt + 2), 1); r.st.set (layerS (0, sOpt + 3), 100); r.st.set (layerS (0, sOpt), 1); }      // two bowed strings, apart
            else { r.h[(size_t) fxOn (xEq)] = 1; r.st.set (fxS (xEq, vB), 1); r.st.set (layerS (0, sToFx), 1); r.st.set (layerS (0, sToF1), 0); }               // the EQ with a band solo
            r.prepare(); for (int i = 0; i < before; ++i) { r.on (40 + i % 30); r.run (400); r.off (40 + i % 30); r.run (800); }
            r.d->restart(); r.d->regenerate (7); r.L.clear(); r.on (key); r.run (3000); r.off (key); r.run (1000); return r.L;
        };
        const auto a = once (0), b = once (40); double m = 0; for (size_t i = 0; i < a.size(); ++i) m = std::max (m, (double) std::fabs (a[i] - b[i]));
        CHECK (m == 0, "%s: after a restart the sound differs by %.3g", what ? "EQ solo" : "two strings", m);
    }
}
// A key let go in Poly is forgotten: back in Mono or Legato it does not come back and ring for ever.
static void modeChangeKeys()
{
    for (int mode = 1; mode <= 2; ++mode)
    {
        Rig r; r.engine (0, eStrings); r.st.set (glob (uPoly), (float) mode); r.prepare();
        r.on (60); r.run (2400); r.st.set (glob (uPoly), 0); r.push(); r.off (60); r.run (2400); r.st.set (glob (uPoly), (float) mode); r.push(); r.run (2400);
        r.on (64); r.run (2400); r.off (64); r.keep = false; r.run (48000 * 20);
        CHECK (r.d->sounding() == 0, "%s after a change to Poly and back: %d notes still sound with no key down", mode == 1 ? "Mono" : "Legato", r.d->sounding());
    }
}
static void misc()
{
    newestAndRestart(); usedPartsRestart(); modeChangeKeys();
    std::printf ("misc: pad, schedule, surround, ceiling, window\n");
    float g[8]; padLevels (0.3f, -0.4f, 0, 1, -60, g); for (float x : g) CHECK (std::fabs (x - 1) < 1e-5f, "closeness 0 is not 1: %f", x);
    for (float c : { 0.3f, 1.0f }) { padLevels (0, 1, c, 1, -60, g); double s = 0; for (float x : g) s += x * x; CHECK (std::fabs (s - 8) < 1e-3, "power %f", s); CHECK (g[0] > g[1] && g[1] > g[2] && g[2] > g[3] && g[3] > g[4] && std::fabs (g[1] - g[7]) < 1e-4f, "layer 1 is at the top"); }
    padLevels (1, 0, 1, 1, -20, g); CHECK (g[2] == *std::max_element (g, g + 8) && std::fabs (*std::min_element (g, g + 8) - 0.1f) < 1e-4f, "layer 3 at the right, floor");
    {
        Schedule s; std::array<Tie, kTies> t {}; auto put = [&] (int k, int a, int b) { t[(size_t) k].from = (std::int8_t) a; t[(size_t) k].to = (std::int8_t) b; t[(size_t) k].kind = tFM; };
        put (0, 5, 0); put (1, 7, 5); s.build (t); int p[8]; for (int i = 0; i < 8; ++i) p[s.order[(size_t) i]] = i; CHECK (p[7] < p[5] && p[5] < p[0], "sources first"); CHECK (! s.loop[0] && ! s.loop[1], "no loop here");
        put (2, 0, 7); s.build (t); int n = 0; for (bool x : s.loop) n += x; CHECK (n == 1, "one tie closes a loop of three, got %d", n);
        fgd::Rng r (3); for (int j = 0; j < 20000; ++j) { for (int k = 0; k < kTies; ++k) put (k, (int) (r.next() * 8), (int) (r.next() * 8)); s.build (t); int seen = 0; for (auto o : s.order) seen |= 1 << o; if (seen != 255) { CHECK (false, "order"); break; } }
    }
    for (auto m : { sk::OutMode::stereo, sk::OutMode::surround51, sk::OutMode::surround71 })
    {
        Rig r; r.d->factory = &sines; r.engine (0, eIron); r.engine (1, eChoir); r.st.set (filterS (0, gOn), 1); r.st.set (layerS (0, sAzimuth), -110); r.st.set (layerS (0, sWidth), 0); r.st.set (layerS (1, sAzimuth), 0); r.st.set (layerS (1, sWidth), 0); r.st.set (layerS (1, sLfe), 0); r.h[(size_t) pCeiling] = -6; r.h[(size_t) pMain] = 12;
        r.d->setOutput (m, 0.3); r.prepare(); r.d->setOutput (m, 0.3); r.d->service(); r.on (36); r.on (43); r.on (48); r.run (48000); double mx = 0; for (double x : r.last) mx = std::max (mx, x); CHECK (mx <= dbGain (-6) + 1e-9 && mx > 0.4, "ceiling: %.4f", mx);
        std::printf ("  out %d:", (int) m); for (double x : r.last) std::printf (" %.3f", x); std::printf ("\n"); if (m == sk::OutMode::surround71) CHECK (r.last[4] > 0.05 && r.last[2] > 0.05 && r.last[3] > 0.01 && r.last[5] < 0.01, "placement");
    }
    {
        Rig r; scene (r, 0, 0); r.prepare(); View v; r.on (60); for (int i = 0; i < 200; ++i) { r.run (240); r.d->fillView (v); } CHECK (v.voices == 1 && v.keyLit[60] == 1 && v.layerLevel[0] + v.layerLevel[1] > 0, "window: %d voices", v.voices); std::uint32_t h = 0; float f = 0; for (auto& t : v.tie) { h += t.hits; f += t.flow; } CHECK (f > 0, "no flow in the ties"); double w = 0; for (float x : v.tieWave[1]) w += std::fabs (x); CHECK (w > 0, "no tie picture");
        std::printf ("  window: hits %u, flow %.2f, pad %.2f %.2f, loudest band %.0f dB\n", h, f, v.padX, v.padY, *std::max_element (v.spectrum.begin(), v.spectrum.end()));
    }
    {   // sounds swapped while notes play: freed on the message thread only, and all of them
        Rig r; r.engine (0, eRelic); r.prepare(); std::weak_ptr<const LayerData> w[6]; r.on (60); for (auto& x : w) { auto d = layerData (eRelic); x = d; r.d->setLayer (0, d); d.reset(); r.run (900); } r.off (60); r.run (48000); r.d->service(); int left = 0; for (auto& x : w) left += ! x.expired(); CHECK (left == 1, "%d sounds still held", left);
    }
    for (double sr : { 44100.0, 88200.0, 96000.0 }) { Rig r; scene (r, 1, 0); r.prepare (sr); r.on (60); r.on (64); r.run ((int) sr / 2); r.off (60); r.off (64); r.run ((int) sr); CHECK (r.finite && r.peak > 0.005, "at %.0f: %.4f", sr, r.peak); std::printf ("  %.0f Hz: peak %.3f, latency %d\n", sr, r.peak, r.d->getLatencySamples()); }
    {   // the newer contract points: Strings' dials follow option 1, a layer counts its notes from restart, All Notes Off reaches every note
        struct Look : Spirit
        {
            void prepare (double, int) override {}
            void start (const NoteInfo& n, const LayerData*, std::uint32_t) override { seen().push_back (n.turn); }
            void render (SpiritBlock& g) override { dial() = g.dial[2]; for (int i = 0; i < kBlock; ++i) g.outL[i] = g.outR[i] = 0.1f; }
            void release() override {}
            void choke() override {}
            void view (SpiritView&) const override {}
            bool silent() const override { return false; }
            unsigned accepts() const override { return 0; }
            static std::vector<int>& seen() { static std::vector<int> v; return v; }
            static float& dial() { static float v; return v; }
        };
        Rig r; r.d->factory = [] (int) -> std::unique_ptr<Spirit> { return std::make_unique<Look>(); }; r.engine (0, eStrings, false); r.h[(size_t) layerP (0, lDial + 2)] = 0.8f; r.prepare(); float got[2];
        for (int m = 0; m < 2; ++m) { r.st.set (layerS (0, sOpt), (float) m); r.push(); r.on (60 + m); r.run (4800); got[m] = Look::dial(); const auto& i = dialInfo (eStrings, 2, m); CHECK (std::fabs (got[m] - warp (0.8f, i.lo, i.hi, i.centre)) < 1e-3f, "Strings dial 3 in mode %d reads %.3f", m, got[m]); }
        r.d->midiEvent (3, 1, 0, 0); r.run (96000); const int left = r.d->sounding(); CHECK (left == 0, "%d notes left after All Notes Off", left);
        Look::seen().clear(); r.d->restart(); for (int i = 0; i < 3; ++i) { r.on (60 + i); r.run (480); } const auto& t = Look::seen(); CHECK (t.size() == 3 && t[0] == 0 && t[1] == 1 && t[2] == 2, "round robin counts wrong (%zu notes)", t.size());
        std::printf ("  Strings dial 3 at 0.8: plucked %.2f, bowed %.2f; %d notes left after All Notes Off\n", got[0], got[1], left);
    }
    {   // floods inside one block of 32 samples: nothing may hang
        for (int kind = 0; kind < 4; ++kind)
        {
            Rig r; r.d->factory = &sines; r.engine (0, eIron, false); r.prepare(); for (int i = 0; i < 4; ++i) r.on (60 + i); if (kind == 2) { r.d->midiEvent (4, 1, 64, 127); r.run (64); for (int i = 0; i < 4; ++i) r.off (60 + i); } r.run (4800); const int before = r.d->sounding();
            if (kind < 3) for (int i = 0; i < 2000; ++i) r.d->midiEvent (4, 1, 1, i & 127);            // controllers alone fill the queue
            else for (int i = 0; i < 700; ++i) r.on (30 + i % 20);                                     // so many notes that not even a note-off fits
            if (kind == 0 || kind == 3) for (int i = 0; i < 4; ++i) r.off (60 + i);
            if (kind == 1) r.d->midiEvent (3, 1, 0, 0);
            if (kind == 2) r.d->midiEvent (4, 1, 64, 0);
            r.run (96000); const int left = r.d->sounding(); CHECK (before == 4 && left == 0 && r.finite, "flood %d: %d notes before, %d hang", kind, before, left);
            r.on (72); r.run (4800); r.off (72); const int again = r.d->sounding(); r.run (96000); CHECK (again == 1 && r.d->sounding() == 0, "flood %d: afterwards %d sound, %d stay", kind, again, r.d->sounding());
        }
        std::printf ("  floods of 2000 controllers and 700 notes: checked\n");
    }
    {   // the two ticks of a block: a note reads the clocks of the same half, so a Free LFO of its own moves every 16 samples
        Rig r; r.engine (0, eIdol); r.st.set (lfoS (0, hPerVoice), 1); r.st.set (lfoS (0, hMode), 0); r.h[(size_t) lfoP (0, oRate)] = 5; auto& w = r.st.row[0]; w.on = true; w.source = mLfo1; w.dest = (std::int16_t) layerP (0, lPan); w.both = true; r.prepare(); r.on (60); r.run (4800);
        const auto& sh = r.d->shared(); const double a = md::frac (sh.mod.lfoPh[0] - sh.modMid.lfoPh[0] + 1), want = md::frac (md::lfoRate (r.st, 0, 5, 120) * 16 / 48000); std::printf ("  LFO between the two ticks: %.7f of a turn, should be %.7f\n", a, want); CHECK (std::fabs (a - want) < 1e-9 && a > 0, "the shared clocks stand still inside a block");
    }
    { Rig r; r.d->factory = &sines; r.engine (0, eIron); r.st.set (glob (uStutOn), 1); r.st.set (glob (uStutAlways), 1); r.st.nStutter = 5; for (int i = 0; i < 5; ++i) { r.st.stutter[(size_t) i].lane = (std::int8_t) i; r.st.stutter[(size_t) i].start = (std::int16_t) (i * 3); r.st.stutter[(size_t) i].len = 2; } r.prepare(); r.d->setTransport (120, 0, true); r.on (60); r.run (96000); CHECK (r.finite && r.peak < 1.01, "stutter %.3f", r.peak); std::printf ("  stutter: clicks %.1f dB\n", db (click (r.L, 6000, 96000) / (rms (r.L, 0, 96000) + 1e-9))); }
}

// the CPU limit, with a load made up here: what it takes away, in which order, without a click, and that it gives it back
static void limit()
{
    std::printf ("the CPU limit\n");
    {
        Rig r; r.d->factory = &sines; r.engine (0, eIron); r.h[(size_t) layerP (0, lUniVoices)] = 7; r.h[(size_t) layerP (0, lUniDetune)] = 0; r.prepare(); for (int i = 0; i < 6; ++i) r.on (48 + i * 5, 60 + i * 10); r.run (24000);
        r.d->loadSays = 1; r.run (48000); const int fewer = r.d->sounding(); const float at = r.d->saving; r.d->loadSays = 0.6f; r.run (24000); const float mid = r.d->saving; r.d->loadSays = 0.1f; r.run (48000 * 10); const float back = r.d->saving;
        const double c = db (std::max (click (r.L, 24000, r.L.size()), click (r.R, 24000, r.R.size())) / rms (r.L, 15000, 24000)); std::printf ("  too much for a second: %.2f, %d of 6 notes left; then at 80 %% of the limit: %.2f; ten seconds with room: %.2f; clicks %.1f dB\n", at, fewer, mid, back, c);
        CHECK (at >= 2 && fewer < 6 && fewer >= 1 && mid <= at + 0.5f && mid >= 2 && back == 0 && c < -60, "limit: sines");
    }
    {   // one note is never taken
        Rig r; r.d->factory = &sines; r.engine (0, eIron); r.prepare(); r.on (60); r.run (4800); r.d->loadSays = 3; r.run (96000); CHECK (r.d->sounding() == 1, "limit: the last note stays"); }
    {   // a render is the same whatever the load
        std::vector<float> a[2]; for (int k = 0; k < 2; ++k) { Rig r; r.engine (0, eRelic); r.engine (1, eDust); r.d->setOffline (true); r.prepare(); r.d->loadSays = k ? 5.0f : 0.0f; for (int i = 0; i < 4; ++i) r.on (48 + i * 4); r.run (48000); a[k] = r.L; } CHECK (a[0] == a[1], "limit: a render changed"); }
    for (int e : { eRelic, eDust, eChoir })
    {   // what it saves, with seven copies: a second rig that is over the limit, timed turn about with one that is not
        auto set = [e] (Rig& r) { r.engine (0, e); r.h[(size_t) layerP (0, lUniVoices)] = 7; r.keep = false; r.prepare(); for (int i = 0; i < 2; ++i) r.on (48 + i * 7); r.run (24000); };
        Rig r, f; set (r); set (f); r.d->loadSays = 0.72f; int n = 0; while (r.d->saving < 1 && ++n < 300) r.run (480); const double one = turnAbout (r, r, 1600, 5).a * 3000; n = 0; while (r.d->saving < 1.95f && ++n < 300) r.run (480); r.d->loadSays = 0.65f;
        const Pair p = turnAbout (f, r, 1600, 15); std::printf ("  %-6s 2 notes of 7: %.1f %%, fewer partials and grains %.1f %%, one copy %.1f %% (%.2f of it)\n", kEngineName[e], p.a * 3000, one, p.b * 3000, p.ratio); CHECK (p.ratio < 0.6 && r.finite && f.finite, "limit: saves");
    }
}
static void cpu()
{
    std::printf ("cpu at 48 kHz, of one core (measured while other jobs run)\n");
    auto load = [] (Rig& r, int notes) { r.keep = false; r.prepare(); for (int i = 0; i < notes; ++i) r.on (48 + i * 3); r.run (9600); double best = 1e9; for (int j = 0; j < 8; ++j) { const auto t = std::chrono::steady_clock::now(); r.run (4800); best = std::min (best, std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count() / 0.1); } return best * 100; };
    { Rig r; const double x = load (r, 0); std::printf ("  silent                      %5.2f %%\n", x); }
    for (int e = 0; e < kEngines; ++e) { Rig r; r.engine (0, e); const double x = load (r, 8); std::printf ("  %-10s 8 notes          %5.2f %%\n", kEngineName[e], x); }
    {   // tiny numbers: the same notes dying away for eight seconds may not cost more than while they sound. A second rig keeps them held, for the two to be timed turn about
        auto set = [] (Rig& r) { scene (r, 0, 0); r.keep = false; for (int l = 0; l < 8; ++l) r.h[(size_t) layerP (l, lR)] = 20; r.st.set (glob (uStopSilent), 0); r.prepare(); for (int i = 0; i < 6; ++i) r.on (48 + i * 3); r.run (9600); };
        Rig held, dying; set (held); set (dying); const double a = turnAbout (held, held, 2400, 5).a; for (int i = 0; i < 6; ++i) dying.off (48 + i * 3);
        double worst = 0; for (int j = 0; j < 20; ++j) { dying.run (7680); held.run (7680); worst = std::max (worst, turnAbout (held, dying, 1920, 5).ratio); }
        std::printf ("  six layers, seven ties, 6 notes: %.1f %%, dying away at worst %.2f of that\n", a * 2000, worst); CHECK (worst < 1.6, "slower while it dies away");
    }
    for (int k = 0; k < kTieKinds; ++k) for (int fall = 0; fall < 2; ++fall) { double x[2]; for (int t = 0; t < 2; ++t) { Rig r; r.d->factory = &sines; r.engine (0, eChoir); r.engine (1, fall ? eIdol : eIron); if (t) r.tie (0, 0, 1, k, 80); x[t] = load (r, 8); } std::printf ("  tie %-7s%-9s 8 notes %5.2f %%\n", kKind[k], fall ? "fallback" : "native", x[1] - x[0]); }
}
int main (int c, char** v)
{
    const std::string w = c > 1 ? v[1] : ""; if (w == "" || w == "same") same(); if (w == "" || w == "clicks") clicks(); if (w == "" || w == "voices") voices(); if (w == "" || w == "misc") misc(); if (w == "" || w == "limit") limit(); if (w == "" || w == "cpu") cpu();
    std::printf (fails ? "%d FAILED\n" : "all passed\n", fails); return fails != 0;
}
