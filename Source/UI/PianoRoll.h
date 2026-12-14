#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

// The pattern editor. One row per slice, one column per grid step.
//  - click an empty cell to add a note (drag right to make it longer)
//  - click a note to delete it, drag it to move it
//  - drag the left / right edge of a note to change its length
//  - wheel = horizontal zoom, Shift+wheel = vertical zoom, Ctrl+wheel over a note = pitch
//  - right-click a note resets its pitch
//  - click a step in the header (or Ctrl+click in the grid) to lock that step
// The key column and the header stay visible while scrolling.
class PianoRoll : public juce::Component
{
public:
    static constexpr int keyWidth = 74;
    static constexpr int headerHeight = 18;

    explicit PianoRoll (SlagalicaProcessor& p);

    void setViewport (juce::Viewport* v) { viewport = v; }
    void refresh();
    void updatePlayhead();
    void updateLayout();   // sizes the component from the viewport and the zoom

    float getZoomX() const { return zoomX; }
    float getZoomY() const { return zoomY; }
    void zoomAround (float factorX, float factorY, juce::Point<float> anchor);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    enum class DragMode { none, move, resizeLeft, resizeRight };

    int numRows() const;
    float rowHeight() const;
    float beatToX (double beat) const;
    double xToBeat (float x) const;
    int yToSlice (float y) const;
    float sliceToY (int slice) const;
    float visibleLeft() const  { return (float) -getX(); }
    float visibleTop() const   { return (float) -getY(); }
    juce::Rectangle<float> noteBounds (const PatternNote& n) const;
    int noteAt (juce::Point<float> p) const;
    int edgeAt (int noteIndex, juce::Point<float> p) const;   // -1 left edge, 1 right edge, 0 body
    void showNoteMenu (int noteIndex);
    void publishEdit (const PatternNote& tracked);

    SlagalicaProcessor& processor;
    juce::Viewport* viewport = nullptr;
    std::shared_ptr<const Snapshot> snap;
    int lastNumRows = -1;

    float zoomX = 1.0f, zoomY = 1.0f;

    Pattern editPattern;
    DragMode dragMode = DragMode::none;
    int dragNote = -1;
    double dragOffsetBeats = 0.0;
    double dragFixedEdge = 0.0;   // the edge that stays put while resizing
    bool dragMoved = false;
    bool addedNote = false;

    int hoverNote = -1;
    int hoverEdge = 0;
    double lastBeat = -1.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PianoRoll)
};
