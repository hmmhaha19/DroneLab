#include "PluginProcessor.h"

using APVTS = juce::AudioProcessorValueTreeState;

//==============================================================================
APVTS::ParameterLayout DroneLabProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> params;

    auto f01 = [&](const char* id, const char* name, float def)
    {
        params.push_back(std::make_unique<AudioParameterFloat>(ParameterID { id, 1 }, name,
                                                               NormalisableRange<float>(0.0f, 1.0f, 0.0001f), def));
    };

    params.push_back(std::make_unique<AudioParameterChoice>(ParameterID { "algo", 1 }, "Algorithm",
                     StringArray { "Detune Bank", "FM Drone", "Comb Feedback" }, 0));

    f01("seed", "Seed", 0.5f);
    f01("scan", "Scan", 0.5f);
    f01("morph", "Morph", 0.5f);
    f01("fuse", "Fuse", 0.0f);
    f01("crossmod", "Cross Mod", 0.2f);
    f01("detune", "Detune", 0.3f);
    f01("random", "Random", 0.0f);

    params.push_back(std::make_unique<AudioParameterFloat>(ParameterID { "cutoff", 1 }, "Cutoff",
                     NormalisableRange<float>(20.0f, 20000.0f, 0.01f, 0.3f), 8000.0f));
    f01("reso", "Resonance", 0.1f);
    params.push_back(std::make_unique<AudioParameterChoice>(ParameterID { "ftype", 1 }, "Filter Type",
                     StringArray { "Lowpass", "Bandpass", "Highpass" }, 0));

    params.push_back(std::make_unique<AudioParameterFloat>(ParameterID { "attack", 1 }, "Attack",
                     NormalisableRange<float>(0.001f, 5.0f, 0.001f, 0.4f), 0.01f));
    params.push_back(std::make_unique<AudioParameterFloat>(ParameterID { "release", 1 }, "Release",
                     NormalisableRange<float>(0.001f, 10.0f, 0.001f, 0.4f), 0.5f));
    params.push_back(std::make_unique<AudioParameterBool>(ParameterID { "drone", 1 }, "Drone (VCA open)", true));

    params.push_back(std::make_unique<AudioParameterFloat>(ParameterID { "pitch", 1 }, "Pitch (Note)",
                     NormalisableRange<float>(12.0f, 96.0f, 0.01f), 33.0f));

    f01("drive", "Drive", 0.2f);
    params.push_back(std::make_unique<AudioParameterFloat>(ParameterID { "outgain", 1 }, "Output (dB)",
                     NormalisableRange<float>(-36.0f, 6.0f, 0.1f), -6.0f));

    return { params.begin(), params.end() };
}

//==============================================================================
DroneLabProcessor::DroneLabProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "STATE", createLayout())
{
    algos.push_back(std::make_unique<vhx::DetuneBank>());
    algos.push_back(std::make_unique<vhx::FmDrone>());
    algos.push_back(std::make_unique<vhx::CombFeedback>());

    pAlgo     = apvts.getRawParameterValue("algo");
    pSeed     = apvts.getRawParameterValue("seed");
    pScan     = apvts.getRawParameterValue("scan");
    pMorph    = apvts.getRawParameterValue("morph");
    pFuse     = apvts.getRawParameterValue("fuse");
    pCrossMod = apvts.getRawParameterValue("crossmod");
    pDetune   = apvts.getRawParameterValue("detune");
    pRandom   = apvts.getRawParameterValue("random");
    pCutoff   = apvts.getRawParameterValue("cutoff");
    pReso     = apvts.getRawParameterValue("reso");
    pFType    = apvts.getRawParameterValue("ftype");
    pAttack   = apvts.getRawParameterValue("attack");
    pRelease  = apvts.getRawParameterValue("release");
    pDrone    = apvts.getRawParameterValue("drone");
    pDrive    = apvts.getRawParameterValue("drive");
    pOutGain  = apvts.getRawParameterValue("outgain");
    pPitch    = apvts.getRawParameterValue("pitch");

    heldNotes.reserve(128);
}

bool DroneLabProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    const auto in = layouts.getMainInputChannelSet();
    return in.isDisabled() || in == juce::AudioChannelSet::stereo();
}

void DroneLabProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    for (auto& a : algos)
        a->prepare(sampleRate, samplesPerBlock);

    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) samplesPerBlock, 2 };
    filter.prepare(spec);
    filter.reset();

    adsr.setSampleRate(sampleRate);
    adsr.reset();
    adsrOn = false;

    oversampler = std::make_unique<juce::dsp::Oversampling<float>>(
        2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
    oversampler->initProcessing((size_t) samplesPerBlock);
    setLatencySamples(juce::roundToInt(oversampler->getLatencyInSamples()));

    inCopy.setSize(2, samplesPerBlock);
    inCopy.clear();
}

