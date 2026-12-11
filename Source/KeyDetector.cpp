#include "KeyDetector.h"

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>
#include <vector>

namespace klop
{
namespace
{
constexpr double kPi = 3.14159265358979323846;
constexpr double kTargetRate = 11025.0;
constexpr int kFftOrder = 13;
constexpr int kFftSize = 1 << kFftOrder; // 8192 -> ~1.35 Hz/bin at 11025 Hz
constexpr int kHop = 2048;               // ~186 ms hop, 75% overlap

// Modern/beat-oriented major and minor key profiles (0 = tonic .. 11 = maj7).
// Compared to classical Krumhansl-Schmuckler, minor strongly weights the natural
// minor b7 (index 10) alongside a moderate harmonic minor leading tone (index 11)
// so hip-hop / trap / electronic minor progressions don't flip to relative major.
constexpr std::array<double, 12> kMajorProfile = {
    6.0, 1.1, 3.2, 1.3, 4.6, 3.6, 1.2, 5.2, 1.3, 3.3, 1.4, 3.1
};

constexpr std::array<double, 12> kMinorProfile = {
    6.0, 1.1, 3.1, 4.6, 1.3, 3.6, 1.2, 5.2, 3.4, 1.5, 3.5, 2.2
};

// Bass / 808 root profile: in beats, bass heavily anchors tonic (0), fifth (7),
// fourth (5), and mode-defining third/sixth/seventh (3/4, 8/9, 10/11).
constexpr std::array<double, 12> kMajorBassProfile = {
    1.00, -0.35, 0.15, -0.30, 0.35, 0.45, -0.35, 0.65, -0.30, 0.25, -0.25, 0.15
};

constexpr std::array<double, 12> kMinorBassProfile = {
    1.00, -0.35, 0.15, 0.35, -0.30, 0.45, -0.35, 0.65, 0.40, -0.25, 0.35, 0.05
};

/** Anti-aliased low-pass + decimate to ~11025 Hz so cymbals don't alias into chroma bins. */
std::vector<float> downsampleAntiAliased (const float* x, int n, double sampleRate, double& outRate)
{
    const int decim = std::max (1, (int) std::lround (sampleRate / kTargetRate));
    outRate = sampleRate / (double) decim;

    if (decim == 1)
    {
        std::vector<float> y (x, x + n);
        float peak = 0.0f;
        for (float v : y) peak = std::max (peak, std::abs (v));
        if (peak > 0.0f)
            for (float& v : y) v /= peak;
        return y;
    }

    // Windowed-sinc FIR low-pass filter at 0.42 * outRate (below Nyquist of target rate).
    const int halfTaps = std::max (8, decim * 4);
    const int numTaps = 2 * halfTaps + 1;
    const double cutoff = 0.42 / (double) decim; // normalized to input sampleRate

    std::vector<float> kernel ((size_t) numTaps);
    double sum = 0.0;
    for (int i = 0; i < numTaps; ++i)
    {
        const int k = i - halfTaps;
        const double sinc = (k == 0) ? (2.0 * cutoff) : (std::sin (2.0 * kPi * cutoff * k) / (kPi * k));
        const double win = 0.5 - 0.5 * std::cos (2.0 * kPi * i / (double) (numTaps - 1));
        kernel[(size_t) i] = (float) (sinc * win);
        sum += kernel[(size_t) i];
    }
    for (float& w : kernel)
        w = (float) (w / sum);

    const size_t outLen = (size_t) (n / decim);
    std::vector<float> y (outLen, 0.0f);
    float peak = 0.0f;

    for (size_t i = 0; i < outLen; ++i)
    {
        const int centre = (int) (i * (size_t) decim);
        float acc = 0.0f;
        for (int t = -halfTaps; t <= halfTaps; ++t)
        {
            const int idx = centre + t;
            if (idx >= 0 && idx < n)
                acc += x[idx] * kernel[(size_t) (t + halfTaps)];
        }
        y[i] = acc;
        peak = std::max (peak, std::abs (acc));
    }

    if (peak > 0.0f)
        for (float& v : y)
            v /= peak;

    return y;
}

struct SpectralPeak
{
    double freqHz = 0.0;
    double strength = 0.0;
};

/** Extracts narrow-band tonal peaks from a magnitude spectrum, rejecting broadband drum noise. */
void extractTonalPeaks (const float* mag, int numBins, double binHz,
                        int minBin, int maxBin, std::vector<SpectralPeak>& outPeaks)
{
    outPeaks.clear();
    minBin = std::max (2, minBin);
    maxBin = std::min (numBins - 3, maxBin);
    if (minBin >= maxBin)
        return;

    // Prefix sum of magnitudes for O(1) local spectral floor estimation (+/- 10 bins).
    constexpr int floorHalf = 10;
    std::vector<double> prefix ((size_t) numBins + 1, 0.0);
    for (int b = 0; b < numBins; ++b)
        prefix[(size_t) b + 1] = prefix[(size_t) b] + (double) mag[b];

    for (int b = minBin; b <= maxBin; ++b)
    {
        const float m = mag[b];
        if (m <= 1e-6f || m < mag[b - 1] || m <= mag[b + 1])
            continue;

        const int lo = std::max (1, b - floorHalf);
        const int hi = std::min (numBins - 1, b + floorHalf + 1);
        const double localMean = (prefix[(size_t) hi] - prefix[(size_t) lo]) / (double) (hi - lo);

        // Require the peak to stand clearly above its local spectral floor.
        // Broadband drums / hi-hats / noise have peak/floor ~1.5-2.0; tonal partials > 3x.
        const double prominence = (double) m / (localMean + 1e-9);
        if (prominence < 2.6)
            continue;

        // Parabolic interpolation in log-magnitude domain for sub-bin frequency accuracy.
        const double lm1 = std::log ((double) mag[b - 1] + 1e-9);
        const double l0  = std::log ((double) m + 1e-9);
        const double lp1 = std::log ((double) mag[b + 1] + 1e-9);
        const double denom = lm1 - 2.0 * l0 + lp1;
        double delta = 0.0;
        if (std::abs (denom) > 1e-12)
            delta = juce::jlimit (-0.5, 0.5, 0.5 * (lm1 - lp1) / denom);

        const double freq = ((double) b + delta) * binHz;
        // Weight by magnitude and clamped prominence bonus so crisp harmonics dominate.
        const double weight = (double) m * std::min (4.0, (prominence - 2.0) * 0.5);
        outPeaks.push_back ({ freq, weight });
    }
}

/** Add a continuous pitch class (0..12) to a 12-bin chromagram with narrow soft binning. */
void accumulatePitchClass (std::array<double, 12>& chroma, double pc, double weight)
{
    pc = std::fmod (pc, 12.0);
    if (pc < 0.0)
        pc += 12.0;

    const int nearest = (int) std::floor (pc + 0.5) % 12;
    const double frac = pc - std::floor (pc + 0.5); // in [-0.5, 0.5)

    // Narrow Gaussian kernel (sigma = 0.22 semitones) keeps pitch classes crisp while tolerating slight vibrato.
    const double w0 = std::exp (-0.5 * (frac / 0.22) * (frac / 0.22));
    chroma[(size_t) nearest] += weight * w0;

    const int neighbor = (frac >= 0.0) ? ((nearest + 1) % 12) : ((nearest + 11) % 12);
    const double distN = 1.0 - std::abs (frac);
    const double w1 = std::exp (-0.5 * (distN / 0.22) * (distN / 0.22));
    chroma[(size_t) neighbor] += weight * w1;
}

double pearsonCorrelation (const std::array<double, 12>& x, const std::array<double, 12>& profile, int shift)
{
    double meanX = 0.0, meanP = 0.0;
    for (int i = 0; i < 12; ++i)
    {
        meanX += x[(size_t) i];
        meanP += profile[(size_t) i];
    }
    meanX /= 12.0;
    meanP /= 12.0;

    double num = 0.0, denX = 0.0, denP = 0.0;
    for (int i = 0; i < 12; ++i)
    {
        const double dx = x[(size_t) ((i + shift) % 12)] - meanX;
        const double dp = profile[(size_t) i] - meanP;
        num += dx * dp;
        denX += dx * dx;
        denP += dp * dp;
    }

    const double den = std::sqrt (denX * denP);
    return den > 1e-12 ? (num / den) : 0.0;
}

double bassScore (const std::array<double, 12>& bassNorm, const std::array<double, 12>& profile, int shift)
{
    double s = 0.0;
    for (int i = 0; i < 12; ++i)
        s += bassNorm[(size_t) ((i + shift) % 12)] * profile[(size_t) i];
    return s;
}

} // namespace

// =============================================================================
KeyResult KeyDetector::analyse (const float* mono, int numSamples, double sampleRate, const Options& opt)
{
    KeyResult result;
    if (mono == nullptr || numSamples <= 0 || sampleRate <= 0.0)
        return result;

    numSamples = std::min (numSamples, (int) (opt.maxSecondsToAnalyse * sampleRate));

    double rate = 0.0;
    const auto y = downsampleAntiAliased (mono, numSamples, sampleRate, rate);
    if (y.size() < (size_t) kFftSize)
        return result;

    juce::dsp::FFT fft (kFftOrder);
    juce::dsp::WindowingFunction<float> window ((size_t) kFftSize, juce::dsp::WindowingFunction<float>::hann, false);

    constexpr int numBins = kFftSize / 2 + 1;
    const double binHz = rate / (double) kFftSize;
    const int minBin = std::max (2, (int) std::floor (30.0 / binHz));
    const int maxBin = std::min (numBins - 3, (int) std::ceil (2600.0 / binHz));

    const size_t numFrames = (y.size() - (size_t) kFftSize) / (size_t) kHop + 1;

    std::vector<float> buf (2 * (size_t) kFftSize, 0.0f);
    std::vector<SpectralPeak> framePeaks;
    framePeaks.reserve (128);

    // Store per-frame peaks so we can estimate A4 tuning first, then build tuned chromagrams.
    struct FrameData
    {
        std::vector<SpectralPeak> peaks;
        double tonalEnergy = 0.0;
        double totalEnergy = 0.0;
    };

    std::vector<FrameData> frames;
    frames.reserve (numFrames);

    // 100-bin circular cent histogram (-50..+50 cents) for tuning deviation estimation.
    std::array<double, 100> centHist {};
    double totalTonalEnergy = 0.0;
    double totalSpectralEnergy = 0.0;

    for (size_t f = 0; f < numFrames; ++f)
    {
        std::copy_n (y.data() + f * (size_t) kHop, kFftSize, buf.begin());
        std::fill (buf.begin() + kFftSize, buf.end(), 0.0f);
        window.multiplyWithWindowingTable (buf.data(), (size_t) kFftSize);
        fft.performFrequencyOnlyForwardTransform (buf.data(), true);

        double frameTotal = 0.0;
        for (int b = minBin; b <= maxBin; ++b)
            frameTotal += (double) buf[(size_t) b];

        if (frameTotal < 1e-4)
            continue;

        extractTonalPeaks (buf.data(), numBins, binHz, minBin, maxBin, framePeaks);

        double frameTonal = 0.0;
        for (const auto& p : framePeaks)
        {
            frameTonal += p.strength;
            // Use mid-register peaks (110 Hz .. 2000 Hz) for stable tuning estimation.
            if (p.freqHz >= 110.0 && p.freqHz <= 2000.0)
            {
                const double midi = 69.0 + 12.0 * std::log2 (p.freqHz / 440.0);
                double frac = midi - std::round (midi); // [-0.5, 0.5)
                int centBin = (int) std::floor ((frac + 0.5) * 100.0);
                centBin = ((centBin % 100) + 100) % 100;
                centHist[(size_t) centBin] += p.strength;
            }
        }

        totalSpectralEnergy += frameTotal;
        totalTonalEnergy += frameTonal;

        if (! framePeaks.empty())
            frames.push_back ({ framePeaks, frameTonal, frameTotal });
    }

    // Reject silent or purely percussive / atonal audio (e.g. drums-only noise).
    if (frames.empty() || totalSpectralEnergy <= 1e-6 || (totalTonalEnergy / totalSpectralEnergy) < 0.04)
        return result;

    // Smooth circular cent histogram (+/- 3 cents) and find global tuning offset.
    double bestCentVal = -1.0;
    int bestCentBin = 50; // 0 cents
    for (int c = 0; c < 100; ++c)
    {
        double acc = 0.0;
        for (int d = -3; d <= 3; ++d)
            acc += centHist[(size_t) ((c + d + 100) % 100)] * (4 - std::abs (d));
        if (acc > bestCentVal)
        {
            bestCentVal = acc;
            bestCentBin = c;
        }
    }

    const double tuningCents = (bestCentVal > 0.0) ? ((double) bestCentBin + 0.5 - 50.0) : 0.0;
    const double tuningSemitones = tuningCents / 100.0;

    // Build dual-band tuned chromagrams:
    //   harmonicChroma: 65 Hz .. 2600 Hz (chords, melodies, pads, synths, vocals)
    //   bassChroma:     32 Hz .. 175 Hz  (808s, sub-bass, basslines -> strong tonic indicator)
    std::array<double, 12> harmonicChroma {};
    std::array<double, 12> bassChroma {};
    double totalMidWeight = 0.0;
    double totalBassWeight = 0.0;

    for (const auto& fd : frames)
    {
        // Weight tonal frames more heavily than noisy drum-hit frames.
        const double tonality = juce::jlimit (0.0, 1.0, (fd.tonalEnergy / (fd.totalEnergy + 1e-9)) * 1.5);
        if (tonality < 0.05)
            continue;

        std::array<double, 12> frameHarmonic {};
        std::array<double, 12> frameBass {};

        for (const auto& p : fd.peaks)
        {
            if (p.freqHz < 30.0 || p.freqHz > 2600.0)
                continue;

            const double midi = 69.0 + 12.0 * std::log2 (p.freqHz / 440.0) - tuningSemitones;
            const double pc = std::fmod (midi, 12.0);

            if (p.freqHz >= 30.0 && p.freqHz <= 175.0)
            {
                // Emphasize true sub/bass fundamentals (40-130 Hz) over upper bass harmonics.
                const double bassBandW = (p.freqHz <= 125.0) ? 1.0 : 0.55;
                accumulatePitchClass (frameBass, pc, p.strength * bassBandW);
            }

            if (p.freqHz >= 65.0 && p.freqHz <= 2600.0)
            {
                // Gentle perceptual register weight: peak sensitivity in 130-1100 Hz chord/melody band.
                double regW = 1.0;
                if (p.freqHz < 130.0)
                    regW = 0.65;
                else if (p.freqHz > 1400.0)
                    regW = 0.55;
                accumulatePitchClass (frameHarmonic, pc, p.strength * regW);
            }
        }

        // Per-frame log compression so sustained sections contribute evenly rather than one loud stab dominating.
        for (int i = 0; i < 12; ++i)
        {
            const double h = std::log1p (frameHarmonic[(size_t) i] * 0.25) * tonality;
            const double b = std::log1p (frameBass[(size_t) i] * 0.25) * tonality;
            harmonicChroma[(size_t) i] += h;
            bassChroma[(size_t) i] += b;
            totalMidWeight += h;
            totalBassWeight += b;
        }
    }

    if (totalMidWeight <= 1e-6 && totalBassWeight <= 1e-6)
        return result;

    // If a track is almost purely sub-bass (e.g. isolated 808 loop), fall back to bassChroma for harmonic too.
    if (totalMidWeight <= 1e-6)
        harmonicChroma = bassChroma;

    // Normalize bass chroma to sum = 1 for stable profile scoring.
    std::array<double, 12> bassNorm {};
    if (totalBassWeight > 1e-6)
        for (int i = 0; i < 12; ++i)
            bassNorm[(size_t) i] = bassChroma[(size_t) i] / totalBassWeight;

    // Scale bass influence smoothly by how much bass energy exists relative to mid harmonic content.
    const double bassPresence = juce::jlimit (0.0, 1.0, (totalBassWeight / (totalMidWeight + 1e-9)) * 2.2);
    const double bassBlend = 0.24 * bassPresence;

    // Score all 24 keys (12 minor + 12 major).
    struct Candidate
    {
        int pc = 0;
        KeyMode mode = KeyMode::minor;
        double score = -10.0;
        double corr = 0.0;
    };

    std::array<Candidate, 24> candidates {};
    for (int pc = 0; pc < 12; ++pc)
    {
        const double corrMin = pearsonCorrelation (harmonicChroma, kMinorProfile, pc);
        const double bMin    = bassScore (bassNorm, kMinorBassProfile, pc);
        candidates[(size_t) pc] = { pc, KeyMode::minor, (1.0 - bassBlend) * corrMin + bassBlend * bMin, corrMin };

        const double corrMaj = pearsonCorrelation (harmonicChroma, kMajorProfile, pc);
        const double bMaj    = bassScore (bassNorm, kMajorBassProfile, pc);
        candidates[(size_t) (pc + 12)] = { pc, KeyMode::major, (1.0 - bassBlend) * corrMaj + bassBlend * bMaj, corrMaj };
    }

    std::array<double, 24> rawScores {};
    for (int i = 0; i < 24; ++i)
        rawScores[(size_t) i] = candidates[(size_t) i].score;

    auto scoreOf = [&] (int pc, KeyMode m) -> double
    {
        return rawScores[(size_t) (pc + (m == KeyMode::major ? 12 : 0))];
    };

    std::sort (candidates.begin(), candidates.end(),
               [] (const Candidate& a, const Candidate& b) { return a.score > b.score; });

    const auto& best = candidates[0];
    const auto& second = candidates[1];

    // If best correlation is too weak, audio is likely atonal / noisy.
    if (best.corr < 0.28 || best.score < 0.22)
        return result;

    result.rootPitchClass = best.pc;
    result.mode = best.mode;
    result.tuningCents = tuningCents;

    const auto rel = result.relativeKey();
    const double relScore = scoreOf (rel.rootPitchClass, rel.mode);
    result.relativeMargin = std::max (0.0, best.score - relScore);

    // Combine raw correlation quality and separation from runner-up into a 0..1 confidence score.
    const double margin = std::max (0.0, best.score - second.score);
    const double corrTerm = juce::jlimit (0.0, 1.0, (best.corr - 0.30) / 0.55);
    const double marginTerm = juce::jlimit (0.0, 1.0, margin / 0.14);
    result.confidence = juce::jlimit (0.0, 1.0, 0.55 * corrTerm + 0.45 * marginTerm);

    return result;
}

KeyResult KeyDetector::analyseFile (const juce::File& file, const Options& opt, juce::String* error)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();

    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr)
    {
        if (error != nullptr)
            *error = "Could not decode " + file.getFileName();
        return {};
    }

    const double sr = reader->sampleRate;
    const auto total = (juce::int64) std::min ((double) reader->lengthInSamples, opt.maxSecondsToAnalyse * sr);
    const int channels = (int) std::max (1u, reader->numChannels);

    std::vector<float> mono ((size_t) total, 0.0f);
    constexpr int chunkSize = 1 << 16;
    juce::AudioBuffer<float> chunk (channels, chunkSize);

    for (juce::int64 pos = 0; pos < total; pos += chunkSize)
    {
        const int len = (int) std::min<juce::int64> (chunkSize, total - pos);
        chunk.clear();
        reader->read (&chunk, 0, len, pos, true, true);

        for (int ch = 0; ch < channels; ++ch)
        {
            const float* src = chunk.getReadPointer (ch);
            for (int i = 0; i < len; ++i)
                mono[(size_t) (pos + i)] += src[i] / (float) channels;
        }
    }

    auto result = analyse (mono.data(), (int) mono.size(), sr, opt);
    if (! result.isValid() && error != nullptr)
        *error = "No clear key found in " + file.getFileName();

    return result;
}

