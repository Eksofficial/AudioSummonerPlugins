#pragma once
// What the processor keeps for Impact: the settings, a thread that renders the hit whenever they change, and the voices that play it.
// The audio thread only ever copies a pointer to a finished hit; every hit stays in `made` until no voice holds it, so nothing is freed there.
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "ImpactEngine.h"

#ifndef CNC_IMPACT_AT_START
  #define CNC_IMPACT_AT_START 1      // a new instance opens in Impact; the Workshop's own tests set 0
#endif

namespace cnc::impact
{
    inline const char* const kTag = "IMPACT";

    inline void write (const Settings& s, juce::XmlElement& e)
    {
        e.setAttribute ("preset", presets()[(size_t) s.preset].name); e.setAttribute ("distance", (double) s.distance);
        for (int k = 0; k < kBig; ++k) e.setAttribute (kBigName[k], (double) s.big[(size_t) k]);
        for (int q = 0; q < kParts; ++q)
        {
            const auto& p = s.part[(size_t) q]; const juce::String n (kPartName[q]);
            e.setAttribute (n + "Source", juce::String::fromUTF8 (sources (q)[(size_t) p.source].name)); e.setAttribute (n + "Knob", (double) p.knob); e.setAttribute (n + "Level", (double) p.level);
            e.setAttribute (n + "Mute", p.mute); e.setAttribute (n + "Solo", p.solo);
        }
    }
    inline Settings read (const juce::XmlElement& e)
    {
        Settings s; const auto want = e.getStringAttribute ("preset");
        for (int i = 0; i < (int) presets().size(); ++i) if (want == presets()[(size_t) i].name) s.load (i);
        const auto amount = [&e] (const juce::String& n, float def) { const float v = (float) e.getDoubleAttribute (n, def); return std::isfinite (v) ? juce::jlimit (0.0f, 1.0f, v) : def; };
        const float d = (float) e.getDoubleAttribute ("distance", 1.0); s.distance = std::isfinite (d) ? juce::jlimit (1.0f, 50.0f, d) : 1.0f;
        for (int k = 0; k < kBig; ++k) s.big[(size_t) k] = amount (kBigName[k], 0.5f);
        for (int q = 0; q < kParts; ++q)
        {
            auto& p = s.part[(size_t) q]; const juce::String n (kPartName[q]); const auto src = e.getStringAttribute (n + "Source");
            for (int i = 0; i < (int) sources (q).size(); ++i) if (src == juce::String::fromUTF8 (sources (q)[(size_t) i].name)) p.source = i;
            p.knob = amount (n + "Knob", 0.5f); p.level = amount (n + "Level", 0.5f); p.mute = e.getBoolAttribute (n + "Mute"); p.solo = e.getBoolAttribute (n + "Solo");
        }
        return s;
    }
    inline bool writeWav (const juce::File& f, const Hit& h)
    {
        f.getParentDirectory().createDirectory(); f.deleteFile();
        std::unique_ptr<juce::FileOutputStream> out (f.createOutputStream()); if (out == nullptr) return false;
        juce::WavAudioFormat wav; std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (out.get(), h.sr, 2, 24, {}, 0)); if (w == nullptr) return false;
        out.release();
        juce::AudioBuffer<float> b (2, h.frames()); for (int i = 0; i < h.frames(); ++i) { b.setSample (0, i, h.audio[(size_t) i * 2]); b.setSample (1, i, h.audio[(size_t) i * 2 + 1]); }
        return w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    }
    inline juce::File folder (const char* name) { return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Cabal").getChildFile (name); }

    class Rig : private juce::Thread
    {
    public:
        Rig() : juce::Thread ("Cabal Impact") {}
        ~Rig() override { signalThreadShouldExit(); notify(); stopThread (20000); }

        // ---- whether Impact is what plays. Off: the Workshop, the full Cabal
        bool on() const { return isOn.load(); }
        void setOn (bool b) { isOn = b; if (b) ask(); }

        // ---- message thread
        Settings settings() const { const juce::ScopedLock sl (lock); return want; }
        void set (const Settings& s) { { const juce::ScopedLock sl (lock); want = s; } ++changes; ask(); }
        juce::String name() const { const juce::ScopedLock sl (lock); return userName.isNotEmpty() ? userName : juce::String (presets()[(size_t) want.preset].name); }
        void setName (const juce::String& n) { const juce::ScopedLock sl (lock); userName = n; }
        std::shared_ptr<const Hit> hit() const { const juce::SpinLock::ScopedLockType sl (swap); return now; }
        bool ready() const { return made_ == changes.load(); }      // the hit is that of the settings as they are
        int version() const { return published.load(); }
        void play() { ++plays; }
        float position() const { return at.load(); }                 // 0..1 of the newest voice, -1 = silent
        void prepare (double rate) { if (rate > 0 && rate != sr.exchange (rate)) { ++changes; if (on()) ask(); } if (on()) ask(); }
        void wait() const { while (on() && ! ready() && isThreadRunning()) juce::Thread::sleep (2); }      // a render that is not in real time
        // take k of the settings as they are, made on the caller's own thread (for files)
        std::shared_ptr<const Hit> takeOf (int k) const { Maker m; return m.make (settings(), sr.load(), k); }

        void save (juce::XmlElement& parent) const { auto* e = parent.createNewChildElement (kTag); e->setAttribute ("on", on()); const juce::ScopedLock sl (lock); write (want, *e); e->setAttribute ("name", userName); }
        void load (const juce::XmlElement* e)      // a project from before Impact opens in the Workshop
        {
            if (e == nullptr) { isOn = false; return; }
            { const juce::ScopedLock sl (lock); want = read (*e); userName = e->getStringAttribute ("name"); }
            ++changes; setOn (e->getBoolAttribute ("on"));
        }

        // ---- audio thread: adds nothing but the hit; the buffer comes in as it is to be left
        void process (juce::AudioBuffer<float>& b, const juce::MidiBuffer& midi, double rate)
        {
            const int n = b.getNumSamples(), nc = b.getNumChannels(); if (nc == 0) return;
            for (const int p = plays.load(); played != p; ++played) strike (60, 1.0f, 0);
            for (const auto e : midi)
            {
                const auto m = e.getMessage();
                if (m.isNoteOn()) strike (m.getNoteNumber(), m.getFloatVelocity(), e.samplePosition);
                else if (m.isAllNotesOff() || m.isAllSoundOff()) for (auto& v : voice) if (v.h != nullptr) v.fading = true;
            }
            float* l = b.getWritePointer (0); float* r = nc > 1 ? b.getWritePointer (1) : nullptr; float newest = -1; std::uint32_t order = 0;
            for (auto& v : voice)
            {
                if (v.h == nullptr) continue;
                const double step = v.rate * v.h->sr / rate; const int frames = v.h->frames(); const float* a = v.h->audio.data();
                for (int i = v.wait; i < n; ++i)
                {
                    const int k = (int) v.pos; if (k + 1 >= frames || v.gain < 0.0005f) { v.h.reset(); break; }
                    const float t = (float) (v.pos - k), x = (a[k * 2] + t * (a[k * 2 + 2] - a[k * 2])) * v.gain, y = (a[k * 2 + 1] + t * (a[k * 2 + 3] - a[k * 2 + 1])) * v.gain;
                    if (r != nullptr) { l[i] += x; r[i] += y; } else l[i] += 0.5f * (x + y);
                    v.pos += step; if (v.fading) v.gain *= 0.995f;
                }
                v.wait = std::max (0, v.wait - n);
                if (v.h != nullptr && v.order >= order) { order = v.order; newest = (float) (v.pos / std::max (1, frames)); }
            }
            at = newest;
            for (int c = 0; c < std::min (nc, 2); ++c) { auto* d = b.getWritePointer (c); for (int i = 0; i < n; ++i) d[i] = juce::jlimit (-1.0f, 1.0f, d[i]); }
        }

    private:
        struct Voice { std::shared_ptr<const Hit> h; double pos = 0, rate = 1; float gain = 0; int wait = 0; bool fading = false; std::uint32_t order = 0; };
        void strike (int note, float velocity, int offset)
        {
            std::shared_ptr<const Hit> h; { const juce::SpinLock::ScopedTryLockType sl (swap); if (! sl.isLocked()) return; h = now; }
            if (h == nullptr || h->frames() < 2) return;
            Voice* v = &voice[0]; for (auto& q : voice) { if (q.h == nullptr) { v = &q; break; } if (q.order < v->order) v = &q; }
            *v = { std::move (h), 0.0, std::pow (2.0, (note - 60) / 12.0), velocity, offset, false, ++struck };
        }
        void ask() { if (! isThreadRunning()) startThread(); notify(); }
        void run() override
        {
            Maker maker;
            while (! threadShouldExit())
            {
                const int c = changes.load();
                if (c != made_.load())
                {
                    auto h = maker.make (settings(), sr.load());
                    { const juce::SpinLock::ScopedLockType sl (swap); now = h; }
                    kept.push_back (std::move (h)); made_ = c; ++published;
                }
                kept.erase (std::remove_if (kept.begin(), kept.end(), [] (const std::shared_ptr<const Hit>& k) { return k.use_count() == 1; }), kept.end());
                if (changes.load() == made_.load()) juce::Thread::wait (100);
            }
        }

        juce::CriticalSection lock; Settings want; juce::String userName;
        mutable juce::SpinLock swap; std::shared_ptr<const Hit> now; std::vector<std::shared_ptr<const Hit>> kept;
        std::atomic<bool> isOn { CNC_IMPACT_AT_START }; std::atomic<int> changes { 1 }, made_ { 0 }, published { 0 }, plays { 0 }; std::atomic<double> sr { 48000.0 }; std::atomic<float> at { -1.0f };
        std::array<Voice, 8> voice; int played = 0; std::uint32_t struck = 0;
    };
}
