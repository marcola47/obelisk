#include "PluginEditor.h"

using namespace juce;

namespace
{
    constexpr int kWidth = 1180, kHeight = 560;
    const Rectangle<int> kLedArea { 330, 14, 80, 62 };
}

//==============================================================================
ObeliskAudioProcessorEditor::ObeliskAudioProcessorEditor (ObeliskAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);
    setSize (kWidth, kHeight);

    // --- main amp section
    initKnob (inputK,  ParamID::inputTrim, "INPUT dB");
    initKnob (gainK,   ParamID::gain,      "GAIN");
    initKnob (bassK,   ParamID::bass,      "BASS");
    initKnob (midK,    ParamID::middle,    "MIDDLE");
    initKnob (trebleK, ParamID::treble,    "TREBLE");
    initKnob (presK,   ParamID::presence,  "PRESENCE");
    initKnob (depthK,  ParamID::depth,     "DEPTH");
    initKnob (tightK,  ParamID::tight,     "TIGHT");
    initKnob (voiceK,  ParamID::voice,     "VOICE");
    initKnob (masterK, ParamID::master,    "MASTER");
    initKnob (outputK, ParamID::outputLevel, "OUTPUT dB");

    // --- boost / gate
    initSwitch (boostOn, ParamID::boostOn, "ON");
    initKnob (driveK, ParamID::boostDrive, "DRIVE");
    initKnob (toneK,  ParamID::boostTone,  "TONE");
    initKnob (levelK, ParamID::boostLevel, "LEVEL");
    initSwitch (gateOn, ParamID::gateOn, "ON");
    initKnob (threshK,  ParamID::gateThresh,  "THRESHOLD dB");
    initKnob (releaseK, ParamID::gateRelease, "RELEASE ms");

    // --- graphic EQ
    initSwitch (eqOn, ParamID::eqOn, "ON");
    const char* eqIds[5]   = { ParamID::eq1, ParamID::eq2, ParamID::eq3, ParamID::eq4, ParamID::eq5 };
    const char* eqNames[5] = { "90", "250", "800", "2.5k", "6k" };
    for (int i = 0; i < 5; ++i)
    {
        initKnob (eqK[i], eqIds[i], {});
        eqK[i].slider.setSliderStyle (Slider::LinearVertical);
        eqK[i].slider.setTextBoxStyle (Slider::TextBoxBelow, false, 48, 16);
        eqFreqLabel[i].setText (eqNames[i], dontSendNotification);
        eqFreqLabel[i].setJustificationType (Justification::centred);
        eqFreqLabel[i].setFont (makeFont (12.0f, true, 0.1f));
        addAndMakeVisible (eqFreqLabel[i]);
    }

    // --- cabinet
    initSwitch (cabOn, ParamID::cabOn, "ON");
    initCombo (cabSize,    ParamID::cabSize);
    initCombo (cabSpeaker, ParamID::cabSpeaker);
    initCombo (cabSource,  ParamID::cabSource);
    addAndMakeVisible (loadIrBtn);
    loadIrBtn.onClick = [this] { chooseIR(); };
    irLabel.setFont (makeFont (11.0f));
    irLabel.setColour (Label::textColourId, Theme::creamDim);
    irLabel.setJustificationType (Justification::centredLeft);
    addAndMakeVisible (irLabel);

    // --- header: mode switch
    for (auto* b : { &vintageBtn, &modernBtn })
    {
        b->setClickingTogglesState (false);
        b->getProperties().set ("plate", true);
        addAndMakeVisible (b);
    }
    modeAttachment = std::make_unique<ParameterAttachment> (*proc.apvts.getParameter (ParamID::modern),
                                                            [this] (float v) { setModeButtons (v > 0.5f); });
    vintageBtn.onClick = [this] { modeAttachment->setValueAsCompleteGesture (0.0f); setModeButtons (false); };
    modernBtn.onClick  = [this] { modeAttachment->setValueAsCompleteGesture (1.0f); setModeButtons (true); };
    modeAttachment->sendInitialUpdate();

    // --- header: presets
    for (auto* b : { &prevBtn, &nextBtn, &saveBtn }) addAndMakeVisible (b);
    addAndMakeVisible (presetBox);
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id > 0) proc.loadPreset (id - 1);
    };
    prevBtn.onClick = [this] { stepPreset (-1); };
    nextBtn.onClick = [this] { stepPreset (+1); };
    saveBtn.onClick = [this] { promptSavePreset(); };
    refreshPresetList();

    startTimerHz (30);
}

