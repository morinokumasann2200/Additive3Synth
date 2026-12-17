#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>

namespace SynthParams
{
    inline juce::String oscOnId(int index)    { return "osc" + juce::String(index + 1) + "_on"; }
    inline juce::String oscWaveId(int index)  { return "osc" + juce::String(index + 1) + "_wave"; }
    inline juce::String oscOctId(int index)   { return "osc" + juce::String(index + 1) + "_oct"; }
    inline juce::String oscSemiId(int index)  { return "osc" + juce::String(index + 1) + "_semi"; }
    inline juce::String oscFineId(int index)  { return "osc" + juce::String(index + 1) + "_fine"; }
    inline juce::String oscLevelId(int index) { return "osc" + juce::String(index + 1) + "_level"; }

    inline constexpr const char* filterOn     = "filter_on";
    inline constexpr const char* filterType   = "filter_type";
    inline constexpr const char* filterCutoff = "filter_cutoff";
    inline constexpr const char* filterRes    = "filter_res";
    inline constexpr const char* filterEnv    = "filter_env";

    inline constexpr const char* ampOn      = "amp_on";
    inline constexpr const char* ampAttack  = "amp_attack";
    inline constexpr const char* ampDecay   = "amp_decay";
    inline constexpr const char* ampSustain = "amp_sustain";
    inline constexpr const char* ampRelease = "amp_release";
    inline constexpr const char* ampGain    = "amp_gain";

    inline constexpr const char* lfoOn     = "lfo_on";
    inline constexpr const char* lfoWave   = "lfo_wave";
    inline constexpr const char* lfoRate   = "lfo_rate";
    inline constexpr const char* lfoDepth  = "lfo_depth";
    inline constexpr const char* lfoTarget = "lfo_target";

    inline juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
    {
        std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

        const juce::StringArray oscWaves { "Sine", "Triangle", "Saw", "Square", "White Noise", "Pink Noise" };
        const juce::StringArray oscOcts  { "Oct -2", "Oct -1", "Oct 0", "Oct +1", "Oct +2" };
        const std::array<int, 3> defaultOctChoice { 2, 3, 3 }; // 0, +1, +1
        const std::array<int, 3> defaultSemi      { 0, 0, 7 };
        const std::array<float, 3> defaultLevel   { 0.70f, 0.35f, 0.20f };

        for (int i = 0; i < 3; ++i)
        {
            const juce::String prefix = "Osc " + juce::String(i + 1) + " ";

            params.push_back(std::make_unique<juce::AudioParameterBool>(
                juce::ParameterID { oscOnId(i), 1 },
                prefix + "On",
                true));

            params.push_back(std::make_unique<juce::AudioParameterChoice>(
                juce::ParameterID { oscWaveId(i), 1 },
                prefix + "Wave",
                oscWaves,
                0));

            params.push_back(std::make_unique<juce::AudioParameterChoice>(
                juce::ParameterID { oscOctId(i), 1 },
                prefix + "Octave",
                oscOcts,
                defaultOctChoice[static_cast<size_t>(i)]));

            params.push_back(std::make_unique<juce::AudioParameterInt>(
                juce::ParameterID { oscSemiId(i), 1 },
                prefix + "Pitch",
                -12, 12, defaultSemi[static_cast<size_t>(i)]));

            params.push_back(std::make_unique<juce::AudioParameterFloat>(
                juce::ParameterID { oscFineId(i), 1 },
                prefix + "Fine",
                juce::NormalisableRange<float>(-50.0f, 50.0f, 0.1f),
                0.0f));

            params.push_back(std::make_unique<juce::AudioParameterFloat>(
                juce::ParameterID { oscLevelId(i), 1 },
                prefix + "Level",
                juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f),
                defaultLevel[static_cast<size_t>(i)]));
        }

        params.push_back(std::make_unique<juce::AudioParameterBool>(
            juce::ParameterID { filterOn, 1 },
            "Filter On",
            true));

        params.push_back(std::make_unique<juce::AudioParameterChoice>(
            juce::ParameterID { filterType, 1 },
            "Filter Type",
            juce::StringArray { "LPF", "BPF", "HPF" },
            0));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { filterCutoff, 1 },
            "Cutoff",
            juce::NormalisableRange<float>(20.0f, 20000.0f, 1.0f, 0.25f),
            8000.0f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { filterRes, 1 },
            "Resonance",
            juce::NormalisableRange<float>(0.1f, 10.0f, 0.01f, 0.4f),
            0.71f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { filterEnv, 1 },
            "Filter Env",
            juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f),
            0.0f));

        params.push_back(std::make_unique<juce::AudioParameterBool>(
            juce::ParameterID { ampOn, 1 },
            "Amp ADSR On",
            true));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { ampAttack, 1 },
            "Attack",
            juce::NormalisableRange<float>(0.001f, 3.0f, 0.001f, 0.35f),
            0.01f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { ampDecay, 1 },
            "Decay",
            juce::NormalisableRange<float>(0.005f, 3.0f, 0.001f, 0.35f),
            0.25f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { ampSustain, 1 },
            "Sustain",
            juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f),
            0.70f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { ampRelease, 1 },
            "Release",
            juce::NormalisableRange<float>(0.01f, 5.0f, 0.001f, 0.35f),
            0.35f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { ampGain, 1 },
            "Master Gain",
            juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f),
            0.70f));

        params.push_back(std::make_unique<juce::AudioParameterBool>(
            juce::ParameterID { lfoOn, 1 },
            "LFO On",
            true));

        params.push_back(std::make_unique<juce::AudioParameterChoice>(
            juce::ParameterID { lfoWave, 1 },
            "LFO Wave",
            juce::StringArray { "Sine", "Triangle", "Square" },
            0));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { lfoRate, 1 },
            "LFO Rate",
            juce::NormalisableRange<float>(0.05f, 20.0f, 0.01f, 0.4f),
            3.0f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { lfoDepth, 1 },
            "LFO Depth",
            juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f),
            0.0f));

        params.push_back(std::make_unique<juce::AudioParameterChoice>(
            juce::ParameterID { lfoTarget, 1 },
            "LFO Target",
            juce::StringArray { "Pitch", "Cutoff", "Amp" },
            1));

        return { params.begin(), params.end() };
    }
}
