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
    if (recording.load()) stopRecording ("Scribe take");
    writerThread.stopThread (2000);
}

void ScribeAudioProcessor::prepareToPlay (double sr, int) { sampleRateHz = sr; }

void ScribeAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    // the audio is never changed; the meter and the recorder only read it
    float m = 0.0f;
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch) m = juce::jmax (m, buffer.getMagnitude (ch, 0, buffer.getNumSamples()));
    peak = juce::jmax (m, peak.load() * 0.85f);
    if (! recording.load()) return;
    const juce::SpinLock::ScopedTryLockType lock (writerLock);
    if (lock.isLocked() && writer != nullptr)
    {
        if (sk::guard::bad (buffer.getArrayOfReadPointers(), buffer.getNumChannels(), buffer.getNumSamples()))
        {
            // a NaN / Inf in the audio is recorded as silence (the copy is made only now, when it happens; the audio itself is not changed)
            juce::AudioBuffer<float> tmp (buffer.getNumChannels(), buffer.getNumSamples());
            for (int c = 0; c < tmp.getNumChannels(); ++c) tmp.copyFrom (c, 0, buffer, c, 0, buffer.getNumSamples());
            sk::guard::clean (tmp.getArrayOfWritePointers(), tmp.getNumChannels(), tmp.getNumSamples());
            writer->write (tmp.getArrayOfReadPointers(), tmp.getNumSamples());
        }
        else writer->write (buffer.getArrayOfReadPointers(), buffer.getNumSamples());
        recordedSamples += buffer.getNumSamples();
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
    recordedSamples = 0;
    { const juce::SpinLock::ScopedLockType l (writerLock); writer = std::move (threaded); }
    recording = true;
    return {};
}

juce::File ScribeAudioProcessor::stopRecording (const juce::String& finalName)
{
    recording = false;
    { const juce::SpinLock::ScopedLockType l (writerLock); writer.reset(); }   // flushes and closes the file
    if (! tempFile.existsAsFile()) return {};
    // never overwrite: a clash gets " (2)" and so on
    const auto target = tempFile.getParentDirectory().getNonexistentChildFile (finalName, ".wav", false);
    tempFile.moveFileTo (target);
    ++takeCounter;
    return target;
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
    }
}

juce::AudioProcessorEditor* ScribeAudioProcessor::createEditor() { return new ScribeEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ScribeAudioProcessor(); }
