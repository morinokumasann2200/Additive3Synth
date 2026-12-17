#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

Additive3AudioProcessor::Additive3AudioProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PARAMETERS", SynthParams::createParameterLayout())
{
    for (int i = 0; i < 3; ++i)
    {
        auto& o = paramPtrs.osc[static_cast<size_t>(i)];
        o.on    = apvts.getRawParameterValue(SynthParams::oscOnId(i));
        o.wave  = apvts.getRawParameterValue(SynthParams::oscWaveId(i));
        o.oct   = apvts.getRawParameterValue(SynthParams::oscOctId(i));
        o.semi  = apvts.getRawParameterValue(SynthParams::oscSemiId(i));
        o.fine  = apvts.getRawParameterValue(SynthParams::oscFineId(i));
        o.level = apvts.getRawParameterValue(SynthParams::oscLevelId(i));
    }

    paramPtrs.filterOn     = apvts.getRawParameterValue(SynthParams::filterOn);
    paramPtrs.filterType   = apvts.getRawParameterValue(SynthParams::filterType);
    paramPtrs.filterCutoff = apvts.getRawParameterValue(SynthParams::filterCutoff);
    paramPtrs.filterRes    = apvts.getRawParameterValue(SynthParams::filterRes);
    paramPtrs.filterEnv    = apvts.getRawParameterValue(SynthParams::filterEnv);

    paramPtrs.ampOn      = apvts.getRawParameterValue(SynthParams::ampOn);
    paramPtrs.ampAttack  = apvts.getRawParameterValue(SynthParams::ampAttack);
    paramPtrs.ampDecay   = apvts.getRawParameterValue(SynthParams::ampDecay);
    paramPtrs.ampSustain = apvts.getRawParameterValue(SynthParams::ampSustain);
    paramPtrs.ampRelease = apvts.getRawParameterValue(SynthParams::ampRelease);
    paramPtrs.ampGain    = apvts.getRawParameterValue(SynthParams::ampGain);

    paramPtrs.lfoOn     = apvts.getRawParameterValue(SynthParams::lfoOn);
    paramPtrs.lfoWave   = apvts.getRawParameterValue(SynthParams::lfoWave);
    paramPtrs.lfoRate   = apvts.getRawParameterValue(SynthParams::lfoRate);
    paramPtrs.lfoDepth  = apvts.getRawParameterValue(SynthParams::lfoDepth);
    paramPtrs.lfoTarget = apvts.getRawParameterValue(SynthParams::lfoTarget);

    constexpr int numVoices = 12;
    for (int i = 0; i < numVoices; ++i)
    {
        const auto seed = static_cast<std::uint32_t>(0x12345678u + static_cast<std::uint32_t>(i) * 0x9E3779B9u);
        synth.addVoice(new SynthVoice(paramPtrs, currentLfoBlockPtr, currentLfoBlockOffset, seed));
    }

    synth.addSound(new SynthSound());
}

void Additive3AudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    lfoPhase = 0.0;
    lfoBuffer.assign(static_cast<size_t>(juce::jmax(512, samplesPerBlock)), 0.0f);
    currentLfoBlockPtr = lfoBuffer.data();
    scopeRing.fill(0.0f);
    scopeWritePos.store(0, std::memory_order_relaxed);

    synth.setCurrentPlaybackSampleRate(sampleRate);
    for (int i = 0; i < synth.getNumVoices(); ++i)
    {
        if (auto* voice = dynamic_cast<SynthVoice*>(synth.getVoice(i)))
            voice->prepare(sampleRate, samplesPerBlock);
    }
}

void Additive3AudioProcessor::releaseResources()
{
    keyboardState.reset();
}

bool Additive3AudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto& mainOutput = layouts.getMainOutputChannelSet();
    return mainOutput == juce::AudioChannelSet::stereo()
        || mainOutput == juce::AudioChannelSet::mono();
}

float Additive3AudioProcessor::evaluateLfo(int waveType, double phase) noexcept
{
    switch (waveType)
    {
        case 1: // Triangle in [-1, 1]
            return static_cast<float>(phase < 0.5 ? (4.0 * phase - 1.0) : (3.0 - 4.0 * phase));
        case 2: // Square in [-1, 1]
            return (phase < 0.5) ? 1.0f : -1.0f;
        case 0: // Sine in [-1, 1]
        default:
            return static_cast<float>(std::sin(juce::MathConstants<double>::twoPi * phase));
    }
}

