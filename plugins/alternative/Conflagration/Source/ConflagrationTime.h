#pragma once

// Conflagration time modules: Candle (a clock that burns down), Morse (a sequencer that sends a word), Beads (a rosary rhythm).
// A clock signal is one sample of 1.0 at each tick; a gate stays high.

#include "ConflagrationGraph.h"

namespace cfl
{
    // Candle: the pulse. It follows the host, or burns down: the tempo slows as the flame gutters. Light relights it.
    class CandleModule : public Module
    {
    public:
        const char* type() const override { return "candle"; }
        const char* title() const override { return "Candle"; }
        std::vector<PortDef> ins() const override { return { { "light", "Light", Sig::Gate } }; }
        std::vector<PortDef> outs() const override { return { { "tick", "Tick", Sig::Clock }, { "flame", "Flame", Sig::Control } }; }
        std::vector<ParamDef> params() const override { return { { "tempo", "Tempo", 0.4f }, { "burn", "Burn", 0.0f }, { "wind", "Wind", 0.0f }, { "beat", "Beat", 0.67f }, { "follow", "Follow", 0.25f, kOffOn, 2 } }; }
        void prepare (double s) override { Module::prepare (s); drift.set (s, 2.0); reset(); }
        void reset() override { rng.seed (99u); drift.v = drift.target = 0.5; drift.timer = 0.0; phase = 0.0; odd = false; age = 0.0; lastLight = false; wasPlaying = false; }
        static double bpmOf (double v) { return 40.0 + v * 160.0; }
        static int perBeat (double v) { static const int d[4] = { 1, 2, 4, 8 }; return d[std::clamp ((int) (v * 4.0), 0, 3)]; }

        void process (const Context& c, const Val* in, Val* out) override
        {
            const bool light = in[0].l > 0.5;
            if ((light && ! lastLight) || (c.playing && ! wasPlaying)) { age = 0.0; }    // relit by a Light fuse or by the song starting
            lastLight = light; wasPlaying = c.playing;
            age += 1.0 / sr;
            const double burn = param (1);
            const double flame = 1.0 - 0.65 * burn * (1.0 - std::exp (-age / 40.0));       // 1 = bright, falls as it burns
            const double flicker = 1.0 + (drift.process (rng) - 0.5) * 0.02 * burn;
            const double bpm = (param (4) > 0.5f && c.playing) ? c.bpm : bpmOf (param (0));
            const double rate = bpm / 60.0 * perBeat (param (3)) * flame * flicker;       // ticks a second
            const double w = param (2) * 0.4;
            phase += rate / sr / (odd ? 1.0 + w : 1.0 - w);                                 // Wind: the off-beats come late
            double tick = 0.0;
            if (phase >= 1.0) { phase -= 1.0; odd = ! odd; tick = 1.0; }
            out[0] = { tick, 0.0 };
            out[1] = { flame, 0.0 };
        }
    private:
        double phase = 0.0, age = 0.0; bool odd = false, lastLight = false, wasPlaying = false;
        sk::Drift drift; sk::Rng rng;
    };

    // Morse: type a word and it is sent, one clock tick to a unit: a dot is one unit on, a dash three, a gap of one unit between
    // dots and dashes, three between letters, seven between words. Each letter also gives a pitch from a scale.
    class MorseModule : public Module
    {
    public:
        const char* type() const override { return "morse"; }
        const char* title() const override { return "Morse"; }
        std::vector<PortDef> ins() const override { return { { "clock", "Clock", Sig::Clock } }; }
        std::vector<PortDef> outs() const override { return { { "gate", "Gate", Sig::Gate }, { "pitch", "Pitch", Sig::Control }, { "word", "Word", Sig::Clock } }; }
        std::vector<ParamDef> params() const override { return { { "scale", "Scale", 0.0f }, { "range", "Range", 0.34f }, { "loop", "Loop", 0.75f, kOffOn, 2 }, { "rate", "Rate", stepValue (2, 4), kRateNames, 4 } }; }
        MorseModule() { setText ("SOS"); }
        void reset() override { pos = 0; clockHigh = false; wasPlaying = false; hc.reset(); cur = 0.0; pitch = -1.0; }

