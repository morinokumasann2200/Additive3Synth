#include "PluginEditor.h"
#include "Params.h"
#include <cmath>

namespace
{
    const juce::Colour bgColour      { 0xff13161c };
    const juce::Colour panelColour   { 0xff1c212b };
    const juce::Colour innerBgColour { 0xff151921 };
    const juce::Colour borderColour  { 0xff2d3544 };
    const juce::Colour textColour    { 0xffe6ebf2 };
    const juce::Colour subTextColour { 0xff97a3b6 };

    const std::array<juce::Colour, 6> sectionAccents {
        juce::Colour { 0xff38bdf8 }, // OSC 1 - Cyan
        juce::Colour { 0xff34d399 }, // OSC 2 - Emerald
        juce::Colour { 0xfffbbf24 }, // OSC 3 - Amber
        juce::Colour { 0xffa78bfa }, // FILTER - Violet
        juce::Colour { 0xfffb7185 }, // AMP - Rose
        juce::Colour { 0xff2dd4bf }  // LFO - Teal
    };

    const std::array<const char*, 6> sectionTitles {
        "OSC 1", "OSC 2", "OSC 3", "FILTER", "AMP (ADSR)", "LFO"
    };

    inline juce::String u8(const char* utf8Text)
    {
        return juce::String::fromUTF8(utf8Text);
    }

    inline juce::FontOptions makeUiFont(float height, int style = juce::Font::plain)
    {
    #if JUCE_MAC
        return juce::FontOptions("Hiragino Sans", height, style);
    #elif JUCE_WINDOWS
        return juce::FontOptions("Yu Gothic UI", height, style);
    #else
        return juce::FontOptions(height, style);
    #endif
    }
}

