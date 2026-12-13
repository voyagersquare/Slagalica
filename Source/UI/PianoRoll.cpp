#include "PianoRoll.h"
#include "SlagalicaLookAndFeel.h"

PianoRoll::PianoRoll (SlagalicaProcessor& p) : processor (p)
{
    refresh();
}

void PianoRoll::refresh()
{
    snap = processor.getCurrent();
    repaint();
}

void PianoRoll::updatePlayhead()
{
    const double beat = processor.getPreviewBeat();
    if (std::abs (beat - lastBeat) > 1.0e-4)
    {
        lastBeat = beat;
        repaint();
    }
}

int PianoRoll::numRows() const
{
    return snap != nullptr ? snap->numSlices() : 0;
}

int PianoRoll::getIdealHeight (int visibleHeight) const
{
    const int rows = juce::jmax (1, numRows());
    return juce::jmax (visibleHeight, headerHeight + rows * 14);
}

float PianoRoll::rowHeight() const
{
    return (float) (getHeight() - headerHeight) / (float) juce::jmax (1, numRows());
}

float PianoRoll::beatToX (double beat) const
{
    const double length = snap != nullptr ? snap->pattern.lengthBeats() : 4.0;
    return keyWidth + (float) (beat / length) * (float) (getWidth() - keyWidth);
}

double PianoRoll::xToBeat (float x) const
{
    const double length = snap != nullptr ? snap->pattern.lengthBeats() : 4.0;
    return (double) (x - keyWidth) / (double) juce::jmax (1, getWidth() - keyWidth) * length;
}

float PianoRoll::sliceToY (int slice) const
{
    return headerHeight + (float) (numRows() - 1 - slice) * rowHeight();
}

int PianoRoll::yToSlice (float y) const
{
    const int row = (int) std::floor ((y - headerHeight) / rowHeight());
    return numRows() - 1 - row;
}

juce::Rectangle<float> PianoRoll::noteBounds (const PatternNote& n) const
{
    const float x0 = beatToX (n.startBeat);
    const float x1 = beatToX (n.startBeat + n.lengthBeats);
    return { x0 + 0.5f, sliceToY (n.slice) + 1.0f, juce::jmax (3.0f, x1 - x0 - 1.0f), rowHeight() - 2.0f };
}

int PianoRoll::noteAt (juce::Point<float> p) const
{
    if (snap == nullptr)
        return -1;

    for (int i = (int) snap->pattern.notes.size() - 1; i >= 0; --i)
        if (noteBounds (snap->pattern.notes[(size_t) i]).contains (p))
            return i;

    return -1;
}

