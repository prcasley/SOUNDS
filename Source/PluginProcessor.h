#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "Dsp.h"
#include "Presets.h"

/** Monarch: a mastering chain in one rack unit.
    trim -> drive (POWER) -> low cut / low / tilt / air -> glue compressor -> saturation (AURA)
    -> stereo width + mono bass -> limiter (CEILING). */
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

    // Factory presets are exposed as host programs.
    int getNumPrograms() override { return monarch::numPresets; }
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;

    // Meters, written on the audio thread and read by the editor.
    std::atomic<float> inPeak[2] { { 0.0f }, { 0.0f } };
    std::atomic<float> outPeak[2] { { 0.0f }, { 0.0f } };
    std::atomic<float> outPeakDb { -100.0f };
    std::atomic<float> lufs { -100.0f };
    std::atomic<float> reductionDb { 0.0f };
    std::atomic<float> truePeakDb { -100.0f };   // 4x oversampled estimate of the inter-sample peak
    std::atomic<float> correlation { 1.0f };     // stereo phase correlation, -1..+1

    /** Copies the newest block of output samples for the spectrum display. Returns false if none is ready. */
    bool pullSpectrumBlock (float* dest);

private:
    using Filter = juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>>;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void updateFilters();
    void pushSpectrumSample (float s);
    std::atomic<float>* raw (const char* id) { return apvts.getRawParameterValue (id); }

    std::atomic<float> *pPower, *pTrim, *pLow, *pTilt, *pAir, *pLowCut, *pGlue, *pGlueMix, *pAttack, *pRelease,
                       *pAura, *pAuraMode, *pWidth, *pMonoBass, *pCeiling, *pLimRelease, *pBypass, *pMatch;

    juce::SmoothedValue<float> drive, width, auraMix, glueMix;
    Filter lowCut, lowShelf, tiltLow, tiltHigh, airShelf;
    juce::dsp::IIR::Filter<float> sideHighpass;
    monarch::GlueCompressor glue;
    monarch::BrickwallLimiter limiter;
    monarch::LoudnessMeter loudness, loudnessIn;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;
    juce::AudioBuffer<float> meterCopy;
    juce::SmoothedValue<float> matchGain;
    float matchDb = 0.0f;
    juce::AudioBuffer<float> dry;
    float dcIn[2] {}, dcOut[2] {};
    float lastLow = 1000.0f, lastTilt = 1000.0f, lastAir = 1000.0f;
    int lastLowCut = -1, lastMonoBass = -1, lastAttack = -1, lastRelease = -1, lastLimRelease = -1;
    int currentPreset = 0;
    double sr = 44100.0;

    float fifo[fftSize] {};
    float ready[fftSize] {};
    int fifoIndex = 0;
    std::atomic<bool> blockReady { false };
    juce::SpinLock spectrumLock;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MonarchProcessor)
};