void Additive3AudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;

    buffer.clear();

    const int numSamples = buffer.getNumSamples();
    if (numSamples <= 0)
        return;

    keyboardState.processNextMidiBuffer(midiMessages, 0, numSamples, true);

    const int lfoWaveIdx = static_cast<int>(paramPtrs.lfoWave->load(std::memory_order_relaxed));
    const double lfoInc  = static_cast<double>(paramPtrs.lfoRate->load(std::memory_order_relaxed)) / currentSampleRate;

    const int maxChunk = static_cast<int>(lfoBuffer.size());
    int offset = 0;

    while (offset < numSamples)
    {
        const int chunkSamples = juce::jmin(maxChunk, numSamples - offset);

        for (int s = 0; s < chunkSamples; ++s)
        {
            lfoBuffer[static_cast<size_t>(s)] = evaluateLfo(lfoWaveIdx, lfoPhase);
            lfoPhase += lfoInc;
            if (lfoPhase >= 1.0)
                lfoPhase -= std::floor(lfoPhase);
        }

        currentLfoBlockPtr = lfoBuffer.data();
        currentLfoBlockOffset = offset;
        synth.renderNextBlock(buffer, midiMessages, offset, chunkSamples);

        offset += chunkSamples;
    }

    currentLfoBlockOffset = 0;

    const int numChannels = buffer.getNumChannels();

    // Gentle soft-clipper so polyphonic chords never hard-clip
    for (int ch = 0; ch < numChannels; ++ch)
    {
        float* channelData = buffer.getWritePointer(ch);
        for (int s = 0; s < numSamples; ++s)
            channelData[s] = std::tanh(channelData[s]);
    }

    // Push mono output to lock-free oscilloscope ring buffer
    if (numChannels > 0)
    {
        const float* ch0 = buffer.getReadPointer(0);
        int writeIdx = scopeWritePos.load(std::memory_order_relaxed);
        for (int s = 0; s < numSamples; ++s)
        {
            scopeRing[static_cast<size_t>(writeIdx)] = ch0[s];
            writeIdx = (writeIdx + 1) & (kScopeRingSize - 1);
        }
        scopeWritePos.store(writeIdx, std::memory_order_release);
    }
}

void Additive3AudioProcessor::copyRecentScopeSamples(float* dest, int numSamples) const noexcept
{
    if (dest == nullptr || numSamples <= 0 || numSamples > kScopeRingSize)
        return;

    const int writeIdx = scopeWritePos.load(std::memory_order_acquire);
    int readIdx = (writeIdx - numSamples + kScopeRingSize) & (kScopeRingSize - 1);

    for (int i = 0; i < numSamples; ++i)
    {
        dest[i] = scopeRing[static_cast<size_t>(readIdx)];
        readIdx = (readIdx + 1) & (kScopeRingSize - 1);
    }
}

void Additive3AudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void Additive3AudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*xmlState));
}

