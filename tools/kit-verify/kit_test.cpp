// Kit-wide checks on a dummy plugin built on sk::SkProcessor (no real plugin involved), each with the opt-in flags on and off:
//   kSanitizeInput  a NaN input sample, and an engine that turns NaN by itself, must not leave the output non-finite (on); unchanged (off)
//   kSnapToggles    a toggle written with 0.259 holds a whole step (on); unchanged (off)
//   OutputStrip     reads the processor's output envelope: -6 dBFS reads 0.5, and it falls about 20 dB in a second
//   kit_test [--shot strip.png]    (the picture of the strip with signal)
#include "SkProcessor.h"
#include "SkOutputStrip.h"
#include <cstdio>
#include <limits>

namespace
{
    int fails = 0;
    #define CHECK(c, ...) do { if (! (c)) { ++fails; std::printf ("  FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

    struct DummyDsp
    {
        struct View { float level = 0.0f; };
        void prepare (double) { y1 = 0.0; }
        void reset() { y1 = 0.0; }
        void regenerate (unsigned) {}
        void setParams (const float* v) { gain = std::pow (10.0, (double) v[0] / 20.0); }
        void setOutput (sk::OutMode, double) {}
        void setTransport (double, double, bool) {}
        void command (int c) { if (c == 1) y1 = std::numeric_limits<double>::quiet_NaN(); }   // "the engine breaks by itself"
        int getLatencySamples() const { return 0; }
        void process (double inL, double inR, double* out)
        {
            y1 = 0.5 * (inL + inR) + 0.5 * y1;   // a feedback filter: one bad sample stays in it for good
            out[0] = out[1] = y1 * gain;
            for (int i = 2; i < sk::MaxOut; ++i) out[i] = 0.0;
        }
        void fillView (View& v) const { v.level = (float) y1; }
        double y1 = 0.0, gain = 1.0;
    };
    const sk::ParamInfo kDummyParams[3] = { sk::cont ("gain", "Gain", -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"), sk::toggle ("tog", "Toggle", false),
                                            sk::cont ("ceil", "Ceiling", -12.0f, 0.0f, 0.1f, -0.3f, 1, "dB") };

    template <bool On>
    struct DummyTraits
    {
        using Dsp = DummyDsp;
        using View = DummyDsp::View;
        static constexpr int kNumParams = 3;
        static constexpr bool hasMemory = false;
        static constexpr int kCeilingParam = 2;
        static constexpr bool kSanitizeInput = On;
        static constexpr bool kSnapToggles = On;
        static const sk::ParamInfo* params() { return kDummyParams; }
        static const std::vector<sk::Preset>& presets() { static const std::vector<sk::Preset> p = { { "Init", {} } }; return p; }
        static const char* name() { return "KitDummy"; }
        static double tailSeconds() { return 0.0; }
        static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&) { return nullptr; }
    };

    // one block of 512 samples of a sine (amplitude a), optionally with a bad sample at index `badAt`; returns false if any output sample is not finite
    bool block (juce::AudioProcessor& p, long& t, float a, int badAt = -1, float bad = std::numeric_limits<float>::quiet_NaN())
    {
        juce::AudioBuffer<float> buf (2, 512); juce::MidiBuffer midi;
        for (int i = 0; i < 512; ++i, ++t) { const float x = a * std::sin (6.2831853f * 1000.0f * (float) t / 48000.0f); buf.setSample (0, i, x); buf.setSample (1, i, x); }
        if (badAt >= 0) { buf.setSample (0, badAt, bad); buf.setSample (1, badAt, bad); }
        p.processBlock (buf, midi);
        for (int c = 0; c < 2; ++c) for (int i = 0; i < 512; ++i) if (! std::isfinite (buf.getSample (c, i))) return false;
        return true;
    }

