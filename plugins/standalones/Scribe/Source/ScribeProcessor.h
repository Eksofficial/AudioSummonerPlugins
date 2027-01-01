#pragma once
#include "SummonerKit/SkSafeClose.h"

#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include <memory>
#include "ScribeName.h"
#include <algorithm>

// Scribe: audio passes through untouched (no processing at all). In Export mode the editor can record what passes
// to a 24-bit WAV, named with the UCS fields. Rename mode works on files and never touches the audio.
class ScribeAudioProcessor : public juce::AudioProcessor
{
public:
    ScribeAudioProcessor();
    ~ScribeAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& l) const override
    {
        return l.getMainInputChannelSet() == l.getMainOutputChannelSet() && ! l.getMainOutputChannelSet().isDisabled();
    }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>& b, juce::MidiBuffer& m) override { processBlock (b, m); }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Scribe"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // Recording (message thread). Returns an error text, or empty when it started.
    juce::String startRecording (const juce::File& folder);
    // Stops, and moves the take to `finalName` (no extension) in the same folder; never overwrites. Returns the file.
    juce::File stopRecording (const juce::String& finalName);
    // the track's format changed and ended the take: it is written, and waits for its name (the window gives it one)
    bool takeWaiting() const { return waiting.load(); }
    juce::String takeWarning;                             // set by stopRecording: what is wrong with the file, or empty
    float peakLevel() const { return peak.load(); }       // 0..1, for the meter
    bool isRecording() const { return recording.load(); }
    double recordedSeconds() const { return (double) recordedSamples.load() / juce::jmax (1.0, takeRate.load()); }

    // What the editor shows and the state saves.
    scribe::Fields fields;
    juce::String outputFolder;
    juce::String userPreset;                              // your preset of name fields last saved or loaded ("" = none)
    int mode = 0;                       // 0 rename, 1 export
    int takeCounter = 0;
    bool writeMeta = true;              // put the UCS fields in the file as iXML
    std::vector<std::string> recent;    // last categories used, newest first (remembered between sessions)
    void noteRecent (const std::string& id)
    {
        recent.erase (std::remove (recent.begin(), recent.end(), id), recent.end());
        recent.insert (recent.begin(), id);
        if (recent.size() > 8) recent.resize (8);
        saveRemembered();
    }

    // Creator ID and Source ID are remembered across sessions in a small settings file.
    void loadRemembered();
    void saveRemembered() const;

private:
    void closeWriter();
    bool push (const float* const* data, int numCh, int n);
    std::atomic<bool> waiting { false };
    std::atomic<juce::int64> lostSamples { 0 };
    std::atomic<double> takeRate { 44100.0 };
    int takeChannels = 0;
    static juce::File settingsFile();
    juce::TimeSliceThread writerThread { "Scribe writer" };
    std::unique_ptr<juce::AudioFormatWriter::ThreadedWriter> writer;
    juce::SpinLock writerLock;
    juce::File tempFile;
    std::atomic<float> peak { 0.0f };
    std::atomic<bool> recording { false };
    std::atomic<juce::int64> recordedSamples { 0 };
    std::atomic<double> sampleRateHz { 44100.0 };
};
