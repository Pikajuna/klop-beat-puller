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
    bool producesMidi() const override { return true; }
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

    /** Queues a 7-note MIDI scale burst on the plugin's MIDI output (for Auto-Tune Learn Scale). */
    bool sendKeyToAutoTune();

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

    // Lock-free MIDI scale burst trigger (message thread -> audio thread)
    std::atomic<juce::uint32> pendingMidiScaleToken { 0 };
    juce::uint32 midiSendCounter = 0;

    // Audio-thread-only state for emitting the 7-note scale burst
    struct MidiScaleBurst
    {
        juce::uint32 lastToken = 0;
        bool active = false;
        std::array<int, 7> notes {};
        std::array<bool, 7> onSent {};
        std::array<bool, 7> offSent {};
        juce::int64 elapsedSamples = 0;
        juce::int64 stepSamples = 1102;
        juce::int64 holdSamples = 3528;
    };
    MidiScaleBurst midiBurst;
    double currentSampleRate = 44100.0;

    juce::AudioFormatManager formatManager;
    juce::AudioTransportSource transport;
    std::unique_ptr<juce::AudioFormatReaderSource> readerSource;

    std::unique_ptr<juce::PropertiesFile> settings;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KlopBeatPullerProcessor)
};