void PianoRoll::paint (juce::Graphics& g)
{
    g.fillAll (Colours::display);

    const int rows = numRows();
    if (snap == nullptr || rows == 0)
    {
        g.setColour (Colours::textDim);
        g.setFont (juce::FontOptions (15.0f));
        g.drawText ("Ucitaj sample, izrezi ga i klikni RANDOMIZE", getLocalBounds(), juce::Justification::centred);
        return;
    }

    const auto& pattern = snap->pattern;
    const float rh = rowHeight();
    const int rootNote = processor.getRootNote();
    const float right = (float) getWidth();

    // Rows and key labels.
    g.setFont (juce::FontOptions (juce::jlimit (9.0f, 12.0f, rh * 0.7f)));
    for (int slice = 0; slice < rows; ++slice)
    {
        const float y = sliceToY (slice);
        g.setColour (slice % 2 == 0 ? juce::Colour (0xff141b23) : juce::Colour (0xff10161d));
        g.fillRect (juce::Rectangle<float> ((float) keyWidth, y, right - keyWidth, rh));

        g.setColour (slice == processor.getPlayingSlice() ? Colours::accentDark : juce::Colour (0xff2a3542));
        g.fillRect (juce::Rectangle<float> (0.0f, y, (float) keyWidth - 1.0f, rh - 1.0f));

        if (rh >= 9.0f)
        {
            g.setColour (Colours::text);
            g.drawText (juce::String (slice + 1).paddedLeft ('0', 2) + "  " + SlagalicaProcessor::noteName (rootNote + slice),
                        juce::Rectangle<float> (6.0f, y, (float) keyWidth - 10.0f, rh), juce::Justification::centredLeft);
        }
    }

    // Grid lines: steps, beats, bars.
    const int steps = pattern.numSteps();
    for (int s = 0; s <= steps; ++s)
    {
        const double beat = s * pattern.stepBeats;
        const float x = beatToX (beat);
        const bool isBar = std::abs (std::fmod (beat, 4.0)) < 1.0e-6;
        const bool isBeat = std::abs (beat - std::round (beat)) < 1.0e-6;

        g.setColour (isBar ? Colours::panelBorder.brighter (0.4f) : isBeat ? Colours::panelBorder : juce::Colour (0xff1e2731));
        g.drawVerticalLine ((int) x, (float) headerHeight, (float) getHeight());
    }

    // Header with bar numbers and locked steps.
    g.setColour (Colours::panel.darker (0.2f));
    g.fillRect (0, 0, getWidth(), headerHeight);

    for (int s = 0; s < steps; ++s)
    {
        if (! processor.isStepLocked (s))
            continue;

        const float x0 = beatToX (s * pattern.stepBeats);
        const float x1 = beatToX ((s + 1) * pattern.stepBeats);
        g.setColour (Colours::orange.withAlpha (0.10f));
        g.fillRect (juce::Rectangle<float> (x0, (float) headerHeight, x1 - x0, (float) getHeight() - headerHeight));
        g.setColour (Colours::orange.withAlpha (0.85f));
        g.fillRect (juce::Rectangle<float> (x0 + 1.0f, 2.0f, juce::jmax (1.0f, x1 - x0 - 2.0f), (float) headerHeight - 4.0f));

        // Small padlock when there is room.
        if (x1 - x0 >= 10.0f)
        {
            const float cx = (x0 + x1) * 0.5f;
            g.setColour (juce::Colours::black.withAlpha (0.8f));
            g.fillRect (cx - 3.5f, 8.0f, 7.0f, 6.0f);
            g.drawEllipse (cx - 2.5f, 4.0f, 5.0f, 6.0f, 1.2f);
        }
    }

    g.setColour (Colours::textDim);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    for (int bar = 0; bar < pattern.bars; ++bar)
        g.drawText (juce::String (bar + 1), juce::Rectangle<float> (beatToX (bar * 4.0) + 4.0f, 0.0f, 40.0f, (float) headerHeight),
                    juce::Justification::centredLeft);

    g.drawText ("SLICE", juce::Rectangle<float> (6.0f, 0.0f, (float) keyWidth, (float) headerHeight), juce::Justification::centredLeft);

    // Notes.
    g.setFont (juce::FontOptions (juce::jlimit (9.0f, 12.0f, rh * 0.75f), juce::Font::bold));
    for (int i = 0; i < (int) pattern.notes.size(); ++i)
    {
        const auto& n = pattern.notes[(size_t) i];
        if (n.slice >= rows)
            continue;

        const auto r = noteBounds (n);
        const auto base = n.pitch != 0 ? Colours::orange : Colours::accent;
        const float alpha = 0.55f + 0.45f * (n.velocity / 127.0f);

        juce::ColourGradient fill (base.brighter (0.25f).withAlpha (alpha), r.getX(), r.getY(),
                                   base.darker (0.3f).withAlpha (alpha), r.getX(), r.getBottom(), false);
        g.setGradientFill (fill);
        g.fillRoundedRectangle (r, 2.5f);
        g.setColour (i == dragNote ? juce::Colours::white : base.darker (0.6f));
        g.drawRoundedRectangle (r, 2.5f, 1.0f);

        if (n.pitch != 0 && r.getWidth() > 18.0f && r.getHeight() >= 9.0f)
        {
            g.setColour (juce::Colours::black);
            g.drawText ((n.pitch > 0 ? "+" : "") + juce::String (n.pitch), r.reduced (2.0f, 0.0f),
                        juce::Justification::centredLeft, false);
        }
    }

    // Preview playhead.
    const double beat = processor.getPreviewBeat();
    if (beat >= 0.0)
    {
        const float x = beatToX (beat);
        g.setColour (juce::Colours::white.withAlpha (0.85f));
        g.drawLine (x, 0.0f, x, (float) getHeight(), 1.5f);
    }
}

void PianoRoll::mouseMove (const juce::MouseEvent& e)
{
    setMouseCursor (noteAt (e.position) >= 0 ? juce::MouseCursor::DraggingHandCursor
                                             : juce::MouseCursor::NormalCursor);
}