Additive3AudioProcessorEditor::Additive3AudioProcessorEditor(Additive3AudioProcessor& p)
    : AudioProcessorEditor(&p),
      audioProcessor(p),
      midiKeyboard(p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    defaultHelpText = u8("ツマミや図にマウスを乗せると、ここにわかりやすい解説が表示されます。下の鍵盤をクリックすると音が出ます！");
    currentHelpText = defaultHelpText;

    // Presets
    presetBox.addItemList({
        "Preset: Init Additive",
        "Preset: Warm Organ",
        "Preset: Detuned Pad",
        "Preset: Pluck Bass",
        "Preset: Wobble Lead",
        "Preset: Breath Flute"
    }, 1);
    presetBox.setSelectedId(1, juce::dontSendNotification);
    presetBox.setColour(juce::ComboBox::backgroundColourId, panelColour);
    presetBox.setColour(juce::ComboBox::outlineColourId, borderColour);
    presetBox.setColour(juce::ComboBox::textColourId, textColour);
    presetBox.onChange = [this]
    {
        const int idx = presetBox.getSelectedId() - 1;
        if (idx >= 0)
            audioProcessor.applyPreset(idx);
    };
    addAndMakeVisible(presetBox);
    registerHelp(presetBox, u8("プリセット切替：お手本の音色を読み込んで、各ツマミがどう設定されているか観察できます。"));

    // 3 Oscillators
    const juce::StringArray oscWaveNames { "Sine", "Triangle", "Saw", "Square", "White Noise", "Pink Noise" };
    const juce::StringArray oscOctNames  { "Oct -2", "Oct -1", "Oct 0", "Oct +1", "Oct +2" };
    for (int i = 0; i < 3; ++i)
    {
        auto& oc = oscControls[static_cast<size_t>(i)];
        const auto accent = sectionAccents[static_cast<size_t>(i)];
        const juce::String numStr(i + 1);

        oc.onButton.setClickingTogglesState(true);
        oc.onButton.setButtonText("ON");
        oc.onButton.setColour(juce::TextButton::buttonColourId, juce::Colour { 0xff28303e });
        oc.onButton.setColour(juce::TextButton::buttonOnColourId, accent);
        oc.onButton.setColour(juce::TextButton::textColourOffId, subTextColour);
        oc.onButton.setColour(juce::TextButton::textColourOnId, juce::Colour { 0xff0f1318 });
        addAndMakeVisible(oc.onButton);
        oc.onAtt = std::make_unique<ButtonAttachment>(
            audioProcessor.apvts, SynthParams::oscOnId(i), oc.onButton);
        oc.onButton.onClick = [this] { syncOscEnableVisuals(); };
        registerHelp(oc.onButton,
            u8("OSC ") + numStr + u8(" ON/OFF：音量ツマミの位置を保ったまま、このオシレーターだけを鳴らす／消す実験ができます。"));

        setupComboBox(oc.waveBox, oscWaveNames,
            u8("OSC ") + numStr + u8(" 波形：音の基本キャラクターを選びます（Sine=丸い純音、Saw/Square=倍音豊富、Noise=息や打撃感）。"));
        oc.waveAtt = std::make_unique<ComboBoxAttachment>(
            audioProcessor.apvts, SynthParams::oscWaveId(i), oc.waveBox);

        setupComboBox(oc.octBox, oscOctNames,
            u8("OSC ") + numStr + u8(" Octave（オクターブ）：音域をオクターブ単位（-2〜+2）で切り替えます（+1で倍の高さ、-1でサブベース）。"));
        oc.octAtt = std::make_unique<ComboBoxAttachment>(
            audioProcessor.apvts, SynthParams::oscOctId(i), oc.octBox);

        setupKnob(oc.semi, "Pitch", SynthParams::oscSemiId(i), " st", accent,
            u8("OSC ") + numStr + u8(" Pitch（半音）：1オクターブ内（-12〜+12半音）で音程を調整します（+7で完全5度のハモり・倍音になります）。"));
        setupKnob(oc.fine, "Fine", SynthParams::oscFineId(i), " ct", accent,
            u8("OSC ") + numStr + u8(" Fine（微調整）：1半音の1/100単位（セント）でわずかに音程をズラし、音の厚みやうねりを作ります。"));
        setupKnob(oc.level, "Level", SynthParams::oscLevelId(i), "", accent,
            u8("OSC ") + numStr + u8(" Level（音量）：このオシレーターを混ぜる量です。3つのOSCがここで足し合わされます（加算）。"));
    }

    // Filter
    filterOnButton.setClickingTogglesState(true);
    filterOnButton.setButtonText("ON");
    filterOnButton.setColour(juce::TextButton::buttonColourId, juce::Colour { 0xff28303e });
    filterOnButton.setColour(juce::TextButton::buttonOnColourId, sectionAccents[3]);
    filterOnButton.setColour(juce::TextButton::textColourOffId, subTextColour);
    filterOnButton.setColour(juce::TextButton::textColourOnId, juce::Colour { 0xff0f1318 });
    addAndMakeVisible(filterOnButton);
    filterOnAtt = std::make_unique<ButtonAttachment>(
        audioProcessor.apvts, SynthParams::filterOn, filterOnButton);
    filterOnButton.onClick = [this] { syncOscEnableVisuals(); };
    registerHelp(filterOnButton,
        u8("FILTER ON/OFF：OFFにするとフィルターをバイパス（素通り）し、削る前の原音とワンクリックで聴き比べできます。"));

    setupComboBox(filterTypeBox, { "LPF", "BPF", "HPF" },
        u8("フィルター種類：LPF=高音を削って丸くする（基本）、BPF=中音だけ通す、HPF=低音を削って軽くします。"));
    filterTypeAtt = std::make_unique<ComboBoxAttachment>(
        audioProcessor.apvts, SynthParams::filterType, filterTypeBox);

    setupKnob(filterCutoff, "Cutoff", SynthParams::filterCutoff, " Hz", sectionAccents[3],
        u8("Cutoff（カットオフ）：音を削り始める境目の高さです。LPFで下げると音がこもって温かくなり、波形の角が丸まります。"));
    setupKnob(filterRes, "Res", SynthParams::filterRes, "", sectionAccents[3],
        u8("Resonance（レゾナンス）：Cutoff付近の周波数を強調します。上げると「ミョーン」「ピー」というシンセ独特のクセが出ます。"));
    setupKnob(filterEnv, "Env", SynthParams::filterEnv, "", sectionAccents[3],
        u8("Filter Env：鍵盤を押した瞬間にAMPのADSR曲線でCutoffを動かします。Cutoffを低めにして上げると「ポコッ／ビヨーン」と鳴ります！"));

    // Amp (ADSR)
    ampOnButton.setClickingTogglesState(true);
    ampOnButton.setButtonText("ADSR:ON");
    ampOnButton.setColour(juce::TextButton::buttonColourId, juce::Colour { 0xff28303e });
    ampOnButton.setColour(juce::TextButton::buttonOnColourId, sectionAccents[4]);
    ampOnButton.setColour(juce::TextButton::textColourOffId, subTextColour);
    ampOnButton.setColour(juce::TextButton::textColourOnId, juce::Colour { 0xff0f1318 });
    addAndMakeVisible(ampOnButton);
    ampOnAtt = std::make_unique<ButtonAttachment>(
        audioProcessor.apvts, SynthParams::ampOn, ampOnButton);
    ampOnButton.onClick = [this] { syncOscEnableVisuals(); };
    registerHelp(ampOnButton,
        u8("ADSR:ON/OFF：OFFにするとADSRの時間変化だけをパスし、オルガンのように押している間だけ一定音量で鳴る状態と比較できます。"));

    setupKnob(ampAttack, "Attack", SynthParams::ampAttack, " s", sectionAccents[4],
        u8("Attack（立ち上がり時間）：鍵盤を押してから最大音量に達するまでの時間。短いと打楽器風、長いとふわっと鳴るパッドになります。"));
    setupKnob(ampDecay, "Decay", SynthParams::ampDecay, " s", sectionAccents[4],
        u8("Decay（減衰時間）：最大音量に達したあと、Sustain（持続音量）まで落ち着くまでの時間です。"));
    setupKnob(ampSustain, "Sustain", SynthParams::ampSustain, "", sectionAccents[4],
        u8("Sustain（持続音量）：※これだけ時間ではなく「音量」！鍵盤を押し続けているあいだ鳴り続ける音量レベルです。"));
    setupKnob(ampRelease, "Release", SynthParams::ampRelease, " s", sectionAccents[4],
        u8("Release（余韻の時間）：鍵盤から指を離したあと、音が完全に消えるまでの余韻の長さです。"));
    setupKnob(ampGain, "Master", SynthParams::ampGain, "", sectionAccents[4],
        u8("Master（全体音量）：シンセサイザー全体の最終出力ボリュームです。"));

    // LFO
    lfoOnButton.setClickingTogglesState(true);
    lfoOnButton.setButtonText("ON");
    lfoOnButton.setColour(juce::TextButton::buttonColourId, juce::Colour { 0xff28303e });
    lfoOnButton.setColour(juce::TextButton::buttonOnColourId, sectionAccents[5]);
    lfoOnButton.setColour(juce::TextButton::textColourOffId, subTextColour);
    lfoOnButton.setColour(juce::TextButton::textColourOnId, juce::Colour { 0xff0f1318 });
    addAndMakeVisible(lfoOnButton);
    lfoOnAtt = std::make_unique<ButtonAttachment>(
        audioProcessor.apvts, SynthParams::lfoOn, lfoOnButton);
    lfoOnButton.onClick = [this] { syncOscEnableVisuals(); };
    registerHelp(lfoOnButton,
        u8("LFO ON/OFF：Depthツマミの位置を保ったまま、揺れのあり／なしをワンクリックで聴き比べできます。"));

    setupComboBox(lfoWaveBox, { "Sine", "Triangle", "Square" },
        u8("LFO 波形：音を揺らす波の形です（Sine/Triangle=なめらかに揺れる、Square=カクカク交互に切り替わる）。"));
    lfoWaveAtt = std::make_unique<ComboBoxAttachment>(
        audioProcessor.apvts, SynthParams::lfoWave, lfoWaveBox);

    setupComboBox(lfoTargetBox, { "Pitch", "Cutoff", "Amp" },
        u8("LFO Target（揺らす対象）：Pitch=ビブラート（音程・最大±1oct）、Cutoff=ワウ効果（明るさ）、Amp=トレモロ（音量）の3択です。"));
    lfoTargetAtt = std::make_unique<ComboBoxAttachment>(
        audioProcessor.apvts, SynthParams::lfoTarget, lfoTargetBox);

    setupKnob(lfoRate, "Rate", SynthParams::lfoRate, " Hz", sectionAccents[5],
        u8("LFO Rate（揺れる速さ）：1秒間に何回揺らすか（Hz）を決めます。数値が大きいほど高速に揺れます。"));
    setupKnob(lfoDepth, "Depth", SynthParams::lfoDepth, "", sectionAccents[5],
        u8("LFO Depth（揺れの深さ）：0だと揺れません。上げていくと、Targetで選んだ項目が周期的に大きく揺れ始めます！"));

    // MIDI Keyboard (Full 88-key piano range: A0 = 21 to C8 = 108, 52 white keys)
    midiKeyboard.setOctaveForMiddleC(4);
    midiKeyboard.setAvailableRange(21, 108);
    midiKeyboard.setScrollButtonsVisible(false);
    midiKeyboard.setKeyWidth(20.0f);
    midiKeyboard.setLowestVisibleKey(21);
    addAndMakeVisible(midiKeyboard);
    registerHelp(midiKeyboard, u8("88鍵キーボード（A0〜C8）：クリックやドラッグで低音から高音まで試奏できます。上の波形モニターを見ながら音色の変化を確かめましょう！"));

    // Visual educational areas
    registerRectHelp(signalFlowBounds,
        u8("シグナルフロー（音の流れ）：音は「OSC（作る）→ FILTER（削る）→ AMP（音量の形）」の順に進み、LFOやEnvが横から動きを与えます。"));
    registerRectHelp(scopeBounds,
        u8("リアルタイム波形モニター：いま鳴っている音の波の形です。OSCを足したりCutoffを下げると、波の形がその場で変わるのが見えます！"));
    registerRectHelp(adsrGraphBounds,
        u8("ADSRエンベロープ図：鍵盤を押してから離すまでの「音量の時間変化」の形です。A・D・Rは横幅（時間）、Sは高さ（音量）が変わります。"));

    setSize(1068, 680);
    syncOscEnableVisuals();
    startTimerHz(30);
}

