#include "PluginEditor.h"

DroneLabEditor::DroneLabEditor(DroneLabProcessor& p)
    : juce::AudioProcessorEditor(&p), proc(p)
{
    setSize(700, 690);
    setLookAndFeel(&look);

    skinIdx = juce::jlimit(0, 2, (int) proc.apvts.state.getProperty("skin", 0));

    // --- algorithm selection: two 3-way switches = 9 slots
    addAndMakeVisible(swA);
    addAndMakeVisible(swB);
    swA.onChange = [this](int) { setAlgoFromSwitches(); };
    swB.onChange = [this](int) { setAlgoFromSwitches(); };

    algoName.setJustificationType(juce::Justification::centred);
    algoName.setFont(hs::serif(22.0f, true));
    addAndMakeVisible(algoName);

    // --- variant button (Fee / Elfe / Daemon)
    skinBtn.onClick = [this]
    {
        skinIdx = (skinIdx + 1) % 3;
        proc.apvts.state.setProperty("skin", skinIdx, nullptr);
        applySkin();
    };
    addAndMakeVisible(skinBtn);

    // --- knobs, laid out like the Vhikk X panel (bipolar ones are marked)
    addKnob(warp,  "warp",  "WARP",  true);
    addKnob(span,  "span",  "SPAN",  true);
    addKnob(mix,   "mix",   "MIX");
    addKnob(feed,  "feed",  "FEED",  true);

    addKnob(morph, "morph", "MORPH");
    addKnob(seed,  "seed",  "SEED");
    addKnob(scan,  "scan",  "SCAN");
    addKnob(drive, "drive", "DRIVE");

    addKnob(fuse,   "fuse",   "FUSE", true);
    addKnob(tune,   "tune",   "BASIS");
    addKnob(cutoff, "cutoff", "FIELD");
    addKnob(time,   "time",   "TIME");
    addKnob(cell,   "cell",   "CELL", true);

    addKnob(reso,    "reso",    "RESO");
    addKnob(attack,  "attack",  "ATTACK");
    addKnob(release, "release", "RELEASE");
    addKnob(outGain, "outgain", "OUTPUT");

    // --- root note, filter type, drone
    if (auto* rp = dynamic_cast<juce::AudioParameterChoice*>(proc.apvts.getParameter("root")))
        rootBox.addItemList(rp->choices, 1);
    if (auto* fp = dynamic_cast<juce::AudioParameterChoice*>(proc.apvts.getParameter("ftype")))
        ftypeBox.addItemList(fp->choices, 1);

    addAndMakeVisible(rootBox);
    addAndMakeVisible(ftypeBox);
    addAndMakeVisible(droneBtn);

    for (auto* l : { &rootLabel, &ftypeLabel })
    {
        l->setFont(hs::serif(13.0f, true));
        l->setJustificationType(juce::Justification::centredRight);
        addAndMakeVisible(l);
    }
    rootLabel.setText("ROOT", juce::dontSendNotification);
    ftypeLabel.setText("FILTER", juce::dontSendNotification);

    rootAtt  = std::make_unique<ComboAtt>(proc.apvts, "root", rootBox);
    ftypeAtt = std::make_unique<ComboAtt>(proc.apvts, "ftype", ftypeBox);
    droneAtt = std::make_unique<ButtonAtt>(proc.apvts, "drone", droneBtn);

    applySkin();
    startTimerHz(30);
    timerCallback();
}

DroneLabEditor::~DroneLabEditor()
{
    setLookAndFeel(nullptr);
}

void DroneLabEditor::addKnob(Knob& k, const char* paramId, const char* text, bool bipolar)
{
    k.slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    k.slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 74, 16);
    k.slider.getProperties().set("bipolar", bipolar);

    k.label.setText(text, juce::dontSendNotification);
    k.label.setJustificationType(juce::Justification::centred);
    k.label.setFont(hs::serif(13.0f, true));

    addAndMakeVisible(k.slider);
    addAndMakeVisible(k.label);

    k.att = std::make_unique<SliderAtt>(proc.apvts, paramId, k.slider);
    allKnobs.push_back(&k);
}

void DroneLabEditor::applySkin()
{
    const auto& sk = hs::skin(skinIdx);
    look.setSkin(&sk);

    swA.setSkin(&sk);
    swB.setSkin(&sk);

    skinBtn.setButtonText(juce::String::fromUTF8(sk.name));
    algoName.setColour(juce::Label::textColourId, sk.accent);

    for (auto* k : allKnobs)
        k->label.setColour(juce::Label::textColourId, sk.dim);

    rootLabel.setColour(juce::Label::textColourId, sk.dim);
    ftypeLabel.setColour(juce::Label::textColourId, sk.dim);

    droneBtn.setColour(juce::ToggleButton::textColourId, sk.text);

    sendLookAndFeelChange();
    repaint();
}

void DroneLabEditor::place(Knob& k, int x, int y, int w, int h)
{
    k.label.setBounds(x, y, w, 18);
    k.slider.setBounds(x, y + 18, w, h - 18);
}

