#include "PluginEditor.h"

// ── Layout ────────────────────────────────────────────────────────
// 1700 x 540px
// OSC1+2  0   – 299  (300px)
// FILTER  300 – 499  (200px)
// ADSR    500 – 639  (140px)
// FX      640 – 779  (140px)
// LIVE    780 – 919  (140px)
// LFO2    920 – 1159 (240px)
// FX2     1160–1439  (280px)  Delay + Reverb + Arp
// OSC3    1440–1699  (260px)  Sample Player

static constexpr int W    = 1700;
static constexpr int H    = 540;
static constexpr int TOP  = 100;
static constexpr int KW   = 48;
static constexpr int KH   = 54;
static constexpr int GAP  = 5;
static constexpr int LGAP = 22;
static constexpr int ROW2 = TOP + KH + LGAP;
static constexpr int ROW3 = ROW2 + KH + LGAP;
// Alle Dropdowns auf einheitlicher Höhe — Mitte zwischen Knobs und Scope
static constexpr int DB   = ROW3 + 30;    // Dropdown Box-Y (30px unter ROW3-Knobs)
static constexpr int DL   = DB + 25;      // Label darunter
static constexpr int SCOPE_Y = DL + 14;
static constexpr int SCOPE_H = H - SCOPE_Y - 6;

// Wellenform-Namen (6 Stück)
static const juce::StringArray WAVE_NAMES {"Lorenz","FM","Granular","Saw","Square","Drift"};

