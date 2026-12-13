#include "SlagalicaLookAndFeel.h"

SlagalicaLookAndFeel::SlagalicaLookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, Colours::background);
    setColour (juce::Label::textColourId, Colours::text);

    setColour (juce::Slider::textBoxTextColourId, Colours::cyan);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxHighlightColourId, Colours::magenta.withAlpha (0.4f));
    setColour (juce::Slider::rotarySliderFillColourId, Colours::cyan);
    setColour (juce::Slider::trackColourId, Colours::magenta);
    setColour (juce::Slider::backgroundColourId, Colours::display);

    setColour (juce::TextButton::buttonColourId, Colours::panel);
    setColour (juce::TextButton::buttonOnColourId, Colours::cyan);
    setColour (juce::TextButton::textColourOffId, Colours::cyan);
    setColour (juce::TextButton::textColourOnId, Colours::background);

    setColour (juce::ComboBox::backgroundColourId, Colours::display);
    setColour (juce::ComboBox::textColourId, Colours::cyan);
    setColour (juce::ComboBox::outlineColourId, Colours::cyan);
    setColour (juce::ComboBox::arrowColourId, Colours::magenta);

    setColour (juce::PopupMenu::backgroundColourId, Colours::panel);
    setColour (juce::PopupMenu::textColourId, Colours::text);
    setColour (juce::PopupMenu::headerTextColourId, Colours::yellow);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, Colours::magenta.withAlpha (0.35f));
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);

    setColour (juce::ScrollBar::thumbColourId, Colours::cyan);
    setColour (juce::TooltipWindow::backgroundColourId, Colours::panel);
    setColour (juce::TooltipWindow::textColourId, Colours::text);
    setColour (juce::TooltipWindow::outlineColourId, Colours::cyan);

    setColour (juce::AlertWindow::backgroundColourId, Colours::panel);
    setColour (juce::AlertWindow::textColourId, Colours::text);
    setColour (juce::AlertWindow::outlineColourId, Colours::cyan);
}

//==============================================================================
juce::Font SlagalicaLookAndFeel::monoFont (float height, bool bold)
{
    return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), height,
                                          bold ? juce::Font::bold : juce::Font::plain));
}

juce::Font SlagalicaLookAndFeel::titleFont (float height)
{
    return juce::Font (juce::FontOptions (height, juce::Font::bold).withKerningFactor (0.18f));
}

juce::Path SlagalicaLookAndFeel::chamfered (juce::Rectangle<float> r, float cut)
{
    cut = juce::jmin (cut, r.getWidth() * 0.5f, r.getHeight() * 0.5f);

    juce::Path p;
    p.startNewSubPath (r.getX() + cut, r.getY());
    p.lineTo (r.getRight(), r.getY());
    p.lineTo (r.getRight(), r.getBottom() - cut);
    p.lineTo (r.getRight() - cut, r.getBottom());
    p.lineTo (r.getX(), r.getBottom());
    p.lineTo (r.getX(), r.getY() + cut);
    p.closeSubPath();
    return p;
}