Additive3AudioProcessorEditor::~Additive3AudioProcessorEditor()
{
    stopTimer();
}

void Additive3AudioProcessorEditor::registerHelp(const juce::Component& comp, const juce::String& helpText)
{
    helpEntries.push_back({ &comp, nullptr, helpText });
}

void Additive3AudioProcessorEditor::registerRectHelp(const juce::Rectangle<int>& rect, const juce::String& helpText)
{
    helpEntries.push_back({ nullptr, &rect, helpText });
}

void Additive3AudioProcessorEditor::setupComboBox(juce::ComboBox& box, const juce::StringArray& items,
                                                  const juce::String& helpText)
{
    box.addItemList(items, 1);
    box.setColour(juce::ComboBox::backgroundColourId, innerBgColour);
    box.setColour(juce::ComboBox::outlineColourId, borderColour);
    box.setColour(juce::ComboBox::textColourId, textColour);
    addAndMakeVisible(box);
    registerHelp(box, helpText);
}

void Additive3AudioProcessorEditor::setupKnob(LabeledKnob& knob, const juce::String& title,
                                              const juce::String& paramId, const juce::String& suffix,
                                              juce::Colour accent, const juce::String& helpText)
{
    knob.slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    knob.slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 64, 17);
    knob.slider.setTextValueSuffix(suffix);
    knob.slider.setColour(juce::Slider::rotarySliderFillColourId, accent);
    knob.slider.setColour(juce::Slider::thumbColourId, accent);
    knob.slider.setColour(juce::Slider::rotarySliderOutlineColourId, borderColour);
    knob.slider.setColour(juce::Slider::textBoxTextColourId, textColour);
    knob.slider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    addAndMakeVisible(knob.slider);

    knob.label.setText(title, juce::dontSendNotification);
    knob.label.setJustificationType(juce::Justification::centred);
    knob.label.setColour(juce::Label::textColourId, subTextColour);
    knob.label.setFont(makeUiFont(12.0f, juce::Font::bold));
    addAndMakeVisible(knob.label);

    knob.attachment = std::make_unique<SliderAttachment>(audioProcessor.apvts, paramId, knob.slider);

    registerHelp(knob.slider, helpText);
    registerHelp(knob.label, helpText);
}

