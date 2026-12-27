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

    // a file of the user's as a part's source: stereo, at most 30 s. False: it could not be read
    inline bool loadFile (PartSet& p, const juce::File& f)
    {
        p.file = f.getFullPathName().toStdString(); p.source = { -1, 0 }; p.wave = nullptr;
        juce::AudioFormatManager formats; formats.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> in (formats.createReaderFor (f)); if (in == nullptr || in->lengthInSamples < 64 || in->sampleRate < 1000) return false;
        const int n = (int) juce::jmin<juce::int64> (in->lengthInSamples, (juce::int64) (in->sampleRate * 30));
        juce::AudioBuffer<float> b (2, n); b.clear(); if (! in->read (&b, 0, n, 0, true, true)) return false;
        auto w = std::make_shared<dsp::Wave> ((size_t) n * 2); for (int i = 0; i < n; ++i) for (int c = 0; c < 2; ++c) { const float v = b.getSample (c, i); (*w)[(size_t) (i * 2 + c)] = std::isfinite (v) ? v : 0.0f; }
        p.wave = w; p.waveRate = in->sampleRate; return true;
    }

    inline void write (const Settings& s, juce::XmlElement& e)
    {
        e.setAttribute ("instrument", kDef[s.instrument].name); e.setAttribute ("preset", presets (s.instrument)[(size_t) s.preset].name);
        e.setAttribute ("distance", (double) s.distance); e.setAttribute ("mark", (double) s.mark); e.setAttribute ("bend", (double) s.bend);
        e.setAttribute ("epic", (double) s.epic); e.setAttribute ("bass", (double) s.bass); e.setAttribute ("ott", (double) s.ott); e.setAttribute ("phrase", s.phrase); e.setAttribute ("cut", (double) s.cut);
        for (int k = 0; k < kBig; ++k) e.setAttribute (kDef[s.instrument].big[k], (double) s.big[(size_t) k]);
        for (int q = 0; q < kParts; ++q)
        {
            const auto& p = s.part[(size_t) q]; const juce::String n (kDef[s.instrument].part[q]);
            e.setAttribute (n + "Source", juce::String::fromUTF8 (idOf (p.source).c_str())); if (! p.file.empty()) e.setAttribute (n + "File", juce::String::fromUTF8 (p.file.c_str()));
            e.setAttribute (n + "Knob", (double) p.knob); e.setAttribute (n + "Level", (double) p.level); e.setAttribute (n + "Mute", p.mute); e.setAttribute (n + "Solo", p.solo);
            if (p.fx >= 0) { e.setAttribute (n + "Fx", kEffectName[p.fx]); e.setAttribute (n + "FxPreset", juce::String (modules::effect (p.fx, p.fxPreset).name)); e.setAttribute (n + "FxAmount", (double) p.fxAmount); }
        }
    }
    // 1.14 named Impact's sources "Testudo <dot> roof clap"
    inline std::string idFrom (int part, const juce::String& s)
    {
        const auto dot = juce::String::charToString ((juce::juce_wchar) 0xb7); if (! s.contains (" " + dot + " ")) return s.toStdString();
        const auto who = s.upToFirstOccurrenceOf (" " + dot, false, false); auto what = s.fromFirstOccurrenceOf (dot + " ", false, false);
        what = what == "forge stones" ? juce::String ("Forge row") : what.substring (0, 1).toUpperCase() + what.substring (1);
        return (who == "Palisade" && part == 3 ? "s:Palisade:" + what : "m:" + who + ":" + what).toStdString();
    }
    inline juce::XmlElement renamed (const juce::XmlElement& e)
    {
        juce::XmlElement now (e); now.setAttribute ("instrument", "Loop");
        static const char* const was[] = { "Motor", "Teeth", "Strain", "Rattle", "Load", "Wear", "Looseness", "Rhythm" };
        static const char* const is[] = { "Drone", "Pulse", "Swell", "Scatter", "Intensity", "Wobble", "Scatter", "Swing" };
        static const char* const ends[] = { "", "Source", "File", "Knob", "Level", "Mute", "Solo", "Fx", "FxPreset", "FxAmount" };
        std::vector<std::pair<juce::String, juce::String>> take;
        for (int i = 0; i < 8; ++i) for (const char* end : ends) { const auto a = juce::String (was[i]) + end; if (e.hasAttribute (a) && (i < 4 || *end == 0)) take.push_back ({ juce::String (is[i]) + end, e.getStringAttribute (a) }); }
        for (const auto& t : take) now.setAttribute (t.first, t.second);      // (the Scatter card's level and the Scatter knob have different names: ScatterLevel and Scatter)
        return now;
    }
    inline Settings read (const juce::XmlElement& e)
    {
        int in = 0; for (int i = 0; i < kInstruments; ++i) if (e.getStringAttribute ("instrument") == kDef[i].name) in = i;
        if (e.getStringAttribute ("instrument") == "Machine") { auto now = renamed (e); return read (now); }      // 1.22 and before: the Loop tab's old names
        Settings s (in); const auto want = e.getStringAttribute ("preset");
        for (int i = 0; i < (int) presets (in).size(); ++i) if (want == presets (in)[(size_t) i].name) s.load (i);
        const auto amount = [&e] (const juce::String& n, float def) { const float v = (float) e.getDoubleAttribute (n, def); return std::isfinite (v) ? juce::jlimit (0.0f, 1.0f, v) : def; };
        const float d = (float) e.getDoubleAttribute ("distance", 1.0); s.distance = std::isfinite (d) ? juce::jlimit (1.0f, 50.0f, d) : 1.0f; s.mark = amount ("mark", 0.5f); s.bend = amount ("bend", 0.5f);
        s.epic = amount ("epic", s.epic); s.bass = amount ("bass", s.bass); s.ott = amount ("ott", s.ott); s.cut = amount ("cut", 0.5f); s.phrase = juce::jlimit (0, kPhrases - 1, e.getIntAttribute ("phrase", s.phrase));
        for (int k = 0; k < kBig; ++k) s.big[(size_t) k] = amount (kDef[in].big[k], 0.5f);
        for (int q = 0; q < kParts; ++q)
        {
            auto& p = s.part[(size_t) q]; const juce::String n (kDef[in].part[q]); const auto src = e.getStringAttribute (n + "Source");
            const auto file = e.getStringAttribute (n + "File");
            if (file.isNotEmpty() && juce::File::isAbsolutePath (file)) loadFile (p, juce::File (file));
            if (src.isNotEmpty()) p.source = refOf (idFrom (q, src));
            p.knob = amount (n + "Knob", 0.5f); p.level = amount (n + "Level", 0.5f); p.mute = e.getBoolAttribute (n + "Mute"); p.solo = e.getBoolAttribute (n + "Solo");
            for (int f = 0; f < kEffects; ++f) if (e.getStringAttribute (n + "Fx") == kEffectName[f])
            {
                p.fx = f; p.fxAmount = amount (n + "FxAmount", 1.0f);
                for (int k = 0; k < modules::kEach; ++k) if (e.getStringAttribute (n + "FxPreset") == modules::effect (f, k).name) p.fxPreset = k;
            }
        }
        return s;
    }
    inline bool same (const Settings& a, const Settings& b)
    {
        if (a.instrument != b.instrument || a.preset != b.preset || a.distance != b.distance || a.mark != b.mark || a.bend != b.bend || a.big != b.big || a.epic != b.epic || a.bass != b.bass || a.ott != b.ott || a.phrase != b.phrase || a.cut != b.cut) return false;
        for (int q = 0; q < kParts; ++q)
        {
            const auto &x = a.part[(size_t) q], &y = b.part[(size_t) q];
            if (x.source.group != y.source.group || x.source.item != y.source.item || (x.source.group < 0 && x.file != y.file) || x.knob != y.knob || x.level != y.level || x.mute != y.mute || x.solo != y.solo
                || x.fx != y.fx || (x.fx >= 0 && (x.fxPreset != y.fxPreset || x.fxAmount != y.fxAmount))) return false;
        }
        return true;
    }
    inline bool writeWav (const juce::File& f, const Hit& h)
    {
        f.getParentDirectory().createDirectory(); f.deleteFile();
        std::unique_ptr<juce::FileOutputStream> out (f.createOutputStream()); if (out == nullptr) return false;
        juce::WavAudioFormat wav; std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (out.get(), h.sr, 2, 24, {}, 0)); if (w == nullptr) return false;
        out.release();
        const int from = h.instrument == iWorld ? h.loopFrom : 0, n = (h.instrument == iWorld ? h.loopTo : h.frames()) - from;      // the world's file is its loop, which goes round
        juce::AudioBuffer<float> b (2, n); for (int i = 0; i < n; ++i) { b.setSample (0, i, h.audio[(size_t) (from + i) * 2]); b.setSample (1, i, h.audio[(size_t) (from + i) * 2 + 1]); }
        return w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    }
    inline juce::File folder (const char* name) { return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Cabal").getChildFile (name); }

    class Rig : private juce::Thread
    {
    public:
        Rig() : juce::Thread ("Cabal front") { for (int i = 0; i < kInstruments; ++i) bank[(size_t) i] = Settings (i); }
        ~Rig() override { signalThreadShouldExit(); notify(); stopThread (30000); }

        // ---- whether the front is what plays. Off: the Workshop, the full Cabal
        bool on() const { return isOn.load(); }
        void setOn (bool b) { isOn = b; if (b) ask(); else ++silence; }

        // ---- message thread. Each instrument keeps its own settings and name
        // what was there before the Workshop sent a sound over, so that it can be put back (until the window's project closes)
        void keep() { const juce::ScopedLock sl (lock); before = std::make_unique<Settings> (want); beforeName = userName[(size_t) want.instrument]; }
        bool canPutBack() const { const juce::ScopedLock sl (lock); return before != nullptr; }
        void putBack()
        {
            { const juce::ScopedLock sl (lock); if (before == nullptr) return; if (before->instrument != want.instrument) bank[(size_t) want.instrument] = want; want = *before; userName[(size_t) want.instrument] = beforeName; before.reset(); }
            ++silence; ++changes; ask();
        }
        Settings settings() const { const juce::ScopedLock sl (lock); return want; }
        void set (const Settings& s) { { const juce::ScopedLock sl (lock); want = s; } ++changes; ask(); }
        void choose (int instrument)
        {
            { const juce::ScopedLock sl (lock); const int to = juce::jlimit (0, kInstruments - 1, instrument); if (to == want.instrument) return; bank[(size_t) want.instrument] = want; want = bank[(size_t) to]; }
            ++silence; ++changes; ask();
        }
        juce::String name() const { const juce::ScopedLock sl (lock); const auto& u = userName[(size_t) want.instrument]; return u.isNotEmpty() ? u : juce::String (presets (want.instrument)[(size_t) want.preset].name); }
        void setName (const juce::String& n) { const juce::ScopedLock sl (lock); userName[(size_t) want.instrument] = n; }
        std::shared_ptr<const Hit> hit() const { const juce::SpinLock::ScopedLockType sl (swap); return now; }
        bool ready() const { return made_ == changes.load(); }      // the hit is that of the settings as they are
        int version() const { return published.load(); }
        void play() { ++plays; }                                     // a looping sound: starts it, or stops it
        float position() const { return at.load(); }                 // 0..1 of the newest voice, -1 = silent
        bool looping() const { return held.load(); }                 // the Play key's loop is going
        void prepare (double rate) { if (rate > 0 && rate != sr.exchange (rate)) ++changes; if (on()) ask(); }
        void wait() const { while (on() && ! ready() && isThreadRunning()) juce::Thread::sleep (2); }      // a render that is not in real time
        // take k of the settings as they are, made on the caller's own thread (for files)
        std::shared_ptr<const Hit> takeOf (int k) const { Maker m; return m.make (settings(), sr.load(), k); }

        void save (juce::XmlElement& parent) const
        {
            auto* e = parent.createNewChildElement (kTag); e->setAttribute ("on", on()); const juce::ScopedLock sl (lock); write (want, *e); e->setAttribute ("name", userName[(size_t) want.instrument]);
            for (int i = 0; i < kInstruments; ++i) if (i != want.instrument && ! same (bank[(size_t) i], Settings (i))) { auto* o = e->createNewChildElement ("OTHER"); write (bank[(size_t) i], *o); o->setAttribute ("name", userName[(size_t) i]); }
        }
        void load (const juce::XmlElement* e)      // a project from before the front opens in the Workshop
        {
            if (e == nullptr) { isOn = false; return; }
            {
                const juce::ScopedLock sl (lock); for (int i = 0; i < kInstruments; ++i) { bank[(size_t) i] = Settings (i); userName[(size_t) i].clear(); }
                for (auto* o : e->getChildWithTagNameIterator ("OTHER")) { const auto s = read (*o); bank[(size_t) s.instrument] = s; userName[(size_t) s.instrument] = o->getStringAttribute ("name"); }
                want = read (*e); userName[(size_t) want.instrument] = e->getStringAttribute ("name");
            }
            ++silence; ++changes; setOn (e->getBoolAttribute ("on"));
        }

        // ---- audio thread: adds nothing but the sound; the buffer comes in as it is to be left
        void process (juce::AudioBuffer<float>& b, const juce::MidiBuffer& midi, double rate)
        {
            const int n = b.getNumSamples(), nc = b.getNumChannels(); if (nc == 0) return;
            if (const int s = silence.load(); s != silenced) { silenced = s; for (auto& v : voice) if (v.h != nullptr) release (v, true); }
            follow();
            for (const int p = plays.load(); played != p; ++played)
            {
                bool stopped = false; for (auto& v : voice) if (v.h != nullptr && v.note < 0 && v.loop) { release (v, false); stopped = true; }
                if (! stopped) strike (60, -1, 1.0f, 0);
            }
            for (const auto e : midi)
            {
                const auto m = e.getMessage();
                if (m.isNoteOn()) strike (m.getNoteNumber(), m.getNoteNumber(), m.getFloatVelocity(), e.samplePosition);
                else if (m.isNoteOff()) { for (auto& v : voice) if (v.h != nullptr && v.loop && v.note == m.getNoteNumber()) release (v, false); }
                else if (m.isAllNotesOff() || m.isAllSoundOff()) { for (auto& v : voice) if (v.h != nullptr) release (v, true); }
            }
            float* l = b.getWritePointer (0); float* r = nc > 1 ? b.getWritePointer (1) : nullptr; float newest = -1; std::uint32_t order = 0; bool going = false;
            for (auto& v : voice)
            {
                if (v.h == nullptr) continue;
                const double step = v.rate * v.h->sr / rate; const int frames = v.h->frames(); const float* a = v.h->audio.data();
                for (int i = v.wait; i < n; ++i)
                {
                    if (v.loop && v.pos >= v.h->loopTo) v.pos -= std::max (1, v.h->loopTo - v.h->loopFrom);
                    const int k = (int) v.pos; if (k + 1 >= frames || (v.fade < 1.0f && v.gain < 0.0005f)) { v.h.reset(); break; }
                    const float t = (float) (v.pos - k), g = v.gain * v.in, x = (a[k * 2] + t * (a[k * 2 + 2] - a[k * 2])) * g, y = (a[k * 2 + 1] + t * (a[k * 2 + 3] - a[k * 2 + 1])) * g;
                    if (r != nullptr) { l[i] += x; r[i] += y; } else l[i] += 0.5f * (x + y);
                    v.pos += step; v.gain *= v.fade; v.in = std::min (1.0f, v.in + 0.002f);
                }
                v.wait = std::max (0, v.wait - n);
                if (v.h != nullptr) { going = going || (v.loop && v.note < 0); if (v.order >= order) { order = v.order; newest = (float) (v.pos / std::max (1, frames)); } }
            }
            at = newest; held = going;
            for (int c = 0; c < std::min (nc, 2); ++c) { auto* d = b.getWritePointer (c); for (int i = 0; i < n; ++i) d[i] = juce::jlimit (-1.0f, 1.0f, d[i]); }
        }

    private:
        struct Voice { std::shared_ptr<const Hit> h; double pos = 0, rate = 1; float gain = 0, in = 1, fade = 1; int wait = 0, note = -1; bool loop = false; std::uint32_t order = 0; };
        Voice& spare() { Voice* v = &voice[0]; for (auto& q : voice) { if (q.h == nullptr) return q; if (q.order < v->order) v = &q; } return *v; }
        // a key let go. A machine goes to its stop; the world fades; "hard" silences at once
        void release (Voice& v, bool hard)
        {
            if (! hard && v.loop && v.h->instrument == iMachine && v.pos < v.h->loopTo)
            {
                Voice stop = v; stop.pos = v.h->loopTo; stop.loop = false; stop.in = 0; stop.fade = 1; stop.order = ++struck; stop.wait = 0;
                v.fade = 0.999f; v.loop = false; spare() = stop; return;
            }
            v.fade = hard ? 0.995f : v.h->instrument == iWorld ? 0.99995f : 0.999f; v.loop = v.loop && ! hard;
        }
        void follow()      // a loop that is going changes with the settings
        {
            std::shared_ptr<const Hit> h; { const juce::SpinLock::ScopedTryLockType sl (swap); if (! sl.isLocked()) return; h = now; }
            if (h == nullptr || h->loopTo <= 0) return;
            for (auto& v : voice)
            {
                if (v.h == nullptr || ! v.loop || v.fade < 1.0f || v.h == h || v.h->instrument != h->instrument) continue;
                Voice next = v; next.h = h; next.pos = std::fmod (v.pos, (double) h->loopTo); next.in = 0; next.order = ++struck;
                v.loop = false; v.fade = 0.9995f; spare() = next;
            }
        }
        void strike (int key, int note, float velocity, int offset)
        {
            std::shared_ptr<const Hit> h; { const juce::SpinLock::ScopedTryLockType sl (swap); if (! sl.isLocked()) return; h = now; }
            if (h == nullptr || h->frames() < 2) return;
            const bool loop = h->loopTo > 0;
            spare() = { std::move (h), 0.0, std::pow (2.0, (key - 60) / 12.0), velocity, 1.0f, 1.0f, offset, note, loop, ++struck };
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

        juce::CriticalSection lock; Settings want; std::array<Settings, kInstruments> bank; std::array<juce::String, kInstruments> userName; std::unique_ptr<Settings> before; juce::String beforeName;
        mutable juce::SpinLock swap; std::shared_ptr<const Hit> now; std::vector<std::shared_ptr<const Hit>> kept;
        std::atomic<bool> isOn { CNC_IMPACT_AT_START }, held { false }; std::atomic<int> changes { 1 }, made_ { 0 }, published { 0 }, plays { 0 }, silence { 0 };
        std::atomic<double> sr { 48000.0 }; std::atomic<float> at { -1.0f };
        std::array<Voice, 12> voice; int played = 0, silenced = 0; std::uint32_t struck = 0;
    };
}
