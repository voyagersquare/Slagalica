#include "SamplerEngine.h"
#include <cmath>

void SamplerEngine::prepare (double hostSampleRate)
{
    hostRate = hostSampleRate > 0 ? hostSampleRate : 44100.0;
    killAll();
}

void SamplerEngine::setSample (const SampleData* newSample)
{
    if (newSample != sample)
    {
        killAll();
        sample = newSample;
    }
}

float SamplerEngine::stepForMs (float ms) const
{
    const double samples = juce::jmax (1.0, (double) ms * 0.001 * hostRate);
    return (float) (1.0 / samples);
}

void SamplerEngine::beginRelease (Voice& v, bool fast)
{
    if (! v.active)
        return;

    v.stage = 2;
    v.releaseStep = stepForMs (fast ? 4.0f : juce::jmax (1.0f, settings.releaseMs));
}

void SamplerEngine::startVoice (int tag, int slice, juce::Range<int> range, float semitones, float velocity)
{
    if (sample == nullptr || range.getLength() <= 1)
        return;

    if (settings.mono || tag == auditionTag)
    {
        for (auto& v : voices)
            if (v.active && (settings.mono || v.tag == auditionTag))
                beginRelease (v, true);
    }
    else
    {
        // Retriggering the same key cuts the previous voice of that key.
        for (auto& v : voices)
            if (v.active && v.tag == tag)
                beginRelease (v, true);
    }

    // Free voice, else the oldest one.
    int index = -1;
    juce::uint64 oldest = std::numeric_limits<juce::uint64>::max();
    for (int i = 0; i < (int) voices.size(); ++i)
    {
        if (! voices[(size_t) i].active) { index = i; break; }
        if (voices[(size_t) i].age < oldest) { oldest = voices[(size_t) i].age; index = i; }
    }

    auto& v = voices[(size_t) index];
    v.active = true;
    v.tag = tag;
    v.slice = slice;
    v.start = juce::jmax (0, range.getStart());
    // Playthrough: a held note keeps playing into the following slices (auditions stay on their slice).
    v.end = (settings.playThrough && tag != auditionTag) ? sample->getNumSamples()
                                                         : juce::jmin (sample->getNumSamples(), range.getEnd());
    v.pos = (double) v.start;
    v.increment = (sample->sampleRate / hostRate) * std::pow (2.0, (double) semitones / 12.0);
    v.gain = juce::jlimit (0.0f, 1.0f, velocity);
    v.env = 0.0f;
    v.stage = 0;
    v.attackStep = stepForMs (juce::jmax (0.3f, settings.attackMs));
    v.releaseStep = stepForMs (juce::jmax (1.0f, settings.releaseMs));
    v.oneShot = settings.oneShot && tag != auditionTag;
    v.age = ++ageCounter;

    lastStartedVoice = index;
}

void SamplerEngine::releaseTag (int tag)
{
    for (auto& v : voices)
        if (v.active && v.tag == tag && v.stage != 2 && ! v.oneShot)
            beginRelease (v, false);
}

void SamplerEngine::releaseAll (bool fast)
{
    for (auto& v : voices)
        beginRelease (v, fast);
}

void SamplerEngine::killAll()
{
    for (auto& v : voices)
        v.active = false;

    lastStartedVoice = -1;
    playheadSample = -1.0;
    playingSlice = -1;
}

static inline float hermite (const float* d, int n, double pos)
{
    const int i = (int) pos;
    const float t = (float) (pos - i);
    auto at = [d, n] (int k) { return d[juce::jlimit (0, n - 1, k)]; };

    const float xm1 = at (i - 1), x0 = at (i), x1 = at (i + 1), x2 = at (i + 2);
    const float c = (x1 - xm1) * 0.5f;
    const float v = x0 - x1;
    const float w = c + v;
    const float a = w + v + (x2 - x0) * 0.5f;
    const float b = w + a;
    return ((((a * t) - b) * t + c) * t + x0);
}

void SamplerEngine::render (juce::AudioBuffer<float>& out, int startSample, int numSamples)
{
    if (sample == nullptr)
        return;

    const int n = sample->getNumSamples();
    const float* srcL = sample->buffer.getReadPointer (0);
    const float* srcR = sample->buffer.getReadPointer (sample->buffer.getNumChannels() > 1 ? 1 : 0);

    float* outL = out.getWritePointer (0, startSample);
    float* outR = out.getNumChannels() > 1 ? out.getWritePointer (1, startSample) : nullptr;

    const double fadeLen = juce::jmax (8.0, 0.003 * sample->sampleRate);

    for (auto& v : voices)
    {
        if (! v.active)
            continue;

        for (int i = 0; i < numSamples; ++i)
        {
            if (v.pos >= v.end)
            {
                v.active = false;
                break;
            }

            if (v.stage == 0)
            {
                v.env += v.attackStep;
                if (v.env >= 1.0f) { v.env = 1.0f; v.stage = 1; }
            }
            else if (v.stage == 2)
            {
                v.env -= v.releaseStep;
                if (v.env <= 0.0f) { v.active = false; break; }
            }

            const double remaining = v.end - v.pos;
            const float tail = remaining < fadeLen ? (float) (remaining / fadeLen) : 1.0f;
            const float g = v.gain * v.env * tail * settings.gain;

            const float l = hermite (srcL, n, v.pos) * g;
            const float r = hermite (srcR, n, v.pos) * g;

            if (outR != nullptr)
            {
                outL[i] += l;
                outR[i] += r;
            }
            else
            {
                outL[i] += 0.5f * (l + r);
            }

            v.pos += v.increment;
        }
    }

    if (lastStartedVoice >= 0 && voices[(size_t) lastStartedVoice].active)
    {
        playheadSample = voices[(size_t) lastStartedVoice].pos;
        playingSlice = voices[(size_t) lastStartedVoice].slice;
    }
    else
    {
        playheadSample = -1.0;
        playingSlice = -1;
    }
}
