#include "WaveformView.h"
#include "SliceEditor.h"
#include "SlagalicaLookAndFeel.h"

namespace
{
constexpr int markerBarHeight = 16;
}

WaveformView::WaveformView (SlagalicaProcessor& p) : processor (p)
{
    setOpaque (true);
    refresh();
}

void WaveformView::refresh()
{
    snap = processor.getCurrent();

    if (snap == nullptr || snap->sample.get() != peaksSource)
        rebuildPeaks();

    repaint();
}

void WaveformView::updatePlayhead()
{
    const double pos = processor.getPlayheadSample();
    const int slice = processor.getPlayingSlice();

    if (std::abs (pos - lastPlayhead) > 0.5 || slice != lastPlayingSlice)
    {
        lastPlayhead = pos;
        lastPlayingSlice = slice;
        repaint();
    }
}

juce::Rectangle<int> WaveformView::getWaveArea() const
{
    return getLocalBounds().withTrimmedTop (markerBarHeight);
}

void WaveformView::resized()
{
    rebuildPeaks();
}

void WaveformView::rebuildPeaks()
{
    peaks.clear();
    wavePath.clear();
    peaksSource = snap != nullptr ? snap->sample.get() : nullptr;

    if (peaksSource == nullptr || getWidth() <= 0)
        return;

    const auto& buffer = peaksSource->buffer;
    const int numSamples = buffer.getNumSamples();
    const int width = getWidth();
    peaks.resize ((size_t) width);

    for (int x = 0; x < width; ++x)
    {
        const int from = (int) ((juce::int64) numSamples * x / width);
        const int to = juce::jmax (from + 1, (int) ((juce::int64) numSamples * (x + 1) / width));

        float lo = 0.0f, hi = 0.0f;
        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        {
            const auto range = juce::FloatVectorOperations::findMinAndMax (buffer.getReadPointer (ch, from),
                                                                           juce::jmin (to, numSamples) - from);
            lo = juce::jmin (lo, range.getStart());
            hi = juce::jmax (hi, range.getEnd());
        }

        peaks[(size_t) x] = { lo, hi };
    }

    // Closed outline of the waveform (top edge left to right, bottom edge back).
    const auto wave = getWaveArea();
    const float midY = (float) wave.getCentreY();
    const float halfH = wave.getHeight() * 0.46f;

    for (int x = 0; x < width; ++x)
    {
        const float y = midY - peaks[(size_t) x].second * halfH;
        if (x == 0) wavePath.startNewSubPath ((float) x, y);
        else        wavePath.lineTo ((float) x, y);
    }
    for (int x = width - 1; x >= 0; --x)
        wavePath.lineTo ((float) x, juce::jmax (midY + 0.5f, midY - peaks[(size_t) x].first * halfH));
    wavePath.closeSubPath();
}

float WaveformView::sampleToX (double sample) const
{
    if (snap == nullptr || snap->sample == nullptr)
        return 0.0f;

    return (float) (sample / juce::jmax (1, snap->sample->getNumSamples()) * getWidth());
}

int WaveformView::xToSample (float x) const
{
    if (snap == nullptr || snap->sample == nullptr || getWidth() <= 0)
        return 0;

    const double n = snap->sample->getNumSamples();
    return juce::jlimit (0, (int) n - 1, (int) (x / (float) getWidth() * n));
}

int WaveformView::markerAt (float x) const
{
    if (snap == nullptr)
        return -1;

    int best = -1;
    float bestDistance = 6.0f;

    for (int i = 1; i < (int) snap->sliceStarts.size(); ++i)
    {
        const float d = std::abs (sampleToX (snap->sliceStarts[(size_t) i]) - x);
        if (d < bestDistance)
        {
            bestDistance = d;
            best = i;
        }
    }

    return best;
}

int WaveformView::sliceAt (int sample) const
{
    if (snap == nullptr)
        return -1;

    for (int i = snap->numSlices() - 1; i >= 0; --i)
        if (sample >= snap->sliceStarts[(size_t) i])
            return i;

    return -1;
}

