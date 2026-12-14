#pragma once

#include "SampleData.h"
#include <array>
#include <atomic>

// Polyphonic slice player: ADSR envelope, pitch via resampling, reverse,
// start offset, stutter loop and click-free slice ends.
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

    // How one note plays.
    struct NoteParams
    {
        float semitones = 0.0f;
        float velocity = 1.0f;
        bool reverse = false;
        float startOffset = 0.0f;  // 0..0.9 of the slice
        int loopSamples = 0;       // stutter loop length in sample frames (0 = off)
        float gain = 1.0f;         // per-slice gain
        float attackMs = -1.0f;    // < 0 = global
        float decayMs = 0.0f;
        float sustain = 1.0f;
        float releaseMs = -1.0f;   // < 0 = global
    };

    void startVoice (int tag, int slice, juce::Range<int> range, const NoteParams& params);
    void startVoice (int tag, int slice, juce::Range<int> range, float semitones, float velocity)
    {
        NoteParams p;
        p.semitones = semitones;
        p.velocity = velocity;
        startVoice (tag, slice, range, p);
    }
    void releaseTag (int tag);
    void releaseAll (bool fast);
    void killAll();

    void render (juce::AudioBuffer<float>& out, int startSample, int numSamples);

    // For the UI.
    std::atomic<double> playheadSample { -1.0 };
    std::atomic<int> playingSlice { -1 };

private:
    enum Stage { attack = 0, decay, sustain, release };

    struct Voice
    {
        bool active = false;
        int tag = 0;
        int slice = -1;
        int lo = 0, hi = 0;          // playable region [lo, hi)
        double pos = 0.0, increment = 1.0;
        bool forward = true;
        double loopStart = 0.0, loopLength = 0.0, loopFade = 1.0;
        float gain = 1.0f;
        float env = 0.0f;
        int stage = attack;
        float attackStep = 1.0f, decayStep = 0.0f, sustainLevel = 1.0f, releaseStep = 1.0f;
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
