#include "ColosseumProcessor.h"
#include "ColosseumStandins.h"
#include "SkRender.h"

using namespace col;

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ColosseumProcessor(); }

namespace
{
    std::string str (const juce::String& s) { return s.toStdString(); }        // UTF-8
    juce::String jstr (const std::string& s) { return juce::String::fromUTF8 (s.c_str(), (int) s.size()); }

    juce::File dropFolder() { return sk::render::renderFolder ("Colosseum").getParentDirectory().getSiblingFile ("Colosseum").getChildFile ("Dropped files"); }

    // files some programs only lend for the drag (they delete them afterwards)
    bool isTemporary (const juce::File& f) { return f.isAChildOf (juce::File::getSpecialLocation (juce::File::tempDirectory)); }

    // decodes at most kMaxSeconds
    std::shared_ptr<const Sample> decode (juce::AudioFormatManager& fm, const juce::File& f, juce::String& note, bool& missing)
    {
        missing = ! f.existsAsFile();
        if (missing) { note = "This file is no longer there."; return nullptr; }
        std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (f));
        if (r == nullptr) { note = "This file cannot be read: it is not a sound format Colosseum knows (WAV, AIFF, FLAC, OGG, MP3), or it is damaged."; return nullptr; }
        if (r->sampleRate < 1000.0 || r->lengthInSamples < 2) { note = "This file has no sound in it."; return nullptr; }
        const int ch = (int) juce::jlimit (1u, 2u, r->numChannels);
        const auto most = (juce::int64) (kMaxSeconds * r->sampleRate);
        const int n = (int) juce::jmin (r->lengthInSamples, most);
        juce::AudioBuffer<float> b (juce::jmax (ch, (int) juce::jmin (8u, r->numChannels)), n);
        r->read (&b, 0, n, 0, true, true);
        if (r->numChannels > 2)
        {
            // more than two channels: folded to mono, all of them (a surround recording has no one right pair)
            const int c = b.getNumChannels(); for (int k = 1; k < c; ++k) b.addFrom (0, 0, b, k, 0, n);
            b.applyGain (0, 0, n, 1.0f / std::sqrt ((float) c)); note = juce::String (r->numChannels) + " channels, folded to one.";
        }
        const bool stereo = r->numChannels == 2;
        if (b.getMagnitude (0, 0, n) < 1.0e-5f && (! stereo || b.getMagnitude (1, 0, n) < 1.0e-5f)) { note = "This file is silent."; return nullptr; }
        if (r->lengthInSamples > most) { b.applyGainRamp (n - juce::jmin (n, (int) (0.05 * r->sampleRate)), juce::jmin (n, (int) (0.05 * r->sampleRate)), 1.0f, 0.0f); note = "Only the first " + juce::String ((int) kMaxSeconds) + " seconds are used."; }
        auto s = makeSample (b.getReadPointer (0), stereo ? b.getReadPointer (1) : nullptr, n, r->sampleRate);
        if (s == nullptr) note = "This file has no sound in it.";
        return s;
    }
}

//==============================================================================
void ColosseumProcessor::Loader::run()
{
    if (! haveStandins) { lib.setStandins (allStandins()); lib.publish(); haveStandins = true; }
    juce::AudioFormatManager fm; fm.registerBasicFormats();
    auto published = juce::Time::getMillisecondCounter();
    while (! threadShouldExit())
    {
        juce::File folder; { const juce::ScopedLock sl (lock); folder = searchIn; searchIn = juce::File(); }
        if (folder != juce::File()) search (folder);
        std::uint32_t id = 0; std::string path;
        if (! lib.nextToLoad (id, path)) { lib.publish(); wait (-1); continue; }
        juce::File f = juce::File::isAbsolutePath (jstr (path)) ? juce::File (jstr (path)) : juce::File();
        std::string moved; juce::String note; bool missing = false;
        if (f.existsAsFile() && isTemporary (f))
        {
            // it would be gone by the next session: keep a copy
            auto to = dropFolder().getChildFile (f.getFileName());
            if (! (to.existsAsFile() && to.getSize() == f.getSize() && to.hasIdenticalContentTo (f)))
            {
                to = to.getNonexistentSibling(); to.getParentDirectory().createDirectory();
                if (! f.copyFileTo (to)) to = juce::File();
            }
            if (to != juce::File()) { f = to; moved = str (to.getFullPathName()); note = "It came from a temporary folder, so Colosseum keeps a copy."; }
            else note = "It is in a temporary folder and could not be copied: it may be gone when you open the session again.";
        }
        juce::String more; auto s = decode (fm, f, more, missing);
        if (more.isNotEmpty()) note = note.isEmpty() || s == nullptr ? more : note + " " + more;
        lib.finish (id, s != nullptr ? Status::ready : missing ? Status::missing : Status::failed, s, str (note), moved);
        if (juce::Time::getMillisecondCounter() - published > 200) { lib.publish(); published = juce::Time::getMillisecondCounter(); }
    }
}

