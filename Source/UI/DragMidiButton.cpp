#include "DragMidiButton.h"
#include "SlagalicaLookAndFeel.h"

DragMidiButton::DragMidiButton (SlagalicaProcessor& p) : processor (p)
{
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    setTooltip ("Povuci pattern na MIDI traku u DAW-u");
}

void DragMidiButton::paint (juce::Graphics& g)
{
    using LF = SlagalicaLookAndFeel;
    auto r = getLocalBounds().toFloat().reduced (3.0f);
    const bool hot = isMouseOver() || dragging;
    const bool enabled = processor.getCurrent()->numSlices() > 0 && ! processor.getCurrent()->pattern.notes.empty();
    const auto neon = enabled ? Colours::magenta : Colours::textDim;
    const auto shape = LF::chamfered (r, 9.0f);

    juce::ColourGradient fill (neon.withAlpha (hot ? 0.40f : 0.18f), r.getX(), r.getY(),
                               Colours::display.withAlpha (0.9f), r.getRight(), r.getBottom(), false);
    g.setGradientFill (fill);
    g.fillPath (shape);

    // Dashed neon outline with glow.
    const float dash[] = { 5.0f, 3.0f };
    juce::Path dashed;
    juce::PathStrokeType (1.4f).createDashedStroke (dashed, shape, dash, 2);
    g.setColour (neon.withAlpha (0.25f));
    g.strokePath (shape, juce::PathStrokeType (hot ? 6.0f : 4.0f));
    g.setColour (neon);
    g.fillPath (dashed);

    // MIDI clip icon.
    auto icon = r.removeFromLeft (r.getHeight()).reduced (8.0f);
    juce::Path frame;
    frame.addRectangle (icon);
    LF::strokeGlow (g, frame, Colours::cyan.withAlpha (enabled ? 1.0f : 0.4f), 1.2f, enabled ? 0.6f : 0.0f);
    const float bw = icon.getWidth() / 4.0f;
    g.setColour (Colours::cyan.withAlpha (enabled ? 1.0f : 0.4f));
    g.fillRect (icon.getX() + bw * 0.5f, icon.getY() + icon.getHeight() * 0.25f, bw, 2.0f);
    g.fillRect (icon.getX() + bw * 1.7f, icon.getY() + icon.getHeight() * 0.55f, bw, 2.0f);
    g.fillRect (icon.getX() + bw * 2.6f, icon.getY() + icon.getHeight() * 0.40f, bw, 2.0f);

    LF::drawGlowText (g, "DRAG MIDI >>", r, juce::Justification::centredLeft, LF::titleFont (14.0f),
                      enabled ? juce::Colours::white : Colours::textDim);
}

void DragMidiButton::mouseDown (const juce::MouseEvent&)
{
    dragging = false;
}

void DragMidiButton::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 5)
        return;

    const auto snap = processor.getCurrent();
    if (snap->numSlices() == 0 || snap->pattern.notes.empty())
        return;

    const auto file = processor.writeTempMidiFile();
    if (! file.existsAsFile())
        return;

    dragging = true;
    repaint();

    juce::Component::SafePointer<DragMidiButton> safeThis (this);
    juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this,
                                                                [safeThis]
                                                                {
                                                                    if (safeThis != nullptr)
                                                                    {
                                                                        safeThis->dragging = false;
                                                                        safeThis->repaint();
                                                                    }
                                                                });
}

void DragMidiButton::mouseUp (const juce::MouseEvent&)
{
    dragging = false;
    repaint();
}
