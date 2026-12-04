#pragma once
#include "PluginProcessor.h"
#include "ui/WaveformDisplay.h"
#include <BinaryData.h>

class GhostLookAndFeel : public juce::LookAndFeel_V4
{
public:
    GhostLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h,
                           float sliderPos, float startAngle, float endAngle,
                           juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool, int, int, int, int,
                       juce::ComboBox&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&,
                               const juce::Colour& bg, bool over, bool down) override;
};

class SlotStrip : public juce::Component
{
public:
    std::function<void (int, int)> onMove;

    SlotStrip (juce::AudioProcessorValueTreeState& s, int index, GhostLookAndFeel& lnf);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refreshLabels();

private:
    juce::AudioProcessorValueTreeState& apvts;
    const int slot;

    juce::ComboBox   typeBox;
    juce::TextButton bypassButton { "BYP" }, moreButton { "..." };
    std::array<juce::Slider, 5> macroKnobs;
    std::array<juce::Label, 5>  macroLabels;
    juce::Slider     mixKnob;
    juce::Label      mixLabel;

    using APVTS = juce::AudioProcessorValueTreeState;
    std::unique_ptr<APVTS::ComboBoxAttachment> typeAtt;
    std::unique_ptr<APVTS::ButtonAttachment>   bypassAtt;
    std::unique_ptr<APVTS::SliderAttachment>   mixAtt;
    std::array<std::unique_ptr<APVTS::SliderAttachment>, 5> macroAtt;
};

class ExportButton : public juce::TextButton
{
public:
    std::function<juce::File()> getFile;
    ExportButton() : juce::TextButton ("DRAG TO FL") {}
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp   (const juce::MouseEvent&) override;
private:
    std::unique_ptr<juce::FileChooser> chooser;
    bool dragging = false;
};

class GhostBoxAudioProcessorEditor : public juce::AudioProcessorEditor,
                                     private juce::Timer
{
public:
    explicit GhostBoxAudioProcessorEditor (GhostBoxAudioProcessor&);
    ~GhostBoxAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void chooseFile();
    void loadFile (const juce::File&);

    GhostBoxAudioProcessor& processor;
    GhostLookAndFeel lnf;

    juce::Image bgImage;

    juce::Label titleLabel, statusLabel;
    gb::WaveformDisplay waveform;

    std::array<std::unique_ptr<SlotStrip>, gb::NumSlots> strips;

    juce::TextButton importButton { "IMPORT" }, renderButton { "RENDER" },
                     playButton   { "PLAY" },   stopButton   { "STOP" },
                     cancelButton { "CANCEL" };
    ExportButton exportButton;

    juce::Slider outputKnob;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> outputAtt;

    std::unique_ptr<juce::FileChooser> chooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GhostBoxAudioProcessorEditor)
};
