#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "Dsp.h"
#include "SpecterPresets.h"

/** Values the voices read once per block. */
struct SpecterSettings
{
    int osc1Wave = 1, osc2Wave = 1, unison = 1, filterType = 0, lfoDest = 0;
    float osc2Ratio = 1.0f, oscMix = 0.5f, fm = 0.0f, detune = 0.0f, sub = 0.0f, noise = 0.0f;
    float cutoff = 2000.0f, reso = 0.1f, envAmt = 0.0f, lfoRate = 5.0f, lfoDepth = 0.0f, glideSeconds = 0.0f;
    bool mono = false;
    juce::ADSR::Parameters amp, filter;
};

/** Specter: a polyphonic synth that ships with preloaded instruments.
    Two oscillators (with FM and unison) + sub + noise -> filter -> amp, then drive, chorus, delay, reverb. */
class SpecterProcessor : public juce::AudioProcessor
{
public:
    static constexpr int scopeSize = 1024;

    SpecterProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Specter"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override { return specter::numPresets; }
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboard;
    std::atomic<float> outPeak[2] { { 0.0f }, { 0.0f } };
    std::atomic<int> activeVoices { 0 };

    /** Copies the newest block of output samples for the scope. Returns false if none is ready. */
    bool pullScopeBlock (float* dest);

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void readSettings();
    void processPiece (juce::AudioBuffer<float>&, juce::MidiBuffer&);
    float get (const char* id) const { return apvts.getRawParameterValue (id)->load(); }

    std::unique_ptr<juce::Synthesiser> synthOwner;
    SpecterSettings settings;
    juce::dsp::Chorus<float> chorus;
    juce::dsp::Reverb reverb;
    juce::AudioBuffer<float> delayBuffer;
    int delayPos = 0;
    monarch::BrickwallLimiter limiter;
    juce::SmoothedValue<float> level;
    int currentPreset = 0, maxBlock = 512;
    double sr = 44100.0;

    float fifo[scopeSize] {}, ready[scopeSize] {};
    int fifoIndex = 0;
    std::atomic<bool> blockReady { false };
    juce::SpinLock scopeLock;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpecterProcessor)
};
