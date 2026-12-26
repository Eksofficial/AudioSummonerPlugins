#pragma once
// Cabal: the sounds the player brought in, named by the hash of their content. Files are read, analysed and packed on one background thread;
// the owner calls everything else under its own lock and collects what is ready with pump(). The audio thread never comes here: it holds
// finished, unchangeable Recordings through LayerData. A sound is kept at 24 bit, so that its FLAC copy is exact and its hash is always the same.
#include <juce_audio_formats/juce_audio_formats.h>
#include <deque>
#include <map>
#include "CabalEngines.h"
#include "CabalStateText.h"

namespace cnc
{
    // SpiritDust still reads its copies from Recording::analysis, which is Relic's: a file on both then needs a second Recording. Set this to true once it
    // reads Recording::dustAux, and both share one.
    constexpr bool kDustReadsOwnField = false;
    constexpr double kMaxSeconds = 300; constexpr juce::int64 kMaxFrames = 30000000;          // longer files are cut
    constexpr size_t kMaxPacked = 24u << 20, kMaxProject = 96u << 20, kMaxPreset = 16u << 20;  // FLAC bytes: one sound, all in a project, all in a preset

    inline bool takesSound (int engine) { return engine == eRelic || engine == eCodex || engine == eDust || engine == eWitness; }

    // Where hits start: jumps of the level over 5 ms steps against the 60 ms before. Positions 0..1, rising, the first is 0; the strongest when there are more than `most`.
    inline std::vector<float> findHits (const Recording& r, int most = kSlices)
    {
        const int hop = std::max (16, (int) (r.sr * 0.005)), n = (int) (r.L.size() / (size_t) hop); std::vector<float> out { 0.0f }; if (n < 8) return out;
        std::vector<float> e ((size_t) n); float last = 0, top = 0; for (int i = 0; i < n; ++i) { double s = 0; for (int k = 0; k < hop; ++k) { const size_t q = (size_t) (i * hop + k); const float x = r.R.size() == r.L.size() ? 0.5f * (r.L[q] + r.R[q]) : r.L[q], d = x - 0.9f * last; last = x; s += d * d; } e[(size_t) i] = (float) std::sqrt (s / hop); top = std::max (top, e[(size_t) i]); }
        if (top < 1.0e-5f) return out; struct Hit { float jump; int at; }; std::vector<Hit> hits; const float floor = 0.01f * top;
        for (int i = 1; i < n; ++i)
        {
            float before = 0; const int from = std::max (0, i - 12); for (int k = from; k < i; ++k) before += e[(size_t) k]; before /= (float) (i - from); const float now = std::max (e[(size_t) i], i + 1 < n ? e[(size_t) i + 1] : 0.0f), jump = (now + floor) / (before + floor);
            if (jump < 2.2f || now < 0.06f * top) continue; if (! hits.empty() && i - hits.back().at < 12) { hits.back().jump = std::max (hits.back().jump, jump); continue; } hits.push_back ({ jump, i });
        }
        if ((int) hits.size() > most - 1) { std::sort (hits.begin(), hits.end(), [] (const Hit& a, const Hit& b) { return a.jump > b.jump; }); hits.resize ((size_t) (most - 1)); std::sort (hits.begin(), hits.end(), [] (const Hit& a, const Hit& b) { return a.at < b.at; }); }
        for (const auto& h : hits) { const float x = (float) ((double) std::max (0, h.at * hop - hop / 4) / (double) r.L.size()); if (h.at < 6) continue; out.push_back (x); }
        return out;
    }

    class Store : private juce::Thread
    {
    public:
        using Rec = std::shared_ptr<const Recording>; using Block = std::shared_ptr<const juce::MemoryBlock>;
        struct Entry { juce::String name, path; double rate = 48000; Block flac; Rec rec, dust; unsigned done = 0, asked = 0; bool lost = false; juce::String why; };   // done, asked: bits by engine; bit 31 = read at all

