#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <functional>
#include <memory>
#include <vector>
#include "PluginProcessor.h"
#include "Handschrift.h"

// Vertical 3-position switch (the two algorithm toggles: 3 x 3 = 9 slots)
class ThreeWaySwitch : public juce::Component
{
public:
    std::function<void(int)> onChange;

    void setSkin(const hs::Skin* s) { sk = s; repaint(); }

    void setValue(int v)
    {
        if (v != value) { value = v; repaint(); }
    }

    int getValue() const { return value; }

    void paint(juce::Graphics& g) override
    {
        if (sk == nullptr) return;

        auto b = getLocalBounds().toFloat().reduced(4.0f);
        auto track = b.withSizeKeepingCentre(26.0f, b.getHeight());

        g.setColour(sk->bgBottom);
        g.fillRoundedRectangle(track, 13.0f);
        g.setColour(sk->metal.brighter(0.4f));
        g.drawRoundedRectangle(track, 13.0f, 1.6f);

        const float span = track.getHeight() - 26.0f;
        for (int i = 0; i < 3; ++i)
        {
            const float yy = track.getY() + 13.0f + span * 0.5f * (float) i;
            g.setColour(sk->accent.withAlpha(0.35f));
            g.fillPath(hs::diamond({ track.getCentreX(), yy }, 3.0f, 4.0f));
        }

        const float y = track.getY() + 13.0f + span * 0.5f * (float) value;
        g.setColour(sk->glow.withAlpha(0.5f));
        g.fillEllipse(track.getCentreX() - 15.0f, y - 15.0f, 30.0f, 30.0f);
        g.setColour(sk->accent);
        g.fillEllipse(track.getCentreX() - 10.0f, y - 10.0f, 20.0f, 20.0f);
        g.setColour(sk->accent2);
        g.fillPath(hs::diamond({ track.getCentreX(), y }, 3.5f, 5.0f));
    }

    void mouseDown(const juce::MouseEvent& e) override { pick(e); }
    void mouseDrag(const juce::MouseEvent& e) override { pick(e); }

private:
    void pick(const juce::MouseEvent& e)
    {
        const int v = juce::jlimit(0, 2, (int) (e.position.y / (float) getHeight() * 3.0f));
        if (v != value)
        {
            value = v;
            repaint();
            if (onChange) onChange(v);
        }
    }

    int value = 0;
    const hs::Skin* sk = nullptr;
};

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
    void setAlgoFromSwitches();
    void applySkin();
    void timerCallback() override;

    DroneLabProcessor& proc;
    hs::GrimoireLook look;
    int skinIdx = 0;

    ThreeWaySwitch swA, swB;
    juce::Label algoName;
    juce::TextButton skinBtn;

    Knob seed, scan, morph, fuse;                 // dedicated knobs for the four background parameters
    Knob warp, span, mix, feed;
    Knob cell, time, tune, cutoff;
    Knob reso, attack, release, drive, outGain;
    std::vector<Knob*> allKnobs;

    juce::ComboBox rootBox, ftypeBox;
    juce::Label rootLabel, ftypeLabel;
    juce::ToggleButton droneBtn { "DRONE" };
    std::unique_ptr<ComboAtt> rootAtt, ftypeAtt;
    std::unique_ptr<ButtonAtt> droneAtt;

    int currentSlot = 0;
    float level = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DroneLabEditor)
};
