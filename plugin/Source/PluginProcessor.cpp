#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <algorithm>
#include <cmath>

namespace
{
// Same order as leeloo::Param 0..16.
const char* const kKnobIds[17] = { "contour", "bow", "blow", "strike", "coarse", "fine", "fmAmount",
    "flow", "mallet", "bowTimbre", "blowTimbre", "strikeTimbre",
    "geometry", "brightness", "damping", "position", "space" };
const char* const kKnobNames[17] = { "Contour", "Bow", "Blow", "Strike", "Coarse", "Fine", "FM (vibrato)",
    "Flow", "Mallet", "Bow timbre", "Blow timbre", "Strike timbre",
    "Geometry", "Brightness", "Damping", "Position", "Space" };
const float kKnobDefaults[17] = { 0.5f, 0.0f, 0.0f, 0.8f, 0.5f, 0.0f, 0.0f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f,
    0.4f, 0.5f, 0.6f, 0.3f, 0.4f };
// Trimmers (left to right) and the parameter each one moves with the LFO.
const int kTrimTarget[LeelooProcessor::kNumTrims] = { leeloo::kBowTimbre, leeloo::kFlow, leeloo::kBlowTimbre, leeloo::kMallet,
    leeloo::kStrikeTimbre, leeloo::kDamping, leeloo::kGeometry, leeloo::kPosition, leeloo::kBrightness, leeloo::kSpace };
}

const char* const LeelooProcessor::kTrimIds[kNumTrims] = { "lfoBowTimbre", "lfoFlow", "lfoBlowTimbre", "lfoMallet", "lfoStrikeTimbre",
    "lfoDamping", "lfoGeometry", "lfoPosition", "lfoBrightness", "lfoSpace" };

LeelooProcessor::LeelooProcessor()
    : AudioProcessor (BusesProperties()
#if LEELOO_MUSIC_EFFECT
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
#endif
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "LEELOO", createLayout())
{
    for (int i = 0; i < 17; ++i) knobs[i] = apvts.getRawParameterValue (kKnobIds[i]);
    for (int i = 0; i < kNumTrims; ++i) trims[i] = apvts.getRawParameterValue (kTrimIds[i]);
    pModel = apvts.getRawParameterValue ("model");
    pOminous = apvts.getRawParameterValue ("ominous");
    pLfo = apvts.getRawParameterValue ("lfoRate");
    pVol = apvts.getRawParameterValue ("volume");
    pRoute = apvts.getRawParameterValue ("audioIn");
    pOutL = apvts.getRawParameterValue ("outL");
    pOutR = apvts.getRawParameterValue ("outR");
    engine = leeloo::Create();
    leeloo::Init (engine, 48000.0);
    held.reserve (128);
}

LeelooProcessor::~LeelooProcessor() { leeloo::Destroy (engine); }

juce::AudioProcessorValueTreeState::ParameterLayout LeelooProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    for (int i = 0; i < 17; ++i)
    {
        const bool bipolar = i == leeloo::kFine || i == leeloo::kFmAmount;
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { kKnobIds[i], 1 }, kKnobNames[i],
            NormalisableRange<float> (bipolar ? -1.0f : 0.0f, 1.0f), kKnobDefaults[i]));
    }
    const char* trimNames[kNumTrims] = { "LFO > Bow timbre", "LFO > Flow", "LFO > Blow timbre", "LFO > Mallet", "LFO > Strike timbre",
        "LFO > Damping", "LFO > Geometry", "LFO > Position", "LFO > Brightness", "LFO > Space" };
    for (int i = 0; i < kNumTrims; ++i)
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { kTrimIds[i], 1 }, trimNames[i], NormalisableRange<float> (-1.0f, 1.0f), 0.0f));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "model", 1 }, "Resonator", StringArray { "Modal", "String", "Strings" }, 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "ominous", 1 }, "Ominous voice", false));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "lfoRate", 1 }, "LFO rate", NormalisableRange<float> (0.02f, 8.0f, 0.0f, 0.35f), 0.25f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "volume", 1 }, "Volume", NormalisableRange<float> (0.0f, 1.0f), 0.8f));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "audioIn", 1 }, "Audio in excites",
        StringArray { "Off", "Blow", "Strike", "Blow + strike" },
#if LEELOO_MUSIC_EFFECT
        2
#else
        0
#endif
        ));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "outL", 1 }, "Out L", true));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "outR", 1 }, "Out R", true));
    return l;
}

bool LeelooProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    const auto in = layouts.getMainInputChannelSet();
    return in.isDisabled() || in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
}

void LeelooProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    hostRate = sampleRate;
    leeloo::Init (engine, sampleRate);
    held.clear(); gate = false;
    monoIn.assign ((size_t) juce::jmax (1, samplesPerBlock), 0.0f);
    silence.assign ((size_t) juce::jmax (1, samplesPerBlock), 0.0f);
    outBuf.setSize (2, juce::jmax (1, samplesPerBlock));
}

