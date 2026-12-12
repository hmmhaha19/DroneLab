#include "PluginEditor.h"

namespace
{
void drawSection(juce::Graphics& g, juce::Rectangle<int> bounds, const char* title, const hs::Skin& sk)
{
    const auto panel = bounds.toFloat();
    g.setColour(sk.panel.withAlpha(0.9f));
    g.fillRoundedRectangle(panel, 8.0f);
    g.setColour(sk.metal.withAlpha(0.9f));
    g.drawRoundedRectangle(panel.reduced(0.5f), 8.0f, 1.0f);
    g.setColour(sk.accent.withAlpha(0.3f));
    g.drawLine(panel.getX() + 14.0f, panel.getY() + 34.0f,
               panel.getRight() - 14.0f, panel.getY() + 34.0f, 1.0f);
    g.setColour(sk.text);
    g.setFont(hs::serif(15.0f, true));
    g.drawText(title, bounds.withTrimmedLeft(14).withTrimmedTop(7).withHeight(22),
               juce::Justification::centredLeft);
}
}

DroneLabEditor::DroneLabEditor(DroneLabProcessor& p)
    : juce::AudioProcessorEditor(&p), proc(p)
{
    setSize(1040, 780);
    setResizable(true, true);
    setResizeLimits(900, 680, 1600, 1200);
    setLookAndFeel(&look);

    skinIdx = juce::jlimit(0, 2, (int) proc.apvts.state.getProperty("skin", 0));

    if (auto* parameter = dynamic_cast<juce::AudioParameterChoice*>(proc.apvts.getParameter("algo")))
        algoBox.addItemList(parameter->choices, 1);
    algoLabel.setText("ALGORITHM", juce::dontSendNotification);
    algoLabel.setJustificationType(juce::Justification::centredLeft);
    algoLabel.setFont(hs::serif(14.0f, true));
    addAndMakeVisible(algoLabel);
    addAndMakeVisible(algoBox);
    algoAtt = std::make_unique<ComboAtt>(proc.apvts, "algo", algoBox);

    skinBtn.onClick = [this]
    {
        skinIdx = (skinIdx + 1) % 3;
        proc.apvts.state.setProperty("skin", skinIdx, nullptr);
        applySkin();
    };
    addAndMakeVisible(skinBtn);

    addKnob(warp,  "warp",  "WARP",  true);
    addKnob(span,  "span",  "SPAN",  true);
    addKnob(morph, "morph", "MORPH");
    addKnob(seed,  "seed",  "SEED");
    addKnob(scan,  "scan",  "SCAN");
    addKnob(fuse,  "fuse",  "FUSE",  true);
    addKnob(tune,  "tune",  "BASIS");

    addKnob(mix,  "mix",  "MIX");
    addKnob(feed, "feed", "FEED", true);
    addKnob(cell, "cell", "CELL", true);
    addKnob(time, "time", "TIME");

    addKnob(cutoff, "cutoff", "CUTOFF");
    addKnob(reso,   "reso",   "RESONANCE");
    addKnob(drive,  "drive",  "DRIVE");
    addKnob(attack, "attack", "ATTACK");
    addKnob(release,"release","RELEASE");
    addKnob(outGain,"outgain","OUTPUT");

    if (auto* parameter = dynamic_cast<juce::AudioParameterChoice*>(proc.apvts.getParameter("root")))
        rootBox.addItemList(parameter->choices, 1);
    if (auto* parameter = dynamic_cast<juce::AudioParameterChoice*>(proc.apvts.getParameter("ftype")))
        ftypeBox.addItemList(parameter->choices, 1);

    addAndMakeVisible(rootBox);
    addAndMakeVisible(ftypeBox);
    addAndMakeVisible(droneBtn);

    rootLabel.setText("ROOT NOTE", juce::dontSendNotification);
    ftypeLabel.setText("FILTER TYPE", juce::dontSendNotification);
    for (auto* label : { &rootLabel, &ftypeLabel })
    {
        label->setFont(hs::serif(12.0f, true));
        label->setJustificationType(juce::Justification::centredLeft);
        addAndMakeVisible(label);
    }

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
    k.label.setFont(hs::serif(12.0f, true));

    addAndMakeVisible(k.slider);
    addAndMakeVisible(k.label);
    k.att = std::make_unique<SliderAtt>(proc.apvts, paramId, k.slider);
    allKnobs.push_back(&k);
}

