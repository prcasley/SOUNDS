#pragma once
#include "OracleProcessor.h"
#include "Console.h"

/** The Oracle front panel: spectrum, stereo scope, loudness bars, readings, a checklist and tonal balance. */
class OracleEditor : public ConsoleEditor
{
public:
    explicit OracleEditor (OracleProcessor&);
    void paint (juce::Graphics&) override;

private:
    void advance() override;
    void paintSpectrum (juce::Graphics&);
    void paintScope (juce::Graphics&);
    void paintLoudness (juce::Graphics&);
    void paintReadings (juce::Graphics&);
    void paintChecks (juce::Graphics&);
    void paintBalance (juce::Graphics&);

    OracleProcessor& proc;
    juce::TextButton resetButton { "RESET" };
    oracle::Readings shown;

    static constexpr int numBars = 96;
    juce::dsp::FFT fft { OracleProcessor::fftOrder };
    juce::dsp::WindowingFunction<float> window { (size_t) OracleProcessor::fftSize, juce::dsp::WindowingFunction<float>::hann };
    std::array<float, (size_t) OracleProcessor::fftSize * 2> fftData {};
    std::array<float, numBars> bars {}, peaks {};
    std::array<float, OracleProcessor::scopeSize> scopeL {}, scopeR {};
};
