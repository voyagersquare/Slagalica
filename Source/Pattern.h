#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_data_structures/juce_data_structures.h>
#include <vector>
#include <array>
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
    bool reverse = false;     // play the slice backwards
    float probability = 1.0f; // 0..1 chance that the note plays each time it comes around
    float startOffset = 0.0f; // 0..0.9 of the slice skipped at the start
    int stutter = 0;          // 0 = off, else index into PatternTools::stutterNames()
    int ratchet = 0;          // 0 = off, else 2..4 fast hits inside the step

    // Live knobs: random rolls fixed when the note is made, so the pattern knobs can
    // change a note later without changing the pattern (see PatternTools::applySettings).
    enum Dna { dnaDensity = 0, dnaSlice, dnaRepeat, dnaPitchU, dnaPitchV, dnaReverse, dnaProbU, dnaProbV,
               dnaOffsetU, dnaOffsetV, dnaStutterU, dnaStutterV, dnaRatchetU, dnaRatchetV, dnaHuman, dnaCount };
    // Attributes set by hand; the knobs leave them alone.
    enum Manual { manSlice = 1, manPitch = 2, manReverse = 4, manProb = 8, manOffset = 16, manStutter = 32,
                  manRatchet = 64, manVelocity = 128 };

    bool live = false;        // false = a fixed note (drawn by hand, or from an older version)
    int manual = 0;
    std::array<float, dnaCount> dna {};

    bool hasExpression() const { return reverse || probability < 0.999f || startOffset > 0.001f || stutter > 0 || ratchet > 0; }

    bool operator== (const PatternNote& o) const
    {
        return slice == o.slice && std::abs (startBeat - o.startBeat) < 1.0e-9
            && std::abs (lengthBeats - o.lengthBeats) < 1.0e-9 && pitch == o.pitch
            && velocity == o.velocity && fixedLength == o.fixedLength
            && reverse == o.reverse && std::abs (probability - o.probability) < 1.0e-4f
            && std::abs (startOffset - o.startOffset) < 1.0e-4f && stutter == o.stutter && ratchet == o.ratchet;
    }
    bool operator!= (const PatternNote& o) const { return ! operator== (o); }
};

struct Pattern
{
    std::vector<PatternNote> notes;
    int bars = 1;
    double stepBeats = 0.25;  // grid step the pattern was made with
    int cycleSteps = 0;       // polymeter: a figure of this many steps repeats over the bars (0 = off)
    std::vector<PatternNote> reserve;   // notes hidden by DENSITY; they come back when it goes up
    std::vector<std::pair<juce::String, float>> knobs;   // pattern knob values this pattern was made with

    double lengthBeats() const { return bars * 4.0; }
    int numSteps() const      { return juce::jmax (1, juce::roundToInt (lengthBeats() / stepBeats)); }
    bool hasPitchedNotes() const;
    void sortNotes();
    int stepOf (const PatternNote& n) const { return (int) std::floor (n.startBeat / stepBeats + 1.0e-6); }

    bool operator== (const Pattern& o) const
    {
        return bars == o.bars && std::abs (stepBeats - o.stepBeats) < 1.0e-9 && cycleSteps == o.cycleSteps && notes == o.notes;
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
    float reverse = 0.0f;      // 0..1 chance that a note plays backwards
    float probability = 0.0f;  // 0..1 share of notes that only sometimes play
    float offset = 0.0f;       // 0..1 chance of a random start point inside the slice
    float stutter = 0.0f;      // 0..1 chance of a stutter (a short loop at the note start)
    int scale = 0;             // index into PatternTools::scaleNames(); pitch steps stay in the scale
    int cycleSteps = 0;        // polymeter figure length in steps (0 = off)
};

namespace PatternTools
{
    // Grid choices shown in the UI, in the same order as the "grid" parameter.
    juce::StringArray gridNames();
    double gridStepBeats (int gridIndex);

    juce::StringArray barNames();
    int barsFromIndex (int index);

    // The pattern knobs, by parameter id. They change a pattern live (applySettings).
    const juce::StringArray& liveKnobIds();

    // Re-derives every live note from its rolls with the given knobs: which notes are shown (DENSITY),
    // slice (REPEAT), pitch, reverse, probability, offset, stutter, ratchet, velocity and length (GATE).
    // Notes on locked steps and attributes set by hand are kept.
    void applySettings (Pattern& pattern, const GeneratorSettings& settings, const std::vector<char>& lockedSteps = {});

    // Calls f (startBeat, lengthBeats, velocity) for every hit of a note (several for a ratchet).
    template <typename F>
    void forEachHit (const PatternNote& n, double stepBeats, F&& f)
    {
        if (n.ratchet < 2)
        {
            f (n.startBeat, n.lengthBeats, n.velocity);
            return;
        }

        const double sub = juce::jmin (n.lengthBeats, stepBeats) / n.ratchet;
        for (int k = 0; k < n.ratchet; ++k)
            f (n.startBeat + k * sub, sub * 0.9, juce::jlimit (1, 127, n.velocity - k * 10));
    }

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

    // Scales for the pitch randomizer, relative to the sample's own key (its root = 0).
    juce::StringArray scaleNames();
    bool isInScale (int semitones, int scaleIndex);
    int stepInScale (int semitones, int direction, int scaleIndex);   // next pitch up / down that is in the scale

    // Stutter: a short loop at the start of the note.
    juce::StringArray stutterNames();
    double stutterBeats (int index);

    // Polymeter figure lengths.
    juce::StringArray cycleNames();
    int cycleFromIndex (int index);

    // Concatenates patterns (song mode). The result uses the grid of the first one.
    Pattern concatenate (const std::vector<Pattern>& parts);

    // Per-note controllers sent before each note in exported MIDI, read back from the DAW.
    enum Controllers { ccReverse = 102, ccProbability = 103, ccOffset = 104, ccStutter = 105 };

    juce::MidiFile toMidiFile (const Pattern& pattern, int rootNote, int bendRange, double bpm, float swing = 0.0f);
    bool writeMidiFile (const Pattern& pattern, int rootNote, int bendRange, double bpm, float swing, const juce::File& file);

    juce::ValueTree toValueTree (const Pattern& pattern);
    Pattern fromValueTree (const juce::ValueTree& tree);
}
