#pragma once
#include <juce_audio_utils/juce_audio_utils.h>

namespace gb
{
    const juce::Colour cBg      { 0xff0e0f13 };
    const juce::Colour cPanel   { 0xff17191f };
    const juce::Colour cPanelHi { 0xff1f222b };
    const juce::Colour cStroke  { 0xff2b2f3a };
    const juce::Colour cText    { 0xffe6e8ef };
    const juce::Colour cDim     { 0xff8b90a0 };
    const juce::Colour cAccent  { 0xff6b3fe7 };
    const juce::Colour cAccent2 { 0xff35d1c4 };

    class WaveformDisplay : public juce::Component,
                            public juce::FileDragAndDropTarget,
                            private juce::ChangeListener
    {
    public:
        std::function<void (juce::File)> onFileDropped;
        std::function<void()>            onClicked;

        explicit WaveformDisplay (juce::AudioFormatManager& fm)
            : cache (16), sourceThumb (512, fm, cache), renderThumb (512, fm, cache)
        {
            sourceThumb.addChangeListener (this);
            renderThumb.addChangeListener (this);
        }

        ~WaveformDisplay() override
        {
            sourceThumb.removeChangeListener (this);
            renderThumb.removeChangeListener (this);
        }

        void setSourceFile (const juce::File& f)
        {
            fileName = f.getFileName();
            sourceThumb.setSource (new juce::FileInputSource (f));
            renderThumb.clear();
            repaint();
        }

        void setRenderedFile (const juce::File& f)
        {
            if (f.existsAsFile())
                renderThumb.setSource (new juce::FileInputSource (f));
            repaint();
        }

        void setPlayhead (double normalised) { playhead = normalised; repaint(); }
        void setProgress (float p)           { progress = p; repaint(); }

        bool isInterestedInFileDrag (const juce::StringArray& files) override
        {
            for (const auto& p : files)
                if (p.endsWithIgnoreCase (".wav") || p.endsWithIgnoreCase (".aif")
                 || p.endsWithIgnoreCase (".aiff") || p.endsWithIgnoreCase (".flac")
                 || p.endsWithIgnoreCase (".mp3") || p.endsWithIgnoreCase (".ogg"))
                    return true;
            return false;
        }

        void fileDragEnter (const juce::StringArray&, int, int) override { hover = true;  repaint(); }
        void fileDragExit  (const juce::StringArray&)           override { hover = false; repaint(); }

        void filesDropped (const juce::StringArray& files, int, int) override
        {
            hover = false;
            if (! files.isEmpty() && onFileDropped) onFileDropped (juce::File (files[0]));
            repaint();
        }

        void mouseUp (const juce::MouseEvent&) override { if (onClicked) onClicked(); }

        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().toFloat().reduced (1.0f);
            g.setColour (hover ? cPanelHi : cPanel);
            g.fillRoundedRectangle (r, 6.0f);
            g.setColour (hover ? cAccent : cStroke);
            g.drawRoundedRectangle (r, 6.0f, hover ? 2.0f : 1.0f);

            auto wave = r.reduced (10.0f, 14.0f);

            if (sourceThumb.getTotalLength() <= 0.0)
            {
                g.setColour (cDim);
                g.setFont (juce::Font (juce::FontOptions (14.0f)));
                g.drawText ("Drop a vocal here (WAV / AIFF / FLAC) or click to browse",
                            wave, juce::Justification::centred);
                return;
            }

            g.setColour (cDim.withAlpha (0.45f));
            sourceThumb.drawChannels (g, wave.toNearestInt(), 0.0,
                                      sourceThumb.getTotalLength(), 0.9f);

            if (renderThumb.getTotalLength() > 0.0)
            {
                g.setColour (cAccent2.withAlpha (0.85f));
                renderThumb.drawChannels (g, wave.toNearestInt(), 0.0,
                                          renderThumb.getTotalLength(), 0.9f);
            }

            if (playhead >= 0.0 && playhead <= 1.0)
            {
                const float x = wave.getX() + (float) playhead * wave.getWidth();
                g.setColour (juce::Colours::white.withAlpha (0.9f));
                g.fillRect (x, wave.getY(), 1.5f, wave.getHeight());
            }

            if (progress > 0.0f && progress < 1.0f)
            {
                auto bar = r.removeFromBottom (5.0f).reduced (8.0f, 1.0f);
                g.setColour (cStroke);
                g.fillRoundedRectangle (bar, 2.0f);
                g.setColour (cAccent);
                g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * progress), 2.0f);
            }

            g.setColour (cDim);
            g.setFont (juce::Font (juce::FontOptions (11.0f)));
            g.drawText (fileName, getLocalBounds().reduced (12, 5),
                        juce::Justification::topLeft);
        }

    private:
        void changeListenerCallback (juce::ChangeBroadcaster*) override { repaint(); }

        juce::AudioThumbnailCache cache;
        juce::AudioThumbnail sourceThumb, renderThumb;
        juce::String fileName;
        double playhead = -1.0;
        float  progress = 0.0f;
        bool   hover = false;
    };
}
