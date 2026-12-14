#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
const juce::StringArray sliceCountNames { "2", "4", "8", "16", "32", "64" };
const int sliceCounts[] = { 2, 4, 8, 16, 32, 64 };

juce::String joinInts (const std::vector<int>& values)
{
    juce::StringArray parts;
    for (auto v : values)
        parts.add (juce::String (v));
    return parts.joinIntoString (",");
}

std::vector<int> splitInts (const juce::String& text)
{
    std::vector<int> values;
    for (auto& part : juce::StringArray::fromTokens (text, ",", {}))
        if (part.trim().isNotEmpty())
            values.push_back (part.getIntValue());
    return values;
}
}

SlagalicaProcessor::SlagalicaProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    formatManager.registerBasicFormats();

    pChopMode    = apvts.getRawParameterValue ("chopMode");
    pSlices      = apvts.getRawParameterValue ("slices");
    pSensitivity = apvts.getRawParameterValue ("sensitivity");
    pBars        = apvts.getRawParameterValue ("bars");
    pGrid        = apvts.getRawParameterValue ("grid");
    pDensity     = apvts.getRawParameterValue ("density");
    pRepeat      = apvts.getRawParameterValue ("repeat");
    pPitchChance = apvts.getRawParameterValue ("pitchChance");
    pPitchRange  = apvts.getRawParameterValue ("pitchRange");
    pGate        = apvts.getRawParameterValue ("gate");
    pSwing       = apvts.getRawParameterValue ("swing");
    pStretchMode = apvts.getRawParameterValue ("stretchMode");
    pStretchBars = apvts.getRawParameterValue ("stretchBars");
    pHumanize    = apvts.getRawParameterValue ("humanize");
    pRatchet     = apvts.getRawParameterValue ("ratchet");
    pVariation   = apvts.getRawParameterValue ("variation");
    pVolume      = apvts.getRawParameterValue ("volume");
    pAttack      = apvts.getRawParameterValue ("attack");
    pRelease     = apvts.getRawParameterValue ("release");
    pBendRange   = apvts.getRawParameterValue ("bendRange");
    pRootNote    = apvts.getRawParameterValue ("rootNote");
    pMono        = apvts.getRawParameterValue ("mono");
    pOneShot     = apvts.getRawParameterValue ("oneShot");
    pPlayThru    = apvts.getRawParameterValue ("playThru");
    pReverse     = apvts.getRawParameterValue ("reverse");
    pProbability = apvts.getRawParameterValue ("probability");
    pOffset      = apvts.getRawParameterValue ("offset");
    pStutter     = apvts.getRawParameterValue ("stutter");
    pScale       = apvts.getRawParameterValue ("scale");
    pCycle       = apvts.getRawParameterValue ("cycle");
    pSampleKey   = apvts.getRawParameterValue ("sampleKey");
    pSongKey     = apvts.getRawParameterValue ("songKey");
    pHostSync    = apvts.getRawParameterValue ("hostSync");

    publish (std::make_shared<Snapshot>());
    rememberChopSettings();
    startTimer (100);
}

SlagalicaProcessor::~SlagalicaProcessor()
{
    stopTimer();
    ++stretchGeneration;   // makes a running stretch stop early
    stretchPool.removeAllJobs (true, 10000);
}

juce::AudioProcessorValueTreeState::ParameterLayout SlagalicaProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto percent = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + " %"; });
    auto ms = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, v < 10.0f ? 1 : 0) + " ms"; });
    auto db = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " dB"; });

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "chopMode", 1 }, "Chop Mode",
                                                        StringArray { "Equal", "Lazy", "Transient" }, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "slices", 1 }, "Slices", sliceCountNames, 3));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "sensitivity", 1 }, "Sensitivity",
                                                       NormalisableRange<float> (0.0f, 100.0f, 1.0f), 50.0f, percent));

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "bars", 1 }, "Bars", PatternTools::barNames(), 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "grid", 1 }, "Grid", PatternTools::gridNames(), 2));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "density", 1 }, "Density",
                                                       NormalisableRange<float> (0.0f, 100.0f, 1.0f), 75.0f, percent));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "repeat", 1 }, "Repeat",
                                                       NormalisableRange<float> (0.0f, 100.0f, 1.0f), 15.0f, percent));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "pitchChance", 1 }, "Pitch Chance",
                                                       NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f, percent));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { "pitchRange", 1 }, "Pitch Range", 1, 24, 12,
                                                     AudioParameterIntAttributes().withLabel ("st")));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "gate", 1 }, "Gate",
                                                       NormalisableRange<float> (10.0f, 100.0f, 1.0f), 100.0f, percent));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "swing", 1 }, "Swing",
                                                       NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f, percent));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "humanize", 1 }, "Humanize",
                                                       NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f, percent));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "ratchet", 1 }, "Ratchet",
                                                       NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f, percent));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "reverse", 1 }, "Reverse Chance",
                                                       NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f, percent));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "probability", 1 }, "Probability Amount",
                                                       NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f, percent));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "offset", 1 }, "Start Offset Chance",
                                                       NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f, percent));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "stutter", 1 }, "Stutter Chance",
                                                       NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f, percent));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "scale", 1 }, "Scale", PatternTools::scaleNames(), 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "cycle", 1 }, "Polymeter", PatternTools::cycleNames(), 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "sampleKey", 1 }, "Sample Key", KeyDetect::keyNames(), 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "songKey", 1 }, "Song Key", KeyDetect::keyNames(), 0));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "variation", 1 }, "Variation",
                                                       NormalisableRange<float> (1.0f, 100.0f, 1.0f), 25.0f, percent));

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "stretchMode", 1 }, "Stretch Mode", TimeStretch::modeNames(), 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "stretchBars", 1 }, "Stretch Bars", TimeStretch::barNames(), 0));

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "volume", 1 }, "Volume",
                                                       NormalisableRange<float> (-48.0f, 6.0f, 0.1f), 0.0f, db));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "attack", 1 }, "Attack",
                                                       NormalisableRange<float> (0.0f, 200.0f, 0.1f, 0.4f), 1.0f, ms));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "release", 1 }, "Release",
                                                       NormalisableRange<float> (1.0f, 2000.0f, 0.1f, 0.35f), 20.0f, ms));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { "bendRange", 1 }, "Bend Range", 1, 48, 24,
                                                     AudioParameterIntAttributes().withLabel ("st")));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { "rootNote", 1 }, "Root Note", 0, 127, 36,
                                                     AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int)
                                                     {
                                                         return SlagalicaProcessor::noteName (v);
                                                     })));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "mono", 1 }, "Mono", true));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "oneShot", 1 }, "One Shot", false));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "playThru", 1 }, "Play Through", true));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "hostSync", 1 }, "Host Sync", true));

    return layout;
}

juce::String SlagalicaProcessor::noteName (int midiNote)
{
    // C3 = 60, the naming used by FL Studio, Cubase and many other DAWs.
    return juce::MidiMessage::getMidiNoteName (midiNote, true, true, 3);
}

int SlagalicaProcessor::getRootNote() const   { return juce::jlimit (0, 127, (int) pRootNote->load()); }
int SlagalicaProcessor::getBendRange() const  { return juce::jlimit (1, 48, (int) pBendRange->load()); }
int SlagalicaProcessor::getChopMode() const   { return juce::jlimit (0, 2, (int) pChopMode->load()); }
int SlagalicaProcessor::getScale() const      { return (int) pScale->load(); }

