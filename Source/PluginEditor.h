#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

// ═══════════════════════════════════════════════════════════════════
//  Oscilloscope
// ═══════════════════════════════════════════════════════════════════
class OscilloscopeComponent : public juce::Component, public juce::Timer
{
public:
    OscilloscopeComponent (FraktalSynth303AudioProcessor& p) : proc(p) { startTimerHz(30); }
    void timerCallback() override { proc.getScopeData(scopeData); repaint(); }
    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        g.fillAll (juce::Colour(0xFF080808));
        g.setColour (juce::Colour(0xFF1A1A1A));
        g.drawRect (b,1.f);
        g.setColour (juce::Colour(0xFF1E1E1E));
        g.drawHorizontalLine((int)b.getCentreY(),b.getX(),b.getRight());
        // Grid
        for (int x=1;x<4;++x) {
            g.setColour(juce::Colour(0xFF151515));
            g.drawVerticalLine((int)(b.getX()+b.getWidth()*x/4.f),(float)b.getY(),(float)b.getBottom());
        }
        juce::Path p;
        float cy=b.getCentreY(), w=b.getWidth();
        bool started = false;
        for (int i=0;i<FraktalSynth303AudioProcessor::SCOPE_SIZE;++i) {
            float x=b.getX()+(float)i/FraktalSynth303AudioProcessor::SCOPE_SIZE*w;
            float y=cy-scopeData[i]*cy*0.82f;
            if (!started) { p.startNewSubPath(x,y); started=true; }
            else          { p.lineTo(x,y); }
        }
        g.setColour(juce::Colour(0xFFC8FF00));
        g.strokePath(p,juce::PathStrokeType(1.3f));
    }
private:
    FraktalSynth303AudioProcessor& proc;
    std::array<float,FraktalSynth303AudioProcessor::SCOPE_SIZE> scopeData{};
};

// ═══════════════════════════════════════════════════════════════════
//  MidiLearnSlider — Rechtsklick öffnet MIDI-Learn
// ═══════════════════════════════════════════════════════════════════
class MidiLearnSlider : public juce::Slider
{
public:
    MidiLearnSlider (FraktalSynth303AudioProcessor& p, const juce::String& id)
        : proc(p), paramId(id) {}
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isRightButtonDown()) {
            juce::PopupMenu m;
            m.addItem(1,"MIDI Learn");
            for (auto& kv : proc.getCCMap())
                if (kv.second==paramId)
                    m.addItem(2,"Clear CC "+juce::String(kv.first));
            m.showMenuAsync(juce::PopupMenu::Options(),[this](int r){
                if (r==1) proc.startMidiLearn(paramId);
            });
        } else { juce::Slider::mouseDown(e); }
    }
private:
    FraktalSynth303AudioProcessor& proc;
    juce::String paramId;
};

