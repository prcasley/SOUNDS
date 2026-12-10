#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "Dsp.h"

/** Monarch: a one-screen mastering chain.
    drive (POWER) -> tilt EQ -> glue compressor -> saturation (AURA) -> stereo width -> limiter (CEILING). */
class MonarchProcessor : public juce::AudioProcessor
{
public:
    static constexpr float maxDriveDb = 18.0f;
    static constexpr int fftOrder = 11;
    static constexpr int fftSize = 1 << fftOrder;

    MonarchProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Monarch"; }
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

    // Meters, written on the audio thread and read by the editor.
    std::atomic<float> inPeak[2] { { 0.0f }, { 0.0f } };
    std::atomic<float> outPeakDb { -100.0f };
    std::atomic<float> lufs { -100.0f };
    std::atomic<float> reductionDb { 0.0f };

    /** Copies the newest block of output samples for the spectrum display. Returns false if none is ready. */
    bool pullSpectrumBlock (float* dest);

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void pushSpectrumSample (float s);

    std::atomic<float>* pPower = nullptr;
    std::atomic<float>* pTilt = nullptr;
    std::atomic<float>* pGlue = nullptr;
    std::atomic<float>* pAura = nullptr;
    std::atomic<float>* pWidth = nullptr;
    std::atomic<float>* pCeiling = nullptr;
    std::atomic<float>* pBypass = nullptr;

    juce::SmoothedValue<float> drive, width, auraMix;
    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> lowShelf, highShelf;
    monarch::GlueCompressor glue;
    juce::dsp::Limiter<float> limiter;
    monarch::LoudnessMeter loudness;
    float lastTilt = 1000.0f;
    double sr = 44100.0;

    float fifo[fftSize] {};
    float ready[fftSize] {};
    int fifoIndex = 0;
    std::atomic<bool> blockReady { false };
    juce::SpinLock spectrumLock;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MonarchProcessor)
};
