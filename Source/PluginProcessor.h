#pragma once

#include "BeatFetcher.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include <atomic>

class KlopBeatPullerProcessor final : public juce::AudioProcessor
{
public:
    KlopBeatPullerProcessor();
    ~KlopBeatPullerProcessor() override;

    // ---- AudioProcessor -------------------------------------------------------
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ---- Beat pulling (message thread) ------------------------------------------
    klop::BeatFetcher& getFetcher() noexcept { return fetcher; }
    juce::String startPull (const juce::String& url);

    /** Picks up a finished job from the fetcher. Returns true if the current beat changed. */
    bool pollFetcher();

    std::optional<klop::FetchResult> getCurrentBeat() const;
    double getDisplayBpm() const;        // detected BPM x user multiplier
    void multiplyDisplayBpm (double factor);

    klop::KeyResult getDisplayKey() const; // detected key or its relative major/minor
    bool isUsingRelativeKey() const;
    void toggleRelativeKey();

    double getHostBpm() const noexcept { return hostBpm.load(); }

    // ---- Preview -------------------------------------------------------------------
    void togglePreview();
    bool isPreviewPlaying() const { return transport.isPlaying(); }

    // ---- Settings (persisted in %APPDATA%\KlopBeatPuller\settings.xml) -----------
    juce::File getToolsDir() const;
    void setToolsDir (const juce::File&);
    juce::File getOutputDir() const;
    void setOutputDir (const juce::File&);
    bool getAutoTrim() const;
    void setAutoTrim (bool);
    juce::File findYtDlp() const;
    juce::File findFfmpeg() const;

private:
    void loadPreviewFile (const juce::File&);
    void setCurrentBeat (const klop::FetchResult&, double multiplier);

    klop::BeatFetcher fetcher;
    int seenResultVersion = 0;

    mutable juce::CriticalSection beatLock;
    std::optional<klop::FetchResult> currentBeat;
    double bpmMultiplier = 1.0;
    bool useRelativeKey = false;
    std::atomic<bool> previewNeedsReload { false };

    std::atomic<double> hostBpm { 0.0 };

    juce::AudioFormatManager formatManager;
    juce::AudioTransportSource transport;
    std::unique_ptr<juce::AudioFormatReaderSource> readerSource;

    std::unique_ptr<juce::PropertiesFile> settings;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KlopBeatPullerProcessor)
};
