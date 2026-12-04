#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

namespace gb
{
    static constexpr int NumSlots = 4;

    namespace pid
    {
        static constexpr auto outputGain = "output_gain";
        static constexpr auto globalMix  = "global_mix";
        static constexpr auto type   = "type";
        static constexpr auto bypass = "bypass";
        static constexpr auto mix    = "mix";
        static constexpr auto a      = "a";
        static constexpr auto b      = "b";
        static constexpr auto c      = "c";
        static constexpr auto d      = "d";
        static constexpr auto e      = "e";
    }

    inline juce::String slotId (int slot, const char* suffix)
    {
        return "s" + juce::String (slot + 1) + "_" + juce::String (suffix);
    }

    inline juce::StringArray typeNames()
    {
        return { "Empty", "Reverse Reverb", "Stutter", "Shimmer", "Vocal Cloud", "Lo-Fi Throw" };
    }

    inline juce::StringArray knobLabels (int type)
    {
        switch (type)
        {
            case 1: return { "Tail",   "Size",   "Word",     "Tone",   "Pitch"   };
            case 2: return { "Rate",   "Decay",  "Gate",     "Jitter", "Pitch"   };
            case 3: return { "Pitch",  "Detune", "High Cut", "Level",  "Formant" };
            case 4: return { "Size",   "Amount", "Mod",      "Filter", "Detune"  };
            case 5: return { "Band",   "Width",  "Drive",    "Delay",  "Feedback"};
            default: return { "-", "-", "-", "-", "-" };
        }
    }

    inline juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
    {
        using APF = juce::AudioParameterFloat;
        using APC = juce::AudioParameterChoice;
        using APB = juce::AudioParameterBool;
        using R   = juce::NormalisableRange<float>;

        std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;

        p.push_back (std::make_unique<APF> (juce::ParameterID { pid::outputGain, 1 },
            "Output", R (-24.0f, 12.0f, 0.1f), 0.0f));
        p.push_back (std::make_unique<APF> (juce::ParameterID { pid::globalMix, 1 },
            "Global Mix", R (0.0f, 1.0f, 0.001f), 1.0f));

        const float defs[5] = { 0.5f, 0.5f, 0.4f, 0.6f, 0.5f };
        const char* macro[5] = { pid::a, pid::b, pid::c, pid::d, pid::e };

        for (int s = 0; s < NumSlots; ++s)
        {
            const juce::String pfx = "Slot " + juce::String (s + 1) + " ";

            p.push_back (std::make_unique<APC> (juce::ParameterID { slotId (s, pid::type), 1 },
                pfx + "Type", typeNames(), 0));
            p.push_back (std::make_unique<APB> (juce::ParameterID { slotId (s, pid::bypass), 1 },
                pfx + "Bypass", false));
            p.push_back (std::make_unique<APF> (juce::ParameterID { slotId (s, pid::mix), 1 },
                pfx + "Mix", R (0.0f, 1.0f, 0.001f), 1.0f));

            for (int k = 0; k < 5; ++k)
                p.push_back (std::make_unique<APF> (juce::ParameterID { slotId (s, macro[k]), 1 },
                    pfx + "Macro " + juce::String (k + 1), R (0.0f, 1.0f, 0.001f), defs[k]));
        }

        return { p.begin(), p.end() };
    }
}