void LeelooProcessor::applyParameters (int numSamples)
{
    lfoPhase += (float) (numSamples / hostRate) * pLfo->load();
    lfoPhase -= std::floor (lfoPhase);
    const float lfo = std::sin (lfoPhase * juce::MathConstants<float>::twoPi);
    lfoValue.store (lfo);
    float v[17];
    for (int i = 0; i < 17; ++i) v[i] = knobs[i]->load();
    for (int i = 0; i < kNumTrims; ++i)
    {
        const int t = kTrimTarget[i];
        v[t] = juce::jlimit (0.0f, 1.0f, v[t] + trims[i]->load() * lfo * 0.5f);
    }
    for (int i = 0; i < 17; ++i)
        if (i != leeloo::kFmAmount) leeloo::Set (engine, i, v[i]);
    leeloo::Set (engine, leeloo::kFm, v[leeloo::kFmAmount] * lfo * 12.0f + bend);
    leeloo::Set (engine, leeloo::kModel, pModel->load());
    leeloo::Set (engine, leeloo::kEaster, pOminous->load());
    if (knobPitchRequest.exchange (false))
    {
        noteMode.store (false);
        leeloo::Set (engine, leeloo::kNoteMode, 0.0f);
    }
    updateGate();
}

void LeelooProcessor::updateGate()
{
    const bool g = ! held.empty() || playButton.load();
    if (g != gate) { gate = g; leeloo::Gate (engine, g); }
}

void LeelooProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();

    const int route = (int) pRoute->load();
    const float* blowIn = nullptr; const float* strikeIn = nullptr;
    if (numIn > 0 && route > 0)
    {
        if ((int) monoIn.size() < numSamples) monoIn.resize ((size_t) numSamples);
        juce::FloatVectorOperations::clear (monoIn.data(), numSamples);
        for (int ch = 0; ch < numIn; ++ch)
            juce::FloatVectorOperations::addWithMultiply (monoIn.data(), buffer.getReadPointer (ch), 1.0f / (float) numIn, numSamples);
        if (route & 1) blowIn = monoIn.data();
        if (route & 2) strikeIn = monoIn.data();
    }

    outBuf.setSize (2, numSamples, false, false, true);
    int pos = 0;
    auto renderTo = [&] (int end)
    {
        while (pos < end)
        {
            const int len = juce::jmin (32, end - pos);
            applyParameters (len);
            leeloo::Process (engine, blowIn ? blowIn + pos : nullptr, strikeIn ? strikeIn + pos : nullptr,
                             outBuf.getWritePointer (0) + pos, outBuf.getWritePointer (1) + pos, (size_t) len);
            pos += len;
        }
    };
    for (const auto meta : midi)
    {
        renderTo (juce::jlimit (0, numSamples, meta.samplePosition));
        const auto m = meta.getMessage();
        if (m.isNoteOn())
        {
            const int n = m.getNoteNumber();
            held.erase (std::remove (held.begin(), held.end(), n), held.end());
            if (held.size() < 128) held.push_back (n);
            leeloo::NoteOn (engine, (float) n, m.getFloatVelocity());
            gate = true;
            noteMode.store (true);
        }
        else if (m.isNoteOff())
        {
            held.erase (std::remove (held.begin(), held.end(), m.getNoteNumber()), held.end());
            if (! held.empty()) leeloo::NoteOn (engine, (float) held.back(), m.getFloatVelocity() > 0.0f ? m.getFloatVelocity() : 0.8f);
            updateGate();
        }
        else if (m.isPitchWheel())
            bend = (float) (m.getPitchWheelValue() - 8192) / 8192.0f * 2.0f;
        else if (m.isAllNotesOff() || m.isAllSoundOff())
        {
            held.clear(); updateGate();
        }
    }
    renderTo (numSamples);
    midi.clear();
    exciterLevel.store (leeloo::ExciterLevel (engine));
    resonatorLevel.store (leeloo::ResonatorLevel (engine));

    const bool oL = pOutL->load() > 0.5f, oR = pOutR->load() > 0.5f;
    const float vol = pVol->load();
    auto* l = outBuf.getWritePointer (0);
    auto* r = outBuf.getWritePointer (1);
    for (int i = 0; i < numSamples; ++i)
    {
        float a = l[i], b = r[i];
        if (oL && oR)       { a *= vol; b *= vol; }
        else if (oL || oR)  { a = b = (a + b) * 0.5f * vol; }
        else                { a = b = 0.0f; }
        l[i] = a; r[i] = b;
    }
    buffer.clear();
    if (numOut >= 2) { buffer.copyFrom (0, 0, outBuf, 0, 0, numSamples); buffer.copyFrom (1, 0, outBuf, 1, 0, numSamples); }
    else if (numOut == 1)
    {
        buffer.copyFrom (0, 0, outBuf, 0, 0, numSamples);
        buffer.addFrom (0, 0, outBuf, 1, 0, numSamples);
        buffer.applyGain (0, 0, numSamples, 0.5f);
    }
}

void LeelooProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest);
}

void LeelooProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* LeelooProcessor::createEditor() { return new LeelooEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new LeelooProcessor(); }
