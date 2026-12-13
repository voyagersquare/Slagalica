#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace Colours
{
    const juce::Colour background   { 0xff1b222b };
    const juce::Colour backgroundHi { 0xff2b3744 };
    const juce::Colour panel        { 0xff222c38 };
    const juce::Colour panelBorder  { 0xff3c4c5e };
    const juce::Colour tab          { 0xff1f7fd0 };
    const juce::Colour accent       { 0xff2ec5ff };
    const juce::Colour accentDark   { 0xff1a6f99 };
    const juce::Colour orange       { 0xffff9f43 };
    const juce::Colour text         { 0xffdfe8f1 };
    const juce::Colour textDim      { 0xff8a9bb0 };
    const juce::Colour display      { 0xff0e1319 };
}

class SlagalicaLookAndFeel : public juce::LookAndFeel_V4
{
public:
    SlagalicaLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos,
                           float startAngle, float endAngle, juce::Slider&) override;

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour& backgroundColour,
                               bool isMouseOver, bool isButtonDown) override;

    void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH, juce::ComboBox&) override;

    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getLabelFont (juce::Label&) override;

    // Draws a panel with a blue title tab, as used for the sections of the editor.
    static void drawPanel (juce::Graphics&, juce::Rectangle<int> area, const juce::String& title);
};