void PianoRoll::mouseDown (const juce::MouseEvent& e)
{
    // Header: click a step to lock / unlock it.
    if (snap != nullptr && numRows() > 0 && e.x >= keyWidth && e.y < headerHeight)
    {
        if (e.mods.isPopupMenu())
        {
            juce::PopupMenu menu;
            menu.addItem (1, "Otkljucaj sve korake");
            menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(),
                                [this] (int r) { if (r == 1) processor.clearLocks(); });
            return;
        }

        const int step = (int) std::floor (xToBeat ((float) e.x) / snap->pattern.stepBeats);
        processor.toggleStepLock (step);
        return;
    }

    if (snap == nullptr || numRows() == 0 || e.x < keyWidth || e.y < headerHeight)
    {
        if (snap != nullptr && e.x < keyWidth && e.y >= headerHeight)
        {
            const int slice = yToSlice ((float) e.y);
            if (slice >= 0 && slice < numRows())
                processor.auditionSlice (slice);
        }
        return;
    }

    editPattern = snap->pattern;
    const int hit = noteAt (e.position);

    if (e.mods.isPopupMenu())
    {
        if (hit >= 0)
        {
            editPattern.notes[(size_t) hit].pitch = 0;
            processor.setPattern (editPattern);
        }
        return;
    }

    // Ctrl / Cmd + click locks the step of a note (or an empty step).
    if (e.mods.isCommandDown())
    {
        const double beat = hit >= 0 ? editPattern.notes[(size_t) hit].startBeat : xToBeat ((float) e.x);
        processor.toggleStepLock ((int) std::floor (beat / editPattern.stepBeats + 1.0e-6));
        return;
    }

    dragMoved = false;
    addedNote = false;

    if (hit >= 0)
    {
        dragNote = hit;
        dragOffsetBeats = xToBeat ((float) e.x) - editPattern.notes[(size_t) hit].startBeat;
        processor.auditionSlice (editPattern.notes[(size_t) hit].slice);
        return;
    }

    // Add a note on the clicked grid cell.
    const int slice = yToSlice ((float) e.y);
    if (slice < 0 || slice >= numRows())
        return;

    const double step = editPattern.stepBeats;
    const double start = std::floor (xToBeat ((float) e.x) / step) * step;
    if (start < 0.0 || start >= editPattern.lengthBeats())
        return;

    PatternNote n;
    n.slice = slice;
    n.startBeat = start;
    n.lengthBeats = step;
    n.velocity = 100;
    editPattern.notes.push_back (n);

    dragNote = (int) editPattern.notes.size() - 1;
    dragOffsetBeats = xToBeat ((float) e.x) - start;
    dragMoved = true;   // a new note is not deleted on mouse up
    addedNote = true;

    processor.auditionSlice (slice);
    processor.setPattern (editPattern, false);
    editPattern = processor.getCurrent()->pattern;

    // setPattern sorts the notes, so find the new one again.
    for (int i = 0; i < (int) editPattern.notes.size(); ++i)
    {
        const auto& other = editPattern.notes[(size_t) i];
        if (other.slice == slice && std::abs (other.startBeat - start) < 1.0e-9)
            dragNote = i;
    }
}

void PianoRoll::mouseDrag (const juce::MouseEvent& e)
{
    if (dragNote < 0 || dragNote >= (int) editPattern.notes.size())
        return;

    if (e.getDistanceFromDragStart() < 3 && ! dragMoved)
        return;

    auto& n = editPattern.notes[(size_t) dragNote];
    const double step = editPattern.stepBeats;
    const double maxStart = editPattern.lengthBeats() - n.lengthBeats;

    const double start = juce::jlimit (0.0, juce::jmax (0.0, maxStart),
                                       std::round ((xToBeat ((float) e.x) - dragOffsetBeats) / step) * step);
    const int slice = juce::jlimit (0, numRows() - 1, yToSlice ((float) e.y));

    if (! dragMoved || std::abs (start - n.startBeat) > 1.0e-9 || slice != n.slice)
    {
        const bool sliceChanged = slice != n.slice;
        n.startBeat = start;
        n.slice = slice;
        dragMoved = true;

        if (sliceChanged)
            processor.auditionSlice (slice);

        // Publish without re-sorting so the dragged index stays valid.
        Pattern copy = editPattern;
        processor.setPattern (copy, false);
        snap = processor.getCurrent();

        for (int i = 0; i < (int) snap->pattern.notes.size(); ++i)
        {
            const auto& other = snap->pattern.notes[(size_t) i];
            if (other.slice == n.slice && std::abs (other.startBeat - n.startBeat) < 1.0e-9)
            {
                dragNote = i;
                break;
            }
        }
        editPattern = snap->pattern;
        repaint();
    }
}

void PianoRoll::mouseUp (const juce::MouseEvent&)
{
    if (dragNote >= 0 && ! dragMoved && dragNote < (int) editPattern.notes.size())
    {
        editPattern.notes.erase (editPattern.notes.begin() + dragNote);
        processor.setPattern (editPattern);
    }
    else if (dragNote >= 0 && (dragMoved || addedNote))
    {
        processor.commitPatternToHistory();
    }

    dragNote = -1;
    dragMoved = false;
    repaint();
}

void PianoRoll::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    const int hit = noteAt (e.position);
    if (hit < 0 || snap == nullptr)
    {
        Component::mouseWheelMove (e, wheel);   // let the viewport scroll
        return;
    }

    auto pattern = snap->pattern;
    auto& n = pattern.notes[(size_t) hit];
    const int range = processor.getBendRange();
    const int delta = wheel.deltaY > 0 ? 1 : (wheel.deltaY < 0 ? -1 : 0);
    n.pitch = juce::jlimit (-range, range, n.pitch + delta);
    processor.setPattern (pattern);
}
