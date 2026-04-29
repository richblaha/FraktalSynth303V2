#pragma once
#include <JuceHeader.h>
#include <cmath>

// ═══════════════════════════════════════════════════════════════════
//  SampleOscillator  –  OSC 3: Sample-Player
//
//  - Lädt WAV / AIFF / FLAC / MP3 (via JUCE AudioFormatManager)
//  - Mono + Stereo
//  - Pitch-tracking: Sample wird auf die gespielte MIDI-Note gestretcht
//    (Root-Note einstellbar, Default C3 = MIDI 60)
//  - Loop-Modi: Off / Forward / PingPong
//  - Start-/End-Point (0–1 normiert)
//  - Eigener Volume-Knob
//  - On/Off per Parameter
// ═══════════════════════════════════════════════════════════════════

class SampleOscillator
{
public:
    enum class LoopMode { Off=0, Forward=1, PingPong=2 };

    SampleOscillator()
    {
        formatManager.registerBasicFormats(); // WAV, AIFF, FLAC, MP3
    }

    // ── Sample laden (Thread-sicher via CriticalSection) ──────────
    bool loadFile (const juce::File& file)
    {
        auto* reader = formatManager.createReaderFor (file);
        if (!reader) return false;

        juce::AudioBuffer<float> tmp;
        tmp.setSize ((int)reader->numChannels,
                     (int)reader->lengthInSamples);
        reader->read (&tmp, 0, (int)reader->lengthInSamples, 0, true, true);
        delete reader;

        const juce::ScopedLock sl (lock);
        buffer      = std::move (tmp);
        nativeRate  = 44100.0; // wird in prepareToPlay überschrieben
        fileName    = file.getFileName();
        return true;
    }

    void prepareToPlay (double sr)
    {
        sampleRate = sr;
    }

    void setSampleRate (double sr) { sampleRate = sr; }

    // ── noteOn: Playhead setzen ────────────────────────────────────
    void noteOn (int midiNote, float vel)
    {
        const juce::ScopedLock sl (lock);
        if (buffer.getNumSamples() == 0) return;

        midiNoteNumber = midiNote;
        velocity       = vel;
        playhead       = (double)startPoint() * buffer.getNumSamples();
        pingPongFwd    = true;
        active         = true;
    }

    void noteOff() { /* Sample läuft bis Ende oder Loop */ }

    bool isActive() const { return active; }

    // ── Stereo-Sample generieren ───────────────────────────────────
    // gibt L und R zurück (mono → beide gleich)
    void getNextSample (float& outL, float& outR,
                        float volume, float startPt, float endPt,
                        int rootNote, LoopMode loop)
    {
        outL = outR = 0.f;
        const juce::ScopedLock sl (lock);
        if (!active || buffer.getNumSamples() == 0) return;

        int   nSamples  = buffer.getNumSamples();
        int   nChannels = buffer.getNumChannels();
        float startSmp  = startPt * nSamples;
        float endSmp    = juce::jmax (startSmp + 1.f, endPt * nSamples);

        // Pitch-Ratio: MIDI-Note relativ zur Root-Note
        double ratio = std::pow (2.0, (midiNoteNumber - rootNote) / 12.0);
        double inc   = ratio;   // sample-für-sample Schritt (bei gleicher SR)

        // Bounds-Check
        if (playhead >= endSmp || playhead < startSmp)
        {
            switch (loop)
            {
                case LoopMode::Off:
                    active = false; return;
                case LoopMode::Forward:
                    playhead = startSmp; break;
                case LoopMode::PingPong:
                    pingPongFwd = !pingPongFwd;
                    playhead = pingPongFwd ? startSmp : endSmp - 1.0;
                    break;
            }
        }

        // Lineare Interpolation
        int   ia = (int)playhead % nSamples;
        int   ib = (ia + 1) % nSamples;
        float fr = (float)(playhead - std::floor (playhead));

        outL = buffer.getSample (0, ia) * (1.f-fr) + buffer.getSample (0, ib) * fr;
        outR = (nChannels > 1)
             ? buffer.getSample (1, ia) * (1.f-fr) + buffer.getSample (1, ib) * fr
             : outL;

        outL *= volume * velocity;
        outR *= volume * velocity;

        // Playhead vorrücken
        if (pingPongFwd) playhead += inc;
        else             playhead -= inc;
    }

    // ── Info ──────────────────────────────────────────────────────
    juce::String getFileName() const { return fileName; }
    bool         hasFile()     const { return buffer.getNumSamples() > 0; }

private:
    float startPoint() const { return 0.f; }  // wird per Parameter gesteuert

    juce::AudioFormatManager  formatManager;
    juce::AudioBuffer<float>  buffer;
    juce::CriticalSection     lock;
    juce::String              fileName;
    double sampleRate  = 44100.0;
    double nativeRate  = 44100.0;
    double playhead    = 0.0;
    float  velocity    = 1.f;
    int    midiNoteNumber = 60;
    bool   active      = false;
    bool   pingPongFwd = true;
};
