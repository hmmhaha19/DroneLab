#include "PluginEditor.h"

namespace
{
    constexpr int kWidth = 900, kHeight = 670;
}

DroneLabEditor::DroneLabEditor (DroneLabProcessor& p)
    : juce::AudioProcessorEditor (&p), proc (p)
{
    setSize (kWidth, kHeight);
    setLookAndFeel (&look);

    variantIdx = juce::jlimit (0, hs::numVariants - 1, (int) proc.apvts.state.getProperty ("skin", 0));

    // Gruppen: 0 Gold (Generator), 3 Violett (Algorithmus), 1 Blutrot (Processor), 8 Bernstein (Basis),
    //          2 Tuerkis (Field), 7 Magenta (VCA), 5 Knochen (Pegel)
    frames = {
        { { 20, 70, 330, 262 },  "GENERATOR", 0 },
        { { 362, 70, 176, 262 }, "ALGORITHM", 3 },
        { { 550, 70, 330, 262 }, "PROCESSOR", 1 },
        { { 20, 344, 250, 170 }, "BASIS",     8 },
        { { 280, 344, 340, 170 }, "FIELD",    2 },
        { { 630, 344, 250, 170 }, "VCA",      7 },
        { { 20, 526, 860, 120 }, "LEVEL",     5 }
    };

    // --- die zwei Kippschalter: 3 x 3 = 9 Algorithmen je Bank
    for (auto* sw : { &swA, &swB })
    {
        sw->colour = hs::sec (3);
        sw->onChange = [this] (int) { setAlgoFromSwitches(); };
        addAndMakeVisible (*sw);
    }
    swA.setTooltip ("Kippschalter A: zusammen mit B waehlt er einen der 9 Algorithmen der Bank.");
    swB.setTooltip ("Kippschalter B: zusammen mit A waehlt er einen der 9 Algorithmen der Bank.");

    algoName.setJustificationType (juce::Justification::centred);
    algoName.setFont (hs::serif (15.0f, juce::Font::bold | juce::Font::italic));
    algoName.setColour (juce::Label::textColourId, hs::col::bone);
    algoName.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (algoName);

    bankSeg = std::make_unique<hs::Segmented> (*proc.apvts.getParameter ("bank"), juce::StringArray { "I", "II", "III", "IV" }, hs::sec (3));
    bankSeg->setTooltip ("Bank: 4 Baenke mit je 9 Algorithmen, zusammen 36. Bisher ist nur Bank I belegt.");
    addAndMakeVisible (*bankSeg);

    randBtn.setButtonText ("RANDOM");
    randBtn.setTooltip ("Wuerfelt Seed und Scan neu (beide Tasten gleichzeitig am Vhikk X). "
                        "Die Werte werden pro Algorithmus gespeichert.");
    randBtn.setColour (juce::TextButton::textColourOffId, hs::col::gold);
    randBtn.onClick = [this] { proc.randomiseSeedScan(); };
    addAndMakeVisible (randBtn);

    variantBtn.setTooltip ("Variante wechseln: gleicher Stil, anderes Motiv und anderer Farbton der Zierlinien.");
    variantBtn.setColour (juce::TextButton::textColourOffId, hs::col::gold);
    variantBtn.onClick = [this]
    {
        variantIdx = (variantIdx + 1) % hs::numVariants;
        proc.apvts.state.setProperty ("skin", variantIdx, nullptr);
        applyVariant();
    };
    addAndMakeVisible (variantBtn);

    // --- Generator
    addKnob (warp,  "warp",  "Warp",  0, true,  "Kreuzmodulation, je nach Algorithmus zwei Verhalten: links und rechts der Mitte verschieden, Mitte neutral.");
    addKnob (span,  "span",  "Span",  0, true,  "Verstimmung bzw. Spreizung der Oszillatoren, je nach Algorithmus. Mitte neutral.");
    addKnob (morph, "morph", "Morph", 0, false, "Abtasten der Wellenform bzw. des Clusters, je nach Algorithmus.");
    addKnob (fuse,  "fuse",  "Fuse",  0, true,  "Algorithmusabhaengig, greift in andere Teile hinein (z. B. Chorus links, Filterresonanz rechts).");
    addKnob (seed,  "seed",  "Seed",  0, false, "Zufallsstartwert des Algorithmus, sehr weiter Bereich. Wird pro Algorithmus gespeichert.");
    addKnob (scan,  "scan",  "Scan",  0, false, "Abtasten innerer Klangparameter. Wird pro Algorithmus gespeichert.");

    // --- Processor
    addKnob (time,    "time",    "Time",  1, false, "Grundlaenge der Verzoegerungen.");
    addKnob (cell,    "cell",    "Cell",  1, true,  "Frequenzverschiebung in der Rueckkopplung.");
    addKnob (feed,    "feed",    "Feed",  1, true,  "Rueckkopplung des Processors.");
    addKnob (mix,     "mix",     "Mix",   1, false, "Anteil des Processors am Ausgang.");
    addKnob (drive,   "drive",   "Drive", 1, false, "Saettigung am Ausgang.");
    addKnob (outGain, "outgain", "Out Lvl", 1, false, "Ausgangspegel in dB (global gespeichert).");

    // --- Basis
    addKnob (tune, "tune", "Basis", 8, false, "Grundton ueber der Root-Note, genau zwei Oktaven Bereich. Alle Algorithmen sitzen auf demselben Grundton.");

    // --- Field
    addKnob (cutoff, "cutoff", "Field", 2, false, "Mittenfrequenz des Filters.");
    addKnob (reso,   "reso",   "Reso",  2, false, "Resonanz des Filters.");

    // --- VCA
    addKnob (attack,  "attack",  "Attack",  7, false, "Einschwingzeit der VCA (im Modus Input: Anstiegszeit der Eingangshuellkurve).");
    addKnob (release, "release", "Release", 7, false, "Ausklingzeit der VCA (im Modus Input: Abfallzeit der Eingangshuellkurve).");

    // --- Pegel
    addKnob (inLvl, "inlvl", "In Lvl", 5, false, "Eingangspegel in dB (global gespeichert).");

    // --- Root, Filtertyp, VCA-Modus, Speicherart
    if (auto* rp = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter ("root")))
        rootBox.addItemList (rp->choices, 1);
    rootBox.setTooltip ("Root-Note der Basis (C1 bis B1).");
    addAndMakeVisible (rootBox);
    rootAtt = std::make_unique<ComboAtt> (proc.apvts, "root", rootBox);

    rootCaption.setText ("ROOT", juce::dontSendNotification);
    rootCaption.setFont (juce::FontOptions (10.5f, juce::Font::bold));
    rootCaption.setColour (juce::Label::textColourId, hs::sec (8));
    rootCaption.setJustificationType (juce::Justification::centredLeft);
    rootCaption.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (rootCaption);

    saveSeg = std::make_unique<hs::Segmented> (*proc.apvts.getParameter ("savebt"), juce::StringArray { "GLOBAL", "PER ALGO" }, hs::sec (8));
    saveSeg->setTooltip ("Basis und Time speichern: global oder pro Algorithmus. Seed und Scan sind immer pro Algorithmus.");
    addAndMakeVisible (*saveSeg);

    keySeg = std::make_unique<hs::Segmented> (*proc.apvts.getParameter ("keyrange"), juce::StringArray { "2 OCT", "4 OCT", "6 OCT", "FULL" }, hs::sec (8));
    keySeg->setTooltip ("Spielbereich der MIDI-Tastatur ueber der Root-Note. Noten ausserhalb werden oktavweise zurueckgefaltet. "
                        "FULL: von einer Oktave unter der Root bis sieben Oktaven darueber.");
    addAndMakeVisible (*keySeg);

    ftypeSeg = std::make_unique<hs::Segmented> (*proc.apvts.getParameter ("ftype"), juce::StringArray { "LP", "BP", "HP" }, hs::sec (2));
    ftypeSeg->setTooltip ("Filtertyp: Tiefpass, Bandpass, Hochpass.");
    addAndMakeVisible (*ftypeSeg);

    vcaSeg = std::make_unique<hs::Segmented> (*proc.apvts.getParameter ("vca"), juce::StringArray { "OPEN", "MIDI", "INPUT" }, hs::sec (7));
    vcaSeg->setTooltip ("VCA hinter dem Filter. OPEN: dauerhaft offen (wie ein unbelegter VCA-Eingang am Modul). "
                        "MIDI: Noten oeffnen sie mit Attack und Release. INPUT: die Huellkurve des Eingangssignals steuert sie.");
    addAndMakeVisible (*vcaSeg);

    applyVariant();
    startTimerHz (30);
    timerCallback();
}

