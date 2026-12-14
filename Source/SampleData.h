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

// Sound settings of one slice (right-click on a slice in the waveform).
struct SliceSettings
{
    float gainDb = 0.0f;
    int pitch = 0;             // semitones, added to the note's pitch
    bool reverse = false;      // flips the note's direction
    float attackMs = -1.0f;    // < 0 = use the global ATTACK
    float decayMs = 0.0f;      // 0 = no decay stage
    float sustain = 1.0f;      // 0..1 level after the decay
    float releaseMs = -1.0f;   // < 0 = use the global RELEASE

    bool isDefault() const
    {
        return std::abs (gainDb) < 0.01f && pitch == 0 && ! reverse && attackMs < 0.0f
            && decayMs <= 0.0f && sustain >= 0.999f && releaseMs < 0.0f;
    }
};

// Everything the audio thread needs, published as one immutable object.
struct Snapshot
{
    std::shared_ptr<const SampleData> sample;
    std::vector<int> sliceStarts;
    Pattern pattern;
    std::vector<SliceSettings> sliceSettings;   // by slice index; missing = default

    // Song mode: memory slots played one after another.
    bool songActive = false;
    Pattern song;
    juce::String songLetters;                   // slot letter of each part, in order
    std::vector<double> songStarts;             // start beat of each part

    const Pattern& playPattern() const { return songActive && ! song.notes.empty() ? song : pattern; }

    SliceSettings settingsFor (int slice) const
    {
        return slice >= 0 && slice < (int) sliceSettings.size() ? sliceSettings[(size_t) slice] : SliceSettings{};
    }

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