FraktalSynth303AudioProcessorEditor::FraktalSynth303AudioProcessorEditor
    (FraktalSynth303AudioProcessor& p)
    : AudioProcessorEditor(&p), processor(p)
{
    setSize(W,H);
    auto& apvts = processor.apvts;

    addAndMakeVisible(scope);

    // ── Farben ────────────────────────────────────────────────────
    juce::Colour green  (0xFFC8FF00);
    juce::Colour orange (0xFFFF8C00);
    juce::Colour pink   (0xFFFF4488);
    juce::Colour cyan   (0xFF00DDCC);
    juce::Colour yellow (0xFFFFDD00);
    juce::Colour violet (0xFFCC44FF);
    juce::Colour teal   (0xFF00FFCC);
    juce::Colour blue   (0xFF44AAFF);
    juce::Colour red    (0xFFFF5555);
    juce::Colour lime   (0xFF88FF44);  // OSC2 Akzent

    // ── Preset Bar ────────────────────────────────────────────────
    for (int i=0;i<PresetManager::getCategories().size();++i)
        presetCategoryBox.addItem(PresetManager::getCategories()[i],i+1);
    styleCombo(presetCategoryBox,green);
    presetCategoryBox.setSelectedItemIndex(0);
    addAndMakeVisible(presetCategoryBox);
    presetCategoryBox.onChange=[this]{refreshPresetList();};

    styleCombo(presetNameBox,juce::Colour(0xFF888888));
    addAndMakeVisible(presetNameBox);

    presetNameEdit.setMultiLine(false);
    presetNameEdit.setText("MyPreset");
    presetNameEdit.setColour(juce::TextEditor::backgroundColourId,juce::Colour(0xFF141414));
    presetNameEdit.setColour(juce::TextEditor::textColourId,green);
    presetNameEdit.setColour(juce::TextEditor::outlineColourId,juce::Colour(0xFF2A2A2A));
    presetNameEdit.setFont(juce::FontOptions("Helvetica Neue",10.f,juce::Font::plain));
    addAndMakeVisible(presetNameEdit);

    auto styleBtn=[](juce::TextButton& b,juce::Colour c){
        b.setColour(juce::TextButton::buttonColourId,juce::Colour(0xFF181818));
        b.setColour(juce::TextButton::textColourOffId,c);
    };
    styleBtn(presetSaveBtn,green); styleBtn(presetLoadBtn,cyan); styleBtn(randomBtn,pink);
    addAndMakeVisible(presetSaveBtn); addAndMakeVisible(presetLoadBtn); addAndMakeVisible(randomBtn);
    presetSaveBtn.onClick=[this]{
        auto cat=PresetManager::getCategories()[presetCategoryBox.getSelectedItemIndex()];
        auto name=presetNameEdit.getText().trim();
        if(name.isEmpty()) name="Preset";
        if(PresetManager::savePreset(processor.apvts,cat,name)){
            refreshPresetList();
            auto ps=PresetManager::getPresetsInCategory(cat);
            int idx=ps.indexOf(name); if(idx>=0) presetNameBox.setSelectedItemIndex(idx);
        }
    };
    presetLoadBtn.onClick=[this]{
        auto cat=PresetManager::getCategories()[presetCategoryBox.getSelectedItemIndex()];
        auto name=presetNameBox.getText();
        if(name.isNotEmpty()) PresetManager::loadPreset(processor.apvts,cat,name);
    };
    randomBtn.onClick=[this]{randomiseAll();};
    refreshPresetList();

    // ── OSC1 Wave ─────────────────────────────────────────────────
    for (int i=0;i<WAVE_NAMES.size();++i) waveSelector.addItem(WAVE_NAMES[i],i+1);
    styleCombo(waveSelector,green);
    addAndMakeVisible(waveSelector);
    waveAttach=std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts,"wave",waveSelector);
    waveLabel.setText("OSC 1",juce::dontSendNotification);
    waveLabel.setFont(juce::FontOptions("Helvetica Neue",8.f,juce::Font::bold));
    waveLabel.setColour(juce::Label::textColourId,green.withAlpha(0.8f));
    addAndMakeVisible(waveLabel);

    // ── OSC2 Wave ─────────────────────────────────────────────────
    for (int i=0;i<WAVE_NAMES.size();++i) wave2Selector.addItem(WAVE_NAMES[i],i+1);
    styleCombo(wave2Selector,lime);
    addAndMakeVisible(wave2Selector);
    wave2Attach=std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts,"wave2",wave2Selector);
    wave2Label.setText("OSC 2",juce::dontSendNotification);
    wave2Label.setFont(juce::FontOptions("Helvetica Neue",8.f,juce::Font::bold));
    wave2Label.setColour(juce::Label::textColourId,lime.withAlpha(0.8f));
    addAndMakeVisible(wave2Label);

    // OSC2 Oct
    for (auto& s:juce::StringArray{"-2","-1","0","+1","+2"}) osc2OctBox.addItem(s,osc2OctBox.getNumItems()+1);
    styleCombo(osc2OctBox,lime);
    addAndMakeVisible(osc2OctBox);
    osc2OctAttach=std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts,"osc2Oct",osc2OctBox);
    osc2OctLabel.setText("OCT",juce::dontSendNotification);
    osc2OctLabel.setFont(juce::FontOptions("Helvetica Neue",7.5f,juce::Font::plain));
    osc2OctLabel.setColour(juce::Label::textColourId,lime.withAlpha(0.6f));
    osc2OctLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(osc2OctLabel);

    // OSC2 On toggle
    osc2OnBtn.setColour(juce::ToggleButton::textColourId,lime);
    osc2OnBtn.setColour(juce::ToggleButton::tickColourId,lime);
    osc2OnBtn.setColour(juce::ToggleButton::tickDisabledColourId,juce::Colour(0xFF333333));
    addAndMakeVisible(osc2OnBtn);
    osc2OnAttach=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts,"osc2On",osc2OnBtn);

    // Filter Type
    for (auto& s:juce::StringArray{"LP4","HP4","BP2","Notch"}) filterTypeBox.addItem(s,filterTypeBox.getNumItems()+1);
    styleCombo(filterTypeBox,green);
    addAndMakeVisible(filterTypeBox);
    filterTypeAttach=std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts,"filterType",filterTypeBox);
    filterTypeLabel.setText("TYPE",juce::dontSendNotification);
    filterTypeLabel.setFont(juce::FontOptions("Helvetica Neue",7.5f,juce::Font::plain));
    filterTypeLabel.setColour(juce::Label::textColourId,green.withAlpha(0.6f));
    filterTypeLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(filterTypeLabel);

    // Stutter
    stutterModeBox.addItem("Free",1); stutterModeBox.addItem("Sync",2);
    styleCombo(stutterModeBox,pink); addAndMakeVisible(stutterModeBox);
    stutterModeAttach=std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts,"stutterMode",stutterModeBox);
    for (auto& s:juce::StringArray{"1/4","1/8","1/16","1/32","1/64","1/128","1/4T","1/8T","1/16T","1/4Q","1/8Q","1/4S","1/8S"})
        stutterDivBox.addItem(s,stutterDivBox.getNumItems()+1);
    styleCombo(stutterDivBox,pink); addAndMakeVisible(stutterDivBox);
    stutterDivAttach=std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts,"stutterDiv",stutterDivBox);

    // LFO2 Target
    for (auto& s:juce::StringArray{">> Pitch",">> Cutoff",">> PWM",">> Morph"})
        lfo2TargetBox.addItem(s,lfo2TargetBox.getNumItems()+1);
    styleCombo(lfo2TargetBox,blue); addAndMakeVisible(lfo2TargetBox);
    lfo2TargetAttach=std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts,"lfo2Target",lfo2TargetBox);
    lfo2TargetLabel.setText("TARGET",juce::dontSendNotification);
    lfo2TargetLabel.setFont(juce::FontOptions("Helvetica Neue",7.5f,juce::Font::plain));
    lfo2TargetLabel.setColour(juce::Label::textColourId,blue.withAlpha(0.6f));
    lfo2TargetLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(lfo2TargetLabel);

    // Arp
    for (auto& s:juce::StringArray{"Up","Down","UpDown","Random"}) arpModeBox.addItem(s,arpModeBox.getNumItems()+1);
    for (auto& s:juce::StringArray{"1/4","1/8","1/16","1/32"})     arpDivBox.addItem(s,arpDivBox.getNumItems()+1);
    for (auto& s:juce::StringArray{"1","2","3","4"})                arpOctBox.addItem(s,arpOctBox.getNumItems()+1);
    styleCombo(arpModeBox,cyan); styleCombo(arpDivBox,cyan); styleCombo(arpOctBox,cyan);
    addAndMakeVisible(arpModeBox); addAndMakeVisible(arpDivBox); addAndMakeVisible(arpOctBox);
    arpModeAttach=std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts,"arpMode",arpModeBox);
    arpDivAttach =std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts,"arpDiv",arpDivBox);
    arpOctAttach =std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts,"arpOctaves",arpOctBox);
    arpOnBtn.setColour(juce::ToggleButton::textColourId,cyan);
    arpOnBtn.setColour(juce::ToggleButton::tickColourId,cyan);
    arpOnBtn.setColour(juce::ToggleButton::tickDisabledColourId,juce::Colour(0xFF333333));
    addAndMakeVisible(arpOnBtn);
    arpOnAttach=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts,"arpOn",arpOnBtn);
    arpLabel.setText("ARPEGGIATOR",juce::dontSendNotification);
    arpLabel.setFont(juce::FontOptions("Helvetica Neue",7.5f,juce::Font::plain));
    arpLabel.setColour(juce::Label::textColourId,cyan.withAlpha(0.6f));
    addAndMakeVisible(arpLabel);

    // ── Knobs ─────────────────────────────────────────────────────
    styleKnob(pwmKnob,      pwmLabel,      "PWM",      yellow);
    styleKnob(osc1VolKnob,  osc1VolLabel,  "OSC1 VOL", green);
    styleKnob(osc2VolKnob,  osc2VolLabel,  "OSC2 VOL", lime);
    styleKnob(osc2DetKnob,  osc2DetLabel,  "DETUNE",   lime);
    styleKnob(osc2PwmKnob,  osc2PwmLabel,  "OSC2 PWM", lime);
    styleKnob(gran1Knob,    gran1Label,    "GRAN 1",   teal);
    styleKnob(gran2Knob,    gran2Label,    "GRAN 2",   teal);
    styleKnob(portaKnob,    portaLabel,    "PORTA",    yellow);
    styleKnob(uniDetuneKnob,uniDetuneLabel,"UNI DET",  orange);
    styleKnob(uniSpreadKnob,uniSpreadLabel,"UNI SPR",  orange);
    styleKnob(volumeKnob,   volumeLabel,   "VOL",      green);
    styleKnob(cutoffKnob,   cutoffLabel,   "CUTOFF",   green);
    styleKnob(resonanceKnob,resonanceLabel,"RESO",     green);
    styleKnob(driveKnob,    driveLabel,    "DRIVE",    orange);
    styleKnob(filterEnvKnob,filterEnvLabel,"ENV >",    green);
    styleKnob(lfoRateKnob,  lfoRateLabel,  "RATE",     orange);
    styleKnob(lfoDepthKnob, lfoDepthLabel, "DEPTH",    orange);
    styleKnob(attackKnob,   attackLabel,   "ATK",      cyan);
    styleKnob(decayKnob,    decayLabel,    "DEC",      cyan);
    styleKnob(sustainKnob,  sustainLabel,  "SUS",      cyan);
    styleKnob(releaseKnob,  releaseLabel,  "REL",      cyan);
    styleKnob(chaosKnob,    chaosLabel,    "SMEAR",    pink);
    styleKnob(chaos2Knob,   chaos2Label,   "FRAKTAL",  pink);
    styleKnob(stutterKnob,  stutterLabel,  "STUTTER",  pink);
    styleKnob(morphKnob,    morphLabel,    "MORPH",    violet);
    styleKnob(morphAutoKnob,morphAutoLabel,"AUTO",     violet);
    styleKnob(phaseDestKnob,phaseDestLabel,"PHASE",    violet);
    styleKnob(timeFoldKnob, timeFoldLabel, "TIME",     violet);
    styleKnob(lfo2RateKnob,   lfo2RateLabel,   "L2 RATE",  blue);
    styleKnob(lfo2DepthKnob,  lfo2DepthLabel,  "L2 DEPTH", blue);
    styleKnob(lfo2AttackKnob, lfo2AttackLabel, "L2 ATK",   blue);
    styleKnob(lfo2DecayKnob,  lfo2DecayLabel,  "L2 DEC",   blue);
    styleKnob(lfo2SustainKnob,lfo2SustainLabel,"L2 SUS",   blue);
    styleKnob(lfo2ReleaseKnob,lfo2ReleaseLabel,"L2 REL",   blue);
    styleKnob(delayMixKnob,  delayMixLabel,   "DLY MIX",  red);
    styleKnob(delayTimeKnob, delayTimeLabel,  "DLY TIME", red);
    styleKnob(delayFBKnob,   delayFBLabel,    "DLY FB",   red);
    styleKnob(reverbMixKnob, reverbMixLabel,  "REV MIX",  violet);
    styleKnob(reverbSizeKnob,reverbSizeLabel, "REV SIZE", violet);

    // ── OSC 3: Sample Player ──────────────────────────────────────
    juce::Colour smpCol (0xFFFF9944);  // warmes Orange für OSC3

    styleKnob (osc3VolKnob,  osc3VolLabel,  "SMP VOL",  smpCol);
    styleKnob (smpStartKnob, smpStartLabel, "START",    smpCol);
    styleKnob (smpEndKnob,   smpEndLabel,   "END",      smpCol);

    osc3OnBtn.setColour (juce::ToggleButton::textColourId,        smpCol);
    osc3OnBtn.setColour (juce::ToggleButton::tickColourId,        smpCol);
    osc3OnBtn.setColour (juce::ToggleButton::tickDisabledColourId,juce::Colour(0xFF333333));
    addAndMakeVisible (osc3OnBtn);
    osc3OnAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts,"osc3On",osc3OnBtn);

    // Root Note Dropdown (MIDI 0–127, zeige Note-Namen)
    for (int i=0;i<128;++i)
        smpRootBox.addItem (juce::MidiMessage::getMidiNoteName(i,true,true,4), i+1);
    styleCombo (smpRootBox, smpCol);
    addAndMakeVisible (smpRootBox);
    smpRootAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts,"smpRoot",smpRootBox);
    smpRootLabel.setText ("ROOT", juce::dontSendNotification);
    smpRootLabel.setFont (juce::FontOptions("Helvetica Neue",7.5f,juce::Font::plain));
    smpRootLabel.setColour (juce::Label::textColourId, smpCol.withAlpha(0.6f));
    smpRootLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (smpRootLabel);

    // Loop Mode
    smpLoopBox.addItem ("Off",      1);
    smpLoopBox.addItem ("Forward",  2);
    smpLoopBox.addItem ("PingPong", 3);
    styleCombo (smpLoopBox, smpCol);
    addAndMakeVisible (smpLoopBox);
    smpLoopAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts,"smpLoop",smpLoopBox);
    smpLoopLabel.setText ("LOOP", juce::dontSendNotification);
    smpLoopLabel.setFont (juce::FontOptions("Helvetica Neue",7.5f,juce::Font::plain));
    smpLoopLabel.setColour (juce::Label::textColourId, smpCol.withAlpha(0.6f));
    smpLoopLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (smpLoopLabel);

    // File-Name Label
    smpFileLabel.setText ("-- no sample loaded --", juce::dontSendNotification);
    smpFileLabel.setFont (juce::FontOptions("Helvetica Neue",8.f,juce::Font::plain));
    smpFileLabel.setColour (juce::Label::textColourId, smpCol.withAlpha(0.7f));
    smpFileLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (smpFileLabel);

    // Load Button
    smpLoadBtn.setColour (juce::TextButton::buttonColourId,  juce::Colour(0xFF181818));
    smpLoadBtn.setColour (juce::TextButton::textColourOffId, smpCol);
    addAndMakeVisible (smpLoadBtn);
    smpLoadBtn.onClick = [this]
    {
        fileChooser = std::make_unique<juce::FileChooser> (
            "Load Sample",
            juce::File::getSpecialLocation (juce::File::userHomeDirectory),
            "*.wav;*.aiff;*.aif;*.flac;*.mp3");
        fileChooser->launchAsync (
            juce::FileBrowserComponent::openMode |
            juce::FileBrowserComponent::canSelectFiles,
            [this](const juce::FileChooser& fc)
            {
                auto file = fc.getResult();
                if (!file.existsAsFile()) return;
                // In alle Voices laden
                for (int i=0; i<8; ++i)
                    if (auto* v = dynamic_cast<SynthVoice*>(
                            processor.getSynth().getVoice(i)))
                        v->getSampleOsc().loadFile (file);
                smpFileLabel.setText (file.getFileName(), juce::dontSendNotification);
            });
    };

    osc3VolAttach  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts,"osc3Vol",  osc3VolKnob);
    smpStartAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts,"smpStart", smpStartKnob);
    smpEndAttach   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts,"smpEnd",   smpEndKnob);
    pwmAttach        = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts,"pwm",          pwmKnob);
    osc1VolAttach    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts,"osc1Vol",      osc1VolKnob);
    osc2VolAttach    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts,"osc2Vol",      osc2VolKnob);
    osc2DetAttach    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts,"osc2Detune",   osc2DetKnob);
    osc2PwmAttach    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts,"osc2Pwm",      osc2PwmKnob);
    gran1Attach      = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts,"gran1",        gran1Knob);
    gran2Attach      = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts,"gran2",        gran2Knob);
    portaAttach      = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts,"portamento",   portaKnob);
    uniDetuneAttach  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts,"unisonDetune", uniDetuneKnob);
    uniSpreadAttach  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts,"unisonSpread", uniSpreadKnob);
    volumeAttach     = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts,"volume",       volumeKnob);
    cutoffAttach     = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts,"cutoff",       cutoffKnob);
    resonanceAttach  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts,"resonance",    resonanceKnob);
    driveAttach      = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts,"drive",        driveKnob);
    filterEnvAttach  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts,"filterEnvAmt", filterEnvKnob);
    lfoRateAttach    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts,"lfoRate",      lfoRateKnob);
    lfoDepthAttach   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts,"lfoDepth",     lfoDepthKnob);
    attackAttach     = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts,"attack",       attackKnob);
    decayAttach      = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts,"decay",        decayKnob);
    sustainAttach    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts,"sustain",      sustainKnob);
    releaseAttach    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts,"release",      releaseKnob);
    chaosAttach      = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts,"chaos",        chaosKnob);
    chaos2Attach     = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts,"chaos2",       chaos2Knob);
    stutterAttach    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts,"stutter",      stutterKnob);
    morphAttach      = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts,"morph",        morphKnob);
    morphAutoAttach  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts,"morphAuto",    morphAutoKnob);
    phaseDestAttach  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts,"phaseDest",    phaseDestKnob);
    timeFoldAttach   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts,"timeFold",     timeFoldKnob);
    lfo2RateAttach   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts,"lfo2Rate",     lfo2RateKnob);
    lfo2DepthAttach  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts,"lfo2Depth",    lfo2DepthKnob);
    lfo2AttackAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts,"lfo2Attack",   lfo2AttackKnob);
    lfo2DecayAttach  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts,"lfo2Decay",    lfo2DecayKnob);
    lfo2SustainAttach= std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts,"lfo2Sustain",  lfo2SustainKnob);
    lfo2ReleaseAttach= std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts,"lfo2Release",  lfo2ReleaseKnob);
    delayMixAttach   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts,"delayMix",     delayMixKnob);
    delayTimeAttach  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts,"delayTime",    delayTimeKnob);
    delayFBAttach    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts,"delayFeedback",delayFBKnob);
    reverbMixAttach  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts,"reverbMix",    reverbMixKnob);
    reverbSizeAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts,"reverbSize",   reverbSizeKnob);
}

