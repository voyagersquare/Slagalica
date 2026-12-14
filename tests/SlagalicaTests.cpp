// Small end-to-end checks for Slagalica: chopping, pattern generation,
// MIDI export, audio output, state save/load and an editor screenshot.

#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "SamplerEngine.h"
#include "UI/PianoRoll.h"
#include "UI/SliceEditor.h"
#include "KeyDetect.h"
#include "UI/SlagalicaLookAndFeel.h"
#include <iostream>
#include <set>

namespace
{
int failures = 0;

void check (bool condition, const juce::String& what)
{
    std::cout << (condition ? "  ok    " : "  FAIL  ") << what << std::endl;
    if (! condition)
        ++failures;
}

// A 2 second "drum loop": decaying noise hits at known positions.
juce::File writeTestLoop (std::vector<int>& hitPositions)
{
    constexpr double sr = 44100.0;
    const int length = (int) (2.0 * sr);
    juce::AudioBuffer<float> buffer (2, length);
    buffer.clear();

    juce::Random rnd (1234);
    const double hitTimes[] = { 0.0, 0.25, 0.5, 0.625, 0.875, 1.25, 1.5, 1.75 };

    for (double t : hitTimes)
    {
        const int start = (int) (t * sr);
        hitPositions.push_back (start);
        for (int i = 0; i < (int) (0.12 * sr) && start + i < length; ++i)
        {
            const float env = std::exp (-(float) i / (float) (0.025 * sr));
            const float v = (rnd.nextFloat() * 2.0f - 1.0f) * env * 0.8f;
            buffer.addSample (0, start + i, v);
            buffer.addSample (1, start + i, v);
        }
    }

    auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("slagalica_test_loop.wav");
    file.deleteFile();

    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> out = std::make_unique<juce::FileOutputStream> (file);
    auto writer = wav.createWriterFor (out, juce::AudioFormatWriterOptions{}.withSampleRate (sr).withNumChannels (2).withBitsPerSample (24));
    writer->writeFromAudioSampleBuffer (buffer, 0, length);
    return file;
}

// A 2 second sine, for the melodic stretch modes.
juce::File writeSine (double frequency)
{
    constexpr double sr = 44100.0;
    const int length = (int) (2.0 * sr);
    juce::AudioBuffer<float> buffer (1, length);
    for (int i = 0; i < length; ++i)
        buffer.setSample (0, i, 0.5f * (float) std::sin (juce::MathConstants<double>::twoPi * frequency * i / sr));

    auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("slagalica_test_sine.wav");
    file.deleteFile();

    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> out = std::make_unique<juce::FileOutputStream> (file);
    auto writer = wav.createWriterFor (out, juce::AudioFormatWriterOptions{}.withSampleRate (sr).withNumChannels (1).withBitsPerSample (24));
    writer->writeFromAudioSampleBuffer (buffer, 0, length);
    return file;
}

// Frequency from rising zero crossings in the middle of the buffer.
double estimateFrequency (const juce::AudioBuffer<float>& b, double sr)
{
    const auto* d = b.getReadPointer (0);
    const int from = b.getNumSamples() / 4, to = b.getNumSamples() * 3 / 4;
    double first = -1.0, last = -1.0;
    int crossings = 0;

    for (int i = from; i < to; ++i)
        if (d[i - 1] < 0.0f && d[i] >= 0.0f)
        {
            const double x = i - 1 + d[i - 1] / (d[i - 1] - d[i]);
            if (first < 0.0) first = x; else ++crossings;
            last = x;
        }

    return crossings > 0 ? crossings * sr / (last - first) : 0.0;
}

struct FakePlayHead : juce::AudioPlayHead
{
    double bpm = 100.0;
    bool playing = false;
    double ppq = 0.0;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setBpm (bpm);
        info.setIsPlaying (playing);
        if (playing)
            info.setPpqPosition (ppq);
        return info;
    }
};

// Lets the timer and the background stretch run until it is finished.
bool waitForStretch (SlagalicaProcessor& p, int timeoutMs = 20000)
{
    const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) timeoutMs;
    juce::MessageManager::getInstance()->runDispatchLoopUntil (250);   // the timer picks up changes

    while (juce::Time::getMillisecondCounter() < end)
    {
        juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
        if (! p.getStretchInfo().busy)
            return true;
    }
    return false;
}

void setParam (SlagalicaProcessor& p, const juce::String& id, float value)
{
    auto* param = p.apvts.getParameter (id);
    param->setValueNotifyingHost (param->convertTo0to1 (value));
}