        // set by the owner; called from pump()
        std::function<void (int layer, std::vector<std::uint64_t>)> imported; std::function<void (std::uint64_t from, std::uint64_t to)> renamed; std::function<void (const juce::String&)> say;
        std::function<void()> wake;                                                           // called on the background thread: something is ready

        Store() : juce::Thread ("Cabal sounds") { formats.registerBasicFormats(); for (auto& p : prog) p.store (-1.0f); for (auto& t : ticket) t.store (0); }
        ~Store() override { stop(); }
        void stop() { quit.store (true); for (auto& t : ticket) ++t; signalThreadShouldExit(); notify(); stopThread (30000); }

        juce::String wildcard() const { return formats.getWildcardForAllFormats(); }
        bool reads (const juce::String& path) const { return formats.findFormatForFileExtension (juce::File (path).getFileExtension()) != nullptr; }

        // ---- import. One file or several for one layer; imported() is called once, when all are read and analysed
        void import (const juce::StringArray& files, int layer, int engine)
        {
            const int t = ++ticket[(size_t) layer]; prog[(size_t) layer].store (0.0f); batch[(size_t) layer] = { files.size(), {} };
            for (int i = 0; i < files.size(); ++i) { Job j; j.kind = Job::file; j.layer = layer; j.ticket = t; j.engine = engine; j.path = files[i]; j.at = (float) i / (float) files.size(); j.part = 1.0f / (float) files.size(); add (std::move (j)); }
        }
        void cancel (int layer) { ++ticket[(size_t) layer]; prog[(size_t) layer].store (-1.0f); }
        float progress (int layer) const { return prog[(size_t) layer].load(); }                // 0..1 while something is read for this layer, else -1

        // ---- a sound made here (the swell before the hit): named and packed on the thread that made it, adopted on the message thread
        static std::uint64_t idOf (const std::vector<float>& L, const std::vector<float>& R, double sr) { return hashOf (L, R, sr); }
        static Block packed (const Recording& r) { return pack (r); }
        void adopt (Rec r, Block flac, int engine)
        {
            auto& e = entries[r->id]; if (e.name.isEmpty()) e.name = juce::String::fromUTF8 (r->name.c_str()); if (e.flac == nullptr) e.flac = flac; e.rate = r->sr; e.rec = r; e.lost = false; e.why.clear();
            const unsigned bits = (1u << engine) | (1u << 31); e.done |= bits; e.asked |= bits;
        }

        // ---- sounds. Null while it is on its way (waiting = true) or when it cannot be had
        Rec get (std::uint64_t id, int engine, int layer, bool& waiting)
        {
            if (id == 0) return {}; auto& e = entries[id]; if (e.lost) return {}; if (e.rec == nullptr && e.flac == nullptr && e.path.isEmpty()) { lose (e, "is not stored in this project"); return {}; }
            const unsigned bit = 1u << engine; const bool ready = e.rec != nullptr && (e.done & bit) != 0;
            if (! ready) { waiting = true; if ((e.asked & bit) == 0) { e.asked |= bit; Job j; j.kind = Job::prepare; j.id = id; j.engine = engine; j.layer = layer; j.path = e.path; j.flac = e.flac; j.base = e.rec; j.name = e.name; j.rate = e.rate; j.ticket = ticket[(size_t) layer].load(); if (prog[(size_t) layer].load() < 0) prog[(size_t) layer].store (0.0f); add (std::move (j)); } return {}; }
            return engine == eDust && ! kDustReadsOwnField ? e.dust : e.rec;
        }
        const Entry* find (std::uint64_t id) const { const auto i = entries.find (id); return i == entries.end() ? nullptr : &i->second; }
        void table (int i) { if (i < 0 || i >= SpiritCodex::kTables || codex::bank().slot[(size_t) i].load() != nullptr) return; Job j; j.kind = Job::table; j.engine = i; add (std::move (j)); }
        void tables() { for (int i = 0; i < SpiritCodex::kTables; ++i) if (codex::bank().wanted[(size_t) i].load()) { Job j; j.kind = Job::table; j.engine = -1; add (std::move (j)); return; } }
        template <class F> void prune (F&& used) { for (auto i = entries.begin(); i != entries.end();) if (used (i->first)) ++i; else i = entries.erase (i); }
        bool busy() const { return open.load() > 0; }

