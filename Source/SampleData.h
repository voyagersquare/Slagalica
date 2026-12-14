#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include "Pattern.h"
#include <memory>
#include <vector>

// A loaded sample. Always two channels (mono files are copied to both).
// 'buffer' is what plays (time-stretched when stretching is on); 'original' keeps
// the untouched audio while a stretched version is in use.
struct SampleData
{
    juce::AudioBuffer<float> buffer;
    double sampleRate = 44100.0;
    juce::String filePath;
    juce::String name;

    std::shared_ptr<const juce::AudioBuffer<float>> original;   // null = buffer is the original
    double stretchRatio = 1.0;                                   // buffer length / original length
    int stretchMode = 0;

    int getNumSamples() const { return buffer.getNumSamples(); }
    double getLengthSeconds() const { return getNumSamples() / sampleRate; }

    const juce::AudioBuffer<float>& getOriginal() const { return original != nullptr ? *original : buffer; }
    double getOriginalSeconds() const { return getOriginal().getNumSamples() / sampleRate; }
};

// Everything the audio thread needs, published as one immutable object.
struct Snapshot
{
    std::shared_ptr<const SampleData> sample;
    std::vector<int> sliceStarts;
    Pattern pattern;

    int numSlices() const { return sample != nullptr ? (int) sliceStarts.size() : 0; }

    juce::Range<int> sliceRange (int index) const
    {
        if (sample == nullptr || index < 0 || index >= (int) sliceStarts.size())
            return {};

        const int end = index + 1 < (int) sliceStarts.size() ? sliceStarts[(size_t) index + 1]
                                                              : sample->getNumSamples();
        return { sliceStarts[(size_t) index], end };
    }
};
