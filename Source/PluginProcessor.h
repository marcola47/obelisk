#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include "DSP/ObeliskDsp.h"
#include "Parameters.h"

class ObeliskAudioProcessor : public juce::AudioProcessor,
                              private juce::AsyncUpdater
{
public:
    ObeliskAudioProcessor();
    ~ObeliskAudioProcessor() override = default;

    //==========================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Obelisk"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.5; }

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==========================================================================
    // API used by the editor
    void loadUserIR (const juce::File& file);
    juce::String getUserIRName() const;
    juce::StringArray getPresetNames() const;     // factory presets, then user presets
    void loadPreset (int index);
    void saveUserPreset (const juce::String& name);
    int  getCurrentPresetIndex() const { return currentPreset; }
    float getOutputLevel() const { return outLevel.load(); }

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void handleAsyncUpdate() override;
    void handleMidi (juce::MidiBuffer& midi);
    obelisk::AmpParams readParams() const;
    void reloadCab();
    void applyFactoryPreset (int index);
    void applyStateXml (const juce::XmlElement& xml);
    static juce::File presetDirectory();
    static juce::Array<juce::File> userPresetFiles();

    struct Raw
    {
        std::atomic<float> *modern, *gain, *master, *bass, *middle, *treble, *presence, *depth, *tight, *voice,
                           *boostOn, *boostDrive, *boostTone, *boostLevel, *gateOn, *gateThresh, *gateRelease,
                           *cabOn, *cabSize, *cabSpeaker, *cabSource, *eqOn, *eq[5], *inputTrim, *outputLevel;
    } raw {};

    std::array<obelisk::AmpChannel, 2> amp;
    juce::dsp::Convolution conv;
    juce::SmoothedValue<float> outGain { 1.0f };

    std::array<juce::RangedAudioParameter*, 128> ccMap {};
    double sampleRate = 44100.0;
    std::atomic<int> appliedCabKey { -1 };
    std::atomic<int> pendingProgram { -1 };
    std::atomic<float> outLevel { 0.0f };
    int currentPreset = 0;

    juce::CriticalSection irLock;
    juce::String irPath;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ObeliskAudioProcessor)
};