void DroneLabEditor::applySkin()
{
    const auto& sk = hs::skin(skinIdx);
    look.setSkin(&sk);

    skinBtn.setButtonText(juce::String::fromUTF8(sk.name));
    algoLabel.setColour(juce::Label::textColourId, sk.dim);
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
    auto content = getLocalBounds().reduced(24);
    content.removeFromTop(58);
    content.removeFromTop(12);

    algorithmPanel = content.removeFromTop(76);
    content.removeFromTop(14);

    const int rowGap = 14;
    const int rowHeight = (content.getHeight() - rowGap) / 2;
    const auto topRow = content.removeFromTop(rowHeight);
    content.removeFromTop(rowGap);
    const auto bottomRow = content;

    const int usableWidth = topRow.getWidth() - rowGap;
    const int voiceWidth = (int) std::round((float) usableWidth * 0.60f);
    voicePanel = { topRow.getX(), topRow.getY(), voiceWidth, topRow.getHeight() };
    spacePanel = { voicePanel.getRight() + rowGap, topRow.getY(),
                   topRow.getRight() - voicePanel.getRight() - rowGap, topRow.getHeight() };

    const int fieldWidth = (int) std::round((float) usableWidth * 0.42f);
    fieldPanel = { bottomRow.getX(), bottomRow.getY(), fieldWidth, bottomRow.getHeight() };
    outputPanel = { fieldPanel.getRight() + rowGap, bottomRow.getY(),
                    bottomRow.getRight() - fieldPanel.getRight() - rowGap, bottomRow.getHeight() };

    skinBtn.setBounds(getWidth() - 142, 14, 116, 30);
    algoLabel.setBounds(algorithmPanel.getX() + 14, algorithmPanel.getY() + 25, 96, 24);
    algoBox.setBounds(algorithmPanel.getX() + 112, algorithmPanel.getY() + 21, 310, 32);

    auto grid = [this](const std::vector<Knob*>& knobs, juce::Rectangle<int> area, int columns)
    {
        const int rows = (int) (knobs.size() + (size_t) columns - 1) / columns;
        const int cellWidth = area.getWidth() / columns;
        const int cellHeight = area.getHeight() / rows;
        for (size_t i = 0; i < knobs.size(); ++i)
        {
            const int column = (int) (i % (size_t) columns);
            const int row = (int) (i / (size_t) columns);
            const int x = area.getX() + column * cellWidth;
            const int y = area.getY() + row * cellHeight;
            const int w = column == columns - 1 ? area.getRight() - x : cellWidth;
            const int h = row == rows - 1 ? area.getBottom() - y : cellHeight;
            place(*knobs[i], x, y, w, h);
        }
    };

    auto voiceArea = voicePanel.reduced(12);
    voiceArea.removeFromTop(28);
    grid({ &warp, &span, &morph, &seed, &scan, &fuse, &tune }, voiceArea, 4);

    auto spaceArea = spacePanel.reduced(12);
    spaceArea.removeFromTop(28);
    grid({ &mix, &feed, &cell, &time }, spaceArea, 2);

    auto fieldArea = fieldPanel.reduced(12);
    fieldArea.removeFromTop(28);
    auto fieldForm = fieldArea.removeFromBottom(58);
    grid({ &cutoff, &reso }, fieldArea, 2);

    const int fieldLabelWidth = 96;
    rootLabel.setBounds(fieldForm.getX(), fieldForm.getY(), fieldLabelWidth, 24);
    rootBox.setBounds(fieldForm.getX() + fieldLabelWidth, fieldForm.getY(),
                      fieldForm.getWidth() - fieldLabelWidth, 24);
    ftypeLabel.setBounds(fieldForm.getX(), fieldForm.getY() + 30, fieldLabelWidth, 24);
    ftypeBox.setBounds(fieldForm.getX() + fieldLabelWidth, fieldForm.getY() + 30,
                       fieldForm.getWidth() - fieldLabelWidth, 24);

    auto outputArea = outputPanel.reduced(12);
    outputArea.removeFromTop(28);
    auto outputControls = outputArea.removeFromTop(outputArea.getHeight() - 52);
    grid({ &drive, &attack, &release, &outGain }, outputControls, 4);
    droneBtn.setBounds(outputArea.getX(), outputArea.getY() + outputArea.getHeight() - 26,
                       124, 24);
}

