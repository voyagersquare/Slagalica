#include "PianoRoll.h"
#include "SlagalicaLookAndFeel.h"

namespace
{
constexpr float minRowHeight = 14.0f;
constexpr float maxZoomX = 32.0f;
constexpr float maxZoomY = 8.0f;

bool sameNote (const PatternNote& a, const PatternNote& b)
{
    return a.slice == b.slice && std::abs (a.startBeat - b.startBeat) < 1.0e-9
        && std::abs (a.lengthBeats - b.lengthBeats) < 1.0e-9;
}
}

PianoRoll::PianoRoll (SlagalicaProcessor& p) : processor (p)
{
    setOpaque (true);
    refresh();
}

void PianoRoll::refresh()
{
    snap = processor.getCurrent();

    if (numRows() != lastNumRows)
    {
        lastNumRows = numRows();
        updateLayout();
    }

    if (hoverNote >= (int) (snap != nullptr ? snap->pattern.notes.size() : 0))
        hoverNote = -1;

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

void PianoRoll::updateLayout()
{
    if (viewport == nullptr)
        return;

    const int rows = juce::jmax (1, numRows());
    const int thickness = viewport->getScrollBarThickness();
    int visibleW = viewport->getWidth();
    int visibleH = viewport->getHeight();

    int width = 0, height = 0;
    for (int pass = 0; pass < 2; ++pass)
    {
        const float baseRow = juce::jmax (minRowHeight, (float) (visibleH - headerHeight) / (float) rows);
        width = keyWidth + juce::roundToInt ((float) (visibleW - keyWidth) * zoomX);
        height = headerHeight + juce::roundToInt (baseRow * zoomY * (float) rows);

        // Leave room for the scrollbars that will be needed.
        const int w = viewport->getWidth() - (height > viewport->getHeight() ? thickness : 0);
        const int h = viewport->getHeight() - (width > viewport->getWidth() ? thickness : 0);
        if (w == visibleW && h == visibleH)
            break;
        visibleW = w;
        visibleH = h;
    }

    setSize (juce::jmax (keyWidth + 10, width), juce::jmax (headerHeight + 10, height));
}

void PianoRoll::zoomAround (float factorX, float factorY, juce::Point<float> anchor)
{
    if (viewport == nullptr || numRows() == 0)
        return;

    const double beat = xToBeat (anchor.x);
    const float rowPos = (anchor.y - headerHeight) / rowHeight();
    const float screenX = anchor.x - visibleLeft();
    const float screenY = anchor.y - visibleTop();

    const float newZoomX = juce::jlimit (1.0f, maxZoomX, zoomX * factorX);
    const float newZoomY = juce::jlimit (1.0f, maxZoomY, zoomY * factorY);
    if (std::abs (newZoomX - zoomX) < 1.0e-4f && std::abs (newZoomY - zoomY) < 1.0e-4f)
        return;

    zoomX = newZoomX;
    zoomY = newZoomY;
    updateLayout();

    // Keep the point under the mouse in place.
    const float newX = beatToX (beat) - screenX;
    const float newY = headerHeight + rowPos * rowHeight() - screenY;
    viewport->setViewPosition (juce::jmax (0, juce::roundToInt (newX)), juce::jmax (0, juce::roundToInt (newY)));
    repaint();
}

//==============================================================================
int PianoRoll::numRows() const
{
    return snap != nullptr ? snap->numSlices() : 0;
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
        if (noteBounds (snap->pattern.notes[(size_t) i]).expanded (2.0f, 0.0f).contains (p))
            return i;

    return -1;
}

int PianoRoll::edgeAt (int noteIndex, juce::Point<float> p) const
{
    if (snap == nullptr || noteIndex < 0 || noteIndex >= (int) snap->pattern.notes.size())
        return 0;

    const auto r = noteBounds (snap->pattern.notes[(size_t) noteIndex]);
    const float zone = juce::jlimit (3.0f, 7.0f, r.getWidth() / 3.0f);

    if (p.x >= r.getRight() - zone) return 1;
    if (p.x <= r.getX() + zone)     return -1;
    return 0;
}

//==============================================================================
void PianoRoll::paint (juce::Graphics& g)
{
    using LF = SlagalicaLookAndFeel;
    g.fillAll (Colours::display);

    const float left = visibleLeft();
    const float top = visibleTop();
    const auto visible = juce::Rectangle<float> (left, top, viewport != nullptr ? (float) viewport->getViewWidth() : (float) getWidth(),
                                                 viewport != nullptr ? (float) viewport->getViewHeight() : (float) getHeight());

    const int rows = numRows();
    if (snap == nullptr || rows == 0)
    {
        LF::drawGlowText (g, "// UCITAJ SAMPLE, IZREZI GA I KLIKNI RANDOMIZE", visible,
                          juce::Justification::centred, LF::monoFont (16.0f, true), Colours::cyan);
        return;
    }

    const auto& pattern = snap->pattern;
    const float rh = rowHeight();
    const int rootNote = processor.getRootNote();
    const float right = (float) getWidth();
    const int playingSlice = processor.getPlayingSlice();
    const int steps = pattern.numSteps();

    // Row backgrounds.
    for (int slice = 0; slice < rows; ++slice)
    {
        const float y = sliceToY (slice);
        if (y > visible.getBottom() || y + rh < visible.getY())
            continue;

        g.setColour (slice % 2 == 0 ? juce::Colour (0xff080a14) : juce::Colour (0xff05060c));
        g.fillRect (juce::Rectangle<float> ((float) keyWidth, y, right - keyWidth, rh));
        g.setColour (Colours::cyan.withAlpha (0.06f));
        g.drawHorizontalLine ((int) (y + rh), (float) keyWidth, right);
    }

    // Grid lines: steps, beats, bars.
    for (int s = 0; s <= steps; ++s)
    {
        const double beat = s * pattern.stepBeats;
        const float x = beatToX (beat);
        if (x < visible.getX() - 1.0f || x > visible.getRight() + 1.0f)
            continue;

        const bool isBar = std::abs (std::fmod (beat, 4.0)) < 1.0e-6;
        const bool isBeat = std::abs (beat - std::round (beat)) < 1.0e-6;

        g.setColour (isBar ? Colours::cyan.withAlpha (0.45f) : isBeat ? Colours::cyan.withAlpha (0.16f)
                                                                      : Colours::cyan.withAlpha (0.05f));
        g.drawVerticalLine ((int) x, (float) headerHeight, (float) getHeight());
    }

    // Polymeter: where the figure starts again.
    if (pattern.cycleSteps > 0)
    {
        const double cycleBeats = pattern.cycleSteps * pattern.stepBeats;
        const float dash[] = { 4.0f, 4.0f };
        for (double b = cycleBeats; b < pattern.lengthBeats() - 1.0e-9; b += cycleBeats)
        {
            const float x = beatToX (b);
            if (x < visible.getX() - 1.0f || x > visible.getRight() + 1.0f)
                continue;
            g.setColour (Colours::violet.withAlpha (0.85f));
            g.drawDashedLine (juce::Line<float> (x, (float) headerHeight, x, (float) getHeight()), dash, 2, 1.5f);
        }
    }

    // Locked steps (column tint).
    for (int s = 0; s < steps; ++s)
    {
        if (! processor.isStepLocked (s))
            continue;

        const float x0 = beatToX (s * pattern.stepBeats);
        const float x1 = beatToX ((s + 1) * pattern.stepBeats);
        g.setColour (Colours::yellow.withAlpha (0.08f));
        g.fillRect (juce::Rectangle<float> (x0, (float) headerHeight, x1 - x0, (float) getHeight() - headerHeight));
        g.setColour (Colours::yellow.withAlpha (0.35f));
        g.drawVerticalLine ((int) x0, (float) headerHeight, (float) getHeight());
    }

    // Notes: dark core, neon edge and glow. Pitched notes are magenta, rolls violet.
    g.setFont (LF::monoFont (juce::jlimit (9.0f, 13.0f, rh * 0.7f), true));
    for (int i = 0; i < (int) pattern.notes.size(); ++i)
    {
        const auto& n = pattern.notes[(size_t) i];
        if (n.slice >= rows)
            continue;

        const auto r = noteBounds (n);
        if (! r.intersects (visible))
            continue;

        const bool isRoll = n.ratchet > 1 || (n.fixedLength && n.lengthBeats < pattern.stepBeats - 1.0e-9);
        const auto neon = n.pitch != 0 ? Colours::magenta : (isRoll ? Colours::violet : Colours::cyan);
        const float level = (0.45f + 0.55f * (n.velocity / 127.0f)) * (0.35f + 0.65f * n.probability);
        const bool active = n.slice == playingSlice;
        const bool hovered = i == hoverNote || i == dragNote;

        g.setColour (neon.withAlpha (0.10f * level));
        g.fillRect (r.expanded (3.0f, 2.0f));

        juce::ColourGradient fill (neon.withAlpha ((active || hovered ? 0.85f : 0.55f) * level), r.getX(), r.getY(),
                                   neon.withAlpha ((active || hovered ? 0.5f : 0.22f) * level), r.getX(), r.getBottom(), false);
        g.setGradientFill (fill);
        g.fillRect (r);

        g.setColour (i == dragNote ? juce::Colours::white : neon.withAlpha (0.95f));
        g.drawRect (r, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.5f * level));
        g.fillRect (r.withHeight (1.0f).reduced (1.0f, 0.0f));

        const auto pitchText = (n.pitch > 0 ? "+" : "") + juce::String (n.pitch);
        if (n.pitch != 0 && r.getHeight() >= 9.0f
            && juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), pitchText) + 18.0f <= r.getWidth())
        {
            g.setColour (juce::Colours::white);
            g.drawText (pitchText, r.reduced (8.0f, 0.0f), juce::Justification::centredLeft, false);
        }

        // Expression marks: reverse arrow, start offset tick, stutter hatching, probability.
        if (r.getHeight() >= 6.0f)
        {
            const float cy = r.getCentreY();
            const float h = juce::jmin (4.5f, r.getHeight() * 0.3f);
            float markX = r.getRight() - 4.0f;

            if (n.reverse && r.getWidth() >= 14.0f)
            {
                juce::Path arrow;
                arrow.addTriangle (markX - 8.0f, cy, markX, cy - h, markX, cy + h);
                g.setColour (Colours::yellow);
                g.fillPath (arrow);
                markX -= 12.0f;
            }

            if (n.probability < 0.999f)
            {
                const auto text = juce::String (juce::roundToInt (n.probability * 100.0f)) + "%";
                const float tw = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), text) + 2.0f;
                const float pitchWidth = n.pitch != 0 ? juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), pitchText) + 12.0f : 0.0f;
                if (markX - tw > r.getX() + 4.0f + pitchWidth)
                {
                    g.setColour (juce::Colours::white.withAlpha (0.9f));
                    g.drawText (text, juce::Rectangle<float> (markX - tw, r.getY(), tw, r.getHeight()), juce::Justification::centredRight, false);
                }
            }

            if (n.startOffset > 0.001f)
            {
                g.setColour (Colours::yellow);
                g.fillRect (juce::Rectangle<float> (r.getX() + 2.0f, r.getY() + 2.0f, 2.0f, r.getHeight() - 4.0f));
            }

            if (n.ratchet > 1)
            {
                // Ratchet: the hits inside the note.
                const float hitWidth = juce::jmin (r.getWidth(), beatToX (n.startBeat + pattern.stepBeats) - r.getX()) / (float) n.ratchet;
                g.setColour (juce::Colours::white.withAlpha (0.75f));
                for (int k = 1; k < n.ratchet; ++k)
                    g.fillRect (juce::Rectangle<float> (r.getX() + k * hitWidth - 0.5f, r.getY() + 2.0f, 1.5f, r.getHeight() - 4.0f));
            }

            if (n.stutter > 0)
            {
                g.setColour (juce::Colours::white.withAlpha (0.45f));
                const float gap = n.stutter == 1 ? 6.0f : (n.stutter == 2 ? 4.0f : 3.0f);
                for (float x = r.getX() + 6.0f; x < r.getRight() - 2.0f; x += gap)
                    g.drawVerticalLine ((int) x, r.getBottom() - juce::jmin (6.0f, r.getHeight() * 0.4f), r.getBottom() - 1.0f);
            }
        }

        // Resize handles: a small two-way arrow on each side of the hovered note.
        if (hovered && r.getHeight() >= 7.0f)
        {
            auto drawArrow = [&g, &r] (float x, bool hot)
            {
                const float cy = r.getCentreY();
                const float h = juce::jmin (5.0f, r.getHeight() * 0.35f);
                juce::Path a;
                a.addTriangle (x - 8.0f, cy, x - 2.0f, cy - h, x - 2.0f, cy + h);
                a.addTriangle (x + 8.0f, cy, x + 2.0f, cy - h, x + 2.0f, cy + h);
                a.addRectangle (x - 3.0f, cy - 0.75f, 6.0f, 1.5f);
                g.setColour (juce::Colours::black.withAlpha (0.6f));
                g.strokePath (a, juce::PathStrokeType (2.0f));
                g.setColour (hot ? Colours::yellow : juce::Colours::white);
                g.fillPath (a);
            };

            const int edge = (i == dragNote) ? (dragMode == DragMode::resizeLeft ? -1 : dragMode == DragMode::resizeRight ? 1 : 0)
                                             : hoverEdge;
            drawArrow (r.getX(), edge == -1);
            drawArrow (r.getRight(), edge == 1);
        }
    }

    // Preview playhead (hidden while a song plays: the roll shows only the current pattern).
    const double beat = processor.getPreviewBeat();
    if (beat >= 0.0 && ! snap->songActive)
    {
        const float x = beatToX (beat);
        juce::Path line;
        line.startNewSubPath (x, top);
        line.lineTo (x, top + visible.getHeight());
        LF::strokeGlow (g, line, Colours::magenta, 1.5f, 1.3f);
    }

    // Sticky header (stays at the top while scrolling).
    {
        const auto header = juce::Rectangle<float> (left, top, visible.getWidth(), (float) headerHeight);
        g.setColour (Colours::panel);
        g.fillRect (header);
        g.setColour (Colours::cyan.withAlpha (0.3f));
        g.drawHorizontalLine ((int) (top + headerHeight - 1), left, left + visible.getWidth());

        for (int s = 0; s < steps; ++s)
        {
            if (! processor.isStepLocked (s))
                continue;

            const float x0 = beatToX (s * pattern.stepBeats);
            const float x1 = beatToX ((s + 1) * pattern.stepBeats);
            g.setColour (Colours::yellow);
            g.fillRect (juce::Rectangle<float> (x0 + 1.0f, top + 2.0f, juce::jmax (1.0f, x1 - x0 - 2.0f), (float) headerHeight - 4.0f));

            if (x1 - x0 >= 10.0f)
            {
                const float cx = (x0 + x1) * 0.5f;
                g.setColour (Colours::background);
                g.fillRect (cx - 3.5f, top + 8.0f, 7.0f, 6.0f);
                g.drawEllipse (cx - 2.5f, top + 4.0f, 5.0f, 6.0f, 1.2f);
            }
        }

        // Bar numbers, and beat numbers when zoomed in far enough.
        g.setFont (LF::monoFont (11.0f, true));
        const float beatWidth = beatToX (1.0) - beatToX (0.0);
        for (int b = 0; b < pattern.bars * 4; ++b)
        {
            const bool isBar = b % 4 == 0;
            if (! isBar && beatWidth < 34.0f)
                continue;

            const float x = beatToX ((double) b);
            if (x < left - 40.0f || x > left + visible.getWidth())
                continue;

            const auto text = isBar ? juce::String (b / 4 + 1).paddedLeft ('0', 2)
                                    : juce::String (b / 4 + 1) + "." + juce::String (b % 4 + 1);
            g.setColour (isBar ? Colours::cyan : Colours::cyan.withAlpha (0.5f));
            g.drawText (text, juce::Rectangle<float> (x + 4.0f, top, 40.0f, (float) headerHeight), juce::Justification::centredLeft);
        }
    }

    // Sticky key column (stays at the left while scrolling).
    g.setFont (LF::monoFont (juce::jlimit (9.0f, 12.0f, rh * 0.7f), true));
    for (int slice = 0; slice < rows; ++slice)
    {
        const float y = sliceToY (slice);
        if (y > visible.getBottom() || y + rh < top + headerHeight)
            continue;

        const bool hot = slice == playingSlice;
        const auto key = juce::Rectangle<float> (left, y, (float) keyWidth - 2.0f, rh - 1.0f);
        g.setColour (Colours::display);
        g.fillRect (key.withWidth ((float) keyWidth));
        g.setColour (hot ? Colours::magenta.withAlpha (0.45f) : juce::Colour (0xff0d1122));
        g.fillRect (key);
        g.setColour (hot ? Colours::magenta : Colours::cyan.withAlpha (0.35f));
        g.fillRect (key.withWidth (2.0f));

        if (rh >= 9.0f)
        {
            g.setColour (hot ? juce::Colours::white : Colours::text.withAlpha (0.85f));
            g.drawText (juce::String (slice + 1).paddedLeft ('0', 2) + " " + SlagalicaProcessor::noteName (rootNote + slice),
                        key.withTrimmedLeft (7.0f), juce::Justification::centredLeft);
        }
    }

    // Corner above the keys, with the zoom level.
    const auto corner = juce::Rectangle<float> (left, top, (float) keyWidth, (float) headerHeight);
    g.setColour (Colours::panel);
    g.fillRect (corner);
    g.setColour (Colours::yellow);
    g.setFont (LF::monoFont (10.5f, true));
    const bool zoomed = zoomX > 1.01f || zoomY > 1.01f;
    g.drawText (zoomed ? juce::String (zoomX, 1) + "x" + juce::String (zoomY, 1) : juce::String ("SLICE"),
                corner.withTrimmedLeft (8.0f), juce::Justification::centredLeft);
}