DroneLabEditor::~DroneLabEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void DroneLabEditor::addKnob (Knob& k, const char* paramId, const char* text, int sec, bool bipolar, const char* tip)
{
    const auto colour = hs::sec (sec);

    k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 84, 16);
    k.slider.setColour (juce::Slider::rotarySliderFillColourId, colour);
    k.slider.setColour (juce::Slider::textBoxTextColourId, hs::col::bone);
    k.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    k.slider.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    k.slider.getProperties().set ("bipolar", bipolar);
    k.slider.setTooltip (tip);

    k.label.setText (text, juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    k.label.setFont (juce::FontOptions (13.5f, juce::Font::bold));
    k.label.setColour (juce::Label::textColourId, hs::col::bone);
    k.label.setInterceptsMouseClicks (false, false);

    addAndMakeVisible (k.slider);
    addAndMakeVisible (k.label);

    k.att = std::make_unique<SliderAtt> (proc.apvts, paramId, k.slider);
    allKnobs.push_back (&k);
}

void DroneLabEditor::applyVariant()
{
    variantBtn.setButtonText (juce::String::fromUTF8 (hs::variant (variantIdx).name));
    repaint();
}

void DroneLabEditor::place (Knob& k, int x, int y, int w, int h)
{
    k.label.setBounds (x, y, w, 18);
    k.slider.setBounds (x, y + 18, w, h - 18);
}

