// Cabal: saving, sounds, undo, presets and MIDI learn. Needs JUCE (no window is opened): this file includes CabalProcessor.cpp, so it is linked with
// JUCE's module objects only. Presets and sound files go to a new temporary folder. About half a minute.
#include <cstdlib>
#include <new>
#define createPluginFilter cabalFilterForTest
#define CNC_IMPACT_AT_START 0      // these are the Workshop's checks
#include "../Source/CabalProcessor.cpp"
#include "../Source/CabalRender.cpp"
#include <thread>

static thread_local bool watched = false; static std::atomic<int> allocations { 0 };
void* operator new (std::size_t n) { if (watched) ++allocations; if (void* p = std::malloc (n > 0 ? n : 1)) return p; throw std::bad_alloc(); }
void* operator new (std::size_t n, const std::nothrow_t&) noexcept { if (watched) ++allocations; return std::malloc (n > 0 ? n : 1); }
void operator delete (void* p, const std::nothrow_t&) noexcept { std::free (p); }
void operator delete (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }
namespace cnc::ui { juce::AudioProcessorEditor* makeWindow (CabalProcessor&) { return nullptr; } }

using P = CabalProcessor; static int bad = 0;
static void check (bool ok, const char* what) { std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", what); if (! ok) ++bad; }
static void pump (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }
template <class F> static bool until (F&& f, int ms = 15000) { for (int t = 0; t < ms; t += 10) { if (f()) return true; pump (10); } return f(); }

struct Rnd { std::uint32_t s; float u() { s = s * 1664525u + 1013904223u; return (float) (s >> 8) / 16777216.0f; } int i (int n) { return std::min (n - 1, (int) (u() * (float) n)); } bool p (float x) { return u() < x; } float f (float lo, float hi) { return lo + (hi - lo) * u(); }
    float wild (float lo, float hi) { return p (0.02f) ? (p (0.3f) ? std::nanf ("") : f (-1e9f, 1e9f)) : f (lo, hi); } };
template <int N> static void rndCurve (Rnd& r, Curve<N>& c) { c.n = r.i (N + 1); for (int i = 0; i < c.n; ++i) c.p[(size_t) i] = { r.wild (0, 1), r.wild (0, 1), r.wild (-1, 1) }; }
static void rndWords (Rnd& r, char* a, int n) { const int m = r.i (n); static const char* const bits[] = { "a", "Z", " ", ",", ";", "=", "%", "\xc3\xa9", "\xe2\x82\xac", "\xf0\x9f\x8e\xb5", "\xff", "\"", "<" }; int k = 0; while (k < m) for (const char* c = bits[r.i (13)]; *c != 0 && k < m; ++c) a[k++] = *c; }
static void rndState (Rnd& r, State& s, float full)
{
    auto on = [&] { return r.p (full); };
    for (int c = kNumParams; c < kNumControls; ++c) if (on()) s.set (c, r.wild (control (c).lo, control (c).hi)); for (auto& t : s.tie) if (on()) t = { (std::int8_t) (r.i (12) - 2), (std::int8_t) r.i (9), (std::int8_t) r.i (8) };
    for (auto& w : s.row) if (on()) { w.source = (std::int16_t) r.i (kSources + 3); w.via = (std::int16_t) r.i (kSources); w.dest = (std::int16_t) (r.i (kNumControls + 20) - 1); w.on = r.p (0.5f); w.both = r.p (0.5f); w.rise = r.wild (0, 10); w.fall = r.f (0, 10); w.viaDepth = r.f (0, 100); w.low = r.f (-100, 100); w.high = r.f (-100, 100); w.offset = r.f (-100, 100); w.bend = r.wild (-1, 1); w.drawn = r.p (0.5f); w.shared = r.p (0.5f); w.engine = (std::int8_t) (r.i (14) - 1); rndCurve (r, w.curve); rndCurve (r, w.viaCurve); }
    for (auto& c : s.env) if (on()) rndCurve (r, c); for (auto& c : s.lfo) if (on()) rndCurve (r, c); for (auto& c : s.mpeCurve) if (on()) rndCurve (r, c); for (auto& q : s.seq) for (auto& e : q) if (on()) e = { r.wild (-1, 1), r.f (0, 100), r.f (0, 100), r.p (0.5f) };
    for (auto& p : s.pattern) if (on()) { for (auto& a : p.step) if (on()) a = { (std::int8_t) (r.i (129) - 1), (std::int8_t) (r.i (12) - 6), (std::int8_t) r.i (10), (std::uint8_t) r.i (256), (std::uint8_t) r.i (101), (std::uint8_t) r.i (201), r.p (0.5f), r.p (0.5f) }; for (auto& n : p.laneLen) n = (std::uint8_t) r.i (80); p.locks = (std::uint8_t) r.i (256); }
    if (on()) { for (auto& c : s.chain) c = (std::int8_t) r.i (9); s.chainLen = r.i (18); s.nPath = r.i (18); for (auto& p : s.path) p = { r.f (-1, 1), r.wild (-1, 1), r.f (-1, 1) }; }
    if (on()) { for (int i = 9; i > 0; --i) std::swap (s.fxOrder[(size_t) i], s.fxOrder[(size_t) r.i (i + 1)]); if (r.p (0.1f)) s.fxOrder[3] = s.fxOrder[4]; s.fxSendAt = { (std::uint8_t) r.i (12), (std::uint8_t) r.i (11) }; s.fxReturnAt = { (std::uint8_t) r.i (11), (std::uint8_t) r.i (11) }; s.fxSolo = (std::int8_t) (r.i (12) - 1); s.fxBypass = r.p (0.5f); s.nStutter = r.i (66); for (auto& b : s.stutter) b = { (std::int8_t) r.i (6), (std::int16_t) r.i (5000), (std::int16_t) r.i (100), (std::int8_t) r.i (100) }; }
    if (on()) { for (auto& c : s.customChord) for (auto& v : c) v = (std::int8_t) (r.i (100) - 50); for (auto& t : s.tuning) t = r.p (0.5f) ? (double) r.f (-100, 100) : r.f (-1200, 1200) / 7.0; s.tuningNotes = r.i (130); s.tuned = true; }
    for (size_t l = 0; l < kLayers; ++l) if (on())
    {
        s.sound[l] = (std::uint64_t) r.s << 32 | r.s; s.nZones[l] = r.i (66); for (auto& z : s.zone[l]) z = { (std::uint64_t) r.s * 77, (std::uint8_t) r.i (140), (std::uint8_t) r.i (128), (std::uint8_t) r.i (128), (std::uint8_t) r.i (128), (std::uint8_t) r.i (128), (std::uint8_t) r.i (4) };
        rndCurve (r, s.layerCurve[l]); for (auto& c : s.opEnv[l]) rndCurve (r, c); for (auto& f : s.drawn[l]) if (on()) for (auto& v : f) v = r.wild (-1, 1); s.nSlices[l] = r.i (66); for (auto& v : s.slice[l]) v = r.wild (0, 1);
    }
    for (auto& e : s.learn) if (on()) e = { (std::int16_t) (r.i (140) - 5), (std::int16_t) r.i (18), (std::int16_t) (r.i (kNumControls) - 1), r.f (0, 1), r.f (0, 1) };
    for (auto& n : s.macroName) if (on()) rndWords (r, n.data(), 16); if (on()) { rndWords (r, s.tags.data(), 96); rndWords (r, s.author.data(), 48); s.presetType = (std::int8_t) (r.i (16) - 1); s.lockGroups = r.s; s.vary.seed = r.s; s.vary.reach = r.wild (0, 100); s.vary.count = (std::int16_t) r.i (90); for (auto& q : s.vary.turn) q = (std::uint8_t) r.i (5); for (auto& w : s.lockControl) w = r.s * 13 & r.s; }
    if (on()) { auto& g = s.gesture; g.on = r.p (0.5f); g.keys = r.p (0.5f); g.follow = r.p (0.5f); g.exact = r.p (0.5f); g.ends = (std::int8_t) r.i (4); g.note = (std::int8_t) r.i (128); g.seconds = r.wild (0, 70); g.pitchRange = r.f (0, 60); rndCurve (r, g.pitch); rndCurve (r, g.level); for (auto& c : g.lane) rndCurve (r, c); }
}
static bool sameState (const State& a, const State& b) { for (size_t i = 0; i < 128; ++i) if (std::abs (a.tuning[i] - b.tuning[i]) > 1.0e-9) return false; return a.soft == b.soft && a.sound == b.sound && a.slice == b.slice && a.drawn == b.drawn && a.lockControl == b.lockControl && a.vary.seed == b.vary.seed && a.vary.turn == b.vary.turn && a.vary.reach == b.vary.reach && a.macroName == b.macroName && a.tags == b.tags && a.nZones == b.nZones && a.fxOrder == b.fxOrder && std::memcmp (&a.pattern, &b.pattern, sizeof a.pattern) == 0 && std::memcmp (&a.lfo, &b.lfo, sizeof a.lfo) == 0 && std::memcmp (&a.gesture.lane, &b.gesture.lane, sizeof a.gesture.lane) == 0; }

#if defined (__SANITIZE_ADDRESS__)
static constexpr int kMany = 800, kDamaged = 2000;      // about five times slower there
#else
static constexpr int kMany = 2000, kDamaged = 5000;
#endif
static void textTests()
{
    auto s = std::make_unique<State>(), t = std::make_unique<State>(), c = std::make_unique<State>(); Rnd r { 5 }; int wrong = 0, differs = 0; size_t most = 0; std::vector<std::string> some;
    std::vector<float> host ((size_t) kNumParams), host2 (host);
    for (int k = 0; k < kMany; ++k)
    {
        *s = State(); rndState (r, *s, k % 20 == 0 ? 1.0f : k % 4 == 0 ? 0.3f : 0.03f); for (int i = 0; i < kNumParams; ++i) host[(size_t) i] = r.p (0.1f) ? r.wild (control (i).lo, control (i).hi) : control (i).def; const auto a = text::write (*s, true, host.data()); most = std::max (most, a.size());
        if (! text::read (a, *t, host2.data()) || text::write (*t, true, host2.data()) != a) ++wrong; *c = *s; text::clean (*c); if (! sameState (*c, *t)) { if (differs++ == 0) std::printf ("      first: soft %d tuning %d sound %d slice %d drawn %d lock %d names %d %d zones %d fx %d arp %d lfo %d\n", c->soft == t->soft, c->tuning == t->tuning, c->sound == t->sound, c->slice == t->slice, c->drawn == t->drawn, c->lockControl == t->lockControl, c->macroName == t->macroName, c->tags == t->tags, c->nZones == t->nZones, c->fxOrder == t->fxOrder, std::memcmp (&c->pattern, &t->pattern, sizeof c->pattern) == 0, std::memcmp (&c->lfo, &t->lfo, sizeof c->lfo) == 0); } if (k % 20 < 5) some.push_back (a);
    }
    std::printf ("      %d random states, %d damaged texts\n", kMany, kDamaged); std::printf ("      longest text %d bytes, a default state %d\n", (int) most, (int) text::write (State()).size()); check (wrong == 0, "random states: save, load, save gives the same text"); check (differs == 0, "random states: every value comes back exactly (tuning within a billionth of a cent)");
    int odd = 0; const char* const junk[] = { "nan", "inf", "-1e999", "1e999999999999", "99999999999999999999999", ";", ",", "=", "-", "%", "%zz", "ffffffffffffffffff", "~l1s_engine=Nothing;", "row0=1,l1_level;", "slices0=64;", "path=16,1;", "stutter=2000000000;", "\xff\xfe" };
    for (int k = 0; k < kDamaged; ++k)
    {
        auto a = some[(size_t) r.i ((int) some.size())]; for (int n = 1 + r.i (12); n > 0 && ! a.empty(); --n) { const size_t at = k % 3 == 0 ? (size_t) r.i ((int) a.size()) : std::min (a.size() - 1, (size_t) (9 + r.i ((int) a.size()))); switch (r.i (5)) { case 0: a[at] = (char) r.i (256); break; case 1: a.insert (at, junk[r.i (18)]); break; case 2: a.erase (at, (size_t) r.i (40)); break; case 3: a.resize (at); break; default: { const auto piece = a.substr (at, (size_t) r.i (200)); a.insert ((size_t) r.i ((int) a.size()), piece); } } }
        *t = State(); if (! text::read (a, *t, host2.data())) { if (! sameState (*t, State())) ++odd; continue; } *c = *t; text::clean (*c); if (! sameState (*c, *t) || text::write (*c) != text::write (*t)) ++odd; for (int i = 0; i < kNumControls; ++i) { const float v = i < kNumParams ? host2[(size_t) i] : t->get (i); if (! (v >= control (i).lo && v <= control (i).hi)) ++odd; }
    }
    check (odd == 0, "damaged texts: no crash, nothing out of range"); check (text::read ("cabal=9;~new_control=5;future=1,2,3;~g_voices=7;", *t) && t->get (glob (uVoices)) == 7, "a newer version's text is read as far as it is known");
}

static juce::File dir; static juce::File wav (const char* name, double hz, double seconds, int bits, juce::AudioFormat& f, double sr = 44100, bool hits = false)
{
    const int n = (int) (seconds * sr); juce::AudioBuffer<float> b (2, n); for (int i = 0; i < n; ++i) { const double t = i / sr, e = hits ? std::exp (-30 * std::fmod (t, 0.25)) : 0.6; b.setSample (0, i, (float) (0.8 * e * std::sin (6.283185307 * hz * t))); b.setSample (1, i, (float) (0.5 * e * std::sin (6.283185307 * hz * 2 * t))); }
    const auto file = dir.getChildFile (name); file.deleteFile(); auto* os = file.createOutputStream().release(); std::unique_ptr<juce::AudioFormatWriter> w (f.createWriterFor (os, sr, 2, bits, {}, 0)); w->writeFromAudioSampleBuffer (b, 0, n); return file;
}
static void engineOn (P& p, int l, int e) { p.edit ([=] (State& s) { s.set (layerS (l, sEngine), (float) e); }); for (int d = 0; d < kDials; ++d) { const auto& i = dialInfo (e, d, 0); p.change (layerP (l, d), unwarp (i.def, i.lo, i.hi, i.centre)); } p.settle(); }
static bool render (P& p, juce::AudioBuffer<float>& out, int blocks, int note, int size = 512) { out.setSize (2, blocks * size); out.clear(); for (int b = 0; b < blocks; ++b) { juce::AudioBuffer<float> x (2, size); x.clear(); juce::MidiBuffer m; if (b == 0) m.addEvent (juce::MidiMessage::noteOn (1, note, 0.8f), 0); p.processBlock (x, m); for (int c = 0; c < 2; ++c) out.copyFrom (c, b * size, x, c, 0, size); } return out.getMagnitude (0, out.getNumSamples()) > 0.001f; }

static void undoTests()
{
    P p; p.prepareToPlay (48000, 512); Rnd r { 9 }; const auto first = p.soundText(); std::vector<std::string> all { first };
    for (int k = 0; k < 100; ++k)
    {
        const int c = r.i (kNumControls), c2 = r.i (kNumControls); const auto &a = control (c), &b = control (c2); if (k % 3 == 0) { p.begin (c); for (int i = 0; i < 5; ++i) p.setValue (c, r.f (a.lo, a.hi)); p.setValue (c, p.value (c) > (a.lo + a.hi) / 2 ? a.lo : a.hi); p.end (c); } else if (k % 3 == 1) { p.change (c, r.f (a.lo, a.hi)); p.change (c2, r.f (b.lo, b.hi)); p.edit ([&] (State& s) { s.row[(size_t) r.i (64)].rise = r.f (0, 5); }); } else p.edit ([&] (State& s) { rndState (r, s, 0.05f); });
        p.settle(); if (const auto t = p.soundText(); t != all.back()) all.push_back (t);
    }
    bool ok = true; for (size_t i = all.size() - 1; i-- > 0;) { p.undo(); const auto t = p.soundText(); if (t != all[i]) { if (ok) { size_t q = 0; while (q < t.size() && t[q] == all[i][q]) ++q; std::printf ("      step %d: %s | %s\n", (int) i, t.substr (q < 30 ? 0 : q - 30, 70).c_str(), all[i].substr (q < 30 ? 0 : q - 30, 70).c_str()); } ok = false; } } check (ok && ! p.canUndo() && p.soundText() == first, "undo to the start: the same text at every step"); std::printf ("      %d steps\n", (int) all.size() - 1);
    ok = true; for (size_t i = 1; i < all.size(); ++i) ok = p.redo() && p.soundText() == all[i] && ok; check (ok && ! p.canRedo(), "redo to the end: the same text at every step");
    for (int k = 0; k < 150; ++k) { p.edit ([&] (State& s) { s.tuning[3] = k + 0.5; }); p.settle(); } int n = 0; while (p.undo()) ++n; check (n == 100, "100 steps are kept");
    p.begin (pMain); for (int i = 0; i < 30; ++i) { p.setValue (pMain, (float) -i); pump (2); } p.end (pMain); p.settle(); const float now = p.value (pMain); p.undo(); check (now == -29.0f && ! p.canUndo(), "one drag is one step");
    p.change (pMain, -20); p.settle(); const auto A = p.soundText(); p.switchSide(); p.change (pMain, -5); p.edit ([] (State& s) { s.tie[2] = { 1, 2, tFM }; }); p.settle(); const auto B = p.soundText(); p.switchSide(); const bool a1 = p.soundText() == A; p.switchSide(); const bool b1 = p.soundText() == B; p.undo(); const bool a2 = p.soundText() == A && p.side() == 0; p.undo(); check (a1 && b1 && a2 && p.soundText() == B && p.side() == 1, "A and B, and undo of a change of side");
    const auto t = p.soundText (false); P q; check (q.setSoundText (t) && q.soundText (false) == t && ! q.setSoundText ("hello"), "the whole sound as text into another instance");
}

static void soundTests()
{
    juce::WavAudioFormat wf; juce::AiffAudioFormat af; juce::FlacAudioFormat ff; const auto a = wav ("one.wav", 220, 2, 32, wf), b = wav ("two.aiff", 330, 1, 16, af), c = wav ("three.flac", 440, 1, 24, ff, 96000), h = wav ("hits.wav", 500, 2, 24, wf, 48000, true); dir.getChildFile ("not.wav").replaceWithText ("this is no sound");
    P p; p.prepareToPlay (48000, 512); engineOn (p, 0, eRelic); engineOn (p, 1, eDust); engineOn (p, 2, eWitness); engineOn (p, 3, eCodex); engineOn (p, 4, eWitness); auto in = [&] (const juce::File& f, int l) { p.importSounds ({ f.getFullPathName() }, l); };
    in (a, 0); in (a, 1); const bool one = until ([&] { return p.sound (0) != nullptr && p.importProgress (0) < 0 && p.importProgress (1) < 0; }); const auto id = p.state().sound[0];
    const auto r0 = p.sound (0); check (one && id != 0 && p.state().sound[1] == id && r0 != nullptr && r0->analysis != nullptr && static_cast<const relic::Analysis*> (r0->analysis.get())->magic == relic::kMagic, "one file on Relic and Dust: one sound, Relic has its own analysis");
    p.settle(); in (h, 2); in (b, 3); p.importSounds ({ a.getFullPathName(), b.getFullPathName(), c.getFullPathName() }, 4); until ([&] { return p.state().sound[2] != 0 && p.state().sound[3] != 0 && p.state().nZones[4] == 3; }); p.settle(); check (p.state().nZones[4] == 3 && p.state().get (layerS (3, sOpt)) == 100, "WAV, AIFF and FLAC; several files on Witness become zones; Codex takes its table from the sound");
    p.sliceHits (2); p.settle(); std::printf ("      8 hits: %d slices\n", p.state().nSlices[2]); check (p.state().nSlices[2] == 8, "slices by hits"); p.sliceEqual (2, 4); p.toggleSlice (2, 0.6f); p.settle(); check (p.state().nSlices[2] == 5, "slices by equal parts and by hand");
    in (dir.getChildFile ("not.wav"), 0); until ([&] { return p.importProgress (0) < 0; }); check (p.state().sound[0] == id && p.takeMessage().isNotEmpty(), "a file that is no sound: a message, nothing changed"); in (h, 0); p.cancelImport (0); pump (600); check (p.state().sound[0] == id && p.importProgress (0) < 0, "cancel: nothing changed");
    const auto full = p.soundText(); for (int i = 0; i < 6; ++i) p.undo(); for (int i = 0; i < 6; ++i) p.redo(); check (p.soundText() == full, "undo and redo over sounds");
    juce::AudioBuffer<float> x, y; auto solo = [&] (P& q, int l) { for (int k = 0; k < kLayers; ++k) q.change (layerP (k, lSolo), k == l ? 1.0f : 0.0f); }; until ([&] { return p.sound (4) == nullptr; }, 10); bool loud = true; for (int l = 0; l < 5; ++l) { solo (p, l); render (p, x, 4, 60); { const bool h = render (p, x, 40, l == 4 ? 37 : 60); if (! h) std::printf ("      layer %d is silent\n", l + 1); loud = h && loud; } juce::MidiBuffer m; m.addEvent (juce::MidiMessage::allSoundOff (1), 0); juce::AudioBuffer<float> z (2, 512); p.processBlock (z, m); } check (loud, "every layer with a sound is heard");
    solo (p, 0); p.settle(); juce::MemoryBlock saved; p.getStateInformation (saved); const auto text = p.soundText(); std::printf ("      project with 4 sounds: %d kB\n", (int) saved.getSize() / 1024);
    for (auto* f : { &a, &b, &c, &h }) f->deleteFile();      // from here on only what the project holds
    P before; before.setStateInformation (saved.getData(), (int) saved.getSize()); before.prepareToPlay (48000, 512); P after; after.prepareToPlay (44100, 64); after.prepareToPlay (48000, 512); after.setStateInformation (saved.getData(), (int) saved.getSize());
    for (auto* q : { &before, &after }) until ([&] { bool ok = true; for (int l = 0; l < 4; ++l) ok = ok && q->sound (l) != nullptr && q->importProgress (l) < 0; return ok; }); const auto r1 = before.sound (0); check (r1 != nullptr && r1->L == r0->L && r1->R == r0->R && r1->sr == r0->sr, "the sound inside the project is the same, sample for sample"); check (before.soundText() == text && after.soundText() == text, "project loaded before and after prepareToPlay: the same state");
    juce::MemoryBlock again; before.getStateInformation (again); auto parts = [] (const juce::MemoryBlock& m) { auto z = juce::AudioProcessor::getXmlFromBinary (m.getData(), (int) m.getSize()); juce::String o; for (auto* e : z->getChildIterator()) if (e->getTagName() != "PARAM") o += e->toString(); return o; }; check (parts (again) == parts (saved), "project saved, loaded, saved: the same text and sounds");
    { P off; off.setNonRealtime (true); off.prepareToPlay (48000, 512); off.setStateInformation (saved.getData(), (int) saved.getSize()); render (off, x, 60, 60); P slow; slow.setNonRealtime (true); slow.prepareToPlay (48000, 512); slow.setStateInformation (saved.getData(), (int) saved.getSize()); until ([&] { return slow.sound (0) != nullptr && slow.importProgress (0) < 0; }); pump (300); render (slow, y, 60, 60); float d = 0; for (int i = 0; i < x.getNumSamples(); ++i) d = std::max (d, std::abs (x.getSample (0, i) - y.getSample (0, i))); std::printf ("      largest difference %g\n", d); check (d < 1.0e-6f && x.getMagnitude (0, x.getNumSamples()) > 0.001f, "a render started at once after loading has the sounds from its first sample"); }
    // damaged projects
    { Rnd r { 3 }; int n = 0; for (int k = 0; k < 40; ++k) { auto m = saved; auto* q = (char*) m.getData(); for (int i = 0; i < 1 + k; ++i) q[8 + r.i ((int) m.getSize() - 9)] = (char) (32 + r.i (90)); P z; z.setStateInformation (q, k % 5 == 0 ? r.i ((int) m.getSize()) : (int) m.getSize()); pump (5); ++n; } check (n == 40, "40 damaged projects: no crash"); }
    { auto z = juce::AudioProcessor::getXmlFromBinary (saved.getData(), (int) saved.getSize()); for (auto* e : z->getChildIterator()) if (e->hasTagName ("Sound")) e->deleteAllTextElements(); juce::MemoryBlock m; juce::AudioProcessor::copyXmlToBinary (*z, m); P q; q.setStateInformation (m.getData(), (int) m.getSize()); until ([&] { return q.soundTrouble (0).isNotEmpty(); }); const auto why = q.soundTrouble (0); std::printf ("      \"%s\"\n", why.toRawUTF8()); wav ("one.wav", 220, 2, 32, wf); q.importSounds ({ a.getFullPathName() }, 0); check (why.contains ("missing") && until ([&] { return q.soundTrouble (1).isEmpty() && q.sound (0) != nullptr; }), "a linked file that is missing says so; dropping it once mends every layer that uses it"); }
}

static void sizeTests()
{
    juce::WavAudioFormat wf; const auto f = wav ("size.wav", 210, 1, 24, wf); Store s; bool got = false; std::uint64_t id = 0; s.imported = [&] (int, std::vector<std::uint64_t> v) { id = v[0]; got = true; }; s.renamed = [] (std::uint64_t, std::uint64_t) {}; s.say = [] (const juce::String&) {};
    s.import ({ f.getFullPathName() }, 0, eWitness); until ([&] { s.pump(); return got; }); auto saved = [&] (bool links, size_t most, int& told) { juce::XmlElement x ("X"); told = s.save (x, { id }, links, most, true).size(); const auto* e = x.getChildByName ("Sound"); return e != nullptr && e->getAllSubText().isNotEmpty(); };
    int a = 0, b = 0, c = 0, d = 0; const bool in = saved (false, kMaxProject, a), big = saved (false, 1000, b), link = saved (true, kMaxProject, c); f.deleteFile(); const bool kept = saved (false, 1000, d); check (got && in && a == 0 && ! big && b == 1 && ! link && c == 0 && kept, "a sound over the size limit is saved as a link and named; without its file it is kept inside");
}

static void presetTests()
{
    juce::WavAudioFormat wf; const auto f = wav ("preset.wav", 200, 1, 24, wf); P p; const int F = p.numFactoryPresets(); p.prepareToPlay (48000, 512); check (p.getPresetIndex() == 0 && p.presetName (0) == "Plain" && ! p.presetIsEdited(), "Plain is there and unchanged"); engineOn (p, 0, eWitness); p.importSounds ({ f.getFullPathName() }, 0); until ([&] { return p.sound (0) != nullptr; });
    p.edit ([] (State& s) { text::setWords (s.macroName[2], "Gr\xc3\xb6\xc3\x9f" "e; <x>"); text::setWords (s.tags, "dark, \"slow\" > fast"); text::setWords (s.author, "Me & you"); s.presetType = 4; s.tie[0] = { 0, 1, tRing }; s.set (glob (uMpe), 1); s.learn[0] = { 20, 0, (std::int16_t) pMain, 0, 1 }; }); p.change (pMain, -17.3f); p.settle(); check (p.presetIsEdited(), "a changed sound counts as changed");
    const auto t = p.soundText (false); check (p.saveUserPreset ("My <sound>") && p.numPresets() == F + 1 && ! p.presetIsEdited() && p.getPresetIndex() == F, "saved, and now unchanged"); check (p.presetType (F) == 4 && p.presetTags (F) == "dark, \"slow\" > fast" && p.presetAuthor (F) == "Me & you", "type, tags and author are listed"); f.deleteFile();
    p.applyPreset (0); check (p.state().sound[0] == 0 && p.state().get (glob (uMpe)) == 1 && p.state().learn[0].cc == 20 && ! p.presetIsEdited(), "Plain: a clean sound, the set-up stays"); p.undo(); check (p.soundText (false) == t, "loading a preset is one step of undo");
    { P q; q.prepareToPlay (48000, 512); q.applyPreset (F); until ([&] { return q.sound (0) != nullptr; }); check (q.soundText (false) == t && q.sound (0) != nullptr && q.sound (0)->L == p.sound (0)->L && q.state().get (glob (uMpe)) == 0 && ! q.presetIsEdited(), "the preset in another instance: ties, names and its sound, not the set-up");
        check (q.renameUserPreset (F, "Other") && q.presetName (F) == "Other" && q.getPresetIndex() == F && q.userPresetExists ("Other") && ! q.userPresetExists ("My <sound>") && ! q.presetIsEdited(), "rename"); check (q.deleteUserPreset (F) && q.numPresets() == F, "delete"); }
    const auto same = [] (const std::string& a, const std::string& b)       // the kit keeps a dial as 0..1, so its last digit may differ
    {
        State s[2]; vary::Sound h[2] { vary::plain(), vary::plain() }; if (! text::read (a, s[0], h[0].host.data()) || ! text::read (b, s[1], h[1].host.data()) || text::write (s[0], false) != text::write (s[1], false)) return false;
        for (int i = 0; i < kNumParams; ++i) { const auto& c = control (i); if (std::fabs (h[0].host[(size_t) i] - h[1].host[(size_t) i]) > 1.0e-5f * (c.hi - c.lo)) return false; } return true;
    };
    P q; q.prepareToPlay (48000, 512); int bad = 0; juce::MemoryBlock m; bool w = false;       // each factory preset: loads unchanged, is what its text says, comes back from a project and from a preset of one's own, and can be lent
    for (int i = 1; i < F; ++i)
    {
        p.applyPreset (i); const auto x = p.soundText (false); const auto r = factory::read (i - 1); vary::Sound o;
        const bool plain = ! p.presetIsEdited() && p.presetType (i) == r->kind && p.presetDescription (i).isNotEmpty() && same (x, text::write (r->st, false, r->host.data()));
        p.getStateInformation (m); q.setStateInformation (m.getData(), (int) m.getSize()); const bool project = same (q.soundText (false), x) && q.getPresetIndex() == i && ! q.presetIsEdited();
        const bool lent = q.presetSound (i, o, w) && same (text::write (o.st, false, o.host.data()), x);
        bool own = true; if (i % 8 == 1) { own = p.saveUserPreset ("Copy") && same (p.soundText (false), x); q.refreshUserPresets(); q.applyPreset (F); own = own && same (q.soundText (false), x) && ! p.renameUserPreset (i, "No") && p.deleteUserPreset (F); q.refreshUserPresets(); }
        if (! (plain && project && lent && own)) { ++bad; std::printf ("   %s: loaded %d, project %d, lent %d, saved %d\n", r->name.c_str(), plain, project, lent, own); }
    }
    std::printf ("   %d factory presets\n", F - 1); check (bad == 0 && F > 1, "every factory preset loads, saves and reloads the same");
}

static void learnTests()
{
    P p; p.prepareToPlay (48000, 256); auto send = [&] (std::vector<std::array<int, 3>> v) { juce::AudioBuffer<float> x (2, 256); juce::MidiBuffer m; int at = 0; for (auto& e : v) m.addEvent (juce::MidiMessage::controllerEvent (e[0], e[1], e[2]), at++); p.processBlock (x, m); };
    p.edit ([] (State& s) { s.learn[5].dest = (std::int16_t) layerP (0, lPan); }); p.settle(); p.edit ([] (State& s) { s.learn[2].dest = (std::int16_t) glob (uGlide); s.learn[2].lo = 1; s.learn[2].hi = 0; }); p.settle(); send ({ { 1, 123, 0 }, { 3, 21, 64 } }); pump (120); check (p.state().learn[5].cc == 21 && p.state().learn[5].channel == 3 && p.state().learn[2].cc == -1, "learn: the entry that waited longest takes the controller, not All Notes Off"); send ({ { 1, 22, 10 } }); pump (120); check (p.state().learn[2].cc == 22, "then the next one");
    p.edit ([] (State& s) { s.learn[2].channel = 0; }); p.settle(); for (int i = 0; i <= 127; ++i) { send ({ { 3, 21, i }, { 1, 21, 5 }, { 9, 22, i } }); if (i % 8 == 0) pump (5); } pump (100); check (std::abs (p.value (layerP (0, lPan)) - 100) < 0.01f && p.value (glob (uGlide)) == 0, "a learned controller moves its control; channel 0 hears every channel; a range can be upside down");
    until ([&] { return p.canUndo(); }); pump (700); p.undo(); check (p.value (layerP (0, lPan)) == 0 && p.state().learn[5].cc == 21, "one movement is one step"); p.undo(); p.undo(); check (p.state().learn[2].dest == -1 && p.state().learn[5].cc == 21, "learning is one step"); p.undo(); check (p.state().learn[5].dest == -1 && ! p.canUndo(), "and so is the first one"); p.redo(); check (p.state().learn[5].cc == 21, "redo brings the controller back with it");
    p.setNonRealtime (true); bool ok = true; for (int i = 0; i <= 127; i += 7) { send ({ { 3, 21, i } }); ok = ok && std::abs (p.value (layerP (0, lPan)) - (-100 + 200 * (float) i / 127)) < 0.01f; } check (ok, "in a render the control has moved within the same block");
    // and it is heard: the same note rendered with the controller at the start of block 100, against one that never gets it. No message loop runs in between.
    juce::MemoryBlock base; { P q; q.getStateInformation (base); }   // the seed of an instance is in its project: both renders start from the same one
    auto offline = [&base] (int dest, std::vector<float>& out) { P q; q.setNonRealtime (true); q.prepareToPlay (48000, 256); q.setStateInformation (base.getData(), (int) base.getSize()); q.edit ([&] (State& s) { s.learn[0] = { 20, 0, (std::int16_t) dest, 0, 1 }; }); q.settle();
        for (int b = 0; b < 200; ++b) { juce::AudioBuffer<float> x (2, 256); x.clear(); juce::MidiBuffer m; if (b == 0) m.addEvent (juce::MidiMessage::noteOn (1, 60, 0.8f), 0); if (b == 100 && dest >= 0) m.addEvent (juce::MidiMessage::controllerEvent (1, 20, 0), 0); q.processBlock (x, m); out.push_back (x.getMagnitude (0, 256)); } };
    std::vector<float> with, without; offline (pMain, with); offline (-1, without); bool sameBefore = true; for (size_t b = 0; b < 100; ++b) sameBefore = sameBefore && std::abs (with[b] - without[b]) < 1.0e-6f; int first = -1; for (int b = 100; b < 200 && first < 0; ++b) if (with[(size_t) b] < 0.8f * without[(size_t) b]) first = b;
    std::printf ("      level before %.3f, falls in block %d, at the end %.5f against %.3f\n", with[99], first, with[199], without[199]); check (without[199] > 0.01f && sameBefore && first >= 100 && first <= 102 && with[199] < 0.01f * without[199], "in a render the engine is heard to follow a learned controller, from its own block on");
}

static void liveTests()
{
    juce::WavAudioFormat wf; const auto f = wav ("live.wav", 200, 1, 24, wf); P p; p.prepareToPlay (48000, 256); juce::MemoryBlock one, two; p.getStateInformation (one); engineOn (p, 0, eDust); engineOn (p, 1, eRelic); engineOn (p, 2, eCodex); p.importSounds ({ f.getFullPathName() }, 0); p.importSounds ({ f.getFullPathName() }, 1); until ([&] { return p.state().sound[0] != 0 && p.state().sound[1] != 0 && p.sound (1) != nullptr; }); p.getStateInformation (two);
    std::atomic<bool> stop { false }; std::atomic<int> blocks { 0 }, ill { 0 }; std::atomic<double> worst { 0 };
    std::thread audio ([&] { Rnd r { 4 }; juce::AudioBuffer<float> x (2, 256); juce::MidiBuffer m; m.ensureSize (4096); while (! stop) { const int n = 1 + r.i (256); juce::AudioBuffer<float> y (x.getArrayOfWritePointers(), 2, n); y.clear(); m.clear(); if (r.p (0.1f)) m.addEvent (juce::MidiMessage::noteOn (1, 40 + r.i (40), 0.7f), 0); if (r.p (0.1f)) m.addEvent (juce::MidiMessage::noteOff (1, 40 + r.i (40)), n - 1); if (r.p (0.2f)) m.addEvent (juce::MidiMessage::controllerEvent (1, 20, r.i (128)), 0);
        { const juce::ScopedLock sl (p.getCallbackLock()); if (! p.isSuspended()) { watched = true; const auto t = juce::Time::getMillisecondCounterHiRes(); p.processBlock (y, m); worst = std::max (worst.load(), juce::Time::getMillisecondCounterHiRes() - t); watched = false; for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) if (! std::isfinite (y.getSample (c, i)) || std::abs (y.getSample (c, i)) > 4) ++ill; } } ++blocks; juce::Thread::sleep (1); } });
    Rnd r { 6 }; for (int k = 0; k < 60; ++k) { switch (k % 6) { case 0: p.setStateInformation (two.getData(), (int) two.getSize()); break; case 1: p.edit ([&] (State& s) { rndState (r, s, 0.02f); s.set (glob (uVoices), 8); s.learn[0] = { 20, 0, (std::int16_t) pMain, 0.4f, 0.6f }; }); break; case 2: p.undo(); break; case 3: p.change (glob (uLive), (float) (k / 6 % 2)); break; case 4: p.setStateInformation (one.getData(), (int) one.getSize()); break; default: p.applyPreset (0); } pump (60); }
    stop = true; audio.join(); std::printf ("      %d blocks, longest %.1f ms\n", blocks.load(), worst.load()); check (ill == 0 && blocks > 500, "projects, presets, undo and quality changed while audio runs: no crash, no bad sample"); check (allocations == 0, "no allocation in processBlock"); if (allocations > 0) std::printf ("      %d allocations\n", allocations.load());
    p.prepareToPlay (96000, 17); p.prepareToPlay (8000, 1024); p.prepareToPlay (44100, 1); juce::AudioBuffer<float> x; p.setStateInformation (two.getData(), (int) two.getSize()); until ([&] { return p.sound (0) != nullptr && p.importProgress (0) < 0; }); check (render (p, x, 600, 60, 17), "sample rate and block size changed: it plays on");
}

int main (int n, char** a)
{
    dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("cabal_state_test", ""); dir.createDirectory(); setenv ("XDG_CONFIG_HOME", dir.getFullPathName().toRawUTF8(), 1); setenv ("HOME", dir.getFullPathName().toRawUTF8(), 1);
    { juce::ScopedJuceInitialiser_GUI init; const juce::String only (n > 1 ? a[1] : ""); std::pair<const char*, void (*)()> all[] = { { "text", textTests }, { "undo", undoTests }, { "sound", soundTests }, { "size", sizeTests }, { "preset", presetTests }, { "learn", learnTests }, { "live", liveTests } };
        for (auto& t : all) if (only.isEmpty() || only == t.first) { const auto t0 = juce::Time::getMillisecondCounter(); std::printf ("-- %s\n", t.first); t.second(); std::printf ("   %.1f s\n", (juce::Time::getMillisecondCounter() - t0) * 0.001); std::fflush (stdout); } }
    dir.deleteRecursively(); std::printf ("%s\n", bad == 0 ? "ALL PASSED" : "FAILED"); return bad;
}