//==============================================================================
void PianoRoll::mouseMove (const juce::MouseEvent& e)
{
    const bool inGrid = e.position.x - visibleLeft() >= keyWidth && e.position.y - visibleTop() >= headerHeight;
    const int hit = inGrid ? noteAt (e.position) : -1;
    const int edge = hit >= 0 ? edgeAt (hit, e.position) : 0;

    if (hit != hoverNote || edge != hoverEdge)
    {
        hoverNote = hit;
        hoverEdge = edge;
        repaint();
    }

    setMouseCursor (edge != 0 ? juce::MouseCursor::LeftRightResizeCursor
                    : hit >= 0 ? juce::MouseCursor::DraggingHandCursor
                               : juce::MouseCursor::NormalCursor);
}

void PianoRoll::mouseExit (const juce::MouseEvent&)
{
    if (hoverNote >= 0 && dragNote < 0)
    {
        hoverNote = -1;
        hoverEdge = 0;
        repaint();
    }
}

void PianoRoll::mouseDown (const juce::MouseEvent& e)
{
    dragMode = DragMode::none;
    dragNote = -1;

    if (snap == nullptr || numRows() == 0)
        return;

    const bool inKeys = e.position.x - visibleLeft() < keyWidth;
    const bool inHeader = e.position.y - visibleTop() < headerHeight;

    // Key column: hear the slice.
    if (inKeys)
    {
        if (! inHeader)
        {
            const int slice = yToSlice (e.position.y);
            if (slice >= 0 && slice < numRows())
                processor.auditionSlice (slice);
        }
        return;
    }

    // Header: click a step to lock / unlock it.
    if (inHeader)
    {
        if (e.mods.isPopupMenu())
        {
            juce::PopupMenu menu;
            menu.addItem (1, "Otkljucaj sve korake");
            menu.addItem (2, "Resetiraj zoom");
            menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(),
                                [this] (int r)
                                {
                                    if (r == 1) processor.clearLocks();
                                    if (r == 2) zoomAround (1.0f / zoomX, 1.0f / zoomY, { visibleLeft(), visibleTop() });
                                });
            return;
        }

        const double beat = xToBeat (e.position.x);
        if (beat >= 0.0 && beat < snap->pattern.lengthBeats())
            processor.toggleStepLock ((int) std::floor (beat / snap->pattern.stepBeats));
        return;
    }

    editPattern = snap->pattern;
    const int hit = noteAt (e.position);

    if (e.mods.isPopupMenu())
    {
        if (hit >= 0)
            showNoteMenu (hit);
        return;
    }

    // Ctrl / Cmd + click locks the step of a note (or an empty step).
    if (e.mods.isCommandDown())
    {
        const double beat = hit >= 0 ? editPattern.notes[(size_t) hit].startBeat : xToBeat (e.position.x);
        processor.toggleStepLock ((int) std::floor (beat / editPattern.stepBeats + 1.0e-6));
        return;
    }

    dragMoved = false;
    addedNote = false;

    if (hit >= 0)
    {
        const auto& n = editPattern.notes[(size_t) hit];
        const int edge = edgeAt (hit, e.position);
        dragNote = hit;

        if (edge != 0)
        {
            dragMode = edge < 0 ? DragMode::resizeLeft : DragMode::resizeRight;
            dragFixedEdge = edge < 0 ? n.startBeat + n.lengthBeats : n.startBeat;
            dragMoved = true;   // grabbing an edge never deletes the note
        }
        else
        {
            dragMode = DragMode::move;
            dragOffsetBeats = xToBeat (e.position.x) - n.startBeat;
            processor.auditionSlice (n.slice);
        }
        repaint();
        return;
    }

    // Add a note on the clicked grid cell; dragging right makes it longer.
    const int slice = yToSlice (e.position.y);
    if (slice < 0 || slice >= numRows())
        return;

    const double step = editPattern.stepBeats;
    const double start = std::floor (xToBeat (e.position.x) / step) * step;
    if (start < 0.0 || start >= editPattern.lengthBeats())
        return;

    PatternNote n;
    n.slice = slice;
    n.startBeat = start;
    n.lengthBeats = step;
    n.velocity = 100;
    n.fixedLength = true;   // drawn by hand: VARIATION keeps its length
    editPattern.notes.push_back (n);

    dragMode = DragMode::resizeRight;
    dragFixedEdge = start;
    dragMoved = true;
    addedNote = true;

    processor.auditionSlice (slice);
    publishEdit (n);
}