FraktalSynth303AudioProcessorEditor::~FraktalSynth303AudioProcessorEditor() {}

// ── Paint ─────────────────────────────────────────────────────────
void FraktalSynth303AudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll(C_BG);
    g.setColour(C_ACCENT); g.fillRect(0,0,W,2);

    g.setFont(juce::FontOptions("Helvetica Neue",12.f,juce::Font::bold));
    g.setColour(C_ACCENT);
    g.drawText("FRAKTAL 303",12,7,300,16,juce::Justification::left);
    g.setFont(juce::FontOptions("Helvetica Neue",8.f,juce::Font::plain));
    g.setColour(C_MUTED);
    g.drawText("dual osc · morph · phase · fold · gran · chaos · lfo2 · delay · reverb · arp · unison",
               12,22,700,12,juce::Justification::left);

    g.setColour(juce::Colour(0xFF0E0E0E)); g.fillRect(0,36,W,38);
    g.setColour(C_DIM); g.fillRect(0,74,W,1);
    g.setFont(juce::FontOptions("Helvetica Neue",7.5f,juce::Font::plain));
    g.setColour(C_MUTED); g.drawText("PRESET",12,42,50,12,juce::Justification::left);

    if (processor.isMidiLearnActive()) {
        g.setColour(juce::Colour(0xFFFF4488).withAlpha(0.9f));
        g.drawText("● MIDI LEARN — move a CC now",W-290,42,280,12,juce::Justification::right);
    }

    // Divider
    g.setColour(C_DIM);
    for (int x:{300,500,640,780,920,1160,1440})
        g.fillRect(x,74,1,H-80);

    // OSC1/2 Trennlinie
    g.setColour(juce::Colour(0xFF1A1A1A));
    g.fillRect(150,78,1,H-84);

    juce::Colour violet(0xFFCC44FF),blue(0xFF44AAFF),red(0xFFFF5555),
                 cyan(0xFF00DDCC),lime(0xFF88FF44),smpC(0xFFFF9944);

    drawSection(g,"OSC 1",         {  0,74,150,22},C_MUTED);
    drawSection(g,"OSC 2",         {151,74,149,22},lime);
    drawSection(g,"FILTER",        {301,74,199,22},C_MUTED);
    drawSection(g,"ADSR",          {501,74,139,22},C_MUTED);
    drawSection(g,"FX",            {641,74,139,22},C_MUTED);
    drawSection(g,"LIVE",          {781,74,139,22},violet);
    drawSection(g,"LFO 2",         {921,74,239,22},blue);
    drawSection(g,"DELAY VERB ARP",{1161,74,279,22},red);
    drawSection(g,"OSC 3  SAMPLE", {1441,74,259,22},smpC);

    g.setColour(lime.withAlpha(0.04f));   g.fillRect(151,74,149,H-80);
    g.setColour(violet.withAlpha(0.04f)); g.fillRect(781,74,139,H-80);
    g.setColour(blue.withAlpha(0.04f));   g.fillRect(921,74,239,H-80);
    g.setColour(red.withAlpha(0.03f));    g.fillRect(1161,74,279,H-80);
    g.setColour(smpC.withAlpha(0.04f));   g.fillRect(1441,74,259,H-80);

    g.setFont(juce::FontOptions("Helvetica Neue",6.5f,juce::Font::plain));
    g.setColour(C_MUTED.withAlpha(0.3f));
    g.drawText("RIGHT-CLICK any knob for MIDI Learn",W-260,SCOPE_Y-12,250,10,juce::Justification::right);
    g.setColour(C_MUTED.withAlpha(0.4f));
    g.drawText("OSCILLOSCOPE",8,SCOPE_Y-12,120,10,juce::Justification::left);
}

