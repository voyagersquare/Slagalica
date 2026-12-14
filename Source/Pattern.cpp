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

namespace
{
    // 12-bit masks, bit k = semitone k above the root.
    int scaleMask (int index)
    {
        static const int masks[] = {
            0xFFF,                                                          // Chromatic
            (1 << 0) | (1 << 2) | (1 << 4) | (1 << 5) | (1 << 7) | (1 << 9) | (1 << 11),   // Major
            (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 8) | (1 << 10),   // Minor
            (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 8) | (1 << 11),   // Harmonic minor
            (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 9) | (1 << 10),   // Dorian
            (1 << 0) | (1 << 1) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 8) | (1 << 10),   // Phrygian
            (1 << 0) | (1 << 2) | (1 << 4) | (1 << 5) | (1 << 7) | (1 << 9) | (1 << 10),   // Mixolydian
            (1 << 0) | (1 << 2) | (1 << 4) | (1 << 7) | (1 << 9),                         // Pentatonic major
            (1 << 0) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 10),                        // Pentatonic minor
            (1 << 0) | (1 << 3) | (1 << 5) | (1 << 6) | (1 << 7) | (1 << 10),             // Blues
            (1 << 0) | (1 << 7),                                                          // Root + fifth
            (1 << 0),                                                                     // Octaves
        };
        return masks[juce::jlimit (0, (int) std::size (masks) - 1, index)];
    }
}

juce::StringArray scaleNames()
{
    return { "Chromatic", "Major", "Minor", "Harm. Minor", "Dorian", "Phrygian", "Mixolydian",
             "Penta Major", "Penta Minor", "Blues", "Root + 5th", "Octaves" };
}

bool isInScale (int semitones, int scaleIndex)
{
    return (scaleMask (scaleIndex) >> (((semitones % 12) + 12) % 12)) & 1;
}

int stepInScale (int semitones, int direction, int scaleIndex)
{
    const int dir = direction >= 0 ? 1 : -1;
    int v = semitones;
    for (int i = 0; i < 12; ++i)
    {
        v += dir;
        if (isInScale (v, scaleIndex))
            return v;
    }
    return semitones + dir * 12;
}

juce::StringArray stutterNames()   { return { "Off", "1/32", "1/64", "1/128" }; }

double stutterBeats (int index)
{
    static const double beats[] = { 0.0, 0.125, 0.0625, 0.03125 };
    return beats[juce::jlimit (0, 3, index)];
}

juce::StringArray cycleNames()     { return { "Off", "3", "5", "6", "7", "9", "10", "11", "12", "13", "14", "15" }; }

int cycleFromIndex (int index)
{
    static const int steps[] = { 0, 3, 5, 6, 7, 9, 10, 11, 12, 13, 14, 15 };
    return steps[juce::jlimit (0, 11, index)];
}

Pattern concatenate (const std::vector<Pattern>& parts)
{
    Pattern song;
    if (parts.empty())
        return song;

    song.bars = 0;
    song.stepBeats = parts.front().stepBeats;
    double offset = 0.0;

    for (const auto& part : parts)
    {
        for (auto n : part.notes)
        {
            n.startBeat += offset;
            song.notes.push_back (n);
        }
        song.bars += part.bars;
        offset += part.lengthBeats();
    }

    song.bars = juce::jmax (1, song.bars);
    song.sortNotes();
    return song;
}

int barsFromIndex (int index)
{
    static const int bars[] = { 1, 2, 4, 8, 16 };
    return bars[juce::jlimit (0, 4, index)];
}