ObeliskAudioProcessorEditor::~ObeliskAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

//==============================================================================
void ObeliskAudioProcessorEditor::initKnob (KnobUI& k, const char* id, const String& name)
{
    k.slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    k.slider.setTextBoxStyle (Slider::TextBoxBelow, false, 64, 16);
    k.slider.setRotaryParameters (MathConstants<float>::pi * 1.2f, MathConstants<float>::pi * 2.8f, true);
    addAndMakeVisible (k.slider);

    if (name.isNotEmpty())
    {
        k.label.setText (name, dontSendNotification);
        k.label.setJustificationType (Justification::centred);
        k.label.setFont (makeFont (12.0f, true, 0.12f));
        addAndMakeVisible (k.label);
    }
    k.attachment = std::make_unique<SliderAtt> (proc.apvts, id, k.slider);  // also provides double-click-to-default
}

void ObeliskAudioProcessorEditor::initSwitch (SwitchUI& s, const char* id, const String& text)
{
    s.button.setButtonText (text);
    addAndMakeVisible (s.button);
    s.attachment = std::make_unique<ButtonAtt> (proc.apvts, id, s.button);
}

void ObeliskAudioProcessorEditor::initCombo (ComboUI& c, const char* id)
{
    if (auto* choiceParam = dynamic_cast<AudioParameterChoice*> (proc.apvts.getParameter (id)))
        c.box.addItemList (choiceParam->choices, 1);
    addAndMakeVisible (c.box);
    c.attachment = std::make_unique<ComboAtt> (proc.apvts, id, c.box);
}

void ObeliskAudioProcessorEditor::placeKnob (KnobUI& k, Rectangle<int> cell)
{
    k.label.setBounds (cell.removeFromTop (18));
    k.slider.setBounds (cell);
}

void ObeliskAudioProcessorEditor::setModeButtons (bool modern)
{
    vintageBtn.setToggleState (! modern, dontSendNotification);
    modernBtn.setToggleState (modern, dontSendNotification);
}

//==============================================================================
void ObeliskAudioProcessorEditor::refreshPresetList()
{
    presetBox.clear (dontSendNotification);
    const auto names = proc.getPresetNames();
    for (int i = 0; i < names.size(); ++i) presetBox.addItem (names[i], i + 1);
    presetBox.setSelectedId (proc.getCurrentPresetIndex() + 1, dontSendNotification);
}

void ObeliskAudioProcessorEditor::stepPreset (int delta)
{
    const int n = presetBox.getNumItems();
    if (n == 0) return;
    const int i = (proc.getCurrentPresetIndex() + delta + n) % n;
    presetBox.setSelectedId (i + 1, sendNotification);
}

void ObeliskAudioProcessorEditor::promptSavePreset()
{
    auto* w = new AlertWindow ("Save preset", "Preset name:", MessageBoxIconType::NoIcon);
    w->addTextEditor ("name", "My Preset");
    w->addButton ("Save", 1, KeyPress (KeyPress::returnKey));
    w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));

    Component::SafePointer<ObeliskAudioProcessorEditor> safe (this);
    w->enterModalState (true, ModalCallbackFunction::create ([safe, w] (int result)
    {
        if (result == 1 && safe != nullptr)
        {
            safe->proc.saveUserPreset (w->getTextEditorContents ("name"));
            safe->refreshPresetList();
        }
    }), true);
}

