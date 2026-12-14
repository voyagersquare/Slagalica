#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "UI/SlagalicaLookAndFeel.h"
#include "UI/WaveformView.h"
#include "UI/PianoRoll.h"
#include "UI/DragMidiButton.h"

// A button that also reacts to a right-click (used for the pattern memory slots).
class SlotButton : public juce::TextButton
{
public:
    std::function<void()> onRightClick;

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) { if (onRightClick) onRightClick(); return; }
        TextButton::mouseDown (e);
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) return;
        TextButton::mouseUp (e);
    }
};

// Thin CRT scanlines drawn over the whole interface. Does not take mouse clicks.
class ScanlineOverlay : public juce::Component
{
public:
    ScanlineOverlay() { setInterceptsMouseClicks (false, false); }

    void paint (juce::Graphics& g) override
    {
        g.setColour (juce::Colours::black.withAlpha (0.16f));
        const auto clip = g.getClipBounds();
        for (int y = clip.getY() - clip.getY() % 3; y < clip.getBottom(); y += 3)
            g.fillRect (clip.getX(), y, clip.getWidth(), 1);
    }
};

// The whole user interface, laid out at a fixed design size.
// The editor scales it to the window size.
class MainView : public juce::Component,
                 public juce::FileDragAndDropTarget,
                 private juce::ChangeListener,
                 private juce::Timer
{
public:
    static constexpr int designWidth = 1360;
    static constexpr int designHeight = 940;

    explicit MainView (SlagalicaProcessor& p);
    ~MainView() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    void mouseDown (const juce::MouseEvent&) override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int, int) override;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    struct Knob
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        juce::Label label;
        std::unique_ptr<SliderAttachment> attachment;
    };

    struct Choice
    {
        juce::ComboBox box;
        juce::Label label;
        std::unique_ptr<ComboAttachment> attachment;
    };

    void setupKnob (Knob&, const juce::String& paramId, const juce::String& text, const juce::String& tooltip,
                    juce::Colour neon = Colours::cyan);
    void setupChoice (Choice&, const juce::String& paramId, const juce::String& text, const juce::String& tooltip);
    void setupButton (juce::TextButton&, const juce::String& text, const juce::String& tooltip);
    static void placeKnob (Knob&, juce::Rectangle<int> area);
    static void placeChoice (Choice&, juce::Rectangle<int> area);

    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    void refreshAll();
    void loadFile (const juce::File& file);
    void openLoadDialog();
    void openSaveMidiDialog();
    void openSaveWavDialog();
    void togglePlaySample();

    SlagalicaProcessor& processor;

    // Header
    juce::TextButton loadButton, previewButton, saveMidiButton, syncButton;
    std::unique_ptr<ButtonAttachment> syncAttachment;
    juce::Label fileLabel, infoLabel;
    DragMidiButton dragButton, dragWavButton;

    // Sample
    WaveformView waveform;

    // Time stretch (bottom row of the sample panel)
    Choice stretchMode, stretchBars;
    juce::Label stretchTitle, stretchInfo;
    juce::Rectangle<int> stretchRow;
    juce::String lastStretchText;
    void updateStretchInfo();

    // Chop
    Choice chopMode, slices;
    Knob sensitivity;
    juce::TextButton playSampleButton, tapButton, clearButton;

    // Pattern
    Choice bars, grid, scale, cycle, sampleKey, songKey;
    juce::TextButton keyAutoButton;
    void updateKeyLabels();
    Knob density, repeat, pitchChance, pitchRange, gate, swing, humanize, ratchet, reverse, probability, offset, stutter;

    // Pattern toolbar (above the piano roll)
    juce::TextButton randomizeButton, variateButton, undoButton, redoButton, unlockButton;
    juce::Slider variationAmount { juce::Slider::LinearBar, juce::Slider::TextBoxLeft };
    std::unique_ptr<SliderAttachment> variationAttachment;
    juce::Label historyLabel, memoryLabel, songLabel;
    juce::TextButton songButton;
    juce::TextEditor songChain;
    std::array<SlotButton, SlagalicaProcessor::numSlots> slotButtons;
    void showSlotMenu (int slot);

    // Sampler
    Knob volume, attack, release, bendRange, rootNote;
    juce::TextButton monoButton, oneShotButton, thruButton;
    std::unique_ptr<ButtonAttachment> monoAttachment, oneShotAttachment, thruAttachment;

    // Piano roll
    juce::Viewport rollViewport;
    PianoRoll pianoRoll;

    ScanlineOverlay scanlines;
    juce::Rectangle<int> sliceHintArea;
    juce::Rectangle<int> headerArea, samplePanel, chopPanel, patternPanel, samplerPanel, rollPanel, toolbarArea;
    std::unique_ptr<juce::FileChooser> chooser;
    bool playingSample = false;
    bool focusGrabbed = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainView)
};

class SlagalicaEditor : public juce::AudioProcessorEditor
{
public:
    explicit SlagalicaEditor (SlagalicaProcessor&);
    ~SlagalicaEditor() override;

    void resized() override;

private:
    SlagalicaLookAndFeel lookAndFeel;
    juce::TooltipWindow tooltips { this, 600 };
    std::unique_ptr<MainView> view;   // made after the look-and-feel is set

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SlagalicaEditor)
};
