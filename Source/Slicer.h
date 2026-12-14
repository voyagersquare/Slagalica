#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>

// Functions that find slice start points in a sample. Every result is sorted,
// starts with 0 and has no duplicates.
namespace Slicer
{
    constexpr int maxSlices = 64;

    std::vector<int> equal (int numSamples, int numSlices);

    // sensitivity: 0 = only the strongest hits, 1 = almost every small hit.
    // maxNumSlices may be larger than maxSlices for internal use (time stretching).
    std::vector<int> transients (const juce::AudioBuffer<float>& buffer, double sampleRate,
                                 float sensitivity, int maxNumSlices = maxSlices);

    // Moves a position to the closest zero crossing within +/- radius samples.
    int nearestZeroCrossing (const juce::AudioBuffer<float>& buffer, int position, int radius);

    // Sorts, removes duplicates and points too close together, makes sure 0 is first.
    void tidy (std::vector<int>& starts, int numSamples, int minGap);
}
