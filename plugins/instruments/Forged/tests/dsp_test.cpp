// Forged: the plugin side (ForgedDsp.h: MIDI, the window's bank, undo, the saved text) and the offline render
// (ForgedRender.h). No JUCE: every check runs on the same code the plugin runs.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/instruments/Forged/Source plugins/instruments/Forged/tests/dsp_test.cpp -o /tmp/forged_dsp && /tmp/forged_dsp
#include <clocale>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>
#include <xmmintrin.h>
#include "ForgedDsp.h"
#include "ForgedRender.h"
using namespace fgd;

static int fails = 0;
static void check (bool ok, const std::string& what) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); if (! ok) ++fails; }

static std::vector<float> defaults() { std::vector<float> v (kNumParams); for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = kParams[i].def; return v; }

// a Dsp at 48 kHz in the given output, dry (no Hall, no Texture) unless wet
static std::unique_ptr<Dsp> makeDsp (sk::OutMode m = sk::OutMode::stereo, bool wet = false)
{
    auto d = std::make_unique<Dsp>(); d->prepare (48000); d->setOutput (m, 0.5); d->regenerate (7);
    auto v = defaults(); if (! wet) { v[pReverb] = 0; v[pTexMix] = 0; }
    d->setParams (v.data());
    return d;
}

// runs n samples in host blocks of B, calling setParams with v at each block; out: interleaved 8 slots
template <class F>
static std::vector<double> run (Dsp& d, std::vector<float>& v, long n, int B, F&& atSample)
{
    std::vector<double> out; out.reserve ((size_t) n * 8);
    for (long i = 0; i < n; i += B)
    {
        d.setParams (v.data());
        for (long j = i; j < std::min (n, i + B); ++j) { atSample (j); double o[8]; d.process (0, 0, o); for (double x : o) out.push_back (x); }
    }
    return out;
}

static double peakOf (const std::vector<double>& x, int c) { double p = 0; for (size_t i = (size_t) c; i < x.size(); i += 8) p = std::max (p, std::abs (x[i])); return p; }
static bool finite (const std::vector<double>& x) { for (double v : x) if (! std::isfinite (v)) return false; return true; }
static int liveVoices (const Dsp& d) { int n = 0; for (const auto& v : d.engine().voices) n += v.live ? 1 : 0; return n; }

