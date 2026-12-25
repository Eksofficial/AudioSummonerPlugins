// Cabal, the big stage (CabalEpic.h) through the whole engine: all off is off, each amount does its job, nothing runs away, and it costs little.
#include "rig.h"
using namespace rig;

static float gMain = 0, gClip = -1;
struct Take { std::vector<float> l, r; double peak = 0; bool finite = true; double secs = 0; unsigned bad = 0; };
static Take take (int which, float value, double sr = 48000, int also = -1, float alsoValue = 0, sk::OutMode mode = sk::OutMode::stereo)
{
    Rig g; g.engine (0, eLegion); g.st.set (layerS (0, sOpt), 16); g.st.set (glob (uWeight), 0); g.st.set (glob (uRoom), 0); g.st.set (glob (uWidth), 0);
    g.h[(size_t) layerP (0, lDial + 6)] = unwarp (0.4f, 0.02f, 20, 1.5f); g.h[(size_t) layerP (0, lD)] = 0.3f;
    g.h[(size_t) pMain] = gMain; if (gClip >= 0) g.st.set (glob (uClip), gClip); if (which >= 0) g.st.set (glob (which), value); if (also >= 0) g.st.set (glob (also), alsoValue); g.prepare (sr); g.d->setOutput (mode, 0);
    Take t; const int n = (int) (3 * sr); g.on (48, 110); double o[8]; const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < n; ++i) { if (i == (int) sr / 2) g.off (48); g.d->process (0, 0, o); for (int c = 0; c < 8; ++c) t.finite = t.finite && std::isfinite (o[c]); t.l.push_back ((float) o[0]); t.r.push_back ((float) o[1]); t.peak = std::max (t.peak, std::fabs (o[0])); }
    t.secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(); t.bad = g.d->badBlocks(); return t;
}
static double band (const std::vector<float>& x, double sr, double hz, size_t a, size_t b) { fgd::Biq f1, f2; f1.lp (sr, hz, 0.54); f2.lp (sr, hz, 1.31); double s = 0; for (size_t i = 0; i < std::min (b, x.size()); ++i) { const double y = f2.run (f1.run (x[i])); if (i >= a) s += y * y; } return std::sqrt (s / std::max<size_t> (1, b - a)); }
static double diff (const std::vector<float>& a, const std::vector<float>& b) { double m = 0; for (size_t i = 0; i < std::min (a.size(), b.size()); ++i) m = std::max (m, (double) std::fabs (a[i] - b[i])); return m; }

int main()
{
    const auto dry = take (-1, 0);
    CHECK (dry.finite && dry.peak > 0.01 && dry.bad == 0, "dry: peak %.3f", dry.peak);
    CHECK (diff (dry.l, take (uSubGrit, 90).l) == 0 && diff (dry.l, take (uTail, 100).l) == 0 && diff (dry.l, take (uPunch, 100).l) == 0, "with both dials at 0 the sliders change the sound");

    const auto sub = take (uBass, 80, 48000, uPunch, 0); const double was = db (band (dry.l, 48000, 70, 0, 48000)), is = db (band (sub.l, 48000, 70, 0, 48000));
    std::printf ("sub: below 70 Hz %.1f -> %.1f dB, peak %.3f -> %.3f\n", was, is, dry.peak, sub.peak); CHECK (is > was + 8, "the sub adds %.1f dB", is - was);
    CHECK (db (rms (sub.l, 140000, 144000)) < -60, "the sub is still there after 2.9 s");
    CHECK (click (sub.l, 4800, 144000) < 0.02 + click (dry.l, 4800, 144000), "the sub clicks");

    const auto punch = take (uBass, 100, 48000, uPunch, 100); const auto flat = take (uBass, 100, 48000, uPunch, 0); double most = diff (punch.l, flat.l);
    std::printf ("punch: moves the sound by %.3f at most\n", most); CHECK (most > 0.01, "punch moves %.3f", most);

    const auto tail = take (uEpic, 100, 48000, uTailTime, 6); const double tw = db (rms (dry.l, 96000, 120000)), ti = db (rms (tail.l, 96000, 120000));
    std::printf ("tail: 2 to 2.5 s %.1f -> %.1f dB, peak %.3f, sides apart %.3f\n", tw, ti, tail.peak, diff (tail.l, tail.r)); CHECK (ti > tw + 20 && ti > -55, "tail %.1f dB", ti); CHECK (diff (tail.l, tail.r) > 0.001, "the tail is mono");

    gMain = 8; const auto loud = take (-1, 0); gClip = 100; const auto clip = take (uEpic, 100, 48000, uTail, 0); gClip = -1; gMain = 0; auto crest = [] (const Take& t) { return db (t.peak) - db (rms (t.l, 0, 24000)); };
    std::printf ("clip: peak to body %.1f -> %.1f dB, peak %.3f\n", crest (loud), crest (clip), clip.peak); CHECK (crest (clip) < crest (loud) - 2 && clip.peak < 0.88, "clip");

    for (double sr : { 44100.0, 96000.0, 192000.0 }) { const auto all = take (uBass, 100, sr, uEpic, 100); CHECK (all.finite && all.bad == 0 && all.peak <= 1.0, "%.0f Hz: peak %.3f", sr, all.peak); }
    const auto wide = take (uBass, 100, 48000, uEpic, 100, sk::OutMode::surround71); CHECK (wide.finite && wide.peak <= 1.0, "7.1: peak %.3f", wide.peak);
    const auto a = take (uBass, 100, 48000, uEpic, 100), b = take (uBass, 100, 48000, uEpic, 100); CHECK (diff (a.l, b.l) == 0, "not the same twice");
    std::printf ("cpu: 3 s of one layer in %.3f s, with the stage %.3f s\n", dry.secs, a.secs);

    std::printf (fails ? "%d FAILED\n" : "all passed\n", fails); return fails != 0;
}
