#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <vector>

#include "leeloo_api.h"

class LeelooProcessor : public juce::AudioProcessor
{
public:
    LeelooProcessor();
    ~LeelooProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Leeloo"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // Editor <-> audio thread.
    std::atomic<bool> playButton { false }, knobPitchRequest { false }, noteMode { false };
    std::atomic<float> lfoValue { 0.0f }, exciterLevel { 0.0f }, resonatorLevel { 0.0f };
    bool hasAudioInput() const { return getTotalNumInputChannels() > 0; }

    static constexpr int kNumTrims = 10;
    static const char* const kTrimIds[kNumTrims];

private:
    void applyParameters (int numSamples);
    void updateGate();

    leeloo::Handle* engine = nullptr;
    double hostRate = 48000.0;
    float lfoPhase = 0.0f, bend = 0.0f;
    std::vector<int> held;
    bool gate = false;
    std::vector<float> monoIn, silence;
    juce::AudioBuffer<float> outBuf;

    std::atomic<float>* knobs[17] {};
    std::atomic<float>* trims[kNumTrims] {};
    std::atomic<float>* pModel = nullptr; std::atomic<float>* pOminous = nullptr;
    std::atomic<float>* pLfo = nullptr; std::atomic<float>* pVol = nullptr;
    std::atomic<float>* pRoute = nullptr; std::atomic<float>* pOutL = nullptr; std::atomic<float>* pOutR = nullptr;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LeelooProcessor)
};
