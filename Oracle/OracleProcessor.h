#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "OracleChecks.h"

/** Oracle: a visualizer. Audio passes through untouched; everything here is measurement. */
class OracleProcessor : public juce::AudioProcessor
{
public:
    static constexpr int fftOrder = 12, fftSize = 1 << fftOrder, scopeSize = 1024;

    OracleProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Oracle"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;

    oracle::Readings getReadings() const;
    float getTarget() const { return oracle::targets[(int) apvts.getRawParameterValue ("profile")->load()]; }
    /** Clears the integrated loudness, peak maximum and clip count. Safe to call from any thread. */
    void requestReset() { resetRequested.store (true); }
    bool pullSpectrumBlock (float* dest);
    bool pullScopeBlock (float* left, float* right);

private:
    using IIR = juce::dsp::IIR::Filter<float>;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void finishHop();
    void reset();

    double sr = 44100.0;
    IIR kShelf[2], kHigh[2], lowPass[2], bandLow, bandHigh, bandMidHp, bandMidLp;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;
    juce::AudioBuffer<float> copy;

    // loudness: 100 ms hops, 400 ms blocks, gated as in ITU-R BS.1770
    int hopSize = 4410, hopCount = 0, hopsSeen = 0, hopsWithSignal = 0;
    double hopSum = 0.0;
    std::array<double, 30> hops {};
    int hopPos = 0;
    std::array<int, 1000> histogram {};       // 0.1 dB bins from -70 LUFS upward

    float corrLR = 0.0f, corrLL = 0.0f, corrRR = 0.0f, lowLR = 0.0f, lowLL = 0.0f, lowRR = 0.0f;
    float bandMs[3] {}, dcMean = 0.0f, slow = 0.0f, fast = 0.0f;
    int clipRun[2] {};
    std::atomic<bool> resetRequested { false };

    std::atomic<float> aMomentary { -100.0f }, aShort { -100.0f }, aIntegrated { -100.0f }, aTruePeak { -100.0f }, aTruePeakMax { -100.0f },
        aCorr { 1.0f }, aLowCorr { 1.0f }, aLow { -100.0f }, aMid { -100.0f }, aHigh { -100.0f }, aDc { 0.0f }, aSeconds { 0.0f };
    std::atomic<int> aClips { 0 };

    float fftFifo[fftSize] {}, fftReady[fftSize] {};
    float scopeFifo[2][scopeSize] {}, scopeReady[2][scopeSize] {};
    int fftIndex = 0, scopeIndex = 0;
    std::atomic<bool> fftBlockReady { false }, scopeBlockReady { false };
    juce::SpinLock lock;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OracleProcessor)
};
