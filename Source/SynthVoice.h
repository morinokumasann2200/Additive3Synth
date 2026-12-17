#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include "Params.h"
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>

struct SynthSound final : public juce::SynthesiserSound
{
    bool appliesToNote(int) override { return true; }
    bool appliesToChannel(int) override { return true; }
};

struct ParamPointers
{
    struct Osc
    {
        std::atomic<float>* on    = nullptr;
        std::atomic<float>* wave  = nullptr;
        std::atomic<float>* oct   = nullptr;
        std::atomic<float>* semi  = nullptr;
        std::atomic<float>* fine  = nullptr;
        std::atomic<float>* level = nullptr;
    };

    std::array<Osc, 3> osc {};

    std::atomic<float>* filterOn     = nullptr;
    std::atomic<float>* filterType   = nullptr;
    std::atomic<float>* filterCutoff = nullptr;
    std::atomic<float>* filterRes    = nullptr;
    std::atomic<float>* filterEnv    = nullptr;

    std::atomic<float>* ampOn      = nullptr;
    std::atomic<float>* ampAttack  = nullptr;
    std::atomic<float>* ampDecay   = nullptr;
    std::atomic<float>* ampSustain = nullptr;
    std::atomic<float>* ampRelease = nullptr;
    std::atomic<float>* ampGain    = nullptr;

    std::atomic<float>* lfoOn     = nullptr;
    std::atomic<float>* lfoWave   = nullptr;
    std::atomic<float>* lfoRate   = nullptr;
    std::atomic<float>* lfoDepth  = nullptr;
    std::atomic<float>* lfoTarget = nullptr;
};

class SynthVoice final : public juce::SynthesiserVoice
{
public:
    SynthVoice(const ParamPointers& ptrs, const float*& lfoBufferPtr, const int& lfoOffsetRef, std::uint32_t seed)
        : params(ptrs), lfoBlockPtr(lfoBufferPtr), lfoBlockOffset(lfoOffsetRef), rngState(seed != 0 ? seed : 0x12345678u)
    {
    }

    bool canPlaySound(juce::SynthesiserSound* sound) override
    {
        return dynamic_cast<SynthSound*>(sound) != nullptr;
    }

    void prepare(double sampleRate, int samplesPerBlock)
    {
        currentSampleRate = sampleRate;
        adsr.setSampleRate(sampleRate);
        gateCoeff = 1.0f - std::exp(-1.0f / static_cast<float>(juce::jmax(1.0, sampleRate * 0.003)));

        juce::dsp::ProcessSpec spec;
        spec.sampleRate = sampleRate;
        spec.maximumBlockSize = static_cast<juce::uint32>(juce::jmax(1, samplesPerBlock));
        spec.numChannels = 1;

        filter.prepare(spec);
        filter.reset();

        for (auto& ps : pinkStates)
            ps.reset();
    }

    void startNote(int midiNoteNumber, float velocity, juce::SynthesiserSound*, int currentPitchWheelPosition) override
    {
        baseMidiNote = midiNoteNumber;
        noteVelocity = velocity;
        pitchBendSemitones = ((currentPitchWheelPosition - 8192) / 8192.0) * 2.0;
        noteIsHeld = true;

        phases.fill(0.0);
        filter.reset();

        updateAdsrParams();
        adsr.noteOn();
    }

    void stopNote(float, bool allowTailOff) override
    {
        noteIsHeld = false;
        if (allowTailOff)
        {
            adsr.noteOff();
        }
        else
        {
            adsr.reset();
            gateEnv = 0.0f;
            clearCurrentNote();
        }
    }

    void pitchWheelMoved(int newPitchWheelValue) override
    {
        pitchBendSemitones = ((newPitchWheelValue - 8192) / 8192.0) * 2.0;
    }

    void controllerMoved(int, int) override {}

