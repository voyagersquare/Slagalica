// Small end-to-end checks for Slagalica: chopping, pattern generation,
// MIDI export, audio output, state save/load and an editor screenshot.

#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "UI/PianoRoll.h"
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
        bool groupsOk = true;
        for (int st = 0; st < p.numSteps(); ++st)
        {
            int count = 0;
            for (auto& n : p.notes) if (p.stepOf (n) == st) { ++count; groupsOk &= n.fixedLength && n.lengthBeats < 0.25; }
            groupsOk &= count >= 2 && count <= 4;
        }
        check (groupsOk, "ratchet 100% turns every step into a 2-4 hit roll");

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

    if (argc > 1)
    {
        std::cout << "Screenshot" << std::endl;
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