void ColosseumProcessor::Loader::search (const juce::File& folder)
{
    std::map<juce::String, juce::File> found; int looked = 0; bool tooMany = false;
    for (const auto& it : juce::RangedDirectoryIterator (folder, true, "*", juce::File::findFiles, juce::File::FollowSymlinks::noCycles))
    {
        if (threadShouldExit()) return;
        if (++looked > 400000) { tooMany = true; break; }
        found.emplace (it.getFile().getFileName().toLowerCase(), it.getFile());
    }
    int back = 0, still = 0;
    for (const auto& lane : lib.snapshot()) for (const auto& e : lane) if (e.status == Status::missing)
    {
        const auto k = found.find (jstr (e.name).toLowerCase());
        if (k != found.end()) { lib.finish (e.id, Status::loading, nullptr, "", str (k->second.getFullPathName())); ++back; } else ++still;
    }
    const juce::ScopedLock sl (lock);
    said = juce::String (back) + (back == 1 ? " file found" : " files found") + (still > 0 ? ", " + juce::String (still) + " still missing" : juce::String()) + (tooMany ? " (that folder is very large: only part of it was searched)" : "") + ".";
}

//==============================================================================
ColosseumProcessor::ColosseumProcessor() : loader (library())
{
    addListener (this);
    loader.wake();
}

ColosseumProcessor::~ColosseumProcessor()
{
    sk::closeEditorFirst (*this);
    removeListener (this);
    loader.stopThread (8000);
}

void ColosseumProcessor::processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer& m)
{
    // a bounce that starts right after the session opens waits for the files; playing live never waits
    if (isNonRealtime() && library().numLoading() > 0)
        for (int i = 0; i < 6000 && (library().numLoading() > 0 || i == 0); ++i) juce::Thread::sleep (5);
    Base::processBlock (b, m);
}

//==============================================================================
// The session keeps the files' places, not their sound (docs/COLOSSEUM.md says why), and every layer's take.
void ColosseumProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    Base::getStateInformation (dest);
    if (std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (dest.getData(), (int) dest.getSize())); xml != nullptr)
    {
        xml->setAttribute ("containers", jstr (library().toText()));
        const auto t = takes(); juce::StringArray a; for (int l = 0; l < kLanes; ++l) { a.add (juce::String ((juce::int64) t.seed[l])); a.add (juce::String ((juce::int64) t.take[l])); }
        xml->setAttribute ("takes", a.joinIntoString (" "));
        dest.reset(); copyXmlToBinary (*xml, dest);
    }
}

void ColosseumProcessor::setStateInformation (const void* data, int size)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, size));
    if (xml == nullptr) return;
    replaying = true; Base::setStateInformation (data, size); replaying = false;
    if (! xml->hasAttribute ("containers")) return;
    if (library().fromText (str (xml->getStringAttribute ("containers")))) library().publish();
    state->state.removeProperty ("containers", nullptr); state->state.removeProperty ("takes", nullptr);   // (kept here, not in the kit's tree)
    const auto a = juce::StringArray::fromTokens (xml->getStringAttribute ("takes"), " ", "");
    if (a.size() == 2 * kLanes)
    {
        Takes t; for (int l = 0; l < kLanes; ++l) { t.seed[l] = (std::uint32_t) a[2 * l].getLargeIntValue(); t.take[l] = (std::uint32_t) a[2 * l + 1].getLargeIntValue(); }
        engineForUi().restoreTakes ((std::uint32_t) xml->getIntAttribute ("seed"), t);
    }
    undo.clear(); redo.clear(); touched.clear();
    loader.wake();
}

void ColosseumProcessor::edited()
{
    library().publish(); loader.wake();
    updateHostDisplay (juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged (true));
}

//==============================================================================
void ColosseumProcessor::beforeFiles (Step& s) const { s.hasFiles = true; s.files = library().snapshot(); }