void WaveformView::paint (juce::Graphics& g)
{
    using LF = SlagalicaLookAndFeel;
    const auto bounds = getLocalBounds();
    const auto wave = getWaveArea();

    g.fillAll (Colours::display);

    // Faint grid.
    g.setColour (Colours::cyan.withAlpha (0.05f));
    for (int x = 0; x < getWidth(); x += 24)
        g.drawVerticalLine (x, (float) wave.getY(), (float) wave.getBottom());
    for (int y = wave.getY(); y < wave.getBottom(); y += 24)
        g.drawHorizontalLine (y, 0.0f, (float) getWidth());

    if (snap == nullptr || snap->sample == nullptr)
    {
        LF::drawGlowText (g, "// POVUCI AUDIO DATOTEKU OVDJE ILI KLIKNI LOAD", bounds.toFloat().translated (0.0f, -10.0f),
                          juce::Justification::centred, LF::monoFont (17.0f, true), Colours::cyan);
        g.setColour (Colours::textDim);
        g.setFont (LF::monoFont (12.0f));
        g.drawText ("WAV  AIFF  FLAC  MP3  OGG", bounds.translated (0, 16), juce::Justification::centred);
        return;
    }

    // Slice regions.
    const int playingSlice = processor.getPlayingSlice();
    for (int i = 0; i < snap->numSlices(); ++i)
    {
        const auto range = snap->sliceRange (i);
        const float x0 = sampleToX (range.getStart());
        const float x1 = sampleToX (range.getEnd());
        auto region = juce::Rectangle<float> (x0, (float) wave.getY(), x1 - x0, (float) wave.getHeight());

        if (i == playingSlice)
        {
            juce::ColourGradient hot (Colours::magenta.withAlpha (0.30f), 0.0f, region.getY(),
                                      Colours::magenta.withAlpha (0.05f), 0.0f, region.getBottom(), false);
            g.setGradientFill (hot);
            g.fillRect (region);
        }
        else if (i % 2 == 1)
        {
            g.setColour (Colours::cyan.withAlpha (0.025f));
            g.fillRect (region);
        }
    }

    // Centre line.
    const float midY = (float) wave.getCentreY();
    g.setColour (Colours::cyan.withAlpha (0.18f));
    g.drawHorizontalLine ((int) midY, 0.0f, (float) getWidth());

    // Waveform: glow, then a cyan -> magenta fill.
    if (! wavePath.isEmpty())
    {
        juce::ColourGradient grad (Colours::cyan, 0.0f, 0.0f, Colours::magenta, (float) getWidth(), 0.0f, false);
        grad.addColour (0.5, Colours::violet);

        g.setGradientFill (grad);
        g.setOpacity (0.18f);
        g.strokePath (wavePath, juce::PathStrokeType (5.0f));
        g.setGradientFill (grad);
        g.setOpacity (0.30f);
        g.strokePath (wavePath, juce::PathStrokeType (2.5f));
        g.setGradientFill (grad);
        g.fillPath (wavePath);
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.strokePath (wavePath, juce::PathStrokeType (0.6f));
    }

    // Marker bar and markers.
    g.setColour (Colours::panel);
    g.fillRect (bounds.withHeight (markerBarHeight));
    g.setColour (Colours::cyan.withAlpha (0.3f));
    g.drawHorizontalLine (markerBarHeight - 1, 0.0f, (float) getWidth());

    g.setFont (LF::monoFont (11.0f, true));
    for (int i = 0; i < snap->numSlices(); ++i)
    {
        const float x = sampleToX (snap->sliceStarts[(size_t) i]);
        const float nextX = sampleToX (snap->sliceRange (i).getEnd());
        const bool hot = i == draggingMarker;
        const auto neon = hot ? Colours::magenta : Colours::yellow;

        juce::Path line;
        line.startNewSubPath (x, (float) markerBarHeight);
        line.lineTo (x, (float) getHeight());
        LF::strokeGlow (g, line, neon.withAlpha (hot ? 1.0f : 0.75f), hot ? 1.6f : 1.0f, 0.6f);

        juce::Path flag;
        flag.addTriangle (x, 0.0f, x + 9.0f, 0.0f, x, (float) markerBarHeight - 2.0f);
        g.setColour (neon);
        g.fillPath (flag);

        // Slices with their own settings get a short tag at the bottom.
        const auto ss = snap->settingsFor (i);
        if (! ss.isDefault() && nextX - x > 20.0f)
        {
            juce::StringArray tags;
            if (ss.reverse) tags.add ("REV");
            if (ss.pitch != 0) tags.add ((ss.pitch > 0 ? "+" : "") + juce::String (ss.pitch));
            if (std::abs (ss.gainDb) >= 0.05f) tags.add (juce::String (ss.gainDb, 1) + "dB");
            if (ss.attackMs >= 0.0f || ss.decayMs > 0.0f || ss.sustain < 0.999f || ss.releaseMs >= 0.0f) tags.add ("ENV");

            auto tagArea = juce::Rectangle<float> (x + 3.0f, (float) getHeight() - 16.0f, nextX - x - 6.0f, 14.0f);
            g.setColour (Colours::magenta.withAlpha (0.25f));
            g.fillRect (tagArea);
            g.setColour (Colours::magenta);
            g.setFont (LF::monoFont (10.0f, true));
            g.drawText (tags.joinIntoString (" "), tagArea.reduced (3.0f, 0.0f), juce::Justification::centredLeft, true);
        }

        if (nextX - x > 16.0f)
        {
            g.setColour (i == playingSlice ? Colours::magenta : Colours::text);
            g.drawText (juce::String (i + 1).paddedLeft ('0', 2),
                        juce::Rectangle<float> (x + 10.0f, 0.0f, juce::jmin (40.0f, nextX - x - 10.0f), (float) markerBarHeight),
                        juce::Justification::centredLeft, false);
        }
    }

    // Playhead.
    const double playhead = processor.getPlayheadSample();
    if (playhead >= 0.0)
    {
        const float x = sampleToX (playhead);
        juce::Path line;
        line.startNewSubPath (x, (float) markerBarHeight);
        line.lineTo (x, (float) getHeight());
        LF::strokeGlow (g, line, juce::Colours::white, 1.5f, 1.2f);
    }

    // Neon frame.
    g.setColour (Colours::cyan.withAlpha (0.25f));
    g.drawRect (bounds, 1);
}

