#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <bitset>
#include "SampleData.h"
#include "SamplerEngine.h"
#include "Slicer.h"
#include "TimeStretch.h"
#include "KeyDetect.h"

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

    void rechop (bool makePatternIfEmpty = false);
    void randomize();
    // Pattern knobs change the current pattern live; this applies them now (e.g. after a note is reset to the knobs).
    void applyLiveKnobs();
    void variate();
    void setPattern (const Pattern& newPattern, bool addToHistory = true);
    void commitPatternToHistory();

    // Pattern history (undo / redo).
    void historyBack();
    void historyForward();
    bool canGoBack() const     { return historyIndex > 0; }
    bool canGoForward() const  { return historyIndex + 1 < (int) history.size(); }
    int getHistoryIndex() const { return historyIndex; }
    int getHistorySize() const  { return (int) history.size(); }

    // Pattern memory slots A-H.
    static constexpr int numSlots = 8;
    void storeSlot (int slot);
    void recallSlot (int slot);
    void clearSlot (int slot);
    bool isSlotFilled (int slot) const;

    // Locked steps keep their content (a note or a rest) when randomizing.
    void toggleStepLock (int step);
    void clearLocks();
    bool isStepLocked (int step) const;
    int getNumLockedSteps() const;

    void addMarker (int samplePosition);
    void moveMarker (int index, int samplePosition);
    void removeMarker (int index);
    void clearMarkers();
    // CLEAR: empties the piano roll. Equal mode keeps its slices; Lazy and Transient go back to 8 equal slices.
    void clearPatternAndSlices();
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

    // Time stretch: fits the whole sample to N bars at the host tempo.
    struct StretchInfo
    {
        bool busy = false;
        int mode = 0;
        int bars = 0;           // resolved (Auto picks one)
        double sourceBpm = 0.0; // tempo of the original if it is 'bars' long
        double targetBpm = 0.0;
        double ratio = 1.0;
    };
    StretchInfo getStretchInfo() const;
    void requestStretch();

    bool exportMidi (const juce::File& file) const;
    juce::File writeTempMidiFile() const;

    // Audio export: the pattern (or song) rendered to a seamless loop.
    juce::AudioBuffer<float> renderPatternAudio (double sampleRate) const;
    bool exportWav (const juce::File& file) const;
    juce::File writeTempWavFile() const;

    // Per-slice sound settings.
    SliceSettings getSliceSettings (int slice) const { return current->settingsFor (slice); }
    void setSliceSettings (int slice, const SliceSettings& settings);
    void resetAllSliceSettings();

    // Song mode: memory slots played in the order of the chain, e.g. "AABA".
    void setSongMode (bool shouldBeOn);
    bool isSongMode() const { return songMode; }
    void setSongChain (const juce::String& chain);
    juce::String getSongChain() const { return songChain; }
    juce::String getSongPosition() const;   // e.g. "B 2/4" while the preview plays a song

    int getScale() const;

    // Keys: the whole sample is moved from SAMPLE KEY to SONG KEY (nearest way, -6..+5 semitones).
    int getKeyTranspose() const;
    // Finds the sample's key and sets SAMPLE KEY (and SCALE to Major / Minor if it was Chromatic).
    KeyDetect::Result detectSampleKey();
    KeyDetect::Result getLastDetectedKey() const { return lastDetectedKey; }

    static juce::String noteName (int midiNote);

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    void publish (std::shared_ptr<const Snapshot> snapshot);
    void timerCallback() override;
    void remapPatternSlices (Snapshot& s) const;
    void setSliceStartsFromEdit (std::vector<int> starts);
    void rememberChopSettings();
    int minMarkerGap() const;
    GeneratorSettings currentGeneratorSettings() const;
    void makePattern (float mutate);
    void applyPattern (const Pattern& pattern, bool addToHistory);
    void pushHistory (const Pattern& pattern);
    void resizeLocks (int numSteps);
    void rebuildSong();
    std::vector<std::pair<juce::String, float>> currentKnobValues() const;
    SamplerEngine::Settings engineSettings() const;

    void applyStretchResult (std::shared_ptr<juce::AudioBuffer<float>> result, const juce::AudioBuffer<float>* source,
                             std::shared_ptr<const juce::AudioBuffer<float>> sourceOwner, int mode, double ratio);
    int resolveStretchBars (double originalSeconds, double bpm) const;

    std::shared_ptr<SampleData> readSample (juce::AudioFormatReader& reader, const juce::String& path) const;
    static juce::MemoryBlock encodeFlac (const juce::AudioBuffer<float>& audio, double sampleRate);

    //==============================================================================
    juce::AudioFormatManager formatManager;
    juce::Random random;

    // Message thread model.
    std::shared_ptr<const Snapshot> current;
    std::vector<int> lazyMarkers;
    std::vector<char> lockedSteps;
    std::vector<Pattern> history;
    int historyIndex = -1;
    std::array<Pattern, numSlots> slots;
    std::array<bool, numSlots> slotFilled {};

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
    // Host sync: the preview starts and stops with the DAW transport.
    bool wasHostPlaying = false;
    bool autoPreview = false;            // started by the DAW's play button
    std::bitset<128> previewHeld;        // keys the preview is holding
    std::atomic<float>* pHostSync = nullptr;
    double previewBeat = 0.0;
    std::atomic<double> previewBeatForUI { -1.0 };
    std::atomic<double> hostBpm { 120.0 };
    float currentBend = 0.0f;   // -1..1

    // Per-note controllers from the DAW (see PatternTools::Controllers).
    bool hostReverse = false;
    float hostProbability = 1.0f, hostOffset = 0.0f;
    int hostStutter = 0;
    juce::Random audioRandom;

    std::vector<std::pair<juce::String, float>> lastLiveKnobs;
    bool liveHistoryPending = false;
    int liveQuietTicks = 0;

    bool songMode = false;
    juce::String songChain { "AB" };

    // Time stretch runs on a background thread.
    juce::ThreadPool stretchPool { juce::ThreadPoolOptions{}.withNumberOfThreads (1).withThreadName ("Slagalica stretch") };
    std::atomic<int> stretchGeneration { 0 };
    bool stretchBusy = false;
    int lastStretchMode = 0, lastStretchBarsIndex = 0, bpmStableTicks = 0;
    double lastStretchBpm = 0.0, pendingBpm = 0.0;

    // Last chop / grid settings, to notice changes.
    int lastChopMode = -1, lastSlicesIndex = -1, lastBarsIndex = -1, lastGridIndex = -1, lastCycleIndex = -1;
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
    std::atomic<float>* pSwing = nullptr;
    std::atomic<float>* pStretchMode = nullptr;
    std::atomic<float>* pStretchBars = nullptr;
    std::atomic<float>* pHumanize = nullptr;
    std::atomic<float>* pRatchet = nullptr;
    std::atomic<float>* pVariation = nullptr;
    std::atomic<float>* pVolume = nullptr;
    std::atomic<float>* pAttack = nullptr;
    std::atomic<float>* pRelease = nullptr;
    std::atomic<float>* pBendRange = nullptr;
    std::atomic<float>* pRootNote = nullptr;
    std::atomic<float>* pMono = nullptr;
    std::atomic<float>* pOneShot = nullptr;
    std::atomic<float>* pPlayThru = nullptr;
    std::atomic<float>* pReverse = nullptr;
    std::atomic<float>* pProbability = nullptr;
    std::atomic<float>* pOffset = nullptr;
    std::atomic<float>* pStutter = nullptr;
    std::atomic<float>* pScale = nullptr;
    std::atomic<float>* pCycle = nullptr;
    std::atomic<float>* pSampleKey = nullptr;
    std::atomic<float>* pSongKey = nullptr;
    KeyDetect::Result lastDetectedKey;

    JUCE_DECLARE_WEAK_REFERENCEABLE (SlagalicaProcessor)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SlagalicaProcessor)
};
