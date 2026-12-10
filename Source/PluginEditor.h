#pragma once
#include "PluginProcessor.h"

/** Colours from DESIGN.md. */
namespace theme
{
const juce::Colour ground { 0xff050810 }, panel { 0xff0a0d1a }, well { 0xff070a14 }, border { 0xff2a2046 },
    hairline { 0xff1c1730 }, track { 0xff241b3a }, purple { 0xff9333ea }, violet { 0xff6d28d9 },
    lilac { 0xffc084fc }, pale { 0xffe9d5ff }, cyan { 0xff22d3ee }, text { 0xffe2e8f0 }, muted { 0xff94a3b8 };

juce::Font display (float height, float kerning = 0.25f);
juce::Font body (float height);
juce::Font mono (float height);
}

/** Draws every rotary as a 270-degree purple arc around a dark well with the value in the centre. */
class MonarchLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float startAngle, float endAngle, juce::Slider&) override;
};

class MonarchEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit MonarchEditor (MonarchProcessor&);
    ~MonarchEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    /** One animation frame. Public so the self-test can advance the UI without a message loop. */
    void tick();
    void startArise();

private:
    void timerCallback() override { tick(); }
    void paintHeader (juce::Graphics&);
    void paintInput (juce::Graphics&, juce::Rectangle<float>);
    void paintOrb (juce::Graphics&, juce::Rectangle<float>);
    void paintOutput (juce::Graphics&, juce::Rectangle<float>);
    void paintSpectrum (juce::Graphics&, juce::Rectangle<float>);
    void paintRack (juce::Graphics&);
    void updateSpectrum();
    juce::String rank() const;

    using Attachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    struct Knob
    {
        juce::Slider slider;
        std::unique_ptr<Attachment> attachment;
        juce::String label, caption;
    };

    MonarchProcessor& proc;
    MonarchLookAndFeel lnf;
    Knob power, target;
    std::array<Knob, 5> rack;
    juce::TextButton arise { "ARISE" }, bypass { "BYPASS" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttachment;

    static constexpr int numBars = 44;
    juce::dsp::FFT fft { MonarchProcessor::fftOrder };
    juce::dsp::WindowingFunction<float> window { (size_t) MonarchProcessor::fftSize, juce::dsp::WindowingFunction<float>::hann };
    std::array<float, (size_t) MonarchProcessor::fftSize * 2> fftData {};
    std::array<float, numBars> bars {};

    float phase = 0.0f;          // seconds of animation time
    float energy = 0.0f;         // smoothed output level 0..1, drives the glow
    float meterIn[2] { 0.0f, 0.0f };
    float shownLufs = -100.0f, shownPeak = -100.0f, shownGr = 0.0f;
    int ariseFrames = 0;         // > 0 while the auto-master pass is steering POWER
    juce::String status { "Press ARISE while the track plays and Monarch sets the chain." };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MonarchEditor)
};
