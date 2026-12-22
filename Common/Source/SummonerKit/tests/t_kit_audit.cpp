// Kit audit, 2026-12-22: the shared stages under the consoles (plain C++), and with -DKIT_AUDIT_JUCE the real SkProcessor round small made-up engines.
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit Common/Source/SummonerKit/tests/t_kit_audit.cpp -o t_kit_audit && ./t_kit_audit
// The JUCE part needs JUCE 8.0.6: compile with the flags of any kit plugin in the screenshot build (tools/screenshots/run.sh, then
// `ninja -t commands <Plugin>`) plus -DKIT_AUDIT_JUCE, and link juce_obj. Synthetic signals only. A few seconds.
#include "SkBinaural.h"
#include "SkMonitor.h"
#include "SkDistance.h"
#include "SkOcclusion.h"
#include "SkMeter.h"
#include "SkSpectrum.h"
#include "SkOutStage.h"
#include "SkPlace.h"
#include <cstdio>
#include <limits>
#include <memory>
#include <vector>
#ifdef KIT_AUDIT_JUCE
 #include <juce_audio_utils/juce_audio_utils.h>
 #include "SkProcessor.h"
#endif

static int fails = 0, checks = 0;
static void ck (bool ok, const char* what, double a = 0.0, double b = 0.0) { ++checks; if (! ok) ++fails; std::printf ("%s %s (%.4g, %.4g)\n", ok ? "ok  " : "FAIL", what, a, b); }

static const double kBad[3] = { std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity(), -std::numeric_limits<double>::infinity() };
static double noise (unsigned& s) { s = s * 1664525u + 1013904223u; return ((double) (s >> 8) / 8388608.0 - 1.0) * 0.25; }

// runs a stage twice, once with one bad sample at 2000 on every channel: how far apart the two are at the end (NaN counts as 1e9)
template <class F> static double afterBad (double bad, F&& make)
{
    auto a = make(), b = make(); unsigned s = 7; double worst = 0.0;
    for (int i = 0; i < 200000; ++i)
    {
        double x[8], y[8]; for (int k = 0; k < 8; ++k) y[k] = x[k] = noise (s);
        if (i == 2000) for (auto& v : y) v = bad;
        const double p = (*a) (x), q = (*b) (y);
        if (i > 198000) worst = std::max (worst, std::isfinite (q) ? std::abs (p - q) : 1.0e9);
    }
    return worst;
}

