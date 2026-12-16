#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <memory>
#include <vector>
#include "PluginProcessor.h"
#include "Handschrift.h"

// Oberflaeche im CombMutate-Stil (siehe Handschrift.h). Links der Generator, in der Mitte die Algorithmenwahl
// wie beim Vhikk X (zwei Kippschalter, Bank, Randomise), rechts der Processor; darunter Basis, Field, VCA und Pegel.
class DroneLabEditor : public juce::AudioProcessorEditor,
                       private juce::Timer
{
public:
    explicit DroneLabEditor (DroneLabProcessor&);
    ~DroneLabEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAtt  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<SliderAtt> att;
    };

    struct Frame
    {
        juce::Rectangle<int> r;
        const char* title;
        int sec;
    };

    void addKnob (Knob& k, const char* paramId, const char* text, int sec, bool bipolar, const char* tip);
    void place (Knob& k, int x, int y, int w, int h);
    void setAlgoFromSwitches();
    void applyVariant();
    void timerCallback() override;

    DroneLabProcessor& proc;
    hs::GrimoireLook look;
    juce::TooltipWindow tooltipWindow { this, 600 };
    int variantIdx = 0;

    hs::ThreeWay swA, swB;
    juce::Label algoName;
    juce::TextButton variantBtn, randBtn;

    Knob warp, span, morph, fuse, seed, scan;      // Generator
    Knob time, cell, feed, mix, drive, outGain;    // Processor
    Knob tune;                                     // Basis
    Knob cutoff, reso;                             // Field
    Knob attack, release;                          // VCA
    Knob inLvl;                                    // Pegel
    std::vector<Knob*> allKnobs;

    juce::ComboBox rootBox;
    juce::Label rootCaption;
    std::unique_ptr<ComboAtt> rootAtt;
    std::unique_ptr<hs::Segmented> bankSeg, ftypeSeg, vcaSeg, saveSeg, keySeg;

    std::vector<Frame> frames;
    int currentSlotShown = 0;
    float inShown = 0.0f, outShown = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DroneLabEditor)
};
