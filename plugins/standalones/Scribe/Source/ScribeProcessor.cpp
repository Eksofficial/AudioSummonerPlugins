#include "ScribeProcessor.h"
#include "SummonerKit/SkGuard.h"
#include "ScribeEditor.h"

ScribeAudioProcessor::ScribeAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    writerThread.startThread();
    loadRemembered();
}

ScribeAudioProcessor::~ScribeAudioProcessor()
{
    sk::closeEditorFirst (*this);
    if (recording.load() || waiting.load()) stopRecording ("Scribe take");
    writerThread.stopThread (2000);
}

void ScribeAudioProcessor::prepareToPlay (double sr, int)
{
    // a take has one format: when the track's changes, the take ends here, complete, and waits for its name
    if (recording.load() && (std::abs (sr - takeRate.load()) > 0.5 || getTotalNumInputChannels() != takeChannels))
    {
        closeWriter();
        waiting = true;
    }
    sampleRateHz = sr;
}

void ScribeAudioProcessor::closeWriter()
{
    recording = false;
    std::unique_ptr<juce::AudioFormatWriter::ThreadedWriter> w;
    { const juce::SpinLock::ScopedLockType l (writerLock); w = std::move (writer); }
    w.reset();                                            // flushes and closes the file
}

// Hands audio to the writer's queue. A render faster than real time fills the queue faster than the disk empties it: there it waits.
bool ScribeAudioProcessor::push (const float* const* data, int numCh, int n)
{
    const float* part[64];
    const int nc = juce::jmin (numCh, 64);
    for (int done = 0; done < n;)
    {
        const int len = juce::jmin (4096, n - done);
        for (int c = 0; c < nc; ++c) part[c] = data[c] + done;
        bool ok = writer->write (part, len);
        for (int tries = 0; ! ok && isNonRealtime() && recording.load() && tries < 10000; ++tries)
        {
            juce::Thread::sleep (1);
            ok = writer->write (part, len);
        }
        if (ok) recordedSamples += len; else lostSamples += len;
        done += len;
    }
    return true;
}

void ScribeAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    // the audio is never changed; the meter and the recorder only read it
    float m = 0.0f;
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch) m = juce::jmax (m, buffer.getMagnitude (ch, 0, buffer.getNumSamples()));
    if (! std::isfinite (m)) m = 0.0f;
    peak = juce::jmax (m, peak.load() * 0.85f);
    if (! recording.load()) return;
    const juce::SpinLock::ScopedTryLockType lock (writerLock);
    if (lock.isLocked() && writer != nullptr && buffer.getNumChannels() >= takeChannels)
    {
        if (sk::guard::bad (buffer.getArrayOfReadPointers(), buffer.getNumChannels(), buffer.getNumSamples()))
        {
            // a NaN / Inf in the audio is recorded as silence (the copy is made only now, when it happens; the audio itself is not changed)
            juce::AudioBuffer<float> tmp (takeChannels, buffer.getNumSamples());
            for (int c = 0; c < tmp.getNumChannels(); ++c) tmp.copyFrom (c, 0, buffer, c, 0, buffer.getNumSamples());
            sk::guard::clean (tmp.getArrayOfWritePointers(), tmp.getNumChannels(), tmp.getNumSamples());
            push (tmp.getArrayOfReadPointers(), takeChannels, tmp.getNumSamples());
        }
        else push (buffer.getArrayOfReadPointers(), takeChannels, buffer.getNumSamples());
    }
}

juce::File ScribeAudioProcessor::settingsFile()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
        .getChildFile ("Audio Summoner").getChildFile ("Scribe.settings");
}

void ScribeAudioProcessor::loadRemembered()
{
    if (auto xml = juce::XmlDocument::parse (settingsFile()))
    {
        fields.creatorId = xml->getStringAttribute ("creator").toStdString();
        fields.sourceId = xml->getStringAttribute ("source").toStdString();
        outputFolder = xml->getStringAttribute ("folder");
        recent.clear();
        for (auto& id : juce::StringArray::fromTokens (xml->getStringAttribute ("recent"), ",", ""))
            if (sk::ucs::find (id.toStdString()) >= 0) recent.push_back (id.toStdString());
    }
}

void ScribeAudioProcessor::saveRemembered() const
{
    juce::XmlElement xml ("Scribe");
    xml.setAttribute ("creator", juce::String (fields.creatorId));
    xml.setAttribute ("source", juce::String (fields.sourceId));
    xml.setAttribute ("folder", outputFolder);
    juce::StringArray r;
    for (auto& id : recent) r.add (juce::String (id));
    xml.setAttribute ("recent", r.joinIntoString (","));
    const auto f = settingsFile();
    f.getParentDirectory().createDirectory();
    xml.writeTo (f);
}