static void stages()
{
    for (double bad : kBad)
    {
        for (int m = 1; m < sk::mon::kModes; ++m)
        {
            const double e = afterBad (bad, [m] { struct S { sk::mon::Monitor h; int m; double operator() (double* x) { double l, r; h.process (x, 8, m, l, r); return l + 2.0 * r; } }; auto p = std::make_unique<S>(); p->m = m; p->h.prepare (48000.0); return p; });
            ck (e < 1.0e-4, sk::mon::name (m), bad, e);
        }
        ck (afterBad (bad, [] { struct S { sk::Binaural h; double operator() (double* x) { double l, r; h.process (x, 8, l, r); return l + 2.0 * r; } }; auto p = std::make_unique<S>(); p->h.prepare (48000.0); return p; }) < 1.0e-6, "sk::Binaural recovers", bad);
        ck (afterBad (bad, [] { struct S { sk::dist::Stage h; double operator() (double* x) { h.process (x, 0.6); return x[0] + 2.0 * x[5]; } }; auto p = std::make_unique<S>(); p->h.prepare (48000.0); return p; }) < 1.0e-4, "Distance recovers", bad);
        ck (afterBad (bad, [] { struct S { sk::occ::Wall h; int c = 0; double operator() (double* x) { if ((c++ & 31) == 0) h.control (8, 32); h.process (x, 8); return x[5]; } }; auto p = std::make_unique<S>(); p->h.prepare (48000.0); p->h.set (1.0, 90.0, 140.0, 0.1); return p; }) < 1.0e-6, "Occlusion recovers", bad);
        ck (afterBad (bad, [] { struct S { sk::BinObj h; double operator() (double* x) { double l = 0, r = 0; h.process (x[0], 1.0, l, r); return l + 2.0 * r; } }; auto p = std::make_unique<S>(); p->h.prepare (48000.0); p->h.set (0.7, 0.0, 2.0); return p; }) < 1.0e-6, "BinObj recovers", bad);
        for (auto mode : { sk::OutMode::binaural, sk::OutMode::surround51 })
            ck (afterBad (bad, [mode] { struct S { sk::Spatial h; double operator() (double* x) { sk::Bus b; h.begin (b); b.v[0] = x[0]; b.v[3] = x[1]; double o[8]; h.render (b, o); return o[0] + 2.0 * o[1] + o[3]; } }; auto p = std::make_unique<S>(); p->h.prepare (48000.0); p->h.setMode (mode); p->h.setLfe (0.5); return p; }) < 1.0e-6, "Spatial recovers", bad, (double) (int) mode);
        for (int out : { 2, 8 }) for (int st : { 1, 2 })                                   // the standalones' output stage (Pan71, Masonry, Hollow); the dry sound is hit too
        {
            const double e = afterBad (bad, [out, st] { struct S { sk::sa::OutputStage h; int out; bool pv; double operator() (double* x)
                { float f[8], o[8] = {}; const float* e[8]; float* c[8]; for (int k = 0; k < 8; ++k) { f[k] = (float) x[k]; e[k] = f + k; c[k] = o + k; } h.render (e, f, f + 1, 1.0f, c, out, pv, 0, 1); return o[0] + 2.0 * o[1]; } };
                auto p = std::make_unique<S>(); p->out = out; p->pv = out == 8 || st == 2; p->h.stereoMode = st; p->h.prepare (48000.0, 50.0f, 0.0f); return p; });
            ck (e < 1.0e-5, "OutputStage recovers", bad, e);
        }
        {   // the meters
            sk::LoudMeter m; m.prepare (48000.0); sk::SpecAnalyser sp; sp.prepare (48000.0); unsigned s = 3;
            for (int i = 0; i < 48000 * 6; ++i) { double x = noise (s); if (i == 1000) x = bad; m.process (x, x); sp.push (x); }
            bool fin = true; for (float c : sp.cols()) fin = fin && std::isfinite (c) && c > -99.0f;
            ck (std::isfinite (m.momentary()) && std::isfinite (m.shortTerm()) && std::isfinite (m.crestDb()), "LoudMeter recovers", bad, m.shortTerm());
            ck (fin, "SpecAnalyser recovers", bad);
        }
    }
    // Distance: the first sample stands where it is told to; a jump later still glides
    for (double sr : { 44100.0, 96000.0, 192000.0 })
    {
        sk::dist::Stage d; d.prepare (sr); double x[8] = { 1.0 }; d.process (x, 1.0);
        ck (std::abs (d.current() - 1.0) < 1.0e-9, "Distance 100 from the first sample", sr, d.current());
        for (int i = 0; i < 100; ++i) { double z[8] = {}; d.process (z, 0.2); }
        ck (d.current() > 0.99, "a later jump glides", sr, d.current());
    }
    {   // off, a long silence, on again: nothing of the old sound comes back
        sk::dist::Stage d; d.prepare (48000.0); unsigned s = 5;
        auto run = [&] (double secs, double t, bool on) { double pk = 0.0; for (int i = 0; i < (int) (secs * 48000.0); ++i) { double x[8] = {}; if (on) x[0] = x[1] = noise (s); d.process (x, t); for (double v : x) pk = std::max (pk, std::abs (v)); } return pk; };
        run (2.0, 1.0, true); run (8.0, 0.0, true); run (5.0, 0.0, false);
        const double pk = run (2.0, 1.0, false);
        ck (pk < 1.0e-9, "Distance off and on again in silence is silent", pk);
        // off is off, bit for bit
        bool same = true; sk::dist::Stage e; e.prepare (48000.0); for (int i = 0; i < 1000; ++i) { double x[8], y[8]; for (int k = 0; k < 8; ++k) x[k] = y[k] = noise (s); e.process (x, 0.0); for (int k = 0; k < 8; ++k) same = same && x[k] == y[k]; }
        ck (same, "Distance 0 is the sound untouched");
    }
    // Distance under a Ceiling: full-scale noise, the same on every channel (the worst case), stays under it; quiet sound is not touched
    for (int n : { 1, 2, 6, 8 }) for (double t : { 0.1, 0.4, 0.7, 1.0 }) for (double lin : { 1.0, 0.25 })
    {
        sk::dist::Stage a, b, q0, q1; for (auto* p : { &a, &b, &q0, &q1 }) p->prepare (48000.0);
        unsigned s = 11; double pk = 0.0, was = 0.0, dq = 0.0, held = 0.0;
        for (int i = 0; i < 96000; ++i)
        {
            double x[8] = {}, y[8], z[8], w[8]; if (i % 48 == 0) held = noise (s) > 0.0 ? lin : -lin; const double v = held;   // full scale all the time
            for (int k = 0; k < n; ++k) x[k] = v;
            for (int k = 0; k < 8; ++k) { y[k] = x[k]; z[k] = w[k] = x[k] * 0.05; }
            a.process (x, t, lin); b.process (y, t); q0.process (z, t); q1.process (w, t, lin);
            for (int k = 0; k < 8; ++k) { pk = std::max (pk, std::abs (x[k]) / lin); was = std::max (was, std::abs (y[k]) / lin); dq = std::max (dq, std::abs (z[k] - w[k])); }
        }
        ck (pk <= 1.0 + 1.0e-12, "Distance stays under the Ceiling (now, without it)", pk, was); ck (dq == 0.0, "and leaves quiet sound alone", dq);
    }
    // Place: total power 1, left and right mirrored, nothing in the LFE
    {
        double worst = 0.0, asym = 0.0, lfe = 0.0; static const int mir[8] = { 1, 0, 2, 3, 5, 4, 7, 6 };
        for (int n : { 2, 6, 8 }) for (double a = -360.0; a <= 360.0; a += 1.0) for (double r : { 0.0, 0.3, 1.0, 1.5 })
        {
            double g[8], h[8], p = 0.0; sk::Place::gains (n, a, r, g); sk::Place::gains (n, -a, r, h);
            for (int k = 0; k < 8; ++k) { p += g[k] * g[k]; asym = std::max (asym, std::abs (g[k] - h[mir[k]])); }
            worst = std::max (worst, std::abs (p - 1.0)); lfe = std::max (lfe, std::abs (g[3]));
        }
        ck (worst < 1.0e-9 && lfe == 0.0, "Place keeps the power", worst, lfe); ck (asym < 1.0e-9, "Place is mirrored", asym);
    }
}

