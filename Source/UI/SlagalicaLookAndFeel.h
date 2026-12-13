#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// Cyberpunk palette: near-black surfaces, neon cyan / magenta / yellow light.
namespace Colours
{
    const juce::Colour background   { 0xff06070d };
    const juce::Colour backgroundHi { 0xff0f1224 };
    const juce::Colour panel        { 0xff0a0c18 };
    const juce::Colour panelBorder  { 0xff1d2b4a };
    const juce::Colour display      { 0xff04050a };

    const juce::Colour cyan         { 0xff00f0ff };
    const juce::Colour magenta      { 0xffff2bd6 };
    const juce::Colour yellow       { 0xfff8ef00 };
    const juce::Colour violet       { 0xff8a5cff };

    const juce::Colour text         { 0xffd8f7ff };
    const juce::Colour textDim      { 0xff5f7396 };

    // Roles
    const juce::Colour accent       = cyan;
    const juce::Colour accentDark   { 0xff00606a };
    const juce::Colour tab          = yellow;
    const juce::Colour orange       = magenta;   // pitched notes, locks, dragged marker
}

class SlagalicaLookAndFeel : public juce::LookAndFeel_V4
{
public:
    SlagalicaLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos,
                           float startAngle, float endAngle, juce::Slider&) override;

    void drawLinearSlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos,
                           float minSliderPos, float maxSliderPos, juce::Slider::SliderStyle, juce::Slider&) override;

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour& backgroundColour,
                               bool isMouseOver, bool isButtonDown) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool isMouseOver, bool isButtonDown) override;

    void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;

    void drawPopupMenuBackground (juce::Graphics&, int width, int height) override;
    void drawTooltip (juce::Graphics&, const juce::String& text, int width, int height) override;
    void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int x, int y, int width, int height, bool isScrollbarVertical,
                        int thumbStartPosition, int thumbSize, bool isMouseOver, bool isMouseDown) override;

    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
    juce::Font getLabelFont (juce::Label&) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;

    //==============================================================================
    // Shared drawing helpers.

    // A "tech" font: monospaced, for values and readouts.
    static juce::Font monoFont (float height, bool bold = false);
    static juce::Font titleFont (float height);

    // Rectangle with the top-left and bottom-right corners cut off.
    static juce::Path chamfered (juce::Rectangle<float> r, float cut);

    // Strokes a path with a soft neon glow around it.
    static void strokeGlow (juce::Graphics&, const juce::Path&, juce::Colour, float thickness, float glow = 1.0f);

    // Text with a soft glow behind it.
    static void drawGlowText (juce::Graphics&, const juce::String&, juce::Rectangle<float>, juce::Justification,
                              const juce::Font&, juce::Colour);

    // Panel with a neon border and a slanted yellow title tag.
    static void drawPanel (juce::Graphics&, juce::Rectangle<int> area, const juce::String& title,
                           juce::Colour neon = Colours::cyan);

    // Dark background with a faint grid.
    static void drawBackdrop (juce::Graphics&, juce::Rectangle<int> area);
};
