#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Presets.h"

using namespace juce;

//==============================================================================
AudioProcessorValueTreeState::ParameterLayout ObeliskAudioProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto knob = [&] (const char* id, const char* name, float def)
    {
        layout.add (std::make_unique<AudioParameterFloat> (
            ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 10.0f, 0.01f), def,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1); })));
    };
    auto dB = [&] (const char* id, const char* name, float lo, float hi, float def)
    {
        layout.add (std::make_unique<AudioParameterFloat> (
            ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi, 0.1f), def,
            AudioParameterFloatAttributes().withLabel ("dB")));
    };
    auto toggle = [&] (const char* id, const char* name, bool def)
    {
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def));
    };
    auto choice = [&] (const char* id, const char* name, StringArray items, int def)
    {
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def));
    };

    toggle (ParamID::modern, "Mode (Modern)", false);
    knob (ParamID::gain,     "Gain",     5.0f);
    knob (ParamID::master,   "Master",   5.0f);
    knob (ParamID::bass,     "Bass",     5.0f);
    knob (ParamID::middle,   "Middle",   5.0f);
    knob (ParamID::treble,   "Treble",   5.0f);
    knob (ParamID::presence, "Presence", 5.0f);
    knob (ParamID::depth,    "Depth",    5.0f);
    knob (ParamID::tight,    "Tight",    4.0f);
    knob (ParamID::voice,    "Voice",    5.0f);

    toggle (ParamID::boostOn, "Boost On", false);
    knob (ParamID::boostDrive, "Boost Drive", 4.0f);
    knob (ParamID::boostTone,  "Boost Tone",  5.0f);
    knob (ParamID::boostLevel, "Boost Level", 5.0f);

    toggle (ParamID::gateOn, "Gate On", true);
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::gateThresh, 1 }, "Gate Threshold",
                NormalisableRange<float> (-80.0f, -20.0f, 0.1f), -56.0f, AudioParameterFloatAttributes().withLabel ("dB")));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::gateRelease, 1 }, "Gate Release",
                NormalisableRange<float> (10.0f, 500.0f, 1.0f, 0.5f), 120.0f, AudioParameterFloatAttributes().withLabel ("ms")));

    toggle (ParamID::cabOn, "Cabinet On", true);
    choice (ParamID::cabSize,    "Cabinet Size",    { "1x12", "2x12", "4x12" }, 2);
    choice (ParamID::cabSpeaker, "Cabinet Speaker", { "Vintage", "Modern" }, 0);
    choice (ParamID::cabSource,  "Cabinet Source",  { "Built-in", "User IR" }, 0);

    toggle (ParamID::eqOn, "EQ On", true);
    dB (ParamID::eq1, "EQ 90 Hz",   -12.0f, 12.0f, 0.0f);
    dB (ParamID::eq2, "EQ 250 Hz",  -12.0f, 12.0f, 0.0f);
    dB (ParamID::eq3, "EQ 800 Hz",  -12.0f, 12.0f, 0.0f);
    dB (ParamID::eq4, "EQ 2.5 kHz", -12.0f, 12.0f, 0.0f);
    dB (ParamID::eq5, "EQ 6 kHz",   -12.0f, 12.0f, 0.0f);

    dB (ParamID::inputTrim,   "Input Trim",   -12.0f, 12.0f, 0.0f);
    dB (ParamID::outputLevel, "Output Level", -24.0f, 12.0f, 0.0f);

    return layout;
}

