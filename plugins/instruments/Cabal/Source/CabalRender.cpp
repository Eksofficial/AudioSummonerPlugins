// Cabal: the capture's readers, files, and the two threads that make sounds in the background (CabalRender.h).
#include "CabalRender.h"
#include "CabalMarks.h"
#include "CabalSwell.h"
#include "CabalProcessor.h"

namespace cnc
{
    using Str = juce::String;
    Picture pictureOf (const vary::Clip& c) { Picture p {}; const size_t n = c.size(); if (n == 0) return p; for (size_t i = 0; i < p.size(); ++i) { float m = 0; for (size_t k = i * n / p.size(); k < (i + 1) * n / p.size(); ++k) for (const auto& ch : c.ch) m = std::max (m, std::fabs (ch[k])); p[i] = m; } return p; }

    //========================================================================== capture
    void Capture::prepare (double rate)
    {
        if (mem == nullptr) { mem.reset (new std::atomic<std::uint64_t>[2 * (size_t) kSize]()); lev.reset (new std::atomic<float>[(size_t) kLevels]()); }
        if (rate > 0 && rate != sr) { sr = rate; step = std::max<std::int64_t> (1, (std::int64_t) (sr / 10)); clear(); }
    }
    std::vector<Capture::Item> Capture::read() const
    {
        std::vector<Item> o; if (mem == nullptr) return o; const auto h = head.load (std::memory_order_acquire); const auto first = h > kSize ? h - kSize : 0; const auto t0 = start(); o.reserve ((size_t) (h - first)); std::vector<std::uint64_t> at; at.reserve ((size_t) (h - first));
        for (auto i = first; i < h; ++i) { const auto* w = mem.get() + 2 * (size_t) (i & (kSize - 1)); const auto x = w[0].load (std::memory_order_relaxed), y = w[1].load (std::memory_order_relaxed); Item q; q.at = (std::int64_t) (x >> 20); q.type = (int) (x >> 14 & 63); q.data = (int) (x & 0x3fff); q.a = (std::uint32_t) (y >> 32); q.b = (std::uint32_t) y; o.push_back (q); at.push_back (i); }
        std::atomic_thread_fence (std::memory_order_acquire); const auto h2 = head.load (std::memory_order_acquire); const auto good = h2 + 1 > kSize ? h2 + 1 - kSize : 0;      // written over while we were reading
        size_t cut = 0; while (cut < o.size() && at[cut] < good) ++cut; o.erase (o.begin(), o.begin() + (long) cut); o.erase (std::remove_if (o.begin(), o.end(), [t0] (const Item& q) { return q.at < t0; }), o.end()); std::stable_sort (o.begin(), o.end(), [] (const Item& x, const Item& y) { return x.at < y.at; }); return o;
    }
    std::vector<Capture::Take> Capture::takes (const std::vector<Item>& v, double sr)
    {
        std::vector<Take> o; std::array<int, 17 * 128> down {}; int held = 0; const auto gap = (std::int64_t) (2 * sr); for (const auto& q : v)
        {
            if (q.type != 1 && q.type != 2 && q.type != 3 && q.type != 20 && q.type != 21) continue; const bool on = q.type == 1 || q.type == 20; if (on && (o.empty() || (held <= 0 && q.at - o.back().to > gap))) o.push_back ({ q.at, q.at, 0 }); if (o.empty()) continue;
            if (q.type == 1) { ++o.back().notes; auto& d = down[(size_t) (q.data * 128 + (int) (q.a & 127))]; if (d == 0) { d = 1; ++held; } } else if (q.type == 2) { auto& d = down[(size_t) (q.data * 128 + (int) (q.a & 127))]; if (d != 0) { d = 0; --held; } } else if (q.type == 3) { down.fill (0); held = 0; } if (on || held >= 0) o.back().to = std::max (o.back().to, q.at);
        }
        for (auto& t : o) t.to += (std::int64_t) (0.05 * sr); return o;
    }
    vary::Score Capture::score (const std::vector<Item>& v, std::int64_t from, std::int64_t to, double sr, vary::Host& host)
    {
        vary::Score s; for (auto i = v.rbegin(); i != v.rend(); ++i) if (i->at >= from && i->type == 22 && i->data < kNumParams) host[(size_t) i->data] = i->before();      // back to how the dials stood
        std::map<int, Item> set, keys; auto id = [] (const Item& q) { return q.type * 65536 + q.data * 256 + (q.type == 4 || q.type == 7 ? (int) (q.a & 127) : 0); }; auto ev = [&s] (const Item& q, double at) { vary::Score::Ev e; e.at = at; e.type = q.type; if (q.type == 22) { e.a = q.data; e.v = q.value(); } else if (q.type == 23) { e.a = q.data; e.v = q.value(); e.b = (int) std::lround (q.before() * 1000); } else if (q.type < 20) { e.ch = q.data; e.a = (int) q.a; e.b = (int) q.b; } s.ev.push_back (e); };
        for (const auto& q : v) if (q.at < from) { if (q.type >= 4 && q.type <= 7) set[id (q)] = q; else if (q.type == 1) keys[q.data * 128 + (int) q.a] = q; else if (q.type == 2) keys.erase (q.data * 128 + (int) q.a); else if (q.type == 3) keys.clear(); else if (q.type == 23) { auto t = q; if (t.data != 0) { const float ppq = q.before() + (float) ((double) (from - q.at) / sr * q.value() / 60); std::memcpy (&t.b, &ppq, 4); } set[-1] = t; } }
        for (const auto& k : set) ev (k.second, 0); for (const auto& k : keys) ev (k.second, 0); for (const auto& q : v) if (q.at >= from && q.at < to) { if (q.type == 2 && keys.count (q.data * 128 + (int) q.a) == 0) { bool on = false; for (const auto& e : s.ev) on = on || (e.type == 1 && e.ch == q.data && e.a == (int) q.a); if (! on) continue; } ev (q, (double) (q.at - from) / sr); }
        const double len = (double) (to - from) / sr; std::map<int, int> down; for (const auto& e : s.ev) { if (e.type == 1) down[e.ch * 128 + e.a] = 1; else if (e.type == 2) down.erase (e.ch * 128 + e.a); else if (e.type == 3) down.clear(); } for (const auto& d : down) s.ev.push_back ({ len, 2, d.first / 128, d.first % 128, 0 }); s.ev.push_back ({ len, 21 }); s.ev.push_back ({ len, 4, 1, 64, 0 }); s.length = len; s.tail = 12; return s;
    }

