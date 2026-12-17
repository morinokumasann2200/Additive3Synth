#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include <array>
#include <memory>
#include <vector>

class Additive3AudioProcessorEditor final : public juce::AudioProcessorEditor,
                                            private juce::Timer
{
public:
    explicit Additive3AudioProcessorEditor(Additive3AudioProcessor&);
    ~Additive3AudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    using SliderAttachment   = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboBoxAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAttachment   = juce::AudioProcessorValueTreeState::ButtonAttachment;

    struct LabeledKnob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<SliderAttachment> attachment;
    };

    struct OscControls
    {
        juce::TextButton onButton;
        std::unique_ptr<ButtonAttachment> onAtt;
        juce::ComboBox waveBox;
        std::unique_ptr<ComboBoxAttachment> waveAtt;
        juce::ComboBox octBox;
        std::unique_ptr<ComboBoxAttachment> octAtt;
        LabeledKnob semi;
        LabeledKnob fine;
        LabeledKnob level;
    };

    struct HoverHelpEntry
    {
        const juce::Component* component = nullptr;
        const juce::Rectangle<int>* rect = nullptr;
        juce::String text;
    };

    void timerCallback() override;

    void setupKnob(LabeledKnob& knob, const juce::String& title, const juce::String& paramId,
                   const juce::String& suffix, juce::Colour accent, const juce::String& helpText);
    void setupComboBox(juce::ComboBox& box, const juce::StringArray& items, const juce::String& helpText);
    void registerHelp(const juce::Component& comp, const juce::String& helpText);
    void registerRectHelp(const juce::Rectangle<int>& rect, const juce::String& helpText);
    void syncOscEnableVisuals();

    void drawSignalFlowPanel(juce::Graphics& g) const;
    void drawScopePanel(juce::Graphics& g) const;
    void drawAdsrGraph(juce::Graphics& g) const;
    void drawGuideBar(juce::Graphics& g) const;

    Additive3AudioProcessor& audioProcessor;

    juce::ComboBox presetBox;

    std::array<OscControls, 3> oscControls;

    juce::TextButton filterOnButton;
    std::unique_ptr<ButtonAttachment> filterOnAtt;
    juce::ComboBox filterTypeBox;
    std::unique_ptr<ComboBoxAttachment> filterTypeAtt;
    LabeledKnob filterCutoff;
    LabeledKnob filterRes;
    LabeledKnob filterEnv;

    juce::TextButton ampOnButton;
    std::unique_ptr<ButtonAttachment> ampOnAtt;
    LabeledKnob ampAttack;
    LabeledKnob ampDecay;
    LabeledKnob ampSustain;
    LabeledKnob ampRelease;
    LabeledKnob ampGain;

    juce::TextButton lfoOnButton;
    std::unique_ptr<ButtonAttachment> lfoOnAtt;
    juce::ComboBox lfoWaveBox;
    std::unique_ptr<ComboBoxAttachment> lfoWaveAtt;
    juce::ComboBox lfoTargetBox;
    std::unique_ptr<ComboBoxAttachment> lfoTargetAtt;
    LabeledKnob lfoRate;
    LabeledKnob lfoDepth;

    juce::MidiKeyboardComponent midiKeyboard;

    juce::Rectangle<int> signalFlowBounds;
    juce::Rectangle<int> scopeBounds;
    juce::Rectangle<int> adsrGraphBounds;
    juce::Rectangle<int> guideBarBounds;
    std::array<juce::Rectangle<int>, 6> panelBounds;

    static constexpr int kScopeFetchSamples = 1024;
    static constexpr int kScopeDrawSamples  = 512;
    std::array<float, kScopeFetchSamples> scopeSamples {};

    std::vector<HoverHelpEntry> helpEntries;
    juce::String currentHelpText;
    juce::String defaultHelpText;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Additive3AudioProcessorEditor)
};