juce::String ScribeAudioProcessor::startRecording (const juce::File& folder)
{
    if (recording.load()) return {};
    if (waiting.load()) stopRecording ("Scribe take");
    if (! folder.isDirectory() && ! folder.createDirectory().wasOk()) return "Cannot use that output folder.";
    tempFile = folder.getNonexistentChildFile ("Scribe recording", ".wav", false);
    std::unique_ptr<juce::FileOutputStream> stream (tempFile.createOutputStream());
    if (stream == nullptr) return "Cannot write to that output folder.";

    juce::WavAudioFormat wav;
    const int ch = juce::jmax (1, getTotalNumInputChannels());
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (stream.get(), sampleRateHz.load(), (unsigned) ch, 24, {}, 0));
    if (w == nullptr) return "Cannot start the WAV writer.";
    stream.release();                              // the writer owns the stream now
    auto threaded = std::make_unique<juce::AudioFormatWriter::ThreadedWriter> (w.release(), writerThread, 32768);
    recordedSamples = 0; lostSamples = 0;
    takeChannels = ch; takeRate = sampleRateHz.load();
    { const juce::SpinLock::ScopedLockType l (writerLock); writer = std::move (threaded); }
    recording = true;
    return {};
}

juce::File ScribeAudioProcessor::stopRecording (const juce::String& finalName)
{
    closeWriter();
    waiting = false;
    takeWarning.clear();
    if (! tempFile.existsAsFile()) return {};
    // never overwrite: a clash gets " (2)" and so on
    // does the file hold everything that was sent? (a full disk, or a disk too slow for the track)
    {
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatReader> r (wav.createReaderFor (tempFile.createInputStream().release(), true));
        const auto got = r != nullptr ? r->lengthInSamples : 0;
        const auto want = recordedSamples.load() + lostSamples.load();
        if (got < want)
            takeWarning = "The file holds " + juce::String ((double) got / takeRate.load(), 1) + " s of " + juce::String ((double) want / takeRate.load(), 1) + " s: the disk is full or too slow.";
    }
    // most file systems stop at 255 bytes
    juce::String stem = finalName;
    while (stem.isNotEmpty() && stem.getNumBytesAsUTF8() > 235) stem = stem.dropLastCharacters (1);
    const auto target = tempFile.getParentDirectory().getNonexistentChildFile (stem, ".wav", false);
    ++takeCounter;
    if (tempFile.moveFileTo (target)) return target;
    takeWarning = "It could not be renamed. " + takeWarning;
    return tempFile;
}

void ScribeAudioProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    juce::XmlElement xml ("ScribeState");
    xml.setAttribute ("mode", mode);
    xml.setAttribute ("cat", juce::String (fields.catId));
    xml.setAttribute ("userCat", juce::String (fields.userCategory));
    xml.setAttribute ("vendorCat", juce::String (fields.vendorCategory));
    xml.setAttribute ("fx", juce::String (fields.fxName));
    xml.setAttribute ("creator", juce::String (fields.creatorId));
    xml.setAttribute ("source", juce::String (fields.sourceId));
    xml.setAttribute ("userData", juce::String (fields.userData));
    xml.setAttribute ("numbering", fields.numbering);
    xml.setAttribute ("start", fields.startNumber);
    xml.setAttribute ("digits", fields.digits);
    xml.setAttribute ("folder", outputFolder);
    xml.setAttribute ("take", takeCounter);
    xml.setAttribute ("meta", writeMeta);
    xml.setAttribute ("desc", juce::String (fields.description));
    xml.setAttribute ("keys", juce::String (fields.keywords));
    xml.setAttribute ("preset", userPreset);
    copyXmlToBinary (xml, dest);
}

void ScribeAudioProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
    {
        mode = xml->getIntAttribute ("mode", 0);
        fields.catId = xml->getStringAttribute ("cat").toStdString();
        fields.userCategory = xml->getStringAttribute ("userCat").toStdString();
        fields.vendorCategory = xml->getStringAttribute ("vendorCat").toStdString();
        fields.fxName = xml->getStringAttribute ("fx").toStdString();
        if (xml->getStringAttribute ("creator").isNotEmpty()) fields.creatorId = xml->getStringAttribute ("creator").toStdString();
        if (xml->getStringAttribute ("source").isNotEmpty()) fields.sourceId = xml->getStringAttribute ("source").toStdString();
        fields.userData = xml->getStringAttribute ("userData").toStdString();
        fields.numbering = xml->getBoolAttribute ("numbering", true);
        fields.startNumber = xml->getIntAttribute ("start", 1);
        fields.digits = xml->getIntAttribute ("digits", 2);
        outputFolder = xml->getStringAttribute ("folder");
        takeCounter = xml->getIntAttribute ("take", 0);
        writeMeta = xml->getBoolAttribute ("meta", true);
        fields.description = xml->getStringAttribute ("desc").toStdString();
        fields.keywords = xml->getStringAttribute ("keys").toStdString();
        userPreset = xml->getStringAttribute ("preset");
    }
}

juce::AudioProcessorEditor* ScribeAudioProcessor::createEditor() { return new ScribeEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ScribeAudioProcessor(); }
