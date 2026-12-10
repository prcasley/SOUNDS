#pragma once
#include "SpecterProcessor.h"
#include "Look.h"

/** The Specter front panel: preset HUD with a scope, a main cutoff encoder, five modules and a keyboard. */
class SpecterEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit SpecterEditor (SpecterProcessor&);
    ~SpecterEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override {}
    /** One animation frame. Public so the demo tool can advance the UI without a message loop. */
    void tick();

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
    Knob& addKnob (const juce::String& id, const juce::String& label, int cx, int y, int size, const juce::String& kind = "knob");
    void addSelector (const juce::String& id, const juce::String& label, juce::Rectangle<int> bounds);
    void renderPlate();
    void paintHud (juce::Graphics&);
    void paintMiniDisplays (juce::Graphics&);
    void stepPreset (int delta);
    float value (const char* id) const { return proc.apvts.getRawParameterValue (id)->load(); }

    SpecterProcessor& proc;
    FutureLookAndFeel lnf;
    juce::OwnedArray<Knob> knobs;
    juce::OwnedArray<Selector> selectors;
    juce::TextButton prev { "<" }, next { ">" }, mono { "MONO" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> monoAttachment;
    juce::MidiKeyboardComponent keys;
    juce::Image plate;

    std::array<float, SpecterProcessor::scopeSize> scope {};
    float meter[2] {}, meterHold[2] {}, energy = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpecterEditor)
};