void DroneLabEditor::resized()
{
    variantBtn.setBounds (768, 16, 112, 26);

    // Generator: 3 x 2
    place (warp,  34, 98, 100, 112);
    place (span,  134, 98, 100, 112);
    place (morph, 234, 98, 100, 112);
    place (fuse,  34, 214, 100, 112);
    place (seed,  134, 214, 100, 112);
    place (scan,  234, 214, 100, 112);

    // Algorithmus: Kippschalter A/B, 9 LEDs, Name, Bank, Random
    swA.setBounds (378, 108, 56, 96);
    swB.setBounds (466, 108, 56, 96);
    algoName.setBounds (370, 226, 160, 22);
    bankSeg->setBounds (378, 256, 144, 24);
    randBtn.setBounds (378, 290, 144, 28);

    // Processor: 3 x 2
    place (time,    564, 98, 100, 112);
    place (cell,    664, 98, 100, 112);
    place (feed,    764, 98, 100, 112);
    place (mix,     564, 214, 100, 112);
    place (drive,   664, 214, 100, 112);
    place (outGain, 764, 214, 100, 112);

    // Basis
    place (tune, 34, 372, 100, 112);
    rootCaption.setBounds (148, 380, 100, 14);
    rootBox.setBounds (148, 396, 100, 26);
    saveSeg->setBounds (148, 438, 110, 24);
    keySeg->setBounds (34, 486, 224, 22);

    // Field
    place (cutoff, 294, 372, 100, 112);
    place (reso,   394, 372, 100, 112);
    ftypeSeg->setBounds (514, 420, 94, 24);

    // VCA
    place (attack,  644, 372, 100, 100);
    place (release, 754, 372, 100, 100);
    vcaSeg->setBounds (648, 480, 222, 24);

    // Pegel
    place (inLvl, 34, 548, 100, 94);
}