    template <bool On>
    void checks (const char* tag)
    {
        std::printf ("%s\n", tag);
        auto make = [] { auto p = std::make_unique<sk::SkProcessor<DummyTraits<On>>>(); p->setPlayConfigDetails (2, 2, 48000.0, 512); p->prepareToPlay (48000.0, 512); return p; };
        // 1. a NaN / +Inf input sample
        for (float bad : { std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity() })
        {
            auto p = make(); long t = 0; bool allFinite = true, lastFinite = true;
            for (int b = 0; b < 12; ++b) { lastFinite = block (*p, t, 0.3f, b == 2 ? 100 : -1, bad); if (b >= 2) allFinite = allFinite && lastFinite; }
            std::printf ("  input %s: output finite after it: %s (last block %s)\n", std::isnan (bad) ? "NaN" : "Inf", allFinite ? "always" : "no", lastFinite ? "finite" : "NOT finite");
            if (On) CHECK (allFinite, "input %g poisoned the output", (double) bad); else CHECK (! lastFinite, "the unchanged path no longer shows the poison (test is out of date)");
        }
        // 2. the engine breaks by itself
        {
            auto p = make(); long t = 0; for (int b = 0; b < 4; ++b) block (*p, t, 0.3f);
            p->sendCommand (1); bool fin = true; int recoveredAt = -1;
            for (int b = 0; b < 8; ++b) { fin = block (*p, t, 0.3f); if (fin && recoveredAt < 0) recoveredAt = b; }
            std::printf ("  engine NaN: finite again from block %d, last block %s\n", recoveredAt, fin ? "finite" : "NOT finite");
            if (On) CHECK (fin && recoveredAt >= 0 && recoveredAt <= 3, "engine NaN not cleared (recovered at %d)", recoveredAt); else CHECK (! fin, "unchanged path recovered by itself");
        }
        // 3. toggles hold whole steps
        {
            auto p = make(); juce::AudioProcessorParameter* tg = nullptr;
            for (auto* prm : p->getParameters()) if (prm->getName (32) == "Toggle") tg = prm;
            CHECK (tg != nullptr, "no Toggle parameter");
            if (tg != nullptr) { tg->setValue (0.259f); const float v = tg->getValue(); std::printf ("  toggle written with 0.259 reads %.3f\n", (double) v);
                if (On) CHECK (v == 0.0f, "toggle holds %.3f", (double) v); else CHECK (v == 0.259f, "unchanged toggle changed (%.3f)", (double) v); }
        }
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    checks<false> ("flags OFF (every existing plugin):");
    checks<true> ("flags ON (kSanitizeInput, kSnapToggles):");
    // the output strip
    {
        std::printf ("OutputStrip:\n");
        auto p = std::make_unique<sk::SkProcessor<DummyTraits<true>>>(); p->setPlayConfigDetails (2, 2, 48000.0, 512); p->prepareToPlay (48000.0, 512);
        sk::ui::OutputStrip strip (*p, 2, [] { return 0.0f; });
        strip.setSize (strip.preferredWidth(), sk::ui::OutputStrip::kHeight);
        long t = 0; for (int b = 0; b < 100; ++b) block (*p, t, 0.5f);
        strip.update();
        const float db = 20.0f * std::log10 (std::max (strip.peakLinear(), 1.0e-6f));
        std::printf ("  after 1 s of a 0.5 sine the strip reads %.2f dB (a gain of 0 dB through the filter: the filter's own gain is 2, so about 0.0 dB)\n", (double) db);
        CHECK (strip.peakLinear() > 0.4f && strip.peakLinear() < 1.2f, "strip peak %.3f", (double) strip.peakLinear());
        if (argc > 2 && std::string (argv[1]) == "--shot")
        {
            const auto img = strip.createComponentSnapshot (strip.getLocalBounds(), true, 2.0f);
            juce::File f (argv[2]); f.deleteFile(); juce::FileOutputStream out (f); juce::PNGImageFormat().writeImageToStream (img, out);
        }
        const float before = strip.peakLinear(); for (int i = 0; i < 30; ++i) strip.update();
        const float fall = 20.0f * std::log10 (std::max (strip.peakLinear(), 1.0e-6f) / before);
        std::printf ("  one second of silence later it fell %.1f dB\n", (double) fall);
        CHECK (fall < -17.0f && fall > -23.0f, "the strip fell %.1f dB in 1 s", (double) fall);
    }
    std::printf (fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails ? 1 : 0;
}
