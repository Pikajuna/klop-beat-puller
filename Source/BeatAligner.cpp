#include "BeatAligner.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace klop
{
namespace
{
constexpr float kSilenceRatio = 0.01f;       // -40 dB below peak counts as sound
constexpr double kOnGridTolerance = 0.025;   // seconds
constexpr int kLoudnessBlocks = 10;          // 10 ms RMS windows
constexpr double kPickupThreshold = -36.0;   // dB vs loudest 10 ms: quieter lead-in = inaudible, cut it
constexpr int kTempoSteps = 8;               // tempo refinement steps each side
constexpr double kTempoSpan = 0.002;         // +-0.2 % tempo refinement
constexpr int kRiseLookbackBlocks = 10;      // 10 ms
constexpr float kRiseFloorDb = 45.0f;        // ignore blocks this far below the peak
} // namespace

BeatStart BeatAligner::findStart (const float* x, int n, double sr, double bpm)
{
    BeatStart out;
    if (x == nullptr || n <= 0 || sr <= 0.0 || bpm <= 0.0)
        return out;

    float peak = 0.0f;
    for (int i = 0; i < n; ++i)
        peak = std::max (peak, std::abs (x[i]));
    if (peak <= 0.0f)
        return out;

    // ---- 1. first audible sample ---------------------------------------------
    const float threshold = peak * kSilenceRatio;
    int first = 0;
    while (first < n && std::abs (x[first]) < threshold)
        ++first;
    if (first >= n)
        return out;

    const double firstSound = first / sr;
    out.firstSoundSeconds = firstSound;

    // ---- 2. 1 ms energy-rise curve ---------------------------------------------
    const int block = std::max (1, (int) std::lround (sr / 1000.0));
    const int numBlocks = n / block;
    if (numBlocks <= kRiseLookbackBlocks + 1)
    {
        out.startSample = first;
        out.firstSoundOnGrid = true;
        return out;
    }

    std::vector<double> energy ((size_t) numBlocks);
    for (int b = 0; b < numBlocks; ++b)
    {
        double e = 0.0;
        const float* p = x + (size_t) b * (size_t) block;
        for (int i = 0; i < block; ++i)
            e += (double) p[i] * p[i];
        energy[(size_t) b] = e / block;
    }

    const double peakEnergy = *std::max_element (energy.begin(), energy.end());
    const double floorDb = 10.0 * std::log10 (peakEnergy + 1e-12) - kRiseFloorDb;

    std::vector<float> rise ((size_t) numBlocks, 0.0f);
    double window = 0.0;
    for (int b = 0; b < kRiseLookbackBlocks; ++b)
        window += energy[(size_t) b];

    for (int b = kRiseLookbackBlocks; b < numBlocks; ++b)
    {
        const double nowDb = 10.0 * std::log10 (energy[(size_t) b] + 1e-12);
        const double prevDb = 10.0 * std::log10 (window / kRiseLookbackBlocks + 1e-12);
        if (nowDb > floorDb)
            rise[(size_t) b] = (float) std::max (0.0, nowDb - prevDb);

        window += energy[(size_t) b] - energy[(size_t) (b - kRiseLookbackBlocks)];
    }

    const double blockSeconds = (double) block / sr;

    // rise curve value at a time, tolerant to +-1 block
    auto riseAt = [&] (double seconds)
    {
        const auto centre = (long long) std::llround (seconds / blockSeconds);
        float best = 0.0f;
        for (long long b = centre - 1; b <= centre + 1; ++b)
            if (b >= 0 && b < numBlocks)
                best = std::max (best, rise[(size_t) b]);
        return best;
    };

    // ---- 3. beat grid anchored next to the first sound ------------------------
    // Grid: t_k = anchor + k * period, with the anchor within half a beat of the
    // first sound. The rise curve is folded over the WHOLE track, so the drums
    // decide the phase (an ambient / beatless intro alone is ambiguous), and the
    // tempo is refined a little so a tiny BPM error doesn't smear a long fold.
    const double totalSeconds = numBlocks * blockSeconds;

    auto foldScore = [&] (double anchor, double period)
    {
        double score = 0.0;
        const auto kMin = (long long) std::ceil (-anchor / period);
        const auto kMax = (long long) std::floor ((totalSeconds - anchor) / period);
        for (auto k = kMin; k <= kMax; ++k)
            score += riseAt (anchor + (double) k * period);
        return score;
    };

    const double nominal = 60.0 / bpm;
    double bestPeriod = nominal, bestAnchor = firstSound, bestScore = -1.0;

    // coarse: 1 ms anchor steps over one beat, tempo within +-0.2 %
    for (int t = -kTempoSteps; t <= kTempoSteps; ++t)
    {
        const double period = nominal * (1.0 + kTempoSpan * t / kTempoSteps);
        for (double anchor = firstSound - period * 0.5; anchor < firstSound + period * 0.5; anchor += blockSeconds)
        {
            const double score = foldScore (anchor, period);
            if (score > bestScore)
            {
                bestScore = score;
                bestPeriod = period;
                bestAnchor = anchor;
            }
        }
    }

    // fine: 0.25 ms anchor steps around the coarse winner
    {
        const double centre = bestAnchor;
        for (double anchor = centre - blockSeconds; anchor <= centre + blockSeconds; anchor += blockSeconds * 0.25)
        {
            const double score = foldScore (anchor, bestPeriod);
            if (score > bestScore)
            {
                bestScore = score;
                bestAnchor = anchor;
            }
        }
    }

    out.gridPhaseSeconds = std::fmod (std::fmod (bestAnchor, bestPeriod) + bestPeriod, bestPeriod);
    out.gridAnchorSeconds = bestAnchor;
    out.refinedBpm = 60.0 / bestPeriod;

    // ---- 4. choose the start ---------------------------------------------------
    // 10 ms RMS of the loudest moment, and of the loudest moment in a time range
    auto rms10 = [&] (int b)
    {
        double sum = 0.0;
        const int end = std::min (numBlocks, b + kLoudnessBlocks);
        for (int i = b; i < end; ++i)
            sum += energy[(size_t) i];
        return sum / kLoudnessBlocks;
    };

    double loudestOverall = 0.0;
    for (int b = 0; b < numBlocks; b += kLoudnessBlocks / 2)
        loudestOverall = std::max (loudestOverall, rms10 (b));

    auto loudestBetween = [&] (double from, double to)
    {
        double loudest = 0.0;
        const int b0 = std::max (0, (int) (from / blockSeconds));
        const int b1 = std::min (numBlocks, (int) (to / blockSeconds));
        for (int b = b0; b + kLoudnessBlocks <= b1; ++b)
            loudest = std::max (loudest, rms10 (b));
        return 10.0 * std::log10 ((loudest + 1e-20) / (loudestOverall + 1e-20)); // dB vs loudest
    };

    if (std::abs (bestAnchor - firstSound) <= kOnGridTolerance)
    {
        // normal case: the music starts on a beat -> start exactly at the first sound
        out.startSample = first;
        out.firstSoundOnGrid = true;
    }
    else if (bestAnchor > firstSound && loudestBetween (firstSound, bestAnchor - 0.005) < kPickupThreshold)
    {
        // only an inaudible fade-in / noise before the first beat: cut it, so the
        // clip starts on the beat instead of with a beat of near-silence
        out.startSample = (juce::int64) std::llround (bestAnchor * sr);
        out.firstSoundOnGrid = false;
    }
    else
    {
        // audible pickup before the beat, or a first sound after it:
        // start at the grid point at or before the first sound (pad if < 0)
        const double before = bestAnchor <= firstSound ? bestAnchor : bestAnchor - bestPeriod;
        out.startSample = (juce::int64) std::llround (before * sr);
        out.firstSoundOnGrid = false;
    }

    return out;
}

} // namespace klop