void DroneLabEditor::resized()
{
    skinBtn.setBounds(566, 14, 112, 26);

    // top row: WARP SPAN | switches | MIX FEED
    place(warp, 28, 62, 100, 115);
    place(span, 132, 62, 100, 115);
    place(mix, 468, 62, 100, 115);
    place(feed, 572, 62, 100, 115);

    swA.setBounds(262, 66, 64, 100);
    swB.setBounds(374, 66, 64, 100);
    algoName.setBounds(215, 172, 270, 28);

    // second row: MORPH | SEED  SCAN | DRIVE
    place(morph, 28, 225, 140, 150);
    place(seed, 190, 225, 130, 150);
    place(scan, 380, 225, 130, 150);
    place(drive, 532, 225, 140, 150);

    // third row: FUSE BASIS FIELD TIME CELL
    place(fuse, 28, 385, 110, 145);
    place(tune, 148, 385, 120, 145);
    place(cutoff, 285, 385, 130, 145);
    place(time, 432, 385, 120, 145);
    place(cell, 562, 385, 110, 145);

    // fourth row
    place(reso, 28, 540, 100, 105);
    place(attack, 132, 540, 100, 105);
    place(release, 236, 540, 100, 105);
    place(outGain, 340, 540, 100, 105);

    rootLabel.setBounds(470, 548, 60, 24);
    rootBox.setBounds(535, 548, 80, 26);
    ftypeLabel.setBounds(470, 584, 60, 24);
    ftypeBox.setBounds(535, 584, 120, 26);
    droneBtn.setBounds(500, 620, 120, 26);
}

void DroneLabEditor::setAlgoFromSwitches()
{
    if (auto* p = proc.apvts.getParameter("algo"))
    {
        const int idx = swA.getValue() * 3 + swB.getValue();
        p->beginChangeGesture();
        p->setValueNotifyingHost(p->convertTo0to1((float) idx));
        p->endChangeGesture();
    }
}

void DroneLabEditor::timerCallback()
{
    const int idx = juce::jlimit(0, 8, juce::roundToInt(proc.apvts.getRawParameterValue("algo")->load()));
    currentSlot = idx;
    swA.setValue(idx / 3);
    swB.setValue(idx % 3);

    if (auto* p = proc.apvts.getParameter("algo"))
        algoName.setText(p->getCurrentValueAsText(), juce::dontSendNotification);

    level = juce::jmax(proc.outLevel.load(), level * 0.85f);
    repaint(40, 658, 620, 14);
    repaint(215, 200, 270, 20);
}

void DroneLabEditor::paint(juce::Graphics& g)
{
    const auto& sk = hs::skin(skinIdx);
    const auto full = getLocalBounds().toFloat();

    hs::drawBackground(g, full, sk);
    hs::drawMotif(g, { 0.0f, 10.0f, (float) getWidth(), 52.0f }, sk);
    hs::drawFrame(g, full.reduced(6.0f), sk);

    // title
    g.setColour(sk.text);
    g.setFont(hs::serif(30.0f, true));
    g.drawText("DRONELAB", 0, 14, getWidth(), 36, juce::Justification::centred);

    // bank LEDs (only bank 1 exists so far) with filigree above
    hs::drawFiligree(g, { 350.0f, 74.0f }, 62.0f, sk.accent.withAlpha(0.8f));
    for (int i = 0; i < 3; ++i)
        hs::drawLed(g, { 350.0f, 98.0f + (float) i * 24.0f }, 5.0f, i == 0, sk);

    // sigil ring between SEED and SCAN
    hs::drawSigilRing(g, { 350.0f, 305.0f }, 28.0f, sk.accent.withAlpha(0.55f), (uint32_t) (skinIdx * 5 + 3));
    hs::drawFiligree(g, { 350.0f, 345.0f }, 44.0f, sk.accent.withAlpha(0.5f), 1.0f);

    // nine slot LEDs (3 x 3), current slot lit
    for (int i = 0; i < 9; ++i)
        hs::drawLed(g, { 350.0f - 64.0f + (float) i * 16.0f, 211.0f }, 3.5f, i == currentSlot, sk);

    g.setColour(sk.dim);
    g.setFont(hs::serif(12.0f, true));
    g.drawText("A", 262, 168, 64, 16, juce::Justification::centred);
    g.drawText("B", 374, 168, 64, 16, juce::Justification::centred);

    // output meter
    const juce::Rectangle<float> m(40.0f, 662.0f, 620.0f, 8.0f);
    g.setColour(sk.bgBottom);
    g.fillRoundedRectangle(m, 3.0f);
    g.setColour(sk.metal);
    g.drawRoundedRectangle(m, 3.0f, 1.0f);

    const float dbNorm = juce::jmap(juce::Decibels::gainToDecibels(level, -60.0f), -60.0f, 0.0f, 0.0f, 1.0f);
    g.setGradientFill(juce::ColourGradient(sk.accent2, m.getX(), 0.0f, sk.accent, m.getRight(), 0.0f, false));
    g.fillRoundedRectangle(m.withWidth(m.getWidth() * juce::jlimit(0.0f, 1.0f, dbNorm)), 3.0f);
}
