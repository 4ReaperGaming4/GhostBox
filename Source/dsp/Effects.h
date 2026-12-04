#pragma once
#include <juce_dsp/juce_dsp.h>
#include <algorithm>
#include <cmath>
#include "PitchShifter.h"

namespace gb
{
    struct OfflineResult
    {
        juce::AudioBuffer<float> audio;
        int preRoll = 0;
    };

    inline float lin    (float v, float lo, float hi) { return lo + v * (hi - lo); }
    inline float expMap (float v, float lo, float hi) { return lo * std::pow (hi / lo, v); }
    inline float bipolar(float v, float mag)          { return (v - 0.5f) * 2.0f * mag; }

    inline void reverseBuffer (juce::AudioBuffer<float>& b)
    {
        for (int c = 0; c < b.getNumChannels(); ++c)
            std::reverse (b.getWritePointer (c), b.getWritePointer (c) + b.getNumSamples());
    }

    inline void filterBuffer (juce::AudioBuffer<float>& b, double sr, float cutoff, bool highpass)
    {
        if (b.getNumSamples() <= 0) return;

        juce::dsp::StateVariableTPTFilter<float> f;
        juce::dsp::ProcessSpec spec { sr, (juce::uint32) b.getNumSamples(),
                                      (juce::uint32) juce::jmax (1, b.getNumChannels()) };
        f.prepare (spec);
        f.setType (highpass ? juce::dsp::StateVariableTPTFilterType::highpass
                            : juce::dsp::StateVariableTPTFilterType::lowpass);
        f.setCutoffFrequency (juce::jlimit (20.0f, (float) (sr * 0.49), cutoff));
        juce::dsp::AudioBlock<float> blk (b);
        juce::dsp::ProcessContextReplacing<float> ctx (blk);
        f.process (ctx);
    }

    inline void reverbBuffer (juce::AudioBuffer<float>& b, double sr, float room, float wet)
    {
        if (b.getNumSamples() <= 0) return;

        juce::dsp::Reverb rv;
        juce::dsp::Reverb::Parameters p;
        p.roomSize   = juce::jlimit (0.0f, 1.0f, room);
        p.damping    = 0.4f;
        p.wetLevel   = wet;
        p.dryLevel   = 1.0f - wet;
        p.width      = 1.0f;
        p.freezeMode = 0.0f;
        rv.setParameters (p);

        juce::dsp::ProcessSpec spec { sr, (juce::uint32) b.getNumSamples(),
                                      (juce::uint32) juce::jmax (1, b.getNumChannels()) };
        rv.prepare (spec);
        juce::dsp::AudioBlock<float> blk (b);
        juce::dsp::ProcessContextReplacing<float> ctx (blk);
        rv.process (ctx);
    }

    inline void fadeIn (juce::AudioBuffer<float>& b, int len)
    {
        len = juce::jmin (len, b.getNumSamples());
        if (len <= 1) return;
        for (int c = 0; c < b.getNumChannels(); ++c)
        {
            float* d = b.getWritePointer (c);
            for (int i = 0; i < len; ++i)
                d[i] *= (float) i / (float) len;
        }
    }

    inline void fadeOut (juce::AudioBuffer<float>& b, int len)
    {
        const int n = b.getNumSamples();
        len = juce::jmin (len, n);
        if (len <= 1) return;
        for (int c = 0; c < b.getNumChannels(); ++c)
        {
            float* d = b.getWritePointer (c);
            for (int i = 0; i < len; ++i)
                d[n - 1 - i] *= (float) i / (float) len;
        }
    }

