#pragma once
#include "PluginProcessor.h"
#include "Look.h"

/** The Monarch front panel: a rack unit with an LCD, a main encoder, LED meters and five modules. */
class MonarchEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit MonarchEditor (MonarchProcessor&);
    ~MonarchEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override {}

    /** One animation frame. Public so the self-test can advance the UI without a message loop. */
    void tick();
    void startArise();

private:
    struct Control
    {
        juce::Slider slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
        juce::String id, label;
        juce::StringArray positions; // switch position labels; empty for knobs
        bool readout = true;
    };

    void timerCallback() override { tick(); }
    Control& add (const juce::String& id, const juce::String& label, juce::Rectangle<int> bounds, const juce::String& kind = "knob");
    void renderPlate();
    void paintLcd (juce::Graphics&);
    void paintMeters (juce::Graphics&);
    void paintReadouts (juce::Graphics&);
    void paintToneCurve (juce::Graphics&);
    void updateSpectrum();
    void stepPreset (int delta);
    void toggleSlot();
    float value (const char* id) const { return proc.apvts.getRawParameterValue (id)->load(); }
    juce::String rank() const;

    MonarchProcessor& proc;
    HardwareLookAndFeel lnf;
    juce::OwnedArray<Control> controls;
    juce::TextButton arise { "ARISE" }, bypass { "BYPASS" }, slot { "A" }, prev { "<" }, next { ">" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttachment;
    juce::Image plate;

    juce::ValueTree slots[2];
    int activeSlot = 0;

    static constexpr int numBars = 32, numSegments = 14;
    juce::dsp::FFT fft { MonarchProcessor::fftOrder };
    juce::dsp::WindowingFunction<float> window { (size_t) MonarchProcessor::fftSize, juce::dsp::WindowingFunction<float>::hann };
    std::array<float, (size_t) MonarchProcessor::fftSize * 2> fftData {};
    std::array<float, numBars> bars {}, barPeaks {};

    float phase = 0.0f;
    float energy = 0.0f;
    float meter[5] {};           // in L, in R, reduction, out L, out R (0..1)
    float shownLufs = -100.0f, shownPeak = -100.0f, shownGr = 0.0f;
    int ariseFrames = 0;
    juce::String status { "READY. PLAY THE TRACK AND PRESS ARISE." };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MonarchEditor)
};
