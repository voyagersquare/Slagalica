#include "SliceEditor.h"
#include "SlagalicaLookAndFeel.h"

SliceEditor::SliceEditor (SlagalicaProcessor& p, int sliceIndex) : processor (p), slice (sliceIndex)
{
    auto ms = [] (double v) { return juce::String (v, v < 10.0 ? 1 : 0) + " ms"; };

    setupKnob (gain, "GAIN", -24.0, 12.0, 0.1, 0.0, [] (double v) { return (v > 0 ? "+" : "") + juce::String (v, 1) + " dB"; });
    setupKnob (pitch, "PITCH", -24.0, 24.0, 1.0, 0.0, [] (double v) { return (v > 0 ? "+" : "") + juce::String ((int) v) + " st"; });
    setupKnob (attack, "ATTACK", 0.0, 200.0, 0.1, 20.0, ms);
    setupKnob (decay, "DECAY", 0.0, 2000.0, 1.0, 200.0, [ms] (double v) { return v <= 0.0 ? juce::String ("OFF") : ms (v); });
    setupKnob (sustain, "SUSTAIN", 0.0, 100.0, 1.0, 0.0, [] (double v) { return juce::String ((int) v) + " %"; });
    setupKnob (release, "RELEASE", 1.0, 2000.0, 0.1, 100.0, ms);

    gain.slider.setTooltip ("Glasnoca ovog slicea");
    pitch.slider.setTooltip ("Pitch ovog slicea (dodaje se na pitch note)");
    attack.slider.setTooltip ("Attack ovog slicea");
    decay.slider.setTooltip ("Decay: koliko brzo zvuk pada na SUSTAIN razinu (OFF = bez decaya)");
    sustain.slider.setTooltip ("Razina nakon decaya dok nota traje");
    release.slider.setTooltip ("Release ovog slicea nakon kraja note");

    for (auto* b : { &reverseButton, &playButton, &resetButton })
    {
        b->setColour (juce::TextButton::buttonColourId, Colours::magenta);
        b->setColour (juce::TextButton::buttonOnColourId, Colours::magenta);
        b->setWantsKeyboardFocus (false);
        addAndMakeVisible (b);
    }

    reverseButton.setButtonText ("REVERSE");
    reverseButton.setTooltip ("Slice svira unatrag (nota s REVERSE onda svira naprijed)");
    reverseButton.setClickingTogglesState (true);
    reverseButton.onClick = [this] { store(); };

    playButton.setButtonText ("PLAY");
    playButton.onClick = [this] { processor.auditionSlice (slice); };

    resetButton.setButtonText ("RESET");
    resetButton.setTooltip ("Vrati zadane postavke ovog slicea");
    resetButton.onClick = [this]
    {
        processor.setSliceSettings (slice, {});
        loadValues();
    };

    loadValues();
    setSize (470, 200);
}

void SliceEditor::setupKnob (Knob& k, const juce::String& text, double min, double max, double interval, double skewMid,
                             std::function<juce::String (double)> toText)
{
    k.slider.setRange (min, max, interval);
    if (skewMid > min)
        k.slider.setSkewFactorFromMidPoint (skewMid);
    k.slider.textFromValueFunction = std::move (toText);
    k.slider.setColour (juce::Slider::rotarySliderFillColourId, Colours::magenta);
    k.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 64, 16);
    k.slider.setMouseDragSensitivity (180);
    k.slider.onValueChange = [this] { store(); };
    addAndMakeVisible (k.slider);

    k.label.setText (text, juce::dontSendNotification);
    k.label.setFont (SlagalicaLookAndFeel::titleFont (11.0f));
    k.label.setJustificationType (juce::Justification::centred);
    k.label.setColour (juce::Label::textColourId, Colours::text.withAlpha (0.75f));
    addAndMakeVisible (k.label);
}

void SliceEditor::loadValues()
{
    const juce::ScopedValueSetter<bool> svs (loading, true);
    const auto s = processor.getSliceSettings (slice);
    const auto& params = processor.apvts;

    gain.slider.setValue (s.gainDb, juce::dontSendNotification);
    pitch.slider.setValue (s.pitch, juce::dontSendNotification);
    // Attack and release show the global value until they are changed here.
    attack.slider.setValue (s.attackMs >= 0.0f ? s.attackMs : params.getRawParameterValue ("attack")->load(), juce::dontSendNotification);
    release.slider.setValue (s.releaseMs >= 0.0f ? s.releaseMs : params.getRawParameterValue ("release")->load(), juce::dontSendNotification);
    decay.slider.setValue (s.decayMs, juce::dontSendNotification);
    sustain.slider.setValue (s.sustain * 100.0f, juce::dontSendNotification);
    reverseButton.setToggleState (s.reverse, juce::dontSendNotification);

    for (auto* k : { &gain, &pitch, &attack, &decay, &sustain, &release })
        k->slider.updateText();
}

void SliceEditor::store()
{
    if (loading)
        return;

    auto s = processor.getSliceSettings (slice);
    const auto& params = processor.apvts;

    s.gainDb = (float) gain.slider.getValue();
    s.pitch = (int) pitch.slider.getValue();
    s.reverse = reverseButton.getToggleState();
    s.decayMs = (float) decay.slider.getValue();
    s.sustain = (float) sustain.slider.getValue() / 100.0f;

    // Only override attack / release once they differ from the global knobs.
    const float a = (float) attack.slider.getValue(), r = (float) release.slider.getValue();
    if (s.attackMs >= 0.0f || std::abs (a - params.getRawParameterValue ("attack")->load()) > 0.05f)
        s.attackMs = a;
    if (s.releaseMs >= 0.0f || std::abs (r - params.getRawParameterValue ("release")->load()) > 0.05f)
        s.releaseMs = r;

    processor.setSliceSettings (slice, s);
}

void SliceEditor::paint (juce::Graphics& g)
{
    auto title = getLocalBounds().removeFromTop (26).reduced (8, 0);
    SlagalicaLookAndFeel::drawGlowText (g, "SLICE " + juce::String (slice + 1).paddedLeft ('0', 2), title.toFloat(),
                                        juce::Justification::centredLeft, SlagalicaLookAndFeel::titleFont (14.0f), Colours::magenta);
}

void SliceEditor::resized()
{
    auto r = getLocalBounds().reduced (6);
    auto top = r.removeFromTop (26);
    resetButton.setBounds (top.removeFromRight (70).reduced (0, 1));
    top.removeFromRight (6);
    playButton.setBounds (top.removeFromRight (60).reduced (0, 1));
    top.removeFromRight (6);
    reverseButton.setBounds (top.removeFromRight (90).reduced (0, 1));

    r.removeFromTop (8);
    const int w = r.getWidth() / 6;
    for (auto* k : { &gain, &pitch, &attack, &decay, &sustain, &release })
    {
        auto col = r.removeFromLeft (w);
        k->label.setBounds (col.removeFromTop (16));
        k->slider.setBounds (col.withSizeKeepingCentre (w, juce::jmin (col.getHeight(), 100)));
    }
}

void SliceEditor::show (SlagalicaProcessor& p, int sliceIndex, juce::Component& from, juce::Rectangle<int> areaInFrom)
{
    auto* parent = from.getTopLevelComponent();
    const auto area = parent != nullptr ? parent->getLocalArea (&from, areaInFrom) : from.localAreaToGlobal (areaInFrom);
    juce::CallOutBox::launchAsynchronously (std::make_unique<SliceEditor> (p, sliceIndex), area, parent);
}