//==============================================================================
void DroneLabProcessor::handleMidi(const juce::MidiMessage& m)
{
    auto updateFreq = [this]
    {
        if (! heldNotes.empty())
            currentFreq = 440.0f * std::pow(2.0f, ((float) heldNotes.back() - 69.0f) / 12.0f);
    };

    if (m.isNoteOn())
    {
        heldNotes.erase(std::remove(heldNotes.begin(), heldNotes.end(), m.getNoteNumber()), heldNotes.end());
        heldNotes.push_back(m.getNoteNumber());
        updateFreq();
    }
    else if (m.isNoteOff())
    {
        heldNotes.erase(std::remove(heldNotes.begin(), heldNotes.end(), m.getNoteNumber()), heldNotes.end());
        updateFreq();
    }
    else if (m.isAllNotesOff() || m.isAllSoundOff())
    {
        heldNotes.clear();
    }
}

//==============================================================================
void DroneLabProcessor::renderSegment(float* outL, float* outR, const float* inL, const float* inR, int n)
{
    // --- gate / VCA envelope
    vcaGate = pDrone->load() > 0.5f || ! heldNotes.empty();
    if (vcaGate && ! adsrOn)       { adsr.noteOn();  adsrOn = true; }
    else if (! vcaGate && adsrOn)  { adsr.noteOff(); adsrOn = false; }

    adsr.setParameters({ juce::jmax(0.001f, pAttack->load()), 0.05f, 1.0f, juce::jmax(0.001f, pRelease->load()) });

    // --- source (algorithm)
    const int algoIdx = juce::jlimit(0, (int) algos.size() - 1, juce::roundToInt(pAlgo->load()));
    if (algoIdx != currentAlgo) { currentAlgo = algoIdx; algos[(size_t) currentAlgo]->reset(); }

    vhx::AlgoParams p;
    p.seed     = pSeed->load();
    p.scan     = pScan->load();
    p.morph    = pMorph->load();
    p.fuse     = pFuse->load();
    p.crossMod = pCrossMod->load();
    p.detune   = pDetune->load();
    p.random   = pRandom->load();
    // MIDI note while held (or in release); otherwise the Pitch parameter
    const bool useNote = ! heldNotes.empty() || (adsr.isActive() && ! vcaGate);
    p.freq     = useNote ? currentFreq
                         : 440.0f * std::pow(2.0f, (pPitch->load() - 69.0f) / 12.0f);
    p.gate     = vcaGate;

    algos[(size_t) currentAlgo]->process(inL, inR, outL, outR, n, p);

    // --- filter -> VCA
    switch (juce::roundToInt(pFType->load()))
    {
        case 1:  filter.setType(juce::dsp::StateVariableTPTFilterType::bandpass); break;
        case 2:  filter.setType(juce::dsp::StateVariableTPTFilterType::highpass); break;
        default: filter.setType(juce::dsp::StateVariableTPTFilterType::lowpass);  break;
    }
    filter.setCutoffFrequency(pCutoff->load());
    filter.setResonance(0.707f + pReso->load() * 7.0f);

    for (int i = 0; i < n; ++i)
    {
        const float g = adsr.getNextSample();
        outL[i] = filter.processSample(0, outL[i]) * g;
        outR[i] = filter.processSample(1, outR[i]) * g;
    }

    // --- processor stage: oversampled soft saturation + output level
    const float drive = 1.0f + pDrive->load() * 9.0f;
    const float norm = 1.0f / std::sqrt(drive);
    const float outGain = juce::Decibels::decibelsToGain(pOutGain->load());

    float* chans[2] = { outL, outR };
    juce::dsp::AudioBlock<float> block(chans, 2, (size_t) n);
    auto up = oversampler->processSamplesUp(block);

    for (size_t c = 0; c < up.getNumChannels(); ++c)
    {
        auto* d = up.getChannelPointer(c);
        for (size_t i = 0; i < up.getNumSamples(); ++i)
            d[i] = std::tanh(d[i] * drive) * norm;
    }

    oversampler->processSamplesDown(block);

    for (int i = 0; i < n; ++i)
    {
        outL[i] *= outGain;
        outR[i] *= outGain;
    }
}

void DroneLabProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    const int n = buffer.getNumSamples();

    // copy external input first: the output buffer aliases the input buffer
    inCopy.setSize(2, n, false, false, true);
    inCopy.clear();
    const int numIn = juce::jmin(2, getTotalNumInputChannels());
    for (int ch = 0; ch < numIn; ++ch)
        inCopy.copyFrom(ch, 0, buffer, ch, 0, n);

    buffer.clear();

    float* outL = buffer.getWritePointer(0);
    float* outR = buffer.getWritePointer(1);
    const float* inL = inCopy.getReadPointer(0);
    const float* inR = inCopy.getReadPointer(1);

    int pos = 0;
    for (const auto meta : midi)
    {
        const int ev = juce::jlimit(0, n, meta.samplePosition);
        if (ev > pos)
        {
            renderSegment(outL + pos, outR + pos, inL + pos, inR + pos, ev - pos);
            pos = ev;
        }
        handleMidi(meta.getMessage());
    }

    if (pos < n)
        renderSegment(outL + pos, outR + pos, inL + pos, inR + pos, n - pos);

    midi.clear();
}

//==============================================================================
juce::AudioProcessorEditor* DroneLabProcessor::createEditor()
{
    return new juce::GenericAudioProcessorEditor(*this);
}

void DroneLabProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary(*xml, destData);
}

void DroneLabProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary(data, sizeInBytes))
        if (xml->hasTagName(apvts.state.getType()))
            apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DroneLabProcessor();
}
