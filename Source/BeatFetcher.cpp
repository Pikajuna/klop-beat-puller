#include "BeatFetcher.h"
#include "BeatAligner.h"
#include "ToolLocator.h"

#include <juce_audio_formats/juce_audio_formats.h>

namespace klop
{
namespace
{
/** Strips ANSI escapes and pulls the first number out of e.g. "PROG  42.3%". */
double parsePercent (const juce::String& s)
{
    juce::String clean;
    for (int i = 0; i < s.length(); ++i)
    {
        if (s[i] == 0x1b) // skip ESC [ ... letter
        {
            while (i < s.length() && ! juce::CharacterFunctions::isLetter (s[i]))
                ++i;
            continue;
        }
        clean += s[i];
    }

    const auto number = clean.fromFirstOccurrenceOf ("PROG", false, false)
                             .trim()
                             .initialSectionContainingOnly ("0123456789.");
    return number.isEmpty() ? -1.0 : number.getDoubleValue();
}

juce::String makeSafeTitle (juce::String title)
{
    title = title.replaceCharacters ("\r\n\t", "   ").trim();
    title = juce::File::createLegalFileName (title).trim();
    while (title.endsWithChar ('.'))
        title = title.dropLastCharacters (1).trim();
    if (title.length() > 90)
        title = title.substring (0, 90).trim();
    return title.isEmpty() ? juce::String ("beat") : title;
}

/** Picks "<stem>", "<stem> (2)", ... so that neither .wav nor .mp3 exists yet. */
juce::String uniqueStem (const juce::File& dir, const juce::String& stem)
{
    for (int n = 1;; ++n)
    {
        const auto candidate = n == 1 ? stem : stem + " (" + juce::String (n) + ")";
        if (! dir.getChildFile (candidate + ".wav").exists() && ! dir.getChildFile (candidate + ".mp3").exists())
            return candidate;
    }
}
} // namespace

BeatFetcher::BeatFetcher() : juce::Thread ("Klop beat fetcher") {}

BeatFetcher::~BeatFetcher()
{
    cancel();
    stopThread (15000);
}

bool BeatFetcher::isSupportedUrl (const juce::String& url)
{
    const auto u = url.trim().toLowerCase();
    return (u.startsWith ("https://") || u.startsWith ("http://")) && ! u.containsAnyOf (" \t\r\n\"");
}

juce::String BeatFetcher::start (const juce::String& url, const Config& config)
{
    if (isThreadRunning())
        return "Already pulling a beat - cancel it first.";
    if (! isSupportedUrl (url))
        return "Paste a full link, e.g. https://www.youtube.com/watch?v=...";
    if (! config.ytDlp.existsAsFile())
        return "yt-dlp.exe not found. Install it (winget install yt-dlp.yt-dlp) or set the tools folder.";
    if (! config.ffmpeg.existsAsFile())
        return "ffmpeg.exe not found. Install it (winget install Gyan.FFmpeg) or set the tools folder.";

    jobUrl = url.trim();
    jobConfig = config;
    setStatus (State::downloading, 0.0, "Starting yt-dlp...");
    startThread();
    return {};
}

void BeatFetcher::cancel()
{
    signalThreadShouldExit();
    const juce::ScopedLock sl (processLock);
    if (currentProcess != nullptr)
        currentProcess->kill();
}

bool BeatFetcher::isBusy() const { return isThreadRunning(); }

BeatFetcher::Status BeatFetcher::getStatus() const
{
    const juce::ScopedLock sl (lock);
    return status;
}

std::optional<FetchResult> BeatFetcher::getLatestResult() const
{
    const juce::ScopedLock sl (lock);
    return latest;
}

void BeatFetcher::setStatus (State s, double progress, const juce::String& message)
{
    const juce::ScopedLock sl (lock);
    status.state = s;
    status.progress = progress;
    status.message = message;
}

void BeatFetcher::run()
{
    juce::String error;
    const bool ok = runJob (error);

    if (threadShouldExit())
        setStatus (State::cancelled, 0.0, "Cancelled.");
    else if (! ok)
        setStatus (State::failed, 0.0, error);
}

bool BeatFetcher::runJob (juce::String& error)
{
    const auto jobDir = tools::appDataDir().getChildFile ("jobs").getChildFile (juce::String (juce::Time::currentTimeMillis()));
    if (! jobDir.createDirectory())
    {
        error = "Could not create work folder " + jobDir.getFullPathName();
        return false;
    }

    struct Cleanup
    {
        juce::File dir;
        ~Cleanup() { dir.deleteRecursively(); }
    } cleanup { jobDir };

    // ---- 1. download + extract to WAV --------------------------------------
    const auto titleFile = jobDir.getChildFile ("title.txt");
    juce::StringArray args {
        jobConfig.ytDlp.getFullPathName(),
        "--no-playlist",
        "--newline",
        "--color", "never",
        "--windows-filenames",
        "-f", "bestaudio/best",
        "-x", "--audio-format", "wav",
        "--ffmpeg-location", jobConfig.ffmpeg.getParentDirectory().getFullPathName(),
        "--print-to-file", "after_move:%(title)s", titleFile.getFullPathName(),
        "--progress-template", "download:PROG %(progress._percent_str)s",
        "-P", jobDir.getFullPathName(),
        "-o", "audio.%(ext)s",
        "--", jobUrl
    };

    juce::StringArray tail;
    const int ytExit = runProcess (args, [this] (const juce::String& line)
    {
        if (line.startsWith ("PROG"))
        {
            const double pct = parsePercent (line);
            if (pct >= 0.0)
                setStatus (State::downloading, 0.75 * pct / 100.0, "Downloading... " + juce::String (pct, 1) + "%");
        }
        else if (line.startsWith ("[ExtractAudio]"))
        {
            setStatus (State::converting, 0.8, "Converting to WAV...");
        }
    }, tail);

    if (threadShouldExit())
        return false;

    const auto wavTemp = jobDir.getChildFile ("audio.wav");
    if (ytExit != 0 || ! wavTemp.existsAsFile())
    {
        juce::String detail;
        for (const auto& l : tail)
            if (l.containsIgnoreCase ("ERROR"))
                detail = l;
        if (detail.isEmpty() && ! tail.isEmpty())
            detail = tail[tail.size() - 1];
        error = "yt-dlp failed (exit " + juce::String (ytExit) + "): " + detail.trim();
        return false;
    }

    const auto title = makeSafeTitle (titleFile.loadFileAsString().upToFirstOccurrenceOf ("\n", false, false));

    // ---- 2. decode, BPM, beat start ----------------------------------------
    setStatus (State::analysing, 0.85, "Detecting BPM...");

    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (wavTemp));
    if (reader == nullptr)
    {
        error = "Could not read the downloaded audio.";
        return false;
    }

