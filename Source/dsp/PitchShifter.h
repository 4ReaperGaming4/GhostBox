#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>
#include <cmath>
#include <signalsmith-stretch/signalsmith-stretch.h>

namespace gb
{
    inline juce::AudioBuffer<float> pitchShift (const juce::AudioBuffer<float>& in,
                                                double sampleRate,
                                                float  semitones,
                                                float  formantSemitones = 0.0f)
    {
        const int numCh = in.getNumChannels();
        const int n     = in.getNumSamples();

        if (n == 0 || (std::abs (semitones) < 0.01f && std::abs (formantSemitones) < 0.01f))
            return in;

        signalsmith::stretch::SignalsmithStretch<float> stretch;
        stretch.presetDefault (numCh, (float) sampleRate);
        stretch.setTransposeSemitones (semitones, 8000.0f / (float) sampleRate);
        if (std::abs (formantSemitones) > 0.01f)
            stretch.setFormantSemitones (formantSemitones, true);
        stretch.reset();

        const int inLat  = stretch.inputLatency();
        const int outLat = stretch.outputLatency();

        juce::AudioBuffer<float> padded (numCh, n + inLat + outLat);
        padded.clear();
        for (int ch = 0; ch < numCh; ++ch)
            padded.copyFrom (ch, 0, in, ch, 0, n);

        juce::AudioBuffer<float> raw (numCh, padded.getNumSamples());
        raw.clear();

        std::vector<const float*> inPtrs  ((size_t) numCh);
        std::vector<float*>       outPtrs ((size_t) numCh);
        for (int ch = 0; ch < numCh; ++ch)
        {
            inPtrs [(size_t) ch] = padded.getReadPointer (ch);
            outPtrs[(size_t) ch] = raw.getWritePointer (ch);
        }

        stretch.process (inPtrs.data(), padded.getNumSamples(),
                         outPtrs.data(), raw.getNumSamples());

        juce::AudioBuffer<float> out (numCh, n);
        out.clear();
        const int copy = juce::jmin (n, raw.getNumSamples() - outLat);
        for (int ch = 0; ch < numCh; ++ch)
            if (copy > 0)
                out.copyFrom (ch, 0, raw, ch, outLat, copy);

        return out;
    }
}
