#pragma once
// Cabal: what makes sounds away from the audio thread, and what keeps the last ten minutes. Needs JUCE; the sounds themselves are CabalVary.h.
//   Capture   the audio thread writes every note, controller, moved host parameter and start of the transport into a ring of fixed size, without locks or
//             memory. Ten minutes, or the newest 262144 events when more came. Everyone else reads copies.
//   Shop      two background threads, each with an engine of its own: rolls, crosses, variation sets, Similar and renders. Its functions belong to the
//             message thread; pump() brings finished work back there. mix() plays a preview on the audio thread.
// A file is written beside its place under another name and moved there when it is whole; what is stopped or fails is taken away again.
#include "CabalVary.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <deque>

class CabalProcessor;

namespace cnc
{
    using ClipPtr = std::shared_ptr<const vary::Clip>; using FlagPtr = std::shared_ptr<vary::Flag>;
    using Picture = std::array<float, 128>; Picture pictureOf (const vary::Clip&);            // the loudest sample of each of 128 stretches

    class Capture
    {
    public:
        static constexpr int kSize = 1 << 18, kLevels = 8192; static constexpr double kKeep = 600;
        struct Item { std::int64_t at = 0; int type = 0, data = 0; std::uint32_t a = 0, b = 0; float value() const { return get (a); } float before() const { return get (b); } static float get (std::uint32_t u) { float f; std::memcpy (&f, &u, 4); return f; } };
        // types: 1 to 7 as in Dsp::midiEvent (data: channel); 20, 21 Play and stop; 22 a host parameter (data) went to value() from before(); 23 the transport (data: playing, a: tempo, b: ppq, as floats)
        void prepare (double rate);                                                           // allocates the first time; another rate starts a new recording
        template <class Get> void block (const juce::MidiBuffer& m, int n, Get&& par, double bpm, double ppq, bool playing)      // audio thread, before the block is played
        {
            if (mem == nullptr) return; const auto t = clock.load (std::memory_order_relaxed); if (const int p = asked.exchange (0); p != 0) put (t, 19 + p, 0, 0, 0);
            if (playing != wasPlaying || (playing && std::fabs (ppq - nextPpq) > 0.05) || (playing && bpm != wasBpm)) { put (t, 23, playing, bits ((float) bpm), bits ((float) ppq)); wasPlaying = playing; wasBpm = bpm; } nextPpq = ppq + n * bpm / (60 * sr);
            if ((since += n) >= (int) (0.005 * sr) || ! synced) { since = 0; for (int i = 0; i < kNumParams; ++i) { const float v = par (i); auto& o = last[(size_t) i]; if (v != o) { if (synced) put (t, 22, i, bits (v), bits (o)); o = v; } } synced = true; }
            for (const auto e : m) { const auto* d = e.data; if (e.numBytes < 2 || d[0] < 0x80 || d[0] >= 0xf0) continue; const int c = (d[0] & 15) + 1, x = d[1], y = e.numBytes > 2 ? d[2] : 0; const auto at = t + e.samplePosition;
                switch (d[0] & 0xf0) { case 0x90: put (at, y > 0 ? 1 : 2, c, (std::uint32_t) x, (std::uint32_t) y); break; case 0x80: put (at, 2, c, (std::uint32_t) x, (std::uint32_t) y); break; case 0xa0: put (at, 7, c, (std::uint32_t) x, (std::uint32_t) y); break; case 0xb0: if (x == 120 || x == 123) put (at, 3, c, 0, 0); else put (at, 4, c, (std::uint32_t) x, (std::uint32_t) y); break; case 0xd0: put (at, 6, c, (std::uint32_t) x, 0); break; case 0xe0: put (at, 5, c, (std::uint32_t) (x | y << 7), 0); break; default: break; } }
            clock.store (t + n, std::memory_order_release);
        }
        void level (float peak) { if (lev == nullptr) return; auto& l = lev[(size_t) (clock.load (std::memory_order_relaxed) / std::max<std::int64_t> (1, step) % kLevels)]; const auto slot = clock.load (std::memory_order_relaxed) / std::max<std::int64_t> (1, step); if (slot != levelAt) { levelAt = slot; l.store (peak, std::memory_order_relaxed); } else l.store (std::max (peak, l.load (std::memory_order_relaxed)), std::memory_order_relaxed); }   // audio thread, after it
        void mark (bool play) { asked.store (play ? 1 : 2); }                                 // any thread: the Play button
        void clear() { from.store (now()); }
        std::int64_t now() const { return clock.load (std::memory_order_acquire); } double rate() const { return sr; }
        std::int64_t start() const { return std::max (from.load(), now() - (std::int64_t) (kKeep * sr)); }
        std::vector<Item> read() const;                                                       // from start() on, oldest first
        float levelAtTime (std::int64_t t) const { return lev == nullptr || t < start() || t > now() ? 0.0f : lev[(size_t) (t / std::max<std::int64_t> (1, step) % kLevels)].load (std::memory_order_relaxed); }
        struct Take { std::int64_t from = 0, to = 0; int notes = 0; };
        static std::vector<Take> takes (const std::vector<Item>&, double sr);                 // stretches of playing with more than two seconds of nothing between them
        // what was played in a stretch: keys already down start at 0, controllers and parameters start where they were. host: what they are now, becomes what they were
        static vary::Score score (const std::vector<Item>&, std::int64_t from, std::int64_t to, double sr, vary::Host& host);
    private:
        static std::uint32_t bits (float f) { std::uint32_t u; std::memcpy (&u, &f, 4); return u; }
        void put (std::int64_t at, int type, int data, std::uint32_t a, std::uint32_t b) { const auto h = head.load (std::memory_order_relaxed); auto* w = mem.get() + 2 * (size_t) (h & (kSize - 1)); w[0].store ((std::uint64_t) at << 20 | (std::uint64_t) type << 14 | (std::uint64_t) (data & 0x3fff), std::memory_order_relaxed); w[1].store ((std::uint64_t) a << 32 | b, std::memory_order_relaxed); head.store (h + 1, std::memory_order_release); }
        std::unique_ptr<std::atomic<std::uint64_t>[]> mem; std::unique_ptr<std::atomic<float>[]> lev; std::atomic<std::uint64_t> head { 0 }; std::atomic<std::int64_t> clock { 0 }, from { 0 }; std::atomic<int> asked { 0 }; double sr = 48000, nextPpq = 0, wasBpm = 0; std::int64_t step = 4800, levelAt = -1; bool wasPlaying = false, synced = false; int since = 0; std::array<float, kNumParams> last {};
    };

