#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "SampleData.h"
#include "SamplerEngine.h"
#include "Slicer.h"

class SlagalicaProcessor : public juce::AudioProcessor,
                           public juce::ChangeBroadcaster,
                           private juce::Timer
{
public:
    enum ChopMode { chopEqual = 0, chopLazy, chopTransient };

    SlagalicaProcessor();
    ~SlagalicaProcessor() override;

    //==============================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Slagalica"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==============================================================================
    // Message thread API used by the editor.
    juce::AudioProcessorValueTreeState apvts;

    std::shared_ptr<const Snapshot> getCurrent() const { return current; }

    bool loadFile (const juce::File& file, juce::String& error);
    juce::AudioFormatManager& getFormatManager() { return formatManager; }

    void rechop();
    void randomize();
    void setPattern (const Pattern& newPattern);

    void addMarker (int samplePosition);
    void moveMarker (int index, int samplePosition);
    void removeMarker (int index);
    void clearMarkers();
    void lazyTap();

    void auditionSlice (int slice);
    void playWholeSample();
    void stopAudition();

    void setPreviewing (bool shouldPreview);
    bool isPreviewing() const { return previewOn.load(); }
    double getPreviewBeat() const { return previewBeatForUI.load(); }

    double getPlayheadSample() const { return engine.playheadSample.load(); }
    int getPlayingSlice() const { return engine.playingSlice.load(); }
    double getHostBpm() const { return hostBpm.load(); }

    int getRootNote() const;
    int getBendRange() const;
    int getChopMode() const;
    int getMaxSlices() const;

    bool exportMidi (const juce::File& file) const;
    juce::File writeTempMidiFile() const;

    static juce::String noteName (int midiNote);

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    void publish (std::shared_ptr<const Snapshot> snapshot);
    void timerCallback() override;
    void remapPatternSlices (Snapshot& s) const;
    void setSliceStartsFromEdit (std::vector<int> starts);
    void rememberChopSettings();
    int minMarkerGap() const;

    std::shared_ptr<SampleData> readSample (juce::AudioFormatReader& reader, const juce::String& path) const;
    static juce::MemoryBlock encodeFlac (const SampleData& sample);

    //==============================================================================
    juce::AudioFormatManager formatManager;
    juce::Random random;

    // Message thread model.
    std::shared_ptr<const Snapshot> current;
    std::vector<int> lazyMarkers;

    // Hand-over to the audio thread.
    juce::SpinLock snapshotLock;
    std::shared_ptr<const Snapshot> liveSnapshot;
    std::shared_ptr<const Snapshot> audioSnapshot;   // audio thread only
    juce::CriticalSection graveyardLock;
    std::vector<std::shared_ptr<const Snapshot>> graveyard;

    // UI -> audio commands.
    struct Command
    {
        enum Type { auditionSlice, auditionRange, stopAudition };
        Type type = stopAudition;
        int a = 0, b = 0;
    };
    juce::AbstractFifo commandFifo { 64 };
    std::array<Command, 64> commands;
    void pushCommand (Command c);

    SamplerEngine engine;
    double currentSampleRate = 44100.0;

    std::atomic<bool> previewOn { false };
    bool wasPreviewing = false;
    double previewBeat = 0.0;
    std::atomic<double> previewBeatForUI { -1.0 };
    std::atomic<double> hostBpm { 120.0 };
    float currentBend = 0.0f;   // -1..1

    // Last chop / grid settings, to notice changes.
    int lastChopMode = -1, lastSlicesIndex = -1, lastBarsIndex = -1, lastGridIndex = -1;
    float lastSensitivity = -1.0f;

    std::atomic<float>* pChopMode = nullptr;
    std::atomic<float>* pSlices = nullptr;
    std::atomic<float>* pSensitivity = nullptr;
    std::atomic<float>* pBars = nullptr;
    std::atomic<float>* pGrid = nullptr;
    std::atomic<float>* pDensity = nullptr;
    std::atomic<float>* pRepeat = nullptr;
    std::atomic<float>* pPitchChance = nullptr;
    std::atomic<float>* pPitchRange = nullptr;
    std::atomic<float>* pGate = nullptr;
    std::atomic<float>* pVolume = nullptr;
    std::atomic<float>* pAttack = nullptr;
    std::atomic<float>* pRelease = nullptr;
    std::atomic<float>* pBendRange = nullptr;
    std::atomic<float>* pRootNote = nullptr;
    std::atomic<float>* pMono = nullptr;
    std::atomic<float>* pOneShot = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SlagalicaProcessor)
};