    // Classic reverse reverb riser:
    // 1. pad the vocal with silence so the reverb tail can ring out fully
    // 2. run it through 100% wet reverb
    // 3. blend in some of the dry word (Word knob)
    // 4. reverse the whole thing -> the reverb swells up into the reversed word
    inline OfflineResult doReverseReverb (const juce::AudioBuffer<float>& src, double sr,
                                          float a, float b, float c, float d, float e)
    {
        const int numCh = src.getNumChannels();
        const int n     = src.getNumSamples();

        const float tailSec = lin (a, 0.5f, 6.0f);
        const float room    = lin (b, 0.5f, 1.0f);
        const float wordLvl = c;
        const float tone    = expMap (d, 500.0f, 18000.0f);
        const float pitch   = bipolar (e, 24.0f);

        const int tail  = juce::jmax (1, (int) (tailSec * sr));
        const int total = n + tail;

        // Dry vocal followed by silence for the tail
        juce::AudioBuffer<float> dry (numCh, total);
        dry.clear();
        for (int ch = 0; ch < numCh; ++ch)
            dry.copyFrom (ch, 0, src, ch, 0, n);

        if (std::abs (pitch) > 0.1f)
            dry = pitchShift (dry, sr, pitch);

        // 100% wet reverb over the padded buffer, so the full tail is captured
        juce::AudioBuffer<float> wet;
        wet.makeCopyOf (dry);
        reverbBuffer (wet, sr, room, 1.0f);

        filterBuffer (wet, sr, 150.0f, true);
        filterBuffer (wet, sr, tone, false);

        // Match the reverb's loudness to the vocal
        const float dryPeak = dry.getMagnitude (0, total);
        const float wetPeak = wet.getMagnitude (0, total);
        if (wetPeak > 1.0e-6f)
            wet.applyGain (dryPeak / wetPeak);

        // Smooth the end of the tail (it becomes the quiet start of the riser)
        fadeOut (wet, tail / 2);

        // Blend in the dry word
        if (wordLvl > 0.001f)
            for (int ch = 0; ch < numCh; ++ch)
                wet.addFrom (ch, 0, dry, ch, 0, total, wordLvl);

        // Flip it: reverb swells up into the reversed word
        reverseBuffer (wet);

        // Tiny fade at the very end to avoid a click
        fadeOut (wet, (int) (0.005 * sr));

        return { std::move (wet), 0 };
    }

    inline OfflineResult doStutter (const juce::AudioBuffer<float>& src, double sr,
                                    float a, float b, float c, float d, float e)
    {
        const int numCh = src.getNumChannels();
        const int n     = src.getNumSamples();

        const float sliceSec = expMap (a, 0.03f, 0.5f);
        const float decay    = b;
        const float gate     = juce::jlimit (0.05f, 1.0f, c);
        const float jitter   = d;
        const float pitch    = bipolar (e, 12.0f);

        juce::AudioBuffer<float> out (numCh, n);
        out.clear();

        juce::Random rng (1234);
        int pos = 0;
        while (pos < n)
        {
            const float wobble = 1.0f + jitter * (rng.nextFloat() * 2.0f - 1.0f) * 0.5f;
            int L = (int) (sliceSec * sr * wobble);
            L = juce::jlimit (64, juce::jmax (64, n), L);

            const int end     = juce::jmin (n, pos + L);
            const int segLen  = end - pos;
            if (segLen <= 0) break;
            const int gateLen = juce::jmax (1, (int) (segLen * gate));

            for (int ch = 0; ch < numCh; ++ch)
            {
                const float* s = src.getReadPointer (ch);
                float* o = out.getWritePointer (ch);
                for (int i = 0; i < segLen; ++i)
                {
                    const int srcIdx = pos + (i % gateLen);
                    const float amp  = 1.0f - decay * ((float) i / (float) segLen);
                    o[pos + i] = s[srcIdx] * amp;
                }
            }
            pos = end;
        }

        if (std::abs (pitch) > 0.1f)
            out = pitchShift (out, sr, pitch);

        return { std::move (out), 0 };
    }

    inline OfflineResult doShimmer (const juce::AudioBuffer<float>& src, double sr,
                                    float a, float b, float c, float d, float e)
    {
        const int numCh = src.getNumChannels();
        const int n     = src.getNumSamples();

        const float pitch   = lin (a, 0.0f, 24.0f);
        const float detune  = lin (b, 0.0f, 60.0f);
        const float highCut = expMap (c, 1000.0f, 20000.0f);
        const float level   = d;
        const float formant = bipolar (e, 12.0f);

        auto layerA = pitchShift (src, sr, pitch - detune / 100.0f, formant);
        auto layerB = pitchShift (src, sr, pitch + detune / 100.0f, formant);

        juce::AudioBuffer<float> wet (numCh, n);
        wet.clear();
        for (int ch = 0; ch < numCh; ++ch)
        {
            const float gA = (numCh > 1 && ch == 1) ? 0.35f : 0.65f;
            const float gB = (numCh > 1 && ch == 1) ? 0.65f : 0.35f;
            wet.addFrom (ch, 0, layerA, ch, 0, n, gA);
            wet.addFrom (ch, 0, layerB, ch, 0, n, gB);
        }

        filterBuffer (wet, sr, 350.0f, true);
        filterBuffer (wet, sr, highCut, false);

        juce::AudioBuffer<float> out (numCh, n);
        for (int ch = 0; ch < numCh; ++ch)
        {
            out.copyFrom (ch, 0, src, ch, 0, n);
            out.addFrom  (ch, 0, wet, ch, 0, n, level);
        }

        return { std::move (out), 0 };
    }

