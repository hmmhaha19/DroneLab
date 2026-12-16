#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <memory>
#include <vector>
#include "Algorithms.h"

#ifndef DRONELAB_FX
 #define DRONELAB_FX 0
#endif

class DroneLabProcessor : public juce::AudioProcessor,
                          private juce::AsyncUpdater,
                          private juce::AudioProcessorValueTreeState::Listener
{
public:
    DroneLabProcessor();
    ~DroneLabProcessor() override;

    // 4 Baenke x 9 Algorithmen (zwei Kippschalter mit je drei Stellungen), wie beim Vhikk X
    static constexpr int numBanks = 4, slotsPerBank = 9, numAlgos = numBanks * slotsPerBank;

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
    double getTailLengthSeconds() const override { return 5.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float> outLevel { 0.0f };
    std::atomic<float> inLevel { 0.0f };

    int currentBank() const;                 // 0..3
    int currentSlot() const;                 // 0..8 (Stellung der beiden Kippschalter)
    int currentAlgoIndex() const;            // 0..35
    juce::String algoDisplayName (int bank, int slot) const;
    void randomiseSeedScan();                // wuerfelt Seed und Scan neu (Hauptthread)

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void handleMidi(const juce::MidiMessage& m);
    float rootFreq() const;
    void renderSegment(float* outL, float* outR, const float* inL, const float* inR, int n);

    std::vector<std::unique_ptr<vhx::Algorithm>> algos;
    int currentAlgo = 0;

    vhx::DelayProcessor delay;
    juce::dsp::StateVariableTPTFilter<float> filter;
    juce::ADSR adsr;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;
    juce::AudioBuffer<float> inCopy;

    std::vector<int> heldNotes;
    float currentFreq = 55.0f;
    bool vcaGate = false;
    bool adsrOn = false;
    double sampleRateD = 44100.0;
    float vcaEnv = 0.0f;
    float lastInGain = 1.0f;

    // Speicherung pro Algorithmus: Seed und Scan immer, Basis und Time wahlweise (Parameter "savebt")
    struct Slot { float seed = 0.5f, scan = 0.5f, basis = 0.0f, time = 0.45f; bool valid = false; };
    std::array<Slot, numAlgos> store;
    int activeStore = 0;
    juce::CriticalSection storeLock;

    void parameterChanged (const juce::String& parameterID, float newValue) override;
    void handleAsyncUpdate() override;
    void captureActive();
    void setParamValue (const char* id, float realValue);

    std::atomic<float> *pAlgo, *pSeed, *pScan, *pMorph, *pFuse, *pWarp, *pSpan, *pMix, *pFeed, *pCell, *pTime,
                       *pCutoff, *pReso, *pFType, *pAttack, *pRelease, *pVca, *pBank, *pInLvl, *pSaveBT, *pKeyRange, *pDrive, *pOutGain, *pTune, *pRoot;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DroneLabProcessor)
};