float renderSeconds (SlagalicaProcessor& p, double seconds, juce::MidiBuffer firstBlockMidi = {})
{
    juce::AudioBuffer<float> buffer (2, 512);
    float peak = 0.0f;
    const int blocks = (int) (seconds * 44100.0 / 512.0);

    for (int b = 0; b < blocks; ++b)
    {
        juce::MidiBuffer midi;
        if (b == 0)
            midi = firstBlockMidi;
        p.processBlock (buffer, midi);
        peak = juce::jmax (peak, buffer.getMagnitude (0, 0, 512));
    }

    return peak;
}
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;

    std::vector<int> hits;
    const auto loop = writeTestLoop (hits);

    SlagalicaProcessor proc;
    proc.setPlayConfigDetails (0, 2, 44100.0, 512);
    proc.prepareToPlay (44100.0, 512);

    std::cout << "Load + equal chop" << std::endl;
    juce::String error;
    check (proc.loadFile (loop, error), "sample loads");
    check (proc.getCurrent()->numSlices() == 16, "16 equal slices by default (got " + juce::String (proc.getCurrent()->numSlices()) + ")");
    check (! proc.getCurrent()->pattern.notes.empty(), "a first pattern is made after loading");

    std::cout << "Transient chop" << std::endl;
    setParam (proc, "chopMode", SlagalicaProcessor::chopTransient);
    proc.rechop();
    {
        const auto& starts = proc.getCurrent()->sliceStarts;
        juce::String found;
        for (auto s : starts) found << s << " ";
        std::cout << "        found: " << found << std::endl;

        int matched = 0;
        for (auto h : hits)
            for (auto s : starts)
                if (std::abs (s - h) < (int) (0.01 * 44100))
                {
                    ++matched;
                    break;
                }

        check ((int) starts.size() == (int) hits.size(), "found " + juce::String ((int) starts.size()) + " of " + juce::String ((int) hits.size()) + " hits");
        check (matched == (int) hits.size(), "every hit found within 10 ms (" + juce::String (matched) + ")");
    }

    std::cout << "Lazy chop" << std::endl;
    proc.clearMarkers();
    check (proc.getCurrent()->numSlices() == 1, "clear leaves one slice");
    proc.addMarker (22050);
    proc.addMarker (44100);
    check (proc.getCurrent()->numSlices() == 3, "two added markers make three slices");
    proc.moveMarker (1, 30000);
    check (std::abs (proc.getCurrent()->sliceStarts[1] - 30000) < 100, "marker moved");
    proc.removeMarker (1);
    check (proc.getCurrent()->numSlices() == 2, "marker removed");

    std::cout << "Randomize" << std::endl;
    setParam (proc, "chopMode", SlagalicaProcessor::chopEqual);
    setParam (proc, "slices", 3);      // index 3 = 16 slices
    proc.rechop();
    setParam (proc, "bars", 2);        // index 2 = 4 bars
    setParam (proc, "grid", 2);        // 1/16
    setParam (proc, "pitchChance", 50.0f);
    setParam (proc, "pitchRange", 7.0f);
    setParam (proc, "repeat", 0.0f);
    proc.randomize();
    {
        const auto pattern = proc.getCurrent()->pattern;
        check (pattern.bars == 4, "pattern is 4 bars");
        bool onGrid = true, inRange = true, pitchOk = true;
        for (const auto& n : pattern.notes)
        {
            const double steps = n.startBeat / 0.25;
            onGrid &= std::abs (steps - std::round (steps)) < 1.0e-9;
            inRange &= n.slice >= 0 && n.slice < 16 && n.startBeat + n.lengthBeats <= 16.0 + 1.0e-9;
            pitchOk &= std::abs (n.pitch) <= 7;
        }
        check (pattern.notes.size() > 10, "pattern has notes (" + juce::String ((int) pattern.notes.size()) + ")");
        check (onGrid, "all notes on the 1/16 grid");
        check (inRange, "all notes inside the pattern and slice range");
        check (pitchOk && pattern.hasPitchedNotes(), "pitched notes within +/-7");

        proc.randomize();
        bool different = proc.getCurrent()->pattern.notes.size() != pattern.notes.size();
        for (size_t i = 0; ! different && i < pattern.notes.size(); ++i)
            different = proc.getCurrent()->pattern.notes[i].slice != pattern.notes[i].slice;
        check (different, "randomize again gives a different pattern");
    }

    std::cout << "Repeat" << std::endl;
    {
        GeneratorSettings g;
        g.numSlices = 16; g.bars = 4; g.density = 1.0f; g.repeat = 1.0f;
        juce::Random r (7);
        auto p = PatternTools::generate (g, r);
        bool allSame = true;
        for (auto& n : p.notes) allSame &= n.slice == p.notes.front().slice;
        check (allSame && p.notes.size() == 64, "repeat 100% repeats one slice on every step");
    }

    std::cout << "Locks" << std::endl;
    {
        setParam (proc, "pitchChance", 0.0f);
        setParam (proc, "density", 60.0f);
        proc.randomize();
        const auto before = proc.getCurrent()->pattern;

        auto notesAtStep = [] (const Pattern& p, int step)
        {
            std::vector<PatternNote> result;
            for (const auto& n : p.notes)
                if (p.stepOf (n) == step)
                    result.push_back (n);
            return result;
        };

        int restStep = -1;
        for (int st = 1; st < before.numSteps() && restStep < 0; ++st)
            if (st != 4 && st != 9 && notesAtStep (before, st).empty())
                restStep = st;

        const std::vector<int> lockSteps { 0, 4, 9, restStep };
        for (auto st : lockSteps)
            if (st >= 0)
                proc.toggleStepLock (st);

        bool kept = true;
        for (int round = 0; round < 6; ++round)
        {
            proc.randomize();
            for (auto st : lockSteps)
                if (st >= 0)
                    kept &= notesAtStep (proc.getCurrent()->pattern, st) == notesAtStep (before, st);
        }
        check (restStep > 0, "found an empty step to lock as a rest");
        check (proc.getNumLockedSteps() == 4, "4 steps locked");
        check (kept, "locked steps (notes and the rest) survive 6 randomizes");
        proc.clearLocks();
        check (proc.getNumLockedSteps() == 0, "unlock all");
    }

    std::cout << "Variation" << std::endl;
    {
        auto stepsSame = [] (const Pattern& a, const Pattern& b)
        {
            int same = 0;
            for (int st = 0; st < a.numSteps(); ++st)
            {
                std::vector<int> sa, sb;
                for (auto& n : a.notes) if (a.stepOf (n) == st) sa.push_back (n.slice);
                for (auto& n : b.notes) if (b.stepOf (n) == st) sb.push_back (n.slice);
                same += sa == sb ? 1 : 0;
            }
            return same;
        };

        setParam (proc, "variation", 10.0f);
        const auto before = proc.getCurrent()->pattern;
        proc.variate();
        const auto after = proc.getCurrent()->pattern;
        const int same = stepsSame (before, after);
        check (same >= before.numSteps() * 3 / 4 && after != before,
               "variation 10% changes a little (" + juce::String (same) + " of " + juce::String (before.numSteps()) + " steps kept)");

        setParam (proc, "variation", 100.0f);
        proc.variate();
        check (stepsSame (after, proc.getCurrent()->pattern) < after.numSteps() * 3 / 4, "variation 100% changes a lot");
    }

    std::cout << "History and memory" << std::endl;
    {
        proc.randomize();
        const auto a = proc.getCurrent()->pattern;
        proc.randomize();
        const auto b = proc.getCurrent()->pattern;
        proc.historyBack();
        check (proc.getCurrent()->pattern == a, "undo brings back the previous pattern");
        proc.historyForward();
        check (proc.getCurrent()->pattern == b, "redo goes forward again");

        proc.storeSlot (0);
        proc.randomize();
        check (proc.getCurrent()->pattern != b, "new pattern after storing");
        proc.recallSlot (0);
        check (proc.getCurrent()->pattern == b && proc.isSlotFilled (0), "memory A recalls the stored pattern");

        // A pattern from another length restores the Bars control too.
        setParam (proc, "bars", 0);   // 1 bar
        juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
        check (proc.getCurrent()->pattern.bars == 1, "changing BARS makes a 1 bar pattern");
        proc.recallSlot (0);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
        check (proc.getCurrent()->pattern.bars == 4 && (int) proc.apvts.getRawParameterValue ("bars")->load() == 2,
               "recalling a 4 bar pattern sets BARS back to 4 without re-randomizing");
        check (proc.getCurrent()->pattern == b, "recalled pattern is unchanged");
    }

    std::cout << "Swing, humanize, ratchet" << std::endl;
    {
        check (std::abs (PatternTools::swingBeat (0.25, 0.25, 1.0f) - (0.25 + 0.25 / 3.0)) < 1.0e-9, "swing 100% moves the 2nd 1/16 by a third");
        check (std::abs (PatternTools::swingBeat (0.5, 0.25, 1.0f) - 0.5) < 1.0e-9, "swing keeps the beat");
        check (std::abs (PatternTools::swingBeat (0.25, 0.25, 0.0f) - 0.25) < 1.0e-9, "swing 0% is straight");

        GeneratorSettings g;
        g.numSlices = 8; g.bars = 2; g.density = 1.0f; g.humanize = 1.0f;
        juce::Random r (3);
        auto p = PatternTools::generate (g, r);
        std::set<int> velocities;
        for (auto& n : p.notes) velocities.insert (n.velocity);
        check (velocities.size() > 6, "humanize gives many velocities (" + juce::String ((int) velocities.size()) + ")");

        g.humanize = 0.0f; g.ratchet = 1.0f;
        p = PatternTools::generate (g, r);
        bool groupsOk = (int) p.notes.size() == p.numSteps();
        int hits = 0;
        for (auto& n : p.notes)
        {
            groupsOk &= n.ratchet >= 2 && n.ratchet <= 4;
            hits += n.ratchet;
        }
        check (groupsOk, "ratchet 100% turns every step into a 2-4 hit roll");
        {
            int noteOns = 0;
            auto mf = PatternTools::toMidiFile (p, 36, 24, 120.0, 0.0f);
            for (auto* e : *mf.getTrack (0)) noteOns += e->message.isNoteOn() ? 1 : 0;
            check (noteOns == hits, "MIDI export plays every ratchet hit (" + juce::String (noteOns) + ")");
        }

        g.ratchet = 0.0f;
        p = PatternTools::generate (g, r);
        auto straight = PatternTools::toMidiFile (p, 36, 24, 120.0, 0.0f);
        auto swung = PatternTools::toMidiFile (p, 36, 24, 120.0, 1.0f);
        double firstOffStraight = -1, firstOffSwung = -1;
        for (auto* e : *straight.getTrack (0)) if (e->message.isNoteOn() && e->message.getTimeStamp() >= 240) { firstOffStraight = e->message.getTimeStamp(); break; }
        for (auto* e : *swung.getTrack (0)) if (e->message.isNoteOn() && e->message.getTimeStamp() >= 240) { firstOffSwung = e->message.getTimeStamp(); break; }
        check (firstOffStraight == 240 && firstOffSwung == 320, "MIDI export applies swing (240 -> 320 ticks)");
    }

    std::cout << "Clear" << std::endl;
    {
        setParam (proc, "chopMode", SlagalicaProcessor::chopEqual);
        setParam (proc, "slices", 3);   // 16
        proc.rechop();
        proc.randomize();
        proc.clearPatternAndSlices();
        check (proc.getCurrent()->pattern.notes.empty() && proc.getCurrent()->numSlices() == 16,
               "CLEAR in Equal 16: empty roll with 16 rows");

        setParam (proc, "slices", 1);   // 4
        proc.rechop();
        check (proc.getCurrent()->pattern.notes.empty() && proc.getCurrent()->numSlices() == 4,
               "changing SLICES after CLEAR keeps the roll empty (4 rows)");

        setParam (proc, "grid", 1);     // 1/8
        juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
        check (proc.getCurrent()->pattern.notes.empty() && std::abs (proc.getCurrent()->pattern.stepBeats - 0.5) < 1.0e-9,
               "changing GRID after CLEAR keeps the roll empty");

        setParam (proc, "chopMode", SlagalicaProcessor::chopTransient);
        proc.rechop();
        proc.randomize();
        proc.clearPatternAndSlices();
        check (proc.getCurrent()->pattern.notes.empty() && proc.getCurrent()->numSlices() == 8,
               "CLEAR in Transient: empty roll with 8 rows");

        setParam (proc, "chopMode", SlagalicaProcessor::chopLazy);
        proc.rechop();
        proc.addMarker (30000);
        proc.randomize();
        proc.clearPatternAndSlices();
        check (proc.getCurrent()->pattern.notes.empty() && proc.getCurrent()->numSlices() == 8,
               "CLEAR in Lazy: empty roll with 8 rows");

        proc.historyBack();
        check (! proc.getCurrent()->pattern.notes.empty(), "undo after CLEAR brings the notes back");
        proc.clearPatternAndSlices();
        setParam (proc, "grid", 2);     // back to 1/16
        juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
    }

    std::cout << "Piano roll editing" << std::endl;
    {
        juce::Viewport viewport;
        PianoRoll roll (proc);
        viewport.setViewedComponent (&roll, false);
        viewport.setScrollBarsShown (true, true);
        roll.setViewport (&viewport);
        viewport.setSize (1000, 300);
        roll.updateLayout();
        roll.refresh();

        const auto& pat = proc.getCurrent()->pattern;
        const int rows = proc.getCurrent()->numSlices();
        const double step = pat.stepBeats, len = pat.lengthBeats();
        auto beatX = [&] (double beat) { return PianoRoll::keyWidth + (float) (beat / len) * (float) (roll.getWidth() - PianoRoll::keyWidth); };
        auto sliceY = [&] (int slice)
        {
            const float rh = (float) (roll.getHeight() - PianoRoll::headerHeight) / (float) rows;
            return PianoRoll::headerHeight + (rows - 1 - slice + 0.5f) * rh;
        };

        auto source = juce::Desktop::getInstance().getMainMouseSource();
        const auto now = juce::Time::getCurrentTime();
        juce::Point<float> down;
        auto event = [&] (juce::Point<float> p, juce::ModifierKeys mods, bool dragged)
        {
            return juce::MouseEvent (source, p, mods, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &roll, &roll, now, down, now, 1, dragged);
        };
        const juce::ModifierKeys left (juce::ModifierKeys::leftButtonModifier);

        // Draw a note at step 2 and drag right to make it 4 steps long.
        down = { beatX (2 * step + step * 0.5), sliceY (1) };
        roll.mouseDown (event (down, left, false));
        roll.mouseDrag (event ({ beatX (6 * step), sliceY (1) }, left, true));
        roll.mouseUp (event ({ beatX (6 * step), sliceY (1) }, juce::ModifierKeys(), true));

        auto notes = proc.getCurrent()->pattern.notes;
        check (notes.size() == 1 && notes[0].slice == 1 && std::abs (notes[0].startBeat - 2 * step) < 1.0e-9
                   && std::abs (notes[0].lengthBeats - 4 * step) < 1.0e-9,
               "drawing a note and dragging right makes it 4 steps long");

        // Shorten it from the right edge to 2 steps.
        down = { beatX (6 * step) - 2.0f, sliceY (1) };
        roll.mouseDown (event (down, left, false));
        roll.mouseDrag (event ({ beatX (4 * step), sliceY (1) }, left, true));
        roll.mouseUp (event ({ beatX (4 * step), sliceY (1) }, juce::ModifierKeys(), true));
        notes = proc.getCurrent()->pattern.notes;
        check (notes.size() == 1 && std::abs (notes[0].lengthBeats - 2 * step) < 1.0e-9, "right edge shortens the note to 2 steps");

        // Stretch it from the left edge back to step 0 (end stays at step 4).
        down = { beatX (2 * step) + 2.0f, sliceY (1) };
        roll.mouseDown (event (down, left, false));
        roll.mouseDrag (event ({ beatX (0.0), sliceY (1) }, left, true));
        roll.mouseUp (event ({ beatX (0.0), sliceY (1) }, juce::ModifierKeys(), true));
        notes = proc.getCurrent()->pattern.notes;
        check (notes.size() == 1 && std::abs (notes[0].startBeat) < 1.0e-9 && std::abs (notes[0].lengthBeats - 4 * step) < 1.0e-9,
               "left edge moves the start, the end stays");

        // Click the middle of the note: it is deleted.
        down = { beatX (2 * step), sliceY (1) };
        roll.mouseDown (event (down, left, false));
        roll.mouseUp (event (down, juce::ModifierKeys(), false));
        check (proc.getCurrent()->pattern.notes.empty(), "clicking a note deletes it");

        // Zoom.
        const int width0 = roll.getWidth(), height0 = roll.getHeight();
        juce::MouseWheelDetails wheel {};
        wheel.deltaY = 0.5f;
        roll.mouseWheelMove (event ({ beatX (len / 2), sliceY (0) }, juce::ModifierKeys(), false), wheel);
        roll.mouseWheelMove (event ({ beatX (len / 2), sliceY (0) }, juce::ModifierKeys(), false), wheel);
        check (roll.getWidth() > width0 * 1.4 && roll.getHeight() <= height0 + 1, "wheel zooms horizontally");
        check (viewport.getViewPositionX() > 0, "zoom keeps the mouse point in view (scrolled right)");

        roll.mouseWheelMove (event ({ beatX (len / 2), sliceY (0) }, juce::ModifierKeys (juce::ModifierKeys::shiftModifier), false), wheel);
        check (roll.getZoomY() > 1.1f && roll.getHeight() > height0, "Shift+wheel zooms vertically");

        wheel.deltaY = -0.5f;
        for (int i = 0; i < 20; ++i)
        {
            roll.mouseWheelMove (event ({ 300.0f, 100.0f }, juce::ModifierKeys(), false), wheel);
            roll.mouseWheelMove (event ({ 300.0f, 100.0f }, juce::ModifierKeys (juce::ModifierKeys::shiftModifier), false), wheel);
        }
        check (std::abs (roll.getZoomX() - 1.0f) < 1.0e-3f && std::abs (roll.getZoomY() - 1.0f) < 1.0e-3f, "zooming out stops at 1x");

        viewport.setViewedComponent (nullptr, false);
    }

    std::cout << "MIDI export" << std::endl;
    {
        setParam (proc, "pitchChance", 50.0f);
        proc.randomize();
        auto file = proc.writeTempMidiFile();
        check (file.existsAsFile(), "temp MIDI file written: " + file.getFileName());

        juce::MidiFile midi;
        juce::FileInputStream in (file);
        check (midi.readFrom (in), "MIDI file reads back");
        midi.convertTimestampTicksToSeconds();

        int noteOns = 0, bends = 0;
        bool notesOk = true;
        for (auto* e : *midi.getTrack (0))
        {
            if (e->message.isNoteOn())
            {
                ++noteOns;
                notesOk &= e->message.getNoteNumber() >= 36 && e->message.getNoteNumber() < 36 + 16;
            }
            if (e->message.isPitchWheel()) ++bends;
        }
        check (noteOns == (int) proc.getCurrent()->pattern.notes.size(), "one note-on per pattern note (" + juce::String (noteOns) + ")");
        check (notesOk, "notes are C1.. (36..51)");
        if (proc.getCurrent()->pattern.hasPitchedNotes())
            check (bends == noteOns + 1, "a pitch bend before every note, plus a reset");
        else
            check (bends == 0, "no pitch bends when no note is transposed");
    }

    std::cout << "Audio" << std::endl;
    {
        renderSeconds (proc, 1.5);   // let slices auditioned by the piano roll test ring out
        check (renderSeconds (proc, 0.3) < 1.0e-6f, "silent without notes");

        juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::noteOn (1, 36, (juce::uint8) 100), 10);
        check (renderSeconds (proc, 0.3, midi) > 0.05f, "MIDI note C1 plays slice 1");

        renderSeconds (proc, 0.5);
        proc.setPreviewing (true);
        check (renderSeconds (proc, 2.0) > 0.05f, "preview plays the pattern");
        check (proc.getPreviewBeat() >= 0.0, "preview position is reported");
        proc.setPreviewing (false);
        renderSeconds (proc, 0.5);
        check (renderSeconds (proc, 0.3) < 1.0e-6f, "silent after preview stops");
    }

    std::cout << "Sampler modes (MONO / 1-SHOT / THRU)" << std::endl;
    {
        // A constant signal so the level tells how many voices play.
        SampleData data;
        data.sampleRate = 44100.0;
        data.buffer.setSize (1, 44100);
        for (int i = 0; i < 44100; ++i)
            data.buffer.setSample (0, i, 0.25f);

        auto run = [&data] (bool mono, bool oneShot, bool thru, bool secondNote, bool noteOff, int probeAt)
        {
            SamplerEngine e;
            e.prepare (44100.0);
            e.setSample (&data);
            SamplerEngine::Settings st;
            st.mono = mono;
            st.oneShot = oneShot;
            st.playThrough = thru;
            e.setSettings (st);

            juce::AudioBuffer<float> out (1, 20000);
            out.clear();
            e.startVoice (36, 0, { 0, 2000 }, 0.0f, 1.0f);   // slice 1 = first 2000 samples
            e.render (out, 0, 1000);
            if (secondNote)
                e.startVoice (37, 1, { 2000, 4000 }, 0.0f, 1.0f);
            e.render (out, 1000, 4000);
            if (noteOff)
            {
                e.releaseTag (36);
                e.releaseTag (37);
            }
            e.render (out, 5000, 15000);
            return out.getSample (0, probeAt);
        };

        check (run (true, false, false, false, false, 3000) == 0.0f, "THRU off: a long note stops at the slice end");
        check (std::abs (run (true, false, true, false, false, 3000) - 0.25f) < 1.0e-3f, "THRU on: a long note keeps playing into the next slice");
        check (run (true, false, true, false, true, 8000) == 0.0f, "THRU + gate: the sound stops at note-off");
        check (std::abs (run (true, true, true, false, true, 8000) - 0.25f) < 1.0e-3f, "1-SHOT: note-off is ignored, it plays on");
        check (std::abs (run (false, true, true, true, false, 3000) - 0.5f) < 1.0e-3f, "MONO off: two notes overlap (double level)");
        check (std::abs (run (true, true, true, true, false, 3000) - 0.25f) < 1.0e-3f, "MONO on: the new note cuts the previous one");
    }

    std::cout << "Note expression (reverse / probability / offset / stutter)" << std::endl;
    {
        GeneratorSettings g;
        g.numSlices = 8;
        g.bars = 2;
        g.density = 1.0f;
        g.reverse = 1.0f;
        g.probability = 1.0f;
        g.offset = 1.0f;
        g.stutter = 1.0f;
        juce::Random rnd (7);
        const auto p = PatternTools::generate (g, rnd);
        bool allRev = ! p.notes.empty(), probOk = true, offOk = true, stutOk = true;
        for (const auto& n : p.notes)
        {
            allRev &= n.reverse;
            probOk &= n.probability >= 0.299f && n.probability <= 0.801f;
            offOk &= n.startOffset > 0.0f && n.startOffset <= 0.751f;
            stutOk &= n.stutter >= 1 && n.stutter <= 3;
        }
        check (allRev, "REVERSE 100%: every note plays backwards");
        check (probOk, "PROB 100%: every note gets a 30-80% chance");
        check (offOk, "OFFSET 100%: every note starts inside its slice");
        check (stutOk, "STUTTER 100%: every note stutters (1/32..1/128)");

        g.reverse = g.probability = g.offset = g.stutter = 0.0f;
        g.pitchChance = 1.0f;
        g.pitchRange = 12;
        g.scale = 2;   // minor
        const auto scaled = PatternTools::generate (g, rnd);
        bool inScale = true;
        std::set<int> used;
        for (const auto& n : scaled.notes)
        {
            inScale &= n.pitch != 0 && PatternTools::isInScale (n.pitch, 2);
            used.insert (((n.pitch % 12) + 12) % 12);
        }
        check (inScale && used.count (4) == 0 && used.count (11) == 0, "SCALE Minor: every pitch is in the minor scale");
        check (PatternTools::stepInScale (0, 1, 1) == 2 && PatternTools::stepInScale (4, 1, 1) == 5 && PatternTools::stepInScale (0, -1, 1) == -1,
               "Ctrl+wheel steps through the scale (major: 0 -> 2, 4 -> 5, 0 -> -1)");

        g.pitchChance = 0.0f;
        g.scale = 0;
        g.density = 0.8f;
        g.cycleSteps = 5;
        const auto poly = PatternTools::generate (g, rnd);
        bool repeats = poly.cycleSteps == 5;
        for (const auto& n : poly.notes)
        {
            const double shifted = n.startBeat + 5 * poly.stepBeats;
            if (shifted >= poly.lengthBeats())
                continue;
            bool found = false;
            for (const auto& m : poly.notes)
                found |= std::abs (m.startBeat - shifted) < 1.0e-9 && m.slice == n.slice;
            repeats &= found;
        }
        check (repeats && ! poly.notes.empty(), "POLY 5: the 5-step figure repeats over 2 bars");

        // MIDI export carries the expression as controllers.
        Pattern ex;
        ex.bars = 1;
        PatternNote a, b;
        a.slice = 0; a.reverse = true; a.stutter = 2;
        b.slice = 1; b.startBeat = 1.0; b.probability = 0.5f; b.startOffset = 0.25f;
        ex.notes = { a, b };
        const auto midiFile = PatternTools::toMidiFile (ex, 36, 24, 120.0);
        int ccRev = 0, ccProb = 0, ccOff = 0, ccStut = 0, firstRev = -1, secondProb = -1;
        const auto* track = midiFile.getTrack (0);
        for (int i = 0; i < track->getNumEvents(); ++i)
        {
            const auto& m = track->getEventPointer (i)->message;
            if (! m.isController()) continue;
            const int cc = m.getControllerNumber();
            if (cc == PatternTools::ccReverse)     { ++ccRev; if (firstRev < 0) firstRev = m.getControllerValue(); }
            if (cc == PatternTools::ccProbability) { ++ccProb; if (ccProb == 2) secondProb = m.getControllerValue(); }
            if (cc == PatternTools::ccOffset)      ++ccOff;
            if (cc == PatternTools::ccStutter)     ++ccStut;
        }
        check (ccRev == 3 && ccProb == 3 && ccOff == 3 && ccStut == 3 && firstRev == 127 && secondProb == 64,
               "MIDI export: CC102-105 before every note, plus a reset");

        auto copy = PatternTools::fromValueTree (PatternTools::toValueTree (ex));
        check (copy == ex, "note expression is saved with the pattern");
    }

    std::cout << "Live knobs (change the pattern without a new one)" << std::endl;
    {
        GeneratorSettings g;
        g.numSlices = 16;
        g.bars = 2;
        g.density = 0.5f;
        g.repeat = 0.2f;
        juce::Random rnd (11);
        const auto base = PatternTools::generate (g, rnd);

        auto starts = [] (const Pattern& p)
        {
            std::vector<std::pair<double, int>> v;
            for (const auto& n : p.notes) v.push_back ({ n.startBeat, n.slice });
            return v;
        };

        auto p = base;
        auto s2 = g;
        s2.stutter = 0.5f;
        s2.reverse = 0.5f;
        s2.probability = 0.5f;
        PatternTools::applySettings (p, s2);
        int stutters = 0, reversed = 0;
        for (const auto& n : p.notes) { stutters += n.stutter > 0; reversed += n.reverse; }
        check (starts (p) == starts (base) && stutters > 0 && reversed > 0,
               "STUTTER / REVERSE / PROB up: same notes, now with effects (" + juce::String (stutters) + " stutters)");
        PatternTools::applySettings (p, g);
        check (p == base, "knobs back down: exactly the old pattern");

        auto dense = g;
        dense.density = 0.9f;
        auto p2 = base;
        PatternTools::applySettings (p2, dense);
        bool superset = p2.notes.size() > base.notes.size();
        for (const auto& n : base.notes)
        {
            bool found = false;
            for (const auto& m : p2.notes) found |= std::abs (m.startBeat - n.startBeat) < 1.0e-9;
            superset &= found;
        }
        check (superset, "DENSITY up adds notes, the old ones stay (" + juce::String ((int) base.notes.size()) + " -> "
                             + juce::String ((int) p2.notes.size()) + ")");
        PatternTools::applySettings (p2, g);
        check (p2 == base, "DENSITY back down: exactly the old pattern");

        auto p3 = base;
        p3.notes[1].manual |= PatternNote::manStutter;
        p3.notes[1].stutter = 0;
        auto all = g;
        all.stutter = 1.0f;
        PatternTools::applySettings (p3, all);
        check (p3.notes[1].stutter == 0 && p3.notes[2].stutter > 0, "a stutter set by hand stays when the knob moves");

        std::vector<char> locks ((size_t) base.numSteps(), 0);
        const int lockedStep = base.stepOf (base.notes[3]);
        locks[(size_t) lockedStep] = 1;
        auto p4 = base;
        PatternTools::applySettings (p4, all, locks);
        bool lockedKept = false;
        for (const auto& n : p4.notes)
            if (p4.stepOf (n) == lockedStep)
                lockedKept = n.stutter == 0;
        check (lockedKept, "a locked step is not changed by the knobs");

        auto round = PatternTools::fromValueTree (PatternTools::toValueTree (base));
        auto round2 = round;
        PatternTools::applySettings (round2, dense);
        auto denseBase = base;
        PatternTools::applySettings (denseBase, dense);
        check (round == base && round2 == denseBase && round.reserve.size() == base.reserve.size(),
               "saved patterns keep their rolls and hidden notes");

        // In the plugin: turning STUTTER while the pattern plays.
        setParam (proc, "stutter", 0.0f);
        setParam (proc, "density", 60.0f);
        proc.randomize();
        const auto before = proc.getCurrent()->pattern;
        const int historyBefore = proc.getHistorySize();
        setParam (proc, "stutter", 70.0f);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
        const auto after = proc.getCurrent()->pattern;
        int afterStutters = 0;
        for (const auto& n : after.notes) afterStutters += n.stutter > 0;
        check (starts (after) == starts (before) && afterStutters > 0, "plugin: STUTTER knob changes the playing pattern live");
        juce::MessageManager::getInstance()->runDispatchLoopUntil (1000);
        check (proc.getHistorySize() == historyBefore + 1, "the live change goes into the history once");
        proc.historyBack();
        check (proc.getCurrent()->pattern == before && proc.apvts.getRawParameterValue ("stutter")->load() < 0.5f,
               "undo brings back the pattern and the STUTTER knob");
        juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
        check (proc.getCurrent()->pattern == before, "undo does not re-apply the knobs");
    }

    std::cout << "Keys (SAMPLE KEY / SONG KEY / AUTO)" << std::endl;
    {
        // Chords as summed sines, the tonic a little louder.
        auto chord = [] (std::initializer_list<std::pair<double, float>> tones)
        {
            juce::AudioBuffer<float> b (1, 44100 * 3);
            b.clear();
            for (auto [f, a] : tones)
                for (int i = 0; i < b.getNumSamples(); ++i)
                    b.addSample (0, i, a * (float) std::sin (juce::MathConstants<double>::twoPi * f * i / 44100.0));
            return b;
        };

        const auto am = KeyDetect::detect (chord ({ { 220.0, 0.5f }, { 261.63, 0.3f }, { 329.63, 0.3f }, { 440.0, 0.3f }, { 293.66, 0.1f } }), 44100.0);
        check (am.valid && am.tonic == 9 && am.minor, "AUTO: A minor chord -> Am (" + KeyDetect::keyNames()[am.tonic] + (am.minor ? "m" : "") + ")");
        const auto c = KeyDetect::detect (chord ({ { 261.63, 0.5f }, { 329.63, 0.3f }, { 392.0, 0.3f }, { 523.25, 0.3f }, { 349.23, 0.1f } }), 44100.0);
        check (c.valid && c.tonic == 0 && ! c.minor, "AUTO: C major chord -> C (" + KeyDetect::keyNames()[c.tonic] + (c.minor ? "m" : "") + ")");

        SlagalicaProcessor kp;
        kp.setPlayConfigDetails (0, 2, 44100.0, 512);
        kp.prepareToPlay (44100.0, 512);
        auto transposeFor = [&kp] (int sampleKey, int songKey)
        {
            setParam (kp, "sampleKey", (float) sampleKey);
            setParam (kp, "songKey", (float) songKey);
            return kp.getKeyTranspose();
        };
        check (transposeFor (0, 9) == -3 && transposeFor (0, 6) == -6 && transposeFor (0, 7) == -5
                   && transposeFor (2, 0) == -2 && transposeFor (9, 0) == 3 && transposeFor (4, 4) == 0,
               "transpose takes the nearest way (C->A -3, C->G -5, A->C +3)");

        const auto sine = writeSine (440.0);
        juce::String err;
        kp.loadFile (sine, err);
        setParam (kp, "playThru", 0.0f);

        auto speedAfterNote = [&kp]
        {
            renderSeconds (kp, 0.3);
            juce::AudioBuffer<float> buf (2, 512);
            juce::MidiBuffer m;
            m.addEvent (juce::MidiMessage::noteOn (1, 36, (juce::uint8) 127), 0);
            kp.processBlock (buf, m);
            return (kp.getPlayheadSample() - kp.getCurrent()->sliceRange (0).getStart()) / 512.0;
        };
        transposeFor (0, 0);
        const double plain = speedAfterNote();
        transposeFor (0, 2);   // C -> D: +2
        const double up = speedAfterNote();
        check (std::abs (up / plain - std::pow (2.0, 2.0 / 12.0)) < 0.01, "SONG KEY D with SAMPLE KEY C plays 2 semitones up");

        transposeFor (0, 0);
        setParam (kp, "scale", 0.0f);
        const auto found = kp.detectSampleKey();
        check (found.valid && found.tonic == 9 && (int) kp.apvts.getRawParameterValue ("sampleKey")->load() == 9
                   && (int) kp.apvts.getRawParameterValue ("scale")->load() != 0,
               "AUTO on a 440 Hz sample sets SAMPLE KEY to A and a scale");
        sine.deleteFile();
    }

    std::cout << "Host sync (DAW play / stop)" << std::endl;
    {
        std::vector<int> hits4;
        const auto loop4 = writeTestLoop (hits4);
        FakePlayHead head;
        head.bpm = 120.0;

        SlagalicaProcessor hp;
        hp.setPlayConfigDetails (0, 2, 44100.0, 512);
        hp.prepareToPlay (44100.0, 512);
        hp.setPlayHead (&head);
        juce::String err;
        hp.loadFile (loop4, err);
        setParam (hp, "playThru", 0.0f);

        // Runs the host transport for some time, moving its position like a DAW does.
        auto runHost = [&] (double seconds, juce::MidiBuffer firstBlock = {})
        {
            juce::AudioBuffer<float> buf (2, 512);
            float peak = 0.0f;
            const int blocks = (int) (seconds * 44100.0 / 512.0);
            for (int b = 0; b < blocks; ++b)
            {
                juce::MidiBuffer m;
                if (b == 0) m = firstBlock;
                hp.processBlock (buf, m);
                peak = juce::jmax (peak, buf.getMagnitude (0, 512));
                if (head.playing)
                    head.ppq += 512.0 / 44100.0 * head.bpm / 60.0;
            }
            return peak;
        };

        runHost (0.3);
        check (! hp.isPreviewing(), "host stopped: no preview");

        head.playing = true;
        head.ppq = 0.0;
        const float playing = runHost (1.0);
        check (hp.isPreviewing() && playing > 0.05f, "DAW play starts the preview by itself");
        check (std::abs (hp.getPreviewBeat() - std::fmod (head.ppq - 512.0 / 44100.0 * 2.0, hp.getCurrent()->pattern.lengthBeats())) < 0.05,
               "the preview follows the DAW position");

        head.playing = false;
        runHost (0.6);
        check (! hp.isPreviewing() && runHost (0.3) < 1.0e-6f, "DAW stop stops the preview");

        setParam (hp, "hostSync", 0.0f);
        head.playing = true;
        head.ppq = 0.0;
        runHost (0.5);
        check (! hp.isPreviewing(), "SYNC off: DAW play does not start the preview");
        head.playing = false;
        runHost (0.3);

        setParam (hp, "hostSync", 1.0f);
        head.playing = true;
        head.ppq = 0.0;
        runHost (0.2);
        juce::MidiBuffer clip;
        clip.addEvent (juce::MidiMessage::noteOn (1, 37, (juce::uint8) 100), 0);
        runHost (0.1, clip);
        check (! hp.isPreviewing(), "a MIDI clip on the track turns the automatic preview off (no double pattern)");
        head.playing = false;
        runHost (0.3);

        hp.setPlayHead (nullptr);
        loop4.deleteFile();
    }

    std::cout << "Engine: reverse / offset / stutter / slice ADSR" << std::endl;
    {
        // A ramp: the value tells where in the sample the voice reads.
        SampleData data;
        data.sampleRate = 44100.0;
        data.buffer.setSize (1, 40000);
        for (int i = 0; i < 40000; ++i)
            data.buffer.setSample (0, i, (float) i / 40000.0f);

        auto play = [&data] (const SamplerEngine::NoteParams& np, int frames)
        {
            SamplerEngine e;
            e.prepare (44100.0);
            e.setSample (&data);
            SamplerEngine::Settings st;
            st.playThrough = false;
            st.attackMs = 0.3f;
            e.setSettings (st);
            juce::AudioBuffer<float> out (1, frames);
            out.clear();
            e.startVoice (1, 0, { 10000, 20000 }, np);
            e.render (out, 0, frames);
            return out;
        };

        SamplerEngine::NoteParams fwd;
        auto o = play (fwd, 2000);
        check (std::abs (o.getSample (0, 1000) - 11000.0f / 40000.0f) < 0.002f, "forward reads from the slice start");

        SamplerEngine::NoteParams rev;
        rev.reverse = true;
        o = play (rev, 2000);
        check (o.getSample (0, 1000) > 0.47f && o.getSample (0, 1000) < 0.5f && o.getSample (0, 1500) < o.getSample (0, 1000),
               "reverse reads from the slice end, backwards");

        SamplerEngine::NoteParams off;
        off.startOffset = 0.5f;
        o = play (off, 2000);
        check (std::abs (o.getSample (0, 1000) - 16000.0f / 40000.0f) < 0.002f, "start offset 50% starts in the middle of the slice");

        SamplerEngine::NoteParams stut;
        stut.loopSamples = 400;
        o = play (stut, 3000);
        check (std::abs (o.getSample (0, 1200) - o.getSample (0, 2000)) < 1.0e-3f && o.getSample (0, 2000) < 0.262f,
               "stutter loops the first 400 samples");

        SamplerEngine::NoteParams env;
        env.decayMs = 10.0f;
        env.sustain = 0.5f;
        env.gain = 0.5f;
        o = play (env, 3000);
        const float expected = 0.5f * 0.5f * (10000.0f + 2500.0f) / 40000.0f;
        check (std::abs (o.getSample (0, 2500) - expected) < 0.002f, "slice gain and decay/sustain shape the level");
    }

    std::cout << "Slice settings, host controllers, song, WAV export" << std::endl;
    {
        std::vector<int> hits3;
        const auto loop3 = writeTestLoop (hits3);
        FakePlayHead head;
        head.bpm = 120.0;

        SlagalicaProcessor fp;
        fp.setPlayConfigDetails (0, 2, 44100.0, 512);
        fp.prepareToPlay (44100.0, 512);
        fp.setPlayHead (&head);
        juce::String err;
        fp.loadFile (loop3, err);
        setParam (fp, "chopMode", SlagalicaProcessor::chopTransient);
        fp.rechop();
        setParam (fp, "playThru", 0.0f);   // each test note ends at its slice end
        renderSeconds (fp, 0.1);

        auto noteOn = [] (int note, std::initializer_list<std::pair<int, int>> ccs = {})
        {
            juce::MidiBuffer m;
            for (auto [cc, v] : ccs)
                m.addEvent (juce::MidiMessage::controllerEvent (1, cc, v), 0);
            m.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 127), 1);
            return m;
        };

        const float normal = renderSeconds (fp, 0.2, noteOn (36));
        renderSeconds (fp, 0.5);
        check (renderSeconds (fp, 0.2, noteOn (36, { { PatternTools::ccProbability, 0 } })) < 1.0e-6f,
               "host CC103 = 0: the note is skipped");
        renderSeconds (fp, 0.5, noteOn (36, { { PatternTools::ccProbability, 127 } }));
        renderSeconds (fp, 0.5);

        {
            juce::AudioBuffer<float> buf (2, 512);
            auto m = noteOn (36, { { PatternTools::ccReverse, 127 } });
            fp.processBlock (buf, m);
            const auto range = fp.getCurrent()->sliceRange (0);
            check (fp.getPlayheadSample() > range.getStart() + range.getLength() * 0.5, "host CC102 = 127: the slice plays backwards");
            juce::MidiBuffer reset;
            reset.addEvent (juce::MidiMessage::controllerEvent (1, PatternTools::ccReverse, 0), 0);
            fp.processBlock (buf, reset);
            renderSeconds (fp, 0.5);
        }

        SliceSettings ss;
        ss.gainDb = -12.0f;
        ss.pitch = 3;
        ss.reverse = true;
        fp.setSliceSettings (0, ss);
        const float quieter = renderSeconds (fp, 0.2, noteOn (36));
        renderSeconds (fp, 0.5);
        check (quieter < normal * 0.5f && quieter > 0.0f, "slice gain -12 dB makes slice 1 quieter");

        // Song: A (1 bar) + B (2 bars) + A.
        setParam (fp, "bars", 0);
        waitForStretch (fp);
        fp.randomize();
        fp.storeSlot (0);
        const auto patternA = fp.getCurrent()->pattern;
        setParam (fp, "bars", 1);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
        fp.randomize();
        fp.storeSlot (1);
        fp.setSongChain ("a b a x");
        fp.setSongMode (true);
        const auto song = fp.getCurrent()->playPattern();
        check (fp.getSongChain() == "ABA" && song.bars == 4 && fp.getCurrent()->songActive, "song ABA = 1 + 2 + 1 bars");
        bool tailIsA = true;
        int countA = 0;
        for (const auto& n : song.notes)
            if (n.startBeat >= 12.0 - 1.0e-9)
                ++countA;
        tailIsA = countA == (int) patternA.notes.size();
        check (tailIsA, "the song ends with pattern A again");

        fp.setPreviewing (true);
        renderSeconds (fp, 2.6);   // 120 BPM: 1 bar = 2 s, so we are in B
        check (fp.getSongPosition().startsWith ("B 2/3"), "song position shows part B (" + fp.getSongPosition() + ")");
        fp.setPreviewing (false);
        renderSeconds (fp, 0.5);

        {
            const auto midiFile = fp.writeTempMidiFile();
            juce::MidiFile mf;
            juce::FileInputStream in (midiFile);
            mf.readFrom (in);
            mf.convertTimestampTicksToSeconds();
            check (midiFile.getFileName().contains ("song_ABA") && mf.getLastTimestamp() > 7.9, "DRAG MIDI in song mode exports the whole song (8 s)");
            midiFile.deleteFile();
        }

        // WAV export of the song: 4 bars at 120 BPM = 8 s.
        const auto audio = fp.renderPatternAudio (44100.0);
        check (std::abs (audio.getNumSamples() - 8 * 44100) <= 1 && audio.getMagnitude (0, audio.getNumSamples()) > 0.05f,
               "WAV render: 8.0 s loop with sound");
        const auto wavFile = fp.writeTempWavFile();
        {
            juce::AudioFormatManager fm;
            fm.registerBasicFormats();
            std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (wavFile));
            check (reader != nullptr && std::abs ((int) reader->lengthInSamples - 8 * 44100) <= 1 && reader->numChannels == 2,
                   "DRAG WAV writes a stereo WAV file");
        }
        wavFile.deleteFile();

        fp.setSongMode (false);
        check (fp.getCurrent()->playPattern() == fp.getCurrent()->pattern, "song off: back to the current pattern");
        fp.setSongMode (true);

        // Everything is saved with the project.
        juce::MemoryBlock state;
        fp.getStateInformation (state);
        SlagalicaProcessor copy;
        copy.setStateInformation (state.getData(), (int) state.getSize());
        const auto cs = copy.getSliceSettings (0);
        check (std::abs (cs.gainDb + 12.0f) < 0.01f && cs.pitch == 3 && cs.reverse, "slice settings restored");
        check (copy.isSongMode() && copy.getSongChain() == "ABA" && copy.getCurrent()->song.bars == 4, "song restored");

        fp.resetAllSliceSettings();
        check (fp.getSliceSettings (0).isDefault(), "reset all slice settings");

        fp.setPlayHead (nullptr);
        loop3.deleteFile();
    }

    std::cout << "State" << std::endl;
    {
        juce::MemoryBlock state;
        proc.getStateInformation (state);
        std::cout << "        state size: " << state.getSize() << " bytes" << std::endl;

        loop.moveFileTo (loop.withFileExtension ("moved.wav"));   // the embedded audio must be used

        SlagalicaProcessor copy;
        copy.setStateInformation (state.getData(), (int) state.getSize());
        const auto a = proc.getCurrent();
        const auto b = copy.getCurrent();

        check (b->sample != nullptr && b->sample->getNumSamples() == a->sample->getNumSamples(), "sample restored from project");
        check (b->sliceStarts == a->sliceStarts, "slices restored");
        check (b->pattern.notes.size() == a->pattern.notes.size() && b->pattern.bars == a->pattern.bars, "pattern restored");
        check ((int) copy.apvts.getRawParameterValue ("pitchRange")->load() == 7, "parameters restored");
        check (copy.isSlotFilled (0) && ! copy.isSlotFilled (1), "memory slots restored");
        loop.withFileExtension ("moved.wav").deleteFile();
    }

    std::cout << "Time stretch" << std::endl;
    {
        check (TimeStretch::autoBars (2.0, 120.0) == 1 && TimeStretch::autoBars (7.5, 120.0) == 4 && TimeStretch::autoBars (2.0, 60.0) == 1,
               "Auto picks the nearest number of bars");
        check (std::abs (TimeStretch::targetSeconds (1, 100.0) - 2.4) < 1.0e-9, "1 bar at 100 BPM is 2.4 s");

        std::vector<int> hits2;
        const auto loop2 = writeTestLoop (hits2);
        FakePlayHead head;

        SlagalicaProcessor sp;
        sp.setPlayConfigDetails (0, 2, 44100.0, 512);
        sp.prepareToPlay (44100.0, 512);
        sp.setPlayHead (&head);
        renderSeconds (sp, 0.05);   // reads 100 BPM from the host

        juce::String err;
        sp.loadFile (loop2, err);
        setParam (sp, "chopMode", SlagalicaProcessor::chopTransient);
        sp.rechop();
        setParam (sp, "stretchBars", 1);   // 1 bar
        setParam (sp, "stretchMode", TimeStretch::beats);
        check (waitForStretch (sp), "Beats stretch finishes");

        auto sample = sp.getCurrent()->sample;
        const int expected = (int) std::llround (2.4 * 44100.0);
        check (std::abs (sample->getNumSamples() - expected) < 50,
               "Beats: 2.0 s loop -> 1 bar at 100 BPM = 2.4 s (" + juce::String (sample->getLengthSeconds(), 3) + " s)");
        check (sample->original != nullptr && sample->original->getNumSamples() == 88200, "original audio is kept");

        {
            // The hits must land where the tempo says, and their attacks stay sharp.
            const auto found = Slicer::transients (sample->buffer, sample->sampleRate, 0.5f, 64);
            int matched = 0;
            for (auto h : hits2)
                for (auto f : found)
                    if (std::abs (f - h * 1.2) < 0.008 * 44100)
                    {
                        ++matched;
                        break;
                    }
            check (matched == (int) hits2.size(), "Beats: every hit moved to its new time within 8 ms (" + juce::String (matched) + "/8)");

            float origPeak = 0.0f, newPeak = 0.0f;
            for (auto h : hits2)
            {
                origPeak += sample->original->getMagnitude (0, h, 200);
                newPeak += sample->buffer.getMagnitude (0, (int) std::llround (h * 1.2), 200);
            }
            check (newPeak > origPeak * 0.9f, "Beats: attacks keep their level");

            const auto& starts = sp.getCurrent()->sliceStarts;
            check (starts.size() == hits2.size() && std::abs (starts[3] - hits2[3] * 1.2) < 0.008 * 44100, "slices follow the stretched audio");
        }

        // The host tempo changes: the sample follows.
        head.bpm = 120.0;
        renderSeconds (sp, 0.05);
        check (waitForStretch (sp), "re-stretch after a tempo change finishes");
        juce::MessageManager::getInstance()->runDispatchLoopUntil (400);
        waitForStretch (sp);
        check (std::abs (sp.getCurrent()->sample->getNumSamples() - 88200) < 50, "tempo 120 BPM: back to 2.0 s");

        setParam (sp, "stretchBars", 2);   // 2 bars at 120 = 4 s
        check (waitForStretch (sp) && std::abs (sp.getCurrent()->sample->getNumSamples() - 176400) < 50, "2 bars at 120 BPM = 4.0 s");

        // State keeps the original audio and the stretch settings.
        {
            juce::MemoryBlock state;
            sp.getStateInformation (state);

            SlagalicaProcessor copy;
            FakePlayHead head120;
            head120.bpm = 120.0;
            copy.setPlayConfigDetails (0, 2, 44100.0, 512);
            copy.prepareToPlay (44100.0, 512);
            copy.setPlayHead (&head120);
            renderSeconds (copy, 0.05);
            copy.setStateInformation (state.getData(), (int) state.getSize());
            check (waitForStretch (copy), "restored project stretches again");
            const auto a = sp.getCurrent();
            const auto b = copy.getCurrent();
            check (b->sample->getNumSamples() == a->sample->getNumSamples() && b->sample->original != nullptr
                       && b->sample->original->getNumSamples() == 88200,
                   "stretched sample restored from the original audio");
            bool slicesClose = a->sliceStarts.size() == b->sliceStarts.size();
            for (size_t i = 0; slicesClose && i < a->sliceStarts.size(); ++i)
                slicesClose = std::abs (a->sliceStarts[i] - b->sliceStarts[i]) <= 2;
            check (slicesClose, "slices restored for the stretched audio");
            copy.setPlayHead (nullptr);
        }

        setParam (sp, "stretchMode", TimeStretch::off);
        check (waitForStretch (sp) && sp.getCurrent()->sample->getNumSamples() == 88200 && sp.getCurrent()->sample->original == nullptr,
               "Off brings back the original sample");
        check (std::abs (sp.getCurrent()->sliceStarts[3] - hits2[3]) < 0.008 * 44100, "slices go back too");

        // Melodic: Tonal keeps the pitch, Re-Pitch changes it.
        head.bpm = 100.0;
        renderSeconds (sp, 0.05);
        setParam (sp, "stretchBars", 1);
        setParam (sp, "stretchMode", TimeStretch::tonal);
        waitForStretch (sp);
        const auto sine = writeSine (440.0);
        sp.loadFile (sine, err);
        check (waitForStretch (sp), "Tonal stretch finishes");
        {
            auto s = sp.getCurrent()->sample;
            const double f = estimateFrequency (s->buffer, s->sampleRate);
            check (std::abs (s->getNumSamples() - expected) < 50, "Tonal: length 2.4 s (" + juce::String (s->getLengthSeconds(), 3) + " s)");
            check (std::abs (f - 440.0) < 4.0, "Tonal: pitch stays 440 Hz (" + juce::String (f, 1) + " Hz)");

            const auto* d = s->buffer.getReadPointer (0);
            float lo = 1.0f, hi = 0.0f;
            for (int i = s->getNumSamples() / 4; i < s->getNumSamples() * 3 / 4; i += 512)
            {
                float m = 0.0f;
                for (int k = 0; k < 512; ++k)
                    m = juce::jmax (m, std::abs (d[i + k]));
                lo = juce::jmin (lo, m);
                hi = juce::jmax (hi, m);
            }
            check (lo > hi * 0.8f, "Tonal: steady level, no warble (" + juce::String (lo, 3) + " / " + juce::String (hi, 3) + ")");
        }

        setParam (sp, "stretchMode", TimeStretch::repitch);
        check (waitForStretch (sp), "Re-Pitch finishes");
        {
            auto s = sp.getCurrent()->sample;
            const double f = estimateFrequency (s->buffer, s->sampleRate);
            check (std::abs (s->getNumSamples() - expected) < 50 && std::abs (f - 440.0 / 1.2) < 3.0,
                   "Re-Pitch: slower and lower (" + juce::String (f, 1) + " Hz)");
        }

        sp.setPlayHead (nullptr);
        sine.deleteFile();
        loop2.deleteFile();
    }

    if (argc > 1)
    {
        std::cout << "Screenshot" << std::endl;
        setParam (proc, "reverse", 20.0f);
        setParam (proc, "probability", 25.0f);
        setParam (proc, "stutter", 12.0f);
        setParam (proc, "offset", 12.0f);
        setParam (proc, "scale", 2.0f);
        setParam (proc, "ratchet", 15.0f);
        proc.randomize();
        SliceSettings look;
        look.reverse = true;
        look.pitch = -5;
        proc.setSliceSettings (2, look);
        proc.setPreviewing (true);
        renderSeconds (proc, 0.7);

        std::unique_ptr<juce::AudioProcessorEditor> editor (proc.createEditor());
        editor->setSize (MainView::designWidth, MainView::designHeight);
        editor->setVisible (true);

        auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
        const juce::File out { juce::String (argv[1]) };
        out.deleteFile();
        juce::FileOutputStream stream (out);
        juce::PNGImageFormat png;
        check (png.writeImageToStream (image, stream), "screenshot written to " + out.getFullPathName());
        editor.reset();
        proc.setPreviewing (false);

        if (argc > 3)
        {
            SlagalicaLookAndFeel lnf;
            SliceEditor sliceEditor (proc, 2);
            sliceEditor.setLookAndFeel (&lnf);
            sliceEditor.sendLookAndFeelChange();
            juce::Image img (juce::Image::ARGB, sliceEditor.getWidth(), sliceEditor.getHeight(), true);
            {
                juce::Graphics g (img);
                g.fillAll (Colours::display);
                sliceEditor.paintEntireComponent (g, true);
            }
            const juce::File out3 { juce::String (argv[3]) };
            out3.deleteFile();
            juce::FileOutputStream stream3 (out3);
            check (png.writeImageToStream (img, stream3), "slice editor screenshot written");
            sliceEditor.setLookAndFeel (nullptr);
        }

        if (argc > 2)
        {
            // Zoomed piano roll with the mouse over a note, to see the resize arrows.
            SlagalicaLookAndFeel lnf;
            juce::Viewport viewport;
            PianoRoll roll (proc);
            viewport.setLookAndFeel (&lnf);
            viewport.setViewedComponent (&roll, false);
            viewport.setScrollBarsShown (true, true);
            roll.setViewport (&viewport);
            viewport.setSize (1100, 360);
            roll.updateLayout();
            roll.refresh();
            roll.zoomAround (3.0f, 1.6f, { 100.0f, 30.0f });

            const auto& n = proc.getCurrent()->pattern.notes.front();
            auto source = juce::Desktop::getInstance().getMainMouseSource();
            const float len = (float) proc.getCurrent()->pattern.lengthBeats();
            const float x = PianoRoll::keyWidth + (float) (n.startBeat + n.lengthBeats) / len * (float) (roll.getWidth() - PianoRoll::keyWidth) - 2.0f;
            const int rows = proc.getCurrent()->numSlices();
            const float rh = (float) (roll.getHeight() - PianoRoll::headerHeight) / (float) rows;
            const float y = PianoRoll::headerHeight + (rows - 1 - n.slice + 0.5f) * rh;
            viewport.setViewPosition (juce::jmax (0, (int) x - 400), juce::jmax (0, (int) y - 150));
            const auto now = juce::Time::getCurrentTime();
            roll.mouseMove (juce::MouseEvent (source, { x, y }, {}, 0, 0, 0, 0, 0, &roll, &roll, now, { x, y }, now, 0, false));

            auto image = viewport.createComponentSnapshot (viewport.getLocalBounds(), true, 1.0f);
            const juce::File out2 { juce::String (argv[2]) };
            out2.deleteFile();
            juce::FileOutputStream stream2 (out2);
            check (png.writeImageToStream (image, stream2), "zoomed piano roll screenshot written");
            viewport.setViewedComponent (nullptr, false);
            viewport.setLookAndFeel (nullptr);
        }
    }

    std::cout << (failures == 0 ? "ALL TESTS PASSED" : juce::String (failures) + " TEST(S) FAILED") << std::endl;
    return failures == 0 ? 0 : 1;
}