void PianoRoll::showNoteMenu (int noteIndex)
{
    const auto n = editPattern.notes[(size_t) noteIndex];

    juce::PopupMenu menu, prob, offset, stutter, ratchet;
    for (int p : { 100, 80, 60, 40, 20 })
        prob.addItem (100 + p, juce::String (p) + " %", true, juce::roundToInt (n.probability * 100.0f) == p);
    for (int o : { 0, 25, 50, 75 })
        offset.addItem (200 + o, o == 0 ? juce::String ("Od pocetka") : juce::String (o) + " % slicea", true,
                        juce::roundToInt (n.startOffset * 100.0f) == o);
    const auto names = PatternTools::stutterNames();
    for (int i = 0; i < names.size(); ++i)
        stutter.addItem (300 + i, names[i], true, n.stutter == i);
    for (int k : { 0, 2, 3, 4 })
        ratchet.addItem (400 + k, k == 0 ? juce::String ("Off") : juce::String (k) + " udarca", true, n.ratchet == k);

    menu.addSectionHeader ("NOTA: SLICE " + juce::String (n.slice + 1).paddedLeft ('0', 2));
    menu.addItem (1, "Reverse (unatrag)", true, n.reverse);
    menu.addSubMenu ("Probability (sansa)", prob);
    menu.addSubMenu ("Start offset", offset);
    menu.addSubMenu ("Stutter", stutter);
    menu.addSubMenu ("Ratchet", ratchet);
    menu.addSeparator();
    menu.addItem (5, "Prati knobove (ponisti rucne promjene)", n.live && n.manual != 0);
    menu.addItem (2, "Pitch na 0", n.pitch != 0);
    menu.addItem (3, "Ocisti efekte note", n.hasExpression());
    menu.addItem (4, "Obrisi notu");

    juce::Component::SafePointer<PianoRoll> safeThis (this);
    const auto pattern = editPattern;
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(),
                        [safeThis, pattern, noteIndex] (int result)
                        {
                            if (safeThis == nullptr || result == 0)
                                return;

                            using N = PatternNote;
                            auto p = pattern;
                            auto& note = p.notes[(size_t) noteIndex];
                            // Whatever is set here by hand stays when the knobs move.
                            if (result == 1)                         { note.reverse = ! note.reverse; note.manual |= N::manReverse; }
                            else if (result == 2)                    { note.pitch = 0; note.manual |= N::manPitch; }
                            else if (result == 3)
                            {
                                note.reverse = false; note.probability = 1.0f; note.startOffset = 0.0f; note.stutter = 0; note.ratchet = 0;
                                note.manual |= N::manReverse | N::manProb | N::manOffset | N::manStutter | N::manRatchet;
                            }
                            else if (result == 4)                    p.notes.erase (p.notes.begin() + noteIndex);
                            else if (result == 5)                    note.manual = 0;
                            else if (result >= 100 && result < 200)  { note.probability = (float) (result - 100) / 100.0f; note.manual |= N::manProb; }
                            else if (result >= 200 && result < 300)  { note.startOffset = (float) (result - 200) / 100.0f; note.manual |= N::manOffset; }
                            else if (result >= 300 && result < 400)  { note.stutter = result - 300; note.manual |= N::manStutter; }
                            else if (result >= 400)                  { note.ratchet = result - 400; note.manual |= N::manRatchet; }

                            safeThis->processor.setPattern (p);
                            if (result == 5)
                                safeThis->processor.applyLiveKnobs();
                        });
}

