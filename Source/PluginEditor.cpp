#include "PluginEditor.h"

using namespace gb;

SlotStrip::SlotStrip (juce::AudioProcessorValueTreeState& s, int index)
    : apvts (s), slot (index)
{
    typeBox.addItemList (typeNames(), 1);
    typeBox.onChange = [this] { refreshLabels(); };
    addAndMakeVisible (typeBox);

    bypassButton.setClickingTogglesState (true);
    addAndMakeVisible (bypassButton);

    leftButton.onClick  = [this] { if (onMove && slot > 0) onMove (slot, slot - 1); };
    rightButton.onClick = [this] { if (onMove && slot < NumSlots - 1) onMove (slot, slot + 1); };
    addAndMakeVisible (leftButton);
    addAndMakeVisible (rightButton);

    auto setupKnob = [this] (juce::Slider& k)
    {
        k.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        k.setColour (juce::Slider::rotarySliderFillColourId, cAccent);
        k.setColour (juce::Slider::rotarySliderOutlineColourId, cStroke);
        k.setColour (juce::Slider::thumbColourId, cText);
        addAndMakeVisible (k);
    };

    setupKnob (mixKnob);
    for (auto& k : macroKnobs) setupKnob (k);

    for (auto& l : macroLabels)
    {
        l.setJustificationType (juce::Justification::centred);
        l.setColour (juce::Label::textColourId, cDim);
        l.setFont (juce::Font (juce::FontOptions (9.5f)));
        addAndMakeVisible (l);
    }

    using APVTS = juce::AudioProcessorValueTreeState;
    typeAtt   = std::make_unique<APVTS::ComboBoxAttachment> (apvts, slotId (slot, pid::type), typeBox);
    bypassAtt = std::make_unique<APVTS::ButtonAttachment>   (apvts, slotId (slot, pid::bypass), bypassButton);
    mixAtt    = std::make_unique<APVTS::SliderAttachment>   (apvts, slotId (slot, pid::mix), mixKnob);

    const char* macro[5] = { pid::a, pid::b, pid::c, pid::d, pid::e };
    for (int i = 0; i < 5; ++i)
        macroAtt[(size_t) i] = std::make_unique<APVTS::SliderAttachment> (
            apvts, slotId (slot, macro[i]), macroKnobs[(size_t) i]);

    refreshLabels();
}

void SlotStrip::refreshLabels()
{
    const int type = typeBox.getSelectedItemIndex();
    const auto labels = knobLabels (type);

    for (int i = 0; i < 5; ++i)
    {
        macroLabels[(size_t) i].setText (labels[i], juce::dontSendNotification);
        const bool used = labels[i] != "-";
        macroKnobs [(size_t) i].setEnabled (used);
        macroKnobs [(size_t) i].setAlpha (used ? 1.0f : 0.3f);
    }
    repaint();
}

void SlotStrip::paint (juce::Graphics& g)
{
    const bool active = typeBox.getSelectedItemIndex() > 0;
    auto r = getLocalBounds().toFloat().reduced (1.0f);

    g.setColour (active ? cPanelHi : cPanel);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (active ? cAccent.withAlpha (0.7f) : cStroke);
    g.drawRoundedRectangle (r, 6.0f, 1.0f);

    g.setColour (cDim);
    g.setFont (juce::Font (juce::FontOptions (9.5f)));
    g.drawText ("SLOT " + juce::String (slot + 1), getLocalBounds().reduced (8, 4),
                juce::Justification::topLeft);
    g.drawText ("MIX", juce::Rectangle<int> (getWidth() - 46, getHeight() - 16, 40, 12),
                juce::Justification::centred);
}

void SlotStrip::resized()
{
    auto r = getLocalBounds().reduced (6);
    r.removeFromTop (14);

    auto top = r.removeFromTop (22);
    leftButton.setBounds  (top.removeFromLeft (18));
    rightButton.setBounds (top.removeFromRight (18));
    bypassButton.setBounds (top.removeFromRight (34).reduced (2, 0));
    typeBox.setBounds (top.reduced (3, 0));

    r.removeFromTop (6);
    auto mixArea = r.removeFromRight (46);
    mixKnob.setBounds (mixArea.removeFromTop (46).reduced (3));

    const int kw = juce::jmax (1, r.getWidth() / 5);
    for (int i = 0; i < 5; ++i)
    {
        auto cell = r.removeFromLeft (kw);
        macroLabels[(size_t) i].setBounds (cell.removeFromBottom (13));
        macroKnobs [(size_t) i].setBounds (cell.reduced (2));
    }
}

