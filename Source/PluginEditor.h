#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <memory>
#include <vector>
#include "PluginProcessor.h"
#include "Handschrift.h"

class DroneLabEditor : public juce::AudioProcessorEditor,
                       private juce::Timer
{
public:
    explicit DroneLabEditor(DroneLabProcessor&);
    ~DroneLabEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAtt  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;

    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<SliderAtt> att;
    };

    void addKnob(Knob& k, const char* paramId, const char* text, bool bipolar = false);
    void place(Knob& k, int x, int y, int w, int h);
    void applySkin();
    void timerCallback() override;

    DroneLabProcessor& proc;
    hs::GrimoireLook look;
    int skinIdx = 0;

    juce::ComboBox algoBox;
    juce::Label algoLabel;
    juce::TextButton skinBtn;

    Knob seed, scan, morph, fuse;
    Knob warp, span, mix, feed;
    Knob cell, time, tune, cutoff;
    Knob reso, attack, release, drive, outGain;
    std::vector<Knob*> allKnobs;

    juce::ComboBox rootBox, ftypeBox;
    juce::Label rootLabel, ftypeLabel;
    juce::ToggleButton droneBtn { "DRONE" };
    std::unique_ptr<ComboAtt> algoAtt, rootAtt, ftypeAtt;
    std::unique_ptr<ButtonAtt> droneAtt;

    juce::Rectangle<int> algorithmPanel, voicePanel, spacePanel, fieldPanel, outputPanel;
    int currentSlot = 0;
    float level = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DroneLabEditor)
};
