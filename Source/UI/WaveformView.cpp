#include "WaveformView.h"
#include "SlagalicaLookAndFeel.h"

namespace
{
constexpr int markerBarHeight = 16;
}

WaveformView::WaveformView (SlagalicaProcessor& p) : processor (p)
{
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
    const auto bounds = getLocalBounds();
    const auto wave = getWaveArea();

    g.setColour (Colours::display);
    g.fillRoundedRectangle (bounds.toFloat(), 4.0f);

    if (snap == nullptr || snap->sample == nullptr)
    {
        g.setColour (Colours::textDim);
        g.setFont (juce::FontOptions (16.0f));
        g.drawText ("Povuci audio datoteku ovdje ili klikni LOAD  (WAV, AIFF, FLAC, MP3, OGG)",
                    bounds, juce::Justification::centred);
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
            g.setColour (Colours::accent.withAlpha (0.22f));
        else
            g.setColour ((i % 2 == 0) ? juce::Colour (0xff17202a) : juce::Colour (0xff111820));

        g.fillRect (region);
    }

    // Centre line and waveform.
    const float midY = (float) wave.getCentreY();
    const float halfH = wave.getHeight() * 0.46f;

    g.setColour (Colours::panelBorder);
    g.drawHorizontalLine ((int) midY, 0.0f, (float) getWidth());

    g.setColour (juce::Colour (0xff8fd3ff));
    for (int x = 0; x < (int) peaks.size(); ++x)
    {
        const auto [lo, hi] = peaks[(size_t) x];
        const float y0 = midY - hi * halfH;
        const float y1 = midY - lo * halfH;
        g.drawVerticalLine (x, y0, juce::jmax (y0 + 1.0f, y1));
    }

    // Marker bar and markers.
    g.setColour (Colours::panel.darker (0.3f));
    g.fillRect (bounds.withHeight (markerBarHeight));

    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    for (int i = 0; i < snap->numSlices(); ++i)
    {
        const float x = sampleToX (snap->sliceStarts[(size_t) i]);
        const float nextX = sampleToX (snap->sliceRange (i).getEnd());
        const bool hot = i == draggingMarker;

        g.setColour (hot ? Colours::orange : Colours::accent);
        g.drawLine (x, (float) markerBarHeight, x, (float) getHeight(), hot ? 2.0f : 1.0f);

        juce::Path flag;
        flag.addTriangle (x, 0.0f, x + 8.0f, 0.0f, x, (float) markerBarHeight - 2.0f);
        g.fillPath (flag);

        if (nextX - x > 14.0f)
        {
            g.setColour (Colours::text);
            g.drawText (juce::String (i + 1), juce::Rectangle<float> (x + 8.0f, 0.0f, juce::jmin (40.0f, nextX - x - 8.0f),
                                                                     (float) markerBarHeight),
                        juce::Justification::centredLeft, false);
        }
    }

    // Playhead.
    const double playhead = processor.getPlayheadSample();
    if (playhead >= 0.0)
    {
        const float x = sampleToX (playhead);
        g.setColour (juce::Colours::white);
        g.drawLine (x, (float) markerBarHeight, x, (float) getHeight(), 1.5f);
    }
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
            menu.addItem (1, "Dodaj marker ovdje");
            menu.addItem (2, "Obrisi sve markere (Lazy)");
            const int position = xToSample ((float) e.x);
            menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(),
                                [this, position] (int result)
                                {
                                    if (result == 1) processor.addMarker (position);
                                    if (result == 2) processor.clearMarkers();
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