        // Takes in what the background thread has finished. True when a layer may have changed.
        bool pump()
        {
            std::vector<Done> ready; { const juce::ScopedLock sl (lock); ready.swap (results); } if (ready.empty()) return false;
            for (auto& d : ready)
            {
                const bool wanted = d.job.kind != Job::file || d.job.ticket == ticket[(size_t) d.job.layer].load();
                if (d.job.kind == Job::file)
                {
                    if (wanted)
                    {
                        auto& b = batch[(size_t) d.job.layer]; if (d.rec == nullptr) say (d.why); else { take (d); b.ids.push_back (d.id); if (d.why.isNotEmpty()) say (d.why); }
                        if (--b.left <= 0) { prog[(size_t) d.job.layer].store (-1.0f); if (! b.ids.empty()) imported (d.job.layer, b.ids); }
                    }
                }
                else if (d.job.kind == Job::prepare)
                {
                    if (auto i = entries.find (d.job.id); i != entries.end())
                    {
                        if (d.rec == nullptr) { if (! i->second.lost) { lose (i->second, d.why); say (i->second.why); } }
                        else if (d.id != d.job.id) { const auto n = i->second.name; take (d); say (n + " has changed since this was saved; the file as it is now is used."); renamed (d.job.id, d.id); }
                        else take (d);
                    }
                    bool more = false; { const juce::ScopedLock sl (lock); for (const auto& j : jobs) more = more || (j.layer == d.job.layer && j.kind != Job::table); } if (! more && d.job.ticket == ticket[(size_t) d.job.layer].load()) prog[(size_t) d.job.layer].store (-1.0f);
                }
                --open;
            }
            return true;
        }

        // ---- the sounds inside a project or preset: <Sound id name path> with FLAC as Base64, or without it as a link
        // links: keep them as links where the file is still there. Returns the names of those that were too long to keep inside.
        // paths: also write where an inside sound came from (a project; a preset may be given away)
        juce::StringArray save (juce::XmlElement& into, const std::vector<std::uint64_t>& ids, bool links, size_t most, bool paths)
        {
            juce::StringArray linked; size_t sum = 0;
            for (auto id : ids)
            {
                auto i = entries.find (id); if (id == 0 || i == entries.end()) continue; auto& e = i->second; const bool there = e.path.isNotEmpty() && juce::File::isAbsolutePath (e.path) && juce::File (e.path).existsAsFile();
                if (e.flac == nullptr && e.rec != nullptr && ! (links && there)) e.flac = pack (*e.rec);
                auto* x = into.createNewChildElement ("Sound"); x->setAttribute ("id", juce::String (text::hex (id))); x->setAttribute ("name", e.name); x->setAttribute ("rate", e.rate); const auto size = e.flac != nullptr ? e.flac->getSize() : 0; const bool large = size > kMaxPacked || sum + size > most, inside = size > 0 && ! (there && (links || large));
                if (e.path.isNotEmpty() && (paths || ! inside)) x->setAttribute ("path", e.path); if (! inside) { if (size > 0 && ! links) linked.add (e.name); continue; }
                sum += size; x->addTextElement (juce::Base64::toBase64 (e.flac->getData(), size));
            }
            return linked;
        }
        void load (const juce::XmlElement& from)
        {
            for (auto* x : from.getChildWithTagNameIterator ("Sound"))
            {
                const auto id = text::unhex (x->getStringAttribute ("id").toStdString()); if (id == 0) continue; auto& e = entries[id]; if (e.rec != nullptr) continue;
                Entry n; n.name = x->getStringAttribute ("name").substring (0, 200); n.path = x->getStringAttribute ("path").substring (0, 4000); n.rate = x->getDoubleAttribute ("rate", 48000); if (! (n.rate >= 1000 && n.rate <= 768000)) n.rate = 48000;
                const auto body = x->getAllSubText(); if (body.isNotEmpty() && body.length() < 400000000) { auto b = std::make_shared<juce::MemoryBlock>(); { juce::MemoryOutputStream o (*b, false); if (! juce::Base64::convertFromBase64 (o, body)) o.reset(); } if (b->getSize() > 40) n.flac = b; }
                e = std::move (n);
            }
        }

