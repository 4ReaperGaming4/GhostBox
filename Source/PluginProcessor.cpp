#include "PluginProcessor.h"
#include "PluginEditor.h"

GhostBoxAudioProcessor::GhostBoxAudioProcessor()
    : AudioProcessor (BusesProperties()
          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
          .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    formatManager.registerBasicFormats();

    renderThread.onFinished = [this] (bool ok, juce::File f)
    {
        if (ok)
        {
            lastRenderFile = f;
            const juce::ScopedLock sl (previewLock);
            renderThread.copyResultTo (previewBuffer);
            previewPos.store (0.0);
        }
        if (onRenderFinished) onRenderFinished (ok, f);
    };

    setLatencySamples (0);
}

GhostBoxAudioProcessor::~GhostBoxAudioProcessor()
{
    onRenderFinished = {};
    renderThread.onFinished = {};
    renderThread.stopThread (4000);
}

void GhostBoxAudioProcessor::prepareToPlay (double sampleRate, int)
{
    hostSampleRate = sampleRate;
    setLatencySamples (0);
}

bool GhostBoxAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void GhostBoxAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numCh      = buffer.getNumChannels();

    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);

    if (! previewPlaying.load())
        return;

    const juce::ScopedTryLock sl (previewLock);
    if (! sl.isLocked() || previewBuffer.getNumSamples() == 0)
        return;

    buffer.clear();

    const double ratio = sourceSampleRate / juce::jmax (1.0, hostSampleRate);
    const int    len   = previewBuffer.getNumSamples();
    const int    srcCh = previewBuffer.getNumChannels();
    double pos = previewPos.load();

    for (int i = 0; i < numSamples; ++i)
    {
        const int i0 = (int) pos;
        if (i0 >= len) { previewPlaying.store (false); break; }

        const int   i1 = juce::jmin (i0 + 1, len - 1);
        const float fr = (float) (pos - (double) i0);

        for (int ch = 0; ch < numCh; ++ch)
        {
            const float* s = previewBuffer.getReadPointer (juce::jmin (ch, srcCh - 1));
            buffer.setSample (ch, i, s[i0] + fr * (s[i1] - s[i0]));
        }
        pos += ratio;
    }

    previewPos.store (pos);

    if (auto* g = apvts.getRawParameterValue (gb::pid::outputGain))
        buffer.applyGain (juce::Decibels::decibelsToGain (g->load()));
}

bool GhostBoxAudioProcessor::loadFile (const juce::File& file)
{
    std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (file));
    if (reader == nullptr) return false;

    const juce::int64 maxLen = (juce::int64) (reader->sampleRate * 120.0);
    const int numSamples = (int) juce::jmin (maxLen, reader->lengthInSamples);
    if (numSamples <= 0) return false;

    stopPreview();

    sourceBuffer.setSize ((int) juce::jmin ((unsigned int) 2, reader->numChannels), numSamples);
    reader->read (&sourceBuffer, 0, numSamples, 0, true, true);
    sourceSampleRate = reader->sampleRate;
    lastRenderFile = juce::File();

    {
        const juce::ScopedLock sl (previewLock);
        previewBuffer.setSize (0, 0);
    }
    return true;
}

void GhostBoxAudioProcessor::startRender()
{
    if (! hasSource() || renderThread.isThreadRunning()) return;

    stopPreview();
    renderThread.start (sourceBuffer, sourceSampleRate, "clip");
}

void GhostBoxAudioProcessor::cancelRender()
{
    renderThread.signalThreadShouldExit();
}

void GhostBoxAudioProcessor::startPreview()
{
    const juce::ScopedLock sl (previewLock);
    if (previewBuffer.getNumSamples() == 0) return;
    previewPos.store (0.0);
    previewPlaying.store (true);
}

void GhostBoxAudioProcessor::stopPreview()
{
    previewPlaying.store (false);
    previewPos.store (0.0);
}

double GhostBoxAudioProcessor::getPreviewPosition() const
{
    const juce::ScopedTryLock sl (previewLock);
    if (! sl.isLocked() || previewBuffer.getNumSamples() == 0) return 0.0;
    return juce::jlimit (0.0, 1.0, previewPos.load() / (double) previewBuffer.getNumSamples());
}

void GhostBoxAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void GhostBoxAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* GhostBoxAudioProcessor::createEditor()
{
    return new GhostBoxAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new GhostBoxAudioProcessor();
}