Pattern generate (const GeneratorSettings& s, juce::Random& random,
                  const Pattern* base, float mutate, const std::vector<char>& lockedSteps)
{
    Pattern p;
    p.bars = juce::jmax (1, s.bars);
    p.stepBeats = s.stepBeats;

    if (s.numSlices <= 0)
        return p;

    const int steps = p.numSteps();
    const double length = p.lengthBeats();

    // Polymeter: only the first 'cycle' steps are made, then repeated over the bars.
    const int cycle = (s.cycleSteps > 0 && s.cycleSteps < steps) ? s.cycleSteps : 0;
    p.cycleSteps = cycle;
    const int makeSteps = cycle > 0 ? cycle : steps;

    // Pitch offsets allowed by the scale.
    std::vector<int> pitches;
    for (int v = -s.pitchRange; v <= s.pitchRange; ++v)
        if (v != 0 && isInScale (v, s.scale))
            pitches.push_back (v);
    const bool useBase = base != nullptr && base->bars == p.bars && std::abs (base->stepBeats - p.stepBeats) < 1.0e-9
                         && base->cycleSteps == cycle;

    std::vector<std::vector<PatternNote>> baseByStep ((size_t) steps);
    if (useBase)
        for (const auto& n : base->notes)
        {
            const int st = p.stepOf (n);
            if (st >= 0 && st < steps)
                baseByStep[(size_t) st].push_back (n);
        }

    std::vector<char> keepLength;   // parallel to p.notes
    int previousSlice = -1;

    for (int st = 0; st < makeSteps; ++st)
    {
        const bool locked = st < (int) lockedSteps.size() && lockedSteps[(size_t) st] != 0;
        const bool keep = useBase && (locked || random.nextFloat() >= mutate);

        if (keep)
        {
            for (auto n : baseByStep[(size_t) st])
            {
                n.slice = n.slice % s.numSlices;
                p.notes.push_back (n);
                keepLength.push_back (locked || n.fixedLength ? 1 : 0);
                previousSlice = n.slice;
            }
            continue;
        }

        if (st != 0 && random.nextFloat() >= s.density)
            continue;   // a rest

        const int slice = (previousSlice >= 0 && random.nextFloat() < s.repeat) ? previousSlice
                                                                                 : random.nextInt (s.numSlices);
        int pitch = 0;
        if (! pitches.empty() && random.nextFloat() < s.pitchChance)
            pitch = pitches[(size_t) random.nextInt ((int) pitches.size())];

        // Per-note expression.
        const bool reverse = s.reverse > 0.0f && random.nextFloat() < s.reverse;
        const float probability = (s.probability > 0.0f && random.nextFloat() < s.probability)
                                      ? (float) (6 + random.nextInt (11)) * 0.05f   // 30..80 %
                                      : 1.0f;
        const float startOffset = (s.offset > 0.0f && random.nextFloat() < s.offset)
                                      ? (float) (1 + random.nextInt (15)) * 0.05f   // 5..75 %
                                      : 0.0f;
        const int stutter = (s.stutter > 0.0f && random.nextFloat() < s.stutter) ? 1 + random.nextInt (3) : 0;

        auto withExpression = [&] (PatternNote n)
        {
            n.reverse = reverse;
            n.probability = probability;
            n.startOffset = startOffset;
            n.stutter = stutter;
            return n;
        };

        // A light accent on quarter notes, plus optional random variation.
        const double startBeat = st * p.stepBeats;
        const bool onQuarter = std::abs (startBeat - std::round (startBeat)) < 1.0e-6;
        int velocity = onQuarter ? 110 : 96;
        velocity += juce::roundToInt ((random.nextFloat() * 2.0f - 1.0f) * s.humanize * 40.0f);
        velocity = juce::jlimit (1, 127, velocity);

        if (s.ratchet > 0.0f && random.nextFloat() < s.ratchet)
        {
            const int hits = 2 + random.nextInt (3);
            const double sub = p.stepBeats / hits;

            for (int k = 0; k < hits; ++k)
            {
                PatternNote n;
                n.slice = slice;
                n.pitch = pitch;
                n.startBeat = startBeat + k * sub;
                n.lengthBeats = sub * 0.9;
                n.velocity = juce::jlimit (1, 127, velocity - k * 10);
                n.fixedLength = true;
                p.notes.push_back (withExpression (n));
                keepLength.push_back (1);
            }
        }
        else
        {
            PatternNote n;
            n.slice = slice;
            n.pitch = pitch;
            n.startBeat = startBeat;
            n.velocity = velocity;
            p.notes.push_back (withExpression (n));
            keepLength.push_back (0);
        }

        previousSlice = slice;
    }

    // Polymeter: repeat the figure until the end of the pattern.
    if (cycle > 0)
    {
        const double cycleBeats = cycle * p.stepBeats;
        const size_t figure = p.notes.size();
        for (int k = 1; k * cycleBeats < length - 1.0e-9; ++k)
            for (size_t i = 0; i < figure; ++i)
            {
                auto n = p.notes[i];
                n.startBeat += k * cycleBeats;
                if (n.startBeat >= length - 1.0e-9)
                    continue;
                p.notes.push_back (n);
                keepLength.push_back (keepLength[i]);
            }
    }

    // Notes are already in time order. Free notes last until the next note (times gate).
    const float gate = juce::jlimit (0.1f, 1.0f, s.gate);
    for (size_t i = 0; i < p.notes.size(); ++i)
    {
        auto& n = p.notes[i];

        if (keepLength[i] != 0)
        {
            n.lengthBeats = juce::jlimit (1.0 / 64.0, juce::jmax (1.0 / 64.0, length - n.startBeat), n.lengthBeats);
            continue;
        }

        double next = length;
        for (size_t j = i + 1; j < p.notes.size(); ++j)
            if (p.notes[j].startBeat > n.startBeat + 1.0e-9)
            {
                next = p.notes[j].startBeat;
                break;
            }

        n.lengthBeats = juce::jmax (p.stepBeats * 0.25, (next - n.startBeat) * (double) gate);
    }

    p.sortNotes();
    return p;
}

