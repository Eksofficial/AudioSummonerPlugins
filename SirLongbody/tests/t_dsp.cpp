#include "SirLongbodyDsp.h"
#include <cstdio>
#include <thread>
using namespace slb;
static const double SR = 48000.0;
int main()
{
    int fails = 0;
    auto check = [&] (bool ok, const char* w) { printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; };
    Dsp d; d.prepare (SR);
    std::vector<float> params (kNumParams);
    for (int i = 0; i < kNumParams; ++i) params[i] = kParams[i].def;
    params[pStretch] = 2.0f; params[pDry] = 0.0f;
    d.setParams (params.data());
    d.regenerate (42);

    // ARM, then a 1.2 s tone burst arrives after a little silence
    d.command (cmdArm);
    double o[8];
    Dsp::View v; d.fillView (v);
    check (v.armed && ! v.hasSound, "armed, no sound yet");
    for (int i = 0; i < (int) (0.2 * SR); ++i) d.process (0, 0, o);
    d.fillView (v); check (v.armed && ! v.recording, "still waiting in silence");
    for (int i = 0; i < (int) (1.2 * SR); ++i) { double x = 0.5 * std::sin (6.2831853 * 220.0 * i / SR) * std::min (1.0, i / 200.0); d.process (x, x * 0.8, o); }
    d.fillView (v); check (v.recording, "recording the burst");
    for (int i = 0; i < (int) (2.0 * SR); ++i) d.process (0, 0, o);   // silence: stops after 1.5 s
    d.fillView (v);
    check (v.hasSound && ! v.recording && ! v.armed, "stopped after silence");
    printf ("   captured %.3f s, token %u\n", v.seconds, v.token);
    check (v.seconds > 1.2 && v.seconds < 1.4, "length is the burst plus a short tail");

    // click the head with no render: it waits
    d.command (cmdPlay);
    for (int i = 0; i < 2000; ++i) d.process (0, 0, o);
    d.fillView (v); check (v.waiting && ! v.playing && ! v.ready, "head clicked, no render yet: waiting");

    // the "editor": read memory like readMemory does, render in a thread, put in the bank
    std::vector<float> audio, im = d.memMeta();
    const int len = (int) im[0];
    // what SkProcessor::exportMemory produces: [rate, slots, (len, peak, flag) per slot]
    std::vector<float> meta = { (float) SR, 2.0f, (float) len, im[1], im[2], (float) im[3], im[4], im[5] };
    meta[5] = (float) (int) im[3];
    audio.assign (d.memAudio().begin(), d.memAudio().begin() + len);
    audio.insert (audio.end(), d.memAudio().begin() + d.memSlotCap(), d.memAudio().begin() + d.memSlotCap() + len);
    std::atomic<bool> cancel { false };
    std::shared_ptr<const Rendered> r;
    std::thread th ([&] { r = renderMemory (audio, meta, params, 42, v.token, SR, cancel); });
    // the audio thread keeps running meanwhile
    for (int i = 0; i < (int) (0.3 * SR); ++i) d.process (0, 0, o);
    th.join();
    check (r != nullptr, "render made");
    std::vector<float> pre;
    for (int i = 0; i < 3000; ++i) { d.process (0, 0, o); pre.push_back ((float) o[0]); }
    d.fillView (v);
    check (v.ready && v.playing, "render found: the waiting head starts playing");
    printf ("   out %.3f s for %.3f s in\n", v.outSeconds, v.seconds);
    check (std::abs (v.outSeconds / v.seconds - 2.0) < 0.02, "out is twice as long");

    // play to the end and compare with the render (what you hear is the file)
    std::vector<float> got = pre; got.reserve (r->L.size() + 8000);
    bool finite = true; double peak = 0;
    Dsp d2 = d;   // a copy (Lock Randomness restarts copy the engine) keeps the render
    for (int i = 0; i < (int) r->L.size() + 5000; ++i)
    {
        d.process (0, 0, o);
        if (! std::isfinite (o[0]) || ! std::isfinite (o[1])) finite = false;
        peak = std::max (peak, std::abs (o[0]));
        got.push_back ((float) o[0]);
    }
    check (finite, "playback finite");
    // the output limiter delays it; playback began somewhere inside 'pre': find where
    const int lat = d.getLatencySamples();
    double bestErr = 1e30, sig = 0; int bestS0 = 0;
    for (int s0 = 0; s0 < 3100; ++s0)
    {
        double err = 0, sg = 0;
        for (size_t i = 100; i < 4000 && i + lat + s0 < got.size() && i < r->L.size(); ++i) { double dd = got[i + lat + s0] - r->L[i]; err += dd * dd; sg += (double) r->L[i] * r->L[i]; }
        if (err < bestErr) { bestErr = err; bestS0 = s0; sig = sg; }
    }
    double err = 0, sg = 0;
    for (size_t i = 100; i < r->L.size() && i + lat + bestS0 < got.size(); ++i) { double dd = got[i + lat + bestS0] - r->L[i]; err += dd * dd; sg += (double) r->L[i] * r->L[i]; }
    printf ("   playback started %d samples after the render appeared; vs render %.1f dB (limiter latency %d), peak %.3f\n", bestS0, 10 * std::log10 (err / sg + 1e-30), lat, peak);
    check (10 * std::log10 (err / sg + 1e-30) < -60.0, "playback is the render (sample for sample, apart from latency)");
    d.fillView (v); check (! v.playing, "finished");

    // a click on the head again, render still there: plays at once
    d.command (cmdPlay);
    for (int i = 0; i < 10; ++i) d.process (0, 0, o);
    d.fillView (v); check (v.playing, "second click plays at once");
    // change the stretch: the old render no longer matches
    params[pStretch] = 3.0f; d.setParams (params.data());
    for (int i = 0; i < 3000; ++i) d.process (0, 0, o);
    d.fillView (v); check (! v.ready, "new settings: not ready until the editor renders them");
    d.command (cmdStop);
    for (int i = 0; i < 1000; ++i) d.process (0, 0, o);
    d.fillView (v); check (! v.playing, "stop");

    // a loaded sound (memorySwapped) gets a new token; mono is copied to the right
    Dsp d3; d3.prepare (SR); d3.setParams (params.data());
    for (int i = 0; i < 48000; ++i) d3.memAudio()[i] = (float) (0.3 * std::sin (i * 0.05));
    d3.memMeta()[0] = 48000; d3.memMeta()[1] = 0.3f; d3.memMeta()[2] = 1;
    d3.memorySwapped();
    Dsp::View v3; d3.fillView (v3);
    check (v3.hasSound && v3.token != 0 && d3.memMeta()[3] == 48000, "loaded mono sound: token, right side filled");
    // the 2 instance keys differ
    check (v3.token != v.token, "tokens are unique per sound");
    printf ("\n%d failed\n", fails);
    return fails ? 1 : 0;
}