        // message thread: the text becomes a list of units (1 = on, 0 = off), each with a letter number
        void setText (const std::string& text) override
        {
            Seq& s = buf[(size_t) ((gen.load() + 1) % 3)];
            s.units.clear(); s.letter.clear(); s.letters.clear();
            static const char* const code[36] = { ".-", "-...", "-.-.", "-..", ".", "..-.", "--.", "....", "..", ".---", "-.-", ".-..", "--", "-.", "---", ".--.", "--.-", ".-.", "...", "-", "..-", "...-", ".--", "-..-", "-.--", "--..",
                                                  "-----", ".----", "..---", "...--", "....-", ".....", "-....", "--...", "---..", "----." };
            int li = 0;
            for (size_t i = 0; i < text.size(); ++i)
            {
                char ch = text[i];
                if (ch >= 'a' && ch <= 'z') ch = (char) (ch - 'a' + 'A');
                int k = -1;
                if (ch >= 'A' && ch <= 'Z') k = ch - 'A'; else if (ch >= '0' && ch <= '9') k = 26 + (ch - '0');
                if (k < 0)
                {
                    if (! s.units.empty()) { for (int g = 0; g < 4; ++g) { s.units.push_back (0); s.letter.push_back (li); } }    // a space: 3 + 4 = 7 in all
                    continue;
                }
                const char* e = code[k];
                for (const char* q = e; *q; ++q)
                {
                    const int on = *q == '.' ? 1 : 3;
                    for (int u = 0; u < on; ++u) { s.units.push_back (1); s.letter.push_back (li); }
                    s.units.push_back (0); s.letter.push_back (li);                                                                 // the gap inside a letter
                }
                for (int g = 0; g < 2; ++g) { s.units.push_back (0); s.letter.push_back (li); }                                    // the rest of the 3 between letters
                s.degree = k;
                s.letters.push_back (k);
                ++li;
            }
            if (! s.letters.empty()) for (int g = 0; g < 4; ++g) { s.units.push_back (0); s.letter.push_back (li - 1); }   // the end of the text is a word gap (3 + 4 = 7), so it loops cleanly
            gen.store ((gen.load() + 1) % 3, std::memory_order_release);
            text_ = text;
        }
        std::string getText() const override { return text_; }
        const std::string& text() const { return text_; }
        int units() const { return (int) buf[(size_t) gen.load()].units.size(); }

        void process (const Context& c, const Val* in, Val* out) override
        {
            const Seq& s = buf[(size_t) gen.load (std::memory_order_acquire)];
            if (c.playing && ! wasPlaying) pos = 0;
            wasPlaying = c.playing;
            double word = 0.0;
            const int n = (int) s.units.size();
            const double ck = connected (0) ? in[0].l : (hc.step (c, HostClock::perQuarterOf (param (3))) ? 1.0 : 0.0);        // no Clock patched: the host's beat
            const bool hi = ck > 0.5, tick = hi && ! clockHigh; clockHigh = hi;
            if (n > 0 && tick)
            {
                if (pos >= n) { if (param (2) > 0.5f) pos = 0; }
                if (pos < n)
                {
                    cur = s.units[(size_t) pos] ? 1.0 : 0.0;
                    const int li = s.letter[(size_t) pos];
                    if (li >= 0 && li < (int) s.letters.size()) pitch = pitchOf (s.letters[(size_t) li]);
                    ++pos;
                    if (pos >= n) word = 1.0;                                           // the whole text has been sent
                }
                else cur = 0.0;
            }
            if (n == 0) cur = 0.0;
            out[0] = { cur, 0.0 }; out[1] = { pitch, 0.0 }; out[2] = { word, 0.0 };
        }
    private:
        HostClock hc;
        struct Seq { std::vector<uint8_t> units; std::vector<int> letter; std::vector<int> letters; int degree = 0; };
        double pitchOf (int letter) const
        {
            static const int sc[5][7] = { { 0, 2, 4, 5, 7, 9, 11 }, { 0, 2, 3, 5, 7, 8, 10 }, { 0, 2, 4, 7, 9, 12, 14 }, { 0, 1, 4, 5, 7, 8, 10 }, { 0, 2, 4, 6, 8, 10, 12 } };
            const int which = std::clamp ((int) (param (0) * 5.0f), 0, 4), len = which == 2 ? 5 : 7;
            const int octaves = 1 + std::clamp ((int) (param (1) * 3.0f), 0, 2);
            const int d = letter % (len * octaves);
            const double semis = sc[which][d % len] + 12.0 * (d / len);
            return semis / (12.0 * octaves) * 2.0 - 1.0;
        }
        Seq buf[3]; std::atomic<int> gen { 0 };
        std::string text_;
        int pos = 0; bool clockHigh = false, wasPlaying = false; double cur = 0.0, pitch = -1.0;
    };

