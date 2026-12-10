#pragma once
#include "WardenProcessor.h"
#include "Console.h"

/** The Warden front panel: a live EQ display, an output encoder and gate / EQ / compressor / tone modules. */
class WardenEditor : public ConsoleEditor
{
public:
    explicit WardenEditor (WardenProcessor&);
    void paint (juce::Graphics&) override;

private:
    void advance() override;
    void paintEq (juce::Graphics&);

    WardenProcessor& proc;
    juce::TextButton prev { "<" }, next { ">" };

    static constexpr int numBars = 56;
    juce::dsp::FFT fft { WardenProcessor::fftOrder };
    juce::dsp::WindowingFunction<float> window { (size_t) WardenProcessor::fftSize, juce::dsp::WindowingFunction<float>::hann };
    std::array<float, (size_t) WardenProcessor::fftSize * 2> fftData {};
    std::array<float, numBars> bars {};
    float meter[5] {}, hold[5] {}, gateShown = 0.0f, essShown = 0.0f, energy = 0.0f;
};