// ── Resized ───────────────────────────────────────────────────────
void FraktalSynth303AudioProcessorEditor::resized()
{
    // Preset Bar
    // Preset: Kategorie | Name-Dropdown | LOAD | Textfeld | SAVE | RANDOM
    presetCategoryBox.setBounds(62,  40, 90,  22);
    presetNameBox.setBounds    (158, 40, 160, 22);
    presetLoadBtn.setBounds    (324, 40, 58,  22);   // direkt rechts vom Dropdown
    presetNameEdit.setBounds   (390, 40, 130, 22);
    presetSaveBtn.setBounds    (526, 40, 58,  22);   // direkt rechts vom Textfeld
    randomBtn.setBounds        (600, 40, 80,  22);

    scope.setBounds(0,SCOPE_Y,W,SCOPE_H);

    // ── OSC 1 (0–149) ─────────────────────────────────────────────
    waveLabel.setBounds   (8,TOP-16,130,13);
    waveSelector.setBounds(8,TOP,   130,22);
    // Row 2: PWM + OSC1 VOL
    pwmKnob.setBounds    (8,       ROW2,KW,KH);
    pwmLabel.setBounds   (8,       ROW2+KH-2,KW,13);
    osc1VolKnob.setBounds(8+KW+GAP,ROW2,KW,KH);
    osc1VolLabel.setBounds(8+KW+GAP,ROW2+KH-2,KW,13);
    // Row 3: GRAN1 + GRAN2
    gran1Knob.setBounds  (8,       ROW3,KW,KH);
    gran1Label.setBounds (8,       ROW3+KH-2,KW,13);
    gran2Knob.setBounds  (8+KW+GAP,ROW3,KW,KH);
    gran2Label.setBounds (8+KW+GAP,ROW3+KH-2,KW,13);

    // ── OSC 2 (151–299) ───────────────────────────────────────────
    // Neu: wave2 bekommt volle Breite Row1, Oct+OnBtn darunter als Dropdown+Toggle
    int o2 = 157;
    wave2Label.setBounds   (o2,  TOP-16, 140, 13);
    wave2Selector.setBounds(o2,  TOP,    140, 24);   // volle Breite, gut lesbar

    // Oct als breites Dropdown + On-Toggle nebeneinander in ROW2-Bereich
    osc2OctLabel.setBounds (o2,       TOP+30, 60, 13);
    osc2OctBox.setBounds   (o2,       TOP+43, 60, 22);  // breit genug für "+2"
    osc2OnBtn.setBounds    (o2+65,    TOP+43, 75, 22);   // als sichtbarer Toggle

    // Row 2: OSC2 VOL + DETUNE
    osc2VolKnob.setBounds  (o2,        ROW2, KW, KH);
    osc2VolLabel.setBounds (o2,        ROW2+KH-2, KW, 13);
    osc2DetKnob.setBounds  (o2+KW+GAP, ROW2, KW, KH);
    osc2DetLabel.setBounds (o2+KW+GAP, ROW2+KH-2, KW, 13);
    // Row 3: OSC2 PWM + PORTA
    osc2PwmKnob.setBounds  (o2,        ROW3, KW, KH);
    osc2PwmLabel.setBounds (o2,        ROW3+KH-2, KW, 13);
    portaKnob.setBounds    (o2+KW+GAP, ROW3, KW, KH);
    portaLabel.setBounds   (o2+KW+GAP, ROW3+KH-2, KW, 13);

    // ── FILTER (300–499) — neu organisiert ───────────────────────
    int fx = 306;
    // Row 1: CUTOFF + RESO + ENV  (nur 3 Knobs, kein Overflow)
    cutoffKnob.setBounds    (fx,            TOP, KW, KH);
    cutoffLabel.setBounds   (fx,            TOP+KH-2, KW, 13);
    resonanceKnob.setBounds (fx+KW+GAP,     TOP, KW, KH);
    resonanceLabel.setBounds(fx+KW+GAP,     TOP+KH-2, KW, 13);
    filterEnvKnob.setBounds (fx+(KW+GAP)*2, TOP, KW, KH);
    filterEnvLabel.setBounds(fx+(KW+GAP)*2, TOP+KH-2, KW, 13);
    // Row 2: DRIVE + LFO RATE + LFO DEPTH
    driveKnob.setBounds    (fx,            ROW2, KW, KH);
    driveLabel.setBounds   (fx,            ROW2+KH-2, KW, 13);
    lfoRateKnob.setBounds  (fx+KW+GAP,     ROW2, KW, KH);
    lfoRateLabel.setBounds (fx+KW+GAP,     ROW2+KH-2, KW, 13);
    lfoDepthKnob.setBounds (fx+(KW+GAP)*2, ROW2, KW, KH);
    lfoDepthLabel.setBounds(fx+(KW+GAP)*2, ROW2+KH-2, KW, 13);
    // Filter TYPE — einheitliche Dropdown-Linie
    filterTypeBox.setBounds  (fx, DB, 188, 24);
    filterTypeLabel.setBounds(fx, DL, 188, 13);

    // ── ADSR (500–639) ────────────────────────────────────────────
    int ax = 506;
    attackKnob.setBounds  (ax,        TOP, KW, KH);
    attackLabel.setBounds (ax,        TOP+KH-2, KW, 13);
    decayKnob.setBounds   (ax+KW+GAP, TOP, KW, KH);
    decayLabel.setBounds  (ax+KW+GAP, TOP+KH-2, KW, 13);
    sustainKnob.setBounds (ax,        ROW2, KW, KH);
    sustainLabel.setBounds(ax,        ROW2+KH-2, KW, 13);
    releaseKnob.setBounds (ax+KW+GAP, ROW2, KW, KH);
    releaseLabel.setBounds(ax+KW+GAP, ROW2+KH-2, KW, 13);

    // ── FX (640–779) ──────────────────────────────────────────────
    int cx = 646;
    chaosKnob.setBounds   (cx,        TOP, KW, KH);
    chaosLabel.setBounds  (cx,        TOP+KH-2, KW, 13);
    chaos2Knob.setBounds  (cx+KW+GAP, TOP, KW, KH);
    chaos2Label.setBounds (cx+KW+GAP, TOP+KH-2, KW, 13);
    stutterKnob.setBounds (cx,        ROW2, KW, KH);
    stutterLabel.setBounds(cx,        ROW2+KH-2, KW, 13);
    // Stutter Mode + Div — einheitliche Dropdown-Linie, nebeneinander
    stutterModeBox.setBounds(cx,    DB, 62, 22);
    stutterDivBox.setBounds (cx+66, DB, 62, 22);

    // ── LIVE (780–919) ────────────────────────────────────────────
    int lx = 786;
    morphKnob.setBounds     (lx,        TOP, KW, KH);
    morphLabel.setBounds    (lx,        TOP+KH-2, KW, 13);
    morphAutoKnob.setBounds (lx+KW+GAP, TOP, KW, KH);
    morphAutoLabel.setBounds(lx+KW+GAP, TOP+KH-2, KW, 13);
    phaseDestKnob.setBounds (lx,        ROW2, KW, KH);
    phaseDestLabel.setBounds(lx,        ROW2+KH-2, KW, 13);
    timeFoldKnob.setBounds  (lx+KW+GAP, ROW2, KW, KH);
    timeFoldLabel.setBounds (lx+KW+GAP, ROW2+KH-2, KW, 13);
    // ROW3: Unison hier (passt thematisch zu Live-Performance)
    uniDetuneKnob.setBounds (lx,        ROW3, KW, KH);
    uniDetuneLabel.setBounds(lx,        ROW3+KH-2, KW, 13);
    uniSpreadKnob.setBounds (lx+KW+GAP, ROW3, KW, KH);
    uniSpreadLabel.setBounds(lx+KW+GAP, ROW3+KH-2, KW, 13);

    // ── LFO 2 (920–1159) ──────────────────────────────────────────
    int l2 = 926;
    lfo2RateKnob.setBounds    (l2,            TOP, KW, KH);
    lfo2RateLabel.setBounds   (l2,            TOP+KH-2, KW, 13);
    lfo2DepthKnob.setBounds   (l2+KW+GAP,     TOP, KW, KH);
    lfo2DepthLabel.setBounds  (l2+KW+GAP,     TOP+KH-2, KW, 13);
    lfo2TargetBox.setBounds   (l2+(KW+GAP)*2, DB, 118, 24);
    lfo2TargetLabel.setBounds (l2+(KW+GAP)*2, DL, 118, 13);
    lfo2AttackKnob.setBounds  (l2,            ROW2, KW, KH);
    lfo2AttackLabel.setBounds (l2,            ROW2+KH-2, KW, 13);
    lfo2DecayKnob.setBounds   (l2+KW+GAP,     ROW2, KW, KH);
    lfo2DecayLabel.setBounds  (l2+KW+GAP,     ROW2+KH-2, KW, 13);
    lfo2SustainKnob.setBounds (l2,            ROW3, KW, KH);
    lfo2SustainLabel.setBounds(l2,            ROW3+KH-2, KW, 13);
    lfo2ReleaseKnob.setBounds (l2+KW+GAP,     ROW3, KW, KH);
    lfo2ReleaseLabel.setBounds(l2+KW+GAP,     ROW3+KH-2, KW, 13);

    // ── DELAY + REVERB + ARP (1160–1439) ─────────────────────────
    int rx = 1166;
    delayMixKnob.setBounds   (rx,            TOP, KW, KH);
    delayMixLabel.setBounds  (rx,            TOP+KH-2, KW, 13);
    delayTimeKnob.setBounds  (rx+KW+GAP,     TOP, KW, KH);
    delayTimeLabel.setBounds (rx+KW+GAP,     TOP+KH-2, KW, 13);
    delayFBKnob.setBounds    (rx+(KW+GAP)*2, TOP, KW, KH);
    delayFBLabel.setBounds   (rx+(KW+GAP)*2, TOP+KH-2, KW, 13);
    reverbMixKnob.setBounds  (rx,            ROW2, KW, KH);
    reverbMixLabel.setBounds (rx,            ROW2+KH-2, KW, 13);
    reverbSizeKnob.setBounds (rx+KW+GAP,     ROW2, KW, KH);
    reverbSizeLabel.setBounds(rx+KW+GAP,     ROW2+KH-2, KW, 13);
    volumeKnob.setBounds     (rx+(KW+GAP)*2, ROW2, KW, KH);
    volumeLabel.setBounds    (rx+(KW+GAP)*2, ROW2+KH-2, KW, 13);
    arpModeBox.setBounds(rx,     DB,   88, 22);
    arpDivBox.setBounds (rx+93,  DB,   68, 22);
    arpOctBox.setBounds (rx+166, DB,   50, 22);
    arpOnBtn.setBounds  (rx,     DL,   60, 18);
    arpLabel.setBounds  (rx+64,  DL,  140, 13);

    // ── OSC 3: Sample Player (1440–1699) ──────────────────────────
    int s3 = 1446;
    // Row 1: Load-Button + On-Toggle + Filename
    osc3OnBtn.setBounds   (s3,       TOP-22, 50, 20);
    smpLoadBtn.setBounds  (s3+54,    TOP-22, 110, 20);
    smpFileLabel.setBounds(s3,       TOP+2,  248, 18);
    // Row 2: VOL + START + END
    osc3VolKnob.setBounds  (s3,          ROW2, KW, KH);
    osc3VolLabel.setBounds (s3,          ROW2+KH-2, KW, 13);
    smpStartKnob.setBounds (s3+KW+GAP,   ROW2, KW, KH);
    smpStartLabel.setBounds(s3+KW+GAP,   ROW2+KH-2, KW, 13);
    smpEndKnob.setBounds   (s3+(KW+GAP)*2,ROW2, KW, KH);
    smpEndLabel.setBounds  (s3+(KW+GAP)*2,ROW2+KH-2, KW, 13);
    smpRootBox.setBounds   (s3,      DB,  110, 22);
    smpLoopBox.setBounds   (s3+115,  DB,   80, 22);
    smpRootLabel.setBounds (s3,      DL,  110, 13);
    smpLoopLabel.setBounds (s3+115,  DL,   80, 13);
}