void ObeliskAudioProcessorEditor::chooseIR()
{
    chooser = std::make_unique<FileChooser> ("Load cabinet impulse response", File(), "*.wav;*.aif;*.aiff;*.flac");
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                          [this] (const FileChooser& fc)
                          {
                              const auto f = fc.getResult();
                              if (f.existsAsFile()) proc.loadUserIR (f);
                          });
}

void ObeliskAudioProcessorEditor::timerCallback()
{
    ledLevel = jmax (ledLevel * 0.82f, proc.getOutputLevel());
    const auto name = proc.getUserIRName();
    if (name != lastIrName)
    {
        lastIrName = name;
        irLabel.setText (name.isEmpty() ? String ("built-in cabinet model") : name, dontSendNotification);
    }
    repaint (kLedArea);
}

//==============================================================================
void ObeliskAudioProcessorEditor::drawPanel (Graphics& g, Rectangle<int> r, const String& title)
{
    using namespace Theme;
    const auto f = r.toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (f, 8.0f);
    g.setColour (edge);
    g.drawRoundedRectangle (f.reduced (0.5f), 8.0f, 1.2f);
    g.setColour (cream);
    g.setFont (makeFont (12.5f, true, 0.30f));
    g.drawText (title, r.getX() + 16, r.getY() + 8, 220, 20, Justification::centredLeft);
    g.setColour (edge);
    g.drawHorizontalLine (r.getY() + 31, (float) r.getX() + 14.0f, (float) r.getRight() - 14.0f);
}

void ObeliskAudioProcessorEditor::paint (Graphics& g)
{
    using namespace Theme;
    const auto r = getLocalBounds().toFloat();

    // black chassis with faint brushed texture
    g.setGradientFill (ColourGradient (Colour (0xff1c1c1e), 0.0f, 0.0f, Colour (0xff090909), 0.0f, r.getHeight(), false));
    g.fillAll();
    g.setColour (Colours::white.withAlpha (0.012f));
    for (int y = 0; y < getHeight(); y += 3) g.drawHorizontalLine (y, 0.0f, (float) getWidth());
    g.setColour (edge);
    g.drawRoundedRectangle (r.reduced (6.0f), 10.0f, 2.0f);

    // corner screws
    for (auto pt : { Point<float> (16, 16), Point<float> (r.getWidth() - 16, 16),
                     Point<float> (16, r.getHeight() - 16), Point<float> (r.getWidth() - 16, r.getHeight() - 16) })
    {
        g.setGradientFill (ColourGradient (metalHi, pt.x - 3, pt.y - 3, metalLo, pt.x + 4, pt.y + 4, false));
        g.fillEllipse (pt.x - 5, pt.y - 5, 10, 10);
        g.setColour (Colours::black.withAlpha (0.7f));
        g.drawLine (pt.x - 3, pt.y + 1, pt.x + 3, pt.y - 1, 1.4f);
    }

    // brand
    g.setColour (cream);
    g.setFont (makeFont (38.0f, true, 0.22f));
    g.drawText ("OBELISK", 30, 16, 290, 44, Justification::centredLeft);
    g.setColour (creamDim);
    g.setFont (makeFont (10.0f, true, 0.2f));
    g.drawText ("MODEL T-INSPIRED TUBE AMPLIFIER", 32, 58, 290, 16, Justification::centredLeft);

    // indicator lights
    ObeliskLookAndFeel::drawLed (g, { 346.0f, 30.0f }, 5.0f, 1.0f);
    ObeliskLookAndFeel::drawLed (g, { 346.0f, 56.0f }, 5.0f, jlimit (0.0f, 1.0f, ledLevel * 5.0f));
    g.setColour (creamDim);
    g.setFont (makeFont (10.0f, true, 0.15f));
    g.drawText ("POWER",  360, 22, 50, 16, Justification::centredLeft);
    g.drawText ("SIGNAL", 360, 48, 50, 16, Justification::centredLeft);

    drawPanel (g, ampPanel,   "AMPLIFIER");
    drawPanel (g, boostPanel, "INPUT BOOST");
    drawPanel (g, gatePanel,  "NOISE GATE");
    drawPanel (g, eqPanel,    "GRAPHIC EQ");
    drawPanel (g, cabPanel,   "CABINET");
}

void ObeliskAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (22, 18);

    // header
    auto header = area.removeFromTop (72);
    auto modeArea = header.removeFromRight (300).reduced (0, 14);
    vintageBtn.setBounds (modeArea.removeFromLeft (142));
    modeArea.removeFromLeft (16);
    modernBtn.setBounds (modeArea.removeFromLeft (142));

    auto pb = header.withTrimmedLeft (410).withTrimmedRight (20).reduced (0, 21);
    prevBtn.setBounds (pb.removeFromLeft (30));
    pb.removeFromLeft (6);
    saveBtn.setBounds (pb.removeFromRight (64));
    pb.removeFromRight (6);
    nextBtn.setBounds (pb.removeFromRight (30));
    pb.removeFromRight (6);
    presetBox.setBounds (pb);

    area.removeFromTop (8);

    // amplifier panel: 11 knobs
    ampPanel = area.removeFromTop (210);
    {
        auto inner = ampPanel.reduced (12, 0).withTrimmedTop (34).withTrimmedBottom (8);
        const int cw = inner.getWidth() / 11;
        for (auto* k : { &inputK, &gainK, &bassK, &midK, &trebleK, &presK, &depthK, &tightK, &voiceK, &masterK, &outputK })
            placeKnob (*k, inner.removeFromLeft (cw));
    }

    area.removeFromTop (12);

    // lower row
    auto lower = area;
    boostPanel = lower.removeFromLeft (300);  lower.removeFromLeft (12);
    gatePanel  = lower.removeFromLeft (215);  lower.removeFromLeft (12);
    eqPanel    = lower.removeFromLeft (330);  lower.removeFromLeft (12);
    cabPanel   = lower;

    auto sw = [] (Rectangle<int> panelRect) { return Rectangle<int> (panelRect.getRight() - 78, panelRect.getY() + 6, 66, 22); };

    boostOn.button.setBounds (sw (boostPanel));
    {
        auto inner = boostPanel.reduced (12, 0).withTrimmedTop (34).withTrimmedBottom (8);
        const int cw = inner.getWidth() / 3;
        for (auto* k : { &driveK, &toneK, &levelK }) placeKnob (*k, inner.removeFromLeft (cw));
    }

    gateOn.button.setBounds (sw (gatePanel));
    {
        auto inner = gatePanel.reduced (12, 0).withTrimmedTop (34).withTrimmedBottom (8);
        const int cw = inner.getWidth() / 2;
        for (auto* k : { &threshK, &releaseK }) placeKnob (*k, inner.removeFromLeft (cw));
    }

    eqOn.button.setBounds (sw (eqPanel));
    {
        auto inner = eqPanel.reduced (12, 0).withTrimmedTop (34).withTrimmedBottom (8);
        const int cw = inner.getWidth() / 5;
        for (int i = 0; i < 5; ++i)
        {
            auto cell = inner.removeFromLeft (cw);
            eqFreqLabel[i].setBounds (cell.removeFromTop (16));
            eqK[i].slider.setBounds (cell);
        }
    }

    cabOn.button.setBounds (sw (cabPanel));
    {
        auto inner = cabPanel.reduced (14, 0).withTrimmedTop (40);
        cabSize.box.setBounds (inner.removeFromTop (28));     inner.removeFromTop (8);
        cabSpeaker.box.setBounds (inner.removeFromTop (28));  inner.removeFromTop (8);
        cabSource.box.setBounds (inner.removeFromTop (28));   inner.removeFromTop (14);
        loadIrBtn.setBounds (inner.removeFromTop (28));       inner.removeFromTop (6);
        irLabel.setBounds (inner.removeFromTop (20));
    }
}