void SlagalicaLookAndFeel::strokeGlow (juce::Graphics& g, const juce::Path& path, juce::Colour colour,
                                       float thickness, float glow)
{
    if (glow > 0.0f)
    {
        const float widths[] = { 9.0f, 5.5f, 3.0f };
        const float alphas[] = { 0.06f, 0.12f, 0.22f };

        for (int i = 0; i < 3; ++i)
        {
            g.setColour (colour.withMultipliedAlpha (alphas[i] * glow));
            g.strokePath (path, juce::PathStrokeType (thickness + widths[i], juce::PathStrokeType::curved,
                                                      juce::PathStrokeType::rounded));
        }
    }

    g.setColour (colour);
    g.strokePath (path, juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void SlagalicaLookAndFeel::drawGlowText (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area,
                                         juce::Justification just, const juce::Font& font, juce::Colour colour)
{
    g.setFont (font);

    const float offsets[][2] = { { -1.5f, 0.0f }, { 1.5f, 0.0f }, { 0.0f, -1.5f }, { 0.0f, 1.5f } };
    g.setColour (colour.withMultipliedAlpha (0.22f));
    for (auto& o : offsets)
        g.drawText (text, area.translated (o[0], o[1]), just, false);

    g.setColour (colour);
    g.drawText (text, area, just, false);
}

void SlagalicaLookAndFeel::drawBackdrop (juce::Graphics& g, juce::Rectangle<int> area)
{
    const auto r = area.toFloat();

    juce::ColourGradient bg (Colours::backgroundHi, r.getCentreX(), r.getY(),
                             Colours::background, r.getCentreX(), r.getBottom(), false);
    g.setGradientFill (bg);
    g.fillRect (r);

    // Faint neon grid.
    g.setColour (Colours::cyan.withAlpha (0.035f));
    for (float x = r.getX(); x < r.getRight(); x += 32.0f)
        g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
    for (float y = r.getY(); y < r.getBottom(); y += 32.0f)
        g.drawHorizontalLine ((int) y, r.getX(), r.getRight());

    // Coloured haze in the corners.
    juce::ColourGradient hazeM (Colours::magenta.withAlpha (0.10f), r.getRight(), r.getBottom(),
                                Colours::magenta.withAlpha (0.0f), r.getRight() - r.getWidth() * 0.45f, r.getBottom() - r.getHeight() * 0.6f, true);
    g.setGradientFill (hazeM);
    g.fillRect (r);

    juce::ColourGradient hazeC (Colours::cyan.withAlpha (0.08f), r.getX(), r.getY(),
                                Colours::cyan.withAlpha (0.0f), r.getX() + r.getWidth() * 0.4f, r.getY() + r.getHeight() * 0.5f, true);
    g.setGradientFill (hazeC);
    g.fillRect (r);
}

void SlagalicaLookAndFeel::drawPanel (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& title,
                                      juce::Colour neon)
{
    const auto r = area.toFloat().reduced (1.5f);
    const auto shape = chamfered (r, 14.0f);

    juce::ColourGradient fill (Colours::panel.withAlpha (0.92f), 0.0f, r.getY(),
                               Colours::background.withAlpha (0.95f), 0.0f, r.getBottom(), false);
    g.setGradientFill (fill);
    g.fillPath (shape);

    strokeGlow (g, shape, neon.withAlpha (0.75f), 1.0f, 0.8f);

    // Small corner accents.
    g.setColour (Colours::magenta);
    g.fillRect (juce::Rectangle<float> (r.getRight() - 28.0f, r.getY() - 1.0f, 26.0f, 3.0f));
    g.fillRect (juce::Rectangle<float> (r.getX() + 2.0f, r.getBottom() - 2.0f, 26.0f, 3.0f));

    if (title.isNotEmpty())
    {
        const auto font = titleFont (12.5f);
        const float w = (float) juce::GlyphArrangement::getStringWidthInt (font, title) + 34.0f;
        const float h = 18.0f;
        const float x = r.getX() + 18.0f, y = r.getY() - 1.0f;

        juce::Path tag;
        tag.startNewSubPath (x, y);
        tag.lineTo (x + w, y);
        tag.lineTo (x + w - 10.0f, y + h);
        tag.lineTo (x + 10.0f, y + h);
        tag.closeSubPath();

        g.setColour (Colours::tab.withAlpha (0.25f));
        g.strokePath (tag, juce::PathStrokeType (5.0f));
        g.setColour (Colours::tab);
        g.fillPath (tag);

        g.setColour (Colours::background);
        g.setFont (font);
        g.drawText (title, juce::Rectangle<float> (x, y, w, h), juce::Justification::centred);
    }
}

//==============================================================================
void SlagalicaLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                                             float startAngle, float endAngle, juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (5.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float angle = startAngle + sliderPos * (endAngle - startAngle);
    const auto neon = slider.isEnabled() ? slider.findColour (juce::Slider::rotarySliderFillColourId) : Colours::textDim;

    // Tick marks.
    for (int i = 0; i <= 10; ++i)
    {
        const float a = startAngle + (endAngle - startAngle) * (float) i / 10.0f;
        const float r0 = radius + 1.0f, r1 = radius + 3.5f;
        const bool lit = (float) i / 10.0f <= sliderPos + 1.0e-4f && slider.isEnabled();
        g.setColour (lit ? neon.withAlpha (0.8f) : Colours::panelBorder);
        g.drawLine (centre.x + r0 * std::sin (a), centre.y - r0 * std::cos (a),
                    centre.x + r1 * std::sin (a), centre.y - r1 * std::cos (a), 1.2f);
    }

    // Track and glowing value arc.
    const float arcRadius = radius - 3.0f;
    juce::Path track;
    track.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, endAngle, true);
    g.setColour (Colours::panelBorder.withAlpha (0.8f));
    g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::butt));

    if (sliderPos > 0.001f)
    {
        juce::Path value;
        value.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, angle, true);
        strokeGlow (g, value, neon, 3.0f, slider.isEnabled() ? 1.0f : 0.0f);
    }

    // Dark body with a thin rim light.
    const float knobRadius = radius - 9.0f;
    const auto knob = juce::Rectangle<float> (knobRadius * 2.0f, knobRadius * 2.0f).withCentre (centre);

    juce::ColourGradient body (juce::Colour (0xff1a1f36), knob.getX(), knob.getY(),
                               juce::Colour (0xff05060c), knob.getRight(), knob.getBottom(), false);
    g.setGradientFill (body);
    g.fillEllipse (knob);
    g.setColour (neon.withAlpha (0.35f));
    g.drawEllipse (knob, 1.0f);

    // Reflection.
    juce::ColourGradient shine (juce::Colours::white.withAlpha (0.10f), knob.getCentreX(), knob.getY(),
                                juce::Colours::transparentWhite, knob.getCentreX(), knob.getCentreY(), false);
    g.setGradientFill (shine);
    g.fillEllipse (knob.reduced (2.0f));

    // Neon pointer.
    juce::Path pointer;
    pointer.startNewSubPath (0.0f, -knobRadius + 3.0f);
    pointer.lineTo (0.0f, -knobRadius * 0.35f);
    pointer.applyTransform (juce::AffineTransform::rotation (angle).translated (centre.x, centre.y));
    const auto pointerColour = neon == Colours::magenta ? Colours::cyan : Colours::magenta;
    strokeGlow (g, pointer, slider.isEnabled() ? pointerColour : Colours::textDim, 2.0f, 0.8f);
}

void SlagalicaLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                                             float minSliderPos, float maxSliderPos, juce::Slider::SliderStyle style,
                                             juce::Slider& slider)
{
    if (style != juce::Slider::LinearBar)
    {
        LookAndFeel_V4::drawLinearSlider (g, x, y, width, height, sliderPos, minSliderPos, maxSliderPos, style, slider);
        return;
    }

    const auto r = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (0.5f);
    const auto shape = chamfered (r, 6.0f);

    g.setColour (Colours::display);
    g.fillPath (shape);

    g.saveState();
    g.reduceClipRegion (shape);
    const auto filled = r.withRight (sliderPos);
    juce::ColourGradient fill (Colours::magenta.withAlpha (0.25f), filled.getX(), 0.0f,
                               Colours::magenta.withAlpha (0.65f), filled.getRight(), 0.0f, false);
    g.setGradientFill (fill);
    g.fillRect (filled);
    g.setColour (Colours::magenta);
    g.fillRect (juce::Rectangle<float> (sliderPos - 2.0f, r.getY(), 2.0f, r.getHeight()));
    g.restoreState();

    strokeGlow (g, shape, Colours::magenta.withAlpha (0.8f), 1.0f, 0.6f);
}

void SlagalicaLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour& backgroundColour,
                                                 bool isMouseOver, bool isButtonDown)
{
    const auto r = button.getLocalBounds().toFloat().reduced (2.5f);
    const auto shape = chamfered (r, juce::jmin (8.0f, r.getHeight() * 0.3f));
    const bool on = button.getToggleState();
    const bool enabled = button.isEnabled();

    // The background colour picks the neon colour of the button.
    juce::Colour neon = backgroundColour == Colours::panel ? Colours::cyan : backgroundColour;
    if (! enabled)
        neon = Colours::textDim;

    if (on)
    {
        juce::ColourGradient fill (neon.brighter (0.2f), 0.0f, r.getY(), neon.darker (0.3f), 0.0f, r.getBottom(), false);
        g.setGradientFill (fill);
        g.fillPath (shape);
        strokeGlow (g, shape, neon, 1.2f, isMouseOver ? 1.4f : 1.0f);
        return;
    }

    juce::ColourGradient fill (neon.withAlpha (isButtonDown ? 0.35f : isMouseOver ? 0.18f : 0.08f), 0.0f, r.getY(),
                               Colours::display.withAlpha (0.9f), 0.0f, r.getBottom(), false);
    g.setGradientFill (fill);
    g.fillPath (shape);

    strokeGlow (g, shape, neon.withAlpha (enabled ? 0.9f : 0.4f), 1.1f, enabled ? (isMouseOver ? 1.2f : 0.6f) : 0.0f);
}

void SlagalicaLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& button, bool, bool)
{
    const auto bg = button.findColour (juce::TextButton::buttonColourId);
    juce::Colour neon = bg == Colours::panel ? Colours::cyan : bg;
    if (! button.isEnabled())
        neon = Colours::textDim;

    const auto font = getTextButtonFont (button, button.getHeight());
    const auto area = button.getLocalBounds().toFloat().reduced (4.0f, 2.0f);

    if (button.getToggleState())
    {
        g.setFont (font);
        g.setColour (Colours::background);
        g.drawText (button.getButtonText(), area, juce::Justification::centred, false);
    }
    else if (button.isEnabled())
    {
        drawGlowText (g, button.getButtonText(), area, juce::Justification::centred, font, neon.brighter (0.3f));
    }
    else
    {
        g.setFont (font);
        g.setColour (neon.withAlpha (0.6f));
        g.drawText (button.getButtonText(), area, juce::Justification::centred, false);
    }
}

void SlagalicaLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool,
                                         int, int, int, int, juce::ComboBox& box)
{
    const auto r = juce::Rectangle<int> (0, 0, width, height).toFloat().reduced (1.5f);
    const auto shape = chamfered (r, 6.0f);
    const auto neon = box.isEnabled() ? Colours::cyan : Colours::textDim;

    g.setColour (Colours::display);
    g.fillPath (shape);
    strokeGlow (g, shape, neon.withAlpha (box.isEnabled() ? 0.85f : 0.4f), 1.0f, box.isEnabled() ? 0.5f : 0.0f);

    juce::Path arrow;
    const float ax = (float) width - 13.0f, ay = (float) height * 0.5f;
    arrow.addTriangle (ax - 4.5f, ay - 2.5f, ax + 4.5f, ay - 2.5f, ax, ay + 3.0f);
    g.setColour (box.isEnabled() ? Colours::magenta : Colours::textDim);
    g.fillPath (arrow);
}

void SlagalicaLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (4, 1, box.getWidth() - 22, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
    label.setColour (juce::Label::textColourId, box.isEnabled() ? Colours::cyan : Colours::textDim);
}

void SlagalicaLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int width, int height)
{
    g.fillAll (Colours::panel);
    g.setColour (Colours::cyan.withAlpha (0.7f));
    g.drawRect (0, 0, width, height, 1);
}

void SlagalicaLookAndFeel::drawTooltip (juce::Graphics& g, const juce::String& text, int width, int height)
{
    const auto r = juce::Rectangle<int> (width, height).toFloat();
    g.setColour (Colours::panel);
    g.fillRect (r);
    g.setColour (Colours::cyan);
    g.drawRect (r, 1.0f);
    g.setColour (Colours::magenta);
    g.fillRect (0.0f, 0.0f, 3.0f, (float) height);

    juce::AttributedString s;
    s.setJustification (juce::Justification::centredLeft);
    s.append (text, juce::Font (juce::FontOptions (13.0f)), Colours::text);

    juce::TextLayout tl;
    tl.createLayoutWithBalancedLineLengths (s, (float) width - 16.0f);
    tl.draw (g, r.reduced (10.0f, 4.0f));
}

void SlagalicaLookAndFeel::drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int width, int height,
                                          bool isScrollbarVertical, int thumbStartPosition, int thumbSize,
                                          bool isMouseOver, bool isMouseDown)
{
    g.setColour (Colours::display);
    g.fillRect (x, y, width, height);

    auto thumb = isScrollbarVertical ? juce::Rectangle<int> (x + 2, thumbStartPosition, width - 4, thumbSize)
                                     : juce::Rectangle<int> (thumbStartPosition, y + 2, thumbSize, height - 4);
    g.setColour (Colours::cyan.withAlpha (isMouseDown ? 0.9f : isMouseOver ? 0.7f : 0.45f));
    g.fillRect (thumb);
}

juce::Font SlagalicaLookAndFeel::getTextButtonFont (juce::TextButton&, int buttonHeight)
{
    return titleFont (juce::jmin (14.0f, (float) buttonHeight * 0.5f));
}

juce::Font SlagalicaLookAndFeel::getComboBoxFont (juce::ComboBox&)
{
    return monoFont (14.0f, true);
}

juce::Font SlagalicaLookAndFeel::getPopupMenuFont()
{
    return monoFont (14.0f);
}

juce::Font SlagalicaLookAndFeel::getLabelFont (juce::Label& label)
{
    return label.getFont();
}

juce::Label* SlagalicaLookAndFeel::createSliderTextBox (juce::Slider& slider)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (slider);
    l->setFont (monoFont (13.0f, true));
    const bool isBar = slider.getSliderStyle() == juce::Slider::LinearBar;
    const auto neon = isBar ? juce::Colours::white : slider.findColour (juce::Slider::rotarySliderFillColourId);
    l->setColour (juce::Label::textColourId, slider.isEnabled() ? neon : Colours::textDim);
    l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    return l;
}
