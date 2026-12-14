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

    if (fast)
        v.releaseStep = stepForMs (4.0f);

    v.stage = release;
}

void SamplerEngine::startVoice (int tag, int slice, juce::Range<int> range, const NoteParams& p)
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

    const int n = sample->getNumSamples();
    const int start = juce::jlimit (0, n, range.getStart());
    const int end = juce::jlimit (start, n, range.getEnd());
    const int length = end - start;
    if (length <= 1)
        return;

    // Playthrough: a held note keeps playing into the following slices (auditions stay on their slice).
    const bool thru = settings.playThrough && tag != auditionTag;
    const double skip = juce::jlimit (0.0f, 0.9f, p.startOffset) * (double) length;

    auto& v = voices[(size_t) index];
    v.active = true;
    v.tag = tag;
    v.slice = slice;
    v.forward = ! p.reverse;

    if (v.forward)
    {
        v.lo = start;
        v.hi = thru ? n : end;
        v.pos = start + skip;
    }
    else
    {
        v.lo = thru ? 0 : start;
        v.hi = end;
        v.pos = end - 1 - skip;
    }

    const double speed = (sample->sampleRate / hostRate) * std::pow (2.0, (double) p.semitones / 12.0);
    v.increment = v.forward ? speed : -speed;

    v.loopStart = v.pos;
    v.loopLength = p.loopSamples > 8 ? (double) p.loopSamples : 0.0;
    v.loopFade = juce::jmax (1.0, juce::jmin (0.0015 * sample->sampleRate, v.loopLength * 0.25));

    v.gain = juce::jlimit (0.0f, 1.0f, p.velocity) * juce::jlimit (0.0f, 8.0f, p.gain);
    v.env = 0.0f;
    v.stage = attack;
    v.attackStep = stepForMs (juce::jmax (0.3f, p.attackMs >= 0.0f ? p.attackMs : settings.attackMs));
    v.sustainLevel = juce::jlimit (0.0f, 1.0f, p.sustain);
    v.decayStep = p.decayMs > 0.0f ? stepForMs (p.decayMs) : 0.0f;
    v.releaseStep = stepForMs (juce::jmax (1.0f, p.releaseMs >= 0.0f ? p.releaseMs : settings.releaseMs));
    v.oneShot = settings.oneShot && tag != auditionTag;
    v.age = ++ageCounter;

    lastStartedVoice = index;
}

void SamplerEngine::releaseTag (int tag)
{
    for (auto& v : voices)
        if (v.active && v.tag == tag && v.stage != release && ! v.oneShot)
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
    const int i = (int) std::floor (pos);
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
            // Stutter: jump back to the loop start.
            if (v.loopLength > 0.0)
            {
                if (v.forward && v.pos >= v.loopStart + v.loopLength)
                    v.pos -= v.loopLength;
                else if (! v.forward && v.pos <= v.loopStart - v.loopLength)
                    v.pos += v.loopLength;
            }

            if (v.forward ? v.pos >= v.hi : v.pos < v.lo)
            {
                v.active = false;
                break;
            }

            switch (v.stage)
            {
                case attack:
                    v.env += v.attackStep;
                    if (v.env >= 1.0f)
                    {
                        v.env = 1.0f;
                        v.stage = v.decayStep > 0.0f ? decay : sustain;
                    }
                    break;
                case decay:
                    v.env -= v.decayStep;
                    if (v.env <= v.sustainLevel)
                    {
                        v.env = v.sustainLevel;
                        v.stage = sustain;
                    }
                    break;
                case sustain:
                    break;
                default:
                    v.env -= v.releaseStep;
                    if (v.env <= 0.0f) { v.active = false; }
                    break;
            }

            if (! v.active)
                break;

            const double remaining = v.forward ? v.hi - v.pos : v.pos - v.lo;
            float g = v.gain * v.env * settings.gain;
            if (remaining < fadeLen)
                g *= (float) (remaining / fadeLen);

            if (v.loopLength > 0.0)
            {
                const double d = v.forward ? v.pos - v.loopStart : v.loopStart - v.pos;
                const double w = juce::jmin (1.0, d / v.loopFade, (v.loopLength - d) / v.loopFade);
                g *= (float) juce::jmax (0.0, w);
            }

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