// ── Helpers ───────────────────────────────────────────────────────
void FraktalSynth303AudioProcessorEditor::styleKnob(
    juce::Slider& s,juce::Label& l,const juce::String& name,juce::Colour ac)
{
    s.setSliderStyle(juce::Slider::RotaryVerticalDrag);
    s.setTextBoxStyle(juce::Slider::NoTextBox,false,0,0);
    s.setColour(juce::Slider::rotarySliderFillColourId,   ac);
    s.setColour(juce::Slider::rotarySliderOutlineColourId,juce::Colour(0xFF202020));
    s.setColour(juce::Slider::thumbColourId,              ac);
    s.setColour(juce::Slider::backgroundColourId,         juce::Colour(0xFF141414));
    addAndMakeVisible(s);
    l.setText(name,juce::dontSendNotification);
    l.setFont(juce::FontOptions("Helvetica Neue",7.5f,juce::Font::plain));
    l.setColour(juce::Label::textColourId,ac.withAlpha(0.75f));
    l.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(l);
}

void FraktalSynth303AudioProcessorEditor::styleCombo(juce::ComboBox& b,juce::Colour c)
{
    b.setColour(juce::ComboBox::backgroundColourId,juce::Colour(0xFF141414));
    b.setColour(juce::ComboBox::textColourId,      c);
    b.setColour(juce::ComboBox::outlineColourId,   juce::Colour(0xFF2A2A2A));
    b.setColour(juce::ComboBox::arrowColourId,     c);
}