void Additive3AudioProcessorEditor::syncOscEnableVisuals()
{
    for (auto& oc : oscControls)
    {
        const bool isOn = oc.onButton.getToggleState();
        const bool isNoise = (oc.waveBox.getSelectedId() >= 5);

        oc.onButton.setButtonText(isOn ? "ON" : "OFF");

        const float baseAlpha = isOn ? 1.0f : 0.38f;
        const float pitchAlpha = isOn ? (isNoise ? 0.42f : 1.0f) : 0.38f;

        oc.waveBox.setAlpha(baseAlpha);
        oc.octBox.setAlpha(pitchAlpha);
        oc.semi.slider.setAlpha(pitchAlpha);
        oc.fine.slider.setAlpha(pitchAlpha);
        oc.level.slider.setAlpha(baseAlpha);
    }

    const bool filterIsOn = filterOnButton.getToggleState();
    filterOnButton.setButtonText(filterIsOn ? "ON" : "OFF");
    const float filterAlpha = filterIsOn ? 1.0f : 0.38f;
    filterTypeBox.setAlpha(filterAlpha);
    filterCutoff.slider.setAlpha(filterAlpha);
    filterRes.slider.setAlpha(filterAlpha);
    filterEnv.slider.setAlpha(filterAlpha);

    const bool ampIsOn = ampOnButton.getToggleState();
    ampOnButton.setButtonText(ampIsOn ? "ADSR:ON" : "ADSR:OFF");
    const float ampAlpha = ampIsOn ? 1.0f : 0.38f;
    ampAttack.slider.setAlpha(ampAlpha);
    ampDecay.slider.setAlpha(ampAlpha);
    ampSustain.slider.setAlpha(ampAlpha);
    ampRelease.slider.setAlpha(ampAlpha);

    const bool lfoIsOn = lfoOnButton.getToggleState();
    lfoOnButton.setButtonText(lfoIsOn ? "ON" : "OFF");
    const float lfoAlpha = lfoIsOn ? 1.0f : 0.38f;
    lfoWaveBox.setAlpha(lfoAlpha);
    lfoTargetBox.setAlpha(lfoAlpha);
    lfoRate.slider.setAlpha(lfoAlpha);
    lfoDepth.slider.setAlpha(lfoAlpha);
}

void Additive3AudioProcessorEditor::timerCallback()
{
    audioProcessor.copyRecentScopeSamples(scopeSamples.data(), kScopeFetchSamples);
    syncOscEnableVisuals();

    // Update hover guide text
    juce::String hovered = defaultHelpText;
    if (isShowing())
    {
        const auto mouseScreen = juce::Desktop::getInstance().getMainMouseSource().getScreenPosition().roundToInt();
        const auto localPos = getLocalPoint(nullptr, mouseScreen);

        if (getLocalBounds().contains(localPos))
        {
            for (const auto& entry : helpEntries)
            {
                if (entry.component != nullptr && entry.component->isVisible())
                {
                    if (entry.component->getScreenBounds().contains(mouseScreen))
                    {
                        hovered = entry.text;
                        break;
                    }
                }
                else if (entry.rect != nullptr && entry.rect->contains(localPos))
                {
                    hovered = entry.text;
                    break;
                }
            }
        }
    }

    currentHelpText = hovered;
    repaint();
}

