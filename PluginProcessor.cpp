#include "PluginProcessor.h"
#include "PluginEditor.h"

// ═══════════════════════════════════════════════════════════════════
//  Konstruktor & Destruktor
// ═══════════════════════════════════════════════════════════════════

FraktalSynth303AudioProcessor::FraktalSynth303AudioProcessor()
#ifndef JucePlugin_PreferredChannelConfigurations
     : AudioProcessor (BusesProperties()
                     #if ! JucePlugin_IsMidiEffect
                      #if ! JucePlugin_IsSynth
                       .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                      #endif
                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                     #endif
                       ),
#endif
       apvts (*this, nullptr, juce::Identifier ("Parameters"), createParameters()) // Hier Identifier nutzen
{
    // ... restlicher Code
    // Erst Parameter erstellen (oben via Initialisierungsliste),
    // dann Stimmen hinzufügen, die die Parameter brauchen!
    for (int i = 0; i < 16; ++i)
        synth.addVoice (new SynthVoice (waveEngine, apvts));

    synth.addSound (new SynthSound());
    
    oscBuffer.setSize (1, 512);
}

FraktalSynth303AudioProcessor::~FraktalSynth303AudioProcessor() {}

// ═══════════════════════════════════════════════════════════════════
//  Audio Processing
// ═══════════════════════════════════════════════════════════════════

void FraktalSynth303AudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    synth.setCurrentPlaybackSampleRate (sampleRate);
    arp.setSampleRate (sampleRate);
    
    for (int i = 0; i < synth.getNumVoices(); ++i)
    {
        if (auto* v = dynamic_cast<SynthVoice*>(synth.getVoice(i)))
            v->prepareVoice (sampleRate);
    }
}

void FraktalSynth303AudioProcessor::releaseResources() {}



   

// ═══════════════════════════════════════════════════════════════════
//  Helper & Parameters
// ═══════════════════════════════════════════════════════════════════

void FraktalSynth303AudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    // MIDI Learn
    applyMidiLearnCC (midiMessages);

    // BPM holen
    float bpm = 120.0f;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (pos->getBpm().hasValue())
                bpm = (float)*pos->getBpm();

    arp.setBPM (bpm);

    // Arp Settings
    arp.setEnabled (apvts.getRawParameterValue ("arpOn")->load() > 0.5f);
    arp.setMode ((int)apvts.getRawParameterValue ("arpMode")->load());
    arp.setDivision ((int)apvts.getRawParameterValue ("arpDiv")->load());
    arp.setOctaves ((int)apvts.getRawParameterValue ("arpOctaves")->load());

    // Arp anwenden
    arp.process (midiMessages, buffer.getNumSamples());

    // Synth rendern
    synth.renderNextBlock (buffer, midiMessages, 0, buffer.getNumSamples());

    // Output Gain
    buffer.applyGain (*apvts.getRawParameterValue("volume"));
}

void FraktalSynth303AudioProcessor::startMidiLearn (const juce::String& paramId)
{
    midiLearnParamId = paramId;
    midiLearnActive = true;
}

void FraktalSynth303AudioProcessor::getScopeData (std::array<float, SCOPE_SIZE>& out)
{
    const juce::ScopedLock sl (scopeLock);
    int wp = scopeWritePos % SCOPE_SIZE;
    for (int i = 0; i < SCOPE_SIZE; ++i)
        out[i] = scopeBuffer[(wp + i) % SCOPE_SIZE];
}

// ... getStateInformation & setStateInformation bleiben wie sie waren ...