void FraktalSynth303AudioProcessorEditor::drawSection(
    juce::Graphics& g,const juce::String& t,juce::Rectangle<int> b,juce::Colour c)
{
    g.setFont(juce::FontOptions("Helvetica Neue",7.5f,juce::Font::plain));
    g.setColour(c.withAlpha(0.9f));
    g.drawText(t,b,juce::Justification::centred);
}

void FraktalSynth303AudioProcessorEditor::refreshPresetList()
{
    auto cat=PresetManager::getCategories()[presetCategoryBox.getSelectedItemIndex()];
    auto ps=PresetManager::getPresetsInCategory(cat);
    presetNameBox.clear();
    for (int i=0;i<ps.size();++i) presetNameBox.addItem(ps[i],i+1);
    if (ps.size()>0) presetNameBox.setSelectedItemIndex(0);
}

void FraktalSynth303AudioProcessorEditor::randomiseAll()
{
    auto& apvts=processor.apvts;
    auto& rng=juce::Random::getSystemRandom();
    auto rF=[&](const juce::String& id,float mn,float mx){
        if (auto* p=dynamic_cast<juce::RangedAudioParameter*>(apvts.getParameter(id)))
            p->setValueNotifyingHost(p->convertTo0to1(mn+rng.nextFloat()*(mx-mn)));
    };
    auto rN=[&](const juce::String& id){
        if (auto* p=apvts.getParameter(id)) p->setValueNotifyingHost(rng.nextFloat());
    };
    auto rC=[&](const juce::String& id,int n){
        if (auto* p=apvts.getParameter(id))
            p->setValueNotifyingHost((float)rng.nextInt(n)/(float)(n-1));
    };

    rC("wave",6); rC("wave2",6);
    rC("filterType",4);
    rC("osc2Oct",5);
    rF("pwm",0.1f,0.9f); rN("osc1Vol");
    rF("osc2Vol",0.0f,0.7f); rF("osc2Detune",-30.f,30.f); rF("osc2Pwm",0.1f,0.9f);
    rF("cutoff",200.f,8000.f); rN("resonance"); rN("drive"); rN("filterEnvAmt");
    rF("lfoRate",0.1f,8.f); rN("lfoDepth");
    rF("lfo2Rate",0.1f,12.f); rN("lfo2Depth"); rC("lfo2Target",4);
    rF("lfo2Attack",0.001f,2.f); rF("lfo2Decay",0.01f,2.f); rN("lfo2Sustain"); rF("lfo2Release",0.01f,2.f);
    rF("attack",0.001f,1.f); rF("decay",0.05f,1.5f); rN("sustain"); rF("release",0.05f,2.f);
    rF("gran1",0.f,0.4f); rF("gran2",0.f,0.4f);
    rF("chaos",0.f,0.6f); rN("chaos2"); rF("stutter",0.f,0.5f);
    rF("morph",0.f,5.f); rN("morphAuto"); rN("phaseDest"); rN("timeFold");
    rF("portamento",0.f,0.5f); rF("unisonDetune",0.f,25.f); rN("unisonSpread");
    rF("delayMix",0.f,0.5f); rF("delayTime",0.1f,1.f); rF("delayFeedback",0.1f,0.7f);
    rF("reverbMix",0.f,0.5f); rN("reverbSize");
    rF("volume",0.5f,1.f);
}

juce::AudioProcessorEditor* FraktalSynth303AudioProcessor::createEditor()
{
    return new FraktalSynth303AudioProcessorEditor(*this);
}
