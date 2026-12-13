// Small end-to-end checks for Slagalica: chopping, pattern generation,
// MIDI export, audio output, state save/load and an editor screenshot.

#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <iostream>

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

    std::cout << "MIDI export" << std::endl;
    {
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
        check (bends == noteOns + 1, "a pitch bend before every note, plus a reset");
    }

    std::cout << "Audio" << std::endl;
    {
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
    }

    std::cout << (failures == 0 ? "ALL TESTS PASSED" : juce::String (failures) + " TEST(S) FAILED") << std::endl;
    return failures == 0 ? 0 : 1;
}
