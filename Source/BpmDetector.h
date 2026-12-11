#pragma once

#include <juce_core/juce_core.h>
#include <vector>

namespace klop
{

struct BpmResult
{
    double bpm = 0.0;        // best estimate, snapped to an integer when close
    double rawBpm = 0.0;     // unsnapped estimate
    double confidence = 0.0; // 0..1, mean autocorrelation at 16 beat multiples
    std::vector<double> alternatives; // half / double tempo, when in a sane range

    bool isValid() const noexcept { return bpm > 0.0; }
};

/**
    Tempo estimation for fixed-tempo music (beats made in a DAW).

    Pipeline: mono -> ~11 kHz -> log-magnitude spectral flux (onset strength)
    -> local-mean removal -> autocorrelation -> comb-filter tempo scoring with
    a mild log-tempo prior -> fine refinement with a 16-beat comb.
*/
class BpmDetector
{
public:
    struct Options
    {
        double minBpm = 60.0;
        double maxBpm = 200.0;
        // Log-tempo prior used to choose between half and double time. 130/0.8
        // keeps boom bap / lo-fi slow (70-95) and trap / drill fast (130-150).
        double preferredBpm = 130.0;
        double priorWidthOctaves = 0.8;
        double maxSecondsToAnalyse = 240.0;
    };

    static BpmResult analyse (const float* mono, int numSamples, double sampleRate, const Options& options);
    static BpmResult analyse (const float* mono, int numSamples, double sampleRate) { return analyse (mono, numSamples, sampleRate, Options{}); }

    /** Reads any format JUCE can decode (wav/aiff/flac/ogg/mp3). */
    static BpmResult analyseFile (const juce::File& file, const Options& options, juce::String* error = nullptr);
    static BpmResult analyseFile (const juce::File& file, juce::String* error = nullptr) { return analyseFile (file, Options{}, error); }

    /** "140" for integer tempos, "93.5" otherwise. */
    static juce::String formatBpm (double bpm);
};

} // namespace klop
