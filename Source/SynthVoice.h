#pragma once
#include <JuceHeader.h>
#include "WaveEngine.h"
#include "LadderFilter.h"
#include "SampleOscillator.h"
#include <cmath>
#include <array>

class SynthVoice : public juce::SynthesiserVoice
{
public:
    SynthVoice (const WaveEngine& we, juce::AudioProcessorValueTreeState& apvts)
        : waveEngine(we), tree(apvts) {}

    bool canPlaySound (juce::SynthesiserSound* s) override
        { return dynamic_cast<juce::SynthesiserSound*>(s)!=nullptr; }

    void setBPM (float b)              { bpm=b; }
    void setUnisonDetune (float cents) { unisonDetuneCents=cents; }
    void setStereoSpread (float pan)   { stereoPan=juce::jlimit(-1.f,1.f,pan); }
    SampleOscillator& getSampleOsc()   { return sampleOsc; }

    void startNote (int midi, float vel, juce::SynthesiserSound*, int) override
    {
        targetFreq = juce::MidiMessage::getMidiNoteInHertz(midi);
        if (currentFreq<=0.0) currentFreq=targetFreq;
        midiNote = midi;

        // Alle Phasen reset
        phase=lfoPhase=lfo2Phase=stutterPhase=flangerPhase=0.0;
        shimmerPhase=morphAutoPhase=phaseDestPhase=0.0;
        osc2Phase=0.0;
        driftPhase1=juce::Random::getSystemRandom().nextFloat()*6.28f;
        driftPhase2=juce::Random::getSystemRandom().nextFloat()*6.28f;

        gran1Phase=gran2Phase=grainPhase=0.f;
        gran1Pos=juce::Random::getSystemRandom().nextFloat();
        gran2Pos=juce::Random::getSystemRandom().nextFloat();
        grainPos=juce::Random::getSystemRandom().nextFloat();
        osc2GranPos=juce::Random::getSystemRandom().nextFloat();
        osc2GranPhase=0.f;
        gran1Env=gran2Env=0.f;

        smoothedGate=pdFeedback=0.f;
        velocity=vel;

        timeFoldBuf.fill(0.f);
        timeFoldPos=0;
        reverbBuf[0]=reverbBuf[1]=reverbBuf[2]=reverbBuf[3]=0.f;
        std::fill(std::begin(delayLine),std::end(delayLine),0.f);
        delayWrite=0;

        ampEnv.noteOn();
        filterEnv.noteOn();
        lfo2Env.noteOn();
        filter.reset();

        // OSC3 Sample
        bool osc3On = *tree.getRawParameterValue("osc3On") > 0.5f;
        if (osc3On && sampleOsc.hasFile())
            sampleOsc.noteOn (midi, vel);
    }

    void stopNote (float, bool tail) override
    {
        ampEnv.noteOff(); filterEnv.noteOff(); lfo2Env.noteOff();
        sampleOsc.noteOff();
        if (!tail) clearCurrentNote();
    }

    void pitchWheelMoved (int v) override
        { pitchBendSemitones=(float)v/8192.f*2.f; }

    void controllerMoved (int cc, int v) override
        { if (cc==1) modWheelValue=(float)v/127.f; }

    void updateADSR (float a,float d,float s,float r)
        { ampEnv.setParameters({a,d,s,r}); }

    void updateLFO2ADSR (float a,float d,float s,float r)
        { lfo2Env.setParameters({a,d,s,r}); }

    void prepareVoice (double sr)
    {
        filter.setSampleRate(sr);
        sampleOsc.setSampleRate(sr);
        ampEnv.setSampleRate(sr);    ampEnv.setParameters({0.08f,0.6f,0.55f,0.9f});
        filterEnv.setSampleRate(sr); filterEnv.setParameters({0.002f,0.3f,0.0f,0.1f});
        lfo2Env.setSampleRate(sr);   lfo2Env.setParameters({0.2f,0.8f,0.8f,0.5f});
        std::fill(std::begin(delayLine),std::end(delayLine),0.f);
        timeFoldBuf.fill(0.f);
        delayWrite=timeFoldPos=0;
        reverbBuf[0]=reverbBuf[1]=reverbBuf[2]=reverbBuf[3]=0.f;
        pdFeedback=0.f;
    }

