// Generates drum loops at known tempos and checks BpmDetector against them.
// Exit code 0 = all exact-tempo cases passed.

#include "BeatAligner.h"
#include "BpmDetector.h"
#include "KeyDetector.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <vector>

namespace
{
constexpr double kSampleRate = 44100.0;
constexpr double kPi = 3.14159265358979323846;

enum class Style { boomBap, fourOnFloor, trapHalfTime, drill };

struct Case
{
    const char* name;
    double bpm;
    Style style;
    double swing = 0.0; // fraction of an 8th note pushed late on off-beats
    bool octaveAmbiguous = false; // half/double time is an acceptable answer
};

void addKick (std::vector<float>& out, size_t at, float gain)
{
    const size_t len = (size_t) (0.35 * kSampleRate);
    double phase = 0.0;
    for (size_t i = 0; i < len && at + i < out.size(); ++i)
    {
        const double t = (double) i / kSampleRate;
        const double freq = 50.0 + 120.0 * std::exp (-t * 30.0);
        phase += 2.0 * kPi * freq / kSampleRate;
        out[at + i] += gain * (float) (std::sin (phase) * std::exp (-t * 8.0));
    }
}

void addNoiseHit (std::vector<float>& out, size_t at, float gain, double decay, double seconds, std::mt19937& rng, bool highpass)
{
    std::uniform_real_distribution<float> dist (-1.0f, 1.0f);
    const size_t len = (size_t) (seconds * kSampleRate);
    float prev = 0.0f;
    for (size_t i = 0; i < len && at + i < out.size(); ++i)
    {
        const double t = (double) i / kSampleRate;
        float n = dist (rng);
        if (highpass)
        {
            const float hp = n - prev;
            prev = n;
            n = hp;
        }
        out[at + i] += gain * n * (float) std::exp (-t * decay);
    }
}

void add808 (std::vector<float>& out, size_t at, float gain, double freq, double seconds)
{
    const size_t len = (size_t) (seconds * kSampleRate);
    for (size_t i = 0; i < len && at + i < out.size(); ++i)
    {
        const double t = (double) i / kSampleRate;
        out[at + i] += gain * (float) (std::tanh (2.0 * std::sin (2.0 * kPi * freq * t)) * std::exp (-t * 1.5));
    }
}

std::vector<float> render (const Case& c, double seconds, unsigned seed)
{
    std::mt19937 rng (seed);
    std::vector<float> out ((size_t) (seconds * kSampleRate), 0.0f);

    const double beat = 60.0 / c.bpm;
    const double sixteenth = beat / 4.0;
    const int numSixteenths = (int) (seconds / sixteenth);

    auto at = [&] (int step)
    {
        double t = step * sixteenth;
        if (c.swing > 0.0 && (step % 4) == 2)
            t += c.swing * beat * 0.5;
        return (size_t) (t * kSampleRate);
    };

    // Soft pad so the signal is never just clicks.
    for (size_t i = 0; i < out.size(); ++i)
    {
        const double t = (double) i / kSampleRate;
        out[i] += 0.04f * (float) (std::sin (2.0 * kPi * 220.0 * t) + std::sin (2.0 * kPi * 277.2 * t));
    }

    for (int s = 0; s < numSixteenths; ++s)
    {
        const int inBar = s % 16;
        switch (c.style)
        {
            case Style::boomBap:
                if (inBar == 0 || inBar == 10 || inBar == 7) addKick (out, at (s), inBar == 7 ? 0.6f : 0.9f);
                if (inBar == 4 || inBar == 12) addNoiseHit (out, at (s), 0.6f, 18.0, 0.2, rng, false);
                if (inBar % 2 == 0) addNoiseHit (out, at (s), 0.15f, 60.0, 0.05, rng, true);
                break;

            case Style::fourOnFloor:
                if (inBar % 4 == 0) addKick (out, at (s), 0.9f);
                if (inBar == 4 || inBar == 12) addNoiseHit (out, at (s), 0.4f, 20.0, 0.15, rng, false);
                if (inBar % 4 == 2) addNoiseHit (out, at (s), 0.25f, 40.0, 0.08, rng, true);
                break;

            case Style::trapHalfTime:
                // tempo counted at the fast rate (e.g. 140), snare on beat 3
                if (inBar == 0 || inBar == 11) add808 (out, at (s), 0.6f, 45.0, 0.8);
                if (inBar == 8) addNoiseHit (out, at (s), 0.6f, 15.0, 0.25, rng, false);
                if (inBar % 2 == 0 || (s / 16) % 2 == 1) addNoiseHit (out, at (s), 0.12f, 70.0, 0.04, rng, true);
                break;

            case Style::drill:
                if (inBar == 0 || inBar == 3 || inBar == 10) add808 (out, at (s), 0.6f, 49.0, 0.5);
                if (inBar == 4 || inBar == 13) addNoiseHit (out, at (s), 0.55f, 15.0, 0.22, rng, false);
                if (inBar % 3 == 0) addNoiseHit (out, at (s), 0.12f, 70.0, 0.04, rng, true);
                break;
        }
    }

    float peak = 0.0f;
    for (auto v : out) peak = std::max (peak, std::abs (v));
    for (auto& v : out) v /= peak;
    return out;
}
} // namespace