void ExportButton::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || ! getFile) return;
    if (e.getDistanceFromDragStart() < 6) return;

    const juce::File f = getFile();
    if (! f.existsAsFile()) return;

    dragging = true;
    juce::DragAndDropContainer::performExternalDragDropOfFiles (
        juce::StringArray (f.getFullPathName()), false, this,
        [safe = juce::Component::SafePointer<ExportButton> (this)]
        {
            if (safe != nullptr) safe->dragging = false;
        });
}

void ExportButton::mouseUp (const juce::MouseEvent& e)
{
    dragging = false;

    if (e.mods.isPopupMenu() && getFile)
    {
        const juce::File src = getFile();
        if (! src.existsAsFile()) return;

        chooser = std::make_unique<juce::FileChooser> (
            "Save processed vocal",
            juce::File::getSpecialLocation (juce::File::userMusicDirectory)
                .getChildFile (src.getFileName()), "*.wav");

        chooser->launchAsync (juce::FileBrowserComponent::saveMode
                            | juce::FileBrowserComponent::canSelectFiles
                            | juce::FileBrowserComponent::warnAboutOverwriting,
            [src] (const juce::FileChooser& fc)
            {
                const auto dest = fc.getResult();
                if (dest != juce::File()) src.copyFileTo (dest);
            });
        return;
    }

    juce::TextButton::mouseUp (e);
}

GhostBoxAudioProcessorEditor::GhostBoxAudioProcessorEditor (GhostBoxAudioProcessor& p)
    : juce::AudioProcessorEditor (&p), processor (p),
      waveform (p.getFormatManager())
{
    lnf.setColour (juce::ResizableWindow::backgroundColourId, cBg);
    lnf.setColour (juce::ComboBox::backgroundColourId, cPanelHi);
    lnf.setColour (juce::ComboBox::textColourId, cText);
    lnf.setColour (juce::ComboBox::outlineColourId, cStroke);
    lnf.setColour (juce::PopupMenu::backgroundColourId, cPanel);
    lnf.setColour (juce::PopupMenu::highlightedBackgroundColourId, cAccent);
    lnf.setColour (juce::TextButton::buttonColourId, cPanelHi);
    lnf.setColour (juce::TextButton::buttonOnColourId, cAccent);
    lnf.setColour (juce::TextButton::textColourOffId, cText);
    lnf.setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    setLookAndFeel (&lnf);

    titleLabel.setText ("GHOSTBOX", juce::dontSendNotification);
    titleLabel.setFont (juce::Font (juce::FontOptions (20.0f).withStyle ("Bold")));
    titleLabel.setColour (juce::Label::textColourId, cText);
    addAndMakeVisible (titleLabel);

    statusLabel.setText ("Drop a vocal into the waveform to begin.", juce::dontSendNotification);
    statusLabel.setColour (juce::Label::textColourId, cDim);
    statusLabel.setFont (juce::Font (juce::FontOptions (11.5f)));
    addAndMakeVisible (statusLabel);

    waveform.onFileDropped = [this] (juce::File f) { loadFile (f); };
    waveform.onClicked     = [this] { chooseFile(); };
    addAndMakeVisible (waveform);

    for (int i = 0; i < NumSlots; ++i)
    {
        auto strip = std::make_unique<SlotStrip> (processor.apvts, i);
        strip->onMove = [this] (int from, int to)
        {
            processor.stack.swapSlots (from, to);
            for (auto& s : strips) s->refreshLabels();
            statusLabel.setText ("Moved slot " + juce::String (from + 1)
                                 + " to position " + juce::String (to + 1),
                                 juce::dontSendNotification);
        };
        addAndMakeVisible (*strip);
        strips[(size_t) i] = std::move (strip);
    }

    importButton.onClick = [this] { chooseFile(); };

    renderButton.onClick = [this]
    {
        if (! processor.hasSource())
        {
            statusLabel.setText ("Import a vocal first.", juce::dontSendNotification);
            return;
        }
        processor.startRender();
        statusLabel.setText ("Rendering...", juce::dontSendNotification);
    };

    playButton.onClick   = [this] { processor.startPreview(); };
    stopButton.onClick   = [this] { processor.stopPreview(); };
    cancelButton.onClick = [this] { processor.cancelRender(); };

    exportButton.getFile = [this] { return processor.getLastRenderFile(); };
    exportButton.setTooltip ("Drag into the FL playlist, or right-click to save a copy");

    addAndMakeVisible (importButton);
    addAndMakeVisible (renderButton);
    addAndMakeVisible (cancelButton);
    addAndMakeVisible (playButton);
    addAndMakeVisible (stopButton);
    addAndMakeVisible (exportButton);

    outputKnob.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    outputKnob.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 54, 14);
    outputKnob.setColour (juce::Slider::rotarySliderFillColourId, cAccent);
    outputKnob.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    outputKnob.setColour (juce::Slider::textBoxTextColourId, cDim);
    addAndMakeVisible (outputKnob);

    outputAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        processor.apvts, pid::outputGain, outputKnob);

    processor.onRenderFinished =
        [safe = juce::Component::SafePointer<GhostBoxAudioProcessorEditor> (this)]
        (bool ok, juce::File f)
        {
            if (safe == nullptr) return;
            if (ok)
            {
                safe->waveform.setRenderedFile (f);
                safe->statusLabel.setText ("Rendered. Press PLAY, or drag it into FL Studio.",
                                           juce::dontSendNotification);
            }
            else
            {
                safe->statusLabel.setText ("Render cancelled or failed.",
                                           juce::dontSendNotification);
            }
        };

    setSize (960, 560);
    startTimerHz (20);
}

