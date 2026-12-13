#include "Pattern.h"
#include <algorithm>

bool Pattern::hasPitchedNotes() const
{
    return std::any_of (notes.begin(), notes.end(), [] (const PatternNote& n) { return n.pitch != 0; });
}

void Pattern::sortNotes()
{
    std::stable_sort (notes.begin(), notes.end(), [] (const PatternNote& a, const PatternNote& b)
    {
        return a.startBeat < b.startBeat;
    });
}

namespace PatternTools
{
juce::StringArray gridNames()   { return { "1/4", "1/8", "1/16", "1/32", "1/8T", "1/16T" }; }

double gridStepBeats (int gridIndex)
{
    static const double steps[] = { 1.0, 0.5, 0.25, 0.125, 1.0 / 3.0, 1.0 / 6.0 };
    return steps[juce::jlimit (0, 5, gridIndex)];
}

juce::StringArray barNames()    { return { "1", "2", "4", "8", "16" }; }

int barsFromIndex (int index)
{
    static const int bars[] = { 1, 2, 4, 8, 16 };
    return bars[juce::jlimit (0, 4, index)];
}

Pattern generate (const GeneratorSettings& s, juce::Random& random)
{
    Pattern p;
    p.bars = juce::jmax (1, s.bars);
    p.stepBeats = s.stepBeats;

    if (s.numSlices <= 0)
        return p;

    const int steps = p.numSteps();

    std::vector<int> onsets;
    for (int step = 0; step < steps; ++step)
        if (step == 0 || random.nextFloat() < s.density)
            onsets.push_back (step);

    int previousSlice = -1;

    for (size_t i = 0; i < onsets.size(); ++i)
    {
        PatternNote n;

        if (previousSlice >= 0 && random.nextFloat() < s.repeat)
            n.slice = previousSlice;
        else
            n.slice = random.nextInt (s.numSlices);

        const int nextStep = (i + 1 < onsets.size()) ? onsets[i + 1] : steps;
        const double gap = (nextStep - onsets[i]) * s.stepBeats;

        n.startBeat = onsets[i] * s.stepBeats;
        n.lengthBeats = juce::jmax (s.stepBeats * 0.25, gap * (double) juce::jlimit (0.1f, 1.0f, s.gate));

        if (s.pitchRange > 0 && random.nextFloat() < s.pitchChance)
        {
            const int amount = random.nextInt (s.pitchRange) + 1;
            n.pitch = random.nextBool() ? amount : -amount;
        }

        // A light accent on quarter notes makes the result groove a little more.
        const double beatPos = std::fmod (n.startBeat, 1.0);
        n.velocity = (beatPos < 1.0e-6) ? 110 : 96;

        p.notes.push_back (n);
        previousSlice = n.slice;
    }

    return p;
}

int pitchToBend (int semitones, int bendRange)
{
    if (bendRange <= 0)
        return 8192;

    const double norm = juce::jlimit (-1.0, 1.0, (double) semitones / (double) bendRange);
    return juce::jlimit (0, 16383, 8192 + juce::roundToInt (norm * (norm >= 0 ? 8191.0 : 8192.0)));
}

juce::MidiFile toMidiFile (const Pattern& pattern, int rootNote, int bendRange, double bpm)
{
    static constexpr int ppq = 960;
    auto toTicks = [] (double beats) { return (double) juce::roundToInt (beats * ppq); };

    juce::MidiMessageSequence seq;
    seq.addEvent (juce::MidiMessage::textMetaEvent (3, "Slagalica"), 0.0);
    seq.addEvent (juce::MidiMessage::timeSignatureMetaEvent (4, 4), 0.0);
    seq.addEvent (juce::MidiMessage::tempoMetaEvent (juce::roundToInt (60000000.0 / juce::jmax (20.0, bpm))), 0.0);

    auto notes = pattern.notes;
    std::stable_sort (notes.begin(), notes.end(), [] (const PatternNote& a, const PatternNote& b)
    {
        return a.startBeat < b.startBeat;
    });

    const bool usesBend = pattern.hasPitchedNotes();
    const double endTicks = toTicks (pattern.lengthBeats());

    for (const auto& n : notes)
    {
        const int noteNumber = rootNote + n.slice;
        if (noteNumber < 0 || noteNumber > 127)
            continue;

        const double on  = toTicks (n.startBeat);
        const double off = juce::jmin (endTicks, juce::jmax (on + 1.0, toTicks (n.startBeat + n.lengthBeats)));

        if (usesBend)
            seq.addEvent (juce::MidiMessage::pitchWheel (1, pitchToBend (n.pitch, bendRange)), on);

        seq.addEvent (juce::MidiMessage::noteOn (1, noteNumber, (juce::uint8) juce::jlimit (1, 127, n.velocity)), on);
        seq.addEvent (juce::MidiMessage::noteOff (1, noteNumber), off);
    }

    if (usesBend)
        seq.addEvent (juce::MidiMessage::pitchWheel (1, 8192), endTicks);

    seq.addEvent (juce::MidiMessage::endOfTrack(), endTicks);
    seq.updateMatchedPairs();

    juce::MidiFile file;
    file.setTicksPerQuarterNote (ppq);
    file.addTrack (seq);
    return file;
}

bool writeMidiFile (const Pattern& pattern, int rootNote, int bendRange, double bpm, const juce::File& file)
{
    auto midi = toMidiFile (pattern, rootNote, bendRange, bpm);

    file.deleteFile();
    juce::FileOutputStream out (file);
    if (! out.openedOk())
        return false;

    const bool ok = midi.writeTo (out, 1);
    out.flush();
    return ok;
}

juce::ValueTree toValueTree (const Pattern& pattern)
{
    juce::ValueTree tree ("PATTERN");
    tree.setProperty ("bars", pattern.bars, nullptr);
    tree.setProperty ("step", pattern.stepBeats, nullptr);

    for (const auto& n : pattern.notes)
    {
        juce::ValueTree note ("NOTE");
        note.setProperty ("slice", n.slice, nullptr);
        note.setProperty ("start", n.startBeat, nullptr);
        note.setProperty ("length", n.lengthBeats, nullptr);
        note.setProperty ("pitch", n.pitch, nullptr);
        note.setProperty ("velocity", n.velocity, nullptr);
        tree.appendChild (note, nullptr);
    }

    return tree;
}

Pattern fromValueTree (const juce::ValueTree& tree)
{
    Pattern p;
    if (! tree.isValid())
        return p;

    p.bars = juce::jmax (1, (int) tree.getProperty ("bars", 1));
    p.stepBeats = juce::jmax (1.0 / 64.0, (double) tree.getProperty ("step", 0.25));

    for (const auto& child : tree)
    {
        if (! child.hasType ("NOTE"))
            continue;

        PatternNote n;
        n.slice = juce::jmax (0, (int) child.getProperty ("slice", 0));
        n.startBeat = (double) child.getProperty ("start", 0.0);
        n.lengthBeats = juce::jmax (1.0 / 64.0, (double) child.getProperty ("length", 0.25));
        n.pitch = (int) child.getProperty ("pitch", 0);
        n.velocity = juce::jlimit (1, 127, (int) child.getProperty ("velocity", 100));
        p.notes.push_back (n);
    }

    p.sortNotes();
    return p;
}
}
