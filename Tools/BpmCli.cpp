// Usage:
//   BpmCli <audio file> [more files...]        prints detected tempo & key of each file
//   BpmCli --pull <url> [output folder]          runs the plugin's full fetch job headless
//   BpmCli --align <audio file> [...]            prints where auto-trim would start each file

#include "BeatAligner.h"
#include "BeatFetcher.h"
#include "BpmDetector.h"
#include "KeyDetector.h"
#include "ToolLocator.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <cstdio>
#include <vector>

namespace
{
int pull (const juce::String& url, const juce::File& outputDir)
{
    klop::BeatFetcher::Config config;
    config.ytDlp = klop::tools::findTool ("yt-dlp.exe", {});
    config.ffmpeg = klop::tools::findTool ("ffmpeg.exe", {});
    config.outputDir = outputDir;

    std::printf ("yt-dlp: %s\nffmpeg: %s\noutput: %s\n\n",
                 config.ytDlp.getFullPathName().toRawUTF8(),
                 config.ffmpeg.getFullPathName().toRawUTF8(),
                 outputDir.getFullPathName().toRawUTF8());

    klop::BeatFetcher fetcher;
    if (const auto error = fetcher.start (url, config); error.isNotEmpty())
    {
        std::printf ("start failed: %s\n", error.toRawUTF8());
        return 1;
    }

    juce::String lastMessage;
    const auto startTime = juce::Time::getMillisecondCounter();
    while (fetcher.isBusy())
    {
        const auto status = fetcher.getStatus();
        if (status.message != lastMessage)
        {
            std::printf ("[%5.1fs] %3d%%  %s\n", (juce::Time::getMillisecondCounter() - startTime) / 1000.0,
                         (int) (status.progress * 100.0), status.message.toRawUTF8());
            lastMessage = status.message;
        }
        juce::Thread::sleep (100);
    }

    const auto status = fetcher.getStatus();
    std::printf ("final: %s\n", status.message.toRawUTF8());

    const auto result = fetcher.getLatestResult();
    if (! result)
        return 1;

    std::printf ("\ntitle: %s\nbpm:   %s (raw %.3f, confidence %.2f)\nkey:   %s (confidence %.2f, rel %s, tuning %+.0fc)\nstart: %+.2f ms (trimmed > 0, padded < 0)\nwav:   %s (%lld bytes)\nmp3:   %s (%lld bytes)\n",
                 result->title.toRawUTF8(),
                 klop::BpmDetector::formatBpm (result->bpm.bpm).toRawUTF8(),
                 result->bpm.rawBpm, result->bpm.confidence,
                 klop::KeyDetector::formatAscii (result->key).toRawUTF8(),
                 result->key.confidence,
                 klop::KeyDetector::formatAscii (result->key.relativeKey()).toRawUTF8(),
                 result->key.tuningCents,
                 result->startOffsetMs,
                 result->wavFile.getFullPathName().toRawUTF8(), (long long) result->wavFile.getSize(),
                 result->mp3File.getFullPathName().toRawUTF8(), (long long) result->mp3File.getSize());
    return 0;
}

int align (const juce::File& file)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr)
    {
        std::printf ("%s: cannot read\n", file.getFileName().toRawUTF8());
        return 1;
    }

    const auto length = (int) reader->lengthInSamples;
    juce::AudioBuffer<float> audio ((int) reader->numChannels, length);
    reader->read (&audio, 0, length, 0, true, true);

    std::vector<float> mono ((size_t) length, 0.0f);
    for (int ch = 0; ch < audio.getNumChannels(); ++ch)
        for (int i = 0; i < length; ++i)
            mono[(size_t) i] += audio.getSample (ch, i) / (float) audio.getNumChannels();

    const auto sr = reader->sampleRate;
    const auto bpm = klop::BpmDetector::analyse (mono.data(), length, sr);
    const auto key = klop::KeyDetector::analyse (mono.data(), length, sr);
    const auto s = klop::BeatAligner::findStart (mono.data(), length, sr, bpm.rawBpm);

    std::printf ("%s\n  bpm %.3f (refined %.3f)  key %s (conf %.2f)  first sound %.4fs  grid beat %.4fs  start %.4fs (%+.1f ms)  %s\n",
                 file.getFileName().toRawUTF8(), bpm.rawBpm, s.refinedBpm,
                 klop::KeyDetector::formatAscii (key).toRawUTF8(), key.confidence,
                 s.firstSoundSeconds,
                 s.gridAnchorSeconds, s.startSample / sr, s.startSample * 1000.0 / sr,
                 s.firstSoundOnGrid ? "on-grid" : "grid-snap");
    return 0;
}
} // namespace

int main (int argc, char* argv[])
{
    if (argc >= 3 && juce::String (argv[1]) == "--pull")
    {
        const auto out = argc >= 4 ? juce::File::getCurrentWorkingDirectory().getChildFile (juce::String::fromUTF8 (argv[3]))
                                   : klop::tools::defaultOutputDir();
        return pull (juce::String::fromUTF8 (argv[2]), out);
    }

    if (argc >= 3 && juce::String (argv[1]) == "--align")
    {
        int failures = 0;
        for (int i = 2; i < argc; ++i)
            failures += align (juce::File::getCurrentWorkingDirectory().getChildFile (juce::String::fromUTF8 (argv[i])));
        return failures == 0 ? 0 : 1;
    }

    if (argc < 2)
    {
        std::printf ("usage: BpmCli <audio file> [...]\n       BpmCli --pull <url> [output folder]\n");
        return 2;
    }

    int failures = 0;
    for (int i = 1; i < argc; ++i)
    {
        const juce::File file (juce::File::getCurrentWorkingDirectory().getChildFile (juce::String::fromUTF8 (argv[i])));
        juce::String bpmError, keyError;
        const auto r = klop::BpmDetector::analyseFile (file, &bpmError);
        const auto k = klop::KeyDetector::analyseFile (file, &keyError);

        if (! r.isValid() && ! k.isValid())
        {
            std::printf ("%s: %s\n", file.getFileName().toRawUTF8(), bpmError.toRawUTF8());
            ++failures;
            continue;
        }

        const auto bpmStr = r.isValid() ? klop::BpmDetector::formatBpm (r.bpm) + " BPM" : juce::String ("--- BPM");
        std::printf ("%s: %s (raw %.3f, conf %.2f) | key %s (conf %.2f, rel %s, tuning %+.0fc)\n",
                     file.getFileName().toRawUTF8(),
                     bpmStr.toRawUTF8(),
                     r.rawBpm, r.confidence,
                     klop::KeyDetector::formatAscii (k).toRawUTF8(),
                     k.confidence,
                     klop::KeyDetector::formatAscii (k.relativeKey()).toRawUTF8(),
                     k.tuningCents);
    }

    return failures == 0 ? 0 : 1;
}