void Additive3AudioProcessorEditor::drawSignalFlowPanel(juce::Graphics& g) const
{
    const auto bounds = signalFlowBounds.toFloat();
    g.setColour(panelColour);
    g.fillRoundedRectangle(bounds, 8.0f);
    g.setColour(borderColour);
    g.drawRoundedRectangle(bounds, 8.0f, 1.0f);

    g.setColour(subTextColour);
    g.setFont(makeUiFont(11.0f, juce::Font::bold));
    g.drawText(u8("SIGNAL FLOW（音ができるまでの流れ）"),
               signalFlowBounds.getX() + 12, signalFlowBounds.getY() + 5,
               300, 16, juce::Justification::centredLeft);

    // 3 main audio stages
    const float yTop = bounds.getY() + 24.0f;
    const float boxH = 38.0f;
    const float startX = bounds.getX() + 12.0f;
    const float availW = bounds.getWidth() - 24.0f;
    const float arrowGap = 24.0f;
    const float boxW = (availW - arrowGap * 2.0f) / 3.0f;

    const bool anyOscOn = oscControls[0].onButton.getToggleState()
                       || oscControls[1].onButton.getToggleState()
                       || oscControls[2].onButton.getToggleState();
    const bool filterIsOn = filterOnButton.getToggleState();
    const bool ampIsOn    = ampOnButton.getToggleState();

    struct StageInfo
    {
        const char* title;
        const char* descOn;
        const char* descOff;
        juce::Colour colour;
        bool enabled;
    };

    const std::array<StageInfo, 3> stages {{
        { "1. OSC 1+2+3", "音の波・ノイズを作る",   "OFF（全OSCミュート中）", sectionAccents[0], anyOscOn },
        { "2. FILTER",    "明るさを削る・整える",   "OFF（フィルター素通り）", sectionAccents[3], filterIsOn },
        { "3. AMP (ADSR)","音量の時間変化をつける", "OFF（一定音量ゲート）",   sectionAccents[4], ampIsOn }
    }};

    for (size_t i = 0; i < 3; ++i)
    {
        const float x = startX + static_cast<float>(i) * (boxW + arrowGap);
        const juce::Rectangle<float> box(x, yTop, boxW, boxH);
        const bool stEnabled = stages[i].enabled;

        g.setColour(innerBgColour);
        g.fillRoundedRectangle(box, 6.0f);
        g.setColour(stEnabled ? stages[i].colour.withAlpha(0.75f) : borderColour);
        g.drawRoundedRectangle(box, 6.0f, 1.3f);

        g.setColour(stEnabled ? stages[i].colour : subTextColour.withAlpha(0.6f));
        g.setFont(makeUiFont(11.5f, juce::Font::bold));
        g.drawText(stages[i].title, static_cast<int>(x) + 8, static_cast<int>(yTop) + 3,
                   static_cast<int>(boxW) - 16, 16, juce::Justification::centredLeft);

        g.setColour(subTextColour.withAlpha(stEnabled ? 1.0f : 0.65f));
        g.setFont(makeUiFont(10.5f));
        g.drawText(u8(stEnabled ? stages[i].descOn : stages[i].descOff),
                   static_cast<int>(x) + 8, static_cast<int>(yTop) + 19,
                   static_cast<int>(boxW) - 16, 15, juce::Justification::centredLeft);

        // Active OSC indicator dots inside Stage 1
        if (i == 0)
        {
            for (size_t o = 0; o < 3; ++o)
            {
                const bool on = oscControls[o].onButton.getToggleState();
                g.setColour(on ? sectionAccents[o] : borderColour);
                g.fillEllipse(x + boxW - 36.0f + static_cast<float>(o) * 10.0f, yTop + 7.0f, 6.5f, 6.5f);
            }
        }

        // Arrow to next stage
        if (i < 2)
        {
            const float ax1 = x + boxW + 4.0f;
            const float ax2 = x + boxW + arrowGap - 4.0f;
            const float ay  = yTop + boxH * 0.5f;
            g.setColour(textColour.withAlpha(0.65f));
            g.drawArrow(juce::Line<float>(ax1, ay, ax2, ay), 2.0f, 7.0f, 6.0f);
        }
    }

    // Bottom modulation status line inside Signal Flow panel
    const bool lfoIsOn = lfoOnButton.getToggleState();
    const int lfoTarget = lfoTargetBox.getSelectedId() - 1;
    const float lfoDepthVal = static_cast<float>(lfoDepth.slider.getValue());
    const float filterEnvVal = static_cast<float>(filterEnv.slider.getValue());

    const juce::String targetNames[3] {
        u8("OSC Pitch（音程ビブラート）"),
        u8("Filter Cutoff（明るさワウ）"),
        u8("Amp（音量トレモロ）")
    };
    const juce::String activeTarget = (lfoTarget >= 0 && lfoTarget < 3) ? targetNames[lfoTarget] : targetNames[1];
    const bool lfoActive = lfoIsOn && (lfoDepthVal > 0.01f);

    const int modY = signalFlowBounds.getBottom() - 23;
    g.setColour(lfoActive ? sectionAccents[5] : subTextColour.withAlpha(0.75f));
    g.setFont(makeUiFont(11.0f, lfoActive ? juce::Font::bold : juce::Font::plain));
    const juce::String lfoStateSuffix = !lfoIsOn
                                            ? u8(" [OFF]")
                                            : (lfoDepthVal > 0.01f ? u8(" [動作中]") : u8(" (Depthを上げると揺れます)"));
    const juce::String lfoStatus = u8("LFO 揺らし先: ") + activeTarget + lfoStateSuffix;
    g.drawText(lfoStatus, signalFlowBounds.getX() + 12, modY, 340, 18, juce::Justification::centredLeft);

    const bool filterEnvActive = filterIsOn && (filterEnvVal > 0.01f);
    g.setColour(filterEnvActive ? sectionAccents[3] : subTextColour.withAlpha(0.65f));
    g.setFont(makeUiFont(11.0f, filterEnvActive ? juce::Font::bold : juce::Font::plain));
    g.drawText(!filterIsOn ? u8("Filter: OFF")
                           : (filterEnvVal > 0.01f ? u8("Filter Env: ON (ADSR→Cutoff)") : u8("Filter Env: OFF")),
               signalFlowBounds.getRight() - 195, modY, 183, 18, juce::Justification::centredRight);
}

