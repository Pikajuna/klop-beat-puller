#pragma once

#include <juce_core/juce_core.h>

namespace klop
{

struct BeatStart
{
    /** First sample of the trimmed file. Negative = pad that many samples of
        silence at the front (the grid's first beat lies just before 0). */
    juce::int64 startSample = 0;

    double firstSoundSeconds = 0.0; // first audible sample
    double gridPhaseSeconds = 0.0;  // beat grid offset in [0, period)
    double gridAnchorSeconds = 0.0; // grid beat nearest the first sound
    double refinedBpm = 0.0;        // tempo after the fine fold search
    bool firstSoundOnGrid = false;  // first sound is itself a beat (normal case)
};

/**
    Finds where the music's beat grid starts, so a clip dropped at bar 1 in the
    DAW lines up with the project grid.

    1. First audible sample (-40 dB below peak), sample accurate.
    2. Beat-grid phase: 1 ms log-energy rise curve folded at the beat period
       over the whole track (tempo refined +-0.2 %), anchored at the grid beat
       nearest the first sound. Folding everything lets the drums decide, so a
       beatless intro can't pull the grid off.
    3. If the first sound sits on the grid (+-25 ms), start exactly there.
       Otherwise (a pickup / fade-in before the beat) start at the last grid
       point at or before the first sound, so nothing audible is cut.
*/
class BeatAligner
{
public:
    static BeatStart findStart (const float* mono, int numSamples, double sampleRate, double bpm);
};

} // namespace klop
