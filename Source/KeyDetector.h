#pragma once

#include <juce_core/juce_core.h>
#include <array>

namespace klop
{

enum class KeyMode
{
    minor = 0,
    major = 1
};

struct KeyResult
{
    int rootPitchClass = -1;     // 0 = C, 1 = C#/Db, ..., 11 = B; -1 = unknown
    KeyMode mode = KeyMode::minor;
    double confidence = 0.0;     // 0..1 overall key certainty
    double relativeMargin = 0.0; // score margin over relative major/minor (small => ambiguous)
    double tuningCents = 0.0;    // estimated A4 tuning deviation in cents (-50..+50)

    bool isValid() const noexcept { return rootPitchClass >= 0 && rootPitchClass < 12; }

    /** Relative major (from minor: +3 semitones) or relative minor (from major: -3 / +9 semitones). */
    KeyResult relativeKey() const noexcept
    {
        if (! isValid())
            return {};

        KeyResult rel = *this;
        if (mode == KeyMode::minor)
        {
            rel.rootPitchClass = (rootPitchClass + 3) % 12;
            rel.mode = KeyMode::major;
        }
        else
        {
            rel.rootPitchClass = (rootPitchClass + 9) % 12;
            rel.mode = KeyMode::minor;
        }
        return rel;
    }

    bool operator== (const KeyResult& other) const noexcept
    {
        return rootPitchClass == other.rootPitchClass && mode == other.mode;
    }
};

/**
    Musical key and scale (24 major / minor keys) estimator tuned for beats.

    Pipeline: mono -> anti-aliased downsample (~11 kHz) -> 8192-pt Hann STFT
    (1.35 Hz/bin) -> local-prominence spectral peak picking (rejects broadband
    drums/hats) -> parabolic sub-bin refinement -> A4 tuning-offset estimation
    -> dual-band chromagram (harmonic mid band + 808/bass root band)
    -> modern pop/beat major & minor profile correlation + bass tonic scoring.
*/
class KeyDetector
{
public:
    struct Options
    {
        double maxSecondsToAnalyse = 240.0;
    };

    static KeyResult analyse (const float* mono, int numSamples, double sampleRate, const Options& options);
    static KeyResult analyse (const float* mono, int numSamples, double sampleRate)
    {
        return analyse (mono, numSamples, sampleRate, Options{});
    }

    /** Reads any format JUCE can decode (wav/aiff/flac/ogg/mp3). */
    static KeyResult analyseFile (const juce::File& file, const Options& options, juce::String* error = nullptr);
    static KeyResult analyseFile (const juce::File& file, juce::String* error = nullptr)
    {
        return analyseFile (file, Options{}, error);
    }

    /** Root note name for pixel UI (uses Unicode flat U+266D, e.g. "F#", "B♭"). */
    static juce::String rootDisplayName (int pitchClass, KeyMode mode);

    /** Root note name in plain ASCII (e.g. "F#", "Bb"). */
    static juce::String rootAsciiName (int pitchClass, KeyMode mode);

    /** UI label e.g. "F# MIN", "B♭ MAJ". */
    static juce::String formatDisplay (const KeyResult& key);

    /** Plain ASCII e.g. "F# min", "Bb maj". */
    static juce::String formatAscii (const KeyResult& key);

    /** Compact filename tag e.g. "F#m", "Bb", "Cm", "G". */
    static juce::String formatFileTag (const KeyResult& key);

    /** Returns the 7 ascending MIDI note numbers (starting at C3..B3) for the detected scale. */
    static std::array<int, 7> scaleMidiNotes (const KeyResult& key, int baseOctaveMidi = 48) noexcept;
};

} // namespace klop