int main()
{
    _mm_setcsr (_mm_getcsr() | 0x8040);
    std::setlocale (LC_ALL, "");

    // ---------- MIDI on a 7.1 track: every pad plays, finite, under the ceiling
    {
        auto d = makeDsp (sk::OutMode::surround71, true); auto v = defaults();
        bool ok = true; double pk = 0;
        for (int p = 0; p < kPads; ++p)
        {
            d->reset();
            auto y = run (*d, v, 48000, 256, [&] (long s) { if (s == 10) d->midiEvent (1, 1, 36 + p, 110); });
            ok = ok && finite (y); double pp = 0; for (int c = 0; c < 8; ++c) pp = std::max (pp, peakOf (y, c)); pk = std::max (pk, pp);
            if (pp < 0.02) ok = false;   // 0.4.0: the output sits about 5 dB lower; a riser is quiet in its first second
        }
        check (ok && pk < 0.8913 + 1e-4, "7.1: every pad plays, finite, sample peak " + std::to_string (pk) + " <= -1 dBFS");
    }

    // ---------- latency: what the host is told is where the hit lands, for every block phase and host block size
    {
        long lo = 1 << 30, hi = -1; int lat = 0;
        for (int B : { 1, 7, 32, 64, 333 })
            for (long p = 1000; p < 1032; ++p)
            {
                auto d = makeDsp(); auto v = defaults(); lat = d->getLatencySamples(); long first = -1;
                auto y = run (*d, v, 1800, B, [&] (long s) { if (s == p) d->midiEvent (1, 1, 37, 127); });
                for (long i = 0; i < 1800 && first < 0; ++i) if (std::abs (y[(size_t) i * 8]) + std::abs (y[(size_t) i * 8 + 1]) > 1e-7) first = i;
                lo = std::min (lo, first - p); hi = std::max (hi, first - p);
            }
        // the strike's own first sample is 0 (contact starts at no force), so the first non-zero sample is one later
        check (hi == lo && (lo == lat || lo == lat + 1), "note to sound " + std::to_string (lo) + ".." + std::to_string (hi) + " samples, latency reported " + std::to_string (lat) + " (sample-accurate, no jitter)");
        auto d = makeDsp();
        check (lat == kBlk + d->engine().latency(), "latency = 32-sample block + limiter look-ahead and true-peak window");
    }

    // ---------- the window's bank: edits without audio running are saved; undo and redo
    {
        auto d = makeDsp();
        const std::string s0 = d->saveExtra();
        Bank b = d->uiBank(); b.pads[3].L[0].dly = 2800.0f; b.pads[3].setName ("Edited while stopped");
        d->uiEdit (b, true);   // no process() call: the host is stopped
        Bank back = factoryBank(); check (bankFromText (d->saveExtra(), back) && std::string (back.pads[3].name) == "Edited while stopped" && back.pads[3].L[0].dly == 2800.0f,
                                          "an edit with the host stopped is in the saved text at once (2800 ms delay kept)");
        check (d->canUndo() && d->uiUndo() && d->saveExtra() == s0 && d->uiRedo() && d->saveExtra() != s0, "undo and redo of a pad edit");
        for (int i = 0; i < 60; ++i) { Bank e = d->uiBank(); e.pads[0].vary = (float) i / 100.0f; d->uiEdit (e, true); }
        int undos = 0; while (d->uiUndo()) ++undos;
        check (undos >= 50, "undo steps kept: " + std::to_string (undos) + " (at least 50)");
        // a drag is one step: edits with snapshot false add none
        auto d2 = makeDsp(); Bank e = d2->uiBank();
        for (int i = 0; i < 20; ++i) { e.pads[1].L[0].p[0] = (float) i / 20.0f; d2->uiEdit (e, i == 0); }
        int n2 = 0; while (d2->uiUndo()) ++n2;
        check (n2 == 1, "a knob drag (20 changes) is one undo step");
        // the audio thread takes the window's bank at its next block
        auto d3 = makeDsp(); Bank z = d3->uiBank(); z.pads[5].n = 1; z.pads[5].L[0].lvl = 0.0f; d3->uiEdit (z, true);
        auto v = defaults(); d3->setParams (v.data());
        check (d3->engine().bank.pads[5].n == 1 && d3->engine().bank.pads[5].L[0].lvl == 0.0f, "the audio thread takes the edited bank at the next block");
    }

    // ---------- the saved text: forged1 still loads, forged2 round trips, locale does not matter, bad numbers are refused
    {
        const std::string v1 = "forged1;Sword slash|0.35|2|1,0,1,0.8,0,0,0,0.1,0,0.25,0.78,0.3,0.4,0.6,0.35,0,0.55,0.05,0.6|1,4,1,0.35,0,0,0,0.3,0,0.25,0.6,0.28,0.35,0.5,0.3,0,0.5,0.1,0;"
                               "Sword clash|0.3|2|0,0,1,0.9,0,0,0,0.15,0,0.3,0.85,0.22,0.97,0.3,0.6,0.05,0.1,0,0.15|1,0,1,0.45,0,0,0,0.1,0,0.25,0.85,0.12,0.35,0.5,0.2,0,0.7,0.1,0;";
        Bank b; const bool ok = bankFromText (v1, b);
        check (ok && std::string (b.pads[1].name) == "Sword clash" && b.pads[1].n == 2 && std::abs (b.pads[1].L[0].p[9] - 0.15f) < 1e-6f && b.pads[1].L[0].p[8] == 0.0f,
               "a 0.1.0 session (forged1) loads: Strike Grit moves to its new place, Punch off");
        Bank f = factoryBank(); f.pads[2].takes = 4; f.pads[2].seed = 4000000000u; f.pads[2].choke = 3; f.pads[2].L[0].solo = true; f.pads[2].L[0].sync = true; f.pads[2].L[0].beats = 1.5f;
        f.pads[2].L[0].p[0] = 0.12345f; f.pads[2].setName ("Bl\xc3\xbc" "de | test");
        const std::string t = bankToText (f); Bank g; bankFromText (t, g);
        check (bankToText (g) == t && g.pads[2].takes == 4 && g.pads[2].seed == 4000000000u && g.pads[2].choke == 3 && g.pads[2].L[0].solo && g.pads[2].L[0].sync && g.pads[2].L[0].beats == 1.5f,
               "forged2 round trip (takes, seed, choke, solo, beats, a UTF-8 name)");
        const char* loc = std::setlocale (LC_NUMERIC, "de_DE.UTF-8"); if (! loc) loc = std::setlocale (LC_NUMERIC, "fr_FR.UTF-8");
        const std::string t2 = bankToText (f); Bank h; bankFromText (t2, h);
        // (the text code calls no locale-dependent function: no printf, no strtod)
        check (t2 == t && bankToText (h) == t, std::string ("the same text under a comma locale (") + (loc ? loc : "none installed here: C locale") + ")");
        std::setlocale (LC_NUMERIC, "C");
        std::string bad = t; const size_t at = bad.find ("0.12345"); bad.replace (at, 7, "nan");
        Bank k; bankFromText (bad, k);
        check (std::isfinite (k.pads[2].L[0].p[0]) && k.pads[2].L[0].p[0] == typeInfo (k.pads[2].L[0].type).knobs[0].def, "a 'nan' in the text falls back to the default");
        auto d = makeDsp(); check (d->loadExtra ("forged2;junk|||;") && d->uiBank().pads[0].n >= 0, "junk text loads without harm");
        check (! d->uiLoadText ("not a bank") && d->uiLoadText (t) && d->uiBank().pads[2].takes == 4, "bank files: a bank loads, anything else is refused");
    }

    // ---------- notes 36 to 51 only
    {
        auto d = makeDsp(); auto v = defaults();
        run (*d, v, 64, 64, [&] (long s) { if (s == 0) d->midiEvent (1, 1, 60, 100); });
        const int off = liveVoices (*d);
        auto e = makeDsp(); v[pNotesOnly] = 1.0f;
        run (*e, v, 64, 64, [&] (long s) { if (s == 0) e->midiEvent (1, 1, 60, 100); });
        const int on = liveVoices (*e);
        run (*e, v, 64, 64, [&] (long s) { if (s == 0) e->midiEvent (1, 1, 36, 100); });
        check (off > 0 && on == 0 && liveVoices (*e) > 0, "note 60 plays pad 9 unless Notes 36 to 51 only is on; note 36 always plays");
    }

    // ---------- pad level (a host parameter): 0 silences the pad, and it glides
    {
        auto d = makeDsp(); auto v = defaults(); v[pPad1 + 11] = 0.0f;
        auto y = run (*d, v, 48000, 128, [&] (long s) { if (s == 0) d->midiEvent (1, 1, 36 + 11, 120); });
        check (peakOf (y, 0) < 1e-6, "Pad 12 Level at 0 silences pad 12");
        auto e = makeDsp(); v[pPad1 + 11] = 100.0f; double maxStep = 0, prev = 0;
        auto z = run (*e, v, 96000, 128, [&] (long s) { if (s == 0) e->midiEvent (1, 1, 47, 120); if (s == 48000) v[pPad1 + 11] = 0.0f; });
        for (long i = 48000 + 128; i < 48000 + 2000; ++i) { const double a = z[(size_t) i * 8]; if (i > 48000 + 128) maxStep = std::max (maxStep, std::abs (a - prev)); prev = a; }
        double before = 0; for (long i = 47000; i < 48000; ++i) before = std::max (before, std::abs (z[(size_t) i * 8] - z[(size_t) (i - 1) * 8]));
        check (maxStep <= before * 1.5 + 1e-6, "Pad Level moved during a hit: no step (largest step " + std::to_string (maxStep) + " vs " + std::to_string (before) + " before)");
    }

    // ---------- fold to stereo: a 7.1 track hears only L and R
    {
        auto d = makeDsp (sk::OutMode::surround71, true); auto v = defaults(); v[pFold] = 1.0f;
        auto y = run (*d, v, 48000, 256, [&] (long s) { if (s == 0) d->midiEvent (1, 1, 36 + 11, 120); });
        double rest = 0; for (int c = 2; c < 8; ++c) rest = std::max (rest, peakOf (y, c));
        check (peakOf (y, 0) > 0.05 && rest == 0.0 && peakOf (y, 0) <= 0.8913 + 1e-4, "Fold to stereo: L and R only, still under the ceiling");
    }

    // ---------- takes: locked and round robin (each hit's knobs after Variation tell the takes apart)
    {
        auto takes = [] (int takesSetting, int count) {
            Bank b = factoryBank(); b.pads[1].takes = takesSetting;
            auto e = std::make_unique<Engine>(); e->prepare (48000); e->bank = b; Rng seeds (99u);
            std::vector<std::vector<double>> out;
            for (int k = 0; k < count; ++k)
            {
                e->panic(); e->trigger (1, 1.0, seeds.u32() | 1u);
                std::vector<double> h; for (const auto& vo : e->voices) if (vo.live) for (int q = 0; q < kMaxKnobs; ++q) h.push_back (vo.h.p[q]);
                out.push_back (h);
            }
            return out; };
        auto a = takes (1, 2), r = takes (3, 4), n = takes (0, 2);
        check (a[0] == a[1], "takes locked: two hits are the same take");
        check (r[0] == r[3] && r[0] != r[1] && r[1] != r[2] && r[0] != r[2], "round robin of 3: hit 4 = hit 1, hits 1 2 3 differ");
        check (n[0] != n[1], "new every hit: two hits differ");
        // and the sound: a locked pad renders the same twice from a reset
        Bank b = factoryBank(); b.pads[1].takes = 1;
        auto d = makeDsp(); d->uiEdit (b, true); auto v = defaults();
        auto y1 = run (*d, v, 24000, 512, [&] (long s) { if (s == 0) d->midiEvent (1, 1, 37, 120); });
        d->reset();
        auto y2 = run (*d, v, 24000, 512, [&] (long s) { if (s == 0) d->midiEvent (1, 1, 37, 120); });
        check (y1 == y2, "a locked pad sounds the same on every hit");
    }

    // ---------- choke group, solo, mute
    {
        Bank b = factoryBank(); b.pads[14].choke = 2; b.pads[11].choke = 2;
        auto d = makeDsp(); d->uiEdit (b, true); auto v = defaults();
        run (*d, v, 24000, 256, [&] (long s) { if (s == 0) d->midiEvent (1, 1, 36 + 14, 120); });
        int riser = 0; for (const auto& vo : d->engine().voices) riser += vo.live && vo.pad == 14 ? 1 : 0;
        run (*d, v, 960, 256, [&] (long s) { if (s == 0) d->midiEvent (1, 1, 36 + 11, 120); });
        int after = 0; for (const auto& vo : d->engine().voices) after += vo.live && vo.pad == 14 ? 1 : 0;
        check (riser > 0 && after == 0, "choke: Trailer hit stops Riser to hit in the same group (" + std::to_string (riser) + " voices to " + std::to_string (after) + ")");
        Bank s = factoryBank(); s.pads[11].L[1].solo = true;
        auto e = makeDsp(); e->uiEdit (s, true);
        run (*e, v, 64, 64, [&] (long q) { if (q == 0) e->midiEvent (1, 1, 47, 120); });
        Bank m = factoryBank(); m.pads[11].L[0].on = false;
        auto f = makeDsp(); f->uiEdit (m, true);
        run (*f, v, 64, 64, [&] (long q) { if (q == 0) f->midiEvent (1, 1, 47, 120); });
        check (liveVoices (*e) == 1 && liveVoices (*f) == factoryBank().pads[11].n - 1, "solo plays one layer; mute drops one");
    }

    // ---------- Delay in beats, and Land on end
    {
        Bank b = factoryBank(); Pad& P = b.pads[0]; P.n = 1; P.vary = 0; P.L[0].sync = true; P.L[0].beats = 2.0f;
        auto d = makeDsp(); d->uiEdit (b, true); d->setTransport (120.0, 0.0, true); auto v = defaults();
        run (*d, v, 32, 32, [&] (long s) { if (s == 0) d->midiEvent (1, 1, 36, 120); });
        long w = -1; for (const auto& vo : d->engine().voices) if (vo.live) w = vo.wait;
        check (std::abs (w - 48000) <= 64, "Delay of 2 beats at 120 BPM waits 1 s (" + std::to_string (w) + " samples)");
        // Riser to hit: the hit layers start where this take's riser ends
        bool ok = true;
        for (unsigned seed = 1; seed <= 6; ++seed)
        {
            auto e = std::make_unique<Engine>(); e->prepare (48000); e->trigger (14, 1.0, seed * 977u);
            long riseLen = -1, hitWait = -1;
            for (const auto& vo : e->voices) { if (! vo.live) continue; if (vo.type == tRise) riseLen = vo.wait + (long) vo.len; else hitWait = std::max (hitWait, vo.wait); }
            if (riseLen < 0 || std::abs (hitWait - riseLen) > (long) (0.002 * 48000)) ok = false;
        }
        check (ok, "Land on end: the hit starts within 2 ms of the riser's end, take by take");
    }

    // ---------- the render: takes and stems, the layout of the files
    {
        render::Job j; j.bank = factoryBank(); auto v = defaults(); masterFromParams (v.data(), j.master);
        j.pad = 1; j.takes = 2; j.fmt = 1; j.stems = true; j.maxSec = 6.0;
        const auto files = render::renderJob (j);
        const int layers = j.bank.pads[1].n;
        bool shape = files.size() == (size_t) (2 * (1 + layers));
        double pk = 0; long onset = 1 << 30;
        for (const auto& f : files)
        {
            shape = shape && f.nc == 6 && ! f.audio.empty() && f.audio.size() % 6 == 0;
            for (size_t i = 0; i < f.audio.size(); ++i) { pk = std::max (pk, (double) std::abs (f.audio[i])); if (std::abs (f.audio[i]) > 1e-4 && (long) (i / 6) < onset) onset = (long) (i / 6); }
        }
        check (shape, "2 takes of Sword clash in 5.1 with stems: " + std::to_string (files.size()) + " files of 6 channels");
        check (pk <= 0.8913 + 1e-4 && onset < 96, "render peaks " + std::to_string (pk) + ", the hit at the start of the file (" + std::to_string (onset) + " samples in)");
        check (files[0].audio != files[(size_t) (1 + layers)].audio, "the two takes differ");
        const auto b = render::wavBytes (files[0].audio, 6, 48000.0);
        const unsigned fmtTag = (unsigned) b[20] | ((unsigned) b[21] << 8), nch = b[22], mask = (unsigned) b[40] | ((unsigned) b[41] << 8);
        check (fmtTag == 0xFFFE && nch == 6 && mask == 0x60F && b.size() == 68 + files[0].audio.size() * 3, "5.1 WAV: extensible, 6 channels, speaker mask 0x60F, 24-bit");
        // a stem lines up with its take: the take's first sound is no earlier than the stems'
        long so = 1 << 30; for (int l = 1; l <= layers; ++l) { const auto& a = files[(size_t) l].audio; for (size_t i = 0; i < a.size(); ++i) if (std::abs (a[i]) > 1e-4) { so = std::min (so, (long) (i / 6)); break; } }
        long fo = -1; for (size_t i = 0; i < files[0].audio.size(); ++i) if (std::abs (files[0].audio[i]) > 1e-4) { fo = (long) (i / 6); break; }
        check (so == fo, "stems line up with the take (first sound at " + std::to_string (fo) + " and " + std::to_string (so) + ")");
        render::Job one = j; one.takes = 1; one.stems = false; one.fmt = 2; one.pad = 0;
        const auto s71 = render::renderJob (one);
        check (s71.size() == 1 && s71[0].nc == 8 && render::wavBytes (s71[0].audio, 8, 48000.0)[40] == 0x3F, "7.1 render: one file, 8 channels, mask 0x63F");
    }

    // ---------- 0.4.0: a factory preset loads its kit (undoable); a program set while a session restores keeps the saved pads
    {
        auto d = makeDsp();
        d->presetApplied (3);
        check (bankToText (d->uiBank()) == bankToText (kitBank (3)) && std::string (d->uiBank().pads[0].name) == "Braam low", "preset 3 loads the kit Brass and braams");
        check (d->uiUndo() && bankToText (d->uiBank()) == bankToText (factoryBank()), "Undo takes a kit back");
        Bank mine = kitBank (5); mine.pads[2].setName ("Mine"); const std::string saved = bankToText (mine);
        auto e = makeDsp(); e->loadExtra (saved); e->presetApplied (0);
        check (e->saveExtra() == saved, "a program set while a session restores leaves the saved pads alone");
        e->presetApplied (99); check (e->saveExtra() == saved, "a preset past the kits changes nothing");
        bool names = true; for (int k = 0; k < kNumKits; ++k) names = names && std::string (kitName (k)) == presets()[(size_t) k].name;
        check (names && (int) presets().size() == kNumKits, "every preset has its kit, in the same order");
    }

    std::printf (fails ? "%d FAILED\n" : "ALL PASS\n", fails);
    return fails ? 1 : 0;
}