double swingBeat (double beat, double stepBeats, float swing)
{
    if (swing <= 0.0f || stepBeats <= 0.0)
        return beat;

    const double offset = juce::jlimit (0.0f, 1.0f, swing) * stepBeats / 3.0;
    const double pair = 2.0 * stepBeats;
    const double k = std::floor (beat / pair + 1.0e-9);
    const double local = beat - k * pair;

    const double warped = local <= stepBeats ? local * (stepBeats + offset) / stepBeats
                                             : (stepBeats + offset) + (local - stepBeats) * (stepBeats - offset) / stepBeats;
    return k * pair + warped;
}

int pitchToBend (int semitones, int bendRange)
{
    if (bendRange <= 0)
        return 8192;

    const double norm = juce::jlimit (-1.0, 1.0, (double) semitones / (double) bendRange);
    return juce::jlimit (0, 16383, 8192 + juce::roundToInt (norm * (norm >= 0 ? 8191.0 : 8192.0)));
}

juce::MidiFile toMidiFile (const Pattern& pattern, int rootNote, int bendRange, double bpm, float swing)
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

    // Per-note controllers, only for the kinds the pattern uses.
    bool usesReverse = false, usesProbability = false, usesOffset = false, usesStutter = false;
    for (const auto& n : notes)
    {
        usesReverse |= n.reverse;
        usesProbability |= n.probability < 0.999f;
        usesOffset |= n.startOffset > 0.001f;
        usesStutter |= n.stutter > 0;
    }

    for (const auto& n : notes)
    {
        const int noteNumber = rootNote + n.slice;
        if (noteNumber < 0 || noteNumber > 127)
            continue;

        const double on  = toTicks (swingBeat (n.startBeat, pattern.stepBeats, swing));
        const double end = swingBeat (juce::jmin (pattern.lengthBeats(), n.startBeat + n.lengthBeats), pattern.stepBeats, swing);
        const double off = juce::jmin (endTicks, juce::jmax (on + 1.0, toTicks (end)));

        if (usesBend)
            seq.addEvent (juce::MidiMessage::pitchWheel (1, pitchToBend (n.pitch, bendRange)), on);
        if (usesReverse)
            seq.addEvent (juce::MidiMessage::controllerEvent (1, ccReverse, n.reverse ? 127 : 0), on);
        if (usesProbability)
            seq.addEvent (juce::MidiMessage::controllerEvent (1, ccProbability, juce::roundToInt (n.probability * 127.0f)), on);
        if (usesOffset)
            seq.addEvent (juce::MidiMessage::controllerEvent (1, ccOffset, juce::roundToInt (n.startOffset * 127.0f)), on);
        if (usesStutter)
            seq.addEvent (juce::MidiMessage::controllerEvent (1, ccStutter, n.stutter), on);

        seq.addEvent (juce::MidiMessage::noteOn (1, noteNumber, (juce::uint8) juce::jlimit (1, 127, n.velocity)), on);
        seq.addEvent (juce::MidiMessage::noteOff (1, noteNumber), off);
    }

    if (usesBend)
        seq.addEvent (juce::MidiMessage::pitchWheel (1, 8192), endTicks);
    if (usesReverse)
        seq.addEvent (juce::MidiMessage::controllerEvent (1, ccReverse, 0), endTicks);
    if (usesProbability)
        seq.addEvent (juce::MidiMessage::controllerEvent (1, ccProbability, 127), endTicks);
    if (usesOffset)
        seq.addEvent (juce::MidiMessage::controllerEvent (1, ccOffset, 0), endTicks);
    if (usesStutter)
        seq.addEvent (juce::MidiMessage::controllerEvent (1, ccStutter, 0), endTicks);

    seq.addEvent (juce::MidiMessage::endOfTrack(), endTicks);
    seq.updateMatchedPairs();

    juce::MidiFile file;
    file.setTicksPerQuarterNote (ppq);
    file.addTrack (seq);
    return file;
}