int SlagalicaProcessor::getKeyTranspose() const
{
    const int up = ((((int) pSongKey->load() - (int) pSampleKey->load()) % 12) + 12) % 12;
    return up >= 6 ? up - 12 : up;   // C -> A is -3, not +9
}

KeyDetect::Result SlagalicaProcessor::detectSampleKey()
{
    lastDetectedKey = {};
    const auto sample = current->sample;
    if (sample == nullptr)
        return lastDetectedKey;

    lastDetectedKey = KeyDetect::detect (sample->getOriginal(), sample->sampleRate);
    if (! lastDetectedKey.valid)
        return lastDetectedKey;

    if (auto* p = apvts.getParameter ("sampleKey"))
        p->setValueNotifyingHost (p->convertTo0to1 ((float) lastDetectedKey.tonic));

    if (getScale() == 0)
        if (auto* p = apvts.getParameter ("scale"))
            p->setValueNotifyingHost (p->convertTo0to1 (lastDetectedKey.minor ? 2.0f : 1.0f));

    sendChangeMessage();
    return lastDetectedKey;
}

SamplerEngine::Settings SlagalicaProcessor::engineSettings() const
{
    SamplerEngine::Settings settings;
    settings.gain = juce::Decibels::decibelsToGain (pVolume->load(), -48.0f);
    settings.attackMs = pAttack->load();
    settings.releaseMs = pRelease->load();
    settings.mono = pMono->load() > 0.5f;
    settings.oneShot = pOneShot->load() > 0.5f;
    settings.playThrough = pPlayThru->load() > 0.5f;
    return settings;
}

namespace
{
// How a note plays: the note's own expression combined with its slice settings.
SamplerEngine::NoteParams makeNoteParams (const Snapshot& snap, int slice, float semitones, float velocity,
                                          bool reverse, float offset, int stutter, double bpm)
{
    const auto ss = snap.settingsFor (slice);
    SamplerEngine::NoteParams p;
    p.semitones = semitones + (float) ss.pitch;
    p.velocity = velocity;
    p.reverse = reverse != ss.reverse;
    p.startOffset = offset;

    if (stutter > 0 && snap.sample != nullptr)
    {
        const double seconds = PatternTools::stutterBeats (stutter) * 60.0 / juce::jmax (20.0, bpm);
        p.loopSamples = (int) (seconds * snap.sample->sampleRate * std::pow (2.0, p.semitones / 12.0));
    }

    p.gain = juce::Decibels::decibelsToGain (ss.gainDb, -60.0f);
    p.attackMs = ss.attackMs;
    p.decayMs = ss.decayMs;
    p.sustain = ss.sustain;
    p.releaseMs = ss.releaseMs;
    return p;
}
}
int SlagalicaProcessor::getMaxSlices() const  { return juce::jlimit (1, Slicer::maxSlices, 128 - getRootNote()); }

//==============================================================================
bool SlagalicaProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void SlagalicaProcessor::prepareToPlay (double sampleRate, int)
{
    currentSampleRate = sampleRate;
    engine.prepare (sampleRate);
    previewBeat = 0.0;
    wasPreviewing = false;
}

void SlagalicaProcessor::pushCommand (Command c)
{
    const auto scope = commandFifo.write (1);
    if (scope.blockSize1 > 0)
        commands[(size_t) scope.startIndex1] = c;
    else if (scope.blockSize2 > 0)
        commands[(size_t) scope.startIndex2] = c;
}

void SlagalicaProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    buffer.clear();

    {
        const juce::SpinLock::ScopedTryLockType lock (snapshotLock);
        if (lock.isLocked() && audioSnapshot != liveSnapshot)
            audioSnapshot = liveSnapshot;
    }

    if (audioSnapshot == nullptr)
    {
        midi.clear();
        return;
    }

    const Snapshot& snap = *audioSnapshot;
    engine.setSample (snap.sample.get());

    engine.setSettings (engineSettings());

    const int rootNote = getRootNote();
    const int bendRange = getBendRange();

    // Host transport.
    double bpm = 120.0;
    bool hostPlaying = false;
    double hostPpq = 0.0;
    bool hasPpq = false;

    if (auto* hostPlayHead = getPlayHead())
    {
        if (auto pos = hostPlayHead->getPosition())
        {
            if (auto b = pos->getBpm())
                bpm = juce::jlimit (20.0, 999.0, *b);

            hostPlaying = pos->getIsPlaying();

            if (auto ppq = pos->getPpqPosition())
            {
                hostPpq = *ppq;
                hasPpq = true;
            }
        }
    }
    hostBpm = bpm;

    // Commands from the editor.
    while (commandFifo.getNumReady() > 0)
    {
        Command c;
        {
            const auto scope = commandFifo.read (1);
            c = scope.blockSize1 > 0 ? commands[(size_t) scope.startIndex1] : commands[(size_t) scope.startIndex2];
        }

        if (c.type == Command::auditionSlice)
            engine.startVoice (SamplerEngine::auditionTag, c.a, snap.sliceRange (c.a), 0.0f, 0.9f);
        else if (c.type == Command::auditionRange)
            engine.startVoice (SamplerEngine::auditionTag, -1, { c.a, c.b }, 0.0f, 0.9f);
        else
            engine.releaseTag (SamplerEngine::auditionTag);
    }

    // Internal pattern preview, as note events with sample offsets.
    struct PreviewEvent { int offset; bool isOn; int note; const PatternNote* src; int velocity; };
    std::array<PreviewEvent, 512> previewEvents;
    int numPreviewEvents = 0;

    // Host sync: the DAW's play button starts the preview and its stop button stops it.
    if (pHostSync->load() > 0.5f)
    {
        if (hostPlaying && ! wasHostPlaying)
        {
            autoPreview = true;
            previewOn = true;
        }
        else if (! hostPlaying && wasHostPlaying)
        {
            autoPreview = false;
            previewOn = false;
        }
    }
    else
    {
        autoPreview = false;
    }
    wasHostPlaying = hostPlaying;

    // A MIDI clip on the track already plays the pattern: the automatic preview gives way.
    if (autoPreview)
        for (const auto m : midi)
            if (m.getMessage().isNoteOn())
            {
                autoPreview = false;
                previewOn = false;
                break;
            }

    const Pattern& play = snap.playPattern();
    const bool previewNow = previewOn.load() && snap.numSlices() > 0 && ! play.notes.empty();

    if (previewNow)
    {
        const double length = play.lengthBeats();

        if (! wasPreviewing)
            previewBeat = 0.0;

        if (hostPlaying && hasPpq)
            previewBeat = std::fmod (std::fmod (hostPpq, length) + length, length);

        const double beatsPerSample = bpm / 60.0 / currentSampleRate;
        const float swing = pSwing->load() / 100.0f;
        const double step = play.stepBeats;
        const double b0 = previewBeat;
        const double b1 = b0 + numSamples * beatsPerSample;

        auto collect = [&] (double from, double to, double shift)
        {
            for (const auto& n : play.notes)
            {
                const int note = rootNote + (n.slice % snap.numSlices());
                if (note > 127)
                    continue;

                PatternTools::forEachHit (n, step, [&] (double hitStart, double hitLength, int velocity)
                {
                    auto addEvent = [&] (double beat, bool isOn)
                    {
                        if (beat < from || beat >= to || numPreviewEvents >= (int) previewEvents.size())
                            return;

                        const int offset = juce::jlimit (0, numSamples - 1, (int) ((beat + shift - b0) / beatsPerSample));
                        previewEvents[(size_t) numPreviewEvents++] = { offset, isOn, note, &n, velocity };
                    };

                    double end = PatternTools::swingBeat (juce::jmin (length, hitStart + hitLength), step, swing);
                    if (end >= length)
                        end -= length;

                    addEvent (PatternTools::swingBeat (hitStart, step, swing), true);
                    addEvent (end, false);
                });
            }
        };

        if (b1 <= length)
        {
            collect (b0, b1, 0.0);
        }
        else
        {
            collect (b0, length, 0.0);
            collect (0.0, b1 - length, length);
        }

        std::sort (previewEvents.begin(), previewEvents.begin() + numPreviewEvents,
                   [] (const PreviewEvent& a, const PreviewEvent& b)
                   {
                       if (a.offset != b.offset)
                           return a.offset < b.offset;
                       return ! a.isOn && b.isOn;   // note-offs first
                   });

        previewBeat = std::fmod (b1, length);
        previewBeatForUI = previewBeat;
    }
    else
    {
        if (wasPreviewing)
        {
            // Release only what the preview holds, so notes from the DAW keep sounding.
            for (int key = 0; key < 128; ++key)
                if (previewHeld[(size_t) key])
                    engine.releaseTag (key);
            previewHeld.reset();
        }

        previewBeatForUI = -1.0;
    }

    wasPreviewing = previewNow;

    // Render, handling host MIDI and preview events sample-accurately.
    const float keyTranspose = (float) getKeyTranspose();
    auto handleNoteOn = [&] (int note, float semitones, float velocity, bool reverse, float probability, float offset, int stutter)
    {
        semitones += keyTranspose;
        const int slice = note - rootNote;
        if (slice < 0 || slice >= snap.numSlices())
            return;

        if (probability < 0.999f && audioRandom.nextFloat() >= probability)
            return;   // this time the note stays silent

        engine.startVoice (note, slice, snap.sliceRange (slice),
                           makeNoteParams (snap, slice, semitones, velocity, reverse, offset, stutter, bpm));
    };

    auto hostIt = midi.cbegin();
    int previewIndex = 0;
    int position = 0;

    for (;;)
    {
        const int hostTime = hostIt != midi.cend() ? (*hostIt).samplePosition : std::numeric_limits<int>::max();
        const int previewTime = previewIndex < numPreviewEvents ? previewEvents[(size_t) previewIndex].offset
                                                                : std::numeric_limits<int>::max();

        if (hostTime == std::numeric_limits<int>::max() && previewTime == std::numeric_limits<int>::max())
            break;

        const int eventTime = juce::jlimit (position, numSamples, juce::jmin (hostTime, previewTime));
        if (eventTime > position)
        {
            engine.render (buffer, position, eventTime - position);
            position = eventTime;
        }

        if (previewTime <= hostTime)
        {
            const auto& e = previewEvents[(size_t) previewIndex++];
            if (e.isOn)
            {
                handleNoteOn (e.note, (float) juce::jlimit (-bendRange, bendRange, e.src->pitch), e.velocity / 127.0f,
                              e.src->reverse, e.src->probability, e.src->startOffset, e.src->stutter);
                previewHeld.set ((size_t) juce::jlimit (0, 127, e.note));
            }
            else
            {
                engine.releaseTag (e.note);
                previewHeld.reset ((size_t) juce::jlimit (0, 127, e.note));
            }
        }
        else
        {
            const auto msg = (*hostIt).getMessage();
            ++hostIt;

            if (msg.isNoteOn())
                handleNoteOn (msg.getNoteNumber(), currentBend * (float) bendRange, msg.getFloatVelocity(),
                              hostReverse, hostProbability, hostOffset, hostStutter);
            else if (msg.isController() && msg.getControllerNumber() == PatternTools::ccReverse)
                hostReverse = msg.getControllerValue() >= 64;
            else if (msg.isController() && msg.getControllerNumber() == PatternTools::ccProbability)
                hostProbability = msg.getControllerValue() / 127.0f;
            else if (msg.isController() && msg.getControllerNumber() == PatternTools::ccOffset)
                hostOffset = juce::jmin (0.9f, msg.getControllerValue() / 127.0f);
            else if (msg.isController() && msg.getControllerNumber() == PatternTools::ccStutter)
                hostStutter = juce::jlimit (0, 3, msg.getControllerValue());
            else if (msg.isNoteOff())
                engine.releaseTag (msg.getNoteNumber());
            else if (msg.isPitchWheel())
                currentBend = juce::jlimit (-1.0f, 1.0f, (msg.getPitchWheelValue() - 8192) / 8192.0f);
            else if (msg.isAllNotesOff() || msg.isAllSoundOff())
                engine.releaseAll (true);
        }
    }

    if (position < numSamples)
        engine.render (buffer, position, numSamples - position);

    midi.clear();
}

//==============================================================================
void SlagalicaProcessor::publish (std::shared_ptr<const Snapshot> snapshot)
{
    current = snapshot;

    {
        const juce::SpinLock::ScopedLockType lock (snapshotLock);
        std::swap (liveSnapshot, snapshot);
    }

    // The old snapshot may still be in use by the audio thread; free it later
    // on the message thread.
    const juce::ScopedLock sl (graveyardLock);
    if (snapshot != nullptr)
        graveyard.push_back (std::move (snapshot));
}

void SlagalicaProcessor::timerCallback()
{
    {
        const juce::ScopedLock sl (graveyardLock);
        graveyard.erase (std::remove_if (graveyard.begin(), graveyard.end(),
                                         [] (const std::shared_ptr<const Snapshot>& s) { return s.use_count() <= 1; }),
                         graveyard.end());
    }

    // Time stretch: follow the stretch controls and the host tempo.
    {
        const int sMode = (int) pStretchMode->load();
        const int sBars = (int) pStretchBars->load();
        const double bpm = hostBpm.load();

        if (sMode != lastStretchMode || sBars != lastStretchBarsIndex)
        {
            requestStretch();
        }
        else if (sMode != TimeStretch::off && current->sample != nullptr && std::abs (bpm - lastStretchBpm) > 0.01)
        {
            // Wait until the tempo stops moving before stretching again.
            if (std::abs (bpm - pendingBpm) < 1.0e-6)
            {
                if (++bpmStableTicks >= 3)
                    requestStretch();
            }
            else
            {
                pendingBpm = bpm;
                bpmStableTicks = 0;
            }
        }
    }

    const int mode = getChopMode();
    const int slicesIndex = (int) pSlices->load();
    const float sensitivity = pSensitivity->load();
    const int barsIndex = (int) pBars->load();
    const int gridIndex = (int) pGrid->load();
    const int cycleIndex = (int) pCycle->load();

    bool needsChop = mode != lastChopMode;
    if (mode == chopEqual && slicesIndex != lastSlicesIndex) needsChop = true;
    if (mode == chopTransient && std::abs (sensitivity - lastSensitivity) > 0.01f) needsChop = true;

    const bool needsPattern = barsIndex != lastBarsIndex || gridIndex != lastGridIndex || cycleIndex != lastCycleIndex;

    if (needsChop)
        rechop();   // also remembers the settings

    if (needsPattern)
    {
        lastBarsIndex = barsIndex;
        lastGridIndex = gridIndex;
        lastCycleIndex = cycleIndex;
        std::fill (lockedSteps.begin(), lockedSteps.end(), 0);   // old locks do not fit the new grid

        if (current->numSlices() > 0 && ! current->pattern.notes.empty())
        {
            randomize();
        }
        else
        {
            // An empty piano roll stays empty, just with the new length / grid.
            Pattern empty;
            empty.bars = PatternTools::barsFromIndex (barsIndex);
            empty.stepBeats = PatternTools::gridStepBeats (gridIndex);
            empty.cycleSteps = PatternTools::cycleFromIndex (cycleIndex);
            applyPattern (empty, true);
        }
    }
    else if (currentKnobValues() != lastLiveKnobs)
    {
        applyLiveKnobs();
    }
    else if (liveHistoryPending && ++liveQuietTicks >= 6)
    {
        // The knobs stopped moving: the result goes into the history (undo).
        liveHistoryPending = false;
        pushHistory (current->pattern);
        sendChangeMessage();
    }
}