juce::AudioProcessorValueTreeState::ParameterLayout FraktalSynth303AudioProcessor::createParameters()
{
    using F = juce::AudioParameterFloat;
    using C = juce::AudioParameterChoice;
    using B = juce::AudioParameterBool;
    
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    // OSC 1
    params.push_back (std::make_unique<C> ("wave", "OSC1 Wave", juce::StringArray {"Lorenz","FM","Granular","Saw","Square","Drift"}, 0));
    params.push_back (std::make_unique<F> ("osc1Vol", "OSC1 Vol", 0.0f, 1.0f, 0.8f));
    params.push_back (std::make_unique<F> ("chaos", "Chaos 1", 0.0f, 1.0f, 0.0f));

    // OSC 2
    params.push_back (std::make_unique<B> ("osc2On", "OSC2 On", false));
    params.push_back (std::make_unique<C> ("wave2", "OSC2 Wave", juce::StringArray {"Lorenz","FM","Granular","Saw","Square","Drift"}, 2));
    params.push_back (std::make_unique<F> ("osc2Vol", "OSC2 Vol", 0.0f, 1.0f, 0.5f));
    params.push_back (std::make_unique<F> ("osc2Detune", "OSC2 Detune", -50.0f, 50.0f, 0.0f));
    params.push_back (std::make_unique<F> ("osc2Oct", "OSC2 Octave", 0.0f, 4.0f, 2.0f));
    params.push_back (std::make_unique<F> ("chaos2", "Chaos 2", 0.0f, 1.0f, 0.0f));

    // OSC 3 (Sample)
    params.push_back (std::make_unique<B> ("osc3On", "OSC3 On", false));
    params.push_back (std::make_unique<F> ("osc3Vol", "OSC3 Vol", 0.0f, 1.0f, 0.5f));
    params.push_back (std::make_unique<F> ("smpStart", "Sample Start", 0.0f, 1.0f, 0.0f));
    params.push_back (std::make_unique<F> ("smpEnd", "Sample End", 0.0f, 1.0f, 1.0f));
    params.push_back (std::make_unique<F> ("smpRoot", "Sample Root", 0.0f, 127.0f, 60.0f));
    params.push_back (std::make_unique<C> ("smpLoop", "Sample Loop", juce::StringArray{"Off","Forward","PingPong"}, 0));

    // Filter
    params.push_back (std::make_unique<F> ("cutoff", "Cutoff", 20.0f, 20000.0f, 1000.0f));
    params.push_back (std::make_unique<F> ("resonance", "Resonance", 0.0f, 1.0f, 0.1f));
    params.push_back (std::make_unique<F> ("filterEnvAmt", "Filter Env", -1.0f, 1.0f, 0.0f));
    params.push_back (std::make_unique<F> ("drive", "Drive", 0.0f, 1.0f, 0.0f));

    // ADSR (Amplitude)
    params.push_back (std::make_unique<F> ("attack", "Attack", 0.001f, 5.0f, 0.01f));
    params.push_back (std::make_unique<F> ("decay", "Decay", 0.01f, 5.0f, 0.1f));
    params.push_back (std::make_unique<F> ("sustain", "Sustain", 0.0f, 1.0f, 0.7f));
    params.push_back (std::make_unique<F> ("release", "Release", 0.01f, 5.0f, 0.2f));

    // LFO / FX
    params.push_back (std::make_unique<F> ("lfoRate", "LFO Rate", 0.1f, 20.0f, 1.0f));
    params.push_back (std::make_unique<F> ("lfoDepth", "LFO Depth", 0.0f, 1.0f, 0.0f));
    params.push_back (std::make_unique<F> ("stutter", "Stutter", 0.0f, 1.0f, 0.0f));
    params.push_back (std::make_unique<F> ("stutterDiv", "Stutter Div", 0.0f, 6.0f, 2.0f));
    params.push_back (std::make_unique<F> ("timeFold", "Time Fold", 0.0f, 1.0f, 0.0f));

    // Delay
    params.push_back (std::make_unique<F> ("delayMix", "Delay Mix", 0.0f, 1.0f, 0.0f));
    params.push_back (std::make_unique<F> ("delayTime", "Delay Time", 0.01f, 2.0f, 0.3f));
    params.push_back (std::make_unique<F> ("delayFeedback", "Delay FB", 0.0f, 0.95f, 0.3f));

    // Arpeggiator
    params.push_back (std::make_unique<B> ("arpEnable", "Arp Enable", false));
    params.push_back (std::make_unique<C> ("arpMode", "Arp Mode", juce::StringArray{"Up","Down","UpDown","Random"}, 0));
    params.push_back (std::make_unique<C> ("arpDiv", "Arp Div", juce::StringArray{"1/4","1/8","1/16","1/32"}, 1));
    params.push_back (std::make_unique<F> ("arpOct", "Arp Octave", 1.0f, 4.0f, 1.0f));

    return { params.begin(), params.end() };
}

// ... getStateInformation & setStateInformation ...

juce::AudioProcessorEditor* FraktalSynth303AudioProcessor::createEditor()
{
    return new FraktalSynth303AudioProcessorEditor (*this);
}

// ═══════════════════════════════════════════════════════════════════
//  Factory
// ═══════════════════════════════════════════════════════════════════
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new FraktalSynth303AudioProcessor();
}
// ═══════════════════════════════════════════════════════════════════
//  MIDI Learn
// ═══════════════════════════════════════════════════════════════════

void FraktalSynth303AudioProcessor::applyMidiLearnCC (const juce::MidiBuffer& midi)
{
    for (const auto meta : midi)
    {
        auto msg = meta.getMessage();
        if (!msg.isController()) continue;

        int cc = msg.getControllerNumber();

        if (midiLearnActive && midiLearnParamId.isNotEmpty())
        {
            ccMap[cc] = midiLearnParamId;
            midiLearnActive  = false;
            midiLearnParamId = {};
        }

        if (ccMap.count(cc))
            if (auto* p = apvts.getParameter(ccMap[cc]))
                p->setValueNotifyingHost((float)msg.getControllerValue() / 127.f);
    }
}

// ═══════════════════════════════════════════════════════════════════
//  State Saving
// ═══════════════════════════════════════════════════════════════════

void FraktalSynth303AudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    auto xml = state.createXml();
    copyXmlToBinary (*xml, destData);
}

void FraktalSynth303AudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml && xml->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
}
