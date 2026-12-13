#include "SlagalicaLookAndFeel.h"

SlagalicaLookAndFeel::SlagalicaLookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, Colours::background);
    setColour (juce::Label::textColourId, Colours::text);

    setColour (juce::Slider::textBoxTextColourId, Colours::text);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::rotarySliderFillColourId, Colours::accent);

    setColour (juce::TextButton::buttonColourId, Colours::backgroundHi);
    setColour (juce::TextButton::buttonOnColourId, Colours::accentDark);
    setColour (juce::TextButton::textColourOffId, Colours::text);
    setColour (juce::TextButton::textColourOnId, juce::Colours::white);

    setColour (juce::ComboBox::backgroundColourId, Colours::display);
    setColour (juce::ComboBox::textColourId, Colours::text);
    setColour (juce::ComboBox::outlineColourId, Colours::panelBorder);
    setColour (juce::ComboBox::arrowColourId, Colours::accent);

    setColour (juce::PopupMenu::backgroundColourId, Colours::panel);
    setColour (juce::PopupMenu::textColourId, Colours::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, Colours::accentDark);

    setColour (juce::ScrollBar::thumbColourId, Colours::accentDark);
    setColour (juce::TooltipWindow::backgroundColourId, Colours::panel);
    setColour (juce::TooltipWindow::textColourId, Colours::text);
    setColour (juce::TooltipWindow::outlineColourId, Colours::panelBorder);
}

void SlagalicaLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                                             float startAngle, float endAngle, juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (3.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float angle = startAngle + sliderPos * (endAngle - startAngle);

    // Value arc.
    const float arcRadius = radius - 2.0f;
    juce::Path track;
    track.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, endAngle, true);
    g.setColour (Colours::display);
    g.strokePath (track, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path value;
    value.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, angle, true);
    g.setColour (slider.isEnabled() ? slider.findColour (juce::Slider::rotarySliderFillColourId) : Colours::textDim);
    g.strokePath (value, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Metal knob body.
    const float knobRadius = radius - 7.0f;
    const auto knob = juce::Rectangle<float> (knobRadius * 2.0f, knobRadius * 2.0f).withCentre (centre);

    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillEllipse (knob.translated (0.0f, 2.0f));

    juce::ColourGradient body (juce::Colour (0xff5d6b7a), knob.getX(), knob.getY(),
                               juce::Colour (0xff151b22), knob.getRight(), knob.getBottom(), false);
    g.setGradientFill (body);
    g.fillEllipse (knob);

    const auto cap = knob.reduced (knobRadius * 0.18f);
    juce::ColourGradient capFill (juce::Colour (0xff3a4654), cap.getCentreX(), cap.getY(),
                                  juce::Colour (0xff1c232c), cap.getCentreX(), cap.getBottom(), false);
    g.setGradientFill (capFill);
    g.fillEllipse (cap);

    g.setColour (juce::Colours::white.withAlpha (0.12f));
    g.drawEllipse (knob, 1.0f);

    // Pointer.
    juce::Path pointer;
    const float pointerLength = knobRadius * 0.75f;
    pointer.addRoundedRectangle (-1.5f, -knobRadius + 2.0f, 3.0f, pointerLength, 1.5f);
    g.setColour (juce::Colours::white);
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centre.x, centre.y));
}

void SlagalicaLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour& backgroundColour,
                                                 bool isMouseOver, bool isButtonDown)
{
    auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = button.getToggleState();

    auto base = on ? button.findColour (juce::TextButton::buttonOnColourId) : backgroundColour;
    if (isButtonDown)      base = base.darker (0.25f);
    else if (isMouseOver)  base = base.brighter (0.12f);

    juce::ColourGradient fill (base.brighter (0.15f), 0.0f, bounds.getY(), base.darker (0.25f), 0.0f, bounds.getBottom(), false);
    g.setGradientFill (fill);
    g.fillRoundedRectangle (bounds, 4.0f);

    g.setColour (on ? Colours::accent : Colours::panelBorder.brighter (0.1f));
    g.drawRoundedRectangle (bounds, 4.0f, on ? 1.5f : 1.0f);
}

void SlagalicaLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool,
                                         int, int, int, int, juce::ComboBox& box)
{
    const auto bounds = juce::Rectangle<int> (0, 0, width, height).toFloat().reduced (0.5f);
    g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle (bounds, 3.0f);
    g.setColour (box.findColour (juce::ComboBox::outlineColourId));
    g.drawRoundedRectangle (bounds, 3.0f, 1.0f);

    juce::Path arrow;
    const float ax = (float) width - 12.0f, ay = (float) height * 0.5f;
    arrow.addTriangle (ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
    g.setColour (box.findColour (juce::ComboBox::arrowColourId));
    g.fillPath (arrow);
}

juce::Font SlagalicaLookAndFeel::getTextButtonFont (juce::TextButton&, int buttonHeight)
{
    return juce::Font (juce::FontOptions (juce::jmin (14.0f, (float) buttonHeight * 0.55f), juce::Font::bold));
}

juce::Font SlagalicaLookAndFeel::getComboBoxFont (juce::ComboBox&)
{
    return juce::Font (juce::FontOptions (13.0f, juce::Font::bold));
}

juce::Font SlagalicaLookAndFeel::getLabelFont (juce::Label& label)
{
    return label.getFont();
}

void SlagalicaLookAndFeel::drawPanel (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& title)
{
    const auto r = area.toFloat();
    juce::ColourGradient fill (Colours::panel.brighter (0.06f), 0.0f, r.getY(), Colours::panel.darker (0.15f), 0.0f, r.getBottom(), false);
    g.setGradientFill (fill);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (Colours::panelBorder);
    g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);

    if (title.isNotEmpty())
    {
        const juce::Font font (juce::FontOptions (13.0f, juce::Font::bold));
        const int w = juce::GlyphArrangement::getStringWidthInt (font, title) + 20;
        auto tab = juce::Rectangle<float> (r.getX(), r.getY(), (float) w, 20.0f);

        juce::Path p;
        p.addRoundedRectangle (tab.getX(), tab.getY(), tab.getWidth(), tab.getHeight(), 6.0f, 6.0f, true, false, false, true);
        g.setColour (Colours::tab);
        g.fillPath (p);

        g.setColour (juce::Colours::white);
        g.setFont (font);
        g.drawText (title, tab, juce::Justification::centred);
    }
}