//==============================================================================
ObeliskAudioProcessor::ObeliskAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  AudioChannelSet::stereo(), true)
                          .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "OBELISK", createLayout())
{
    auto g = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    raw.modern = g (ParamID::modern);  raw.gain = g (ParamID::gain);          raw.master = g (ParamID::master);
    raw.bass = g (ParamID::bass);      raw.middle = g (ParamID::middle);      raw.treble = g (ParamID::treble);
    raw.presence = g (ParamID::presence); raw.depth = g (ParamID::depth);     raw.tight = g (ParamID::tight);
    raw.voice = g (ParamID::voice);
    raw.boostOn = g (ParamID::boostOn); raw.boostDrive = g (ParamID::boostDrive);
    raw.boostTone = g (ParamID::boostTone); raw.boostLevel = g (ParamID::boostLevel);
    raw.gateOn = g (ParamID::gateOn);  raw.gateThresh = g (ParamID::gateThresh); raw.gateRelease = g (ParamID::gateRelease);
    raw.cabOn = g (ParamID::cabOn);    raw.cabSize = g (ParamID::cabSize);
    raw.cabSpeaker = g (ParamID::cabSpeaker); raw.cabSource = g (ParamID::cabSource);
    raw.eqOn = g (ParamID::eqOn);
    raw.eq[0] = g (ParamID::eq1); raw.eq[1] = g (ParamID::eq2); raw.eq[2] = g (ParamID::eq3);
    raw.eq[3] = g (ParamID::eq4); raw.eq[4] = g (ParamID::eq5);
    raw.inputTrim = g (ParamID::inputTrim); raw.outputLevel = g (ParamID::outputLevel);

    for (auto& m : kCcMap)
        ccMap[(size_t) m.cc] = apvts.getParameter (m.id);
}

//==============================================================================
bool ObeliskAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& in  = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    if (in  != AudioChannelSet::mono() && in  != AudioChannelSet::stereo()) return false;
    if (in == AudioChannelSet::stereo() && out == AudioChannelSet::mono())  return false;
    return true; // mono->mono, stereo->stereo, mono->stereo
}

void ObeliskAudioProcessor::prepareToPlay (double sr, int samplesPerBlock)
{
    sampleRate = sr;
    for (auto& a : amp) a.prepare (sr);

    dsp::ProcessSpec spec { sr, (uint32) samplesPerBlock, (uint32) jmax (1, getTotalNumOutputChannels()) };
    conv.prepare (spec);
    conv.reset();

    outGain.reset (sr, 0.02);
    outGain.setCurrentAndTargetValue (Decibels::decibelsToGain (raw.outputLevel->load()));

    setLatencySamples (amp[0].getLatencySamples() + conv.getLatency());
    appliedCabKey = -1;
    triggerAsyncUpdate();   // (re)build the cabinet IR for this sample rate
}

obelisk::AmpParams ObeliskAudioProcessor::readParams() const
{
    obelisk::AmpParams p;
    p.modern     = raw.modern->load() > 0.5f;
    p.gain       = raw.gain->load()     * 0.1;   p.master   = raw.master->load()   * 0.1;
    p.bass       = raw.bass->load()     * 0.1;   p.mid      = raw.middle->load()   * 0.1;
    p.treble     = raw.treble->load()   * 0.1;   p.presence = raw.presence->load() * 0.1;
    p.depth      = raw.depth->load()    * 0.1;   p.tight    = raw.tight->load()    * 0.1;
    p.voice      = raw.voice->load()    * 0.1;
    p.boostOn    = raw.boostOn->load() > 0.5f;
    p.boostDrive = raw.boostDrive->load() * 0.1; p.boostTone = raw.boostTone->load() * 0.1; p.boostLevel = raw.boostLevel->load() * 0.1;
    p.gateOn     = raw.gateOn->load() > 0.5f;
    p.gateThreshDb = raw.gateThresh->load();     p.gateReleaseMs = raw.gateRelease->load();
    p.eqOn       = raw.eqOn->load() > 0.5f;
    for (int i = 0; i < 5; ++i) p.eqDb[i] = raw.eq[i]->load();
    p.inputTrimDb = raw.inputTrim->load();
    return p;
}

void ObeliskAudioProcessor::handleMidi (MidiBuffer& midi)
{
    for (const auto metadata : midi)
    {
        const auto msg = metadata.getMessage();
        if (msg.isController())
        {
            if (auto* prm = ccMap[(size_t) msg.getControllerNumber()])
                prm->setValueNotifyingHost ((float) msg.getControllerValue() / 127.0f);
        }
        else if (msg.isProgramChange())
        {
            pendingProgram = msg.getProgramChangeNumber();
            triggerAsyncUpdate();
        }
    }
}

void ObeliskAudioProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels(), numOut = getTotalNumOutputChannels();
    for (int ch = numIn; ch < numOut; ++ch) buffer.clear (ch, 0, n);

    handleMidi (midi);
    const auto params = readParams();

    // amplifier (dual-mono for stereo input; mono input is processed once and copied)
    const int ampChannels = jmin (numIn, numOut, 2);
    for (int ch = 0; ch < ampChannels; ++ch)
    {
        auto* d = buffer.getWritePointer (ch);
        amp[(size_t) ch].process (d, d, n, params);
    }
    if (numIn == 1 && numOut > 1)
        buffer.copyFrom (1, 0, buffer, 0, 0, n);

    // cabinet (built-in procedural IR or user WAV IR); switch off to feed an external IR loader
    const int key = (int) std::lround (raw.cabSize->load()) + 3 * (int) std::lround (raw.cabSpeaker->load())
                  + 6 * (int) std::lround (raw.cabSource->load());
    if (key != appliedCabKey.load())
    {
        appliedCabKey.store (key);
        triggerAsyncUpdate();
    }
    if (raw.cabOn->load() > 0.5f)
    {
        dsp::AudioBlock<float> block (buffer);
        dsp::ProcessContextReplacing<float> ctx (block);
        conv.process (ctx);
    }

    // output level
    outGain.setTargetValue (Decibels::decibelsToGain (raw.outputLevel->load()));
    if (outGain.isSmoothing())
    {
        for (int i = 0; i < n; ++i)
        {
            const float gn = outGain.getNextValue();
            for (int ch = 0; ch < numOut; ++ch) buffer.getWritePointer (ch)[i] *= gn;
        }
    }
    else
        buffer.applyGain (outGain.getTargetValue());

    outLevel.store (buffer.getMagnitude (0, n));
}

//==============================================================================
void ObeliskAudioProcessor::handleAsyncUpdate()   // message thread
{
    const int prog = pendingProgram.exchange (-1);
    if (prog >= 0) loadPreset (prog);
    reloadCab();
}

void ObeliskAudioProcessor::reloadCab()
{
    const int size    = jlimit (0, 2, (int) std::lround (raw.cabSize->load()));
    const int speaker = jlimit (0, 1, (int) std::lround (raw.cabSpeaker->load()));
    const int source  = (int) std::lround (raw.cabSource->load());
    appliedCabKey.store (size + 3 * speaker + 6 * source);

    File f;
    { ScopedLock sl (irLock); f = File (irPath); }

    if (source == 1 && f.existsAsFile())
    {
        conv.loadImpulseResponse (f, dsp::Convolution::Stereo::yes, dsp::Convolution::Trim::yes, 0,
                                  dsp::Convolution::Normalise::yes);
    }
    else
    {
        const auto ir = obelisk::makeCabIr (sampleRate, size, speaker);
        AudioBuffer<float> buf (1, (int) ir.size());
        buf.copyFrom (0, 0, ir.data(), (int) ir.size());
        conv.loadImpulseResponse (std::move (buf), sampleRate, dsp::Convolution::Stereo::no,
                                  dsp::Convolution::Trim::no, dsp::Convolution::Normalise::no);
    }
}

void ObeliskAudioProcessor::loadUserIR (const File& file)
{
    { ScopedLock sl (irLock); irPath = file.getFullPathName(); }
    if (auto* p = apvts.getParameter (ParamID::cabSource)) p->setValueNotifyingHost (1.0f);
    triggerAsyncUpdate();
}

String ObeliskAudioProcessor::getUserIRName() const
{
    ScopedLock sl (irLock);
    return irPath.isEmpty() ? String() : File (irPath).getFileName();
}

//==============================================================================
// Presets
File ObeliskAudioProcessor::presetDirectory()
{
    return File::getSpecialLocation (File::userApplicationDataDirectory)
        .getChildFile ("Obelisk Audio").getChildFile ("Obelisk").getChildFile ("Presets");
}