    // How files are written: one choice for every window, remembered.
    struct Format
    {
        int type = 0, rate = 1, bits = 1, channels = 1; bool normalise = false; juce::String folder;
        juce::String pattern = "sfx_{event}_{take:00}"; bool wwise = false, fmod = false, hitMark = true;      // MAIN's Deliver: the names of a set, the lists written with it, a cue at the hit   // WAV AIFF FLAC; 44.1 48 88.2 96; 16 24 32 float; mono stereo surround
        double sr() const { static const double r[4] = { 44100, 48000, 88200, 96000 }; return r[juce::jlimit (0, 3, rate)]; } int depth() const { return bits == 0 ? 16 : bits == 2 && type == 0 ? 32 : 24; }
        juce::File place() const; void save() const; static Format saved();
    };
    struct FileItem { juce::String name; ClipPtr clip; bool loop = false; };
    // Writes them all or none. Never over a file that is there: the set gets a number. stop may be null.
    juce::StringArray writeFiles (const std::vector<FileItem>&, const juce::File& folder, const Format&, const vary::Flag* stop, juce::String& why);
    juce::File writeMidi (const vary::Score&, double bpm, const juce::File& folder, const juce::String& name);
    vary::Score playersScore (const vary::Sound&, const std::vector<int>& held, double seconds, double bpm);      // what the chord player and the arpeggiator make of these keys
    vary::Score playersScore (const vary::Sound&, const vary::Score& played, double bpm);

    class Shop
    {
    public:
        explicit Shop (CabalProcessor&); ~Shop(); void pump(); bool busy() const { return open.load() > 0; }  bool idle() const;
        juce::String name() const;                                                            // for files: the preset's
        static juce::String eventName (const juce::String&); static juce::String fileName (const juce::String& pattern, const juce::String& event, int take);      // {event}, {take}, {take:00}
        Format format = Format::saved();

        // ---- a sound made here, heard at a click
        void play (ClipPtr); void silence() { play (nullptr); } bool isPlaying (const vary::Clip* c) const { return c != nullptr && shownClip.load() == c; } float playAt() const { return shownAt.load(); }
        void mix (juce::AudioBuffer<float>&, double sr);                                      // audio thread

