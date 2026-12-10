#pragma once
#include "PluginProcessor.h"
#include "Look.h"

/** The Monarch front panel: a glass console with a HUD, a reactor-style main encoder and five modules. */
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
    struct Knob
    {
        juce::Slider slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
        juce::String id, label;
    };
    struct Selector
    {
        std::unique_ptr<SegmentSelect> control;
        juce::String label;
    };

    void timerCallback() override { tick(); }
    Knob& addKnob (const juce::String& id, const juce::String& label, juce::Rectangle<int> bounds, const juce::String& kind = "knob");
    void addSelector (const juce::String& id, const juce::String& label, juce::Rectangle<int> bounds);
    void renderPlate();
    void paintHud (juce::Graphics&);
    void paintMeters (juce::Graphics&);
    void paintMiniDisplays (juce::Graphics&);
    void updateSpectrum();
    void stepPreset (int delta);
    void toggleSlot();
    float value (const char* id) const { return proc.apvts.getRawParameterValue (id)->load(); }
    juce::String rank() const;

    MonarchProcessor& proc;
    FutureLookAndFeel lnf;
    juce::OwnedArray<Knob> knobs;
    juce::OwnedArray<Selector> selectors;
    juce::TextButton arise { "ARISE" }, bypass { "BYPASS" }, match { "MATCH" }, slot { "SLOT A" }, prev { "<" }, next { ">" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttachment, matchAttachment;
    juce::Image plate;

    juce::ValueTree slots[2];
    int activeSlot = 0;

    static constexpr int numBars = 56, historySize = 120;
    juce::dsp::FFT fft { MonarchProcessor::fftOrder };
    juce::dsp::WindowingFunction<float> window { (size_t) MonarchProcessor::fftSize, juce::dsp::WindowingFunction<float>::hann };
    std::array<float, (size_t) MonarchProcessor::fftSize * 2> fftData {};
    std::array<float, numBars> bars {}, barPeaks {};
    std::array<float, historySize> grHistory {};
    int historyPos = 0;

    float energy = 0.0f;
    float meter[5] {}, meterHold[5] {};   // in L, in R, reduction, out L, out R (0..1)
    float shownLufs = -100.0f, shownPeak = -100.0f, shownGr = 0.0f, shownCorr = 1.0f;
    int ariseFrames = 0;
    juce::String status { "READY. PLAY THE TRACK AND PRESS ARISE." };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MonarchEditor)
};
