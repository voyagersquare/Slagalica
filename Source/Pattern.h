#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_data_structures/juce_data_structures.h>
#include <vector>
#include <cmath>

// One note of a Slagalica pattern. Times are in quarter-note beats (4/4 assumed).
struct PatternNote
{
    int slice = 0;            // which slice plays (MIDI note = rootNote + slice)
    double startBeat = 0.0;
    double lengthBeats = 0.25;
    int pitch = 0;            // semitone offset, sent as pitch bend before the note
    int velocity = 100;
    bool fixedLength = false; // ratchet notes keep their own length

    bool operator== (const PatternNote& o) const
    {
        return slice == o.slice && std::abs (startBeat - o.startBeat) < 1.0e-9
            && std::abs (lengthBeats - o.lengthBeats) < 1.0e-9 && pitch == o.pitch
            && velocity == o.velocity && fixedLength == o.fixedLength;
    }
    bool operator!= (const PatternNote& o) const { return ! operator== (o); }
};

struct Pattern
{
    std::vector<PatternNote> notes;
    int bars = 1;
    double stepBeats = 0.25;  // grid step the pattern was made with

    double lengthBeats() const { return bars * 4.0; }
    int numSteps() const      { return juce::jmax (1, juce::roundToInt (lengthBeats() / stepBeats)); }
    bool hasPitchedNotes() const;
    void sortNotes();
    int stepOf (const PatternNote& n) const { return (int) std::floor (n.startBeat / stepBeats + 1.0e-6); }

    bool operator== (const Pattern& o) const
    {
        return bars == o.bars && std::abs (stepBeats - o.stepBeats) < 1.0e-9 && notes == o.notes;
    }
    bool operator!= (const Pattern& o) const { return ! operator== (o); }
};

struct GeneratorSettings
{
    int numSlices = 16;
    int bars = 1;
    double stepBeats = 0.25;
    float density = 0.75f;     // 0..1 chance that a grid step gets a note
    float repeat = 0.15f;      // 0..1 chance that a note repeats the previous slice
    float pitchChance = 0.0f;  // 0..1 chance that a note is transposed
    int pitchRange = 12;       // max transposition in semitones (+/-)
    float gate = 1.0f;         // 0.1..1 of the distance to the next note
    float humanize = 0.0f;     // 0..1 random velocity variation
    float ratchet = 0.0f;      // 0..1 chance that a note becomes a fast roll (2-4 hits)
};

namespace PatternTools
{
    // Grid choices shown in the UI, in the same order as the "grid" parameter.
    juce::StringArray gridNames();
    double gridStepBeats (int gridIndex);

    juce::StringArray barNames();
    int barsFromIndex (int index);

    // Makes a pattern. With a base pattern of the same length and grid:
    //  - locked steps keep exactly what the base has there (a note or a rest),
    //  - every other step is re-rolled with the chance 'mutate' (1 = all new, 0.2 = a variation).
    Pattern generate (const GeneratorSettings& settings, juce::Random& random,
                      const Pattern* base = nullptr, float mutate = 1.0f,
                      const std::vector<char>& lockedSteps = {});

    // Swing moves every second grid step later. swing 0..1, 1 = triplet feel.
    double swingBeat (double beat, double stepBeats, float swing);

    // Pitch bend value (0..16383) for a semitone offset with the given bend range.
    int pitchToBend (int semitones, int bendRange);

    juce::MidiFile toMidiFile (const Pattern& pattern, int rootNote, int bendRange, double bpm, float swing = 0.0f);
    bool writeMidiFile (const Pattern& pattern, int rootNote, int bendRange, double bpm, float swing, const juce::File& file);

    juce::ValueTree toValueTree (const Pattern& pattern);
    Pattern fromValueTree (const juce::ValueTree& tree);
}
