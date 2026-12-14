#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <functional>

// Offline time stretching of a whole sample.
//
//  - beats:   for drums and other rhythmic material. The sample is cut at its transients;
//             every hit (the first 25 ms) is copied untouched and only the decay after it
//             is stretched with WSOLA. Hits stay sharp and land exactly on the new grid.
//  - tonal:   for melodic / harmonic material. Signalsmith Stretch (phase vocoder with
//             multi-resolution peak tracking): pitch and timbre stay the same.
//  - repitch: classic sampler: speed and pitch change together (high quality resampling).
namespace TimeStretch
{
    enum Mode { off = 0, beats, tonal, repitch };

    juce::StringArray modeNames();
    juce::StringArray barNames();     // "Auto", "1 bar", ... "16 bars"
    int barsFromIndex (int index);    // 0 = auto

    double targetSeconds (int bars, double bpm);

    // The bar count (1..16) whose length at this tempo is closest to the sample length.
    int autoBars (double seconds, double bpm);

    // Returns a new buffer of round (numSamples * ratio) samples, ratio = new length / old length.
    // shouldAbort is polled now and then; when it returns true an empty buffer is returned.
    juce::AudioBuffer<float> process (const juce::AudioBuffer<float>& input, double sampleRate, Mode mode, double ratio,
                                      const std::function<bool()>& shouldAbort = {});

    // The building blocks, exposed for testing.
    juce::AudioBuffer<float> wsola (const juce::AudioBuffer<float>& input, int start, int length, int outLength, double sampleRate);
    juce::AudioBuffer<float> resample (const juce::AudioBuffer<float>& input, int outLength);
}
