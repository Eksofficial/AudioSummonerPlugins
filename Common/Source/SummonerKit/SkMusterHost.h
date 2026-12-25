#pragma once

// The plugin's side of the Muster (SkMuster.h): the shared file every plugin maps, and what an opt-in plugin owns: its place at the table, the timer
// that shows its pattern and carries out orders, what is kept with the session, and whole sets saved to one file. SkProcessor.h makes one with
//   static constexpr int kMuster = sk::muster::kHats;   static constexpr int kMusterShared[4] = { pVolume, pDrive, pYard, pWidth };
// An engine may have  double stepLead() const  (how early it starts a step, quarter notes) and  void nudge (double)  (the ground shakes under it).

#include <juce_audio_processors/juce_audio_processors.h>
#include "SkMuster.h"
#include "SkSongs.h"
#include "SkParams.h"
#if JUCE_WINDOWS
 #include <process.h>
#else
 #include <unistd.h>
#endif

namespace sk { namespace muster
{
    inline juce::File tableFile()
    {
        auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
       #if JUCE_MAC
        base = base.getChildFile ("Application Support");
       #endif
        return base.getChildFile ("Audio Summoner").getChildFile ("Muster").getChildFile ("table-" + juce::String (kLayout) + ".bin");
    }
    // the shared table, mapped once in every plugin binary; without the file, one of this binary's own (its copies still play together)
    inline Bus& table()
    {
        static juce::CriticalSection cs; static std::unique_ptr<juce::MemoryMappedFile> mm; static Bus* bus = nullptr; static juce::HeapBlock<char> own;
        const juce::ScopedLock sl (cs); if (bus != nullptr) return *bus;
        const auto f = tableFile(); f.getParentDirectory().createDirectory(); const auto need = (juce::int64) sizeof (Bus);
        if (f.getSize() < need) { juce::FileOutputStream os (f); if (os.openedOk()) { os.writeRepeatedByte (0, (size_t) (need - f.getSize())); os.flush(); } }    // (adding zeros never writes over what another plugin put there)
        auto m = std::make_unique<juce::MemoryMappedFile> (f, juce::MemoryMappedFile::readWrite, false);
        if (m->getData() != nullptr && (juce::int64) m->getSize() >= need) { mm = std::move (m); bus = static_cast<Bus*> (mm->getData()); }
        else { own.calloc (sizeof (Bus)); bus = reinterpret_cast<Bus*> (own.getData()); }
        return *bus;
    }
    inline std::uint64_t processGroup()
    {
       #if JUCE_WINDOWS
        return 0x10000u + (std::uint64_t) _getpid();
       #else
        return 0x10000u + (std::uint64_t) getpid();
       #endif
    }
    inline std::uint64_t groupId (int choice) { return choice <= 0 ? processGroup() : (std::uint64_t) choice; }
    inline juce::File setFolder() { return juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Audio Summoner").getChildFile ("Muster"); }
    inline juce::File setPart (int token, int member) { return setFolder().getChildFile (juce::String (token) + "-" + juce::String (member) + ".part"); }

    class Host : private juce::Timer
    {
    public:
        Host (juce::AudioProcessor& p, juce::AudioProcessorValueTreeState& s, steps::Pattern& pat, int kind, const ParamInfo* info, const int* sharedParams) : pattern (pat), proc (p), state (s), params (info), shared (sharedParams)
        {
            auto& r = juce::Random::getSystemRandom(); side.attach (table(), (std::uint64_t) r.nextInt64() ^ (std::uint64_t) juce::Time::getHighResolutionTicks(), kind, p.getName().toRawUTF8(), groupId (0), juce::Time::currentTimeMillis()); startTimerHz (20);
        }
        ~Host() override { stopTimer(); side.detach(); }
        Side side;
        steps::Pattern& pattern;
        std::function<void (int, int, float)> other;                  // orders the plugin carries out itself (the dice)
        int rollWhat = roll::kAll, rollStrength = roll::kVary;        // what the dice beside the steps and in the Muster are set to (not saved)
        static std::uint32_t newSeed() { return (std::uint32_t) newToken(); }

        int groupChoice() const { return choice; }
        void setGroupChoice (int c) { choice = juce::jlimit (0, 8, c); side.setGroup (groupId (choice)); }
        void setTrack (const juce::String& t) { const juce::SpinLock::ScopedLockType l (trackLock); track = t; trackDirty = true; }
        template <class Props> void setTrackOf (const Props& p) { if constexpr (std::is_same_v<std::decay_t<decltype (p.name)>, juce::String>) setTrack (p.name); else if (p.name.has_value()) setTrack (*p.name); }
        std::vector<int> members() const { std::vector<int> v; if (auto* b = side.table()) for (int kind = 1; kind <= kRow; ++kind) for (int i = 0; i < kMembers; ++i) if (side.mine (b->member[i]) && b->member[i].kind.load() == kind) v.push_back (i); return v; }
        void refreshNow() { timerCallback(); }

        // the order line as it was before the last song, for the Muster's Undo in any window (false: no song to take back)
        bool songLine (int& letters, int& shape) const { letters = wasLetters; shape = wasShape; return wasShape >= 0; }
        void forgetSong() { wasShape = -1; }

        // ---------- a whole set in one file. Every included plugin is asked for its state; the answers come within a moment
        void saveSet (const juce::File& to, std::function<void (juce::String)> done) { ask (to, std::move (done)); }
        juce::String loadSet (const juce::File& from)
        {
            auto xml = juce::parseXML (from); if (xml == nullptr || ! xml->hasTagName ("MUSTER")) return "This is not a set.";
            const int token = newToken(); int used[8] {}, given = 0, left = 0; auto* b = side.table(); if (b == nullptr) return "No table.";
            for (auto* e : xml->getChildWithTagNameIterator ("MACHINE"))
            {
                const int kind = juce::jlimit (0, 7, e->getIntAttribute ("kind")); int nth = 0, at = -1; for (int i : members()) if (b->member[i].kind.load() == kind && b->member[i].in.load() != 0 && nth++ == used[kind]) at = i;
                if (at < 0) { ++left; continue; }
                ++used[kind]; juce::MemoryOutputStream data; if (! juce::Base64::convertFromBase64 (data, e->getAllSubText().trim())) { ++left; continue; }
                setFolder().createDirectory(); if (! setPart (token, at).replaceWithData (data.getData(), data.getDataSize())) { ++left; continue; }
                Side::tell (b->member[at], oLoad, token); ++given;
            }
            return juce::String (given) + (given == 1 ? " machine set" : " machines set") + (left > 0 ? ", " + juce::String (left) + " in the file not loaded here" : juce::String());
        }

    private:
        static int newToken() { return 1 + juce::Random::getSystemRandom().nextInt (0x3fffffff); }
        void ask (const juce::File& to, std::function<void (juce::String)> done)
        {
            auto* b = side.table(); if (b == nullptr) return; saving = newToken(); saveTo = to; saved = std::move (done); asked.clear(); patience = 60; setFolder().createDirectory();
            for (int i : members()) if (b->member[i].in.load() != 0) { asked.push_back (i); Side::tell (b->member[i], oSave, saving); }
            if (asked.empty()) { saving = 0; if (saved) saved ("No machine is included."); }
        }
        void collect()
        {
            bool all = true; for (int i : asked) all = all && setPart (saving, i).existsAsFile(); if (! all && --patience > 0) return;
            juce::XmlElement x ("MUSTER"); x.setAttribute ("version", 1); int n = 0;
            for (int i : asked) { juce::MemoryBlock d; const auto f = setPart (saving, i); if (! f.loadFileAsData (d)) continue; f.deleteFile(); const auto& m = side.table()->member[i]; auto* e = x.createNewChildElement ("MACHINE"); e->setAttribute ("kind", m.kind.load()); e->setAttribute ("name", juce::String::fromUTF8 (Side::text (m, m.name, sizeof m.name).c_str())); e->addTextElement (juce::Base64::toBase64 (d.getData(), d.getSize())); ++n; }
            saving = 0; const bool ok = n > 0 && x.writeTo (saveTo); if (saved) saved (ok ? juce::String (n) + (n == 1 ? " machine saved" : " machines saved") + (n < (int) asked.size() ? ", " + juce::String ((int) asked.size() - n) + " did not answer" : juce::String()) : juce::String ("The file could not be written"));
        }
        juce::RangedAudioParameter* param (int which) const { return which >= 0 && which < kShared ? state.getParameter (params[shared[which]].id) : nullptr; }
        void timerCallback() override
        {
            auto* m = side.self(); if (m == nullptr) return;
            side.heartbeat (juce::Time::currentTimeMillis()); side.publish (pattern);
            for (int i = 0; i < kShared; ++i) if (auto* q = param (i)) m->value[i].store (q->getValue());
            { juce::String t; bool d = false; { const juce::SpinLock::ScopedLockType l (trackLock); if (trackDirty) { t = track; trackDirty = false; d = true; } } if (d) side.setTrack (t.toRawUTF8()); }
            keep(); keepLine();
            side.obey ([this] (int what, int a, float x)
            {
                if ((what == oSet || what == oMove) && a == sSwing) pattern.swing.store (juce::jlimit (0, 100, juce::roundToInt (100.0f * x) + (what == oMove ? pattern.swing.load() : 0)));
                else if (what == oSet || what == oMove) { if (auto* q = param (a)) { q->beginChangeGesture(); q->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, x + (what == oMove ? q->getValue() : 0.0f))); q->endChangeGesture(); } }
                else if (what == oCell && a >= 0 && a < steps::kCells) { if (x > 0.5f) pattern.on[a].store (1); else pattern.clearCell (a); }
                else if (what == oMark) pattern.remember (pattern.save());
                else if (what == oWas) { wasLetters = a; wasShape = juce::roundToInt (x); }
                else if (what == oLength) pattern.length.store (juce::jlimit (1, steps::kMax, a));
                else if (what == oRate) pattern.rate.store (juce::jlimit (0, steps::kRates - 1, a));
                else if (what == oSave) { juce::MemoryBlock d; proc.getStateInformation (d); const auto f = setPart (a, index()), t = f.withFileExtension ("tmp"); if (t.replaceWithData (d.getData(), d.getSize())) t.moveFileTo (f); }
                else if (what == oLoad) { juce::MemoryBlock d; const auto f = setPart (a, index()); if (f.loadFileAsData (d)) { f.deleteFile(); const int g = choice; proc.setStateInformation (d.getData(), (int) d.getSize()); keep(); setGroupChoice (g); keepLine(); if (auto* s = side.self()) s->in.store (1); } }
                else { if (what == oRoll || what == oBack) forgetSong(); if (other) other (what, a, x); }
            });
            if (saving != 0) collect();
        }
        int index() const { return (int) (side.self() - side.table()->member); }
        // the order line, "bars:AABA" (bars 0: switched off); empty: none
    public:
        juce::String line() const
        {
            auto* g = side.line(); if (g == nullptr) return {}; const int n = juce::jlimit (0, kSections, g->sections.load()); if (n == 0) return {};
            juce::String s (g->ordered.load()); s << ":"; for (int i = 0; i < n; ++i) s << juce::String::charToString ((juce::juce_wchar) ('A' + juce::jlimit (0, 3, g->section[i].load()))); return s;
        }
        void setLine (const juce::String& s)
        {
            auto* g = side.line(); if (g == nullptr) return; const auto letters = s.fromFirstOccurrenceOf (":", false, false); const int n = juce::jmin (kSections, letters.length());
            for (int i = 0; i < n; ++i) g->section[i].store (juce::jlimit (0, 3, (int) letters[i] - 'A'));
            g->sections.store (n); g->ordered.store (n > 0 ? juce::jlimit (0, 4, s.upToFirstOccurrenceOf (":", false, false).getIntValue()) : 0);
        }
    private:
        void keepLine()
        {
            const auto now = state.state.getProperty ("musterLine").toString();
            if (now != lastLine) { lastLine = now; if (now.isNotEmpty()) setLine (now); return; }
            if (const auto l = line(); l != now) { lastLine = l; state.state.setProperty ("musterLine", l, nullptr); }
        }
        // what the plugin keeps with its session: "group;in;mute;duck;ms;shake;roof", and ";1" when locked against the dice
        void keep()
        {
            auto* m = side.self(); const auto now = state.state.getProperty ("muster").toString();
            if (now != last)
            {   // a session was opened (or one from before there was a Muster)
                last = now; auto t = juce::StringArray::fromTokens (now, ";", ""); auto num = [&] (int i, int lo, int hi, int other) { return i < t.size() && t[i].isNotEmpty() ? juce::jlimit (lo, hi, t[i].getIntValue()) : other; };
                setGroupChoice (num (0, 0, 8, 0)); m->in.store (num (1, 0, 1, 1)); m->mute.store (num (2, 0, 1, 0)); m->duck.store (num (3, 0, 100, 0)); m->duckMs.store (num (4, 20, 1000, 180)); m->shake.store (num (5, 0, 100, 0)); m->roof.store (num (6, 0, 1, 0)); m->lock.store (num (7, 0, 1, 0)); return;
            }
            const int locked = m->lock.load(); const int v[7] = { choice, m->in.load(), m->mute.load(), m->duck.load(), m->duckMs.load(), m->shake.load(), m->roof.load() }; static constexpr int plain[7] = { 0, 1, 0, 0, 180, 0, 0 };
            juce::String s; if (now.isNotEmpty() || locked || ! std::equal (v, v + 7, plain)) { for (int i = 0; i < 7; ++i) s << (i ? ";" : "") << v[i]; if (locked) s << ";1"; }
            if (s != now) { last = s; state.state.setProperty ("muster", s, nullptr); }
        }

        juce::AudioProcessor& proc; juce::AudioProcessorValueTreeState& state; const ParamInfo* params; const int* shared;
        int choice = 0, saving = 0, patience = 0, wasLetters = 0, wasShape = -1; juce::String last, lastLine, track; bool trackDirty = false; juce::SpinLock trackLock; std::vector<int> asked; juce::File saveTo; std::function<void (juce::String)> saved;
        JUCE_DECLARE_NON_COPYABLE (Host)
    };
}}
