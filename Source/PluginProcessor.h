#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <memory>
#include <vector>
#include "Algorithms.h"

#ifndef DRONELAB_FX
 #define DRONELAB_FX 0
#endif

class DroneLabProcessor : public juce::AudioProcessor
{
public:
    DroneLabProcessor();
    ~DroneLabProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override
    {
#if DRONELAB_FX
        return "DroneLab FX";
#else
        return "DroneLab";
#endif
    }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void handleMidi(const juce::MidiMessage& m);
    void renderSegment(float* outL, float* outR, const float* inL, const float* inR, int n);

    std::vector<std::unique_ptr<vhx::Algorithm>> algos;
    int currentAlgo = 0;

    juce::dsp::StateVariableTPTFilter<float> filter;
    juce::ADSR adsr;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;
    juce::AudioBuffer<float> inCopy;

    std::vector<int> heldNotes;
    float currentFreq = 55.0f;
    bool vcaGate = false;
    bool adsrOn = false;

    // cached parameter pointers
    std::atomic<float> *pAlgo, *pSeed, *pScan, *pMorph, *pFuse, *pCrossMod, *pDetune, *pRandom,
                       *pCutoff, *pReso, *pFType, *pAttack, *pRelease, *pDrone, *pDrive, *pOutGain, *pPitch;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DroneLabProcessor)
};