// ═══════════════════════════════════════════════════════════════════
//  PluginEditor
// ═══════════════════════════════════════════════════════════════════
class FraktalSynth303AudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    FraktalSynth303AudioProcessorEditor (FraktalSynth303AudioProcessor&);
    ~FraktalSynth303AudioProcessorEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    FraktalSynth303AudioProcessor& processor;
    const juce::Colour C_BG    {0xFF080808};
    const juce::Colour C_ACCENT{0xFFC8FF00};
    const juce::Colour C_DIM   {0xFF2A2A2A};
    const juce::Colour C_MUTED {0xFF555555};

    OscilloscopeComponent scope{processor};

    // ── ComboBoxes ────────────────────────────────────────────────
    juce::ComboBox waveSelector, wave2Selector;
    juce::ComboBox osc2OctBox;
    juce::ComboBox stutterModeBox, stutterDivBox;
    juce::ComboBox filterTypeBox;
    juce::ComboBox lfo2TargetBox;
    juce::ComboBox arpModeBox, arpDivBox, arpOctBox;
    juce::ToggleButton osc2OnBtn{"OSC2"};
    juce::ToggleButton arpOnBtn{"ARP"};

    // ── Knobs ─────────────────────────────────────────────────────
    // OSC1
    MidiLearnSlider pwmKnob      {processor,"pwm"};
    MidiLearnSlider osc1VolKnob  {processor,"osc1Vol"};
    // OSC2
    MidiLearnSlider osc2VolKnob  {processor,"osc2Vol"};
    MidiLearnSlider osc2DetKnob  {processor,"osc2Detune"};
    MidiLearnSlider osc2PwmKnob  {processor,"osc2Pwm"};
    // OSC shared
    MidiLearnSlider gran1Knob    {processor,"gran1"};
    MidiLearnSlider gran2Knob    {processor,"gran2"};
    MidiLearnSlider portaKnob    {processor,"portamento"};
    MidiLearnSlider uniDetuneKnob{processor,"unisonDetune"};
    MidiLearnSlider uniSpreadKnob{processor,"unisonSpread"};
    MidiLearnSlider volumeKnob   {processor,"volume"};
    // Filter
    MidiLearnSlider cutoffKnob   {processor,"cutoff"};
    MidiLearnSlider resonanceKnob{processor,"resonance"};
    MidiLearnSlider driveKnob    {processor,"drive"};
    MidiLearnSlider filterEnvKnob{processor,"filterEnvAmt"};
    MidiLearnSlider lfoRateKnob  {processor,"lfoRate"};
    MidiLearnSlider lfoDepthKnob {processor,"lfoDepth"};
    // ADSR
    MidiLearnSlider attackKnob   {processor,"attack"};
    MidiLearnSlider decayKnob    {processor,"decay"};
    MidiLearnSlider sustainKnob  {processor,"sustain"};
    MidiLearnSlider releaseKnob  {processor,"release"};
    // FX
    MidiLearnSlider chaosKnob    {processor,"chaos"};
    MidiLearnSlider chaos2Knob   {processor,"chaos2"};
    MidiLearnSlider stutterKnob  {processor,"stutter"};
    // LIVE
    MidiLearnSlider morphKnob    {processor,"morph"};
    MidiLearnSlider morphAutoKnob{processor,"morphAuto"};
    MidiLearnSlider phaseDestKnob{processor,"phaseDest"};
    MidiLearnSlider timeFoldKnob {processor,"timeFold"};
    // LFO2
    MidiLearnSlider lfo2RateKnob   {processor,"lfo2Rate"};
    MidiLearnSlider lfo2DepthKnob  {processor,"lfo2Depth"};
    MidiLearnSlider lfo2AttackKnob {processor,"lfo2Attack"};
    MidiLearnSlider lfo2DecayKnob  {processor,"lfo2Decay"};
    MidiLearnSlider lfo2SustainKnob{processor,"lfo2Sustain"};
    MidiLearnSlider lfo2ReleaseKnob{processor,"lfo2Release"};
    // FX2
    MidiLearnSlider delayMixKnob   {processor,"delayMix"};
    MidiLearnSlider delayTimeKnob  {processor,"delayTime"};
    MidiLearnSlider delayFBKnob    {processor,"delayFeedback"};
    MidiLearnSlider reverbMixKnob  {processor,"reverbMix"};
    MidiLearnSlider reverbSizeKnob {processor,"reverbSize"};

    // OSC 3 — Sample Player
    juce::TextButton        smpLoadBtn  {"LOAD SAMPLE"};
    juce::Label             smpFileLabel;
    MidiLearnSlider         osc3VolKnob {processor,"osc3Vol"};
    MidiLearnSlider         smpStartKnob{processor,"smpStart"};
    MidiLearnSlider         smpEndKnob  {processor,"smpEnd"};
    juce::ComboBox          smpRootBox, smpLoopBox;
    juce::ToggleButton      osc3OnBtn   {"OSC3"};
    juce::Label             osc3VolLabel, smpStartLabel, smpEndLabel;
    juce::Label             smpRootLabel, smpLoopLabel, osc3Label;
    std::unique_ptr<juce::FileChooser> fileChooser;

    // ── Labels ────────────────────────────────────────────────────
    juce::Label waveLabel,wave2Label,osc2OctLabel,osc2OnLabel;
    juce::Label pwmLabel,osc1VolLabel,osc2VolLabel,osc2DetLabel,osc2PwmLabel;
    juce::Label gran1Label,gran2Label,portaLabel,uniDetuneLabel,uniSpreadLabel,volumeLabel;
    juce::Label cutoffLabel,resonanceLabel,driveLabel,filterEnvLabel,filterTypeLabel;
    juce::Label lfoRateLabel,lfoDepthLabel;
    juce::Label attackLabel,decayLabel,sustainLabel,releaseLabel;
    juce::Label chaosLabel,chaos2Label,stutterLabel;
    juce::Label morphLabel,morphAutoLabel,phaseDestLabel,timeFoldLabel;
    juce::Label lfo2RateLabel,lfo2DepthLabel,lfo2TargetLabel;
    juce::Label lfo2AttackLabel,lfo2DecayLabel,lfo2SustainLabel,lfo2ReleaseLabel;
    juce::Label delayMixLabel,delayTimeLabel,delayFBLabel;
    juce::Label reverbMixLabel,reverbSizeLabel;
    juce::Label arpLabel;

    // ── Preset ────────────────────────────────────────────────────
    juce::ComboBox   presetCategoryBox, presetNameBox;
    juce::TextButton presetSaveBtn{"SAVE"}, presetLoadBtn{"LOAD"}, randomBtn{"RANDOM"};
    juce::TextEditor presetNameEdit;

    // ── Attachments ───────────────────────────────────────────────

    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> waveAttach,wave2Attach,osc2OctAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> stutterModeAttach,stutterDivAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> filterTypeAttach,lfo2TargetAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> arpModeAttach,arpDivAttach,arpOctAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> osc2OnAttach,arpOnAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> pwmAttach,osc1VolAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> osc2VolAttach,osc2DetAttach,osc2PwmAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> gran1Attach,gran2Attach,portaAttach,uniDetuneAttach,uniSpreadAttach,volumeAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> cutoffAttach,resonanceAttach,driveAttach,filterEnvAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> lfoRateAttach,lfoDepthAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attackAttach,decayAttach,sustainAttach,releaseAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> chaosAttach,chaos2Attach,stutterAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> morphAttach,morphAutoAttach,phaseDestAttach,timeFoldAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> lfo2RateAttach,lfo2DepthAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> lfo2AttackAttach,lfo2DecayAttach,lfo2SustainAttach,lfo2ReleaseAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> delayMixAttach,delayTimeAttach,delayFBAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> reverbMixAttach,reverbSizeAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> osc3VolAttach, smpStartAttach, smpEndAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> smpRootAttach, smpLoopAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> osc3OnAttach;

    void styleKnob(juce::Slider&,juce::Label&,const juce::String&,juce::Colour);
    void styleCombo(juce::ComboBox&,juce::Colour);
    void drawSection(juce::Graphics&,const juce::String&,juce::Rectangle<int>,juce::Colour);
    void refreshPresetList();
    void randomiseAll();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(FraktalSynth303AudioProcessorEditor)
};