void SlagalicaProcessor::rememberChopSettings()
{
    lastChopMode = getChopMode();
    lastSlicesIndex = (int) pSlices->load();
    lastSensitivity = pSensitivity->load();
    lastBarsIndex = (int) pBars->load();
    lastGridIndex = (int) pGrid->load();
    lastCycleIndex = (int) pCycle->load();
    lastLiveKnobs = currentKnobValues();
}

int SlagalicaProcessor::minMarkerGap() const
{
    if (current->sample == nullptr)
        return 64;
    return juce::jmax (64, (int) (0.01 * current->sample->sampleRate));
}

void SlagalicaProcessor::remapPatternSlices (Snapshot& s) const
{
    const int count = s.numSlices();
    if (count <= 0)
        return;

    for (auto& n : s.pattern.notes)
        n.slice = n.slice % count;

    // Live notes spread over the new number of slices.
    auto settings = currentGeneratorSettings();
    settings.numSlices = count;
    PatternTools::applySettings (s.pattern, settings, lockedSteps);
}

void SlagalicaProcessor::rechop (bool makePatternIfEmpty)
{
    const int mode = getChopMode();
    auto s = std::make_shared<Snapshot> (*current);

    if (s->sample != nullptr)
    {
        const auto& sample = *s->sample;

        switch (mode)
        {
            case chopEqual:
                s->sliceStarts = Slicer::equal (sample.getNumSamples(),
                                                sliceCounts[juce::jlimit (0, 5, (int) pSlices->load())]);
                break;

            case chopTransient:
                s->sliceStarts = Slicer::transients (sample.buffer, sample.sampleRate,
                                                     pSensitivity->load() / 100.0f, getMaxSlices());
                break;

            case chopLazy:
            default:
                if (lazyMarkers.empty())
                    lazyMarkers = s->sliceStarts.empty() ? std::vector<int> { 0 } : s->sliceStarts;

                s->sliceStarts = lazyMarkers;
                break;
        }

        const int maxSlices = getMaxSlices();
        if ((int) s->sliceStarts.size() > maxSlices)
            s->sliceStarts.resize ((size_t) maxSlices);

        remapPatternSlices (*s);
    }
    else
    {
        s->sliceStarts.clear();
    }

    const bool needsPattern = makePatternIfEmpty && s->numSlices() > 0 && s->pattern.notes.empty();

    publish (s);
    lastChopMode = mode;
    lastSlicesIndex = (int) pSlices->load();
    lastSensitivity = pSensitivity->load();

    if (needsPattern)
        randomize();

    sendChangeMessage();
}

GeneratorSettings SlagalicaProcessor::currentGeneratorSettings() const
{
    GeneratorSettings g;
    g.numSlices = current->numSlices();
    g.bars = PatternTools::barsFromIndex ((int) pBars->load());
    g.stepBeats = PatternTools::gridStepBeats ((int) pGrid->load());
    g.density = pDensity->load() / 100.0f;
    g.repeat = pRepeat->load() / 100.0f;
    g.pitchChance = pPitchChance->load() / 100.0f;
    g.pitchRange = juce::jmin ((int) pPitchRange->load(), getBendRange());
    g.gate = pGate->load() / 100.0f;
    g.humanize = pHumanize->load() / 100.0f;
    g.ratchet = pRatchet->load() / 100.0f;
    g.reverse = pReverse->load() / 100.0f;
    g.probability = pProbability->load() / 100.0f;
    g.offset = pOffset->load() / 100.0f;
    g.stutter = pStutter->load() / 100.0f;
    g.scale = getScale();
    g.cycleSteps = PatternTools::cycleFromIndex ((int) pCycle->load());
    return g;
}

void SlagalicaProcessor::makePattern (float mutate)
{
    const auto settings = currentGeneratorSettings();

    Pattern probe;
    probe.bars = settings.bars;
    probe.stepBeats = settings.stepBeats;
    resizeLocks (probe.numSteps());

    auto pattern = PatternTools::generate (settings, random, &current->pattern, mutate, lockedSteps);
    pattern.knobs = currentKnobValues();
    lastLiveKnobs = pattern.knobs;
    lastBarsIndex = (int) pBars->load();
    lastGridIndex = (int) pGrid->load();
    lastCycleIndex = (int) pCycle->load();
    applyPattern (pattern, true);
}

std::vector<std::pair<juce::String, float>> SlagalicaProcessor::currentKnobValues() const
{
    std::vector<std::pair<juce::String, float>> values;
    for (const auto& id : PatternTools::liveKnobIds())
        values.push_back ({ id, apvts.getRawParameterValue (id)->load() });
    return values;
}

void SlagalicaProcessor::applyLiveKnobs()
{
    lastLiveKnobs = currentKnobValues();
    if (current->numSlices() == 0 || (current->pattern.notes.empty() && current->pattern.reserve.empty()))
        return;

    auto s = std::make_shared<Snapshot> (*current);
    PatternTools::applySettings (s->pattern, currentGeneratorSettings(), lockedSteps);
    s->pattern.knobs = lastLiveKnobs;
    publish (s);

    liveHistoryPending = true;
    liveQuietTicks = 0;
    sendChangeMessage();
}

void SlagalicaProcessor::randomize()   { makePattern (1.0f); }
void SlagalicaProcessor::variate()     { makePattern (pVariation->load() / 100.0f); }

void SlagalicaProcessor::setPattern (const Pattern& newPattern, bool addToHistory)
{
    auto s = std::make_shared<Snapshot> (*current);
    s->pattern = newPattern;
    s->pattern.sortNotes();
    publish (s);

    if (addToHistory)
        pushHistory (s->pattern);

    sendChangeMessage();
}

void SlagalicaProcessor::commitPatternToHistory()
{
    pushHistory (current->pattern);
    sendChangeMessage();
}

void SlagalicaProcessor::resizeLocks (int numSteps)
{
    if ((int) lockedSteps.size() != numSteps)
        lockedSteps.assign ((size_t) juce::jmax (0, numSteps), 0);
}

