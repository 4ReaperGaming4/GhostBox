#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include "../dsp/EffectStack.h"

namespace gb
{
    class RenderThread : public juce::Thread
    {
    public:
        std::function<void (bool, juce::File)> onFinished;

        explicit RenderThread (EffectStack& st)
            : juce::Thread ("GhostBox Render"), stack (st) {}

        ~RenderThread() override { stopThread (4000); }

        void start (const juce::AudioBuffer<float>& src, double sr, const juce::String& name)
        {
            stopThread (4000);
            source.makeCopyOf (src);
            sampleRate = sr;
            baseName = name;
            progress.store (0.0f);
            startThread();
        }

        float getProgress() const noexcept { return progress.load(); }

        void copyResultTo (juce::AudioBuffer<float>& dest)
        {
            const juce::ScopedLock sl (resultLock);
            dest.makeCopyOf (result);
        }

        void run() override
        {
            progress.store (0.02f);

            auto out = stack.render (source, sampleRate,
                [this] (float p) { progress.store (0.05f + p * 0.8f); },
                [this] { return threadShouldExit(); });

            if (threadShouldExit()) { finish (false, juce::File()); return; }

            limit (out.audio);
            progress.store (0.92f);

            const juce::String stamp (juce::Time::currentTimeMillis());
            const juce::File file = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                      .getChildFile ("GhostBox")
                                      .getChildFile (baseName + "_ghostbox_" + stamp + ".wav");
            file.getParentDirectory().createDirectory();

            if (! writeWav (file, out.audio, sampleRate)) { finish (false, juce::File()); return; }

            {
                const juce::ScopedLock sl (resultLock);
                result.makeCopyOf (out.audio);
            }

            progress.store (1.0f);
            finish (true, file);
        }

    private:
        void finish (bool ok, juce::File f)
        {
            juce::MessageManager::callAsync ([cb = onFinished, ok, f]
            {
                if (cb) cb (ok, f);
            });
        }

        static void limit (juce::AudioBuffer<float>& b)
        {
            float peak = 0.0f;
            for (int c = 0; c < b.getNumChannels(); ++c)
            {
                float* d = b.getWritePointer (c);
                for (int i = 0; i < b.getNumSamples(); ++i)
                {
                    const float a = std::abs (d[i]);
                    if (a > 0.891f)
                        d[i] = std::copysign (0.891f + std::tanh ((a - 0.891f) * 4.0f) * 0.1f, d[i]);
                    peak = juce::jmax (peak, std::abs (d[i]));
                }
            }
            if (peak > 0.944f) b.applyGain (0.944f / peak);
        }

        static bool writeWav (const juce::File& f, const juce::AudioBuffer<float>& b, double sr)
        {
            f.deleteFile();
            juce::WavAudioFormat wav;

            std::unique_ptr<juce::FileOutputStream> stream (f.createOutputStream());
            if (stream == nullptr) return false;

            juce::StringPairArray metadata;
            std::unique_ptr<juce::AudioFormatWriter> writer (
                wav.createWriterFor (stream.get(), sr,
                                     (unsigned int) b.getNumChannels(), 24, metadata, 0));
            if (writer == nullptr) return false;
            stream.release();

            return writer->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
        }

        EffectStack& stack;
        juce::AudioBuffer<float> source, result;
        juce::CriticalSection resultLock;
        std::atomic<float> progress { 0.0f };
        double sampleRate = 44100.0;
        juce::String baseName { "clip" };
    };
}
