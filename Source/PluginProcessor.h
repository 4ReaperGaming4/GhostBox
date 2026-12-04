#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "Parameters.h"
#include "dsp/EffectStack.h"
#include "render/RenderThread.h"

class GhostBoxAudioProcessor : public juce::AudioProcessor
{
public:
    GhostBoxAudioProcessor();
    ~GhostBoxAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "GhostBox"; }
    bool acceptsMidi()  const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    bool loadFile (const juce::File&);
    void startRender();
    void cancelRender();
    bool isRendering() const { return renderThread.isThreadRunning(); }
    float getRenderProgress() const { return renderThread.getProgress(); }
    bool hasSource() const { return sourceBuffer.getNumSamples() > 0; }
    bool hasRender() const { return lastRenderFile.existsAsFile(); }
    juce::File getLastRenderFile() const { return lastRenderFile; }

    void startPreview();
    void stopPreview();
    bool isPreviewPlaying() const { return previewPlaying.load(); }
    double getPreviewPosition() const;

    juce::AudioFormatManager& getFormatManager() { return formatManager; }

    std::function<void (bool, juce::File)> onRenderFinished;

    juce::AudioProcessorValueTreeState apvts { *this, nullptr, "GhostBox", gb::createLayout() };
    gb::EffectStack stack { apvts };

private:
    gb::RenderThread renderThread { stack };
    juce::AudioFormatManager formatManager;

    juce::AudioBuffer<float> sourceBuffer;
    double sourceSampleRate = 44100.0;
    juce::File lastRenderFile;

    juce::AudioBuffer<float> previewBuffer;
    juce::CriticalSection previewLock;
    std::atomic<bool>   previewPlaying { false };
    std::atomic<double> previewPos { 0.0 };
    double hostSampleRate = 44100.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GhostBoxAudioProcessor)
};
