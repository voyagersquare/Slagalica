#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

// Drag this box onto a MIDI track in the DAW to drop the current pattern there.
class DragMidiButton : public juce::Component,
                       public juce::SettableTooltipClient
{
public:
    explicit DragMidiButton (SlagalicaProcessor& p);

    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override  { repaint(); }
    void mouseExit (const juce::MouseEvent&) override   { repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    SlagalicaProcessor& processor;
    bool dragging = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DragMidiButton)
};