        static std::uint64_t hashOf (const std::vector<float>& L, const std::vector<float>& R, double sr)
        {
            std::uint64_t h = 1469598103934665603ull; auto put = [&h] (std::uint64_t v) { h = (h ^ v) * 1099511628211ull; h ^= h >> 29; }; put ((std::uint64_t) std::llround (sr * 100)); put (L.size()); put (R.empty() ? 1 : 2);
            for (const auto* c : { &L, &R }) for (float v : *c) put ((std::uint64_t) (std::uint32_t) q24 (v)); return h < 16 ? h + 16 : h;
        }
        static Block pack (const Recording& r)
        {
            auto b = std::make_shared<juce::MemoryBlock>(); const int ch = r.R.size() == r.L.size() ? 2 : 1, n = (int) r.L.size(); juce::FlacAudioFormat f; auto* os = new juce::MemoryOutputStream (*b, false); std::unique_ptr<juce::AudioFormatWriter> w (f.createWriterFor (os, 48000, (unsigned) ch, 24, {}, 5));   // the true rate is kept beside it: FLAC knows only some
            if (w == nullptr) { delete os; return {}; } std::vector<int> a (16384), c (16384); for (int at = 0; at < n; at += 16384) { const int m = std::min (16384, n - at); for (int i = 0; i < m; ++i) { a[(size_t) i] = q24 (r.L[(size_t) (at + i)]) * 256; if (ch == 2) c[(size_t) i] = q24 (r.R[(size_t) (at + i)]) * 256; } const int* p[3] = { a.data(), ch == 2 ? c.data() : nullptr, nullptr }; if (! w->write (p, m)) return {}; }
            w.reset(); return b;
        }

    private:
        struct Job { enum Kind { file, prepare, table } kind = file; int layer = 0, engine = 0, ticket = 0; std::uint64_t id = 0; juce::String path, name; double rate = 48000; Block flac; Rec base; float at = 0, part = 1; };
        struct Done { Job job; std::uint64_t id = 0; Rec rec, dust; Block flac; juce::String why; };
        struct Batch { int left = 0; std::vector<std::uint64_t> ids; };

        static int q24 (float v) { return (int) std::lround (juce::jlimit (-1.0, 1.0, (double) v) * 8388607.0); }
        static float f24 (int q) { return (float) ((double) q / 8388607.0); }
        static void lose (Entry& e, const juce::String& why) { e.lost = true; e.asked = 0; e.why = (e.name.isEmpty() ? juce::String ("A sound") : e.name) + " " + why + (e.path.isNotEmpty() ? " (" + e.path + ")." : juce::String (".")) + " Drop it here again; until then the test tone plays."; }
        void add (Job&& j) { ++open; { const juce::ScopedLock sl (lock); jobs.push_back (std::move (j)); } if (! isThreadRunning()) startThread (juce::Thread::Priority::low); notify(); }
        void take (Done& d)
        {
            auto& e = entries[d.id]; const unsigned bit = 1u << d.job.engine; if (d.job.kind == Job::file || e.name.isEmpty()) e.name = juce::String::fromUTF8 (d.rec->name.c_str()); if (d.job.path.isNotEmpty()) e.path = d.job.path; if (e.flac == nullptr) e.flac = d.flac;
            e.rate = d.rec->sr; if (d.dust != nullptr) { e.dust = d.dust; if (e.rec == nullptr) e.rec = d.rec; } else e.rec = d.rec;
            e.lost = false; e.why.clear(); e.done |= bit; e.asked |= bit;
        }

