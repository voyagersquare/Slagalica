#include "DragMidiButton.h"
#include "SlagalicaLookAndFeel.h"

DragMidiButton::DragMidiButton (SlagalicaProcessor& p) : processor (p)
{
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    setTooltip ("Povuci pattern na MIDI traku u DAW-u");
}

void DragMidiButton::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    const bool hot = isMouseOver() || dragging;
    const bool enabled = processor.getCurrent()->numSlices() > 0 && ! processor.getCurrent()->pattern.notes.empty();

    juce::ColourGradient fill ((hot ? Colours::accent : Colours::accentDark).brighter (0.1f), 0.0f, r.getY(),
                               Colours::accentDark.darker (0.4f), 0.0f, r.getBottom(), false);
    g.setGradientFill (fill);
    g.fillRoundedRectangle (r, 5.0f);

    g.setColour (Colours::accent);
    const float dash[] = { 4.0f, 3.0f };
    juce::Path outline;
    outline.addRoundedRectangle (r, 5.0f);
    juce::Path dashed;
    juce::PathStrokeType (1.2f).createDashedStroke (dashed, outline, dash, 2);
    g.fillPath (dashed);

    // Little MIDI clip icon.
    auto icon = r.removeFromLeft (r.getHeight()).reduced (7.0f);
    g.setColour (juce::Colours::white.withAlpha (enabled ? 0.95f : 0.4f));
    g.drawRoundedRectangle (icon, 2.0f, 1.2f);
    const float bw = icon.getWidth() / 4.0f;
    g.fillRect (icon.getX() + bw * 0.5f, icon.getY() + icon.getHeight() * 0.25f, bw, 2.0f);
    g.fillRect (icon.getX() + bw * 1.7f, icon.getY() + icon.getHeight() * 0.55f, bw, 2.0f);
    g.fillRect (icon.getX() + bw * 2.6f, icon.getY() + icon.getHeight() * 0.40f, bw, 2.0f);

    g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
    g.drawText ("DRAG MIDI", r, juce::Justification::centredLeft);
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