void SlagalicaProcessor::applyPattern (const Pattern& pattern, bool addToHistory)
{
    // Make the Bars / Grid controls match the pattern, without making a new one.
    int barsIndex = 0;
    for (int i = 0; i < PatternTools::barNames().size(); ++i)
        if (PatternTools::barsFromIndex (i) == pattern.bars)
            barsIndex = i;

    int gridIndex = -1;
    for (int i = 0; i < PatternTools::gridNames().size(); ++i)
        if (std::abs (PatternTools::gridStepBeats (i) - pattern.stepBeats) < 1.0e-9)
            gridIndex = i;

    if (barsIndex != (int) pBars->load())
        if (auto* p = apvts.getParameter ("bars"))
            p->setValueNotifyingHost (p->convertTo0to1 ((float) barsIndex));

    if (gridIndex >= 0 && gridIndex != (int) pGrid->load())
        if (auto* p = apvts.getParameter ("grid"))
            p->setValueNotifyingHost (p->convertTo0to1 ((float) gridIndex));

    for (int i = 0; i < PatternTools::cycleNames().size(); ++i)
        if (PatternTools::cycleFromIndex (i) == pattern.cycleSteps && i != (int) pCycle->load())
            if (auto* p = apvts.getParameter ("cycle"))
                p->setValueNotifyingHost (p->convertTo0to1 ((float) i));

    // The pattern knobs go back to the values this pattern was made with.
    for (const auto& [id, value] : pattern.knobs)
        if (auto* p = apvts.getParameter (id))
            if (std::abs (apvts.getRawParameterValue (id)->load() - value) > 1.0e-4f)
                p->setValueNotifyingHost (p->convertTo0to1 (value));

    lastBarsIndex = (int) pBars->load();
    lastGridIndex = (int) pGrid->load();
    lastCycleIndex = (int) pCycle->load();
    lastLiveKnobs = currentKnobValues();
    resizeLocks (pattern.numSteps());

    auto s = std::make_shared<Snapshot> (*current);
    s->pattern = pattern;
    s->pattern.sortNotes();
    remapPatternSlices (*s);
    publish (s);

    if (addToHistory)
        pushHistory (s->pattern);

    sendChangeMessage();
}

void SlagalicaProcessor::pushHistory (const Pattern& pattern)
{
    if (historyIndex >= 0 && historyIndex < (int) history.size() && history[(size_t) historyIndex] == pattern)
        return;

    history.resize ((size_t) (historyIndex + 1));
    history.push_back (pattern);

    constexpr size_t maxHistory = 50;
    if (history.size() > maxHistory)
        history.erase (history.begin(), history.begin() + (ptrdiff_t) (history.size() - maxHistory));

    historyIndex = (int) history.size() - 1;
}

void SlagalicaProcessor::historyBack()
{
    if (canGoBack())
        applyPattern (history[(size_t) --historyIndex], false);
}

void SlagalicaProcessor::historyForward()
{
    if (canGoForward())
        applyPattern (history[(size_t) ++historyIndex], false);
}

void SlagalicaProcessor::storeSlot (int slot)
{
    if (slot < 0 || slot >= numSlots || current->pattern.notes.empty())
        return;

    slots[(size_t) slot] = current->pattern;
    slotFilled[(size_t) slot] = true;
    rebuildSong();
    sendChangeMessage();
}

void SlagalicaProcessor::recallSlot (int slot)
{
    if (slot >= 0 && slot < numSlots && slotFilled[(size_t) slot] && current->numSlices() > 0)
        applyPattern (slots[(size_t) slot], true);
}

void SlagalicaProcessor::clearSlot (int slot)
{
    if (slot < 0 || slot >= numSlots)
        return;

    slotFilled[(size_t) slot] = false;
    slots[(size_t) slot] = {};
    rebuildSong();
    sendChangeMessage();
}

void SlagalicaProcessor::rebuildSong()
{
    auto s = std::make_shared<Snapshot> (*current);
    s->songLetters.clear();
    s->songStarts.clear();

    std::vector<Pattern> parts;
    double beat = 0.0;
    for (auto c : songChain)
    {
        const int slot = (int) (c - 'A');
        if (slot < 0 || slot >= numSlots || ! slotFilled[(size_t) slot])
            continue;

        parts.push_back (slots[(size_t) slot]);
        s->songLetters << juce::String::charToString (c);
        s->songStarts.push_back (beat);
        beat += slots[(size_t) slot].lengthBeats();
    }

    s->song = PatternTools::concatenate (parts);
    s->songActive = songMode && ! parts.empty();
    publish (s);
}

void SlagalicaProcessor::setSongMode (bool shouldBeOn)
{
    songMode = shouldBeOn;
    rebuildSong();
    sendChangeMessage();
}

void SlagalicaProcessor::setSongChain (const juce::String& chain)
{
    juce::String clean;
    for (auto c : chain.toUpperCase())
        if (c >= 'A' && c < 'A' + numSlots && clean.length() < 32)
            clean << juce::String::charToString (c);

    songChain = clean;
    rebuildSong();
    sendChangeMessage();
}

juce::String SlagalicaProcessor::getSongPosition() const
{
    const auto snap = current;
    const double beat = previewBeatForUI.load();
    if (! snap->songActive || snap->songStarts.empty() || beat < 0.0)
        return {};

    int part = 0;
    for (int i = 0; i < (int) snap->songStarts.size(); ++i)
        if (beat >= snap->songStarts[(size_t) i] - 1.0e-9)
            part = i;

    return snap->songLetters.substring (part, part + 1) + " " + juce::String (part + 1) + "/" + juce::String ((int) snap->songStarts.size());
}

void SlagalicaProcessor::setSliceSettings (int slice, const SliceSettings& settings)
{
    if (slice < 0 || slice >= Slicer::maxSlices)
        return;

    auto s = std::make_shared<Snapshot> (*current);
    if ((int) s->sliceSettings.size() <= slice)
        s->sliceSettings.resize ((size_t) slice + 1);
    s->sliceSettings[(size_t) slice] = settings;
    publish (s);
    sendChangeMessage();
}

void SlagalicaProcessor::resetAllSliceSettings()
{
    auto s = std::make_shared<Snapshot> (*current);
    s->sliceSettings.clear();
    publish (s);
    sendChangeMessage();
}

bool SlagalicaProcessor::isSlotFilled (int slot) const
{
    return slot >= 0 && slot < numSlots && slotFilled[(size_t) slot];
}

void SlagalicaProcessor::toggleStepLock (int step)
{
    resizeLocks (current->pattern.numSteps());
    if (step >= 0 && step < (int) lockedSteps.size())
    {
        lockedSteps[(size_t) step] = lockedSteps[(size_t) step] != 0 ? 0 : 1;
        sendChangeMessage();
    }
}

void SlagalicaProcessor::clearLocks()
{
    std::fill (lockedSteps.begin(), lockedSteps.end(), 0);
    sendChangeMessage();
}

bool SlagalicaProcessor::isStepLocked (int step) const
{
    return step >= 0 && step < (int) lockedSteps.size() && lockedSteps[(size_t) step] != 0;
}

int SlagalicaProcessor::getNumLockedSteps() const
{
    return (int) std::count (lockedSteps.begin(), lockedSteps.end(), (char) 1);
}

//==============================================================================
void SlagalicaProcessor::setSliceStartsFromEdit (std::vector<int> starts)
{
    if (current->sample == nullptr)
        return;

    Slicer::tidy (starts, current->sample->getNumSamples(), minMarkerGap());

    const int maxSlices = getMaxSlices();
    if ((int) starts.size() > maxSlices)
        starts.resize ((size_t) maxSlices);

    auto s = std::make_shared<Snapshot> (*current);
    s->sliceStarts = starts;
    remapPatternSlices (*s);
    lazyMarkers = starts;

    publish (s);
    sendChangeMessage();
}

void SlagalicaProcessor::addMarker (int samplePosition)
{
    if (current->sample == nullptr)
        return;

    auto starts = current->sliceStarts;
    starts.push_back (Slicer::nearestZeroCrossing (current->sample->buffer, samplePosition, 64));
    setSliceStartsFromEdit (starts);
}