ColosseumProcessor::Dropped ColosseumProcessor::addFiles (int lane, const juce::StringArray& paths)
{
    Dropped d; std::vector<std::string> ok;
    auto one = [&] (const juce::File& f, bool named)
    {
        if (sk::render::isAudioFile (f.getFullPathName())) ok.push_back (str (f.getFullPathName()));
        else if (named) { ++d.notAudio; if (d.firstBad.isEmpty()) d.firstBad = f.getFileName(); }
    };
    for (const auto& p : paths)
    {
        const juce::File f (p);
        if (f.isDirectory()) { ++d.folders; auto in = f.findChildFiles (juce::File::findFiles, false); in.sort(); for (const auto& x : in) one (x, false); }
        else one (f, true);
    }
    flushGestures(); Step s; beforeFiles (s);
    const auto r = library().add (lane, ok); d.added = r.added; d.duplicates = r.duplicates; d.overLimit = r.overLimit;
    if (d.added > 0) { push (std::move (s)); edited(); }
    return d;
}
void ColosseumProcessor::removeFile (int lane, std::uint32_t id) { flushGestures(); Step s; beforeFiles (s); library().remove (lane, id); push (std::move (s)); edited(); }
void ColosseumProcessor::clearLane (int lane) { flushGestures(); Step s; beforeFiles (s); if (s.files[(size_t) lane].empty()) return; library().clear (lane); push (std::move (s)); edited(); }
void ColosseumProcessor::findMissing (const juce::File& folder) { loader.find (folder); }
juce::String ColosseumProcessor::loaderMessage() { return loader.message(); }

bool ColosseumProcessor::saveSet (const juce::File& f) const { return f.replaceWithText (jstr (library().toText()), false, false, "\n"); }
bool ColosseumProcessor::loadSet (const juce::File& f)
{
    flushGestures(); Step s; beforeFiles (s);
    if (! library().fromText (str (f.loadFileAsString().replace ("\r\n", "\n")))) return false;
    push (std::move (s)); edited(); return true;
}

void ColosseumProcessor::rerollTakes()
{
    flushGestures(); Step s; s.hasTakes = true; s.takes = takes(); s.seed = currentSeed(); push (std::move (s));
    postEvent (Dsp::evReroll);
}
void ColosseumProcessor::typeSeed (int n)
{
    flushGestures(); Step s; s.hasTakes = true; s.takes = takes(); s.seed = currentSeed(); push (std::move (s));
    // a typed seed always starts from its first take, also when it is the seed that is already there
    const auto k = (unsigned int) juce::jlimit (0, 0x3fffffff, n) * 2u + 1u;
    auto t = takes(); for (int l = 0; l < kLanes; ++l) if (getParam (pLock + l) < 0.5f) { t.seed[l] = k; t.take[l] = 0; }
    setSeed (k); engineForUi().restoreTakes (k, t);
}

//==============================================================================
void ColosseumProcessor::push (Step s)
{
    undo.push_back (std::move (s)); redo.clear();
    while (undo.size() > 200) undo.pop_front();
}
// (gestures come from the window, on the message thread; a host that sends one from elsewhere is left out)
void ColosseumProcessor::audioProcessorParameterChangeGestureBegin (juce::AudioProcessor*, int i)
{
    if (replaying || ! juce::MessageManager::existsAndIsCurrentThread() || i < 0 || i >= getParameters().size()) return;
    ++openGestures; const auto* p = getParameters()[i]; touched.emplace (i, p->getValue());      // the first value of the step stays
}
void ColosseumProcessor::audioProcessorParameterChangeGestureEnd (juce::AudioProcessor*, int)
{
    if (replaying || ! juce::MessageManager::existsAndIsCurrentThread()) return;
    openGestures = juce::jmax (0, openGestures - 1);
}
void ColosseumProcessor::flushGestures()
{
    if (openGestures > 0 || touched.empty()) return;
    Step s; for (const auto& t : touched) { const float now = getParameters()[t.first]->getValue(); if (std::abs (now - t.second) > 1.0e-7f) s.params.push_back ({ t.first, { t.second, now } }); }
    touched.clear();
    if (! s.params.empty()) push (std::move (s));
}
void ColosseumProcessor::step (bool back)
{
    flushGestures();
    auto& from = back ? undo : redo; auto& to = back ? redo : undo;
    if (from.empty()) return;
    Step s = std::move (from.back()); from.pop_back();
    replaying = true;
    for (const auto& c : s.params) if (auto* p = getParameters()[c.first]) { p->beginChangeGesture(); p->setValueNotifyingHost (back ? c.second.first : c.second.second); p->endChangeGesture(); }
    replaying = false;
    if (s.hasFiles) { auto now = library().snapshot(); library().restore (s.files); s.files = std::move (now); edited(); }
    if (s.hasTakes)
    {
        const auto now = takes(); const auto seedNow = currentSeed();
        if (s.seed != seedNow) setSeed (s.seed);
        engineForUi().restoreTakes (s.seed, s.takes); s.takes = now; s.seed = seedNow;
    }
    to.push_back (std::move (s));
}
