#pragma once

#include "BpmDetector.h"
#include "KeyDetector.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

#include <atomic>
#include <optional>

namespace klop
{

struct FetchResult
{
    juce::String title;
    juce::String sourceUrl;
    juce::File wavFile;
    juce::File mp3File;
    BpmResult bpm;
    KeyResult key;
    double startOffsetMs = 0.0; // >0 trimmed from the front, <0 silence padded
};

/**
    Background job: URL -> yt-dlp (best audio, extracted to WAV) -> BPM & key
    analysis -> ffmpeg WAV->MP3 320k -> "<title> [<bpm> BPM - <key>].wav/.mp3"
    in the output folder.

    All public methods are thread-safe. The UI polls getStatus() on a timer.
*/
class BeatFetcher : private juce::Thread
{
public:
    struct Config
    {
        juce::File ytDlp;
        juce::File ffmpeg;
        juce::File outputDir;
        bool autoTrim = true; // cut/pad the front so the first beat is at sample 0
    };

    enum class State { idle, downloading, converting, analysing, encoding, done, failed, cancelled };

    struct Status
    {
        State state = State::idle;
        double progress = 0.0;  // 0..1
        juce::String message;
        int resultVersion = 0;  // bumps on each successful job
    };

    BeatFetcher();
    ~BeatFetcher() override;

    /** Returns an error message, or empty on success (job started). */
    juce::String start (const juce::String& url, const Config& config);
    void cancel();
    bool isBusy() const;

    Status getStatus() const;
    std::optional<FetchResult> getLatestResult() const;

    static bool isSupportedUrl (const juce::String& url);

private:
    void run() override;
    bool runJob (juce::String& error);

    /** Runs a process, feeding each output line to onLine. Returns exit code, or -1 if it
        could not start / was cancelled. Keeps the last lines in tail for error reports. */
    int runProcess (const juce::StringArray& args, const std::function<void (const juce::String&)>& onLine,
                    juce::StringArray& tail);

    void setStatus (State, double progress, const juce::String& message);

    static bool writeAlignedWav (const juce::AudioBuffer<float>& audio, double sampleRate, int bitsPerSample,
                                 juce::int64 startSample, const juce::File& destination);

    mutable juce::CriticalSection lock;
    Status status;
    std::optional<FetchResult> latest;

    // job inputs (written by start() before the thread runs)
    juce::String jobUrl;
    Config jobConfig;

    juce::CriticalSection processLock;
    juce::ChildProcess* currentProcess = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BeatFetcher)
};

} // namespace klop