// =============================================================================
juce::String KeyDetector::rootAsciiName (int pitchClass, KeyMode mode)
{
    static constexpr const char* kMajorNames[12] = {
        "C", "Db", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"
    };
    static constexpr const char* kMinorNames[12] = {
        "C", "C#", "D", "Eb", "E", "F", "F#", "G", "G#", "A", "Bb", "B"
    };

    if (pitchClass < 0 || pitchClass >= 12)
        return "---";

    return mode == KeyMode::major ? kMajorNames[pitchClass] : kMinorNames[pitchClass];
}

juce::String KeyDetector::rootDisplayName (int pitchClass, KeyMode mode)
{
    auto name = rootAsciiName (pitchClass, mode);
    // Replace ASCII flat 'b' with Unicode flat U+266D so the pixel bitmap font draws a crisp flat glyph.
    if (name.endsWithChar ('b'))
        return name.dropLastCharacters (1) + juce::String::charToString (0x266d);
    return name;
}

juce::String KeyDetector::formatDisplay (const KeyResult& key)
{
    if (! key.isValid())
        return "---";
    return rootDisplayName (key.rootPitchClass, key.mode)
         + (key.mode == KeyMode::major ? " MAJ" : " MIN");
}

juce::String KeyDetector::formatAscii (const KeyResult& key)
{
    if (! key.isValid())
        return "---";
    return rootAsciiName (key.rootPitchClass, key.mode)
         + (key.mode == KeyMode::major ? " maj" : " min");
}

juce::String KeyDetector::formatFileTag (const KeyResult& key)
{
    if (! key.isValid())
        return {};
    return rootAsciiName (key.rootPitchClass, key.mode)
         + (key.mode == KeyMode::major ? "" : "m");
}

std::array<int, 7> KeyDetector::scaleMidiNotes (const KeyResult& key, int baseOctaveMidi) noexcept
{
    static constexpr std::array<int, 7> kMajorIntervals { 0, 2, 4, 5, 7, 9, 11 };
    static constexpr std::array<int, 7> kMinorIntervals { 0, 2, 3, 5, 7, 8, 10 };

    std::array<int, 7> notes {};
    if (! key.isValid())
        return notes;

    const auto& intervals = (key.mode == KeyMode::major) ? kMajorIntervals : kMinorIntervals;
    const int root = baseOctaveMidi + key.rootPitchClass;
    for (size_t i = 0; i < 7; ++i)
        notes[i] = root + intervals[i];
    return notes;
}

} // namespace klop
