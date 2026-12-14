#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

// Finds the key of a sample: a chromagram (energy per pitch class) compared with the
// Krumhansl-Schmuckler major and minor key profiles.
namespace KeyDetect
{
    struct Result
    {
        int tonic = 0;          // 0 = C .. 11 = B
        bool minor = false;
        float confidence = 0.0f; // correlation, about 0.5+ means a clear key
        bool valid = false;
    };

    Result detect (const juce::AudioBuffer<float>& audio, double sampleRate);

    juce::StringArray keyNames();   // C, C#, D ... B
}