    void renderNextBlock(juce::AudioBuffer<float>& outputBuffer, int startSample, int numSamples) override
    {
        if (!isVoiceActive() || numSamples <= 0)
            return;

        updateAdsrParams();

        const int filterTypeIdx = static_cast<int>(params.filterType->load(std::memory_order_relaxed));
        switch (filterTypeIdx)
        {
            case 1:  filter.setType(juce::dsp::StateVariableTPTFilterType::bandpass); break;
            case 2:  filter.setType(juce::dsp::StateVariableTPTFilterType::highpass); break;
            default: filter.setType(juce::dsp::StateVariableTPTFilterType::lowpass);  break;
        }

        const bool  filterEnabled = params.filterOn->load(std::memory_order_relaxed) > 0.5f;
        const float baseCutoff    = params.filterCutoff->load(std::memory_order_relaxed);
        const float res           = params.filterRes->load(std::memory_order_relaxed);
        const float filterEnvAmt  = params.filterEnv->load(std::memory_order_relaxed);
        const bool  ampEnabled    = params.ampOn->load(std::memory_order_relaxed) > 0.5f;
        const float gain          = params.ampGain->load(std::memory_order_relaxed);
        const bool  lfoEnabled    = params.lfoOn->load(std::memory_order_relaxed) > 0.5f;
        const float lfoDepth      = lfoEnabled ? params.lfoDepth->load(std::memory_order_relaxed) : 0.0f;
        const int   lfoTarget     = static_cast<int>(params.lfoTarget->load(std::memory_order_relaxed));

        filter.setResonance(res);

        std::array<bool, 3>   oscEnabled {};
        std::array<int, 3>    oscWaves {};
        std::array<double, 3> oscPitchOffsets {};
        std::array<float, 3>  oscLevels {};

        for (size_t i = 0; i < 3; ++i)
        {
            oscEnabled[i]        = params.osc[i].on->load(std::memory_order_relaxed) > 0.5f;
            oscWaves[i]          = static_cast<int>(params.osc[i].wave->load(std::memory_order_relaxed));
            const int octChoice  = static_cast<int>(params.osc[i].oct->load(std::memory_order_relaxed));
            const double octSemi = static_cast<double>(octChoice - 2) * 12.0;
            const double semi    = static_cast<double>(params.osc[i].semi->load(std::memory_order_relaxed));
            const double fine    = static_cast<double>(params.osc[i].fine->load(std::memory_order_relaxed));
            oscPitchOffsets[i]   = octSemi + semi + fine / 100.0;
            oscLevels[i]         = params.osc[i].level->load(std::memory_order_relaxed);
        }

        const float lfoPitchRangeSemis = lfoDepth * lfoDepth * 12.0f; // Smooth curve: gentle vibrato up to +/- 1 octave

        const double baseFreq = juce::MidiMessage::getMidiNoteInHertz(baseMidiNote);
        const float maxSafeCutoff = static_cast<float>(currentSampleRate * 0.45);
        const int numChannels = outputBuffer.getNumChannels();

        for (int s = 0; s < numSamples; ++s)
        {
            const int lfoIndex = (startSample - lfoBlockOffset) + s;
            const float lfoVal = (lfoBlockPtr != nullptr && lfoIndex >= 0) ? lfoBlockPtr[lfoIndex] : 0.0f;

            // LFO -> Pitch (up to +/- 12 semitones when Depth = 1.0)
            const double lfoSemitones = (lfoTarget == 0) ? static_cast<double>(lfoVal * lfoPitchRangeSemis) : 0.0;

            float oscSum = 0.0f;
            for (size_t i = 0; i < 3; ++i)
            {
                if (!oscEnabled[i])
                    continue;

                const float level = oscLevels[i];
                if (level <= 0.0f)
                    continue;

                const int wave = oscWaves[i];
                if (wave == 4) // White Noise
                {
                    oscSum += (nextWhiteNoise() * 0.65f) * level;
                }
                else if (wave == 5) // Pink Noise
                {
                    oscSum += pinkStates[i].process(nextWhiteNoise()) * level;
                }
                else
                {
                    const double totalSemis = oscPitchOffsets[i] + pitchBendSemitones + lfoSemitones;
                    const double freq = baseFreq * std::pow(2.0, totalSemis / 12.0);
                    const double dt = juce::jlimit(0.0, 0.49, freq / currentSampleRate);

                    oscSum += evaluateOscillator(wave, phases[i], dt) * level;

                    phases[i] += dt;
                    if (phases[i] >= 1.0)
                        phases[i] -= 1.0;
                }
            }

            // Headroom scaling for 3 summed oscillators
            float sample = oscSum * 0.35f;

            const float env = adsr.getNextSample();
            gateEnv += ((noteIsHeld ? 1.0f : 0.0f) - gateEnv) * gateCoeff;

            if (filterEnabled)
            {
                // LFO + ADSR Envelope -> Filter Cutoff (updated every 8 samples)
                if ((s & 7) == 0)
                {
                    float modOctaves = 0.0f;
                    if (lfoTarget == 1 && lfoDepth > 0.0f)
                        modOctaves += lfoVal * lfoDepth * 3.0f;
                    if (filterEnvAmt > 0.0f)
                        modOctaves += env * filterEnvAmt * 4.0f;

                    const float cutoff = (modOctaves != 0.0f)
                                             ? baseCutoff * std::pow(2.0f, modOctaves)
                                             : baseCutoff;

                    filter.setCutoffFrequency(juce::jlimit(20.0f, maxSafeCutoff, cutoff));
                }

                sample = filter.processSample(0, sample);
            }

            // LFO -> Amp (tremolo, unipolar downward attenuation in [0..1])
            const float lfoAmp = (lfoTarget == 2)
                                     ? (1.0f - lfoDepth * 0.5f * (1.0f - lfoVal))
                                     : 1.0f;

            const float activeAmpEnv = ampEnabled ? env : gateEnv;
            const float out = sample * activeAmpEnv * noteVelocity * gain * lfoAmp;

            for (int ch = 0; ch < numChannels; ++ch)
                outputBuffer.addSample(ch, startSample + s, out);
        }

        if (ampEnabled)
        {
            if (!adsr.isActive())
            {
                gateEnv = 0.0f;
                clearCurrentNote();
            }
        }
        else if (!noteIsHeld && gateEnv < 0.0005f)
        {
            gateEnv = 0.0f;
            adsr.reset();
            clearCurrentNote();
        }
    }

private:
    static float polyBlep(double t, double dt) noexcept
    {
        if (dt <= 0.0)
            return 0.0f;

        if (t < dt)
        {
            const double x = t / dt;
            return static_cast<float>(x + x - x * x - 1.0);
        }
        if (t > 1.0 - dt)
        {
            const double x = (t - 1.0) / dt;
            return static_cast<float>(x * x + x + x + 1.0);
        }
        return 0.0f;
    }