void SlagalicaProcessor::moveMarker (int index, int samplePosition)
{
    auto starts = current->sliceStarts;
    if (current->sample == nullptr || index <= 0 || index >= (int) starts.size())
        return;

    const int gap = minMarkerGap();
    const int low = starts[(size_t) index - 1] + gap;
    const int high = (index + 1 < (int) starts.size() ? starts[(size_t) index + 1] : current->sample->getNumSamples()) - gap;
    if (high <= low)
        return;

    starts[(size_t) index] = juce::jlimit (low, high, samplePosition);

    auto s = std::make_shared<Snapshot> (*current);
    s->sliceStarts = starts;
    lazyMarkers = starts;
    publish (s);
    sendChangeMessage();
}

void SlagalicaProcessor::removeMarker (int index)
{
    auto starts = current->sliceStarts;
    if (index <= 0 || index >= (int) starts.size())
        return;

    starts.erase (starts.begin() + index);
    setSliceStartsFromEdit (starts);
}

void SlagalicaProcessor::clearMarkers()
{
    lazyMarkers = { 0 };

    if (auto* p = apvts.getParameter ("chopMode"))
        p->setValueNotifyingHost (p->convertTo0to1 ((float) chopLazy));

    rechop();
}

void SlagalicaProcessor::clearPatternAndSlices()
{
    auto s = std::make_shared<Snapshot> (*current);

    if (s->sample != nullptr && getChopMode() != chopEqual)
    {
        s->sliceStarts = Slicer::equal (s->sample->getNumSamples(), 8);
        if ((int) s->sliceStarts.size() > getMaxSlices())
            s->sliceStarts.resize ((size_t) getMaxSlices());
        lazyMarkers = s->sliceStarts;
    }

    s->pattern.notes.clear();
    s->pattern.reserve.clear();
    s->pattern.bars = PatternTools::barsFromIndex ((int) pBars->load());
    s->pattern.stepBeats = PatternTools::gridStepBeats ((int) pGrid->load());
    std::fill (lockedSteps.begin(), lockedSteps.end(), 0);
    resizeLocks (s->pattern.numSteps());

    publish (s);
    pushHistory (s->pattern);
    sendChangeMessage();
}

void SlagalicaProcessor::lazyTap()
{
    if (current->sample == nullptr)
        return;

    const double pos = engine.playheadSample.load();
    if (pos < 0.0)
        return;

    if (getChopMode() != chopLazy)
    {
        lazyMarkers = current->sliceStarts;
        if (auto* p = apvts.getParameter ("chopMode"))
            p->setValueNotifyingHost (p->convertTo0to1 ((float) chopLazy));
        lastChopMode = chopLazy;
    }

    addMarker ((int) pos);
}

//==============================================================================
void SlagalicaProcessor::auditionSlice (int slice)        { pushCommand ({ Command::auditionSlice, slice, 0 }); }
void SlagalicaProcessor::stopAudition()                   { pushCommand ({ Command::stopAudition, 0, 0 }); }

void SlagalicaProcessor::playWholeSample()
{
    if (current->sample != nullptr)
        pushCommand ({ Command::auditionRange, 0, current->sample->getNumSamples() });
}

void SlagalicaProcessor::setPreviewing (bool shouldPreview)
{
    previewOn = shouldPreview;
    sendChangeMessage();
}

//==============================================================================
int SlagalicaProcessor::resolveStretchBars (double originalSeconds, double bpm) const
{
    const int index = (int) pStretchBars->load();
    return index == 0 ? TimeStretch::autoBars (originalSeconds, bpm) : TimeStretch::barsFromIndex (index);
}

SlagalicaProcessor::StretchInfo SlagalicaProcessor::getStretchInfo() const
{
    StretchInfo info;
    info.busy = stretchBusy;
    info.mode = (int) pStretchMode->load();
    info.targetBpm = hostBpm.load();

    if (auto sample = current->sample)
    {
        const double seconds = sample->getOriginalSeconds();
        info.bars = resolveStretchBars (seconds, info.targetBpm);
        info.sourceBpm = info.bars * 240.0 / juce::jmax (1.0e-6, seconds);
        info.ratio = TimeStretch::targetSeconds (info.bars, info.targetBpm) / juce::jmax (1.0e-6, seconds);
    }

    return info;
}

void SlagalicaProcessor::requestStretch()
{
    const int mode = (int) pStretchMode->load();
    const double bpm = hostBpm.load();

    lastStretchMode = mode;
    lastStretchBarsIndex = (int) pStretchBars->load();
    lastStretchBpm = bpm;
    pendingBpm = bpm;
    bpmStableTicks = 0;

    auto sample = current->sample;
    const int generation = ++stretchGeneration;

    if (sample == nullptr)
    {
        stretchBusy = false;
        return;
    }

    // Always stretch from the untouched audio.
    std::shared_ptr<const juce::AudioBuffer<float>> source = sample->original != nullptr
        ? sample->original
        : std::shared_ptr<const juce::AudioBuffer<float>> (sample, &sample->buffer);

    if (mode == TimeStretch::off)
    {
        stretchBusy = false;
        if (sample->original != nullptr)
            applyStretchResult (std::make_shared<juce::AudioBuffer<float>> (*source), source.get(), source, mode, 1.0);
        else
            sendChangeMessage();
        return;
    }

    const double seconds = source->getNumSamples() / sample->sampleRate;
    const double ratio = TimeStretch::targetSeconds (resolveStretchBars (seconds, bpm), bpm) / juce::jmax (1.0e-6, seconds);

    if (sample->original != nullptr && sample->stretchMode == mode && std::abs (sample->stretchRatio - ratio) < 1.0e-6)
    {
        stretchBusy = false;
        sendChangeMessage();
        return;
    }

    stretchBusy = true;
    sendChangeMessage();

    const double sampleRate = sample->sampleRate;
    juce::WeakReference<SlagalicaProcessor> weak (this);

    stretchPool.addJob ([this, weak, generation, source, sampleRate, mode, ratio]
    {
        auto aborted = [this, generation] { return stretchGeneration.load() != generation; };
        auto result = std::make_shared<juce::AudioBuffer<float>> (
            TimeStretch::process (*source, sampleRate, (TimeStretch::Mode) mode, ratio, aborted));

        if (aborted() || result->getNumSamples() == 0)
            return;

        juce::MessageManager::callAsync ([weak, generation, result, source, mode, ratio]
        {
            if (auto* p = weak.get())
                if (p->stretchGeneration.load() == generation)
                    p->applyStretchResult (result, source.get(), source, mode, ratio);
        });
    });
}

void SlagalicaProcessor::applyStretchResult (std::shared_ptr<juce::AudioBuffer<float>> result, const juce::AudioBuffer<float>* source,
                                             std::shared_ptr<const juce::AudioBuffer<float>> sourceOwner, int mode, double ratio)
{
    auto sample = current->sample;
    stretchBusy = false;

    // Ignore results for a sample that has been replaced meanwhile.
    if (sample == nullptr || &sample->getOriginal() != source)
    {
        sendChangeMessage();
        return;
    }

    auto data = std::make_shared<SampleData>();
    data->sampleRate = sample->sampleRate;
    data->filePath = sample->filePath;
    data->name = sample->name;
    data->stretchMode = mode;

    if (mode == TimeStretch::off)
    {
        data->buffer = std::move (*result);
        data->stretchRatio = 1.0;
    }
    else
    {
        data->buffer = std::move (*result);
        data->original = sourceOwner;
        data->stretchRatio = ratio;
    }

    // Slices follow the audio.
    const double scale = data->stretchRatio / sample->stretchRatio;
    auto scaleAll = [scale, &data] (std::vector<int>& starts)
    {
        for (auto& v : starts)
            v = (int) std::llround (v * scale);
        Slicer::tidy (starts, data->getNumSamples(), 1);
    };

    auto s = std::make_shared<Snapshot> (*current);
    s->sample = data;
    scaleAll (s->sliceStarts);
    if (! lazyMarkers.empty())
        scaleAll (lazyMarkers);

    publish (s);
    sendChangeMessage();
}