    // Beads: a rosary of N beads with K prayers spread as evenly as they go; Doubt skips some and rings Miss.
    class BeadsModule : public Module
    {
    public:
        const char* type() const override { return "beads"; }
        const char* title() const override { return "Beads"; }
        std::vector<PortDef> ins() const override { return { { "clock", "Clock", Sig::Clock } }; }
        std::vector<PortDef> outs() const override { return { { "gate", "Gate", Sig::Gate }, { "bead", "Bead", Sig::Clock }, { "miss", "Miss", Sig::Clock } }; }
        std::vector<ParamDef> params() const override { return { { "beads", "Beads", 0.47f }, { "prayers", "Prayers", 0.4f }, { "rotate", "Rotate", 0.0f }, { "doubt", "Doubt", 0.0f }, { "seed", "Seed", 0.0f }, { "rate", "Rate", stepValue (2, 4), kRateNames, 4 } }; }
        void prepare (double s) override { Module::prepare (s); reset(); }
        void reset() override { step = 0; clockHigh = false; sinceTick = 0; interval = (int) (0.25 * sr); gateLeft = 0; rng.seed ((unsigned) (base (4) * 999.0f) + 1u); lastSeed = (unsigned) (base (4) * 999.0f); hc.reset(); }
        static int beadsOf (double v) { return 2 + (int) std::lround (v * 14.0); }                    // 2 .. 16

        void process (const Context& c, const Val* in, Val* out) override
        {
            if ((unsigned) (base (4) * 999.0f) != lastSeed) reset();
            ++sinceTick;
            double bead = 0.0, miss = 0.0;
            const double ck = connected (0) ? in[0].l : (hc.step (c, HostClock::perQuarterOf (param (5))) ? 1.0 : 0.0);        // no Clock patched: the host's beat
            const bool hi = ck > 0.5, tick = hi && ! clockHigh; clockHigh = hi;
            if (tick)
            {
                interval = std::max (1, sinceTick); sinceTick = 0;
                const int n = beadsOf (param (0)), k = (int) std::lround (param (1) * n), rot = (int) std::lround (param (2) * (n - 1));
                const int j = (step + rot) % n;
                const bool prayer = k > 0 && ((j * k) % n) < k;
                if (prayer)
                {
                    if (rng.uni() < param (3)) miss = 1.0;
                    else { bead = 1.0; gateLeft = std::max (1, interval / 2); }
                }
                step = (step + 1) % n;
            }
            if (gateLeft > 0) --gateLeft;
            out[0] = { gateLeft > 0 || bead > 0.5 ? 1.0 : 0.0, 0.0 }; out[1] = { bead, 0.0 }; out[2] = { miss, 0.0 };
        }
    private:
        HostClock hc;
        int step = 0, sinceTick = 0, interval = 12000, gateLeft = 0; unsigned lastSeed = 0; bool clockHigh = false; sk::Rng rng;
    };
}