    static float evaluateOscillator(int waveType, double phase, double dt) noexcept
    {
        switch (waveType)
        {
            case 1: // Triangle
                return static_cast<float>(phase < 0.5 ? (4.0 * phase - 1.0) : (3.0 - 4.0 * phase));

            case 2: // Saw (band-limited with PolyBLEP)
                return static_cast<float>(2.0 * phase - 1.0) - polyBlep(phase, dt);

            case 3: // Square (band-limited with PolyBLEP)
            {
                const float raw = (phase < 0.5) ? 1.0f : -1.0f;
                double shifted = phase + 0.5;
                if (shifted >= 1.0)
                    shifted -= 1.0;
                return raw + polyBlep(phase, dt) - polyBlep(shifted, dt);
            }

            case 0: // Sine
            default:
                return static_cast<float>(std::sin(juce::MathConstants<double>::twoPi * phase));
        }
    }

    void updateAdsrParams()
    {
        juce::ADSR::Parameters p;
        p.attack  = params.ampAttack->load(std::memory_order_relaxed);
        p.decay   = params.ampDecay->load(std::memory_order_relaxed);
        p.sustain = params.ampSustain->load(std::memory_order_relaxed);
        p.release = params.ampRelease->load(std::memory_order_relaxed);
        adsr.setParameters(p);
    }

    struct PinkFilterState
    {
        float b0 = 0.0f, b1 = 0.0f, b2 = 0.0f, b3 = 0.0f, b4 = 0.0f, b5 = 0.0f, b6 = 0.0f;

        void reset() noexcept
        {
            b0 = b1 = b2 = b3 = b4 = b5 = b6 = 0.0f;
        }

        float process(float w) noexcept
        {
            b0 = 0.99886f * b0 + w * 0.0555179f;
            b1 = 0.99332f * b1 + w * 0.0750759f;
            b2 = 0.96900f * b2 + w * 0.1538520f;
            b3 = 0.86650f * b3 + w * 0.3104856f;
            b4 = 0.55000f * b4 + w * 0.5329522f;
            b5 = -0.7616f  * b5 - w * 0.0168980f;
            const float out = b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * 0.5362f;
            b6 = w * 0.115926f;
            return out * 0.35f;
        }
    };

    float nextWhiteNoise() noexcept
    {
        std::uint32_t x = rngState;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        rngState = x;
        return static_cast<float>(x) * (2.0f / 4294967295.0f) - 1.0f;
    }

    const ParamPointers& params;
    const float*& lfoBlockPtr;
    const int& lfoBlockOffset;

    std::uint32_t rngState = 0x12345678u;
    std::array<PinkFilterState, 3> pinkStates {};

    double currentSampleRate = 44100.0;
    int baseMidiNote = 60;
    float noteVelocity = 1.0f;
    double pitchBendSemitones = 0.0;
    bool noteIsHeld = false;
    float gateEnv = 0.0f;
    float gateCoeff = 0.01f;

    std::array<double, 3> phases { 0.0, 0.0, 0.0 };
    juce::dsp::StateVariableTPTFilter<float> filter;
    juce::ADSR adsr;
};