        // ---- the background thread
        void run() override
        {
            while (! threadShouldExit())
            {
                Job j; { const juce::ScopedLock sl (lock); if (! jobs.empty()) { j = std::move (jobs.front()); jobs.pop_front(); } else j.layer = -1; }
                if (j.layer < 0) { wait (-1); continue; }
                Done d; d.job = j;
                try { if (j.kind == Job::table) { if (j.engine < 0) SpiritCodex::buildWanted(); else SpiritCodex::buildTable (j.engine); } else work (d); }
                catch (const std::bad_alloc&) { d.rec = nullptr; d.why = "needs more memory than there is"; }
                d.job.base = nullptr; if (threadShouldExit()) return;
                { const juce::ScopedLock sl (lock); results.push_back (std::move (d)); } if (wake) wake();
            }
        }
        bool stale (const Job& j) const { return quit.load() || (j.kind == Job::file && j.ticket != ticket[(size_t) j.layer].load()); }
        void show (const Job& j, float x) { if (! stale (j) && j.ticket == ticket[(size_t) j.layer].load()) prog[(size_t) j.layer].store (j.at + j.part * juce::jlimit (0.0f, 1.0f, x)); }

        void work (Done& d)
        {
            const Job& j = d.job; if (stale (j)) return; Rec base = j.base; juce::String note;
            if (base == nullptr && j.kind == Job::prepare) if (auto i = known.find (j.id); i != known.end()) base = i->second.lock();
            if (base == nullptr && j.flac != nullptr) { base = unpack (j); if (base != nullptr) d.flac = j.flac; }
            if (base == nullptr && j.path.isNotEmpty()) { base = readFile (j, d.why, note); if (stale (j)) return; }
            if (base == nullptr) { if (d.why.isEmpty()) d.why = "is damaged in this project"; return; }
            d.id = base->id; if (auto i = known.find (d.id); i != known.end()) if (auto r = i->second.lock()) base = r;     // with what was worked out for it before
            if (j.kind == Job::prepare && j.name.isNotEmpty() && base->name.empty()) { auto c = std::make_shared<Recording> (*base); c->name = j.name.toStdString(); base = c; }
            const float head = j.path.isNotEmpty() && j.kind == Job::file ? 0.25f : 0.05f; show (j, head);
            const bool have = j.engine == eRelic ? base->analysis != nullptr : j.engine == eCodex ? base->codexTable != nullptr : j.engine == eWitness ? base->witnessAux != nullptr : kDustReadsOwnField && base->dustAux != nullptr;
            if (! have)
            {
                const bool apart = j.engine == eDust && ! kDustReadsOwnField; auto r = std::make_shared<Recording> (*base); std::atomic<float> p { 0.0f }; struct Watch : juce::Thread { Store& s; const Job& j; std::atomic<float>& p; float h; Watch (Store& a, const Job& b, std::atomic<float>& c, float e) : juce::Thread ("Cabal progress"), s (a), j (b), p (c), h (e) { startThread (juce::Thread::Priority::low); } ~Watch() override { stopThread (1000); } void run() override { while (! threadShouldExit()) { s.show (j, h + (0.95f - h) * p.load()); wait (60); } } };
                { std::unique_ptr<Watch> w; if (j.engine == eRelic || j.engine == eDust) w = std::make_unique<Watch> (*this, j, p, head);
                    if (j.engine == eRelic) r->analysis = analyseRelic (*r, &p); else if (j.engine == eCodex) r->codexTable = analyseCodex (*r); else if (j.engine == eWitness) r->witnessAux = analyseWitness (*r); else if (j.engine == eDust) { r->dustAux = analyseDust (*r, &p); if (apart) r->analysis = r->dustAux; } }
                if (stale (j)) return;
                if (j.kind == Job::file && ((j.engine == eRelic && r->analysis == nullptr) || (j.engine == eCodex && r->codexTable == nullptr))) note = juce::String::fromUTF8 (r->name.c_str()) + " is silent or too short for this engine.";
                if (apart) d.dust = r; else base = r;
            }
            if (d.flac == nullptr) d.flac = pack (*base); known[d.id] = base; for (auto i = known.begin(); i != known.end();) if (i->second.expired()) i = known.erase (i); else ++i;
            d.rec = base; d.why = note; show (j, 0.98f);
        }
        Rec unpack (const Job& j)
        {
            juce::FlacAudioFormat f; std::unique_ptr<juce::AudioFormatReader> rd (f.createReaderFor (new juce::MemoryInputStream (*j.flac, false), true)); if (rd == nullptr || rd->numChannels < 1 || rd->numChannels > 2 || rd->bitsPerSample != 24 || rd->lengthInSamples < 2 || rd->lengthInSamples > kMaxFrames) return {};
            auto r = std::make_shared<Recording>(); r->sr = j.rate; const int n = (int) rd->lengthInSamples, ch = (int) rd->numChannels; r->L.resize ((size_t) n); if (ch == 2) r->R.resize ((size_t) n); std::vector<int> a (16384), b (16384);
            for (int at = 0; at < n; at += 16384) { const int m = std::min (16384, n - at); int* p[2] = { a.data(), b.data() }; if (quit.load() || ! rd->read (p, ch, at, m, false)) return {}; for (int i = 0; i < m; ++i) { r->L[(size_t) (at + i)] = f24 (a[(size_t) i] >> 8); if (ch == 2) r->R[(size_t) (at + i)] = f24 (b[(size_t) i] >> 8); } }
            r->id = hashOf (r->L, r->R, r->sr); if (r->id != j.id) return {}; r->name = j.name.toStdString(); return r;   // not what was saved: damaged
        }
        Rec readFile (const Job& j, juce::String& why, juce::String& note)
        {
            if (! juce::File::isAbsolutePath (j.path)) { why = "is missing"; return {}; } const juce::File file (j.path); const bool own = j.kind == Job::file; const auto say2 = [&] (const char* w) { why = own ? file.getFileName() + " " + w + "." : juce::String (w); return Rec(); };
            if (! file.existsAsFile()) return say2 ("is missing"); std::unique_ptr<juce::AudioFormatReader> rd (formats.createReaderFor (file)); if (rd == nullptr) return say2 ("is not a sound this plugin can read"); if (rd->numChannels < 1 || rd->lengthInSamples < 2 || ! (rd->sampleRate >= 1000 && rd->sampleRate <= 768000)) return say2 ("holds no sound");
            const auto most = std::min (kMaxFrames, (juce::int64) (kMaxSeconds * rd->sampleRate)); const int n = (int) std::min (rd->lengthInSamples, most), ch = std::min (2, (int) rd->numChannels); auto r = std::make_shared<Recording>(); r->name = file.getFileName().toStdString(); r->sr = rd->sampleRate;
            r->L.resize ((size_t) n); if (ch == 2) r->R.resize ((size_t) n); juce::AudioBuffer<float> b (ch, 65536); float top = 0;
            for (int at = 0; at < n; at += 65536) { if (stale (j)) return {}; const int m = std::min (65536, n - at); b.clear(); if (! rd->read (&b, 0, m, at, true, ch == 2)) return say2 ("could not be read to its end"); for (int c = 0; c < ch; ++c) for (int i = 0; i < m; ++i) { float v = b.getSample (c, i); if (! std::isfinite (v)) v = 0; top = std::max (top, std::fabs (v)); (c == 0 ? r->L : r->R)[(size_t) (at + i)] = v; } show (j, 0.2f * (float) at / (float) n); }
            const float g = top > 1 ? 1 / top : 1.0f; for (auto* c : { &r->L, &r->R }) for (auto& v : *c) v = f24 (q24 (v * g)); r->id = hashOf (r->L, r->R, r->sr); if (rd->lengthInSamples > most) note = file.getFileName() + " is long: its first five minutes are used."; return r;
        }

        juce::AudioFormatManager formats; std::map<std::uint64_t, Entry> entries; std::array<Batch, kLayers> batch;
        juce::CriticalSection lock; std::deque<Job> jobs; std::vector<Done> results; std::atomic<int> open { 0 }; std::atomic<bool> quit { false };
        std::array<std::atomic<float>, kLayers> prog; std::array<std::atomic<int>, kLayers> ticket; std::map<std::uint64_t, std::weak_ptr<const Recording>> known;   // known: background thread only
    };
}