void Additive3AudioProcessorEditor::drawScopePanel(juce::Graphics& g) const
{
    const auto bounds = scopeBounds.toFloat();
    g.setColour(panelColour);
    g.fillRoundedRectangle(bounds, 8.0f);
    g.setColour(borderColour);
    g.drawRoundedRectangle(bounds, 8.0f, 1.0f);

    g.setColour(subTextColour);
    g.setFont(makeUiFont(11.0f, juce::Font::bold));
    g.drawText(u8("WAVEFORM（リアルタイム波形モニター）"),
               scopeBounds.getX() + 12, scopeBounds.getY() + 5,
               280, 16, juce::Justification::centredLeft);

    const auto plotRect = scopeBounds.reduced(10, 8).withTrimmedTop(16).toFloat();
    g.setColour(innerBgColour);
    g.fillRoundedRectangle(plotRect, 5.0f);

    // Center zero line
    const float midY = plotRect.getCentreY();
    g.setColour(borderColour.withAlpha(0.7f));
    g.drawHorizontalLine(juce::roundToInt(midY), plotRect.getX() + 4.0f, plotRect.getRight() - 4.0f);

    float peak = 0.0f;
    for (float s : scopeSamples)
        peak = juce::jmax(peak, std::abs(s));

    if (peak < 0.002f)
    {
        g.setColour(subTextColour.withAlpha(0.7f));
        g.setFont(makeUiFont(11.5f));
        g.drawText(u8("下の鍵盤を弾くと、ここに音の波形が表示されます"),
                   plotRect.toNearestInt(), juce::Justification::centred);
        return;
    }

    // Rising zero-crossing trigger for stable waveform display
    int triggerIdx = 0;
    const int maxSearch = kScopeFetchSamples - kScopeDrawSamples - 2;
    for (int i = 16; i < maxSearch; ++i)
    {
        if (scopeSamples[static_cast<size_t>(i)] <= 0.0f && scopeSamples[static_cast<size_t>(i + 1)] > 0.0f)
        {
            triggerIdx = i;
            break;
        }
    }

    const float normScale = (peak > 0.85f) ? (0.85f / peak) : 1.0f;
    const float halfH = (plotRect.getHeight() * 0.44f) * normScale;
    const float plotX = plotRect.getX() + 4.0f;
    const float plotW = plotRect.getWidth() - 8.0f;

    juce::Path wavePath;
    for (int i = 0; i < kScopeDrawSamples; ++i)
    {
        const float x = plotX + (static_cast<float>(i) / static_cast<float>(kScopeDrawSamples - 1)) * plotW;
        const float sample = scopeSamples[static_cast<size_t>(triggerIdx + i)];
        const float y = midY - juce::jlimit(-1.1f, 1.1f, sample) * halfH;

        if (i == 0)
            wavePath.startNewSubPath(x, y);
        else
            wavePath.lineTo(x, y);
    }

    g.setColour(sectionAccents[0].withAlpha(0.22f));
    g.strokePath(wavePath, juce::PathStrokeType(4.0f));

    g.setColour(sectionAccents[0]);
    g.strokePath(wavePath, juce::PathStrokeType(1.8f));
}

