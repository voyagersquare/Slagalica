#include "TimeStretch.h"
#include "Slicer.h"
#include <cmath>

#if defined (_MSC_VER)
 #pragma warning (push, 0)
#elif defined (__GNUC__)
 #pragma GCC diagnostic push
 #pragma GCC diagnostic ignored "-Wall"
 #pragma GCC diagnostic ignored "-Wextra"
 #pragma GCC diagnostic ignored "-Wshadow"
 #pragma GCC diagnostic ignored "-Wconversion"
 #pragma GCC diagnostic ignored "-Wsign-conversion"
 #pragma GCC diagnostic ignored "-Wfloat-equal"
 #pragma GCC diagnostic ignored "-Wfloat-conversion"
 #pragma GCC diagnostic ignored "-Wdouble-promotion"
 #pragma GCC diagnostic ignored "-Wunused-parameter"
 #pragma GCC diagnostic ignored "-Wold-style-cast"
 #pragma GCC diagnostic ignored "-Wcast-align"
 #pragma GCC diagnostic ignored "-Wswitch-enum"
 #pragma GCC diagnostic ignored "-Wzero-as-null-pointer-constant"
 #pragma GCC diagnostic ignored "-Wpedantic"
#endif

#include "signalsmith-stretch/signalsmith-stretch.h"

#if defined (_MSC_VER)
 #pragma warning (pop)
#elif defined (__GNUC__)
 #pragma GCC diagnostic pop
#endif

