#include "PluginProcessor.h"
#include "PluginEditor.h"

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
                     StringArray { "1  Dual Osc", "2  Waveshaper Pair", "3  Sine Cluster",
                                   "4  (empty)", "5  (empty)", "6  (empty)",
                                   "7  (empty)", "8  (empty)", "9  (empty)" }, 0));

    // generator panel parameters (bipolar ones are neutral at 0.5)
    f01("seed",  "Seed",  0.5f);
    f01("scan",  "Scan",  0.5f);
    f01("morph", "Morph", 0.5f);
    f01("fuse",  "Fuse",  0.35f);
    f01("warp",  "Warp",  0.35f);
    f01("span",  "Span",  0.5f);

    // processor
    f01("mix",  "Mix",  0.45f);
    f01("feed", "Feed", 0.3f);
    f01("cell", "Cell", 0.56f);
    f01("time", "Time", 0.45f);

    // filter ("Field")
    params.push_back(std::make_unique<AudioParameterFloat>(ParameterID { "cutoff", 1 }, "Field (Cutoff)",
                     NormalisableRange<float>(20.0f, 20000.0f, 0.01f, 0.3f), 8000.0f));
    f01("reso", "Resonance", 0.1f);
    params.push_back(std::make_unique<AudioParameterChoice>(ParameterID { "ftype", 1 }, "Filter Type",
                     StringArray { "Lowpass", "Bandpass", "Highpass" }, 0));

    params.push_back(std::make_unique<AudioParameterFloat>(ParameterID { "attack", 1 }, "Attack",
                     NormalisableRange<float>(0.001f, 5.0f, 0.001f, 0.4f), 0.01f));
    params.push_back(std::make_unique<AudioParameterFloat>(ParameterID { "release", 1 }, "Release",
                     NormalisableRange<float>(0.001f, 10.0f, 0.001f, 0.4f), 0.5f));
    params.push_back(std::make_unique<AudioParameterBool>(ParameterID { "drone", 1 }, "Drone (VCA open)", true));

    // Basis: one global root note (octave 1: C1..B1) for ALL algorithms,
    // plus a tune control spanning exactly 2 octaves above it.
    params.push_back(std::make_unique<AudioParameterChoice>(ParameterID { "root", 1 }, "Root Note",
                     StringArray { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 9));
    params.push_back(std::make_unique<AudioParameterFloat>(ParameterID { "tune", 1 }, "Basis (2 Oct)",
                     NormalisableRange<float>(0.0f, 24.0f, 0.01f), 0.0f));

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
    algos.push_back(std::make_unique<vhx::DualOsc>());
    algos.push_back(std::make_unique<vhx::WaveshaperPair>());
    algos.push_back(std::make_unique<vhx::SineCluster>());

    pAlgo    = apvts.getRawParameterValue("algo");
    pSeed    = apvts.getRawParameterValue("seed");
    pScan    = apvts.getRawParameterValue("scan");
    pMorph   = apvts.getRawParameterValue("morph");
    pFuse    = apvts.getRawParameterValue("fuse");
    pWarp    = apvts.getRawParameterValue("warp");
    pSpan    = apvts.getRawParameterValue("span");
    pMix     = apvts.getRawParameterValue("mix");
    pFeed    = apvts.getRawParameterValue("feed");
    pCell    = apvts.getRawParameterValue("cell");
    pTime    = apvts.getRawParameterValue("time");
    pCutoff  = apvts.getRawParameterValue("cutoff");
    pReso    = apvts.getRawParameterValue("reso");
    pFType   = apvts.getRawParameterValue("ftype");
    pAttack  = apvts.getRawParameterValue("attack");
    pRelease = apvts.getRawParameterValue("release");
    pDrone   = apvts.getRawParameterValue("drone");
    pDrive   = apvts.getRawParameterValue("drive");
    pOutGain = apvts.getRawParameterValue("outgain");
    pTune    = apvts.getRawParameterValue("tune");
    pRoot    = apvts.getRawParameterValue("root");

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

    delay.prepare(sampleRate);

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
float DroneLabProcessor::rootFreq() const
{
    const float midi = 24.0f + (float) juce::roundToInt(pRoot->load()); // C1..B1
    return 440.0f * std::pow(2.0f, (midi - 69.0f) / 12.0f);
}

void DroneLabProcessor::handleMidi(const juce::MidiMessage& m)
{
    auto updateFreq = [this]
    {
        if (! heldNotes.empty())
        {
            // fold the played note into the 2-octave window above the root (pitch class is kept)
            int s = heldNotes.back() - (24 + juce::roundToInt(pRoot->load()));
            while (s < 0)  s += 12;
            while (s > 24) s -= 12;
            currentFreq = rootFreq() * std::pow(2.0f, (float) s / 12.0f);
        }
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

    // --- panel parameters for the generator
    vhx::AlgoParams p;
    p.seed  = pSeed->load();
    p.scan  = pScan->load();
    p.morph = pMorph->load();
    p.fuse  = pFuse->load();
    p.warp  = pWarp->load();
    p.span  = pSpan->load();

    // MIDI note while held (or in release); otherwise Root + Basis (always within 2 octaves)
    const bool useNote = ! heldNotes.empty() || (adsr.isActive() && ! vcaGate);
    p.freq = useNote ? currentFreq : rootFreq() * std::pow(2.0f, pTune->load() / 12.0f);

    // --- generator (slot 1..9; empty slots only pass the external input through)
    const int slot = juce::jlimit(0, 8, juce::roundToInt(pAlgo->load()));
    if (slot != currentAlgo)
    {
        currentAlgo = slot;
        if (currentAlgo < (int) algos.size())
            algos[(size_t) currentAlgo]->reset();
    }

    vhx::Algorithm* algo = currentAlgo < (int) algos.size() ? algos[(size_t) currentAlgo].get() : nullptr;

    if (algo != nullptr)
    {
        algo->process(outL, outR, n, p);
    }
    else
    {
        juce::FloatVectorOperations::clear(outL, n);
        juce::FloatVectorOperations::clear(outR, n);
    }

    // external audio is mixed with the generator before the filter
    juce::FloatVectorOperations::add(outL, inL, n);
    juce::FloatVectorOperations::add(outR, inR, n);

    // --- filter (Field) -> VCA
    switch (juce::roundToInt(pFType->load()))
    {
        case 1:  filter.setType(juce::dsp::StateVariableTPTFilterType::bandpass); break;
        case 2:  filter.setType(juce::dsp::StateVariableTPTFilterType::highpass); break;
        default: filter.setType(juce::dsp::StateVariableTPTFilterType::lowpass);  break;
    }

    const float reso = juce::jlimit(0.0f, 1.0f, pReso->load() + (algo != nullptr ? algo->resoBoost(p) : 0.0f));
    filter.setCutoffFrequency(pCutoff->load());
    filter.setResonance(0.707f + reso * 7.0f);

    for (int i = 0; i < n; ++i)
    {
        const float g = adsr.getNextSample();
        outL[i] = filter.processSample(0, outL[i]) * g;
        outR[i] = filter.processSample(1, outR[i]) * g;
    }

    // --- processor: feedback delay network with frequency shifters
    vhx::DelayProcessor::Params dp;
    dp.time      = pTime->load();
    dp.seed      = pSeed->load();
    dp.feed      = pFeed->load();
    dp.cell      = pCell->load();
    dp.mix       = pMix->load();
    dp.diffusion = algo != nullptr ? algo->procDiffusion() : 0.25f;
    dp.audioMod  = algo != nullptr ? algo->procAudioMod(p) : 0.0f;
    delay.process(outL, outR, n, dp);

    // --- output stage: oversampled soft saturation + level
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
    outLevel.store(buffer.getMagnitude(0, n));
}

//==============================================================================
juce::AudioProcessorEditor* DroneLabProcessor::createEditor()
{
    return new DroneLabEditor(*this);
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
