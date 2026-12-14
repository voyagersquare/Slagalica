#include "KeyDetect.h"
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <cmath>

namespace KeyDetect
{
juce::StringArray keyNames()
{
    return { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
}

Result detect (const juce::AudioBuffer<float>& audio, double sampleRate)
{
    Result result;
    const int n = audio.getNumSamples();
    if (n <= 0 || sampleRate <= 0.0)
        return result;

    constexpr int order = 13;
    constexpr int size = 1 << order;
    const int hop = size / 2;
    juce::dsp::FFT fft (order);
    juce::dsp::WindowingFunction<float> window ((size_t) size, juce::dsp::WindowingFunction<float>::hann, false);

    // Pitch class of every FFT bin from 55 Hz to 2 kHz.
    std::vector<int> binClass ((size_t) size / 2, -1);
    for (int k = 1; k < size / 2; ++k)
    {
        const double f = k * sampleRate / size;
        if (f >= 55.0 && f <= 2000.0)
        {
            const int midi = (int) std::lround (69.0 + 12.0 * std::log2 (f / 440.0));
            binClass[(size_t) k] = ((midi % 12) + 12) % 12;
        }
    }

    std::array<double, 12> chroma {};
    std::vector<float> frame ((size_t) size * 2);
    const int channels = audio.getNumChannels();
    const int maxFrames = 2000;   // enough for about 3 minutes at 44.1 kHz

    for (int start = 0, frames = 0; start < n && frames < maxFrames; start += hop, ++frames)
    {
        std::fill (frame.begin(), frame.end(), 0.0f);
        const int count = juce::jmin (size, n - start);
        for (int ch = 0; ch < channels; ++ch)
        {
            const float* d = audio.getReadPointer (ch, start);
            for (int i = 0; i < count; ++i)
                frame[(size_t) i] += d[i] / (float) channels;
        }

        window.multiplyWithWindowingTable (frame.data(), (size_t) size);
        fft.performFrequencyOnlyForwardTransform (frame.data(), true);

        for (int k = 1; k < size / 2; ++k)
            if (const int pc = binClass[(size_t) k]; pc >= 0)
                chroma[(size_t) pc] += frame[(size_t) k];
    }

    double total = 0.0;
    for (auto c : chroma) total += c;
    if (total <= 1.0e-9)
        return result;

    static const double major[12] = { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88 };
    static const double minor[12] = { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17 };

    auto correlate = [&chroma] (const double* profile, int tonic)
    {
        double mx = 0.0, my = 0.0;
        for (int i = 0; i < 12; ++i) { mx += chroma[(size_t) i]; my += profile[i]; }
        mx /= 12.0; my /= 12.0;

        double sxy = 0.0, sxx = 0.0, syy = 0.0;
        for (int i = 0; i < 12; ++i)
        {
            const double x = chroma[(size_t) ((i + tonic) % 12)] - mx;
            const double y = profile[i] - my;
            sxy += x * y; sxx += x * x; syy += y * y;
        }
        return (sxx > 0.0 && syy > 0.0) ? sxy / std::sqrt (sxx * syy) : 0.0;
    };

    double best = -2.0;
    for (int tonic = 0; tonic < 12; ++tonic)
        for (int mode = 0; mode < 2; ++mode)
        {
            const double c = correlate (mode == 0 ? major : minor, tonic);
            if (c > best)
            {
                best = c;
                result.tonic = tonic;
                result.minor = mode == 1;
            }
        }

    result.confidence = (float) best;
    result.valid = true;
    return result;
}
}
