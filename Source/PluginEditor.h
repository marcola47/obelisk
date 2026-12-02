#pragma once
#include "PluginProcessor.h"
#include "ObeliskLookAndFeel.h"

class ObeliskAudioProcessorEditor : public juce::AudioProcessorEditor,
                                    private juce::Timer
{
public:
    explicit ObeliskAudioProcessorEditor (ObeliskAudioProcessor&);
    ~ObeliskAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboAtt  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    struct KnobUI
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<SliderAtt> attachment;
    };
    struct SwitchUI
    {
        juce::ToggleButton button;
        std::unique_ptr<ButtonAtt> attachment;
    };
    struct ComboUI
    {
        juce::ComboBox box;
        std::unique_ptr<ComboAtt> attachment;
    };

    void timerCallback() override;
    void initKnob (KnobUI& k, const char* paramId, const juce::String& name);
    void initSwitch (SwitchUI& s, const char* paramId, const juce::String& text);
    void initCombo (ComboUI& c, const char* paramId);
    void placeKnob (KnobUI& k, juce::Rectangle<int> cell);
    void setModeButtons (bool modern);
    void refreshPresetList();
    void stepPreset (int delta);
    void promptSavePreset();
    void chooseIR();
    void drawPanel (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title);

    ObeliskAudioProcessor& proc;
    ObeliskLookAndFeel lnf;

    // header
    juce::TextButton prevBtn { "<" }, nextBtn { ">" }, saveBtn { "SAVE" };
    juce::ComboBox presetBox;
    juce::ToggleButton vintageBtn { "VINTAGE" }, modernBtn { "MODERN" };
    std::unique_ptr<juce::ParameterAttachment> modeAttachment;

    // main amp section (11 knobs)
    KnobUI inputK, gainK, bassK, midK, trebleK, presK, depthK, tightK, voiceK, masterK, outputK;

    // boost / gate / EQ / cabinet
    SwitchUI boostOn, gateOn, eqOn, cabOn;
    KnobUI driveK, toneK, levelK, threshK, releaseK;
    KnobUI eqK[5];
    juce::Label eqFreqLabel[5];
    ComboUI cabSize, cabSpeaker, cabSource;
    juce::TextButton loadIrBtn { "LOAD IR..." };
    juce::Label irLabel;
    std::unique_ptr<juce::FileChooser> chooser;

    juce::Rectangle<int> ampPanel, boostPanel, gatePanel, eqPanel, cabPanel;
    float ledLevel = 0.0f;
    juce::String lastIrName;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ObeliskAudioProcessorEditor)
};