void PianoRoll::publishEdit (const PatternNote& tracked)
{
    processor.setPattern (editPattern, false);
    snap = processor.getCurrent();
    editPattern = snap->pattern;

    dragNote = -1;
    for (int i = 0; i < (int) editPattern.notes.size(); ++i)
        if (sameNote (editPattern.notes[(size_t) i], tracked))
        {
            dragNote = i;
            break;
        }

    hoverNote = dragNote;
    repaint();
}

void PianoRoll::mouseDrag (const juce::MouseEvent& e)
{
    if (dragMode == DragMode::none || dragNote < 0 || dragNote >= (int) editPattern.notes.size())
        return;

    auto& n = editPattern.notes[(size_t) dragNote];
    const double step = editPattern.stepBeats;
    const double length = editPattern.lengthBeats();
    const double snapped = std::round (xToBeat (e.position.x) / step) * step;

    if (dragMode == DragMode::resizeRight)
    {
        const double minLength = juce::jmin (step, n.lengthBeats);
        const double end = juce::jlimit (dragFixedEdge + minLength, length, snapped);
        if (std::abs (end - (n.startBeat + n.lengthBeats)) > 1.0e-9)
        {
            n.lengthBeats = end - n.startBeat;
            n.fixedLength = true;
            publishEdit (n);
        }
        return;
    }

    if (dragMode == DragMode::resizeLeft)
    {
        const double minLength = juce::jmin (step, n.lengthBeats);
        const double start = juce::jlimit (0.0, dragFixedEdge - minLength, snapped);
        if (std::abs (start - n.startBeat) > 1.0e-9)
        {
            n.startBeat = start;
            n.lengthBeats = dragFixedEdge - start;
            n.fixedLength = true;
            publishEdit (n);
        }
        return;
    }

    // Move.
    if (e.getDistanceFromDragStart() < 3 && ! dragMoved)
        return;

    const double maxStart = length - n.lengthBeats;
    const double start = juce::jlimit (0.0, juce::jmax (0.0, maxStart),
                                       std::round ((xToBeat (e.position.x) - dragOffsetBeats) / step) * step);
    const int slice = juce::jlimit (0, numRows() - 1, yToSlice (e.position.y));

    if (! dragMoved || std::abs (start - n.startBeat) > 1.0e-9 || slice != n.slice)
    {
        if (slice != n.slice)
        {
            processor.auditionSlice (slice);
            n.manual |= PatternNote::manSlice;   // moved to another slice by hand: REPEAT leaves it there
        }

        n.startBeat = start;
        n.slice = slice;
        dragMoved = true;
        publishEdit (n);
    }
}