#ifdef KIT_AUDIT_JUCE
namespace kt
{
    enum { pDist = 0, pCeiling, kNum };
    inline const sk::ParamInfo kParams[kNum] = { sk::cont ("gdist", "Distance", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"), sk::cont ("ceiling", "Ceiling", -12.0f, 0.0f, 0.1f, 0.0f, 1, "dB") };
    inline double tempoHeard = 0.0, ppqHeard = 0.0; inline long long posHeard = 0; inline int lastN = 0;
    inline int breakIn = 0;                                            // the engine puts out NaN once, this many samples from now
    // passes every slot it is given; a mono input is answered on out[0] only (as the consoles do)
    struct Dsp
    {
        struct View {};
        void prepare (double) {} void reset() {} void regenerate (unsigned) {} void setParams (const float*) {} void setOutput (sk::OutMode, double) {} void command (int) {}
        int getLatencySamples() const { return 0; } void fillView (View&) const {}
        void process (double l, double r, double* o) { const double i[2] = { l, r }; processMulti (i, 2, o); }
        void processMulti (const double* in, int n, double* o)
        {
            if (first) { first = false; tempoHeard = bpm; ppqHeard = ppq; posHeard = pos; }   // what a (re)started engine knows at its first sample
            lastN = n; for (int k = 0; k < 8; ++k) o[k] = k < n ? in[k] : 0.0;
            if (breakIn > 0 && --breakIn == 0) bad = true;
            if (bad) o[0] = std::numeric_limits<double>::quiet_NaN();
        }
        void setTransport (double b, double q, bool) { bpm = b; ppq = q; }
        void setPlayhead (long long p, bool) { pos = p; }
        bool bad = false, first = true; double bpm = 120.0, ppq = 0.0; long long pos = 0;
    };
    struct DspFr : Dsp { void processFrames (const double* in, int n, double* o, int m) { for (int j = 0; j < m; ++j) processMulti (in + 8 * j, n, o + 8 * j); } };
    struct TraitsBase
    {
        using Dsp = kt::Dsp; using View = Dsp::View; static constexpr int kNumParams = kNum, kCeilingParam = pCeiling; static constexpr bool hasMemory = false;
        static const sk::ParamInfo* params() { return kParams; } static const std::vector<sk::Preset>& presets() { static const std::vector<sk::Preset> p { { "Init", {} } }; return p; }
        static double tailSeconds() { return 0.0; } static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&) { return nullptr; }
    };
    struct Con : TraitsBase { static const char* name() { return "KitAuditA"; } static constexpr bool kSanitizeInput = true, kBinaural = true; static constexpr int kGameDistance = pDist; };
    struct Raw : TraitsBase { static const char* name() { return "KitAuditB"; } static constexpr bool kBinaural = true; static constexpr int kGameDistance = pDist; };   // no kSanitizeInput (Temper)
    struct Fr : Con { static const char* name() { return "KitAuditC"; } using Dsp = kt::DspFr; };
    struct Own : TraitsBase { static const char* name() { return "KitAuditD"; } };
}
struct Head : juce::AudioPlayHead { bool play = false; double bpm = 0.0; juce::Optional<PositionInfo> getPosition() const override { PositionInfo p; p.setIsPlaying (play); p.setBpm (bpm); p.setPpqPosition (33.0); p.setTimeInSamples ((juce::int64) 96000); return p; } };
using CS = juce::AudioChannelSet;
template <class T> static std::unique_ptr<sk::SkProcessor<T>> make (const CS& in, const CS& out)
{
    auto p = std::make_unique<sk::SkProcessor<T>>(); p->licensed.store (true);
    juce::AudioProcessor::BusesLayout l; l.inputBuses.add (in); l.outputBuses.add (out);
    ck (p->setBusesLayout (l), "layout taken", in.size(), out.size());
    p->setRateAndBufferSizeDetails (48000.0, 480); p->prepareToPlay (48000.0, 480); return p;
}
// n blocks of 480; f (channel, sample) is the input; returns each output channel's peak over the last block
template <class P, class F> static std::vector<float> run (P& p, int n, F&& f, std::vector<float>* rec = nullptr)
{
    const int nc = juce::jmax (p.getTotalNumInputChannels(), p.getTotalNumOutputChannels()); juce::AudioBuffer<float> b (nc, 480); juce::MidiBuffer m; int t = 0;
    for (int k = 0; k < n; ++k, t += 480)
    {
        b.clear(); for (int c = 0; c < p.getTotalNumInputChannels(); ++c) for (int i = 0; i < 480; ++i) b.setSample (c, i, f (c, t + i));
        p.processBlock (b, m);
        if (rec != nullptr) for (int i = 0; i < 480; ++i) rec->push_back (b.getSample (0, i));
    }
    std::vector<float> pk; for (int c = 0; c < p.getTotalNumOutputChannels(); ++c) { float v = 0.0f; for (int i = 0; i < 480; ++i) { const float x = b.getSample (c, i); v = std::isfinite (x) ? juce::jmax (v, std::abs (x)) : 1.0e9f; } pk.push_back (v); }
    return pk;
}
static float sine (int, int t) { return 0.5f * (float) std::sin (0.05 * t); }

static void processor()
{
    using C = kt::Con; using R = kt::Raw;
    CS lfe; lfe.addChannel (CS::LFE);
    { auto p = make<C> (CS::mono(), CS::stereo()); auto o = run (*p, 20, sine); ck (o[0] > 0.45f && o[0] == o[1], "mono in, stereo out: both sides", o[0], o[1]);
      { auto q = make<kt::Fr> (CS::mono(), CS::stereo()); o = run (*q, 20, sine); ck (o[0] > 0.45f && o[0] == o[1], "the same through processFrames", o[0], o[1]); }
      { auto q = make<C> (CS::mono(), CS::create5point1()); o = run (*q, 20, sine); ck (o[0] > 0.45f && o[0] == o[1] && o[2] == 0.0f, "mono in, 5.1 out: left and right", o[0], o[1]); }
      { auto q = make<kt::Own> (CS::mono(), CS::stereo()); run (*q, 2, sine); ck (kt::lastN == 1, "an engine without the option still gets one channel", kt::lastN); }
      for (int m = 1; m < sk::mon::kModes; ++m) { p->setMonitor (m); o = run (*p, 20, sine); ck (o[0] > 0.1f && std::abs (o[0] - o[1]) < (m == sk::mon::ltrt ? 1.0e-3f : 1.0e-5f), "mono in, monitor key: in the middle", o[0], o[1]); } }
    { auto p = make<C> (lfe, lfe); auto o = run (*p, 20, sine); ck (std::abs (o[0] - 0.5f) < 0.01f, "an LFE-only track keeps its level", o[0]); }
    for (const auto& s : { CS::quadraphonic(), CS::create5point0() })                          // a sound in the surrounds only, through each monitor mode
    {
        auto p = make<C> (s, s); const int ls = s.getChannelIndexForType (CS::leftSurround), c = s.getChannelIndexForType (CS::centre);
        for (int m = 1; m < sk::mon::kModes; ++m) { p->setMonitor (m); auto o = run (*p, 20, [ls] (int ch, int t) { return ch == ls ? sine (0, t) : 0.0f; }); ck (o[0] > 0.1f, "quad / 5.0: the monitor hears the left surround", s.size(), o[0]); }
        if (c >= 0) { p->setMonitor (sk::mon::loro); auto o = run (*p, 20, [c] (int ch, int t) { return ch == c ? sine (0, t) : 0.0f; }); ck (std::abs (o[0] - 0.3536f) < 0.01f, "5.0: the centre too", o[0]); }
    }
    for (double bad : kBad)
    {
        auto hit = [bad] (int, int t) { return t == 1000 ? (float) bad : sine (0, t); };
        { auto p = make<R> (CS::stereo(), CS::stereo()); p->setParamFromUi (kt::pDist, 50.0f); p->setMonitor (sk::mon::binaural); auto o = run (*p, 40, hit); ck (o[0] < 2.0f && o[0] > 0.01f, "no kSanitizeInput: Distance and Binaural recover from a bad input", bad, o[0]);
          float m[8]; p->copyMeters (m); ck (std::isfinite (m[0]), "so do the meters", bad, m[0]); }
        { auto p = make<R> (CS::stereo(), CS::stereo()); run (*p, 40, hit); float m[8], w[8]; p->copyMeters (m); p->copyWetMeters (w); ck (std::isfinite (m[0]) && m[0] < 0.6f && std::isfinite (w[0]), "a bad input does not pin the meters", bad, m[0]); }
    }
    { auto p = make<C> (CS::stereo(), CS::stereo()); p->setParamFromUi (kt::pDist, 50.0f); p->setMonitor (sk::mon::binaural); run (*p, 5, sine); kt::breakIn = 100; const auto o = run (*p, 40, sine);
      ck (o[0] > 0.05f && o[0] < 2.0f, "an engine that breaks is restarted and heard again, with Distance and the monitor on", o[0]); }
    {   // Distance from the first block of a bounce; the same bounce twice with Lock Randomness
        auto p = make<C> (CS::stereo(), CS::stereo()); p->setParamFromUi (kt::pDist, 100.0f); p->prepareToPlay (48000.0, 480);
        std::vector<float> a, b; run (*p, 100, sine, &a);
        auto pk = [] (const std::vector<float>& v, int from) { float m = 0.0f; for (int i = from; i < from + 2400; ++i) m = juce::jmax (m, std::abs (v[(size_t) i])); return m; };
        ck (pk (a, 0) < 0.25f, "Distance 100: the start of a bounce is far too", pk (a, 0), pk (a, 40000));
        Head h; p->setPlayHead (&h); p->state->getParameter ("lock")->setValueNotifyingHost (1.0f);
        a.clear(); run (*p, 10, sine); h.play = true; run (*p, 60, sine, &a); h.play = false; run (*p, 3, sine); h.play = true; run (*p, 60, sine, &b);
        double d = 0.0; for (size_t i = 0; i < a.size(); ++i) d = std::max (d, (double) std::abs (a[i] - b[i])); ck (d == 0.0, "Lock Randomness with Distance: two takes are the same", d); p->setPlayHead (nullptr);
        ck (p->hostBpm.load() == 120.0, "a host tempo of 0 counts as 120", p->hostBpm.load());
        h.bpm = 90.0; h.play = false; p->setPlayHead (&h); run (*p, 2, sine); h.play = true; run (*p, 1, sine); p->setPlayHead (nullptr);
        ck (kt::tempoHeard == 90.0 && kt::ppqHeard == 33.0 && kt::posHeard == 96000, "Lock Randomness: the first block knows the tempo and the place", kt::tempoHeard, kt::ppqHeard);
    }
}
#endif

int main()
{
    stages();
   #ifdef KIT_AUDIT_JUCE
    juce::ScopedJuceInitialiser_GUI gui; processor();
   #endif
    std::printf ("%d checks, %d failed\n", checks, fails);
    return fails == 0 ? 0 : 1;
}