namespace TimeStretch
{
juce::StringArray modeNames()  { return { "Off", "Beats (drums)", "Tonal (melodic)", "Re-Pitch" }; }
juce::StringArray barNames()   { return { "Auto", "1 bar", "2 bars", "4 bars", "8 bars", "16 bars" }; }

int barsFromIndex (int index)
{
    static const int bars[] = { 0, 1, 2, 4, 8, 16 };
    return bars[juce::jlimit (0, 5, index)];
}

double targetSeconds (int bars, double bpm)
{
    return bars * 4.0 * 60.0 / juce::jmax (1.0, bpm);
}

int autoBars (double seconds, double bpm)
{
    int best = 1;
    double bestError = 1.0e9;

    for (int bars : { 1, 2, 4, 8, 16 })
    {
        const double error = std::abs (std::log (targetSeconds (bars, bpm) / juce::jmax (1.0e-6, seconds)));
        if (error < bestError)
        {
            bestError = error;
            best = bars;
        }
    }

    return best;
}

//==============================================================================
juce::AudioBuffer<float> resample (const juce::AudioBuffer<float>& input, int outLength)
{
    const int channels = input.getNumChannels();
    const int n = input.getNumSamples();
    juce::AudioBuffer<float> out (channels, juce::jmax (0, outLength));
    out.clear();

    if (n < 2 || outLength <= 0)
        return out;

    const double step = (double) n / (double) outLength;

    // When shrinking, a gentle low-pass first keeps the result free of aliasing.
    juce::AudioBuffer<float> source (input);
    if (step > 1.0)
    {
        const double cutoff = 0.45 / step;   // in cycles per sample
        juce::IIRFilter filters[2][2];
        const auto coeffs = juce::IIRCoefficients::makeLowPass (1.0, cutoff, 0.7071);
        for (int ch = 0; ch < channels; ++ch)
            for (auto& f : filters[juce::jmin (ch, 1)])
            {
                f.setCoefficients (coeffs);
                f.reset();
                f.processSamples (source.getWritePointer (ch), n);
            }
    }

    for (int ch = 0; ch < channels; ++ch)
    {
        const float* d = source.getReadPointer (ch);
        float* o = out.getWritePointer (ch);

        for (int i = 0; i < outLength; ++i)
        {
            const double pos = i * step;
            const int k = (int) pos;
            const float t = (float) (pos - k);
            auto at = [d, n] (int idx) { return d[juce::jlimit (0, n - 1, idx)]; };

            const float xm1 = at (k - 1), x0 = at (k), x1 = at (k + 1), x2 = at (k + 2);
            const float c = (x1 - xm1) * 0.5f;
            const float v = x0 - x1;
            const float w = c + v;
            const float a = w + v + (x2 - x0) * 0.5f;
            const float b = w + a;
            o[i] = ((((a * t) - b) * t + c) * t + x0);
        }
    }

    return out;
}

//==============================================================================
juce::AudioBuffer<float> wsola (const juce::AudioBuffer<float>& input, int start, int length, int outLength, double sampleRate)
{
    const int channels = input.getNumChannels();
    juce::AudioBuffer<float> out (channels, juce::jmax (0, outLength));
    out.clear();

    start = juce::jlimit (0, input.getNumSamples(), start);
    length = juce::jlimit (0, input.getNumSamples() - start, length);
    if (length <= 0 || outLength <= 0)
        return out;

    int frame = juce::roundToInt (0.024 * sampleRate);
    frame = juce::jmax (256, frame + (frame & 1));
    const int hop = frame / 2;

    // Too short to stretch: copy what fits, decaying audio needs nothing more.
    if (length < frame * 2 || outLength < frame)
    {
        const int copy = juce::jmin (length, outLength);
        for (int ch = 0; ch < channels; ++ch)
            out.copyFrom (ch, 0, input, ch, start, copy);

        const int fade = juce::jmin (copy, juce::roundToInt (0.002 * sampleRate));
        if (copy < length && fade > 0)
            out.applyGainRamp (copy - fade, fade, 1.0f, 0.0f);
        return out;
    }

    // Mono copy for similarity search.
    std::vector<float> mono ((size_t) length, 0.0f);
    for (int ch = 0; ch < channels; ++ch)
    {
        const float* d = input.getReadPointer (ch, start);
        for (int i = 0; i < length; ++i)
            mono[(size_t) i] += d[i];
    }

    std::vector<float> window ((size_t) frame);
    for (int i = 0; i < frame; ++i)
        window[(size_t) i] = 0.5f - 0.5f * std::cos (2.0f * juce::MathConstants<float>::pi * (float) i / (float) frame);

    const double analysisHop = hop * (double) length / (double) outLength;
    const int tolerance = frame / 4;
    const int compare = frame / 2;
    const int maxStart = length - frame;

    juce::AudioBuffer<float> acc (channels, outLength + frame);
    acc.clear();
    std::vector<float> norm ((size_t) (outLength + frame), 0.0f);

    int previous = 0;
    for (int k = 0;; ++k)
    {
        const int outPos = k * hop;
        if (outPos >= outLength)
            break;

        int chosen = 0;
        if (k > 0)
        {
            const int nominal = juce::jlimit (0, maxStart, juce::roundToInt (k * analysisHop));
            const int natural = previous + hop;   // where the last frame would naturally continue

            if (natural + compare <= length)
            {
                // Find the input position near 'nominal' that best continues the output so far.
                double bestScore = -1.0e30;
                int best = nominal;
                auto score = [&] (int cand)
                {
                    double xy = 0.0, yy = 1.0e-9;
                    for (int j = 0; j < compare; j += 2)
                    {
                        const float x = mono[(size_t) (natural + j)];
                        const float y = mono[(size_t) (cand + j)];
                        xy += x * y;
                        yy += y * y;
                    }
                    return xy / std::sqrt (yy);
                };

                const int lo = juce::jmax (0, nominal - tolerance), hi = juce::jmin (maxStart, nominal + tolerance);
                for (int cand = lo; cand <= hi; cand += 2)
                {
                    const double s = score (cand);
                    if (s > bestScore) { bestScore = s; best = cand; }
                }
                for (int cand = juce::jmax (lo, best - 1); cand <= juce::jmin (hi, best + 1); ++cand)
                {
                    const double s = score (cand);
                    if (s > bestScore) { bestScore = s; best = cand; }
                }
                chosen = best;
            }
            else
            {
                chosen = nominal;
            }
        }

        chosen = juce::jlimit (0, maxStart, chosen);
        previous = chosen;

        for (int ch = 0; ch < channels; ++ch)
        {
            const float* src = input.getReadPointer (ch, start + chosen);
            float* dst = acc.getWritePointer (ch, outPos);
            for (int j = 0; j < frame; ++j)
                dst[j] += src[j] * window[(size_t) j];
        }
        for (int j = 0; j < frame; ++j)
            norm[(size_t) (outPos + j)] += window[(size_t) j];
    }

    // Normalise by the window sum: exact at the edges where only one frame contributes.
    for (int ch = 0; ch < channels; ++ch)
    {
        const float* a = acc.getReadPointer (ch);
        float* o = out.getWritePointer (ch);
        for (int i = 0; i < outLength; ++i)
            o[i] = norm[(size_t) i] > 1.0e-4f ? a[i] / norm[(size_t) i] : a[i];
    }

    return out;
}

//==============================================================================
static juce::AudioBuffer<float> stretchBeats (const juce::AudioBuffer<float>& input, double sampleRate, double ratio,
                                              const std::function<bool()>& shouldAbort)
{
    const int channels = input.getNumChannels();
    const int n = input.getNumSamples();
    const int outTotal = juce::roundToInt (n * ratio);

    juce::AudioBuffer<float> out (channels, juce::jmax (1, outTotal));
    out.clear();

    auto onsets = Slicer::transients (input, sampleRate, 0.6f, 4096);
    if (onsets.empty() || onsets.front() != 0)
        onsets.insert (onsets.begin(), 0);

    const int transientLength = juce::roundToInt (0.025 * sampleRate);
    const int fade = juce::roundToInt (0.002 * sampleRate);

    for (size_t i = 0; i < onsets.size(); ++i)
    {
        if (shouldAbort && shouldAbort())
            return {};

        const bool last = i + 1 == onsets.size();
        const int a = onsets[i];
        const int b = last ? n : onsets[i + 1];
        const int outA = juce::roundToInt (a * ratio);
        const int outB = last ? outTotal : juce::roundToInt (b * ratio);

        const int inLen = b - a;
        const int outLen = outB - outA;
        if (inLen <= 0 || outLen <= 0)
            continue;

        // 1. The hit itself, untouched.
        const int t = juce::jmin (transientLength, inLen, outLen);
        for (int ch = 0; ch < channels; ++ch)
            out.copyFrom (ch, outA, input, ch, a, t);

        // 2. The decay, stretched to fill the rest of the segment.
        if (outLen > t && inLen > t)
        {
            auto body = wsola (input, a + t, inLen - t, outLen - t, sampleRate);
            for (int ch = 0; ch < channels; ++ch)
                out.copyFrom (ch, outA + t, body, ch, 0, outLen - t);
        }

        // 3. Short fade before the next hit, so segment joins never click.
        if (! last)
        {
            const int f = juce::jmin (fade, outLen - t);
            if (f > 0)
                out.applyGainRamp (outB - f, f, 1.0f, 0.0f);
        }
    }

    return out;
}

static juce::AudioBuffer<float> stretchTonal (const juce::AudioBuffer<float>& input, double sampleRate, double ratio)
{
    const int channels = input.getNumChannels();
    const int n = input.getNumSamples();
    const int outTotal = juce::roundToInt (n * ratio);

    juce::AudioBuffer<float> out (channels, juce::jmax (1, outTotal));
    out.clear();

    signalsmith::stretch::SignalsmithStretch<float> stretch;
    stretch.presetDefault (channels, (float) sampleRate);

    const bool ok = stretch.exact (input.getArrayOfReadPointers(), n, out.getArrayOfWritePointers(), outTotal);

    if (! ok)
        return wsola (input, 0, n, outTotal, sampleRate);   // very short samples

    return out;
}

juce::AudioBuffer<float> process (const juce::AudioBuffer<float>& input, double sampleRate, Mode mode, double ratio,
                                  const std::function<bool()>& shouldAbort)
{
    ratio = juce::jlimit (0.05, 20.0, ratio);

    switch (mode)
    {
        case beats:    return stretchBeats (input, sampleRate, ratio, shouldAbort);
        case tonal:    return stretchTonal (input, sampleRate, ratio);
        case repitch:  return resample (input, juce::roundToInt (input.getNumSamples() * ratio));
        case off:
        default:       return input;
    }
}
}
