#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Params.h"
#include "SynthVoice.h"
#include <array>
#include <atomic>
#include <vector>

class Additive3AudioProcessor final : public juce::AudioProcessor
{
public:
    static constexpr int kScopeRingSize = 2048;

    Additive3AudioProcessor();
    ~Additive3AudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }

    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    void applyPreset(int presetIndex);
    void copyRecentScopeSamples(float* dest, int numSamples) const noexcept;

    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState;

private:
    static float evaluateLfo(int waveType, double phase) noexcept;

    ParamPointers paramPtrs;
    juce::Synthesiser synth;

    double lfoPhase = 0.0;
    double currentSampleRate = 44100.0;
    std::vector<float> lfoBuffer;
    const float* currentLfoBlockPtr = nullptr;
    int currentLfoBlockOffset = 0;

    std::array<float, kScopeRingSize> scopeRing {};
    std::atomic<int> scopeWritePos { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Additive3AudioProcessor)
};