        // ---- Randomise
        struct Roll { vary::Sound sound; Picture pic {}; ClipPtr clip; }; std::deque<std::shared_ptr<Roll>> rolls; int rollNow = -1; float reach = 0.35f; bool rolling = false;      // the last six
        void roll (std::uint32_t seed = 0); void useRoll (int i);
        // ---- Cross: A is the sound now, B a preset
        int partner = -1; std::array<int, vary::kParts> pick { 1, 1, 1, 1, 1, 1 }; float fromA = 0.6f; struct Child { vary::Sound sound; ClipPtr clip; Picture pic {}; int state = 0; }; std::array<Child, 4> child; int childNow = 0; bool crossing = false; vary::Sound B; bool haveB = false, wrongWay = false;
        void setPartner (int preset); void makeCross(); void useChild();
        // ---- Similar
        struct Like { int preset = 0; float alike = 0; unsigned engines = 0; std::array<int, kLayers> layer {}; }; std::vector<Like> like; float likeDone = 0; void lookForSimilar();      // to be called while the list is seen
        // ---- variation sets: the numbers are State::vary
        struct Slot { ClipPtr clip; Picture pic {}; int state = 0; vary::Sound sound; bool chosen = false; }; std::array<Slot, 64> slot; int setCount = 0; int setLeft = 0; double setTook = 0;      // state: 0 empty, 1 waiting, 2 ready, 3 not found
        void makeSet(); void stopSet(); void again (int i); bool setIsOld(); std::vector<FileItem> setFiles (bool chosenOnly, const juce::String& pattern = {}) const; void useSlot (int i);
        // ---- the swell before the hit (CabalSwell.h)
        void makeSwell (float seconds); bool swelling = false;
        // ---- renders
        enum Kind { note, chord, gesture, loop, stems }; struct Order { Kind kind = note; std::vector<int> keys { 60 }; double hold = 2, tail = 8; bool inTime = false; int bars = 2, velocity = 100; };
        struct Bounce { std::vector<FileItem> files; std::vector<Picture> pics; std::shared_ptr<std::atomic<float>> progress; FlagPtr stop; bool working = false; juce::String note; } bounce, taken, pass, all;      // taken: from Capture; pass: the flight, from its page
        void render (const Order& o) { renderInto (o, bounce); } void renderPass(); bool passIsNew(); void renderAll(); bool allIsNew(); /* all: the whole sound as the Play button makes it, for MAIN's "Everything" */ void renderTaken (std::int64_t from, std::int64_t to, bool asStems); void stop (Bounce&);
        void saveFiles (std::vector<FileItem>, juce::File folder, Format, std::function<void (juce::StringArray, juce::String)> done);      // on a background thread
        std::vector<int> lastKeys() const;                                                    // the keys down last, from the capture; C E G when there are none

    private:
        struct Job { FlagPtr stop; std::function<void (vary::Renderer&)> work; std::function<void()> done; };
        struct Worker; friend struct Worker; void add (Job&&, bool first = false); FlagPtr flag() { return std::make_shared<vary::Flag> (false); }
        void renderInto (const Order&, Bounce&); std::string passText, passNow, allText, allNow; int passGen = -1, allGen = -1; std::string passKey() const; void startRoll (std::uint32_t); void bounceInto (Bounce&, vary::Sound, vary::Score, bool stems, std::function<void (vary::Clip&, juce::String&, bool&)> after, juce::String base); void addSlot (int i, bool first); vary::Setup setup() const;
        CabalProcessor& p; juce::CriticalSection lock; std::deque<Job> jobs; std::vector<std::function<void()>> ready; std::atomic<int> open { 0 }; juce::OwnedArray<Worker> workers;
        vary::Sound rollFrom, rollLast; float rollWant = -18; bool rollKnown = false; FlagPtr rollStop, crossStop, setStop, likeStop;
        std::shared_ptr<const vary::Sound> setFrom; vary::SetPlan plan; std::string setText; int setGen = -1; bool setOld = false; double setBegan = 0;
        vary::Features mine; std::string mineText; int mineGen = -1; juce::uint32 mineAt = 0; bool mineBusy = false; int likeAt = 0, likeOut = 0, likeGot = 0, likeTurn = 0; bool likeNew = false; std::vector<std::uint64_t> keyOf; int keysFor = -1;      // the next preset to hear, how many are being heard, how many are done; a new list is a new turn
         vary::Sound waitingSound; bool soundWaits = false, partnerWaits = false;
        std::vector<ClipPtr> kept; std::atomic<const vary::Clip*> next { nullptr }; std::atomic<bool> fresh { false }; std::atomic<const vary::Clip*> shownClip { nullptr }, held { nullptr }; std::atomic<float> shownAt { 0 };
        struct Head { const vary::Clip* c = nullptr; double at = 0; float g = 1; bool out = false; } a, b;      // audio thread
    };
}