    inline OfflineResult doVocalCloud (const juce::AudioBuffer<float>& src, double sr,
                                       float a, float b, float c, float d, float e)
    {
        const int numCh = src.getNumChannels();
        const int n     = src.getNumSamples();

        const float grainSec = expMap (a, 0.02f, 0.4f);
        const float amount   = b;
        const float mod      = c;
        const float filt     = expMap (d, 400.0f, 16000.0f);
        const float detune   = bipolar (e, 12.0f);

        const int grain = juce::jlimit (64, juce::jmax (64, n), (int) (grainSec * sr));
        const int tail  = (int) (sr * 1.5);
        const int total = n + tail;

        juce::AudioBuffer<float> cloud (numCh, total);
        cloud.clear();

        juce::Random rng (99);
        const int hop = juce::jmax (32, grain / 4);

        for (int start = 0; start < total; start += hop)
        {
            const int spray = (int) (mod * sr * 0.5f);
            int readPos = start + (int) ((rng.nextFloat() * 2.0f - 1.0f) * (float) spray);
            readPos = juce::jlimit (0, juce::jmax (0, n - grain - 1), readPos);

            const int len = juce::jmin (grain, total - start);
            if (len <= 1) break;

            for (int ch = 0; ch < numCh; ++ch)
            {
                const float* s = src.getReadPointer (ch);
                float* o = cloud.getWritePointer (ch);
                for (int i = 0; i < len; ++i)
                {
                    if (readPos + i >= n) break;
                    const float ph = juce::MathConstants<float>::twoPi
                                     * (float) i / (float) len;
                    const float w = 0.5f - 0.5f * std::cos (ph);
                    o[start + i] += s[readPos + i] * w * 0.5f;
                }
            }
        }

        if (std::abs (detune) > 0.1f)
            cloud = pitchShift (cloud, sr, detune);

        filterBuffer (cloud, sr, filt, false);
        reverbBuffer (cloud, sr, 0.9f, 0.85f);
        fadeOut (cloud, (int) (sr * 0.5));

        OfflineResult r;
        r.audio.setSize (numCh, total);
        r.audio.clear();
        for (int ch = 0; ch < numCh; ++ch)
        {
            r.audio.copyFrom (ch, 0, src, ch, 0, n);
            r.audio.addFrom  (ch, 0, cloud, ch, 0, total, amount);
        }
        r.preRoll = 0;
        return r;
    }

    inline OfflineResult doLoFiThrow (const juce::AudioBuffer<float>& src, double sr,
                                      float a, float b, float c, float d, float e)
    {
        const int numCh = src.getNumChannels();
        const int n     = src.getNumSamples();

        const float band  = expMap (a, 300.0f, 5000.0f);
        const float width = lin (b, 0.4f, 3.0f);
        const float drive = lin (c, 1.0f, 12.0f);
        const float delMs = lin (d, 10.0f, 400.0f);
        const float fb    = juce::jlimit (0.0f, 0.85f, e * 0.85f);

        const int delSamples = juce::jmax (1, (int) (delMs * 0.001 * sr));
        const int tail       = juce::jmin ((int) (sr * 4.0), delSamples * 12);
        const int total      = n + tail;

        juce::AudioBuffer<float> work (numCh, total);
        work.clear();
        for (int ch = 0; ch < numCh; ++ch)
            work.copyFrom (ch, 0, src, ch, 0, n);

        const float lo = juce::jlimit (20.0f, (float) (sr * 0.45), band / width);
        const float hi = juce::jlimit (20.0f, (float) (sr * 0.45), band * width);
        filterBuffer (work, sr, lo, true);
        filterBuffer (work, sr, hi, false);

        const float norm = std::tanh (drive);
        for (int ch = 0; ch < numCh; ++ch)
        {
            float* w = work.getWritePointer (ch);
            for (int i = 0; i < total; ++i)
                w[i] = std::tanh (w[i] * drive) / norm;
        }

        for (int ch = 0; ch < numCh; ++ch)
        {
            float* w = work.getWritePointer (ch);
            for (int i = delSamples; i < total; ++i)
                w[i] += w[i - delSamples] * fb;
        }

        fadeOut (work, (int) (sr * 0.1));

        OfflineResult r;
        r.audio = std::move (work);
        r.preRoll = 0;
        return r;
    }

    inline OfflineResult runEffect (int type, const juce::AudioBuffer<float>& src, double sr,
                                    float a, float b, float c, float d, float e)
    {
        switch (type)
        {
            case 1: return doReverseReverb (src, sr, a, b, c, d, e);
            case 2: return doStutter       (src, sr, a, b, c, d, e);
            case 3: return doShimmer       (src, sr, a, b, c, d, e);
            case 4: return doVocalCloud    (src, sr, a, b, c, d, e);
            case 5: return doLoFiThrow     (src, sr, a, b, c, d, e);
            default: return { src, 0 };
        }
    }
}
