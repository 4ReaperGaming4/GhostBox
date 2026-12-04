#include "PluginEditor.h"

using namespace gb;

GhostLookAndFeel::GhostLookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId,       cBg);
    setColour (juce::ComboBox::backgroundColourId,              cPanel);
    setColour (juce::ComboBox::textColourId,                    cText);
    setColour (juce::ComboBox::outlineColourId,                 cStroke);
    setColour (juce::ComboBox::arrowColourId,                   cAccent2);
    setColour (juce::PopupMenu::backgroundColourId,             cPanel);
    setColour (juce::PopupMenu::highlightedBackgroundColourId,  cAccent);
    setColour (juce::PopupMenu::textColourId,                   cText);
    setColour (juce::TextButton::buttonColourId,                cPanel);
    setColour (juce::TextButton::buttonOnColourId,              cAccent);
    setColour (juce::TextButton::textColourOffId,               cText);
    setColour (juce::TextButton::textColourOnId,                juce::Colours::white);
    setColour (juce::Label::textColourId,                       cText);
    setColour (juce::Slider::rotarySliderFillColourId,          cAccent);
    setColour (juce::Slider::rotarySliderOutlineColourId,       cStroke);
    setColour (juce::Slider::thumbColourId,                     cAccent2);
}

void GhostLookAndFeel::drawRotarySlider (juce::Graphics& g,
    int x, int y, int w, int h,
    float sliderPos, float startAngle, float endAngle,
    juce::Slider& slider)
{
    const float cx = x + w * 0.5f;
    const float cy = y + h * 0.5f;
    const float r  = juce::jmin (w, h) * 0.38f;

    // Track arc
    juce::Path track;
    track.addCentredArc (cx, cy, r, r, 0.0f, startAngle, endAngle, true);
    g.setColour (cStroke);
    g.strokePath (track, juce::PathStrokeType (2.5f,
        juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Value arc
    const float angle = startAngle + sliderPos * (endAngle - startAngle);
    juce::Path value;
    value.addCentredArc (cx, cy, r, r, 0.0f, startAngle, angle, true);

    const bool isMix = slider.getName().containsIgnoreCase ("mix");
    g.setColour (isMix ? cAmber : cAccent);
    g.strokePath (value, juce::PathStrokeType (2.5f,
        juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Centre dot
    g.setColour (cText.withAlpha (0.9f));
    g.fillEllipse (cx - 3.0f, cy - 3.0f, 6.0f, 6.0f);

    // Pointer line
    const float px = cx + (r + 4.0f) * std::sin (angle);
    const float py = cy - (r + 4.0f) * std::cos (angle);
    g.setColour (isMix ? cAmber : cAccent2);
    g.drawLine (cx, cy, px, py, 1.5f);
}

void GhostLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h,
    bool, int, int, int, int, juce::ComboBox& box)
{
    juce::Rectangle<float> r (0.0f, 0.0f, (float) w, (float) h);
    const bool active = box.getSelectedItemIndex() > 0;

    g.setColour (active ? cPanelHi : cPanel);
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (active ? cAccent : cStroke);
    g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, active ? 1.5f : 1.0f);

    // Arrow
    const float ax = w - 14.0f, ay = h * 0.5f;
    juce::Path arrow;
    arrow.addTriangle (ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
    g.setColour (cAccent2);
    g.fillPath (arrow);
}

void GhostLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& btn,
    const juce::Colour&, bool over, bool down)
{
    auto r = btn.getLocalBounds().toFloat().reduced (0.5f);
    const juce::String name = btn.getButtonText();

    juce::Colour fill = cPanel;
    juce::Colour outline = cStroke;

    if (name == "RENDER")  { fill = cAmber.withAlpha (0.85f);  outline = cAmber; }
    if (name == "PLAY")    { fill = cAccent2.withAlpha (0.9f); outline = cAccent2; }
    if (name == "IMPORT")  { fill = cPanel;  outline = cStroke; }
    if (name == "BYP" && btn.getToggleState()) { fill = cAccent; outline = cAccent; }
    if (name == "DRAG TO FL") { fill = cPanel; outline = cAccent2; }

    if (over)  fill = fill.brighter (0.15f);
    if (down)  fill = fill.darker   (0.15f);

    g.setColour (fill);
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (outline);
    g.drawRoundedRectangle (r, 4.0f, 1.0f);
}

SlotStrip::SlotStrip (juce::AudioProcessorValueTreeState& s, int index,
                      GhostLookAndFeel& lnf)
    : apvts (s), slot (index)
{
    setLookAndFeel (&lnf);

    typeBox.addItemList (typeNames(), 1);
    typeBox.onChange = [this] { refreshLabels(); };
    addAndMakeVisible (typeBox);

    bypassButton.setClickingTogglesState (true);
    addAndMakeVisible (bypassButton);
    addAndMakeVisible (moreButton);

    auto setupKnob = [&] (juce::Slider& k, bool isMix)
    {
        k.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        k.setName (isMix ? "mix" : "macro");
        addAndMakeVisible (k);
    };

    for (auto& k : macroKnobs) setupKnob (k, false);
    setupKnob (mixKnob, true);

    for (auto& l : macroLabels)
    {
        l.setJustificationType (juce::Justification::centred);
        l.setFont (juce::Font (juce::FontOptions (9.0f)));
        l.setColour (juce::Label::textColourId, cDim);
        addAndMakeVisible (l);
    }

    mixLabel.setText ("MIX", juce::dontSendNotification);
    mixLabel.setJustificationType (juce::Justification::centred);
    mixLabel.setFont (juce::Font (juce::FontOptions (9.0f)));
    mixLabel.setColour (juce::Label::textColourId, cAmber);
    addAndMakeVisible (mixLabel);

    using APVTS = juce::AudioProcessorValueTreeState;
    typeAtt   = std::make_unique<APVTS::ComboBoxAttachment> (apvts, slotId (slot, pid::type), typeBox);
    bypassAtt = std::make_unique<APVTS::ButtonAttachment>   (apvts, slotId (slot, pid::bypass), bypassButton);
    mixAtt    = std::make_unique<APVTS::SliderAttachment>   (apvts, slotId (slot, pid::mix), mixKnob);

    const char* macro[5] = { pid::a, pid::b, pid::c, pid::d, pid::e };
    for (int i = 0; i < 5; ++i)
        macroAtt[(size_t)i] = std::make_unique<APVTS::SliderAttachment> (
            apvts, slotId (slot, macro[i]), macroKnobs[(size_t)i]);

    refreshLabels();
}

void SlotStrip::refreshLabels()
{
    const int type = typeBox.getSelectedItemIndex();
    const auto labels = knobLabels (type);
    for (int i = 0; i < 5; ++i)
    {
        macroLabels[(size_t)i].setText (labels[i], juce::dontSendNotification);
        const bool used = labels[i] != "-";
        macroKnobs[(size_t)i].setEnabled (used);
        macroKnobs[(size_t)i].setAlpha (used ? 1.0f : 0.25f);
    }
    repaint();
}

void SlotStrip::paint (juce::Graphics& g)
{
    const bool active = typeBox.getSelectedItemIndex() > 0;
    auto r = getLocalBounds().toFloat().reduced (1.0f);

    g.setColour (active ? cPanelHi.withAlpha (0.92f) : cPanel.withAlpha (0.85f));
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (active ? cAccent.withAlpha (0.8f) : cStroke.withAlpha (0.6f));
    g.drawRoundedRectangle (r, 6.0f, active ? 1.5f : 1.0f);

    g.setColour (cDim);
    g.setFont (juce::Font (juce::FontOptions (9.5f)));
    g.drawText ("SLOT " + juce::String (slot + 1),
                getLocalBounds().reduced (8, 4), juce::Justification::topLeft);
}

void SlotStrip::resized()
{
    auto r = getLocalBounds().reduced (6, 4);
    r.removeFromTop (14);

    auto top = r.removeFromTop (24);
    typeBox.setBounds (top.removeFromLeft (130).reduced (0, 2));
    top.removeFromLeft (4);
    bypassButton.setBounds (top.removeFromLeft (38).reduced (1, 2));
    moreButton.setBounds   (top.removeFromLeft (28).reduced (1, 2));

    r.removeFromTop (4);

    auto mixCol = r.removeFromRight (48);
    mixKnob.setBounds  (mixCol.removeFromTop (42).reduced (2));
    mixLabel.setBounds (mixCol.removeFromTop (13));

    const int kw = r.getWidth() / 5;
    for (int i = 0; i < 5; ++i)
    {
        auto cell = r.removeFromLeft (kw);
        macroLabels[(size_t)i].setBounds (cell.removeFromBottom (13));
        macroKnobs [(size_t)i].setBounds (cell.reduced (3));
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
        { if (safe != nullptr) safe->dragging = false; });
}

void ExportButton::mouseUp (const juce::MouseEvent& e)
{
    dragging = false;
    if (e.mods.isPopupMenu() && getFile)
    {
        const juce::File src = getFile();
        if (! src.existsAsFile()) return;
        chooser = std::make_unique<juce::FileChooser> ("Save processed vocal",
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
    setLookAndFeel (&lnf);

    bgImage = juce::ImageCache::getFromMemory (BinaryData::ghostbox_bg_png,
                                               BinaryData::ghostbox_bg_pngSize);

    titleLabel.setText ("GHOSTBOX", juce::dontSendNotification);
    titleLabel.setFont (juce::Font (juce::FontOptions (22.0f).withStyle ("Bold")));
    titleLabel.setColour (juce::Label::textColourId, cText);
    addAndMakeVisible (titleLabel);

    statusLabel.setFont (juce::Font (juce::FontOptions (11.0f)));
    statusLabel.setColour (juce::Label::textColourId, cDim);
    statusLabel.setText ("Drop a vocal to begin.", juce::dontSendNotification);
    addAndMakeVisible (statusLabel);

    waveform.onFileDropped = [this] (juce::File f) { loadFile (f); };
    waveform.onClicked     = [this] { chooseFile(); };
    addAndMakeVisible (waveform);

    for (int i = 0; i < NumSlots; ++i)
    {
        auto strip = std::make_unique<SlotStrip> (processor.apvts, i, lnf);
        strip->onMove = [this] (int from, int to)
        {
            processor.stack.swapSlots (from, to);
            for (auto& s : strips) s->refreshLabels();
        };
        addAndMakeVisible (*strip);
        strips[(size_t)i] = std::move (strip);
    }

    importButton.onClick = [this] { chooseFile(); };
    renderButton.onClick = [this]
    {
        if (! processor.hasSource())
        { statusLabel.setText ("Import a vocal first.", juce::dontSendNotification); return; }
        processor.startRender();
        statusLabel.setText ("Rendering...", juce::dontSendNotification);
    };
    playButton.onClick   = [this] { processor.startPreview(); };
    stopButton.onClick   = [this] { processor.stopPreview(); };
    cancelButton.onClick = [this] { processor.cancelRender(); };
    exportButton.getFile = [this] { return processor.getLastRenderFile(); };

    addAndMakeVisible (importButton);
    addAndMakeVisible (renderButton);
    addAndMakeVisible (cancelButton);
    addAndMakeVisible (playButton);
    addAndMakeVisible (stopButton);
    addAndMakeVisible (exportButton);

    outputKnob.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    outputKnob.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 54, 14);
    outputKnob.setName ("output");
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
                safe->statusLabel.setText ("Rendered. Press PLAY or drag to FL.",
                                           juce::dontSendNotification);
            }
            else
            {
                safe->statusLabel.setText ("Render cancelled or failed.",
                                           juce::dontSendNotification);
            }
        };

    setSize (960, 580);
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
    // Draw background image stretched to fill, then darken slightly for contrast
    if (bgImage.isValid())
        g.drawImage (bgImage, getLocalBounds().toFloat(),
                     juce::RectanglePlacement::stretchToFit);
    else
        g.fillAll (cBg);

    // Semi-transparent overlay so text and controls stay readable
    g.setColour (juce::Colour (0xa0050810));
    g.fillAll();

    // Header separator
    g.setColour (cStroke.withAlpha (0.6f));
    g.drawHorizontalLine (68, 0.0f, (float) getWidth());
}

void GhostBoxAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (12);

    // Header
    auto header = area.removeFromTop (48);
    titleLabel.setBounds  (header.removeFromLeft (160));
    outputKnob.setBounds  (header.removeFromRight (66).reduced (2));
    statusLabel.setBounds (header.reduced (8, 10));

    area.removeFromTop (8);

    // Waveform
    waveform.setBounds (area.removeFromTop (100));
    area.removeFromTop (8);

    // 4 slot strips
    auto slotsArea = area.removeFromTop (4 * 92 + 3 * 4);
    for (auto& s : strips)
    {
        s->setBounds (slotsArea.removeFromTop (92));
        slotsArea.removeFromTop (4);
    }

    area.removeFromTop (10);

    // Bottom button bar
    auto bar = area.removeFromTop (34);
    importButton.setBounds (bar.removeFromLeft (90).reduced (3, 0));
    renderButton.setBounds (bar.removeFromLeft (90).reduced (3, 0));
    cancelButton.setBounds (bar.removeFromLeft (80).reduced (3, 0));
    playButton.setBounds   (bar.removeFromLeft (80).reduced (3, 0));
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
    chooser = std::make_unique<juce::FileChooser> ("Choose a vocal",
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
        statusLabel.setText ("Could not read " + f.getFileName(),
                             juce::dontSendNotification);
        return;
    }
    waveform.setSourceFile (f);
    statusLabel.setText ("Loaded " + f.getFileName() + ". Pick effects, then RENDER.",
                         juce::dontSendNotification);
}