    void renderNextBlock (juce::AudioBuffer<float>& out, int start, int num) override
    {
        if (!ampEnv.isActive()) return;

        // ── Parameter lesen ───────────────────────────────────────
        int   w1       = (int)*tree.getRawParameterValue("wave");
        float pwm      = *tree.getRawParameterValue("pwm");
        float osc1Vol  = *tree.getRawParameterValue("osc1Vol");
        int   w2       = (int)*tree.getRawParameterValue("wave2");
        float osc2Vol  = *tree.getRawParameterValue("osc2Vol");
        float osc2Det  = *tree.getRawParameterValue("osc2Detune");
        int   osc2Oct  = (int)*tree.getRawParameterValue("osc2Oct") - 2; // -2..+2
        float osc2Pwm  = *tree.getRawParameterValue("osc2Pwm");
        bool  osc2On   = *tree.getRawParameterValue("osc2On") > 0.5f;

        float cutoff   = *tree.getRawParameterValue("cutoff");
        float resonance= *tree.getRawParameterValue("resonance");
        float drive    = *tree.getRawParameterValue("drive");
        float envAmt   = *tree.getRawParameterValue("filterEnvAmt");
        int   ftype    = (int)*tree.getRawParameterValue("filterType");
        float lfoRate  = *tree.getRawParameterValue("lfoRate");
        float lfoDepth = *tree.getRawParameterValue("lfoDepth") + modWheelValue*0.5f;
        float lfo2Rate = *tree.getRawParameterValue("lfo2Rate");
        float lfo2Depth= *tree.getRawParameterValue("lfo2Depth");
        int   lfo2Tgt  = (int)*tree.getRawParameterValue("lfo2Target");
        float chaos    = juce::jlimit (0.0f, 0.8f, static_cast<float>(*tree.getRawParameterValue("chaos")));
        float chaos2   = *tree.getRawParameterValue("chaos2");
        float stutterA = *tree.getRawParameterValue("stutter");
        float morphPos = *tree.getRawParameterValue("morph");
        float morphAuto= *tree.getRawParameterValue("morphAuto");
        float phaseDest= *tree.getRawParameterValue("phaseDest");
        float timeFold = *tree.getRawParameterValue("timeFold");
        float gran1Mix = *tree.getRawParameterValue("gran1");
        float gran2Mix = *tree.getRawParameterValue("gran2");
        float porta    = *tree.getRawParameterValue("portamento");
        float accent   = std::pow (velocity, 1.5f);

        float pbMult  = std::pow(2.f, pitchBendSemitones/12.f);
        float uniMult = std::pow(2.f, unisonDetuneCents/1200.f);

        // OSC2 Frequenz-Faktor
        float osc2OctMult = std::pow(2.f,(float)osc2Oct);
        float osc2DetMult = std::pow(2.f, osc2Det/1200.f);

        double portaCoeff = porta<0.001f ? 1.0
            : juce::jlimit (0.0001, 0.9999, 1.0 - std::exp (-1.0 / (double(porta) * getSampleRate())));

        filter.setType(static_cast<LadderFilter::Type>(ftype));

        float panL = std::cos((stereoPan+1.f)*0.25f*juce::MathConstants<float>::pi);
        float panR = std::sin((stereoPan+1.f)*0.25f*juce::MathConstants<float>::pi);
        bool stereo = out.getNumChannels()>=2;
        const double sr = getSampleRate();

        for (int i=start; i<start+num; ++i)
        {
            // ── Portamento ────────────────────────────────────────
            currentFreq += (targetFreq*pbMult*uniMult - currentFreq)*portaCoeff;

            // ── LFO 2 ─────────────────────────────────────────────
            lfo2Phase += lfo2Rate/sr;
            if (lfo2Phase>=1.0) lfo2Phase-=1.0;
            float lfo2Val = (float)std::sin(lfo2Phase*juce::MathConstants<double>::twoPi)
                            * lfo2Depth * lfo2Env.getNextSample();

            // ── Morph Auto ────────────────────────────────────────
            if (morphAuto>0.001f) {
                morphAutoPhase += (0.05+morphAuto*0.4)/sr;
                if (morphAutoPhase>=1.0) morphAutoPhase-=1.0;
                float am=(float)std::sin(morphAutoPhase*juce::MathConstants<double>::twoPi);
                morphPos=juce::jlimit(0.f,5.f,morphPos+am*morphAuto*2.5f);
            }
            if (lfo2Tgt==3) morphPos=juce::jlimit(0.f,5.f,morphPos+lfo2Val*2.5f);

            // ── Shimmer / Chaos ───────────────────────────────────
            shimmerPhase += (currentFreq*1.0059)/sr;
            if (shimmerPhase>=1.0) shimmerPhase-=1.0;
            float shimSin=(float)std::sin(shimmerPhase*juce::MathConstants<double>::twoPi);
            float chaosPitch=1.f+chaos*0.02f*shimSin;
            double chaosDrift=std::sin(shimmerPhase*6.28*0.23)*std::sin(shimmerPhase*6.28*1.37);
            float pitchMod=(lfo2Tgt==0)?1.f+lfo2Val*0.05f:1.f;

            // ── Phase Destruction ─────────────────────────────────
            double phaseInc=(currentFreq*chaosPitch*pitchMod*(1.0+chaos*0.01*chaosDrift))/sr;
            double phaseIncMod=phaseInc;
            if (phaseDest>0.01f) {
                phaseDestPhase+=(currentFreq*0.007*(1.0+phaseDest*3.0))/sr;
                if (phaseDestPhase>=1.0) phaseDestPhase-=1.0;
                double pdMod=std::sin(phaseDestPhase*6.28318*2.3)*std::cos(phaseDestPhase*6.28318*3.7);
                double pdFB2=juce::jlimit(-0.3,0.3,(double)pdFeedback*phaseDest*0.5);
                phaseIncMod=phaseInc*(1.0+phaseDest*pdMod*0.4)+pdFB2*phaseInc;
            }
            phase+=phaseIncMod;
            if (phase>=1.0) phase-=1.0;
            if (phase<0.0)  phase+=1.0;

            // ── OSC2 Phase ────────────────────────────────────────
            double osc2Freq = currentFreq * osc2OctMult * osc2DetMult;
            osc2Phase += osc2Freq/sr;
            if (osc2Phase>=1.0) osc2Phase-=1.0;
            if (osc2Phase<0.0)  osc2Phase+=1.0;

            // ── Drift-Phasen langsam verschieben (weicher Klang) ──
            driftPhase1 += 0.0003f;
            driftPhase2 += 0.0007f;

            // ── PWM Mod ───────────────────────────────────────────
            float pwmMod  = (lfo2Tgt==2)?juce::jlimit(0.05f,0.95f,pwm+lfo2Val*0.4f):pwm;

            // ── OSC 1 ─────────────────────────────────────────────
            float osc1 = computeOsc(w1, phase, phaseInc, pwmMod, driftPhase1, driftPhase2,
                                    chaos, grainPhase, grainPos, sr);

            // Morph auf OSC1 anwenden
            if (morphPos>0.05f || morphAuto>0.001f) {
                float mOsc=waveEngine.getMorphSample(phase,morphPos);
                float mMix=juce::jlimit(0.f,1.f,morphAuto*0.5f+(morphPos>0.1f?0.35f:0.f));
                osc1=osc1*(1.f-mMix)+mOsc*mMix;
            }
            pdFeedback=osc1*0.3f;

            // ── OSC 2 ─────────────────────────────────────────────
            float osc2=0.f;
            if (osc2On && osc2Vol>0.001f) {
                osc2=computeOsc(w2, osc2Phase, osc2Freq/sr, osc2Pwm, driftPhase1+1.5f,
                                driftPhase2+2.3f, chaos, osc2GranPhase, osc2GranPos, sr);
            }

            // ── Granular Mix (extra Layer) ────────────────────────
            float granOut=0.f;
            if (gran1Mix>0.001f) {
                float g1r=6.f+chaos*10.f;
                gran1Phase+=g1r/(float)sr;
                if (gran1Phase>=1.f){
                    gran1Phase-=1.f;
                    gran1Pos=std::fmod(gran1Pos+0.07f+juce::Random::getSystemRandom().nextFloat()*0.15f,1.f);
                }
                // pow(0.5f) statt pow(0.5f) — linearer Envelope → lauter
                float ge1=0.5f-0.5f*std::cos(gran1Phase*juce::MathConstants<float>::twoPi);
                float lp1=gran1Pos+gran1Phase*0.04f; lp1-=std::floor(lp1);
                granOut+=waveEngine.getSample(WaveEngine::WaveType::Granular,lp1)*ge1*gran1Mix*2.5f;
            }
            if (gran2Mix>0.001f) {
                float g2r=18.f+chaos*30.f;
                gran2Phase+=g2r/(float)sr;
                if (gran2Phase>=1.f){
                    gran2Phase-=1.f;
                    gran2Pos=std::fmod(gran2Pos+0.03f+juce::Random::getSystemRandom().nextFloat()*0.25f,1.f);
                }
                // pow(1.f) statt pow(2.f) — weniger Envelope-Squeezing
                float ge2=0.5f-0.5f*std::cos(gran2Phase*juce::MathConstants<float>::twoPi);
                float lp2=gran2Pos+gran2Phase*0.08f; lp2-=std::floor(lp2);
                granOut+=waveEngine.getSample(WaveEngine::WaveType::FMFeedback,lp2)*ge2*gran2Mix*2.5f;
            }

            // ── OSC 3: Sample ─────────────────────────────────────
            float smp3L=0.f, smp3R=0.f;
            bool  osc3On  = *tree.getRawParameterValue("osc3On")  > 0.5f;
            float osc3Vol = *tree.getRawParameterValue("osc3Vol");
            if (osc3On && osc3Vol>0.001f && sampleOsc.hasFile() && sampleOsc.isActive())
            {
                float smpStart = *tree.getRawParameterValue("smpStart");
                float smpEnd   = *tree.getRawParameterValue("smpEnd");
                int   smpRoot  = (int)*tree.getRawParameterValue("smpRoot");
                int   smpLoop  = (int)*tree.getRawParameterValue("smpLoop");
                sampleOsc.getNextSample (smp3L, smp3R, osc3Vol,
                    smpStart, smpEnd, smpRoot,
                    static_cast<SampleOscillator::LoopMode>(smpLoop));
            }

            // ── Mix ───────────────────────────────────────────────
            float sig = osc1*osc1Vol + osc2*osc2Vol + granOut
                      + (smp3L + smp3R) * 0.5f;

            // ── LFO 1 ─────────────────────────────────────────────
            lfoPhase+=lfoRate/sr;
            if (lfoPhase>=1.0) lfoPhase-=1.0;
            float lfo=(float)std::sin(lfoPhase*juce::MathConstants<double>::twoPi);

            // ── Filter ────────────────────────────────────────────
            float fEnv=filterEnv.getNextSample();
            float lfo2Cut=(lfo2Tgt==1)?lfo2Val*4000.f:0.f;
            float fc=juce::jlimit(30.f,17000.f,
                cutoff+fEnv*envAmt*(6000.f+accent*4000.f)+lfo*lfoDepth*3000.f+lfo2Cut);
            filter.setParameters(fc,resonance);
            sig=filter.process(sig);

            // ── Drive ─────────────────────────────────────────────
            if (drive>0.01f)
                sig=std::tanh(sig*(1.f+drive*4.f))/(1.f+drive*0.5f);

            // ── Fraktale Verzerrung ───────────────────────────────
            if (chaos2>0.01f) {
                float x=sig;
                for (int k=0;k<2;++k) x=std::sin(x*(2.f+chaos2*8.f));
                sig=sig*(1.f-chaos2*0.7f)+x*chaos2*0.7f;
            }
            sig=std::tanh(sig*(1.f+resonance*1.5f));

            // ── Time Folding ──────────────────────────────────────
            timeFoldBuf[timeFoldPos%TIME_FOLD_SIZE]=sig;
            if (timeFold>0.01f) {
                float tfp=(float)(timeFoldPos%TIME_FOLD_SIZE)/(float)TIME_FOLD_SIZE;
                float fp=tfp+timeFold*0.3f*std::sin(tfp*juce::MathConstants<float>::twoPi*2.f);
                fp-=std::floor(fp);
                int rp=(int)(fp*TIME_FOLD_SIZE)%TIME_FOLD_SIZE;
                int rv=(TIME_FOLD_SIZE-rp-1)%TIME_FOLD_SIZE;
                float tfm=timeFold*0.5f;
                sig=sig*(1.f-tfm)+timeFoldBuf[rp]*(tfm*0.6f)+timeFoldBuf[rv]*(tfm*0.4f);
                sig=std::tanh(sig*1.2f)/1.2f;
            }
            ++timeFoldPos; if (timeFoldPos>=TIME_FOLD_SIZE*16) timeFoldPos=0;

            // ── Amp ADSR ──────────────────────────────────────────
            sig*=ampEnv.getNextSample()*(0.3f+accent*0.5f);

            // ── Chaos Flanger ─────────────────────────────────────
            if (chaos>0.01f) {
                flangerPhase+=0.25/sr; if (flangerPhase>=1.0) flangerPhase-=1.0;
                float fm=(float)std::sin(flangerPhase*juce::MathConstants<double>::twoPi);
                int dIdx=(delayWrite+300+(int)(fm*180.f))&(DELAY_SIZE-1);
                sig+=delayLine[dIdx]*chaos*0.7f;
                sig+=chaos*0.10f*std::tanh(sig*shimSin*1.5f);
                sig=std::tanh(sig);
            }

            // ── Stutter ───────────────────────────────────────────
            if (stutterA>0.01f) {
                int div=(int)*tree.getRawParameterValue("stutterDiv");
                float bt=60.f/bpm, division=0.25f;
                switch(div){
                    case 0:division=1.f;break; case 1:division=0.5f;break;
                    case 2:division=0.25f;break; case 3:division=0.125f;break;
                    case 4:division=0.0625f;break; case 5:division=0.03125f;break;
                    case 6:division=1.f*(2.f/3.f);break; case 7:division=0.5f*(2.f/3.f);break;
                    case 8:division=0.25f*(2.f/3.f);break;
                    case 9:division=1.f*(4.f/5.f);break; case 10:division=0.5f*(4.f/5.f);break;
                    case 11:division=1.f*(4.f/7.f);break; case 12:division=0.5f*(4.f/7.f);break;
                }
                float shz=1.f/(bt*division);
                stutterPhase+=shz/sr; if (stutterPhase>=1.0) stutterPhase-=1.0;
                float gate=(stutterPhase<(0.5f-stutterA*0.38f))?1.f:0.f;
                gate*=(0.7f+0.3f*(float)std::sin(stutterPhase*50.0));
                smoothedGate+=(gate-smoothedGate)*0.002f;
                sig*=smoothedGate;
            }

            sig=juce::jlimit(-1.f,1.f,sig);
            if (stereo) {
                out.addSample(0,i,sig*panL);
                out.addSample(1,i,sig*panR);
            } else {
                out.addSample(0,i,sig);
            }
        }
        if (!ampEnv.isActive()) clearCurrentNote();
    }

private:
    // ── OSC-Berechnung ausgelagert ────────────────────────────────
    float computeOsc (int waveIdx, double ph, double phInc, float pw,
                      float dp1, float dp2, float chaos,
                      float& gPhase, float& gPos, double sr)
    {
        auto wtype = static_cast<WaveEngine::WaveType>(juce::jlimit(0,5,waveIdx));

        if (waveIdx==3) return WaveEngine::sawPolyBLEP(ph,phInc);
        if (waveIdx==4) return WaveEngine::squarePWM(ph,phInc,pw);
        if (waveIdx==5) return WaveEngine::driftSample(ph,dp1,dp2);

        if (waveIdx==2) {
            // Granular: 10Hz Grain-Rate, lineares Envelope, laut
            gPhase += (float)(10.0 / sr);
            if (gPhase >= 1.f) {
                gPhase -= 1.f;
                gPos = std::fmod (gPos + 0.05f
                    + juce::Random::getSystemRandom().nextFloat() * 0.12f, 1.f);
            }
            float ge = 0.5f - 0.5f * std::cos (gPhase * juce::MathConstants<float>::twoPi);
            float lp = gPos + gPhase * 0.03f * (1.f + chaos * 0.5f);
            lp -= std::floor (lp);
            return waveEngine.getSample (WaveEngine::WaveType::Granular, lp) * ge * 3.0f;
        }

        // Lorenz (0) und FM (1): direkt aus Wavetable
        return waveEngine.getSample(wtype,ph);
    }