void Additive3AudioProcessorEditor::drawAdsrGraph(juce::Graphics& g) const
{
    if (adsrGraphBounds.isEmpty())
        return;

    const auto box = adsrGraphBounds.toFloat();
    g.setColour(innerBgColour);
    g.fillRoundedRectangle(box, 6.0f);
    g.setColour(borderColour);
    g.drawRoundedRectangle(box, 6.0f, 1.0f);

    if (!ampOnButton.getToggleState())
    {
        const float gx1 = box.getX() + 26.0f;
        const float gx2 = box.getRight() - 26.0f;
        const float gyTop = box.getY() + 10.0f;
        const float gyBot = box.getBottom() - 10.0f;

        juce::Path gatePath;
        gatePath.startNewSubPath(gx1, gyBot);
        gatePath.lineTo(gx1, gyTop);
        gatePath.lineTo(gx2, gyTop);
        gatePath.lineTo(gx2, gyBot);

        g.setColour(sectionAccents[4].withAlpha(0.10f));
        g.fillRect(juce::Rectangle<float>(gx1, gyTop, gx2 - gx1, gyBot - gyTop));
        g.setColour(sectionAccents[4].withAlpha(0.55f));
        g.strokePath(gatePath, juce::PathStrokeType(1.8f));

        g.setColour(subTextColour);
        g.setFont(makeUiFont(11.0f, juce::Font::bold));
        g.drawText(u8("ADSR OFF（鍵盤を押している間だけ一定音量）"),
                   adsrGraphBounds, juce::Justification::centred);
        return;
    }

    const float atk = static_cast<float>(ampAttack.slider.getValue());
    const float dec = static_cast<float>(ampDecay.slider.getValue());
    const float sus = juce::jlimit(0.0f, 1.0f, static_cast<float>(ampSustain.slider.getValue()));
    const float rel = static_cast<float>(ampRelease.slider.getValue());

    // Non-linear width mapping so both fast ms and multi-second settings remain readable
    const float aNorm = std::sqrt(juce::jlimit(0.0f, 1.0f, atk / 3.0f));
    const float dNorm = std::sqrt(juce::jlimit(0.0f, 1.0f, dec / 3.0f));
    const float rNorm = std::sqrt(juce::jlimit(0.0f, 1.0f, rel / 5.0f));

    const float padX = 12.0f;
    const float left = box.getX() + padX;
    const float right = box.getRight() - padX;
    const float top = box.getY() + 8.0f;
    const float bottom = box.getBottom() - 14.0f;
    const float totalW = right - left;
    const float totalH = bottom - top;

    const float segA = totalW * (0.04f + 0.25f * aNorm);
    const float segD = totalW * (0.05f + 0.24f * dNorm);
    const float segR = totalW * (0.05f + 0.25f * rNorm);
    const float segS = juce::jmax(totalW * 0.14f, totalW - (segA + segD + segR));

    const float x0 = left;
    const float xA = x0 + segA;
    const float xD = xA + segD;
    const float xS = xD + segS;
    const float xR = juce::jmin(right, xS + segR);

    const float yPeak = top;
    const float ySus  = bottom - sus * totalH;

    juce::Path envLine;
    envLine.startNewSubPath(x0, bottom);
    envLine.lineTo(xA, yPeak);
    envLine.lineTo(xD, ySus);
    envLine.lineTo(xS, ySus);
    envLine.lineTo(xR, bottom);

    juce::Path envFill(envLine);
    envFill.closeSubPath();

    const auto accent = sectionAccents[4];
    g.setColour(accent.withAlpha(0.18f));
    g.fillPath(envFill);

    g.setColour(accent);
    g.strokePath(envLine, juce::PathStrokeType(2.0f));

    for (const auto pt : { juce::Point<float>(xA, yPeak), juce::Point<float>(xD, ySus),
                           juce::Point<float>(xS, ySus),  juce::Point<float>(xR, bottom) })
    {
        g.fillEllipse(pt.x - 3.0f, pt.y - 3.0f, 6.0f, 6.0f);
    }

    g.setColour(subTextColour);
    g.setFont(makeUiFont(10.0f, juce::Font::bold));
    g.drawText("A", juce::roundToInt((x0 + xA) * 0.5f) - 8, juce::roundToInt(bottom) + 1, 16, 12, juce::Justification::centred);
    g.drawText("D", juce::roundToInt((xA + xD) * 0.5f) - 8, juce::roundToInt(bottom) + 1, 16, 12, juce::Justification::centred);
    g.drawText("S", juce::roundToInt((xD + xS) * 0.5f) - 8, juce::roundToInt(bottom) + 1, 16, 12, juce::Justification::centred);
    g.drawText("R", juce::roundToInt((xS + xR) * 0.5f) - 8, juce::roundToInt(bottom) + 1, 16, 12, juce::Justification::centred);
}

void Additive3AudioProcessorEditor::drawGuideBar(juce::Graphics& g) const
{
    const auto box = guideBarBounds.toFloat();
    g.setColour(juce::Colour { 0xff19212e });
    g.fillRoundedRectangle(box, 7.0f);
    g.setColour(sectionAccents[0].withAlpha(0.45f));
    g.drawRoundedRectangle(box, 7.0f, 1.0f);

    const juce::Rectangle<float> badge(box.getX() + 8.0f, box.getY() + 6.0f, 52.0f, box.getHeight() - 12.0f);
    g.setColour(sectionAccents[0]);
    g.fillRoundedRectangle(badge, 4.0f);

    g.setColour(juce::Colour { 0xff0f1318 });
    g.setFont(makeUiFont(11.0f, juce::Font::bold));
    g.drawText(u8("ガイド"), badge.toNearestInt(), juce::Justification::centred);

    g.setColour(textColour);
    g.setFont(makeUiFont(12.5f));
    g.drawText(currentHelpText,
               guideBarBounds.getX() + 68, guideBarBounds.getY(),
               guideBarBounds.getWidth() - 78, guideBarBounds.getHeight(),
               juce::Justification::centredLeft, true);
}

void Additive3AudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(bgColour);

    // Header
    g.setColour(textColour);
    g.setFont(makeUiFont(20.0f, juce::Font::bold));
    g.drawText("ADDITIVE 3", 16, 8, 170, 26, juce::Justification::centredLeft);

    g.setColour(subTextColour);
    g.setFont(makeUiFont(12.5f));
    g.drawText(u8("はじめての加算シンセサイザー  |  3 OSC + Filter + Amp + LFO"),
               156, 10, 520, 22, juce::Justification::centredLeft);

    // Educational panels
    drawSignalFlowPanel(g);
    drawScopePanel(g);

    // 6 Section panels
    for (size_t i = 0; i < panelBounds.size(); ++i)
    {
        const auto bounds = panelBounds[i].toFloat();
        g.setColour(panelColour);
        g.fillRoundedRectangle(bounds, 8.0f);

        g.setColour(borderColour);
        g.drawRoundedRectangle(bounds, 8.0f, 1.0f);

        g.setColour(sectionAccents[i]);
        g.fillRoundedRectangle(bounds.getX() + 10.0f, bounds.getY() + 8.0f, 4.0f, 16.0f, 2.0f);

        g.setColour(textColour);
        g.setFont(makeUiFont(13.0f, juce::Font::bold));
        g.drawText(sectionTitles[i],
                   static_cast<int>(bounds.getX()) + 20,
                   static_cast<int>(bounds.getY()) + 6,
                   160, 20, juce::Justification::centredLeft);
    }

    drawAdsrGraph(g);
    drawGuideBar(g);
}