void DroneLabEditor::timerCallback()
{
    if (const auto* parameter = proc.apvts.getRawParameterValue("algo"))
    {
        const int slot = juce::jlimit(0, 8, juce::roundToInt(parameter->load()));
        if (slot != currentSlot)
        {
            currentSlot = slot;
            repaint(algorithmPanel);
        }
    }

    level = juce::jmax(proc.outLevel.load(), level * 0.85f);
    repaint(outputPanel.getX() + 12, outputPanel.getBottom() - 42,
            outputPanel.getWidth() - 24, 18);
}

void DroneLabEditor::paint(juce::Graphics& g)
{
    const auto& sk = hs::skin(skinIdx);
    const auto full = getLocalBounds().toFloat();

    hs::drawBackground(g, full, sk);
    hs::drawMotif(g, { 0.0f, 8.0f, (float) getWidth(), 62.0f }, sk);
    hs::drawFrame(g, full.reduced(6.0f), sk);

    g.setColour(sk.text);
    g.setFont(hs::serif(30.0f, true));
    g.drawText("DRONELAB", 0, 14, getWidth(), 36, juce::Justification::centred);

    drawSection(g, algorithmPanel, "PATCH", sk);
    drawSection(g, voicePanel, "VOICE", sk);
    drawSection(g, spacePanel, "SPACE", sk);
    drawSection(g, fieldPanel, "FIELD", sk);
    drawSection(g, outputPanel, "OUTPUT", sk);

    const float ledStart = (float) algorithmPanel.getX() + 454.0f;
    const float ledEnd = (float) algorithmPanel.getRight() - 24.0f;
    const float ledSpacing = (ledEnd - ledStart) / 8.0f;
    const float ledY = (float) algorithmPanel.getCentreY() + 1.0f;
    for (int i = 0; i < 9; ++i)
        hs::drawLed(g, { ledStart + (float) i * ledSpacing, ledY }, 3.5f, i == currentSlot, sk);

    const juce::Rectangle<float> meter((float) outputPanel.getX() + 12.0f,
                                       (float) outputPanel.getBottom() - 38.0f,
                                       (float) outputPanel.getWidth() - 24.0f, 8.0f);
    g.setColour(sk.bgBottom);
    g.fillRoundedRectangle(meter, 3.0f);
    g.setColour(sk.metal);
    g.drawRoundedRectangle(meter, 3.0f, 1.0f);

    const float dbNorm = juce::jmap(juce::Decibels::gainToDecibels(level, -60.0f),
                                    -60.0f, 0.0f, 0.0f, 1.0f);
    g.setGradientFill(juce::ColourGradient(sk.accent2, meter.getX(), 0.0f,
                                           sk.accent, meter.getRight(), 0.0f, false));
    g.fillRoundedRectangle(meter.withWidth(meter.getWidth() * juce::jlimit(0.0f, 1.0f, dbNorm)), 3.0f);
}