void DroneLabEditor::setAlgoFromSwitches()
{
    if (auto* p = proc.apvts.getParameter ("algo"))
    {
        const int idx = swA.getValue() * 3 + swB.getValue();
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 ((float) idx));
        p->endChangeGesture();
    }
}

void DroneLabEditor::timerCallback()
{
    const int slot = proc.currentSlot();
    currentSlotShown = slot;
    swA.setValue (slot / 3);
    swB.setValue (slot % 3);
    algoName.setText (proc.algoDisplayName (proc.currentBank(), slot), juce::dontSendNotification);

    inShown  = juce::jmax (proc.inLevel.load(),  inShown * 0.85f);
    outShown = juce::jmax (proc.outLevel.load(), outShown * 0.85f);

    repaint (20, 526, 860, 120);
    repaint (362, 200, 176, 30);
}

void DroneLabEditor::paint (juce::Graphics& g)
{
    const auto& v = hs::variant (variantIdx);

    hs::drawBackground (g, getLocalBounds());
    hs::drawPentagram (g, { 450.0f, 201.0f }, 150.0f, v.sigil.withAlpha (0.13f));

    hs::drawTitle (g, "DRONELAB", v);
    g.setColour (hs::col::muted);
    g.setFont (hs::serif (11.0f, juce::Font::italic));
    g.drawText ("Algorithmus: Kippschalter A und B, Bank I bis IV", 24, 44, 260, 14, juce::Justification::centredLeft);

    hs::drawMotif (g, { 330.0f, 6.0f, 240.0f, 58.0f }, variantIdx);

    for (const auto& f : frames)
        hs::drawSection (g, f.r, f.title, hs::sec (f.sec));

    // Kippschalter-Beschriftung und die neun Stellungs-LEDs (aktive leuchtet)
    g.setColour (hs::col::muted);
    g.setFont (hs::serif (12.0f, juce::Font::bold));
    g.drawText ("A", 378, 92, 56, 16, juce::Justification::centred);
    g.drawText ("B", 466, 92, 56, 16, juce::Justification::centred);

    for (int i = 0; i < 9; ++i)
        hs::drawLed (g, { 450.0f - 64.0f + (float) i * 16.0f, 214.0f }, 3.5f, hs::sec (3), i == currentSlotShown ? 1.0f : 0.0f);

    // Pegel: Eingang und Ausgang
    auto meter = [&g] (float y, const char* caption, float level, juce::Colour fillCol)
    {
        const juce::Rectangle<float> m (190.0f, y, 560.0f, 10.0f);
        g.setColour (hs::col::muted);
        g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
        g.drawText (caption, 146, (int) y - 3, 38, 16, juce::Justification::centredRight);

        g.setColour (hs::col::track);
        g.fillRoundedRectangle (m, 3.0f);
        g.setColour (hs::col::bronze);
        g.drawRoundedRectangle (m, 3.0f, 1.0f);

        const float dbNorm = juce::jmap (juce::Decibels::gainToDecibels (level, -60.0f), -60.0f, 0.0f, 0.0f, 1.0f);
        g.setColour (fillCol);
        g.fillRoundedRectangle (m.withWidth (m.getWidth() * juce::jlimit (0.0f, 1.0f, dbNorm)), 3.0f);

        const juce::Point<float> led (m.getRight() + 50.0f, y + 5.0f);
        const float lv = juce::jlimit (0.0f, 1.0f, level);
        hs::drawLedOrnament (g, led, 4.5f, hs::levelColour (lv), lv, true, true);
        hs::drawLed (g, led, 4.5f, hs::levelColour (lv), lv);
    };

    meter (566.0f, "IN", inShown, hs::sec (4));
    meter (600.0f, "OUT", outShown, hs::sec (0));
}
