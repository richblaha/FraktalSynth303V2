#pragma once
#include <JuceHeader.h>
#include "WaveEngine.h"
#include "SynthVoice.h"
#include "SynthSound.h"
#include "Arpeggiator.h"
#include <array>
#include <unordered_map>

// ═══════════════════════════════════════════════════════════════════
//  PresetManager
// ═══════════════════════════════════════════════════════════════════
class PresetManager
{
public:
    static const juce::StringArray& getCategories()
    {
        static juce::StringArray cats { "Bass", "Pad", "Lead", "Crazy", "Plug" };
        return cats;
    }
    static juce::File getPresetDir (const juce::String& category)
    {
        return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
               .getChildFile ("FraktalSynth303").getChildFile ("Presets")
               .getChildFile (category);
    }
    static juce::StringArray getPresetsInCategory (const juce::String& category)
    {
        juce::StringArray names;
        auto dir = getPresetDir (category);
        if (dir.exists())
            for (auto& f : dir.findChildFiles (juce::File::findFiles, false, "*.xml"))
                names.add (f.getFileNameWithoutExtension());
        names.sort (true);
        return names;
    }
    static bool savePreset (juce::AudioProcessorValueTreeState& apvts,
                            const juce::String& category, const juce::String& name)
    {
        auto dir = getPresetDir (category);
        dir.createDirectory();
        auto state = apvts.copyState();
        auto xml   = state.createXml();
        if (!xml) return false;
        xml->setAttribute ("presetCategory", category);
        xml->setAttribute ("presetName",     name);
        return xml->writeTo (dir.getChildFile (name + ".xml"));
    }
    static bool loadPreset (juce::AudioProcessorValueTreeState& apvts,
                            const juce::String& category, const juce::String& name)
    {
        auto file = getPresetDir (category).getChildFile (name + ".xml");
        if (!file.existsAsFile()) return false;
        auto xml = juce::XmlDocument::parse (file);
        if (!xml) return false;
        auto tree = juce::ValueTree::fromXml (*xml);
        if (tree.isValid()) { apvts.replaceState (tree); return true; }
        return false;
    }
};

// ═══════════════════════════════════════════════════════════════════
//  PluginProcessor
// ═══════════════════════════════════════════════════════════════════
class FraktalSynth303AudioProcessor : public juce::AudioProcessor
{
public:
    static constexpr int SCOPE_SIZE = 1024;

    FraktalSynth303AudioProcessor();
    ~FraktalSynth303AudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "FraktalSynth303"; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // MIDI-Learn
    void startMidiLearn (const juce::String& paramId);
    bool isMidiLearnActive() const { return midiLearnActive; }
    const std::unordered_map<int,juce::String>& getCCMap() const { return ccMap; }

    // Scope
    void getScopeData (std::array<float, SCOPE_SIZE>& out);

    // Synth-Zugriff für Editor (Sample laden)
    juce::Synthesiser& getSynth() { return synth; }

    juce::AudioProcessorValueTreeState apvts;

private:
    juce::AudioProcessorValueTreeState::ParameterLayout createParameters();
    void applyMidiLearnCC (const juce::MidiBuffer&);

    juce::Synthesiser synth;
    WaveEngine        waveEngine;
    Arpeggiator       arp;

    // Globaler Delay + Reverb (stereo, post-mix)
    static constexpr int DELAY_BUF_SIZE = 131072; // ~3s @ 44100, Potenz von 2
    float globalDelayLine[2][DELAY_BUF_SIZE] = {};
    float globalReverbBuf[2][4]              = {};
    int   globalDelayWrite                   = 0;

    // Scope
    std::array<float, SCOPE_SIZE> scopeBuffer {};
    int                           scopeWritePos = 0;
    juce::CriticalSection         scopeLock;
    juce::AudioBuffer<float>      oscBuffer;

    // MIDI-Learn
    bool              midiLearnActive  = false;
    juce::String      midiLearnParamId;
    std::unordered_map<int, juce::String> ccMap;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FraktalSynth303AudioProcessor)
};