void Additive3AudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced(14, 8);

    // 1. Header row
    auto header = area.removeFromTop(32);
    presetBox.setBounds(header.removeFromRight(220).reduced(0, 2));
    area.removeFromTop(6);

    // 2. Signal Flow + Oscilloscope row
    auto visualRow = area.removeFromTop(88);
    const int gap = 10;
    const int flowWidth = juce::roundToInt(static_cast<float>(visualRow.getWidth() - gap) * 0.56f);
    signalFlowBounds = visualRow.removeFromLeft(flowWidth);
    visualRow.removeFromLeft(gap);
    scopeBounds = visualRow;
    area.removeFromTop(8);

    // Bottom 88-key MIDI keyboard + Hover Guide Bar
    const auto kbBounds = area.removeFromBottom(76);
    midiKeyboard.setBounds(kbBounds);
    midiKeyboard.setKeyWidth(static_cast<float>(kbBounds.getWidth()) / 52.0f);
    midiKeyboard.setLowestVisibleKey(21);
    area.removeFromBottom(6);
    guideBarBounds = area.removeFromBottom(32);
    area.removeFromBottom(8);

    // Main parameter rows
    const int topRowHeight = juce::roundToInt(static_cast<float>(area.getHeight() - gap) * 0.46f);
    auto topRow = area.removeFromTop(topRowHeight);
    area.removeFromTop(gap);
    auto bottomRow = area;

    auto layoutKnob = [](LabeledKnob& k, juce::Rectangle<int> r)
    {
        k.label.setBounds(r.removeFromTop(16));
        k.slider.setBounds(r);
    };

    // Row 1: 3 Oscillators
    const int oscWidth = (topRow.getWidth() - gap * 2) / 3;
    for (size_t i = 0; i < 3; ++i)
    {
        auto panel = topRow.removeFromLeft(oscWidth);
        if (i < 2)
            topRow.removeFromLeft(gap);

        panelBounds[i] = panel;
        oscControls[i].onButton.setBounds(panel.getRight() - 60, panel.getY() + 6, 48, 20);

        auto inner = panel.reduced(10, 8);
        inner.removeFromTop(23);

        auto waveRow = inner.removeFromTop(24);
        oscControls[i].octBox.setBounds(waveRow.removeFromRight(88));
        waveRow.removeFromRight(6);
        oscControls[i].waveBox.setBounds(waveRow);
        inner.removeFromTop(6);

        const int kw = inner.getWidth() / 3;
        layoutKnob(oscControls[i].semi,  inner.removeFromLeft(kw));
        layoutKnob(oscControls[i].fine,  inner.removeFromLeft(kw));
        layoutKnob(oscControls[i].level, inner);
    }

    // Row 2: Filter (29%) | Amp + ADSR graph (45%) | LFO (26%)
    const int filterWidth = juce::roundToInt(static_cast<float>(bottomRow.getWidth()) * 0.29f);
    const int ampWidth    = juce::roundToInt(static_cast<float>(bottomRow.getWidth()) * 0.45f);

    // Filter panel (Type + Cutoff / Res / Env)
    {
        auto panel = bottomRow.removeFromLeft(filterWidth);
        bottomRow.removeFromLeft(gap);
        panelBounds[3] = panel;
        filterOnButton.setBounds(panel.getRight() - 60, panel.getY() + 6, 48, 20);

        auto inner = panel.reduced(10, 8);
        inner.removeFromTop(23);
        filterTypeBox.setBounds(inner.removeFromTop(24));
        inner.removeFromTop(8);

        const int kw = inner.getWidth() / 3;
        layoutKnob(filterCutoff, inner.removeFromLeft(kw));
        layoutKnob(filterRes,    inner.removeFromLeft(kw));
        layoutKnob(filterEnv,    inner);
    }

    // Amp panel (Live ADSR curve + 5 knobs)
    {
        auto panel = bottomRow.removeFromLeft(ampWidth);
        bottomRow.removeFromLeft(gap);
        panelBounds[4] = panel;
        ampOnButton.setBounds(panel.getRight() - 84, panel.getY() + 6, 72, 20);

        auto inner = panel.reduced(10, 8);
        inner.removeFromTop(22);

        adsrGraphBounds = inner.removeFromTop(54);
        inner.removeFromTop(6);

        const int kw = inner.getWidth() / 5;
        layoutKnob(ampAttack,  inner.removeFromLeft(kw));
        layoutKnob(ampDecay,   inner.removeFromLeft(kw));
        layoutKnob(ampSustain, inner.removeFromLeft(kw));
        layoutKnob(ampRelease, inner.removeFromLeft(kw));
        layoutKnob(ampGain,    inner);
    }

    // LFO panel
    {
        auto panel = bottomRow;
        panelBounds[5] = panel;
        lfoOnButton.setBounds(panel.getRight() - 60, panel.getY() + 6, 48, 20);

        auto inner = panel.reduced(10, 8);
        inner.removeFromTop(23);

        auto comboRow = inner.removeFromTop(24);
        const int cw = (comboRow.getWidth() - 6) / 2;
        lfoWaveBox.setBounds(comboRow.removeFromLeft(cw));
        comboRow.removeFromLeft(6);
        lfoTargetBox.setBounds(comboRow);
        inner.removeFromTop(8);

        const int kw = inner.getWidth() / 2;
        layoutKnob(lfoRate,  inner.removeFromLeft(kw));
        layoutKnob(lfoDepth, inner);
    }
}