int main()
{
    const Case cases[] = {
        { "boom bap",          88.0, Style::boomBap },
        { "boom bap swing",    92.0, Style::boomBap, 0.12 },
        { "boom bap",          95.5, Style::boomBap },
        { "house",            124.0, Style::fourOnFloor },
        { "house",            128.0, Style::fourOnFloor },
        { "trap (half-time)", 140.0, Style::trapHalfTime },
        { "trap (half-time)", 150.0, Style::trapHalfTime },
        { "trap (half-time)", 130.0, Style::trapHalfTime },
        { "drill",            142.0, Style::drill },
        { "techno / dnb",     174.0, Style::fourOnFloor, 0.0, true },
        { "lofi",              72.0, Style::boomBap, 0.1 },
    };

    klop::BpmDetector::Options options;
    if (const char* v = std::getenv ("KLOP_PRIOR_CENTER")) options.preferredBpm = std::atof (v);
    if (const char* v = std::getenv ("KLOP_PRIOR_WIDTH"))  options.priorWidthOctaves = std::atof (v);
    std::printf ("prior centre %.1f BPM, width %.2f octaves\n\n", options.preferredBpm, options.priorWidthOctaves);

    int exact = 0, octave = 0, wrong = 0;

    for (const auto& c : cases)
    {
        const auto audio = render (c, 60.0, (unsigned) (c.bpm * 10));
        const auto r = klop::BpmDetector::analyse (audio.data(), (int) audio.size(), kSampleRate, options);

        const char* verdict = "WRONG";
        if (std::abs (r.bpm - c.bpm) <= 0.5)                                          { verdict = "ok"; ++exact; }
        else if (std::abs (r.bpm * 2 - c.bpm) <= 1.0 || std::abs (r.bpm / 2 - c.bpm) <= 0.5) { verdict = c.octaveAmbiguous ? "octave (accepted)" : "OCTAVE"; if (! c.octaveAmbiguous) ++octave; }
        else                                                                           ++wrong;

        std::printf ("%-18s want %6.1f  got %6.1f (raw %7.3f, conf %.2f)  %s\n",
                     c.name, c.bpm, r.bpm, r.rawBpm, r.confidence, verdict);
    }

    std::printf ("\n%d exact, %d octave errors, %d wrong\n", exact, octave, wrong);

    // ---- beat-start alignment ------------------------------------------------
    // Prepend known silence (+ a -60 dB noise floor, like a real encode) and
    // optionally a quiet pickup sound before bar 1; check the trim point.
    struct AlignCase
    {
        const char* name;
        Case loop;
        double leadIn;      // seconds of silence before bar 1
        double pickup;      // >0: a soft hit this many seconds before bar 1
        float pickupGain = 0.08f; // tiny gain = inaudible fade-in noise, which is cut
    };

    const AlignCase alignCases[] = {
        { "no lead-in",           { "", 140.0, Style::trapHalfTime }, 0.0,   0.0 },
        { "encoder gap 25 ms",    { "", 145.0, Style::trapHalfTime }, 0.025, 0.0 },
        { "youtube gap 370 ms",   { "", 92.0,  Style::boomBap },      0.370, 0.0 },
        { "long gap 1.234 s",     { "", 128.0, Style::fourOnFloor },  1.234, 0.0 },
        { "drill gap 0.6 s",      { "", 142.0, Style::drill },        0.600, 0.0 },
        { "pickup 0.2 s early",   { "", 140.0, Style::trapHalfTime }, 1.000, 0.2 },
        { "quiet fade 0.13 s",    { "", 134.0, Style::trapHalfTime }, 0.300, 0.13, 0.008f },
    };

    int alignFailures = 0;
    std::printf ("\n");
    for (const auto& a : alignCases)
    {
        const auto loop = render (a.loop, 40.0, 7u);
        const auto lead = (size_t) std::llround (a.leadIn * kSampleRate);

        std::vector<float> audio (lead + loop.size(), 0.0f);
        std::copy (loop.begin(), loop.end(), audio.begin() + (long) lead);

        if (a.pickup > 0.0)
        {
            std::mt19937 rng (3);
            addNoiseHit (audio, lead - (size_t) std::llround (a.pickup * kSampleRate), a.pickupGain, 30.0, 0.1, rng, true);
        }

        std::mt19937 noiseRng (11);
        std::uniform_real_distribution<float> noise (-0.001f, 0.001f);
        for (auto& s : audio)
            s += noise (noiseRng);

        const auto bpm = klop::BpmDetector::analyse (audio.data(), (int) audio.size(), kSampleRate, options);
        const auto start = klop::BeatAligner::findStart (audio.data(), (int) audio.size(), kSampleRate, bpm.rawBpm);

        // Expected: bar 1 exactly, or for an audible pickup the beat before it.
        const double period = 60.0 / a.loop.bpm;
        const double expected = a.pickup > 0.0 && a.pickupGain > 0.01f ? a.leadIn - period * std::ceil (a.pickup / period) : a.leadIn;
        const double got = (double) start.startSample / kSampleRate;
        const double errorMs = (got - expected) * 1000.0;
        const bool ok = std::abs (errorMs) <= 3.0;
        if (! ok)
            ++alignFailures;

        std::printf ("%-20s bpm %6.2f  start %8.4fs  expected %8.4fs  error %+6.2f ms  %s%s\n",
                     a.name, bpm.rawBpm, got, expected, errorMs,
                     start.firstSoundOnGrid ? "on-grid" : "grid-snap", ok ? "" : "  FAIL");
    }
    std::printf ("%d alignment failures\n", alignFailures);

    // ---- musical key & scale detection --------------------------------------
    auto midiToHz = [] (double midi, double detuneCents)
    {
        return 440.0 * std::pow (2.0, ((midi + detuneCents / 100.0) - 69.0) / 12.0);
    };

    auto addRichNote = [&] (std::vector<float>& out, size_t at, double seconds, double midi, float gain, double detuneCents)
    {
        const size_t len = (size_t) (seconds * kSampleRate);
        const double f0 = midiToHz (midi, detuneCents);
        for (size_t i = 0; i < len && at + i < out.size(); ++i)
        {
            const double t = (double) i / kSampleRate;
            const double attack = std::min (1.0, t / 0.015);
            const double decay = std::exp (-t * 2.2);
            const double env = attack * decay;
            const double s = 1.00 * std::sin (2.0 * kPi * f0 * t)
                           + 0.45 * std::sin (2.0 * kPi * 2.0 * f0 * t)
                           + 0.22 * std::sin (2.0 * kPi * 3.0 * f0 * t)
                           + 0.10 * std::sin (2.0 * kPi * 4.0 * f0 * t);
            out[at + i] += gain * (float) (env * s * 0.6);
        }
    };

    struct KeyCase
    {
        const char* name;
        int rootPc;
        klop::KeyMode mode;
        double detuneCents;
        bool harmonicMinor;
        bool drumsOnly;
    };

    const KeyCase keyCases[] = {
        { "C maj pop chords",       0,  klop::KeyMode::major,   0.0, false, false },
        { "A min relative pair",    9,  klop::KeyMode::minor,   0.0, false, false },
        { "F# min trap + 808",      6,  klop::KeyMode::minor,   0.0, false, false },
        { "Bb min trap + 808",     10,  klop::KeyMode::minor,   0.0, false, false },
        { "Eb maj neo-soul",        3,  klop::KeyMode::major,   0.0, false, false },
        { "Ab maj lush pad",        8,  klop::KeyMode::major,   0.0, false, false },
        { "C min harmonic drill",   0,  klop::KeyMode::minor,   0.0, true,  false },
        { "D min detuned +28c",     2,  klop::KeyMode::minor, +28.0, false, false },
        { "G maj detuned -32c",     7,  klop::KeyMode::major, -32.0, false, false },
        { "Drums-only (no key)",   -1,  klop::KeyMode::minor,   0.0, false, true  },
    };

    int keyFailures = 0;
    std::printf ("\n");
    for (const auto& kc : keyCases)
    {
        const double seconds = 16.0;
        std::vector<float> audio ((size_t) (seconds * kSampleRate), 0.0f);
        std::mt19937 rng (42u + (unsigned) (kc.rootPc + 10));

        // Add realistic trap/boom-bap drum noise across every case to verify percussive rejection.
        const double beat = 60.0 / 140.0;
        const int numSteps = (int) (seconds / (beat * 0.25));
        for (int s = 0; s < numSteps; ++s)
        {
            const size_t pos = (size_t) (s * beat * 0.25 * kSampleRate);
            const int inBar = s % 16;
            if (inBar == 8) addNoiseHit (audio, pos, 0.45f, 16.0, 0.20, rng, false);
            if (inBar % 2 == 0) addNoiseHit (audio, pos, 0.14f, 65.0, 0.04, rng, true);
        }

        if (! kc.drumsOnly)
        {
            // 4-bar progression (2 bars tonic, 1 bar subdominant/VI, 1 bar dominant/VII) with bass/808 + triad + arpeggio.
            struct ChordSpec { int rootOff; int thirdOff; int fifthOff; };
            std::vector<ChordSpec> prog;
            if (kc.mode == klop::KeyMode::major)
                prog = { { 0, 4, 7 }, { 7, 11, 14 }, { 9, 12, 16 }, { 5, 9, 12 } }; // I - V - vi - IV
            else if (kc.harmonicMinor)
                prog = { { 0, 3, 7 }, { 5, 8, 12 }, { 7, 11, 14 }, { 0, 3, 7 } };  // i - iv - V - i
            else
                prog = { { 0, 3, 7 }, { 8, 12, 15 }, { 10, 14, 17 }, { 0, 3, 7 } }; // i - VI - VII - i

            const double barSec = beat * 4.0;
            const int numBars = (int) (seconds / barSec);
            for (int bar = 0; bar < numBars; ++bar)
            {
                const auto& ch = prog[(size_t) (bar % (int) prog.size())];
                const size_t barPos = (size_t) (bar * barSec * kSampleRate);

                // 808 bass on root (C2..B2 range: MIDI 36..47)
                const int bassMidi = 36 + ((kc.rootPc + ch.rootOff) % 12);
                add808 (audio, barPos, 0.55f, midiToHz (bassMidi, kc.detuneCents), barSec * 0.85);

                // Pad / piano triad in octave 4-5 (MIDI 60..79)
                const int baseMidi = 60 + kc.rootPc;
                addRichNote (audio, barPos, barSec * 0.95, baseMidi + ch.rootOff,  0.30f, kc.detuneCents);
                addRichNote (audio, barPos, barSec * 0.95, baseMidi + ch.thirdOff, 0.28f, kc.detuneCents);
                addRichNote (audio, barPos, barSec * 0.95, baseMidi + ch.fifthOff, 0.28f, kc.detuneCents);

                // Melodic pluck notes in scale
                const size_t beat2 = barPos + (size_t) (beat * 1.5 * kSampleRate);
                const size_t beat3 = barPos + (size_t) (beat * 2.5 * kSampleRate);
                addRichNote (audio, beat2, beat * 0.9, baseMidi + 12 + ch.thirdOff, 0.18f, kc.detuneCents);
                addRichNote (audio, beat3, beat * 0.9, baseMidi + 12 + ch.fifthOff, 0.18f, kc.detuneCents);
            }
        }

        float peak = 0.0f;
        for (auto v : audio) peak = std::max (peak, std::abs (v));
        if (peak > 0.0f)
            for (auto& v : audio) v /= peak;

        const auto got = klop::KeyDetector::analyse (audio.data(), (int) audio.size(), kSampleRate);
        const bool ok = kc.drumsOnly ? (! got.isValid())
                                     : (got.isValid() && got.rootPitchClass == kc.rootPc && got.mode == kc.mode);
        if (! ok)
            ++keyFailures;

        klop::KeyResult want;
        want.rootPitchClass = kc.rootPc;
        want.mode = kc.mode;

        std::printf ("%-22s want %-7s  got %-7s (conf %.2f, relMargin %.2f, tune %+3.0fc)  %s\n",
                     kc.name,
                     klop::KeyDetector::formatAscii (want).toRawUTF8(),
                     klop::KeyDetector::formatAscii (got).toRawUTF8(),
                     got.confidence, got.relativeMargin, got.tuningCents,
                     ok ? "ok" : "FAIL");
    }
    std::printf ("%d key detection failures\n", keyFailures);

    // ---- MIDI scale note generation (Send to Auto-Tune) ---------------------
    {
        klop::KeyResult cMaj; cMaj.rootPitchClass = 0; cMaj.mode = klop::KeyMode::major;
        const auto cNotes = klop::KeyDetector::scaleMidiNotes (cMaj, 48);
        const std::array<int, 7> wantC { 48, 50, 52, 53, 55, 57, 59 };
        if (cNotes != wantC) ++keyFailures;

        klop::KeyResult fsMin; fsMin.rootPitchClass = 6; fsMin.mode = klop::KeyMode::minor;
        const auto fsNotes = klop::KeyDetector::scaleMidiNotes (fsMin, 48);
        const std::array<int, 7> wantFs { 54, 56, 57, 59, 61, 62, 64 };
        if (fsNotes != wantFs) ++keyFailures;
    }

    return (octave == 0 && wrong == 0 && alignFailures == 0 && keyFailures == 0) ? 0 : 1;
}