    const double sampleRate = reader->sampleRate;
    const int numChannels = (int) reader->numChannels;
    const auto length = reader->lengthInSamples;
    if (length <= 0 || length > (juce::int64) (sampleRate * 60.0 * 30.0))
    {
        error = "Audio is empty or longer than 30 minutes.";
        return false;
    }

    juce::AudioBuffer<float> audio (numChannels, (int) length);
    reader->read (&audio, 0, (int) length, 0, true, true);
    const int bitsPerSample = (int) reader->bitsPerSample;
    reader.reset();

    std::vector<float> mono ((size_t) length, 0.0f);
    for (int ch = 0; ch < numChannels; ++ch)
    {
        const float* src = audio.getReadPointer (ch);
        for (size_t i = 0; i < mono.size(); ++i)
            mono[i] += src[i] / (float) numChannels;
    }

    const auto bpm = BpmDetector::analyse (mono.data(), (int) mono.size(), sampleRate);
    const juce::String bpmError = bpm.isValid() ? juce::String() : juce::String ("no steady beat found");

    if (threadShouldExit())
        return false;

    setStatus (State::analysing, 0.84, "Detecting key & scale...");
    const auto key = KeyDetector::analyse (mono.data(), (int) mono.size(), sampleRate);

    if (threadShouldExit())
        return false;

    juce::int64 startSample = 0;
    if (jobConfig.autoTrim && bpm.isValid())
    {
        setStatus (State::analysing, 0.88, "Finding the first beat...");
        startSample = BeatAligner::findStart (mono.data(), (int) mono.size(), sampleRate, bpm.rawBpm).startSample;
    }
    mono = {};

    if (threadShouldExit())
        return false;

    // ---- 3. trimmed / padded WAV -------------------------------------------
    auto wavFinal = wavTemp;
    if (startSample != 0)
    {
        wavFinal = jobDir.getChildFile ("aligned.wav");
        if (! writeAlignedWav (audio, sampleRate, bitsPerSample, startSample, wavFinal))
        {
            error = "Could not write the trimmed WAV.";
            return false;
        }
    }
    audio = {};

    // ---- 4. WAV -> MP3 -----------------------------------------------------
    setStatus (State::encoding, 0.92, "Encoding MP3...");
    const auto mp3Temp = jobDir.getChildFile ("audio.mp3");
    tail.clear();
    const int ffExit = runProcess ({ jobConfig.ffmpeg.getFullPathName(),
                                     "-hide_banner", "-loglevel", "error", "-nostdin", "-y",
                                     "-i", wavFinal.getFullPathName(),
                                     "-codec:a", "libmp3lame", "-b:a", "320k",
                                     mp3Temp.getFullPathName() },
                                   [] (const juce::String&) {}, tail);
    if (threadShouldExit())
        return false;

    if (ffExit != 0 || ! mp3Temp.existsAsFile())
    {
        error = "ffmpeg MP3 encode failed: " + tail.joinIntoString (" ").trim();
        return false;
    }

