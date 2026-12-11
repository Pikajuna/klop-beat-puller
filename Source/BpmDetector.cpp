#include "BpmDetector.h"

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>

#include <algorithm>
#include <cmath>
#include <numeric>

namespace klop
{
namespace
{
constexpr double kTargetRate = 11025.0;
constexpr int kFftOrder = 10;
constexpr int kFftSize = 1 << kFftOrder;
constexpr int kHop = 64;            // ~172 onset frames per second at 11 kHz
constexpr int kCoarseTeeth = 4;     // comb used to pick the tempo octave
constexpr int kFineTeeth = 16;      // comb used for sub-frame precision
constexpr double kSnapTolerance = 0.12;

std::vector<float> downsample (const float* x, int n, double sampleRate, double& outRate)
{
    const int decim = std::max (1, (int) std::lround (sampleRate / kTargetRate));
    outRate = sampleRate / decim;

    std::vector<float> y ((size_t) (n / decim));
    float peak = 0.0f;

    for (size_t i = 0; i < y.size(); ++i)
    {
        const float* p = x + i * (size_t) decim;
        float acc = 0.0f;
        for (int j = 0; j < decim; ++j)
            acc += p[j];

        y[i] = acc / (float) decim;
        peak = std::max (peak, std::abs (y[i]));
    }

    if (peak > 0.0f)
        for (auto& s : y)
            s /= peak;

    return y;
}

/** Log-magnitude spectral flux, local mean removed, zero-mean. */
std::vector<float> onsetEnvelope (const std::vector<float>& y)
{
    if (y.size() < (size_t) kFftSize * 4)
        return {};

    juce::dsp::FFT fft (kFftOrder);
    juce::dsp::WindowingFunction<float> window ((size_t) kFftSize, juce::dsp::WindowingFunction<float>::hann, false);

    constexpr int numBins = kFftSize / 2 + 1;
    const size_t numFrames = (y.size() - (size_t) kFftSize) / (size_t) kHop + 1;

    std::vector<float> buf (2 * (size_t) kFftSize);
    std::vector<float> prev ((size_t) numBins, 0.0f);
    std::vector<float> flux (numFrames, 0.0f);

    for (size_t f = 0; f < numFrames; ++f)
    {
        std::copy_n (y.data() + f * (size_t) kHop, kFftSize, buf.begin());
        std::fill (buf.begin() + kFftSize, buf.end(), 0.0f);
        window.multiplyWithWindowingTable (buf.data(), (size_t) kFftSize);
        fft.performFrequencyOnlyForwardTransform (buf.data(), true);

        float sum = 0.0f;
        for (int b = 1; b < numBins; ++b)
        {
            const float m = std::log1p (10.0f * buf[(size_t) b]);
            const float d = m - prev[(size_t) b];
            if (d > 0.0f)
                sum += d;
            prev[(size_t) b] = m;
        }

        flux[f] = f == 0 ? 0.0f : sum;
    }

    // Remove the slow trend (local mean over ~0.5 s) and keep only rises.
    constexpr int halfWin = 43;
    std::vector<double> prefix (numFrames + 1, 0.0);
    for (size_t i = 0; i < numFrames; ++i)
        prefix[i + 1] = prefix[i] + flux[i];

    std::vector<float> env (numFrames);
    for (size_t i = 0; i < numFrames; ++i)
    {
        const size_t lo = i > (size_t) halfWin ? i - (size_t) halfWin : 0;
        const size_t hi = std::min (numFrames, i + (size_t) halfWin + 1);
        const double localMean = (prefix[hi] - prefix[lo]) / (double) (hi - lo);
        env[i] = std::max (0.0f, flux[i] - (float) localMean);
    }

    const double mean = std::accumulate (env.begin(), env.end(), 0.0) / (double) env.size();
    for (auto& e : env)
        e -= (float) mean;

    return env;
}

std::vector<double> autocorrelation (const std::vector<float>& e, int maxLag)
{
    const int n = (int) e.size();
    maxLag = std::min (maxLag, n - 1);
    std::vector<double> r ((size_t) maxLag + 2, 0.0);

    for (int lag = 0; lag <= maxLag; ++lag)
    {
        double s = 0.0;
        const float* a = e.data();
        const float* b = e.data() + lag;
        const int count = n - lag;
        for (int i = 0; i < count; ++i)
            s += (double) a[i] * (double) b[i];

        r[(size_t) lag] = s / (double) count;
    }

    if (r[0] > 0.0)
        for (auto& v : r)
            v /= r[0];

    return r;
}

double interp (const std::vector<double>& r, double lag)
{
    const auto i = (size_t) lag;
    if (i + 1 >= r.size())
        return 0.0;

    const double frac = lag - (double) i;
    return r[i] * (1.0 - frac) + r[i + 1] * frac;
}

double combScore (const std::vector<double>& r, double framesPerSecond, double bpm, int teeth)
{
    const double lag = framesPerSecond * 60.0 / bpm;
    double s = 0.0;
    for (int k = 1; k <= teeth; ++k)
        s += interp (r, lag * k);
    return s / teeth;
}

} // namespace

BpmResult BpmDetector::analyse (const float* mono, int numSamples, double sampleRate, const Options& opt)
{
    BpmResult result;
    if (mono == nullptr || numSamples <= 0 || sampleRate <= 0.0)
        return result;

    numSamples = std::min (numSamples, (int) (opt.maxSecondsToAnalyse * sampleRate));

    double rate = 0.0;
    const auto y = downsample (mono, numSamples, sampleRate, rate);
    const auto env = onsetEnvelope (y);
    if (env.empty())
        return result;

    const double fps = rate / kHop;
    const int maxLag = (int) std::ceil (fps * 60.0 / opt.minBpm * kFineTeeth) + 4;
    const auto r = autocorrelation (env, maxLag);

    // --- coarse search: pick the tempo octave --------------------------------
    struct Candidate { double bpm; double score; };
    std::vector<Candidate> grid;
    for (double bpm = opt.minBpm; bpm <= opt.maxBpm + 1e-9; bpm += 0.25)
    {
        const double raw = std::max (0.0, combScore (r, fps, bpm, kCoarseTeeth));
        const double oct = std::log2 (bpm / opt.preferredBpm) / opt.priorWidthOctaves;
        grid.push_back ({ bpm, raw * std::exp (-0.5 * oct * oct) });
    }

    const auto best = std::max_element (grid.begin(), grid.end(),
                                        [] (const Candidate& a, const Candidate& b) { return a.score < b.score; });
    if (best == grid.end() || best->score <= 0.0)
        return result;

    // --- fine search: long comb for precision ---------------------------------
    double fineBpm = best->bpm;
    double fineScore = -1.0;
    for (double bpm = best->bpm - 1.0; bpm <= best->bpm + 1.0; bpm += 0.005)
    {
        const double s = combScore (r, fps, bpm, kFineTeeth);
        if (s > fineScore)
        {
            fineScore = s;
            fineBpm = bpm;
        }
    }

    result.rawBpm = fineBpm;
    result.bpm = std::abs (fineBpm - std::round (fineBpm)) <= kSnapTolerance ? std::round (fineBpm)
                                                                             : std::round (fineBpm * 10.0) / 10.0;
    // Mean normalised autocorrelation at 16 beat multiples: ~0.5+ for a
    // quantised DAW beat, low for rubato / beatless material.
    result.confidence = juce::jlimit (0.0, 1.0, fineScore);

    for (const double alt : { result.bpm / 2.0, result.bpm * 2.0 })
        if (alt >= 40.0 && alt <= 250.0)
            result.alternatives.push_back (alt);

    return result;
}

BpmResult BpmDetector::analyseFile (const juce::File& file, const Options& opt, juce::String* error)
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
        *error = "No steady beat found in " + file.getFileName();

    return result;
}

juce::String BpmDetector::formatBpm (double bpm)
{
    if (std::abs (bpm - std::round (bpm)) < 0.05)
        return juce::String ((int) std::round (bpm));

    return juce::String (bpm, 1);
}

} // namespace klop