void PianoRoll::mouseUp (const juce::MouseEvent&)
{
    if (dragMode == DragMode::move && dragNote >= 0 && ! dragMoved && dragNote < (int) editPattern.notes.size())
    {
        editPattern.notes.erase (editPattern.notes.begin() + dragNote);
        processor.setPattern (editPattern);
    }
    else if (dragNote >= 0 && dragMoved)
    {
        processor.commitPatternToHistory();
    }

    dragMode = DragMode::none;
    dragNote = -1;
    dragMoved = false;
    addedNote = false;
    repaint();
}

void PianoRoll::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (snap == nullptr || numRows() == 0)
        return;

    // Ctrl + wheel over a note: pitch.
    if (e.mods.isCommandDown())
    {
        const int hit = noteAt (e.position);
        if (hit >= 0)
        {
            auto pattern = snap->pattern;
            auto& n = pattern.notes[(size_t) hit];
            const int range = processor.getBendRange();
            const float amount = std::abs (wheel.deltaY) > 0.0f ? wheel.deltaY : wheel.deltaX;
            const int delta = amount > 0 ? 1 : (amount < 0 ? -1 : 0);
            const int scale = processor.getScale();
            n.manual |= PatternNote::manPitch;
            if (delta != 0)
                n.pitch = juce::jlimit (-range, range, scale > 0 ? PatternTools::stepInScale (n.pitch, delta, scale) : n.pitch + delta);
            processor.setPattern (pattern);
        }
        return;
    }

    // Shift + wheel: vertical zoom. (Some systems turn Shift + wheel into a sideways scroll.)
    if (e.mods.isShiftDown())
    {
        const float amount = std::abs (wheel.deltaY) > 0.0f ? wheel.deltaY : wheel.deltaX;
        if (std::abs (amount) > 0.0f)
            zoomAround (1.0f, amount > 0 ? 1.2f : 1.0f / 1.2f, e.position);
        return;
    }

    // Sideways scroll (trackpad) scrolls; the normal wheel zooms horizontally.
    if (std::abs (wheel.deltaX) > std::abs (wheel.deltaY))
    {
        Component::mouseWheelMove (e, wheel);
        return;
    }

    if (std::abs (wheel.deltaY) > 0.0f)
        zoomAround (wheel.deltaY > 0 ? 1.25f : 1.0f / 1.25f, 1.0f, e.position);
}
