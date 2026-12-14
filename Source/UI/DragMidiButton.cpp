#include "DragMidiButton.h"
#include "SlagalicaLookAndFeel.h"

DragMidiButton::DragMidiButton (SlagalicaProcessor& p, bool isAudio) : processor (p), audio (isAudio)
{
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    setTooltip (audio ? "Povuci pattern kao zvuk (WAV loop) na audio traku u DAW-u. Desni klik: spremi WAV."
                      : "Povuci pattern na MIDI traku u DAW-u. Desni klik: spremi MIDI.");
}

void DragMidiButton::paint (juce::Graphics& g)
{
    using LF = SlagalicaLookAndFeel;
    auto r = getLocalBounds().toFloat().reduced (3.0f);
    const bool hot = isMouseOver() || dragging;
    const bool enabled = processor.getCurrent()->numSlices() > 0 && ! processor.getCurrent()->playPattern().notes.empty();
    const auto neon = enabled ? (audio ? Colours::cyan : Colours::magenta) : Colours::textDim;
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

    // Clip icon: MIDI notes or a waveform.
    auto icon = r.removeFromLeft (r.getHeight()).reduced (8.0f);
    const auto iconColour = (audio ? Colours::magenta : Colours::cyan).withAlpha (enabled ? 1.0f : 0.4f);
    juce::Path frame;
    frame.addRectangle (icon);
    LF::strokeGlow (g, frame, iconColour, 1.2f, enabled ? 0.6f : 0.0f);
    g.setColour (iconColour);

    if (audio)
    {
        juce::Path wave;
        const int points = 12;
        for (int i = 0; i <= points; ++i)
        {
            const float x = icon.getX() + 2.0f + (icon.getWidth() - 4.0f) * (float) i / (float) points;
            const float amp = (i % 2 == 0 ? 1.0f : -1.0f) * icon.getHeight() * 0.32f * (i % 3 == 0 ? 0.4f : 1.0f);
            if (i == 0) wave.startNewSubPath (x, icon.getCentreY());
            else        wave.lineTo (x, icon.getCentreY() + amp);
        }
        g.strokePath (wave, juce::PathStrokeType (1.2f));
    }
    else
    {
        const float bw = icon.getWidth() / 4.0f;
        g.fillRect (icon.getX() + bw * 0.5f, icon.getY() + icon.getHeight() * 0.25f, bw, 2.0f);
        g.fillRect (icon.getX() + bw * 1.7f, icon.getY() + icon.getHeight() * 0.55f, bw, 2.0f);
        g.fillRect (icon.getX() + bw * 2.6f, icon.getY() + icon.getHeight() * 0.40f, bw, 2.0f);
    }

    LF::drawGlowText (g, audio ? "DRAG WAV >>" : "DRAG MIDI >>", r, juce::Justification::centredLeft, LF::titleFont (14.0f),
                      enabled ? juce::Colours::white : Colours::textDim);
}

void DragMidiButton::mouseDown (const juce::MouseEvent& e)
{
    dragging = false;
    if (e.mods.isPopupMenu() && onRightClick)
        onRightClick();
}

void DragMidiButton::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.mods.isPopupMenu() || e.getDistanceFromDragStart() < 5)
        return;

    const auto snap = processor.getCurrent();
    if (snap->numSlices() == 0 || snap->playPattern().notes.empty())
        return;

    const auto file = audio ? processor.writeTempWavFile() : processor.writeTempMidiFile();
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