void WaveformView::mouseMove (const juce::MouseEvent& e)
{
    setMouseCursor (markerAt ((float) e.x) > 0 ? juce::MouseCursor::LeftRightResizeCursor
                                               : juce::MouseCursor::PointingHandCursor);
}

void WaveformView::mouseDown (const juce::MouseEvent& e)
{
    if (snap == nullptr || snap->sample == nullptr)
        return;

    const int marker = markerAt ((float) e.x);

    if (e.mods.isPopupMenu())
    {
        if (marker > 0)
        {
            processor.removeMarker (marker);
        }
        else
        {
            juce::PopupMenu menu;
            const int position = xToSample ((float) e.x);
            const int slice = sliceAt (position);
            if (slice >= 0)
            {
                menu.addItem (3, "Postavke slicea " + juce::String (slice + 1).paddedLeft ('0', 2) + " (gain, pitch, reverse, ADSR)...");
                menu.addSeparator();
            }
            menu.addItem (1, "Dodaj marker ovdje");
            menu.addItem (2, "Isprazni piano roll (CLEAR)");
            menu.addItem (4, "Resetiraj postavke svih sliceova");

            const auto range = slice >= 0 ? snap->sliceRange (slice) : juce::Range<int>();
            const auto sliceArea = juce::Rectangle<float>::leftTopRightBottom (sampleToX (range.getStart()), 0.0f,
                                                                               sampleToX (range.getEnd()), (float) getHeight())
                                       .toNearestInt();
            juce::Component::SafePointer<WaveformView> safeThis (this);
            menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(),
                                [safeThis, position, slice, sliceArea] (int result)
                                {
                                    if (safeThis == nullptr)
                                        return;
                                    auto& proc = safeThis->processor;
                                    if (result == 1) proc.addMarker (position);
                                    if (result == 2) proc.clearPatternAndSlices();
                                    if (result == 4) proc.resetAllSliceSettings();
                                    if (result == 3) SliceEditor::show (proc, slice, *safeThis, sliceArea);
                                });
        }
        return;
    }

    if (marker > 0)
    {
        draggingMarker = marker;
        repaint();
        return;
    }

    const int slice = sliceAt (xToSample ((float) e.x));
    if (slice >= 0)
        processor.auditionSlice (slice);
}

void WaveformView::mouseDrag (const juce::MouseEvent& e)
{
    if (draggingMarker > 0)
        processor.moveMarker (draggingMarker, xToSample ((float) e.x));
}

void WaveformView::mouseUp (const juce::MouseEvent&)
{
    if (draggingMarker > 0)
    {
        draggingMarker = -1;
        repaint();
    }
}

void WaveformView::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (snap != nullptr && snap->sample != nullptr && ! e.mods.isPopupMenu() && markerAt ((float) e.x) < 0)
        processor.addMarker (xToSample ((float) e.x));
}
