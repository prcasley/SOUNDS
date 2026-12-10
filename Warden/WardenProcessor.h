#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "Dsp.h"
#include "WardenPresets.h"

/** Warden: a mixing channel strip for one track.
    gate -> low cut -> 3-band EQ -> compressor -> de-esser -> drive -> pan -> output. */
class WardenProcessor : public juce::AudioProcessor
{
public:
    static constexpr int fftOrder = 11;
    static constexpr int fftSize = 1 << fftOrder;
    using Coefs = juce::dsp::IIR::Coefficients<float>;

    WardenProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Warden"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return warden::numPresets; }
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;

    /** The four EQ stages as they are right now, for drawing the curve. Index: 0 low cut, 1 low, 2 mid, 3 high. */
    Coefs::Ptr makeStage (int stage, double sampleRate) const;
    bool lowCutActive() const { return get ("hpf") > 21.0f; }
    double currentSampleRate() const { return sr; }

    std::atomic<float> inPeak[2] { { 0.0f }, { 0.0f } }, outPeak[2] { { 0.0f }, { 0.0f } };
    std::atomic<float> compReductionDb { 0.0f }, gateReductionDb { 0.0f }, deessReductionDb { 0.0f };
    bool pullSpectrumBlock (float* dest);

private:
    using Filter = juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, Coefs>;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    float get (const char* id) const { return apvts.getRawParameterValue (id)->load(); }

    Filter stages[4];
    float lastStage[4][3] {};
    monarch::GlueCompressor comp;
    float gateEnv = 0.0f, gateGain = 1.0f, essLow[2] {}, essLow2[2] {}, essEnv = 0.0f;
    juce::SmoothedValue<float> outGain, panL, panR, driveMix;
    int currentPreset = 0;
    double sr = 44100.0;

    float fifo[fftSize] {}, ready[fftSize] {};
    int fifoIndex = 0;
    std::atomic<bool> blockReady { false };
    juce::SpinLock spectrumLock;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WardenProcessor)
};
