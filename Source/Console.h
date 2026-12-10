#pragma once
#include "Look.h"

/** Shared front-panel scaffolding for the console-style plugins: knobs, segment selectors, the glass
    backdrop, module panels and the animation clock. A plugin's editor derives from this and adds its displays. */
class ConsoleEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    ~ConsoleEditor() override;
    void resized() override {}

    /** One animation frame. Public so tests can advance the UI without a message loop. */
    void tick();

protected:
    static constexpr int fps = 30;
    static constexpr float pi = juce::MathConstants<float>::pi;
    using Formatter = std::function<juce::String (double)>;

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
    struct Toggle
    {
        juce::TextButton button;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
    };

    ConsoleEditor (juce::AudioProcessor&, juce::AudioProcessorValueTreeState&, int width, int height);

    /** kind is "knob" or "encoder". An empty label draws no caption. bipolar lights the arc from the centre. */
    Knob& addKnob (const juce::String& id, const juce::String& label, int centreX, int y, int size,
                   Formatter format = nullptr, bool bipolar = false, const juce::String& kind = "knob");
    void addSelector (const juce::String& id, const juce::String& label, juce::Rectangle<int> bounds);
    Toggle& addToggle (const juce::String& id, const juce::String& text, juce::Rectangle<int> bounds);

    /** Ground, dot grid, glow, neon edges, corner brackets and the header line. */
    void drawBackdrop (juce::Graphics&, const juce::String& name, const juce::String& subtitle, const juce::String& model,
                       juce::Colour accent, juce::Point<float> glowCentre);
    void drawModule (juce::Graphics&, juce::Rectangle<int>, const juce::String& title, const juce::String& kind = {});
    /** Captions for every knob (below it) and selector (above it). Call once, into the static plate. */
    void drawControlLabels (juce::Graphics&);
    static void label (juce::Graphics&, const juce::String& text, juce::Rectangle<int>, juce::Colour = theme::lilac,
                       juce::Justification = juce::Justification::centred);
    /** A vertical level bar with a peak-hold tick. `down` fills from the top (for gain reduction). */
    static void drawMeter (juce::Graphics&, juce::Rectangle<float>, float level, float hold, bool down = false);
    static float levelFromGain (float gain) { return juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (gain, -48.0f) + 48.0f) / 48.0f); }
    static void smooth (float& shown, float value, float up, float down) { shown += (value - shown) * (value > shown ? up : down); }

    float value (const char* id) const { return state.getRawParameterValue (id)->load(); }
    /** Per-frame update before repaint. */
    virtual void advance() = 0;

    juce::AudioProcessorValueTreeState& state;
    FutureLookAndFeel lnf;
    juce::OwnedArray<Knob> knobs;
    juce::OwnedArray<Selector> selectors;
    juce::OwnedArray<Toggle> toggles;
    juce::Image plate;

private:
    void timerCallback() override { tick(); }
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ConsoleEditor)
};