//==============================================================================
std::shared_ptr<SampleData> SlagalicaProcessor::readSample (juce::AudioFormatReader& reader, const juce::String& path) const
{
    constexpr double maxSeconds = 600.0;
    const auto length = (int) juce::jmin ((juce::int64) (maxSeconds * reader.sampleRate), reader.lengthInSamples);
    if (length <= 0)
        return nullptr;

    auto data = std::make_shared<SampleData>();
    data->sampleRate = reader.sampleRate > 0 ? reader.sampleRate : 44100.0;
    data->filePath = path;
    data->name = juce::File (path).getFileNameWithoutExtension();
    data->buffer.setSize (2, length);
    data->buffer.clear();

    if (reader.numChannels >= 2)
    {
        reader.read (&data->buffer, 0, length, 0, true, true);
    }
    else
    {
        reader.read (&data->buffer, 0, length, 0, true, false);
        data->buffer.copyFrom (1, 0, data->buffer, 0, 0, length);
    }

    return data;
}

bool SlagalicaProcessor::loadFile (const juce::File& file, juce::String& error)
{
    std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (file));
    if (reader == nullptr)
    {
        error = "Ne mogu otvoriti datoteku: " + file.getFileName();
        return false;
    }

    auto data = readSample (*reader, file.getFullPathName());
    if (data == nullptr)
    {
        error = "Datoteka je prazna.";
        return false;
    }

    previewOn = false;
    auto s = std::make_shared<Snapshot> (*current);
    s->sample = data;
    s->sliceStarts.clear();
    s->sliceSettings.clear();
    s->pattern = {};
    lazyMarkers.clear();
    lockedSteps.clear();
    history.clear();
    historyIndex = -1;
    publish (s);

    rechop (true);   // chops the new sample and makes a first pattern

    if ((int) pStretchMode->load() != TimeStretch::off)
        requestStretch();
    else
        lastStretchMode = TimeStretch::off;

    return true;
}

juce::MemoryBlock SlagalicaProcessor::encodeFlac (const juce::AudioBuffer<float>& audio, double sampleRate)
{
    juce::MemoryBlock block;
    juce::FlacAudioFormat flac;

    std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::MemoryOutputStream> (block, false);
    auto options = juce::AudioFormatWriterOptions{}
                       .withSampleRate (sampleRate)
                       .withNumChannels (2)
                       .withBitsPerSample (24);

    if (auto writer = flac.createWriterFor (stream, options))
        writer->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples());
    else
        block.reset();

    return block;
}

void SlagalicaProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::ValueTree state ("SLAGALICA");
    state.setProperty ("version", 1, nullptr);
    state.appendChild (apvts.copyState(), nullptr);

    if (auto sample = current->sample)
    {
        state.setProperty ("path", sample->filePath, nullptr);
        state.setProperty ("name", sample->name, nullptr);

        // Short samples are stored inside the project, so it opens even if the file moved.
        if (sample->getOriginalSeconds() <= 120.0)
        {
            auto flac = encodeFlac (sample->getOriginal(), sample->sampleRate);
            if (flac.getSize() > 0)
                state.setProperty ("audio", flac, nullptr);
        }
    }

    // Slices are stored for the original (unstretched) audio.
    const double ratio = current->sample != nullptr ? current->sample->stretchRatio : 1.0;
    auto unstretched = [ratio] (std::vector<int> v)
    {
        for (auto& x : v)
            x = (int) std::llround (x / ratio);
        return v;
    };
    state.setProperty ("slices", joinInts (unstretched (current->sliceStarts)), nullptr);
    state.setProperty ("lazy", joinInts (unstretched (lazyMarkers)), nullptr);
    state.appendChild (PatternTools::toValueTree (current->pattern), nullptr);

    juce::String locks;
    for (auto l : lockedSteps)
        locks << (l != 0 ? "1" : "0");
    state.setProperty ("locks", locks, nullptr);

    juce::ValueTree slotTree ("SLOTS");
    for (int i = 0; i < numSlots; ++i)
    {
        if (! slotFilled[(size_t) i])
            continue;
        auto t = PatternTools::toValueTree (slots[(size_t) i]);
        t.setProperty ("slot", i, nullptr);
        slotTree.appendChild (t, nullptr);
    }
    state.appendChild (slotTree, nullptr);

    juce::ValueTree sliceTree ("SLICESETTINGS");
    for (int i = 0; i < (int) current->sliceSettings.size(); ++i)
    {
        const auto& ss = current->sliceSettings[(size_t) i];
        if (ss.isDefault())
            continue;
        juce::ValueTree t ("SLICE");
        t.setProperty ("index", i, nullptr);
        t.setProperty ("gain", ss.gainDb, nullptr);
        t.setProperty ("pitch", ss.pitch, nullptr);
        t.setProperty ("rev", ss.reverse, nullptr);
        t.setProperty ("attack", ss.attackMs, nullptr);
        t.setProperty ("decay", ss.decayMs, nullptr);
        t.setProperty ("sustain", ss.sustain, nullptr);
        t.setProperty ("release", ss.releaseMs, nullptr);
        sliceTree.appendChild (t, nullptr);
    }
    state.appendChild (sliceTree, nullptr);
    state.setProperty ("songChain", songChain, nullptr);
    state.setProperty ("songMode", songMode, nullptr);

    juce::MemoryOutputStream out (destData, false);
    state.writeToStream (out);
}

void SlagalicaProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto state = juce::ValueTree::readFromData (data, (size_t) sizeInBytes);
    if (! state.hasType ("SLAGALICA"))
        return;

    auto params = state.getChildWithName (apvts.state.getType());
    if (params.isValid())
        apvts.replaceState (params);

    std::shared_ptr<SampleData> sample;
    const juce::String path = state.getProperty ("path").toString();

    if (auto* audio = state.getProperty ("audio").getBinaryData())
    {
        std::unique_ptr<juce::AudioFormatReader> reader (
            formatManager.createReaderFor (std::make_unique<juce::MemoryInputStream> (*audio, false)));
        if (reader != nullptr)
            sample = readSample (*reader, path);
    }

    if (sample == nullptr && path.isNotEmpty())
    {
        std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (juce::File (path)));
        if (reader != nullptr)
            sample = readSample (*reader, path);
    }

    if (sample != nullptr && state.hasProperty ("name"))
        sample->name = state.getProperty ("name").toString();

    auto s = std::make_shared<Snapshot>();
    s->sample = sample;
    s->pattern = PatternTools::fromValueTree (state.getChildWithName ("PATTERN"));
    lazyMarkers = splitInts (state.getProperty ("lazy").toString());

    if (sample != nullptr)
    {
        s->sliceStarts = splitInts (state.getProperty ("slices").toString());
        Slicer::tidy (s->sliceStarts, sample->getNumSamples(), 1);
        if (! lazyMarkers.empty())
            Slicer::tidy (lazyMarkers, sample->getNumSamples(), 1);
        remapPatternSlices (*s);
    }

    for (const auto& t : state.getChildWithName ("SLICESETTINGS"))
    {
        const int i = (int) t.getProperty ("index", -1);
        if (i < 0 || i >= Slicer::maxSlices)
            continue;
        if ((int) s->sliceSettings.size() <= i)
            s->sliceSettings.resize ((size_t) i + 1);
        auto& ss = s->sliceSettings[(size_t) i];
        ss.gainDb = (float) t.getProperty ("gain", 0.0f);
        ss.pitch = (int) t.getProperty ("pitch", 0);
        ss.reverse = (bool) t.getProperty ("rev", false);
        ss.attackMs = (float) t.getProperty ("attack", -1.0f);
        ss.decayMs = (float) t.getProperty ("decay", 0.0f);
        ss.sustain = (float) t.getProperty ("sustain", 1.0f);
        ss.releaseMs = (float) t.getProperty ("release", -1.0f);
    }

    songChain = state.getProperty ("songChain", "AB").toString();
    songMode = (bool) state.getProperty ("songMode", false);

    lockedSteps.clear();
    for (auto c : state.getProperty ("locks").toString())
        lockedSteps.push_back (c == '1' ? 1 : 0);
    resizeLocks (s->pattern.numSteps());

    slotFilled.fill (false);
    for (const auto& t : state.getChildWithName ("SLOTS"))
    {
        const int i = (int) t.getProperty ("slot", -1);
        if (i >= 0 && i < numSlots)
        {
            slots[(size_t) i] = PatternTools::fromValueTree (t);
            slotFilled[(size_t) i] = true;
        }
    }

    history.clear();
    historyIndex = -1;
    if (! s->pattern.notes.empty())
        pushHistory (s->pattern);

    publish (s);
    rememberChopSettings();
    rebuildSong();

    if (sample != nullptr && (int) pStretchMode->load() != TimeStretch::off)
        requestStretch();
    else
    {
        lastStretchMode = (int) pStretchMode->load();
        lastStretchBarsIndex = (int) pStretchBars->load();
    }

    sendChangeMessage();
}

//==============================================================================
bool SlagalicaProcessor::exportMidi (const juce::File& file) const
{
    return PatternTools::writeMidiFile (current->playPattern(), getRootNote(), getBendRange(), hostBpm.load(),
                                        pSwing->load() / 100.0f, file);
}

static juce::File tempExportFile (const Snapshot& snap, const juce::String& extension)
{
    auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Slagalica");
    folder.createDirectory();

    juce::String base = "Slagalica";
    if (snap.sample != nullptr && snap.sample->name.isNotEmpty())
        base << "_" << snap.sample->name;

    if (snap.songActive && ! snap.song.notes.empty())
        base << "_song_" << snap.songLetters;
    else
        base << "_" << snap.pattern.bars << "bar";

    base << "_" << juce::Time::getCurrentTime().formatted ("%H%M%S");
    return folder.getChildFile (juce::File::createLegalFileName (base) + extension);
}

juce::File SlagalicaProcessor::writeTempMidiFile() const
{
    auto file = tempExportFile (*current, ".mid");
    return exportMidi (file) ? file : juce::File();
}

juce::AudioBuffer<float> SlagalicaProcessor::renderPatternAudio (double sampleRate) const
{
    const auto snap = current;
    const Pattern& play = snap->playPattern();
    if (snap->sample == nullptr || snap->numSlices() == 0 || play.notes.empty() || sampleRate <= 0.0)
        return {};

    const double bpm = hostBpm.load();
    const double samplesPerBeat = sampleRate * 60.0 / juce::jmax (20.0, bpm);
    const double lengthBeats = play.lengthBeats();
    const int length = (int) std::ceil (lengthBeats * samplesPerBeat);
    const float swing = pSwing->load() / 100.0f;
    const int rootNote = getRootNote();
    const int bendRange = getBendRange();

    // Two passes: the second one also holds the tails of the first, so the loop is seamless.
    struct Event { juce::int64 pos; bool isOn; const PatternNote* note; int velocity; };
    std::vector<Event> events;
    for (int pass = 0; pass < 2; ++pass)
        for (const auto& n : play.notes)
            PatternTools::forEachHit (n, play.stepBeats, [&] (double hitStart, double hitLength, int velocity)
            {
                const double on = PatternTools::swingBeat (hitStart, play.stepBeats, swing) + pass * lengthBeats;
                const double off = PatternTools::swingBeat (juce::jmin (lengthBeats, hitStart + hitLength), play.stepBeats, swing)
                                 + pass * lengthBeats;
                events.push_back ({ (juce::int64) (on * samplesPerBeat), true, &n, velocity });
                events.push_back ({ juce::jmax ((juce::int64) (on * samplesPerBeat) + 1, (juce::int64) (off * samplesPerBeat)), false, &n, velocity });
            });

    std::stable_sort (events.begin(), events.end(), [] (const Event& a, const Event& b)
    {
        if (a.pos != b.pos)
            return a.pos < b.pos;
        return ! a.isOn && b.isOn;
    });

    SamplerEngine e;
    e.prepare (sampleRate);
    e.setSample (snap->sample.get());
    e.setSettings (engineSettings());

    juce::AudioBuffer<float> out (2, length * 2);
    out.clear();
    juce::Random dice;
    int position = 0;

    for (const auto& ev : events)
    {
        const int at = (int) juce::jlimit ((juce::int64) position, (juce::int64) length * 2, ev.pos);
        if (at > position)
        {
            e.render (out, position, at - position);
            position = at;
        }

        const int slice = ev.note->slice % snap->numSlices();
        const int noteNumber = rootNote + slice;
        if (! ev.isOn)
        {
            e.releaseTag (noteNumber);
            continue;
        }

        if (ev.note->probability < 0.999f && dice.nextFloat() >= ev.note->probability)
            continue;

        e.startVoice (noteNumber, slice, snap->sliceRange (slice),
                      makeNoteParams (*snap, slice, (float) (juce::jlimit (-bendRange, bendRange, ev.note->pitch) + getKeyTranspose()),
                                      ev.velocity / 127.0f, ev.note->reverse, ev.note->startOffset, ev.note->stutter, bpm));
    }

    if (position < length * 2)
        e.render (out, position, length * 2 - position);

    juce::AudioBuffer<float> loop (2, length);
    for (int ch = 0; ch < 2; ++ch)
        loop.copyFrom (ch, 0, out, ch, length, length);
    return loop;
}

bool SlagalicaProcessor::exportWav (const juce::File& file) const
{
    const double rate = currentSampleRate > 0.0 ? currentSampleRate : 44100.0;
    const auto audio = renderPatternAudio (rate);
    if (audio.getNumSamples() == 0)
        return false;

    file.deleteFile();
    std::unique_ptr<juce::OutputStream> out = std::make_unique<juce::FileOutputStream> (file);
    if (! static_cast<juce::FileOutputStream*> (out.get())->openedOk())
        return false;

    juce::WavAudioFormat wav;
    auto writer = wav.createWriterFor (out, juce::AudioFormatWriterOptions{}.withSampleRate (rate).withNumChannels (2).withBitsPerSample (24));
    return writer != nullptr && writer->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples());
}

juce::File SlagalicaProcessor::writeTempWavFile() const
{
    auto file = tempExportFile (*current, ".wav");
    return exportWav (file) ? file : juce::File();
}

//==============================================================================
juce::AudioProcessorEditor* SlagalicaProcessor::createEditor()
{
    return new SlagalicaEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SlagalicaProcessor();
}
