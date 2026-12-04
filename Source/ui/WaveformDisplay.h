#pragma once
#include <juce_audio_utils/juce_audio_utils.h>

namespace gb
{
    const juce::Colour cBg      { 0xff0a0d1a };
    const juce::Colour cPanel   { 0xff111628 };
    const juce::Colour cPanelHi { 0xff1a2040 };
    const juce::Colour cStroke  { 0xff2a3060 };
    const juce::Colour cText    { 0xffe6e8ef };
    const juce::Colour cDim     { 0xff7a85a0 };
    const juce::Colour cAccent  { 0xff6b3fe7 };
    const juce::Colour cAccent2 { 0xff00e5cc };
    const juce::Colour cAmber   { 0xffffa500 };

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
                 || p.endsWithIgnoreCase (".mp3")  || p.endsWithIgnoreCase (".ogg"))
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
            auto r = getLocalBounds().toFloat();

            g.setColour (hover ? cPanelHi.brighter (0.1f) : cPanel);
            g.fillRoundedRectangle (r, 4.0f);
            g.setColour (hover ? cAccent2 : cStroke);
            g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, hover ? 1.5f : 1.0f);

            if (sourceThumb.getTotalLength() <= 0.0)
            {
                g.setColour (cDim);
                g.setFont (juce::Font (juce::FontOptions (13.0f)));
                g.drawText ("Drop a vocal here or click IMPORT",
                            getLocalBounds(), juce::Justification::centred);
                return;
            }

            auto wave = getLocalBounds().reduced (8, 6);
            const int half = wave.getHeight() / 2;

            // L channel
            auto topHalf = wave.removeFromTop (half).reduced (0, 2);
            g.setColour (cAccent2.withAlpha (0.9f));
            sourceThumb.drawChannel (g, topHalf, 0.0, sourceThumb.getTotalLength(), 0, 0.9f);

            // R channel
            auto botHalf = wave.reduced (0, 2);
            sourceThumb.drawChannel (g, botHalf, 0.0, sourceThumb.getTotalLength(), 1, 0.9f);

            if (renderThumb.getTotalLength() > 0.0)
            {
                g.setColour (cAmber.withAlpha (0.7f));
                renderThumb.drawChannels (g, getLocalBounds().reduced (8, 6),
                                          0.0, renderThumb.getTotalLength(), 0.9f);
            }

            if (playhead >= 0.0 && playhead <= 1.0)
            {
                const auto full = getLocalBounds().reduced (8, 0);
                const float x = full.getX() + (float) playhead * full.getWidth();
                g.setColour (cAmber);
                g.fillRect (x, (float) full.getY(), 1.5f, (float) full.getHeight());
            }

            if (progress > 0.0f && progress < 1.0f)
            {
                auto bar = getLocalBounds().removeFromBottom (4).reduced (8, 0);
                g.setColour (cStroke);
                g.fillRect (bar);
                g.setColour (cAccent);
                g.fillRect (bar.withWidth ((int) (bar.getWidth() * progress)));
            }

            if (fileName.isNotEmpty())
            {
                g.setColour (cDim);
                g.setFont (juce::Font (juce::FontOptions (10.0f)));
                g.drawText (fileName, getLocalBounds().reduced (10, 3),
                            juce::Justification::topLeft);
            }
        }

    private:
        void changeListenerCallback (juce::ChangeBroadcaster*) override { repaint(); }

        juce::AudioThumbnailCache cache;
        juce::AudioThumbnail sourceThumb, renderThumb;
        juce::String fileName;
        double playhead = -1.0;
        float  progress = 0.0f;
        bool   hover    = false;
    };
}