    // ---- 5. move into the output folder -------------------------------------
    if (! jobConfig.outputDir.createDirectory())
    {
        error = "Could not create output folder " + jobConfig.outputDir.getFullPathName();
        return false;
    }

    juce::StringArray tagParts;
    if (bpm.isValid())
        tagParts.add (BpmDetector::formatBpm (bpm.bpm) + " BPM");
    if (key.isValid())
        tagParts.add (KeyDetector::formatFileTag (key));
    const auto metaTag = tagParts.isEmpty() ? juce::String() : " [" + tagParts.joinIntoString (" - ") + "]";
    const auto stem = uniqueStem (jobConfig.outputDir, title + metaTag);

    FetchResult result;
    result.title = title;
    result.sourceUrl = jobUrl;
    result.bpm = bpm;
    result.key = key;
    result.startOffsetMs = startSample * 1000.0 / sampleRate;
    result.wavFile = jobConfig.outputDir.getChildFile (stem + ".wav");
    result.mp3File = jobConfig.outputDir.getChildFile (stem + ".mp3");

    if (! wavFinal.moveFileTo (result.wavFile) || ! mp3Temp.moveFileTo (result.mp3File))
    {
        error = "Could not move files into " + jobConfig.outputDir.getFullPathName();
        return false;
    }

    juce::String message = bpm.isValid() ? "Done - " + BpmDetector::formatBpm (bpm.bpm) + " BPM"
                                         : "Done - " + bpmError;
    if (key.isValid())
        message << " / " << KeyDetector::formatAscii (key);
    if (startSample > 0)
        message << ", trimmed " << juce::roundToInt (result.startOffsetMs) << " ms";
    else if (startSample < 0)
        message << ", padded " << juce::roundToInt (-result.startOffsetMs) << " ms";

    {
        const juce::ScopedLock sl (lock);
        latest = result;
        ++status.resultVersion;
        status.state = State::done;
        status.progress = 1.0;
        status.message = message;
    }
    return true;
}

bool BeatFetcher::writeAlignedWav (const juce::AudioBuffer<float>& audio, double sampleRate, int bitsPerSample,
                                   juce::int64 startSample, const juce::File& destination)
{
    destination.deleteFile();
    std::unique_ptr<juce::OutputStream> stream = destination.createOutputStream();
    if (stream == nullptr)
        return false;

    juce::WavAudioFormat wav;
    const auto options = juce::AudioFormatWriterOptions{}
                             .withSampleRate (sampleRate)
                             .withNumChannels (audio.getNumChannels())
                             .withBitsPerSample (juce::jlimit (16, 32, bitsPerSample));
    auto writer = wav.createWriterFor (stream, options);
    if (writer == nullptr)
        return false;

    const int total = audio.getNumSamples();
    if (startSample < 0)
    {
        // grid starts just before 0: pad silence so bar 1 lands on sample 0
        juce::AudioBuffer<float> silence (audio.getNumChannels(), (int) -startSample);
        silence.clear();
        if (! writer->writeFromAudioSampleBuffer (silence, 0, silence.getNumSamples()))
            return false;
        return writer->writeFromAudioSampleBuffer (audio, 0, total);
    }

    const int from = (int) std::min<juce::int64> (startSample, total);
    return writer->writeFromAudioSampleBuffer (audio, from, total - from);
}

int BeatFetcher::runProcess (const juce::StringArray& args,
                             const std::function<void (const juce::String&)>& onLine,
                             juce::StringArray& tail)
{
    juce::ChildProcess process;
    if (! process.start (args, juce::ChildProcess::wantStdOut | juce::ChildProcess::wantStdErr))
    {
        tail.add ("could not start " + args[0]);
        return -1;
    }

    {
        const juce::ScopedLock sl (processLock);
        currentProcess = &process;
    }

    // Split raw bytes on \r / \n, decode each finished line as UTF-8.
    juce::MemoryBlock pending;
    auto flushLine = [&]
    {
        if (pending.getSize() == 0)
            return;
        const auto line = juce::String::fromUTF8 ((const char*) pending.getData(), (int) pending.getSize()).trim();
        pending.reset();
        if (line.isEmpty())
            return;
        tail.add (line);
        if (tail.size() > 20)
            tail.remove (0);
        onLine (line);
    };

    char buffer[4096];
    while (! threadShouldExit())
    {
        const int n = process.readProcessOutput (buffer, (int) sizeof (buffer));
        if (n <= 0)
        {
            if (! process.isRunning())
                break;
            juce::Thread::sleep (15);
            continue;
        }

        for (int i = 0; i < n; ++i)
        {
            if (buffer[i] == '\n' || buffer[i] == '\r')
                flushLine();
            else
                pending.append (buffer + i, 1);
        }
    }
    flushLine();

    {
        const juce::ScopedLock sl (processLock);
        currentProcess = nullptr;
    }

    if (threadShouldExit())
    {
        process.kill();
        return -1;
    }

    process.waitForProcessToFinish (5000);
    return (int) process.getExitCode();
}

} // namespace klop
