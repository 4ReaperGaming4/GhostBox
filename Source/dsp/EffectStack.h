#pragma once
#include <functional>
#include "Effects.h"
#include "../Parameters.h"

namespace gb
{
    class EffectStack
    {
    public:
        explicit EffectStack (juce::AudioProcessorValueTreeState& s) : apvts (s) {}

        OfflineResult render (const juce::AudioBuffer<float>& source,
                              double sampleRate,
                              std::function<void (float)> onProgress,
                              std::function<bool()> shouldCancel)
        {
            OfflineResult current;
            current.audio.makeCopyOf (source);
            current.preRoll = 0;

            int active = 0;
            for (int i = 0; i < NumSlots; ++i)
                if (slotActive (i)) ++active;

            if (active == 0) return current;

            int done = 0;
            for (int i = 0; i < NumSlots; ++i)
            {
                if (shouldCancel && shouldCancel()) return current;
                if (! slotActive (i)) continue;

                const int   type = (int) get (i, pid::type);
                const float wet  = get (i, pid::mix);

                const float a = get (i, pid::a);
                const float b = get (i, pid::b);
                const float c = get (i, pid::c);
                const float d = get (i, pid::d);
                const float e = get (i, pid::e);

                juce::AudioBuffer<float> dry;
                dry.makeCopyOf (current.audio);

                OfflineResult out = runEffect (type, current.audio, sampleRate, a, b, c, d, e);

                if (wet < 0.9999f)
                {
                    out.audio.applyGain (wet);
                    const int ch = juce::jmin (out.audio.getNumChannels(), dry.getNumChannels());
                    const int n  = juce::jmin (dry.getNumSamples(),
                                               out.audio.getNumSamples() - out.preRoll);
                    for (int k = 0; k < ch; ++k)
                        if (n > 0)
                            out.audio.addFrom (k, out.preRoll, dry, k, 0, n, 1.0f - wet);
                }

                current.audio = std::move (out.audio);
                current.preRoll += out.preRoll;

                ++done;
                if (onProgress) onProgress ((float) done / (float) active);
            }

            return current;
        }

        bool slotActive (int i) const
        {
            return (int) get (i, pid::type) > 0 && get (i, pid::bypass) < 0.5f;
        }

        void swapSlots (int from, int to)
        {
            if (from == to || from < 0 || to < 0 || from >= NumSlots || to >= NumSlots) return;

            const char* names[] = { pid::type, pid::bypass, pid::mix,
                                    pid::a, pid::b, pid::c, pid::d, pid::e };

            for (auto* name : names)
            {
                auto* pa = apvts.getParameter (slotId (from, name));
                auto* pb = apvts.getParameter (slotId (to, name));
                if (pa == nullptr || pb == nullptr) continue;

                const float va = pa->getValue();
                const float vb = pb->getValue();
                pa->setValueNotifyingHost (vb);
                pb->setValueNotifyingHost (va);
            }
        }

    private:
        float get (int slot, const char* name) const
        {
            if (auto* v = apvts.getRawParameterValue (slotId (slot, name)))
                return v->load();
            return 0.0f;
        }

        juce::AudioProcessorValueTreeState& apvts;
    };
}
