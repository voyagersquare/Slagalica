#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

// The pattern editor. One row per slice, one column per grid step.
// Click an empty cell to add a note, click a note to delete it, drag a note
// to move it, mouse wheel over a note changes its pitch, right-click resets pitch.
// Click a step in the header (or Ctrl+click in the grid) to lock that step.
class PianoRoll : public juce::Component
{
public:
    static constexpr int keyWidth = 74;
    static constexpr int headerHeight = 18;

    explicit PianoRoll (SlagalicaProcessor& p);

    void refresh();
    void updatePlayhead();
    int getIdealHeight (int visibleHeight) const;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    int numRows() const;
    float rowHeight() const;
    float beatToX (double beat) const;
    double xToBeat (float x) const;
    int yToSlice (float y) const;
    float sliceToY (int slice) const;
    juce::Rectangle<float> noteBounds (const PatternNote& n) const;
    int noteAt (juce::Point<float> p) const;

    SlagalicaProcessor& processor;
    std::shared_ptr<const Snapshot> snap;

    Pattern editPattern;
    int dragNote = -1;
    double dragOffsetBeats = 0.0;
    bool dragMoved = false;
    bool addedNote = false;
    double lastBeat = -1.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PianoRoll)
};