    //========================================================================== files
    static juce::File formatFile() { return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("AudioSummoner").getChildFile ("cabal-render.txt"); }
    juce::File Format::place() const { return folder.isNotEmpty() && juce::File::isAbsolutePath (folder) ? juce::File (folder) : juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Cabal").getChildFile ("Renders"); }
    void Format::save() const { const auto f = formatFile(); f.getParentDirectory().createDirectory(); f.replaceWithText (Str (type) + " " + Str (rate) + " " + Str (bits) + " " + Str (channels) + " " + Str ((int) normalise) + "\n" + folder + "\n" + pattern + "\n" + Str ((int) wwise) + " " + Str ((int) fmod) + " " + Str ((int) hitMark) + "\n"); }
    Format Format::saved() { Format o; auto l = juce::StringArray::fromLines (formatFile().loadFileAsString()); auto n = juce::StringArray::fromTokens (l[0], false); if (n.size() < 5) return o; o.type = juce::jlimit (0, 2, n[0].getIntValue()); o.rate = juce::jlimit (0, 3, n[1].getIntValue()); o.bits = juce::jlimit (0, 2, n[2].getIntValue()); o.channels = juce::jlimit (0, 2, n[3].getIntValue()); o.normalise = n[4].getIntValue() != 0; o.folder = l[1]; if (l[2].trim().isNotEmpty()) o.pattern = l[2].trim(); if (const auto q = juce::StringArray::fromTokens (l[3], false); q.size() >= 3) { o.wwise = q[0].getIntValue() != 0; o.fmod = q[1].getIntValue() != 0; o.hitMark = q[2].getIntValue() != 0; } return o; }

    juce::StringArray writeFiles (const std::vector<FileItem>& items, const juce::File& folder, const Format& f, const vary::Flag* stop, Str& why)
    {
        juce::StringArray done; auto undo = [&done] { for (const auto& p : done) juce::File (p).deleteFile(); done.clear(); }; if (items.empty()) { why = "There is nothing to write yet."; return {}; } const bool made = ! folder.isDirectory(); if (! folder.createDirectory()) { why = "The folder could not be made: " + folder.getFullPathName(); return {}; }
        const char* const ext[3] = { ".wav", ".aif", ".flac" }; const Str e = ext[f.type]; auto nameOf = [&] (const FileItem& i, int turn) { Str n = juce::File::createLegalFileName (i.name); if (turn > 1) { const int u = n.lastIndexOfChar ('_'); n = u > 0 ? n.substring (0, u) + "-" + Str (turn) + n.substring (u) : n + "-" + Str (turn); } return folder.getChildFile (n + e); };
        int turn = 1; for (; turn < 1000; ++turn) { bool taken = false; for (const auto& i : items) taken = taken || nameOf (i, turn).exists(); if (! taken) break; } float g = 1; if (f.normalise) { float pk = 0; for (const auto& i : items) for (const auto& c : i.clip->ch) for (float x : c) pk = std::max (pk, std::fabs (x)); if (pk > 1e-5f) g = 0.8912f / pk; }
        for (const auto& i : items)
        {
            const auto to = nameOf (i, turn), part = to.getSiblingFile (to.getFileName() + ".part"); const auto& c = *i.clip; const int n = (int) c.size(); juce::AudioBuffer<float> b (f.channels == 0 ? 1 : (int) c.ch.size(), n); if (f.channels == 0) { b.clear(); for (const auto& k : c.ch) b.addFrom (0, 0, k.data(), n, 1.0f / (float) c.ch.size()); } else for (int k = 0; k < b.getNumChannels(); ++k) b.copyFrom (k, 0, c.ch[(size_t) k].data(), n); b.applyGain (g);
            juce::StringPairArray meta; if (i.loop && f.type == 0) { meta.set ("NumSampleLoops", "1"); meta.set ("Loop0Identifier", "0"); meta.set ("Loop0Type", "0"); meta.set ("Loop0Start", "0"); meta.set ("Loop0End", Str (n - 1)); meta.set ("Loop0Fraction", "0"); meta.set ("Loop0PlayCount", "0"); meta.set ("MidiUnityNote", "60"); }
            if (c.hit >= 0 && f.type == 0 && f.hitMark) { meta.set ("NumCuePoints", "1"); meta.set ("Cue0Identifier", "1"); meta.set ("Cue0Order", Str (c.hit)); meta.set ("Cue0Offset", Str (c.hit)); meta.set ("NumCueLabels", "1"); meta.set ("CueLabel0Identifier", "1"); meta.set ("CueLabel0Text", "Hit"); }
            std::unique_ptr<juce::AudioFormat> af; if (f.type == 0) af = std::make_unique<juce::WavAudioFormat>(); else if (f.type == 1) af = std::make_unique<juce::AiffAudioFormat>(); else af = std::make_unique<juce::FlacAudioFormat>(); bool ok = false; part.deleteFile();
            if (auto os = part.createOutputStream()) { auto* raw = os.release(); std::unique_ptr<juce::AudioFormatWriter> w (af->createWriterFor (raw, c.sr, (unsigned) b.getNumChannels(), f.depth(), meta, 0)); if (w == nullptr) delete raw; else { ok = true; for (int at = 0; at < n && ok; at += 32768) { ok = (stop == nullptr || ! stop->load()) && w->writeFromAudioSampleBuffer (b, at, std::min (32768, n - at)); } ok = ok && w->flush(); w.reset(); } }
            if (ok && stop != nullptr && stop->load()) ok = false; ok = ok && part.moveFileTo (to); if (! ok) { part.deleteFile(); undo(); if (made) folder.deleteFile(); why = stop != nullptr && stop->load() ? "Stopped, nothing was kept." : "This could not be written: " + to.getFullPathName(); return {}; } done.add (to.getFullPathName());
        }
        return done;
    }
    juce::File writeMidi (const vary::Score& s, double bpm, const juce::File& folder, const Str& name)
    {
        if (! folder.createDirectory()) return {}; juce::MidiMessageSequence q; bpm = juce::jlimit (20.0, 400.0, bpm); for (const auto& e : s.ev) if (e.type == 23 && e.v > 20) { bpm = juce::jlimit (20.0, 400.0, (double) e.v); break; } const double k = 960 * bpm / 60; int n = 0;
        for (const auto& e : s.ev) { juce::MidiMessage m; const int c = juce::jlimit (1, 16, e.ch); switch (e.type) { case 1: m = juce::MidiMessage::noteOn (c, e.a, (juce::uint8) juce::jlimit (1, 127, e.b)); ++n; break; case 2: m = juce::MidiMessage::noteOff (c, e.a); break; case 3: m = juce::MidiMessage::allNotesOff (c); break; case 4: m = juce::MidiMessage::controllerEvent (c, e.a & 127, e.b & 127); break; case 5: m = juce::MidiMessage::pitchWheel (c, juce::jlimit (0, 16383, e.a)); break; case 6: m = juce::MidiMessage::channelPressureChange (c, e.a & 127); break; case 7: m = juce::MidiMessage::aftertouchChange (c, e.a & 127, e.b & 127); break; default: continue; } q.addEvent (m, std::round (e.at * k)); }
        if (n == 0) return {}; q.updateMatchedPairs(); juce::MidiMessageSequence t; t.addEvent (juce::MidiMessage::tempoMetaEvent (juce::roundToInt (60000000.0 / bpm)), 0); t.addEvent (juce::MidiMessage::endOfTrack(), std::round (s.length * k)); juce::MidiFile f; f.setTicksPerQuarterNote (960); f.addTrack (t); f.addTrack (q); const auto to = folder.getNonexistentChildFile (juce::File::createLegalFileName (name), ".mid"); auto os = to.createOutputStream(); if (os == nullptr || ! f.writeTo (*os, 1)) { os.reset(); to.deleteFile(); return {}; } return to;
    }
    vary::Score playersScore (const vary::Sound& s, const vary::Score& in, double bpm)
    {
        vary::Score o; o.length = in.length; Players p; const double sr = 48000; p.prepare (sr); Players::Out ev[720]; size_t e = 0; double ppq = 0, now = bpm; bool playing = true; const long n = (long) ((in.length + 0.05) * sr); std::array<int, 17 * 128> down {};
        for (long at = 0; at < n; at += kBlock)
        {
            while (e < in.ev.size() && in.ev[e].at * sr < (double) (at + kBlock)) { const auto& v = in.ev[e++]; if (v.type == 23) { playing = v.a != 0; if (v.v > 0) now = v.v; ppq = v.b * 0.001; } else if (v.type >= 1 && v.type <= 3) p.midiEvent (v.type == 1 && v.b == 0 ? 2 : v.type, v.ch, v.a, v.b, juce::jlimit (0, kBlock - 1, (int) (v.at * sr) - (int) at)); }
            p.setTransport (now, ppq, playing); const int k = p.block (s.st, s.host.data(), kBlock, ev, 720); for (int i = 0; i < k; ++i) { const auto& x = ev[i]; if ((x.type != 1 && x.type != 2) || x.note < 0 || x.note > 127) continue; auto& d = down[(size_t) (juce::jlimit (1, 16, x.ch) * 128 + x.note)]; const double t = (double) (at + x.offset) / sr; if (x.type == 1) { if (d) o.ev.push_back ({ t, 2, x.ch, x.note, 0 }); d = 1; o.ev.push_back ({ t, 1, x.ch, x.note, juce::jlimit (1, 127, juce::roundToInt (x.velocity * 127)) }); } else if (d) { d = 0; o.ev.push_back ({ t, 2, x.ch, x.note, 0 }); } } if (playing) ppq += kBlock * now / (60 * sr);
        }
        for (size_t i = 0; i < down.size(); ++i) if (down[i]) o.ev.push_back ({ o.length, 2, (int) i / 128, (int) i % 128, 0 }); for (auto& x : o.ev) x.at = std::min (x.at, o.length); o.sort(); return o;
    }
    vary::Score playersScore (const vary::Sound& s, const std::vector<int>& held, double seconds, double bpm) { return playersScore (s, vary::Score::notes (held, seconds, 100, 0), bpm); }

    //========================================================================== the two threads
    struct Shop::Worker : juce::Thread
    {
        explicit Worker (Shop& x) : juce::Thread ("Cabal shop"), s (x) {} Shop& s; juce::WaitableEvent more; FlagPtr now;
        void run() override
        {
            std::unique_ptr<vary::Renderer> r; while (! threadShouldExit())
            {
                Job j; bool got = false; { const juce::ScopedLock sl (s.lock); if (! s.jobs.empty()) { j = std::move (s.jobs.front()); s.jobs.pop_front(); now = j.stop; got = true; } }
                if (! got) { if (! more.wait (15000)) r.reset(); continue; }                  // nothing for 15 s: its engine is given back
                if (! j.stop->load()) { try { if (r == nullptr) r = std::make_unique<vary::Renderer>(); r->cancel = j.stop.get(); r->progress = nullptr; j.work (*r); } catch (const std::bad_alloc&) { r.reset(); } if (r != nullptr) { r->cancel = nullptr; r->progress = nullptr; } }
                { const juce::ScopedLock sl (s.lock); now = nullptr; if (! j.stop->load() && j.done) s.ready.push_back (std::move (j.done)); } j = {}; --s.open;
            }
        }
    };
    Shop::Shop (CabalProcessor& q) : p (q) { for (int i = 0, n = juce::SystemStats::getNumCpus() > 2 ? 2 : 1; i < n; ++i) workers.add (new Worker (*this)); }
    Shop::~Shop()
    {
        { const juce::ScopedLock sl (lock); for (auto& j : jobs) j.stop->store (true); jobs.clear(); for (auto* w : workers) { if (w->now) w->now->store (true); w->signalThreadShouldExit(); w->more.signal(); } } for (auto* w : workers) w->stopThread (20000);
    }
    void Shop::add (Job&& j, bool first) { ++open; { const juce::ScopedLock sl (lock); if (first) jobs.push_front (std::move (j)); else jobs.push_back (std::move (j)); } for (auto* w : workers) { if (! w->isThreadRunning()) w->startThread (juce::Thread::Priority::low); w->more.signal(); } }
    bool Shop::idle() const { const juce::ScopedLock sl (lock); return open.load() == 0 && ready.empty(); }
    void Shop::pump()
    {
        std::vector<std::function<void()>> r; { const juce::ScopedLock sl (lock); r.swap (ready); } for (auto& f : r) f();
        if (partner >= 0 && ! haveB && ! wrongWay) { if (! p.presetSound (partner, B, partnerWaits, 1)) wrongWay = true; else if (! partnerWaits) { haveB = true; makeCross(); } }
        const auto* n = next.load(); const auto* s = shownClip.load(); const auto* o = held.load(); kept.erase (std::remove_if (kept.begin(), kept.end(), [=] (const ClipPtr& c) { return c.get() != n && c.get() != s && c.get() != o; }), kept.end());
    }
    Str Shop::name() const { const int i = p.getPresetIndex(); const Str n = i >= 0 && i < p.numPresets() ? p.presetName (i) : Str(); return n.isEmpty() || n == "Plain" ? Str ("Cabal") : n; }
    vary::Setup Shop::setup() const { vary::Setup u; u.sr = format.sr(); u.best = true; u.bpm = p.tempo(); u.mode = format.channels == 2 ? sk::OutMode::surround71 : sk::OutMode::stereo; return u; }

    //========================================================================== the preview
    void Shop::play (ClipPtr c) { if (c != nullptr) kept.push_back (c); next.store (c.get()); fresh.store (true); }
    void Shop::mix (juce::AudioBuffer<float>& buf, double sr)
    {
        if (fresh.exchange (false)) { held.store (a.c); b = a; b.out = true; const vary::Clip* c; do { c = next.load(); shownClip.store (c); } while (next.load() != c); a = {}; a.c = c; } if (a.c == nullptr && b.c == nullptr) return;
        const int n = buf.getNumSamples(), chs = buf.getNumChannels(); for (Head* h : { &a, &b }) { if (h->c == nullptr) continue; const auto& c = *h->c; const double step = c.sr / std::max (1.0, sr); const float fall = (float) (1 / (0.005 * sr)); const size_t len = c.size(); const int cc = (int) c.ch.size();
            for (int i = 0; i < n; ++i) { const auto k = (size_t) h->at; if (k + 1 >= len || h->g <= 0) { h->c = nullptr; break; } const float f = (float) (h->at - (double) k); for (int q = 0; q < std::min (chs, cc); ++q) buf.addSample (q, i, h->g * (c.ch[(size_t) q][k] + f * (c.ch[(size_t) q][k + 1] - c.ch[(size_t) q][k]))); h->at += step; if (h->out) h->g -= fall; } if (h == &a) shownAt.store (h->c != nullptr && len > 0 ? (float) (h->at / (double) len) : 0.0f); }
        if (a.c == nullptr && ! fresh.load()) shownClip.store (nullptr); if (b.c == nullptr) held.store (nullptr);
    }

    //========================================================================== randomise
    static bool sameSound (const vary::Sound& a, const vary::Sound& b) { return a.host == b.host && text::write (a.st, false) == text::write (b.st, false) && a.st.lockGroups == b.st.lockGroups && a.st.lockControl == b.st.lockControl; }
    void Shop::roll (std::uint32_t seed)
    {
        if (rolling) return; const auto now = p.heard(); if (rolls.empty() || ! sameSound (now, rollLast)) { rollFrom = now; rollKnown = false; }      // from the sound you had; from this one after a change, another lock or a click on a roll
        startRoll (seed != 0 ? seed : (std::uint32_t) juce::Random::getSystemRandom().nextInt() | 1u);
    }
    void Shop::startRoll (std::uint32_t seed)
    {
        struct Out { vary::Sound from, s; vary::Clip c; float want; bool known, ok = false; }; auto o = std::make_shared<Out>(); o->from = rollFrom; o->want = rollWant; o->known = rollKnown; const float by = reach; rolling = true; rollStop = flag();
        add ({ rollStop, [o, seed, by] (vary::Renderer& r) { if (! o->known) { vary::Clip c; if (r.render (o->from, vary::trial (o->from), vary::quick(), c)) { const auto v = vary::measure (c); o->want = v.moment > vary::kSilent ? v.moment : -20.0f; } else o->want = -20; } o->ok = vary::rollGood (r, o->from, seed, by, o->s, o->want, &o->c); },
            [this, o] { rolling = false; if (! o->ok) { p.tell ("Nothing usable came out of this roll. Try again, or lock less."); return; } rollWant = o->want; rollKnown = true; auto q = std::make_shared<Roll>(); q->sound = o->s; q->pic = pictureOf (o->c); q->clip = std::make_shared<vary::Clip> (std::move (o->c)); rolls.push_back (q); while (rolls.size() > 6) rolls.pop_front(); rollNow = (int) rolls.size() - 1; p.applySound (q->sound); rollLast = p.heard(); p.tell ("A new roll. Undo brings back what you had."); } }, true);
    }
    void Shop::makeSwell (float seconds)
    {
        if (swelling) return; swelling = true;
        const auto s = std::make_shared<vary::Sound> (p.heard()); const auto was = text::write (s->st, false, s->host.data()); vary::Setup u; u.sr = 48000; u.bpm = p.tempo();
        const auto o = std::make_shared<swell::Made>(); const auto flac = std::make_shared<Store::Block>(); const auto fl = flag();
        add ({ fl, [s, o, flac, u, seconds] (vary::Renderer& r) { *o = swell::make (r, *s, seconds, u, Store::idOf); if (o->ok) *flac = Store::packed (*o->rec); },
               [this, o, flac, fl, was]
               {
                   swelling = false; if (fl->load()) return; if (! o->ok) { p.tell (o->why); return; }
                   const auto now = p.heard(); if (text::write (now.st, false, now.host.data()) != was) { p.tell ("The sound changed while the swell was being made. Make it again."); return; }
                   p.applySwell (o->sound, o->rec, *flac); p.tell ("The swell is made: the hit now comes " + Str (o->hitAt, 2) + " s after the key. Undo takes it out.");
               } }, true);
    }
    void Shop::useRoll (int i) { if (! juce::isPositiveAndBelow (i, (int) rolls.size())) return; rollNow = i; auto s = rolls[(size_t) i]->sound; const auto now = p.heard(); s.st.lockGroups = now.st.lockGroups; s.st.lockControl = now.st.lockControl; p.applySound (s); rollLast = {}; p.tell ("Roll " + Str (i + 1) + ". The next one starts from here."); }

    //========================================================================== cross
    void Shop::setPartner (int preset) { partner = preset; haveB = wrongWay = partnerWaits = false; if (crossStop) crossStop->store (true); crossing = false; for (auto& c : child) c = {}; }
    void Shop::makeCross()
    {
        if (! haveB || crossing) return; struct Out { vary::Sound a, b; std::array<Child, 4> c; }; auto o = std::make_shared<Out>(); o->a = p.heard(); o->b = B; const auto pk = pick; const float by = fromA; const auto seed = (std::uint32_t) juce::Random::getSystemRandom().nextInt() | 1u; crossing = true; crossStop = flag();
        add ({ crossStop, [o, pk, by, seed] (vary::Renderer& r)
        {
            vary::Clip c; float want = -20; if (r.render (o->a, vary::trial (o->a), vary::quick(), c)) if (const auto v = vary::measure (c); v.moment > vary::kSilent) want = v.moment;
            for (int k = 0; k < 4; ++k) { auto& q = o->c[(size_t) k]; q.state = 3; for (int t = 0; t < 8 && ! r.stopped(); ++t) { q.sound = vary::cross (o->a, o->b, pk, by, vary::seedOf (seed, t), k); vary::Clip x; if (! vary::fit (r, q.sound, want, &x)) continue; q.pic = pictureOf (x); q.clip = std::make_shared<vary::Clip> (std::move (x)); q.state = 2; break; } }
        }, [this, o, f = crossStop] { if (f != crossStop || f->load()) return; crossing = false; child = o->c; childNow = 0; for (int i = 3; i >= 0; --i) if (child[(size_t) i].state == 2) childNow = i; if (child[(size_t) childNow].clip) play (child[(size_t) childNow].clip); } }, true);
    }
    void Shop::useChild() { const auto& c = child[(size_t) childNow]; if (c.state != 2) return; auto s = c.sound; const auto now = p.heard(); s.st.lockGroups = now.st.lockGroups; s.st.lockControl = now.st.lockControl; silence(); p.applySound (s); p.tell ("Number " + Str (childNow + 1) + " is loaded. Undo brings back what you had."); }

    //========================================================================== similar
    static juce::CriticalSection& cacheLock() { static juce::CriticalSection l; return l; } static std::map<std::uint64_t, vary::Features>& cache() { static std::map<std::uint64_t, vary::Features> m; return m; }      // shared by every Cabal in the host
    static std::uint64_t keyFor (const vary::Sound& s) { const auto t = text::write (s.st, false, s.host.data()); std::uint64_t h = 1469598103934665603ull; for (char c : t) { h ^= (unsigned char) c; h *= 1099511628211ull; } return h; }
    // What was heard is kept on disk, so a session does not start over: a head (what wrote it) and then key and features, one after the other. Another version of Cabal listens again.
    static_assert (std::is_trivially_copyable_v<vary::Features>);
    static juce::File heardFile() { return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("AudioSummoner").getChildFile ("cabal-heard.bin"); }
    static std::uint64_t heardHead()
    {
       #ifdef SK_PLUGIN_VERSION
        const std::string v = SK_PLUGIN_VERSION;
       #else
        const std::string v = "test";
       #endif
        std::uint64_t h = 1469598103934665603ull; for (char c : v + "/1/" + std::to_string (sizeof (vary::Features))) { h ^= (unsigned char) c; h *= 1099511628211ull; } return h;
    }
    static constexpr size_t kHeardRow = sizeof (std::uint64_t) + sizeof (vary::Features), kHeardMost = 4000;
    static void readHeard()
    {
        static bool once = false; const juce::ScopedLock sl (cacheLock()); if (once) return; once = true; juce::MemoryBlock m; const auto f = heardFile(); if (f.getSize() < 8 || f.getSize() > (juce::int64) (8 + kHeardRow * kHeardMost) || ! f.loadFileAsData (m) || (m.getSize() - 8) % kHeardRow != 0) return;
        const auto* d = static_cast<const char*> (m.getData()); std::uint64_t head = 0; std::memcpy (&head, d, 8); if (head != heardHead()) return;
        for (size_t at = 8; at + kHeardRow <= m.getSize(); at += kHeardRow) { std::uint64_t key; vary::Features x; std::memcpy (&key, d + at, 8); std::memcpy (&x, d + at + 8, sizeof x); if (std::isfinite (vary::alike (x, x))) cache().emplace (key, x); }
    }
    static void writeHeard()
    {
        juce::MemoryBlock m; { const juce::ScopedLock sl (cacheLock()); const auto head = heardHead(); m.append (&head, 8); size_t n = 0; for (const auto& [key, x] : cache()) { if (n++ >= kHeardMost) break; m.append (&key, 8); m.append (&x, sizeof x); } }
        const auto f = heardFile(); if (f.getParentDirectory().createDirectory().wasOk()) f.replaceWithData (m.getData(), m.getSize());
    }
    void Shop::lookForSimilar()
    {
        readHeard(); const int n = p.numPresets(); if (keysFor != p.presetsVersion() * 4096 + n) { keysFor = p.presetsVersion() * 4096 + n; keyOf.assign ((size_t) n, 0); likeAt = likeOut = likeGot = 0; ++likeTurn; like.clear(); soundWaits = false; } if (likeStop == nullptr) likeStop = flag();
        const auto t = juce::Time::getMillisecondCounter(); if (! mineBusy && t - mineAt > 1000) { mineAt = t; auto s = p.heard(); const auto x = text::write (s.st, false, s.host.data()); if (x != mineText) { mineText = x; mineBusy = true; auto o = std::make_shared<std::pair<vary::Sound, vary::Features>> (std::move (s), vary::Features {}); add ({ likeStop, [o] (vary::Renderer& r) { vary::Clip c; if (r.render (o->first, vary::trial (o->first), vary::quick(), c)) o->second = vary::features (std::move (c), o->first); }, [this, o] { mineBusy = false; mine = o->second; for (auto& l : like) { const juce::ScopedLock sl (cacheLock()); l.alike = vary::alike (mine, cache()[keyOf[(size_t) l.preset]]); } std::stable_sort (like.begin(), like.end(), [] (const Like& a, const Like& b) { return a.alike > b.alike; }); } }, true); } }
        likeDone = n > 0 ? (float) likeGot / (float) n : 1.0f; if (likeGot >= n && likeNew) { likeNew = false; writeHeard(); }
        for (int go = 0; go < 6 && likeOut < workers.size() && likeAt < n && ! mineBusy; ++go)      // one for each thread; those already known take no thread
        {
            if (! p.presetSound (likeAt, waitingSound, soundWaits)) { ++likeAt; ++likeGot; continue; } if (soundWaits) return; const int at = likeAt++, turn = likeTurn; const auto key = keyFor (waitingSound); keyOf[(size_t) at] = key; bool known; { const juce::ScopedLock sl (cacheLock()); known = cache().count (key) > 0; } auto o = std::make_shared<vary::Sound> (waitingSound); ++likeOut;
            auto done = [this, at, turn, key, o] { if (turn != likeTurn) return; --likeOut; ++likeGot; Like l; l.preset = at; for (int q = 0; q < kLayers; ++q) l.layer[(size_t) q] = o->engine (q); { const juce::ScopedLock sl (cacheLock()); l.alike = vary::alike (mine, cache()[key]); } like.insert (std::upper_bound (like.begin(), like.end(), l, [] (const Like& x, const Like& y) { return x.alike > y.alike || (x.alike == y.alike && x.preset < y.preset); }), l); };
            if (known) done(); else { likeNew = true; add ({ likeStop, [o, key] (vary::Renderer& r) { vary::Clip c; vary::Features f; if (r.render (*o, vary::trial (*o), vary::quick(), c)) f = vary::features (std::move (c), *o); if (r.stopped()) return; const juce::ScopedLock sl (cacheLock()); cache()[key] = f; }, done }); }
        }
    }

    //========================================================================== variation sets
    void Shop::stopSet() { if (setStop) setStop->store (true); setStop = nullptr; for (auto& s : slot) if (s.state == 1) s.state = 0; setLeft = 0; }
    void Shop::makeSet()
    {
        stopSet(); silence(); const auto s = std::make_shared<vary::Sound> (p.heard()); setFrom = s; const auto& v = s->st.vary; const double run = s->st.flight.on && s->st.flight.n > 0 ? flightRunSeconds (s->st.flight) : 0.0, each = std::max ((double) (s->st.gesture.on ? s->st.gesture.seconds : v.hold), run) + 1.0; setCount = juce::jlimit (1, 64, juce::jmin ((int) v.count, juce::jmax (4, (int) (1200 / each)))); if (setCount < v.count) p.tell ("Only " + Str (setCount) + ": sounds this long would need too much memory.");
        plan = {}; plan.seed = v.seed; plan.reach_ = v.reach * 0.01f; plan.hold = v.hold; plan.note = v.note; plan.holdDelays = v.hitFrame; plan.extra = { v.time, v.pitch, v.gesture }; plan.setup = setup();
        if (format.hitMark) plan.setup.hitAt = marks::hitSeconds ([&s] (int c) { return s->get (c); }, s->st, p.tempo()); setText = text::write (s->st, false, s->host.data()); setOld = false; setBegan = juce::Time::getMillisecondCounterHiRes(); setTook = 0; setStop = flag(); setLeft = setCount; for (int i = 0; i < 64; ++i) { slot[(size_t) i] = {}; slot[(size_t) i].state = i < setCount ? 1 : 0; }
        auto o = std::make_shared<vary::SetPlan> (plan); add ({ setStop, [o, s] (vary::Renderer& r) { vary::aim (r, *s, *o); }, [this, o, f = setStop] { if (f != setStop) return; plan = *o; for (int i = 0; i < setCount; ++i) addSlot (i, false); } });      // stopped, or a newer set, while this waited its turn: nothing to do
    }
    void Shop::addSlot (int i, bool first)
    {
        struct Out { vary::Clip c; vary::Sound s; Picture pic {}; bool ok = false; }; auto o = std::make_shared<Out>(); const auto from = setFrom; const auto pl = plan; const int turn = p.state().vary.turn[(size_t) i]; slot[(size_t) i].state = 1;
        add ({ setStop, [o, from, pl, i, turn] (vary::Renderer& r) { o->ok = vary::vary (r, *from, pl, i, turn, o->c, &o->s); o->pic = pictureOf (o->c); }, [this, o, i, first, f = setStop] { if (f != setStop) return; auto& s = slot[(size_t) i]; s.state = o->ok ? 2 : 3; if (o->ok) { s.pic = o->pic; s.sound = std::move (o->s); s.clip = std::make_shared<vary::Clip> (std::move (o->c)); if (first) play (s.clip); } if (--setLeft <= 0) { setLeft = 0; if (setTook == 0) setTook = 0.001 * (juce::Time::getMillisecondCounterHiRes() - setBegan); } } }, first);
    }
    void Shop::again (int i) { if (! juce::isPositiveAndBelow (i, setCount) || setFrom == nullptr || slot[(size_t) i].state == 1) return; if (setStop == nullptr) setStop = flag(); p.edit ([i] (State& s) { ++s.vary.turn[(size_t) i]; }); ++setLeft; addSlot (i, true); }
    bool Shop::setIsOld() { if (setFrom == nullptr) return false; static constexpr int every = 700; const auto t = (int) (juce::Time::getMillisecondCounter() / every); if (t != setGen) { setGen = t; const auto s = p.heard(); const auto& v = s.st.vary; setOld = text::write (s.st, false, s.host.data()) != setText || v.seed != plan.seed || v.reach * 0.01f != plan.reach_ || v.hold != plan.hold || v.hitFrame != plan.holdDelays || v.note != plan.note || v.time != plan.extra.time || v.pitch != plan.extra.pitch || v.gesture != plan.extra.gesture || format.sr() != plan.setup.sr || s.st.lockGroups != setFrom->st.lockGroups || s.st.lockControl != setFrom->st.lockControl; } return setOld; }
    std::vector<FileItem> Shop::setFiles (bool chosenOnly, const Str& pattern) const { std::vector<FileItem> o; bool any = false; for (const auto& s : slot) any = any || s.chosen; int k = 0; const Str n = name(); for (int i = 0; i < setCount; ++i) { const auto& s = slot[(size_t) i]; if (s.state != 2 || s.clip == nullptr || (chosenOnly && any && ! s.chosen)) continue; ++k; o.push_back ({ pattern.isNotEmpty() ? fileName (pattern, eventName (n), k) : n + "_" + Str (i + 1).paddedLeft ('0', 2), s.clip }); } return o; }
    void Shop::useSlot (int i) { if (! juce::isPositiveAndBelow (i, setCount) || slot[(size_t) i].state != 2) return; auto s = slot[(size_t) i].sound; silence(); p.applySound (s); p.tell ("Variation " + Str (i + 1) + " is the sound now. Undo brings back what you had."); }

    //========================================================================== renders
    void Shop::stop (Bounce& b) { if (b.stop) b.stop->store (true); b.stop = nullptr; if (b.working) b.note = "Stopped."; b.working = false; }
    void Shop::bounceInto (Bounce& b, vary::Sound s, vary::Score sc, bool stems, std::function<void (vary::Clip&, Str&, bool&)> after, Str base)
    {
        stop (b); b.files.clear(); b.pics.clear(); b.note = {}; b.working = true; b.stop = flag(); b.progress = std::make_shared<std::atomic<float>> (0.0f); auto pr = b.progress; auto fl = b.stop; const auto u = setup(); struct Out { std::vector<FileItem> f; std::vector<Picture> pics; Str note; }; auto o = std::make_shared<Out>(); auto* to = &b;
        add ({ fl, [=] (vary::Renderer& r)
        {
            std::vector<int> layers; bool solo = false; for (int l = 0; l < kLayers; ++l) solo = solo || (s.used (l) && s.get (layerP (l, lSolo)) > 0.5f); for (int l = 0; l < kLayers; ++l) if (s.used (l) && s.get (layerP (l, lMute)) < 0.5f && (! solo || s.get (layerP (l, lSolo)) > 0.5f)) layers.push_back (l); if (! stems) layers = { -1 };
            std::vector<std::shared_ptr<vary::Clip>> c; size_t longest = 0; int k = 0; std::atomic<float> part { 0 }; r.progress = stems ? &part : pr.get();
            for (int l : layers) { auto q = s; auto sc2 = sc; auto only = [l] (vary::Sound& x) { if (l < 0) return; for (int i = 0; i < kLayers; ++i) { x.host[(size_t) layerP (i, lSolo)] = 0; x.host[(size_t) layerP (i, lMute)] = i == l ? 0.0f : 1.0f; } }; only (q); if (l >= 0) sc2.ev.erase (std::remove_if (sc2.ev.begin(), sc2.ev.end(), [] (const vary::Score::Ev& e) { return e.type == 22 && e.a < pFilters && (e.a % kLayerP == lMute || e.a % kLayerP == lSolo); }), sc2.ev.end()); auto x = std::make_shared<vary::Clip>(); if (! r.render (q, sc2, u, *x)) { if (! r.stopped()) o->note = "This sound could not be rendered."; return; } bool loop = false; if (after) after (*x, o->note, loop); longest = std::max (longest, x->size()); c.push_back (x); o->f.push_back ({ l < 0 ? base : base + "_" + Str (l + 1) + " " + names::engine[s.engine (l)], x, loop }); pr->store ((float) ++k / (float) layers.size()); }
            for (auto& x : c) { for (auto& h : x->ch) h.resize (longest, 0.0f); o->pics.push_back (pictureOf (*x)); }
        }, [this, o, to] { to->working = false; to->files = o->f; to->pics = o->pics; to->note = o->note; if (to == &bounce && o->f.size() == 1) play (o->f[0].clip); if (to == &pass) p.tell (o->f.empty() ? o->note : Str ("The flight is ready. Drag it out, or click its waveform to hear it.")); } }, true);
    }
    void Shop::renderInto (const Order& o, Bounce& to)
    {
        auto s = p.heard(); const double bpm = p.tempo(); const Str n = name(); vary::Score sc; const auto go = [] (vary::Score& q, double b) { q.ev.push_back ({ 0, 23, 1, 1, 0, (float) b }); std::rotate (q.ev.begin(), q.ev.end() - 1, q.ev.end()); };
        if (o.kind == loop)
        {
            const bool turning = s.st.gesture.on; float a = 0; for (int l = 0; l < kLayers; ++l) if (s.used (l)) a = std::max (a, s.get (layerP (l, lA)) + s.get (layerS (l, sDelay)) + s.get (layerS (l, sHold))); double len = o.inTime ? o.bars * 240.0 / std::max (20.0, bpm) : o.hold, lead = std::max (0.25, std::min (8.0, 1.5 * a)); const double turn = juce::jmax (0.05f, s.st.gesture.seconds); if (o.inTime) lead = std::ceil (lead / (240 / bpm)) * 240 / bpm;
            if (turning) { s.st.gesture.ends = 1; len = std::max (1.0, std::round (o.hold / turn)) * turn; lead = turn * std::ceil (lead / turn); } const double cross = std::min (0.25, 0.25 * len), all = lead + len + cross + 0.1; if (turning) { sc.ev = { { 0, 20 }, { all, 21 } }; sc.length = all; } else sc = vary::Score::notes (o.keys, all, o.velocity); sc.tail = 0; if (o.inTime) go (sc, bpm); const bool find = ! turning && ! o.inTime;
            bounceInto (to, s, sc, false, [=] (vary::Clip& c, Str& why, bool& isLoop) { const auto head = vary::measure (c, (size_t) (lead * c.sr), (size_t) ((lead + 0.2 * len) * c.sr)), foot = vary::measure (c, (size_t) ((lead + 0.8 * len) * c.sr), (size_t) ((lead + len) * c.sr)); isLoop = vary::cutLoop (c, lead, len, cross, find); if (head.moment - foot.moment > 6) why = "This sound dies away while it is held, so the loop will be heard to pump."; }, n + " loop"); return;
        }
        const bool fly = s.st.flight.on && s.st.flight.n > 0; if (o.kind == gesture || (o.kind == stems && (s.st.gesture.on || fly))) sc = vary::Score::play (s.st, o.tail); else sc = vary::Score::notes (o.kind == note ? std::vector<int> { o.keys.empty() ? 60 : o.keys[0] } : o.keys, o.hold, o.velocity, o.tail); if (o.kind == gesture && ! s.st.gesture.on && ! fly) s.st.gesture.on = true;
        const bool whole = o.kind == stems || (o.kind == gesture && s.st.gesture.exact); bounceInto (to, s, sc, o.kind == stems, [whole] (vary::Clip& c, Str&, bool&) { if (! whole) { vary::trim (c); vary::fades (c, 0.0005, 0.01); } }, o.kind == note ? n + " " + juce::MidiMessage::getMidiNoteName (o.keys.empty() ? 60 : o.keys[0], true, true, 3) : o.kind == chord ? n + " chord" : &to == &pass ? n + " flight" : n);
    }
    // The flight page's own render: the flight with its hit, kept until the next one. passIsNew(): it is there, and nothing it was made of has changed since
    std::string Shop::passKey() const { const auto s = p.heard(); const auto u = setup(); return text::write (s.st, false, s.host.data()) + "|" + std::to_string (u.sr) + " " + std::to_string ((int) u.mode) + " " + std::to_string (u.bpm); }
    void Shop::renderPass() { passText = passNow = passKey(); Order o; o.kind = gesture; renderInto (o, pass); }
    bool Shop::passIsNew() { if (pass.working || pass.files.empty()) return false; const auto t = (int) (juce::Time::getMillisecondCounter() / 300); if (t != passGen) { passGen = t; passNow = passKey(); } return passNow == passText; }
    void Shop::renderAll() { allText = allNow = passKey(); Order o; o.kind = gesture; renderInto (o, all); }
    bool Shop::allIsNew() { const auto t = (int) (juce::Time::getMillisecondCounter() / 300); if (t != allGen) { allGen = t; allNow = passKey(); } return allNow == allText; }
    Str Shop::eventName (const Str& n) { Str o; for (auto c : n.toLowerCase()) { if (juce::CharacterFunctions::isLetterOrDigit (c)) o += Str::charToString (c); else if (! o.endsWithChar ('_') && o.isNotEmpty()) o += "_"; } o = o.trimCharactersAtEnd ("_"); return o.isEmpty() ? Str ("cabal") : o; }
    Str Shop::fileName (const Str& pattern, const Str& event, int take)
    {
        Str s = pattern.trim().isEmpty() ? Str ("{event}_{take:00}") : pattern.trim(); bool numbered = false;
        for (int digits = 0; digits <= 6; ++digits) { const Str word = digits == 0 ? Str ("{take}") : "{take:" + Str::repeatedString ("0", digits) + "}"; if (s.contains (word)) { numbered = true; s = s.replace (word, Str (take).paddedLeft ('0', digits)); } }
        s = s.replace ("{event}", event.substring (0, 80));      // a file name is cut at 128 characters: the number must not be what goes
        if (! numbered) s << "_" << Str (take).paddedLeft ('0', 2);        // every file of a set needs a name of its own
        return juce::File::createLegalFileName (s);
    }
    void Shop::renderTaken (std::int64_t from, std::int64_t to, bool asStems)
    {
        const auto items = p.capture.read(); auto s = p.heard(); const double sr = p.capture.rate(); auto sc = Capture::score (items, from, to, sr, s.host); const auto h = p.soundsBetween (from, to); if (! h.empty()) { s.st = h[0].second.st; s.lib = h[0].second.lib; } for (size_t i = 1; i < h.size(); ++i) { sc.states.push_back (std::make_shared<vary::Sound> (h[i].second)); sc.ev.push_back ({ (double) (h[i].first - from) / sr, 24, 1, (int) i - 1 }); } sc.sort(); bounceInto (taken, s, sc, asStems, [asStems] (vary::Clip& c, Str&, bool&) { if (! asStems) vary::fades (c, 0, 0.01); }, name() + " take");
    }
    std::vector<int> Shop::lastKeys() const { std::vector<int> best, now; std::int64_t at = 0; for (const auto& q : p.capture.read()) { if (q.type == 1) { if (now.empty() || q.at - at > (std::int64_t) (4 * p.capture.rate())) { if (now.empty()) best.clear(); } at = q.at; now.push_back ((int) q.a); if (now.size() >= best.size()) best = now; } else if (q.type == 2) now.erase (std::remove (now.begin(), now.end(), (int) q.a), now.end()); else if (q.type == 3) now.clear(); } std::sort (best.begin(), best.end()); best.erase (std::unique (best.begin(), best.end()), best.end()); if (best.size() > 10) best.resize (10); return best.empty() ? std::vector<int> { 60, 64, 67 } : best; }
    void Shop::saveFiles (std::vector<FileItem> f, juce::File folder, Format fmt, std::function<void (juce::StringArray, Str)> done) { auto o = std::make_shared<std::pair<juce::StringArray, Str>>(); auto fl = flag(); add ({ fl, [=] (vary::Renderer&) { o->first = writeFiles (f, folder, fmt, fl.get(), o->second); }, [o, done] { if (done) done (o->first, o->second); } }, true); }
}
