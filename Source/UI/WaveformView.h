#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

// Shows the sample with its slices. Click a slice to hear it, drag a marker to
// move it, double-click to add a marker, right-click a marker to remove it.
class WaveformView : public juce::Component
{
public:
    explicit WaveformView (SlagalicaProcessor& p);

    void refresh();
    void updatePlayhead();

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    void rebuildPeaks();
    juce::Rectangle<int> getWaveArea() const;
    float sampleToX (double sample) const;
    int xToSample (float x) const;
    int markerAt (float x) const;
    int sliceAt (int sample) const;

    SlagalicaProcessor& processor;
    std::shared_ptr<const Snapshot> snap;
    const SampleData* peaksSource = nullptr;
    std::vector<std::pair<float, float>> peaks;
    juce::Path wavePath;

    int draggingMarker = -1;
    double lastPlayhead = -1.0;
    int lastPlayingSlice = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WaveformView)
};