bool writeMidiFile (const Pattern& pattern, int rootNote, int bendRange, double bpm, float swing, const juce::File& file)
{
    auto midi = toMidiFile (pattern, rootNote, bendRange, bpm, swing);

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
    if (pattern.cycleSteps > 0)
        tree.setProperty ("cycle", pattern.cycleSteps, nullptr);

    for (const auto& n : pattern.notes)
    {
        juce::ValueTree note ("NOTE");
        note.setProperty ("slice", n.slice, nullptr);
        note.setProperty ("start", n.startBeat, nullptr);
        note.setProperty ("length", n.lengthBeats, nullptr);
        note.setProperty ("pitch", n.pitch, nullptr);
        note.setProperty ("velocity", n.velocity, nullptr);
        if (n.fixedLength)
            note.setProperty ("fixed", true, nullptr);
        if (n.reverse)
            note.setProperty ("rev", true, nullptr);
        if (n.probability < 0.999f)
            note.setProperty ("prob", n.probability, nullptr);
        if (n.startOffset > 0.001f)
            note.setProperty ("offset", n.startOffset, nullptr);
        if (n.stutter > 0)
            note.setProperty ("stutter", n.stutter, nullptr);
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
    p.cycleSteps = juce::jmax (0, (int) tree.getProperty ("cycle", 0));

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
        n.fixedLength = (bool) child.getProperty ("fixed", false);
        n.reverse = (bool) child.getProperty ("rev", false);
        n.probability = juce::jlimit (0.0f, 1.0f, (float) child.getProperty ("prob", 1.0f));
        n.startOffset = juce::jlimit (0.0f, 0.9f, (float) child.getProperty ("offset", 0.0f));
        n.stutter = juce::jlimit (0, 3, (int) child.getProperty ("stutter", 0));
        p.notes.push_back (n);
    }

    p.sortNotes();
    return p;
}
}
