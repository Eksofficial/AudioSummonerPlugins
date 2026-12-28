// The look-ahead (Best spot, By itself): the sound passes unchanged and late by what the host is told, a chosen cut is never later than asked and
// is the same wherever playback began, at any block size and in every layout; its ending is the one the file has from there; quick notes all
// count; settings stay on their sound; By itself cuts each sound once, also over room tone; changing the way while it plays does not click.
// (Generated sounds: that the places exist and are found, not that they sound better.)
#include "fsk_test.h"
struct Rig
{
    std::unique_ptr<Dsp> d = std::make_unique<Dsp>(); std::vector<float> p = defaults(); Buf L, R; double sr; long long at = 0;
    Rig (double s, int way, int look = 2) : sr (s) { d->prepare (sr); d->regenerate (9); d->reset(); p[pWay] = (float) way; p[pLook] = (float) look; }
    // fn (i) before each sample; settings and the timeline go in on block starts
    template <class F> void run (const St& s, int from, int to, int block, F fn, bool timeline = true)
    {
        for (int i = from; i < to; ++i)
        {
            if ((i - from) % block == 0) { fn (i, true); if (timeline) d->setPlayhead (i, true); d->setParams (p.data()); }
            fn (i, false); double o[8]; const bool in = i < (int) s.L.size(); d->process (in ? s.L[(size_t) i] : 0, in ? s.R[(size_t) i] : 0, o); L.push_back ((float) o[0]); R.push_back ((float) o[1]);
        }
    }
    Dsp::View view() const { Dsp::View v; d->fillView (v); return v; }
};
static double diff (const Buf& a, int ao, const Buf& b, int bo, int n) { double m = 0; for (int i = 0; i < n; ++i) m = std::max (m, (double) std::abs (a[(size_t) (ao + i)] - b[(size_t) (bo + i)])); return m; }
// words with gaps between them, over a little noise
static St words (double sr, double secs, unsigned seed, double gapLo = 0.08, double gapHi = 0.35)
{
    St v = makeSound (sVoice, sr, secs), s; const int n = (int) (secs * sr); s.L.assign ((size_t) n, 0); s.R = s.L; sk::Rng r; r.seed (seed);
    for (double t = 0.05; t < secs - 0.3;) { const double len = r.range (0.1, 0.35); const int a = (int) (t * sr), m = (int) (len * sr); for (int i = 0; i < m && a + i < n; ++i) { const float g = (float) (std::min (1.0, i / (0.01 * sr)) * std::min (1.0, (m - i) / (0.06 * sr))); s.L[(size_t) (a + i)] = g * v.L[(size_t) (a + i)]; s.R[(size_t) (a + i)] = 0.8f * s.L[(size_t) (a + i)]; } t += len + r.range (gapLo, gapHi); }
    return s;
}
int main (int argc, char** argv)
{
    const char only = argc > 1 ? argv[1][0] : 0; const double sr = 48000; Voice v; v.prepare (sr); Buf eL, eR;
    if (! only || only == 'a')
    {   // passing, the place, the ending, playback against render
        double pass = 0, end = 0; int late = 0, n = 0, same = 0, earlier = 0; double far = 0;
        for (int snd : { (int) sSpell, (int) sEngine, (int) sReload, 100 }) for (int k = 0; k < 4; ++k)
        {
            const St s = snd == 100 ? words (sr, 4, 5) : makeSound (snd, sr, 4.0); const int askAt = 90000 + 7919 * k + 1234;
            auto go = [&] (int from, int block) { Rig g (sr, wayBest, k % 3); g.p[pEnding] = (float) ((k * 3 + snd) % kNumEndings); g.run (s, from, askAt + 70000, block, [&] (int i, bool b) { if (! b && i == askAt) g.d->midiEvent (1, 1, 60, 100); }); return g; };
            Rig a = go (0, 512), b = go (24000 + k * 5000, 137);
            const int lat = a.d->getLatencySamples(); const auto w = a.view(); const int back = (int) std::lround ((w.asked - w.chosen) * sr), cut = askAt - back;
            pass = std::max (pass, diff (a.L, lat, s.L, 0, cut)); late += back < 0; ++n; earlier += back > 0; far = std::max (far, back / 48.0);
            renderCancel (v, s.L.data(), s.R.data(), (int) s.L.size(), cut, sr, a.p.data(), 9, 0, false, eL, eR);
            end = std::max (end, diff (a.L, cut + lat, eL, 0, std::min ((int) eL.size(), 60000 - lat)));
            const int off = 24000 + k * 5000; same += diff (a.L, askAt - 20000, b.L, askAt - 20000 - off, 80000) == 0.0;
            CHECK (lat == Dsp::latencyFor (a.p.data(), sr) && lat <= a.d->maxLatencySamples(), "latency");
        }
        printf ("passing: %.2g off; %d cuts, %d later than asked, %d moved (at most %.0f ms); against the file %.2g; playback = render from elsewhere, another block size: %d\n", pass, n, late, earlier, far, end, same);
        CHECK (pass < 1e-7 && late == 0 && end < 1e-6 && same == n && earlier > n / 2, "best spot");
    }
    if (! only || only == 'b')
    {   // are the places better? the level at the cut against the loudest of the second before it, in words
        const St s = words (sr, 40, 3); double under[4] = {}; const int asks = 150;
        for (int w = 0; w < 4; ++w) { sk::Rng r; r.seed (2); Rig g (sr, w == 0 ? wayExact : wayBest, w - 1); g.d->setPlayhead (0, true); g.d->setParams (g.p.data()); const int look = w == 0 ? 0 : g.d->getLatencySamples() - 72; std::vector<int> at; for (int i = 0; i < asks; ++i) at.push_back (60000 + r.below (1700000)); std::sort (at.begin(), at.end()); size_t k = 0; sk::CutSpot c; c.prepare (sr, 0.25);
            for (int i = 0; i < (int) s.L.size() && k < at.size(); ++i) { while (k < at.size() && at[k] == i) { const int cut = i - (look > 0 ? c.choose (look) : 0); double top = 0; for (int q = i - 48000; q + 960 < i; q += 480) top = std::max (top, rms (s.L, q, q + 960)); under[w] += rms (s.L, cut - 960, cut) < 0.25 * top; ++k; } const float x[2] = { s.L[(size_t) i], s.R[(size_t) i] }; c.push (x, 2); } }
        printf ("cuts with little to end (12 dB under the sound), in words: exact %.0f %%, short %.0f %%, medium %.0f %%, long %.0f %%\n", 100 * under[0] / asks, 100 * under[1] / asks, 100 * under[2] / asks, 100 * under[3] / asks);
        CHECK (under[1] < under[0] && under[2] < under[1] && under[3] < 0.35 * under[0], "not better");
    }
    if (! only || only == 'c')
    {   // notes again and again, held for half the time between them: every one cuts
        const St s = words (sr, 6, 8);
        for (int look = 0; look < 3; ++look) for (int every : { 6000, 12000 }) { Rig g (sr, wayBest, look); int asked = 0; g.run (s, 0, 280000, 256, [&] (int i, bool b) { if (b || i < 40000 || i > 250000) return; if (i % every == 0) { g.d->midiEvent (1, 1, 60, 100); ++asked; } if (i % every == every / 2) g.d->midiEvent (2, 1, 60, 0); }); const int cuts = g.view().cuts; printf ("notes every %d ms, look-ahead %d: %d of %d\n", every / 48, look, cuts, asked); CHECK (cuts == asked, "lost notes"); CHECK (rms (g.L, 270000, 280000) >= 0 && ! g.view().cancelled, "stuck"); }
        // Sound Returns after the ending: notes soon after it came back
        int got = 0; for (int k = 0; k < 10; ++k) { Rig g (sr, wayBest, 2); g.p[pRearm] = raEnding; g.p[pLength] = 0.3f; g.p[pSpace] = 0; g.run (s, 0, 200000, 256, [&] (int i, bool b) { if (! b && (i == 60000 || i == 60000 + 14400 + 1000 + 1500 * k)) g.d->midiEvent (1, 1, 60, 100); if (! b && (i == 60100)) g.d->midiEvent (2, 1, 60, 0); }); got += g.view().cuts == 2; } printf ("soon after an ending: %d of 10\n", got); CHECK (got == 10, "after the ending");
        // MIDI Notes Cancel off: a click and Cancel still cut
        Rig g (sr, wayBest); g.p[pMidi] = 0; g.p[pLength] = 0.3f; g.p[pSpace] = 0; g.run (s, 0, 240000, 256, [&] (int i, bool b) { if (! b && i == 50000) g.d->midiEvent (1, 1, 60, 100); if (! b && i == 70000) g.d->command (cmdTap); if (b) g.p[pCancel] = i > 150000 ? 1.f : 0.f; }); CHECK (g.view().cuts == 2 && g.view().cancelled && rms (g.L, 225000, 240000) < 1e-4, "click, Cancel (%d cuts)", g.view().cuts);
    }
    if (! only || only == 'd')
    {   // settings: an Output drop stays on its sound; a cut has the ending of the moment it was asked for
        const St s = makeSound (sTone, sr, 4); Rig g (sr, wayBest); g.run (s, 0, 120000, 64, [&] (int i, bool b) { if (b) g.p[pOutput] = i >= 60032 ? -24.f : 0.f; }); const int lat = g.d->getLatencySamples(); const double before = rms (g.L, 60032 + lat - 2000, 60032 + lat - 4), after = rms (g.L, 60032 + lat + 6000, 60032 + lat + 9000); printf ("an Output drop: %.3f until the sample it is on, %.3f after\n", before, after); CHECK (before > 0.2 && after < 0.02, "settings");
        const St t = makeSound (sSpell, sr, 4); Rig x (sr, wayBest), y (sr, wayBest); x.p[pEnding] = y.p[pEnding] = eChoke; x.run (t, 0, 150000, 64, [&] (int i, bool b) { if (! b && i == 80000) x.d->midiEvent (1, 1, 60, 100); }); y.run (t, 0, 150000, 64, [&] (int i, bool b) { if (! b && i == 80000) y.d->midiEvent (1, 1, 60, 100); if (b && i > 80010) y.p[pEnding] = eJam; }); CHECK (diff (x.L, 0, y.L, 0, 150000) == 0, "a later setting reached an earlier cut");
        Rig z (sr, wayBest); z.p[pEnding] = eJam; z.run (t, 0, 150000, 64, [&] (int i, bool b) { if (b && i == 80000) { z.p[pEnding] = eChoke; z.d->command (cmdTap); } }); Rig z2 (sr, wayBest); z2.p[pEnding] = eChoke; z2.run (t, 0, 150000, 64, [&] (int i, bool b) { if (b && i == 80000) z2.d->command (cmdTap); }); CHECK (diff (z.L, 0, z2.L, 0, 110000) == 0, "a clicked ending is not the one heard");
    }
    if (! only || only == 'e')
    {   // By itself: words 1.6 s long, 0.6 s apart, over room tone
        for (double nd : { -120.0, -60.0, -50.0, -45.0 }) for (int look : { 0, 1, 2 })
        {
            Rig g (sr, wayItself, look); St s; const float a = (float) (std::pow (10.0, nd / 20) * 1.73); sk::Rng r; r.seed (4); const int one = 105600;
            for (int q = 0; q < 12; ++q) { const St w = words (sr, 1.6, 20 + (unsigned) q, 0.04, 0.2); for (int i = 0; i < one; ++i) { s.L.push_back ((i < 76800 ? w.L[(size_t) i] : 0) + (float) (a * r.bip())); s.R.push_back ((i < 76800 ? w.R[(size_t) i] : 0) + (float) (a * r.bip())); } }
            std::vector<double> where; int cuts = 0; int heard = 0; g.run (s, 0, 12 * one, 256, [&] (int, bool b) { if (! b) return; const auto w = g.view(); if (w.cuts != cuts) { cuts = w.cuts; where.push_back ((double) ((int) g.L.size() - g.d->getLatencySamples()) / one); } });
            for (int q = 1; q < 12; ++q) heard += rms (g.L, q * one + g.d->getLatencySamples(), q * one + g.d->getLatencySamples() + 26000) > 0.7 * rms (s.L, q * one, q * one + 26000);
            int once = 0; for (int q = 1; q < 12; ++q) { int c = 0; for (double w : where) c += (int) w == q && w - q > 0.2 && w - q < 0.75; once += c == 1; }
            printf ("By itself, room at %.0f dBFS, look-ahead %d: %d of 11 sounds heard first, %d cut once\n", nd, look, heard, once); CHECK (heard == 11 && once >= 10, "by itself");
        }
        const St s = makeSound (sEngine, sr, 6); Rig a (sr, wayItself), b (sr, wayItself); a.run (s, 0, 280000, 256, [] (int, bool) {}); CHECK (a.view().cuts == 1 && a.view().waiting, "a steady sound: once (%d)", a.view().cuts);
        b.p[pRearm] = raEnding; b.p[pLength] = 0.3f; b.p[pSpace] = 0; b.run (s, 0, 280000, 256, [] (int, bool) {}); printf ("a steady sound: once, or again after each ending: %d\n", b.view().cuts); CHECK (b.view().cuts >= 4, "after the ending");
        Rig o (sr, wayItself); bool sent = false; o.run (s, 0, 120000, 256, [&] (int, bool b) { if (b && ! sent && o.view().waiting) { sent = true; o.d->command (cmdOpen); } }); CHECK (o.view().cuts == 1 && ! o.view().cancelled && rms (o.L, 110000, 120000) > 0.02, "let it go on");
        Rig c (sr, wayItself); c.run (words (sr, 0.4, 3), 0, 60000, 256, [] (int, bool) {}); CHECK (c.view().cuts == 0, "a short sound was cut");
        // the playhead jumps back: it starts over, and the track is heard again
        Rig j (sr, wayItself, 0); j.run (s, 0, 96000, 256, [] (int, bool) {}); const size_t at = j.L.size(); j.run (s, 0, 96000, 256, [] (int, bool) {}); CHECK (j.view().cuts == 2 && rms (j.L, (int) at + 6000, (int) at + 24000) > 0.02, "a jump: %d cuts, %.3f", j.view().cuts, rms (j.L, (int) at + 6000, (int) at + 24000));
    }
    if (! only || only == 'f')
    {   // every layout cuts on one sample; out of phase, mono and LFE alone; changing the way while it plays; rates
        const St s = words (sr, 4, 5), e = makeSound (sBass, sr, 4); float chosen[5]; int k = 0;
        for (int lay = 0; lay < 5; ++lay) { Rig g (sr, wayBest); g.d->setLayoutMask (lay == 1 || lay == 2 || lay == 4 ? 0xFF : lay == 3 ? 1 : 3); g.d->setParams (g.p.data()); for (int i = 0; i < 130000; ++i) { if (i % 256 == 0) g.d->setPlayhead (i, true); if (i == 100000) g.d->midiEvent (1, 1, 60, 100); double x[8] = {}, o[8]; const float l = s.L[(size_t) i], r = s.R[(size_t) i]; if (lay == 2) { x[4] = l; x[5] = r; } else { x[0] = l; x[1] = r; } if (lay == 1) x[3] = 0.4 * e.L[(size_t) i]; if (lay == 4) { x[0] = l; x[1] = -r; } g.d->processMulti (x, lay == 0 ? 2 : lay == 3 ? 1 : 8, o); } const auto w = g.view(); chosen[k++] = w.asked - w.chosen; }
        printf ("stereo, 7.1 with a rumble, sides only, mono, out of phase: %.0f %.0f %.0f %.0f %.0f ms earlier\n", chosen[0] * 1000, chosen[1] * 1000, chosen[2] * 1000, chosen[3] * 1000, chosen[4] * 1000); CHECK (chosen[0] == chosen[1] && chosen[0] == chosen[2] && chosen[0] == chosen[4] && chosen[0] > 0, "layouts");
        const St q = makeSound (sTone, sr, 6); Rig g (sr, wayExact); g.p[pEnding] = eSmother; g.p[pScatter] = 0; g.run (q, 0, 280000, 256, [&] (int i, bool b) { if (! b) return; g.p[pWay] = (float) ((i / 40000) % 3); g.p[pLook] = (float) ((i / 60000) % 3); }); double turn = 0; for (size_t i = 200; i + 1 < g.L.size(); ++i) turn = std::max (turn, std::abs ((double) g.L[i + 1] - 2.0 * g.L[i] + g.L[i - 1])); printf ("changing the way while it plays: sharpest turn of the wave %.4f (the tone's own 0.0010, a bare stop 0.3)\n", turn); CHECK (turn < 0.01 && rms (g.L, 270000, 280000) > 0.2, "changing clicks");
        for (double fs : { 44100.0, 96000.0, 192000.0 }) { const St x = makeSound (sSpell, fs, 3); Rig y (fs, wayBest, 2); sk::Rng r; r.seed (1); double top = 0; bool ok = true; y.run (x, 0, (int) (3 * fs), 333, [&] (int, bool b) { if (! b) return; if (r.chance (0.2)) { const int i = r.below (kNumParams); if (i != pWay && i != pLook) y.p[(size_t) i] = (float) r.range (kParams[i].lo, kParams[i].hi); } if (r.chance (0.02)) y.p[pWay] = (float) r.below (3); if (r.chance (0.02)) y.p[pLook] = (float) r.below (3); y.p[pCeiling] = -0.3f; if (r.chance (0.05)) y.d->command (cmdTap); if (r.chance (0.05)) y.d->midiEvent (r.chance (0.5) ? 1 : 2, 1, 60, 100); }); for (float f : y.L) { ok = ok && std::isfinite (f); top = std::max (top, (double) std::abs (f)); } printf ("%.0f Hz, everything moving: %s, top %.3f\n", fs, ok ? "finite" : "NOT FINITE", top); CHECK (ok && top < 0.967, "random"); }
    }
    printf ("%s\n", fails ? "FAILED" : "ok"); return fails != 0;
}