    // ── Member ────────────────────────────────────────────────────
    const WaveEngine&                   waveEngine;
    juce::AudioProcessorValueTreeState& tree;

    double currentFreq=0.0, targetFreq=440.0;
    double phase=0.0, osc2Phase=0.0;
    double lfoPhase=0.0, lfo2Phase=0.0, stutterPhase=0.0;
    double flangerPhase=0.0, shimmerPhase=0.0;
    double morphAutoPhase=0.0, phaseDestPhase=0.0;
    float  driftPhase1=0.f, driftPhase2=0.f;

    float velocity=1.f, smoothedGate=0.f, pdFeedback=0.f;
    float bpm=120.f, pitchBendSemitones=0.f, modWheelValue=0.f;
    int   midiNote=60;
    float unisonDetuneCents=0.f, stereoPan=0.f;

    // Granular
    float grainPhase=0.f, grainPos=0.f;
    float gran1Phase=0.f, gran1Pos=0.f, gran1Env=0.f;
    float gran2Phase=0.f, gran2Pos=0.f, gran2Env=0.f;
    float osc2GranPhase=0.f, osc2GranPos=0.f;

    juce::ADSR ampEnv, filterEnv, lfo2Env;
    LadderFilter    filter;
    SampleOscillator sampleOsc;

    static constexpr int DELAY_SIZE     = 88200;
    static constexpr int TIME_FOLD_SIZE = 512;
    float delayLine[DELAY_SIZE]={};
    int   delayWrite=0;
    std::array<float,TIME_FOLD_SIZE> timeFoldBuf{};
    int   timeFoldPos=0;
    float reverbBuf[4]={};
};