void Additive3AudioProcessor::applyPreset(int presetIndex)
{
    auto setParam = [this](const juce::String& id, float rawValue)
    {
        if (auto* p = apvts.getParameter(id))
            p->setValueNotifyingHost(p->convertTo0to1(rawValue));
    };

    struct PresetData
    {
        int wave[3];
        int oct[3];
        int semi[3];
        float fine[3];
        float level[3];
        int filterType;
        float cutoff, res, filterEnv;
        float attack, decay, sustain, release, gain;
        int lfoWave, lfoTarget;
        float lfoRate, lfoDepth;
    };

    static const std::array<PresetData, 6> presets {{
        // 0: Init Additive (1st + 2nd + 3rd harmonics)
        { {0, 0, 0}, {0, 1, 1}, {0, 0, 7}, {0.0f, 0.0f, 0.0f}, {0.70f, 0.35f, 0.20f},
          0, 8000.0f, 0.71f, 0.0f, 0.01f, 0.25f, 0.70f, 0.35f, 0.70f, 0, 1, 3.0f, 0.0f },
        // 1: Warm Organ (Sine + Tri harmonics + gentle vibrato)
        { {0, 0, 1}, {0, 1, 2}, {0, 0, 0}, {0.0f, 3.0f, -3.0f}, {0.80f, 0.55f, 0.25f},
          0, 4200.0f, 0.85f, 0.0f, 0.008f, 0.15f, 0.90f, 0.18f, 0.65f, 0, 0, 5.2f, 0.14f },
        // 2: Detuned Pad (3 detuned Saws + slow filter LFO + gentle env)
        { {2, 2, 1}, {0, 0, -1}, {0, 0, 0}, {-12.0f, 12.0f, 0.0f}, {0.55f, 0.55f, 0.50f},
          0, 1500.0f, 1.40f, 0.20f, 0.45f, 0.80f, 0.80f, 1.40f, 0.65f, 0, 1, 0.65f, 0.35f },
        // 3: Pluck Bass (Sub + Saw + punchy Filter Env pluck!)
        { {0, 2, 3}, {-1, 0, 0}, {0, 0, 0}, {0.0f, -5.0f, 5.0f}, {0.85f, 0.45f, 0.25f},
          0, 340.0f, 2.40f, 0.65f, 0.003f, 0.22f, 0.18f, 0.15f, 0.75f, 0, 1, 2.0f, 0.0f },
        // 4: Wobble Lead (Saw + Square + synced LFO cutoff sweep)
        { {2, 3, 0}, {0, -1, 1}, {0, 0, 0}, {6.0f, -6.0f, 0.0f}, {0.60f, 0.45f, 0.30f},
          0, 1600.0f, 2.80f, 0.0f, 0.01f, 0.30f, 0.85f, 0.25f, 0.65f, 0, 1, 4.2f, 0.55f },
        // 5: Breath Flute (Sine + Octave Tri + Pink Noise air)
        { {0, 1, 5}, {0, 1, 0}, {0, 0, 0}, {0.0f, 2.0f, 0.0f}, {0.80f, 0.22f, 0.18f},
          0, 3200.0f, 0.90f, 0.12f, 0.08f, 0.30f, 0.82f, 0.45f, 0.72f, 0, 0, 4.8f, 0.13f }
    }};

    if (presetIndex < 0 || presetIndex >= static_cast<int>(presets.size()))
        return;

    const auto& pr = presets[static_cast<size_t>(presetIndex)];
    for (int i = 0; i < 3; ++i)
    {
        setParam(SynthParams::oscOnId(i),    1.0f);
        setParam(SynthParams::oscWaveId(i),  static_cast<float>(pr.wave[i]));
        setParam(SynthParams::oscOctId(i),   static_cast<float>(pr.oct[i] + 2));
        setParam(SynthParams::oscSemiId(i),  static_cast<float>(pr.semi[i]));
        setParam(SynthParams::oscFineId(i),  pr.fine[i]);
        setParam(SynthParams::oscLevelId(i), pr.level[i]);
    }

    setParam(SynthParams::filterOn,     1.0f);
    setParam(SynthParams::filterType,   static_cast<float>(pr.filterType));
    setParam(SynthParams::filterCutoff, pr.cutoff);
    setParam(SynthParams::filterRes,    pr.res);
    setParam(SynthParams::filterEnv,    pr.filterEnv);

    setParam(SynthParams::ampOn,      1.0f);
    setParam(SynthParams::ampAttack,  pr.attack);
    setParam(SynthParams::ampDecay,   pr.decay);
    setParam(SynthParams::ampSustain, pr.sustain);
    setParam(SynthParams::ampRelease, pr.release);
    setParam(SynthParams::ampGain,    pr.gain);

    setParam(SynthParams::lfoOn,     1.0f);
    setParam(SynthParams::lfoWave,   static_cast<float>(pr.lfoWave));
    setParam(SynthParams::lfoTarget, static_cast<float>(pr.lfoTarget));
    setParam(SynthParams::lfoRate,   pr.lfoRate);
    setParam(SynthParams::lfoDepth,  pr.lfoDepth);
}

juce::AudioProcessorEditor* Additive3AudioProcessor::createEditor()
{
    return new Additive3AudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new Additive3AudioProcessor();
}
