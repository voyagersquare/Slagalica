#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

// Sound settings of one slice, shown in a call-out from the waveform (right-click on a slice).
class SliceEditor : public juce::Component
{
public:
    SliceEditor (SlagalicaProcessor& p, int sliceIndex);

    void paint (juce::Graphics&) override;
    void resized() override;

    static void show (SlagalicaProcessor& p, int sliceIndex, juce::Component& from, juce::Rectangle<int> areaInFrom);

private:
    struct Knob
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        juce::Label label;
    };

    void setupKnob (Knob& k, const juce::String& text, double min, double max, double interval, double skewMid,
                    std::function<juce::String (double)> toText);
    void loadValues();
    void store();

    SlagalicaProcessor& processor;
    const int slice;
    Knob gain, pitch, attack, decay, sustain, release;
    juce::TextButton reverseButton, playButton, resetButton;
    bool loading = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SliceEditor)
};
