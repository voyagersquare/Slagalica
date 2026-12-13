#include "Slicer.h"
#include <juce_dsp/juce_dsp.h>
#include <algorithm>
#include <cmath>

namespace Slicer
{
void tidy (std::vector<int>& starts, int numSamples, int minGap)
{
    for (auto& s : starts)
        s = juce::jlimit (0, juce::jmax (0, numSamples - 1), s);

    starts.push_back (0);
    std::sort (starts.begin(), starts.end());

    std::vector<int> result;
    for (auto s : starts)
        if (result.empty() || s - result.back() >= minGap)
            result.push_back (s);

    // Drop a last slice that would be shorter than the minimum gap.
    while (result.size() > 1 && numSamples - result.back() < minGap)
        result.pop_back();

    starts = std::move (result);
}

std::vector<int> equal (int numSamples, int numSlices)
{
    std::vector<int> starts;
    numSlices = juce::jlimit (1, maxSlices, numSlices);

    for (int i = 0; i < numSlices; ++i)
        starts.push_back ((int) (((juce::int64) numSamples * i) / numSlices));

    tidy (starts, numSamples, 1);
    return starts;
}

int nearestZeroCrossing (const juce::AudioBuffer<float>& buffer, int position, int radius)
{
    const int n = buffer.getNumSamples();
    if (n < 2 || buffer.getNumChannels() == 0)
        return position;

    auto mono = [&buffer] (int i)
    {
        float v = 0.0f;
        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
            v += buffer.getSample (ch, i);
        return v;
    };

    int best = position;
    int bestDistance = radius + 1;

    for (int i = juce::jmax (1, position - radius); i <= juce::jmin (n - 1, position + radius); ++i)
    {
        const float a = mono (i - 1), b = mono (i);
        if ((a <= 0.0f && b > 0.0f) || (a >= 0.0f && b < 0.0f) || std::abs (b) < 1.0e-9f)
        {
            const int d = std::abs (i - position);
            if (d < bestDistance)
            {
                bestDistance = d;
                best = i;
            }
        }
    }

    return best;
}

std::vector<int> transients (const juce::AudioBuffer<float>& buffer, double sampleRate,
                             float sensitivity, int maxNumSlices)
{
    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();

    constexpr int fftOrder = 10;
    constexpr int fftSize = 1 << fftOrder;
    constexpr int hop = fftSize / 4;

    if (numSamples < fftSize || numChannels == 0)
        return { 0 };

    // Mono mix.
    std::vector<float> mono ((size_t) numSamples, 0.0f);
    for (int ch = 0; ch < numChannels; ++ch)
    {
        auto* data = buffer.getReadPointer (ch);
        for (int i = 0; i < numSamples; ++i)
            mono[(size_t) i] += data[i] / (float) numChannels;
    }

    // Spectral flux onset function.
    juce::dsp::FFT fft (fftOrder);
    juce::dsp::WindowingFunction<float> window ((size_t) fftSize, juce::dsp::WindowingFunction<float>::hann, false);

    const int numFrames = (numSamples - fftSize) / hop + 1;
    std::vector<float> flux ((size_t) numFrames, 0.0f);
    std::vector<float> fftData ((size_t) fftSize * 2, 0.0f);
    std::vector<float> previous ((size_t) fftSize / 2, 0.0f);

    for (int f = 0; f < numFrames; ++f)
    {
        std::fill (fftData.begin(), fftData.end(), 0.0f);
        std::copy_n (mono.begin() + (ptrdiff_t) f * hop, fftSize, fftData.begin());
        window.multiplyWithWindowingTable (fftData.data(), (size_t) fftSize);
        fft.performFrequencyOnlyForwardTransform (fftData.data(), true);

        float sum = 0.0f;
        for (int bin = 1; bin < fftSize / 2; ++bin)
        {
            const float mag = std::log1p (100.0f * fftData[(size_t) bin]);
            sum += juce::jmax (0.0f, mag - previous[(size_t) bin]);
            previous[(size_t) bin] = mag;
        }

        flux[(size_t) f] = (f == 0) ? 0.0f : sum;
    }

    const float maxFlux = *std::max_element (flux.begin(), flux.end());
    if (maxFlux <= 0.0f)
        return { 0 };

    for (auto& v : flux)
        v /= maxFlux;

    // Peak picking with an adaptive threshold.
    sensitivity = juce::jlimit (0.0f, 1.0f, sensitivity);
    const float delta = juce::jmap (sensitivity, 0.45f, 0.015f);
    const int meanRadius = 8;
    const int minGapFrames = juce::jmax (1, (int) std::ceil (0.045 * sampleRate / hop));

    struct Candidate { int frame; float strength; };
    std::vector<Candidate> candidates;
    int lastPeak = -minGapFrames;

    for (int f = 1; f < numFrames - 1; ++f)
    {
        const float v = flux[(size_t) f];
        if (v < flux[(size_t) f - 1] || v < flux[(size_t) f + 1])
            continue;

        float mean = 0.0f;
        int count = 0;
        for (int k = juce::jmax (0, f - meanRadius); k <= juce::jmin (numFrames - 1, f + meanRadius); ++k)
        {
            mean += flux[(size_t) k];
            ++count;
        }
        mean /= (float) count;

        if (v > mean + delta && f - lastPeak >= minGapFrames)
        {
            candidates.push_back ({ f, v - mean });
            lastPeak = f;
        }
    }

    // Too many hits: keep the strongest ones.
    maxNumSlices = juce::jlimit (1, maxSlices, maxNumSlices);
    if ((int) candidates.size() > maxNumSlices - 1)
    {
        std::sort (candidates.begin(), candidates.end(), [] (const Candidate& a, const Candidate& b)
        {
            return a.strength > b.strength;
        });
        candidates.resize ((size_t) juce::jmax (0, maxNumSlices - 1));
    }

    // Refine each hit: find the steepest rise of a short RMS envelope near the frame.
    constexpr int block = 64;
    std::vector<int> starts { 0 };

    for (const auto& c : candidates)
    {
        // The new energy entered somewhere inside this analysis window.
        const int windowStart = c.frame * hop;
        const int from = juce::jmax (0, windowStart - hop);
        const int to = juce::jmin (numSamples - block, windowStart + fftSize + hop);

        int best = windowStart + fftSize / 2;
        float bestRise = -1.0f;
        float prevRms = -1.0f;

        for (int pos = from; pos < to; pos += block / 2)
        {
            float sq = 0.0f;
            for (int i = 0; i < block; ++i)
                sq += mono[(size_t) (pos + i)] * mono[(size_t) (pos + i)];
            const float rms = std::sqrt (sq / block);

            if (prevRms >= 0.0f && rms - prevRms > bestRise)
            {
                bestRise = rms - prevRms;
                best = pos - block / 2;
            }
            prevRms = rms;
        }

        starts.push_back (nearestZeroCrossing (buffer, juce::jmax (0, best), 96));
    }

    tidy (starts, numSamples, (int) (0.02 * sampleRate));
    return starts;
}
}
