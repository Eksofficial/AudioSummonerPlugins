// Shade's engine without a host:
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Shade/Source plugins/alternative/Shade/tests/t_shade.cpp -o t_shade && ./t_shade
#include "ShadeDsp.h"
#include <chrono>
#include <cstdio>
#include <memory>
using namespace shd;

static int fails = 0;
static void check (bool ok, const char* what) { std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", what); if (! ok) ++fails; }

struct Rig
{
    std::unique_ptr<Dsp> d = std::make_unique<Dsp>();
    double sr;
    std::vector<float> v;
    std::vector<std::array<int, 3>> midi;   // status, d1, d2
    float peak = 0.0f;
    explicit Rig (double rate) : sr (rate)
    {
        d->prepare (sr);
        d->regenerate (1);
        v.resize (kNumParams);
        for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = kParams[i].def;
        set (pThru, 0);
    }
    void set (int i, float x) { v[(size_t) i] = x; d->setParams (v.data()); }
    template <class Fn> void run (double seconds, Fn&& in)
    {
        peak = 0.0f;
        const int n = (int) (seconds * sr);
        for (int i = 0; i < n; ++i)
        {
            if (i % 256 == 0) { d->setParams (v.data()); d->takeMidi ([this] (int, int s, int a, int b) { midi.push_back ({ s, a, b }); }); }
            double o[8] = {};
            const float x = in (i / sr);
            d->process (x, x, o);
            peak = std::max (peak, (float) std::max (std::abs (o[0]), std::abs (o[1])));
            if (! std::isfinite (o[0]) || ! std::isfinite (o[1])) { check (false, "output is finite"); return; }
        }
        d->takeMidi ([this] (int, int s, int a, int b) { midi.push_back ({ s, a, b }); });
    }
    void quiet (double seconds) { run (seconds, [] (double) { return 0.0f; }); }
    Dsp::View view() { auto x = std::make_unique<Dsp::View>(); d->fillView (*x); return *x; }
    Take take()
    {
        Take t;
        t.sr = sr;
        const int len = (int) d->memMeta()[0], cap = d->memSlotCap();
        t.L.assign (d->memAudio().begin(), d->memAudio().begin() + len);
        t.R.assign (d->memAudio().begin() + cap, d->memAudio().begin() + cap + len);
        const auto vw = view();
        t.keys.assign (vw.keys, vw.keys + vw.nKeys);
        t.keysLength = vw.keysLength;
        return t;
    }
    Score grabAndRead (int read)
    {
        d->event (Dsp::evGrab, 0, 0, 0);
        quiet (3.0);
        set (pRead, (float) read);
        const auto t0 = std::chrono::steady_clock::now();
        const auto s = readTake (take(), read, 50, 120.0f, view().take);
        std::printf ("      read %s of a %.1f s grab in %.2f s\n", kReadNames[read], s.length, std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count());
        const auto text = save (s);
        Score back;
        check (load (text, back) && save (back) == text, "a score survives saving and loading");
        check (d->loadExtra (text), "the engine takes the score");
        d->setParams (v.data());
        return s;
    }
};

// A four-note line: A3 C4 E4 D4, half a second each, the last with a slide.
static float line (double t)
{
    static double ph = 0.0; static double last = -1.0;
    if (t < last) ph = 0.0;
    const double dt = last < 0 || t < last ? 0.0 : t - last; last = t;
    if (t < 0.5 || t >= 2.5) return 0.0f;
    const int k = (int) ((t - 0.5) / 0.5);
    const int notes[4] = { 57, 60, 64, 62 };
    const double in = t - 0.5 - k * 0.5;
    const double bend = k == 3 ? 1.5 * in / 0.5 : 0.0;
    ph += midiToHz (notes[k] + bend) * dt;
    const double env = std::min (1.0, in / 0.01) * std::exp (-in * 1.5) * std::min (1.0, (0.5 - in) / 0.02);
    return (float) (0.5 * env * (std::sin (2 * kPi * ph) + 0.4 * std::sin (4 * kPi * ph) + 0.2 * std::sin (6 * kPi * ph)));
}

int main()
{
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        std::printf ("-- %.0f Hz\n", sr);
        Rig r (sr);
        r.set (pLast, 2);                          // 8 s
        r.set (pThru, 1);
        r.run (3.0, line);
        check (r.peak > 0.3f, "the input passes through");
        r.set (pThru, 0);
        r.quiet (0.5);
        const auto s = r.grabAndRead (rNotes);
        auto vw = r.view();
        check (vw.take == 1 && ! vw.copying && vw.takeLen > 0, "the grab finished");
        std::printf ("      grab is %.2f s, %zu notes:", vw.takeLen / sr, s.notes.size());
        for (const auto& n : s.notes) std::printf (" %d@%.2f-%.2f", n.midi, n.start, n.end);
        std::printf ("\n");
        check (std::abs (vw.takeLen / sr - 2.04) < 0.15, "the silence at both ends was cut off");
        check (s.notes.size() == 4 && s.notes[0].midi == 57 && s.notes[1].midi == 60 && s.notes[2].midi == 64 && (s.notes[3].midi == 62 || s.notes[3].midi == 63), "the four notes were heard");
        check (s.notes.size() == 4 && std::abs (s.laneAt (s.bend, s.notes[3].start + 0.4f) - s.laneAt (s.bend, s.notes[3].start + 0.08f) - 0.96f) < 0.25f, "and the slide in the last one is in the bend lane");
        check (s.slices.size() >= 4 && s.slices.size() <= 6, "cut into its notes");

        // keys
        r.set (pKeys, kSlices); r.d->midiEvent (1, 1, 37, 100); r.quiet (0.2);
        check (r.peak > 0.05f, "a slice key plays"); check ((r.view().lit & 2u) != 0, "its lamp is lit");
        r.d->midiEvent (2, 1, 37, 0); r.quiet (0.5); r.quiet (0.1); check (r.peak == 0.0f, "and stops when let go");
        r.set (pKeys, kPitched); r.d->midiEvent (1, 1, 72, 100); r.quiet (1.0); check (r.peak > 0.05f, "a pitched key plays"); r.d->midiEvent (2, 1, 72, 0); r.quiet (0.5);
        r.midi.clear();
        r.set (pKeys, kGhost); r.d->midiEvent (1, 1, 60, 100); r.quiet (2.5); check (r.peak > 0.05f, "the ghost plays");
        r.d->midiEvent (2, 1, 60, 0); r.quiet (0.5); r.quiet (0.1); check (r.peak == 0.0f, "and ends");
        int on = 0, off = 0, bends = 0; for (const auto& m : r.midi) { if (m[0] == 0x90) ++on; if (m[0] == 0x80) ++off; if (m[0] == 0xE0) ++bends; }
        std::printf ("      MIDI out: %d on, %d off, %d bends\n", on, off, bends);
        check (on == 4 && off == 4 && bends > 10, "the ghost sends its notes and bends");

        std::vector<float> L, R;
        renderGhost (r.d->heard(), GhostSettings {}, nullptr, 0, sr, L, R);
        float pk = 0; for (float x : L) pk = std::max (pk, std::abs (x));
        check (L.size() > (size_t) (1.8 * sr) && pk > 0.1f, "the ghost renders for dragging out");
        const auto mid = toMidi (r.d->heard(), GhostSettings {}, 120.0f);
        check (mid.size() > 200 && mid[0] == 'M', "and writes MIDI");
        r.set (pQuant, 2);
        const auto& q = r.d->heard().played;
        check (q.size() == 4 && std::abs (std::fmod (q[2].start - q[0].start + 0.001, 0.25)) < 0.01, "quantize snaps to eighths");
        r.set (pQuant, 0);

        // the other ways of listening
        for (int read : { rChords, rDrums, rEffect })
        {
            Rig k (sr); k.set (pLast, 2); k.run (3.0, line); k.quiet (0.5);
            const auto sc = k.grabAndRead (read);
            check (! sc.empty(), "something was heard");
            k.set (pKeys, kGhost); k.d->midiEvent (1, 1, 60, 100); k.quiet (1.0); check (k.peak > 0.02f, "its ghost plays"); k.d->midiEvent (2, 1, 60, 0); k.quiet (1.0);
            k.quiet (0.1); check (k.peak < 0.001f, "and ends");
            check (toMidi (sc, GhostSettings {}, 120.0f).size() > 40, "and has MIDI");
        }

        // MIDI in: the keys are the take
        Rig m (sr); m.set (pRead, rMidiIn); m.set (pLast, 2);
        m.quiet (0.5); m.d->midiEvent (1, 1, 50, 90); m.quiet (0.5); m.d->midiEvent (2, 1, 50, 0); m.d->midiEvent (1, 1, 53, 70); m.quiet (0.5); m.d->midiEvent (2, 1, 53, 0); m.quiet (0.2);
        check (m.peak == 0.0f, "keys do not trigger while they are being recorded");
        const auto ms = m.grabAndRead (rMidiIn);
        check (ms.notes.size() == 2 && ms.notes[0].midi == 50 && std::abs (ms.notes[1].start - 0.5f) < 0.01f, "the played keys are the notes");

        // the whole ring, asked for at once
        Rig z (sr); z.set (pLast, 4); z.run (36.0, [] (double t) { return (float) (0.2 * std::sin (2 * kPi * 110.0 * t)); });
        z.d->event (Dsp::evGrab, 0, 0, 0); z.run (3.0, [] (double) { return 0.1f; });
        check (std::abs (z.view().takeLen / sr - 30.0) < 0.05 && ! z.view().copying, "thirty seconds are grabbed while recording goes on");
        z.d->restart(); check (z.view().takeLen > 0, "a restart keeps the grab");
        Rig e (sr); e.quiet (1.0); e.d->event (Dsp::evGrab, 0, 0, 0); e.quiet (0.5); check (e.view().takeLen == 0 && e.view().take == 1, "grabbing silence gives nothing");
        e.set (pKeys, kPitched); e.d->midiEvent (1, 1, 60, 100); e.quiet (0.2); check (e.peak == 0.0f, "and its keys are silent");
    }
    // surround: every channel passes, the recording is a fold of them
    {
        std::printf ("-- surround and mono\n");
        Rig r (48000.0); r.set (pThru, 1); r.d->setLayoutMask (63);
        bool through = true;
        for (int i = 0; i < 4800; ++i) { double in[8] = { 0.1, 0.2, 0.3, 0.05, 0.15, 0.25, 0, 0 }, o[8] = {}; r.d->processMulti (in, 6, o); for (int k = 0; k < 8; ++k) through = through && std::abs (o[k] - in[k]) < 1.0e-9; }
        check (through, "5.1 passes through channel for channel");
        Rig m (48000.0); m.set (pThru, 1); m.d->setLayoutMask (4);
        double in[8] = { 0, 0, 0.5, 0, 0, 0, 0, 0 }, o[8] = {};
        for (int i = 0; i < 48000; ++i) { in[2] = 0.5 * std::sin (i * 0.03); for (auto& x : o) x = 0.0; m.d->processMulti (in, 1, o); }
        check (std::abs (o[2] - in[2]) < 1.0e-9 && o[0] == 0.0, "a mono track stays on its one channel");
        m.d->event (Dsp::evGrab, 0, 0, 0); for (int i = 0; i < 48000; ++i) { double z[8] = {}, y[8] = {}; m.d->processMulti (z, 1, y); }
        check (m.view().takeLen > 40000, "and is recorded");
    }

    // MIDI files: what Shade writes comes back, and drums and chords are told apart
    {
        std::printf ("-- MIDI files\n");
        auto events = [] (const std::vector<uint8_t>& f)   // (the writer's own format: one track, 960 ticks, one tempo)
        {
            std::vector<MidiEv> ev;
            size_t i = 22; long long tick = 0; double us = 500000.0;
            while (i < f.size())
            {
                long long d = 0; uint8_t b; do { b = f[i++]; d = (d << 7) | (b & 127); } while (b & 128);
                tick += d;
                const int st = f[i++];
                if (st == 0xFF) { const int type = f[i++], len = f[i++]; if (type == 0x51) us = (f[i] << 16) | (f[i + 1] << 8) | f[i + 2]; i += (size_t) len; continue; }
                ev.push_back ({ (double) tick * us / 960.0 / 1.0e6, st, f[i], f[i + 1] }); i += 2;
            }
            return ev;
        };
        Score a; a.read = rNotes; a.take = 1; a.length = 1.2f;
        a.notes = { { 0.0f, 0.5f, 57, 100, 0.0f }, { 0.6f, 1.2f, 60, 80, 0.6f } };
        for (int i = 0; i < 220; ++i) { a.bend.push_back (i < 100 ? 0.0f : 1.0f); a.vol.push_back (i < 100 ? 0.5f : 1.0f); }
        a.quantize (0);
        const auto b = scoreFromMidi (events (toMidi (a, GhostSettings {}, 120.0f)), 120.0f, 50, 2);
        check (b.read == rNotes && b.notes.size() == 2 && b.notes[1].midi == 60 && std::abs (b.notes[1].start - 0.6f) < 0.005f, "notes come back from MIDI");
        check (std::abs (b.laneAt (b.bend, 0.9f) - 1.0f) < 0.02f && std::abs (b.laneAt (b.vol, 0.2f) - 0.5f) < 0.02f, "with their bend and volume lanes");
        Score back; check (load (save (b), back) && save (back) == save (b), "and survive saving");
        const auto c = scoreFromMidi ({ { 1.0, 0x90, 60, 90 }, { 1.0, 0x90, 64, 90 }, { 2.0, 0x80, 60, 0 }, { 2.0, 0x80, 64, 0 } }, 120.0f, 50, 3);
        check (c.read == rChords && c.notes.size() == 2 && c.notes[0].start == 0.0f, "notes together are chords, from the first note");
        const auto d = scoreFromMidi ({ { 0.0, 0x99, 36, 100 }, { 0.1, 0x89, 36, 0 }, { 0.5, 0x99, 38, 100 }, { 0.6, 0x89, 38, 0 } }, 120.0f, 50, 4);
        check (d.read == rDrums && d.drums.size() == 2 && d.drums[0].midi == 0 && d.drums[1].midi == 1, "channel 10 is drums");
        Rig e (48000.0); e.set (pLast, 2); e.run (3.0, line); e.quiet (0.3);
        const auto fx = e.grabAndRead (rEffect);
        const auto g = scoreFromMidi (events (toMidi (fx, GhostSettings {}, 120.0f)), 120.0f, 50, 5);
        check (g.read == rEffect && std::abs (g.move.size() - fx.move.size()) < 8, "the movement MIDI comes back as movement");
        check (scoreFromMidi ({}, 120.0f, 50, 6).empty(), "an empty file gives nothing");
        // in the engine: no audio, the keys play the notes
        Rig m (48000.0);
        std::vector<float>& meta = m.d->memMeta();
        meta[2] = meta[5] = 7.0f; m.d->memorySwapped();
        Score f7 = b; f7.take = 7;
        check (m.d->loadExtra (save (f7)), "a MIDI score goes in");
        m.set (pKeys, kSlices); m.d->midiEvent (1, 1, 60, 100); m.quiet (0.3); check (m.peak > 0.05f, "and any key plays it");
    }

    // a damaged or foreign saved state
    Score bad;
    check (! load ("nonsense", bad) && ! load ("SHADE1 1 50 1 10 20 9999999", bad) && ! load ("SHADE1 0 50", bad), "a broken score is refused");
    std::printf ("%d failed\n", fails);
    return fails == 0 ? 0 : 1;
}