Array<File> ObeliskAudioProcessor::userPresetFiles()
{
    auto files = presetDirectory().findChildFiles (File::findFiles, false, "*.obpreset");
    std::sort (files.begin(), files.end(), [] (const File& a, const File& b)
               { return a.getFileName().compareIgnoreCase (b.getFileName()) < 0; });
    return files;
}

StringArray ObeliskAudioProcessor::getPresetNames() const
{
    StringArray names;
    for (auto& p : factoryPresets()) names.add (p.name);
    for (auto& f : userPresetFiles()) names.add ("User: " + f.getFileNameWithoutExtension());
    return names;
}

void ObeliskAudioProcessor::applyFactoryPreset (int index)
{
    const auto& presets = factoryPresets();
    if (! isPositiveAndBelow (index, (int) presets.size())) return;

    for (auto* prm : getParameters())
        if (auto* r = dynamic_cast<RangedAudioParameter*> (prm))
        {
            const auto id = r->paramID;
            if (id == ParamID::inputTrim || id == ParamID::outputLevel || id == ParamID::cabSource) continue;
            r->setValueNotifyingHost (r->getDefaultValue());
        }

    for (auto& [id, value] : presets[(size_t) index].values)
        if (auto* r = apvts.getParameter (id))
            r->setValueNotifyingHost (r->convertTo0to1 (value));
}

void ObeliskAudioProcessor::applyStateXml (const XmlElement& xml)
{
    if (! xml.hasTagName (apvts.state.getType().toString())) return;
    auto vt = ValueTree::fromXml (xml);
    if (! vt.isValid()) return;
    { ScopedLock sl (irLock); irPath = vt.getProperty ("irPath", "").toString(); }
    apvts.replaceState (vt);
    triggerAsyncUpdate();
}

void ObeliskAudioProcessor::loadPreset (int index)
{
    const int nFactory = (int) factoryPresets().size();
    if (index < nFactory)
    {
        applyFactoryPreset (index);
        currentPreset = index;
    }
    else
    {
        const auto files = userPresetFiles();
        const int k = index - nFactory;
        if (isPositiveAndBelow (k, files.size()))
            if (auto xml = XmlDocument::parse (files[k]))
            {
                applyStateXml (*xml);
                currentPreset = index;
            }
    }
    triggerAsyncUpdate();
}

void ObeliskAudioProcessor::saveUserPreset (const String& name)
{
    const auto clean = File::createLegalFileName (name.trim());
    if (clean.isEmpty()) return;

    auto dir = presetDirectory();
    dir.createDirectory();

    auto state = apvts.copyState();
    { ScopedLock sl (irLock); state.setProperty ("irPath", irPath, nullptr); }
    if (auto xml = state.createXml())
        xml->writeTo (dir.getChildFile (clean + ".obpreset"));

    const auto files = userPresetFiles();
    for (int i = 0; i < files.size(); ++i)
        if (files[i].getFileNameWithoutExtension() == clean)
            currentPreset = (int) factoryPresets().size() + i;
}

int ObeliskAudioProcessor::getNumPrograms()   { return (int) factoryPresets().size(); }
int ObeliskAudioProcessor::getCurrentProgram() { return jmin (currentPreset, getNumPrograms() - 1); }
void ObeliskAudioProcessor::setCurrentProgram (int index) { loadPreset (index); }
const String ObeliskAudioProcessor::getProgramName (int index)
{
    const auto& p = factoryPresets();
    return isPositiveAndBelow (index, (int) p.size()) ? String (p[(size_t) index].name) : String();
}

//==============================================================================
void ObeliskAudioProcessor::getStateInformation (MemoryBlock& destData)
{
    auto state = apvts.copyState();
    { ScopedLock sl (irLock); state.setProperty ("irPath", irPath, nullptr); }
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void ObeliskAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        applyStateXml (*xml);
}

AudioProcessorEditor* ObeliskAudioProcessor::createEditor() { return new ObeliskAudioProcessorEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ObeliskAudioProcessor(); }