GhostBoxAudioProcessorEditor::~GhostBoxAudioProcessorEditor()
{
    stopTimer();
    processor.onRenderFinished = {};
    setLookAndFeel (nullptr);
}

void GhostBoxAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (cBg);
    g.setGradientFill (juce::ColourGradient (cAccent.withAlpha (0.16f), 0.0f, 0.0f,
                                             cBg, (float) getWidth(), 80.0f, false));
    g.fillRect (getLocalBounds().removeFromTop (72));
    g.setColour (cStroke);
    g.drawHorizontalLine (71, 0.0f, (float) getWidth());
}

void GhostBoxAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (14);

    auto header = area.removeFromTop (50);
    titleLabel.setBounds (header.removeFromLeft (170));
    outputKnob.setBounds (header.removeFromRight (64).reduced (2, 0));
    statusLabel.setBounds (header.reduced (8, 14));

    area.removeFromTop (10);
    waveform.setBounds (area.removeFromTop (150));
    area.removeFromTop (10);

    auto slotsArea = area.removeFromTop (150);
    const int w = juce::jmax (1, slotsArea.getWidth() / NumSlots);
    for (auto& s : strips)
        s->setBounds (slotsArea.removeFromLeft (w).reduced (4));

    area.removeFromTop (12);
    auto bar = area.removeFromTop (34);
    importButton.setBounds (bar.removeFromLeft (90).reduced (3, 0));
    renderButton.setBounds (bar.removeFromLeft (90).reduced (3, 0));
    cancelButton.setBounds (bar.removeFromLeft (80).reduced (3, 0));
    playButton.setBounds   (bar.removeFromLeft (70).reduced (3, 0));
    stopButton.setBounds   (bar.removeFromLeft (70).reduced (3, 0));
    exportButton.setBounds (bar.removeFromLeft (120).reduced (3, 0));
}

void GhostBoxAudioProcessorEditor::timerCallback()
{
    const bool rendering = processor.isRendering();

    waveform.setProgress (rendering ? processor.getRenderProgress() : 0.0f);
    waveform.setPlayhead (processor.isPreviewPlaying() ? processor.getPreviewPosition() : -1.0);

    importButton.setEnabled (! rendering);
    renderButton.setEnabled (processor.hasSource() && ! rendering);
    cancelButton.setVisible (rendering);
    playButton.setEnabled   (processor.hasRender() && ! rendering);
    stopButton.setEnabled   (processor.isPreviewPlaying());
    exportButton.setEnabled (processor.hasRender() && ! rendering);

    for (auto& s : strips) s->setEnabled (! rendering);

    if (rendering)
        statusLabel.setText ("Rendering " + juce::String (
            juce::roundToInt (processor.getRenderProgress() * 100.0f)) + "%...",
            juce::dontSendNotification);
}

void GhostBoxAudioProcessorEditor::chooseFile()
{
    chooser = std::make_unique<juce::FileChooser> (
        "Choose a vocal",
        juce::File::getSpecialLocation (juce::File::userMusicDirectory),
        "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");

    chooser->launchAsync (juce::FileBrowserComponent::openMode
                        | juce::FileBrowserComponent::canSelectFiles,
        [safe = juce::Component::SafePointer<GhostBoxAudioProcessorEditor> (this)]
        (const juce::FileChooser& fc)
        {
            if (safe == nullptr) return;
            const auto f = fc.getResult();
            if (f.existsAsFile()) safe->loadFile (f);
        });
}

void GhostBoxAudioProcessorEditor::loadFile (const juce::File& f)
{
    if (! processor.loadFile (f))
    {
        statusLabel.setText ("Could not read " + f.getFileName(), juce::dontSendNotification);
        return;
    }

    waveform.setSourceFile (f);
    statusLabel.setText ("Loaded " + f.getFileName() + ". Pick effects, then RENDER.",
                         juce::dontSendNotification);
}
