#pragma once

#include "SampleData.h"
#include <array>
#include <atomic>

// Simple polyphonic slice player with an attack/release envelope,
// pitch via resampling and click-free slice ends.
class SamplerEngine
{
public:
    static constexpr int auditionTag = -100;

    void prepare (double hostSampleRate);
    void setSample (const SampleData* newSample);   // audio thread only

    struct Settings
    {
        float gain = 1.0f;
        float attackMs = 1.0f;
        float releaseMs = 20.0f;
        bool mono = true;
        bool oneShot = false;
        bool playThrough = true;   // keep playing past the slice end into the next slices
    };
    void setSettings (const Settings& s)  { settings = s; }

    void startVoice (int tag, int slice, juce::Range<int> range, float semitones, float velocity);
    void releaseTag (int tag);
    void releaseAll (bool fast);
    void killAll();

    void render (juce::AudioBuffer<float>& out, int startSample, int numSamples);

    // For the UI.
    std::atomic<double> playheadSample { -1.0 };
    std::atomic<int> playingSlice { -1 };

private:
    struct Voice
    {
        bool active = false;
        int tag = 0;
        int slice = -1;
        int start = 0, end = 0;
        double pos = 0.0, increment = 1.0;
        float gain = 1.0f;
        float env = 0.0f;
        int stage = 0;           // 0 attack, 1 sustain, 2 release
        float attackStep = 1.0f, releaseStep = 1.0f;
        bool oneShot = false;
        juce::uint64 age = 0;
    };

    void beginRelease (Voice& v, bool fast);
    float stepForMs (float ms) const;

    std::array<Voice, 32> voices;
    const SampleData* sample = nullptr;
    double hostRate = 44100.0;
    Settings settings;
    juce::uint64 ageCounter = 0;
    int lastStartedVoice = -1;
};
